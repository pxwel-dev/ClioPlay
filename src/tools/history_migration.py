"""Local v5.0.3 migration. Only this module interprets native learning records."""
from __future__ import annotations
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import zlib

import a6_fixed as a6
import evaluate_navigation as ev
import replay_history as rh

# Order and names are the on-card HistoryPlan ABI in history_archive.h.
ARCHIVED = """history.dat histprev.dat mobility.dat mobility.tmp mobml.dat mobml.tmp
mobni.dat mobni.tmp mobfav.dat mobfav.tmp lasttrip.dat a6.dat a6.bak a6.tmp a6.rev
a7.dat a7.bak a7.rev oldprev.dat oldml.dat oldni.dat oldfav.dat oldml.tmp oldni.tmp oldfav.tmp""".split()
TARGETS = {'mobility.dat','mobml.dat','mobni.dat','lasttrip.dat','a6.dat','a6.bak','histimp.dat'}
JOURNEY = struct.Struct('<4i5I256s')
ROAD = 16 + 512 * JOURNEY.size
GRAPH = b'CPR2-v5/A6-total/ds/8cls/r1'.ljust(32,b'\0')
A6_SIZE = 12 + 576 + 32 + 4
LOCK = 'histmove.lck'
STAGE = 'histwork'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def u32(b, offset=0):
    return struct.unpack_from('<I', b, offset)[0]


def put(b, offset, value):
    struct.pack_into('<I', b, offset, value)


def packed(b):
    return bytes(b) + struct.pack('<I', rh.fnv1a(b))


def checked(data, size, magic):
    require(len(data)==size+4 and data[:4]==magic and u32(data,size)==rh.fnv1a(data[:-4]),
            'Invalid '+magic.decode()+' model. No changes made.')
    return bytearray(data[:-4])


def safe(path):
    # Never follow a card-supplied symlink or Windows junction.
    require(not path.is_symlink() and not getattr(path,'is_junction',lambda:False)()
            and path.resolve()==path.absolute(), 'Redirected card path: '+path.name)
    return path


def file_at(folder, name):
    path = safe(folder/name)
    require(not path.exists() or path.is_file(), 'Expected a file: '+name)
    return path


def read(folder, name, default=None):
    path = file_at(folder,name)
    if not path.exists():
        return default
    require(path.stat().st_size<=64*1024*1024, 'Oversized file: '+name)
    return path.read_bytes()


def archive_for(card):
    root = safe(Path(card).expanduser().resolve()/'clio843')
    require(root.is_dir(), 'Select the root of the ClioPlay SD card.')
    marker = read(root,'hist503.ok',b'')
    require(len(marker)==12+12*len(ARCHIVED) and marker[:4]==b'H503'
            and u32(marker,-4)==zlib.crc32(marker[:-4]) and not (root/'hist503.new').exists(),
            'First start v5.0.3 or later in the car and let it finish archiving, then shut down fully.')
    folder = safe(root/'archive'/'v502')
    return root, folder, marker


def verify_archive(folder, marker):
    mask = u32(marker,4)
    require(mask and folder.is_dir(), 'No legacy driving history to restore.')
    for i,name in enumerate(ARCHIVED):
        if not mask & (1<<i):
            continue
        length, signature, _ = struct.unpack_from('<III',marker,8+12*i)
        path = file_at(folder,name)
        require(path.exists() and path.stat().st_size==length,'Missing or incomplete archive file: '+name)
        with path.open('rb') as stream:
            check = zlib.crc32(stream.read(256))
            if length>256:
                stream.seek(-256,2)
                check = rh.fnv1a(stream.read(256),check)
        require(signature==check,'Changed archive file: '+name)


def journeys(data):
    b = checked(data, rh.MOB_MODEL_SIZE,b'MOB1')
    serial,n,head = struct.unpack_from('<III',b,4)
    require(n<=512 and head<512 and (n==512 or head==n),'Invalid journey ring')
    rows = []
    for i in range(n):
        j = JOURNEY.unpack_from(b,16+((head-n+i)%512)*292)
        require(0<j[5]<=serial and j[8]<=32 and rh.point_ok(*j[:2]) and rh.point_ok(*j[2:4])
                and all(rh.point_ok(*pt) for pt in struct.iter_unpack('<ii',j[9][:8*j[8]])),
                'Invalid journey data')
        rows.append(j)
    for key,stamp,mean,bucket,count in struct.iter_unpack('<IIIHH',b[ROAD:]):
        require(not key or (count and bucket<84 and 0<mean<=36000 and stamp<=serial),'Invalid road table')
    return b,rows


def distance(a,b):
    return rh.geo_seg_m(*a,*b)


def add_pattern(rows, matches, new, capacity, update):
    for row in rows:
        if matches(row):
            update(row)
            return
    if len(rows)==capacity:
        rows.remove(min(rows,key=lambda row:row[-1]))
    rows.append(new)


def habits(rows, serial, live, shift):
    # Preserve new UI, parking, road and POI state. Only the journey-derived
    # chain/stop tables are replaced. Keep matched labels where available.
    names = {}
    if live:
        b=checked(live,rh.MOB_ML_SIZE,b'MML1')
        require(u32(b,4)==1 and u32(b,8)<=serial-shift,'Unexpected companion model version or serial')
        for pos in range(4224,6912,84):
            if struct.unpack_from('<H',b,pos+24)[0]:
                names[bytes(b[pos:pos+24])]=bytes(b[pos+36:pos+84])
        for start,count,width,stamp in [(6912,512,8,6),(11008,1024,12,10),(23296,32,16,14),
                                       (23808,32,20,18),(24448,128,16,14)]:
            for p in range(start,start+count*width,width):
                value=struct.unpack_from('<H',b,p+stamp)[0]
                if value:
                    struct.pack_into('<H',b,p+stamp,(value+shift)&65535)
    else:
        b=bytearray(rh.MOB_ML_SIZE)
        b[:4]=b'MML1'
        put(b,4,1)
        for pos in range(32,128,12):
            struct.pack_into('<IHH',b,pos,256,0,256)
    put(b,8,serial)
    b[128:6912]=bytes(6784)
    chains, stops = [], []
    for a,j in zip(rows,rows[1:]):
        prev, origin, dest = a[:2],j[:2],j[2:4]
        dwell=j[4]-a[4]-a[7]
        if rh.MOB_UNKNOWN in (a[4],j[4]) or not 0<=dwell<=604800 or distance(a[2:4],origin)>300:
            continue
        bucket=rh.dwell_bucket(dwell)
        if distance(origin,dest)>=100:
            def same_chain(r):
                return (r[3]==bucket and distance(r[0],prev)<=300 and distance(r[1],origin)<=250
                        and distance(r[2],dest)<=100)
            def bump(r):
                r[4]=min(60000,r[4]+1)
                r[5]=j[5]
            add_pattern(chains,same_chain,[prev,origin,dest,bucket,1,j[5]],128,bump)
        if dwell<=2700 and distance(prev,dest)>=250 and min(distance(prev,origin),distance(origin,dest))>=150:
            bit,minute=1<<rh.mob_day(j[4]),j[4]%86400//60
            def same_stop(r):
                return distance(r[0],prev)<=300 and distance(r[1],dest)<=300 and distance(r[2],origin)<=150
            def revisit(r):
                r[3]=min(60000,r[3]+1)
                r[4]|=bit
                r[5]=(3*r[5]+minute)//4
                r[6]=j[5]
            add_pattern(stops,same_stop,[prev,dest,origin,1,bit,minute,j[5]],32,revisit)
    for i,(a,o,d,*fields) in enumerate(chains):
        struct.pack_into('<6iHHI',b,128+i*32,*a,*o,*d,*fields)
    for i,(a,d,o,*fields) in enumerate(stops):
        key=struct.pack('<6i',*a,*d,*o)
        struct.pack_into('<24sHHII48s',b,4224+i*84,key,*fields,names.get(key,b''))
    last=rows[-1]
    struct.pack_into('<I4i',b,12,min(0xffffffff,last[4]+last[7]),*last[:4])
    b[-2]=1
    return packed(b),len(chains),len(stops)


def related_files(root,shift):
    # Keep current road/branch evidence and receipt IDs aligned after
    # inserting older journeys at the front of the chronological ring.
    result={}
    data=read(root,'mobni.dat')
    if data and shift:
        b=checked(data,116+1024*20+512*36,b'MNI1')
        put(b,4,u32(b,4)+shift)
        for start,width,count,stamp in [(8,12,8,8),(116,20,1024,4),(20596,36,512,8)]:
            for p in range(start,start+width*count,width):
                if u32(b,p+stamp):
                    put(b,p+stamp,u32(b,p+stamp)+shift)
        result['mobni.dat']=packed(b)
    receipt=read(root,'lasttrip.dat')
    if receipt and shift and receipt[-12:-8]==b'TID1':
        b=bytearray(receipt)
        require(u32(b,-4)==rh.fnv1a(b[-12:-4])^u32(b,-16),'Invalid trip receipt')
        put(b,len(b)-8,u32(b,-8)+shift)
        put(b,len(b)-4,rh.fnv1a(b[-12:-4])^u32(b,-16))
        result['lasttrip.dat']=bytes(b)
    return result


def merge_history(root,archive,logs,report,mask):
    sources=[]
    for name in ('mobility.dat','mobility.tmp'):
        if mask & (1<<ARCHIVED.index(name)):
            try:
                sources.append(journeys(read(archive,name)))
            except ValueError:
                report('Skipping invalid legacy file '+name)
    if not sources:
        require(logs,'No archived journey records or GPS history.')
        # Never turn incomplete drives into completed drives on fallback.
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            clean=Path(td)/'history.dat'
            with clean.open('wb') as stream:
                for raw in completed(logs):
                    stream.write(raw)
            sources.append(journeys(rh.replay([clean],None)[0]))
    _,old=max(sources,key=lambda pair:u32(pair[0],4))
    current=read(root,'mobility.dat')
    if current is not None:
        b,new=journeys(current)
    else:
        b,new=bytearray(rh.MOB_MODEL_SIZE),[]
    def identity(j):
        return j[:5]+j[6:]
    seen={identity(j) for j in new}
    older=[]
    for j in reversed(old):
        if identity(j) not in seen:
            older.append(j)
            seen.add(identity(j))
    older=older[:512-len(new)][::-1]
    report(f'Importing {len(older)} older drives, retaining {len(new)} current drives (512 maximum).')
    if not older:
        return {}
    shift=len(older)
    serial=u32(b,4)+shift
    rows=[j[:5]+(i+1,)+j[6:] for i,j in enumerate(older)]
    rows.extend(j[:5]+(j[5]+shift,)+j[6:] for j in new)
    struct.pack_into('<4sIII',b,0,b'MOB1',serial,len(rows),len(rows)%512)
    for i,j in enumerate(rows):
        JOURNEY.pack_into(b,16+i*292,*j)
    for p in range(ROAD,len(b),16):
        if u32(b,p):
            put(b,p+4,u32(b,p+4)+shift)
    result=related_files(root,shift)
    result['mobility.dat']=packed(b)
    result['mobml.dat'],chains,stops=habits(rows,serial,read(root,'mobml.dat'),shift)
    report(f'Rebuilt {chains} trip chains and {stops} stop patterns.')
    return result


def completed(logs,stats=None):
    """Never bridge corruption, missing BEGIN or an unfinished session."""
    stats=stats if stats is not None else Counter()
    width=rh.REC_STRUCT.size
    for path in logs:
        pending=None
        with path.open('rb') as source:
            while raw:=source.read(width):
                if len(raw)!=width or u32(raw,-4)!=rh.fnv1a(raw[:-4]):
                    pending=None
                    stats['damaged']+=1
                    continue
                kind,epoch,elapsed,lat,lon,speed,heading,_=rh.REC_STRUCT.unpack(raw)
                if kind==rh.MOB_BEGIN:
                    stats['unfinished']+=int(pending is not None)
                    pending=bytearray(raw)
                    last=elapsed
                elif pending is not None:
                    if (kind not in (rh.MOB_SAMPLE,rh.MOB_END) or elapsed<last or
                            not rh.point_ok(lat,lon) or speed>=2000 or heading>=360):
                        stats['damaged']+=1
                        pending=None
                        continue
                    last=elapsed
                    pending.extend(raw)
                    if kind==rh.MOB_END:
                        if len(pending)>=3*width:
                            yield pending
                        pending=None
        stats['unfinished']+=int(pending is not None)


def moving_samples(raw):
    """Use the recorder's motion gate. Parked samples cannot start a traversal."""
    samples=[]
    start=None
    last=None
    origin=None
    for _,t,ms,lat,lon,speed,heading,_ in struct.iter_unpack('<IIIiiHHI',memoryview(raw)[28:-28]):
        if not samples:
            if origin is None:
                origin=(lat,lon)
            if speed<32:
                start=None
            elif start is None or ms-last[0]>3000 or distance((lat,lon),last[1])>200:
                start=ms
            last=(ms,(lat,lon))
            if start is None or ms-start<5000 or distance(origin,(lat,lon))<50:
                continue
        samples.append(rh.RawSample(t,ms,lat,lon,speed,heading))
    return samples


def packs_for(maps):
    safe(maps)
    header=read(maps,'atlas.cpa')
    if header is None:
        return [rh.CprPack(file_at(maps,'route.cpr'))]
    require(header[:4]==b'CPA1' and 0<u32(header,8)<=256 and u32(header,24)==64,'Invalid map atlas')
    packs=[]
    try:
        for i in range(u32(header,8)):
            path,w,s,e,n=struct.unpack_from('<24s24x4i',header,64+80*i)
            region=path.split(b'\0')[0].decode('ascii')
            require(re.fullmatch('[a-z0-9_-]+',region) and w<e and s<n,'Invalid map region')
            pack=rh.CprPack(file_at(safe(maps/region),'route.cpr'))
            # CPR bounding boxes overlap at borders. Only the atlas owner
            # should supply directed timings for a point.
            pack.covers=lambda lat,lon,w=w,s=s,e=e,n=n:w<=lon<e and s<=lat<n
            packs.append(pack)
        return packs
    except Exception:
        for pack in packs:
            pack.close()
        raise


def parse_slot(data):
    require(len(data)==A6_SIZE and data[:4]==b'A6U1' and u32(data,8)==A6_SIZE and
            u32(data,4)>0 and zlib.crc32(data[:-4])==u32(data,-4),'Invalid current road model')
    model=a6.FixedA6(nodes=list(struct.iter_unpack('<4I',data[56:584])))
    require(model.encode(GRAPH)==data[12:588],'Unexpected pace model format')
    progress=list(struct.unpack_from('<8I',data,588))
    require(not progress[-1] and all(x<=model.nodes[0][3] for x in progress[:4]),
            'Incompatible current road counts')
    return u32(data,4),model,progress


def slot_bytes(generation,model,progress):
    body=struct.pack('<4sII',b'A6U1',generation,A6_SIZE)+model.encode(GRAPH)+struct.pack('<8I',*progress)
    return body+struct.pack('<I',zlib.crc32(body))


def merge_pace(root,logs,report):
    require(logs,'Full recovery needs archived GPS history. Choose journey history only.')
    require(not file_at(root,'a6.rev').exists(),'Learning is revoked. Enable it on the car first.')
    current=[parse_slot(data) for name in ('a6.dat','a6.bak') if (data:=read(root,name)) is not None]
    gen,live,progress=max(current,key=lambda x:x[0],default=(0,a6.FixedA6(),[0]*8))
    old=a6.FixedA6()
    stats=Counter()
    def key(raw):
        return hashlib.sha256(raw).digest()
    seen={key(raw) for raw in completed([file_at(root,f) for f in ('histprev.dat','history.dat')
                                         if file_at(root,f).is_file()])}
    packs=packs_for(root/'maps')
    report('Matching archived GPS records to installed maps. Leave the card connected.')
    try:
        for raw in completed(logs,stats):
            digest=key(raw)
            if digest in seen:
                continue
            seen.add(digest)
            stats['complete']+=1
            observations=ev.acquire(moving_samples(raw),packs,Counter(),continuity=True,recover_gaps=True)
            old.commit(observations)
            classes={o.cls for o in observations if 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000}
            for i,ids in enumerate(({1},{2,3},{4,5},{6,7})):
                progress[i]+=int(bool(classes & ids))
            if stats['complete']%25==0:
                report(f"Checked {stats['complete']} complete drives…")
    finally:
        for pack in packs:
            pack.close()
    count=old.nodes[0][3]
    require(count,'No new eligible timings. Check your maps or choose history only.')
    # Only aggregate state is available for recent drives. Pool journey means
    # with the same 32-drive evidence cap, keeping both exact sample counts.
    for i,((a,_,_,x),(b,_,_,y)) in enumerate(zip(old.nodes,live.nodes)):
        if x:
            s,t=min(x,32),min(y,32)
            live.nodes[i]=(a6.nearest(a*s+b*t,s+t),0,0,x+y)
    for i,name in enumerate(('complete','damaged','unfinished'),4):
        progress[i]+=stats[name]
    report(f"Road pace from {count} of {stats['complete']} archived drives. "
           f"Skipped {stats['unfinished']} incomplete sessions and {stats['damaged']} invalid records.")
    return {name:slot_bytes(gen+i,live,progress) for i,name in enumerate(('a6.dat','a6.bak'),1)}


def sync_dir(folder):
    if os.name!='nt':
        fd=os.open(folder,os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)


def digest(data):
    return hashlib.sha256(data).hexdigest() if data is not None else None


def write_atomic(path,data):
    tmp=file_at(path.parent,'histwr.tmp')
    tmp.unlink(missing_ok=True)
    with tmp.open('xb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    require(tmp.read_bytes()==data,'SD card failed write verification')
    os.replace(tmp,path)
    sync_dir(path.parent)


def resume(root):
    # The car refuses to learn while this journal exists. Publish a fixed
    # set of verified bytes. After a power cut, never recompute a merge.
    manifest=json.loads(read(root,LOCK))
    require(isinstance(manifest,dict) and 'histimp.dat' in manifest and set(manifest)<=TARGETS,
            'Unrecognised migration journal')
    stage=safe(root/STAGE)
    for name,(before,after) in manifest.items():
        actual=digest(read(root,name))
        if actual==after:
            continue
        require(actual==before,'Current data changed. Retain your backup and check '+name)
        data=read(stage,name)
        require(data is not None and digest(data)==after,'Missing or damaged staged file: '+name)
        write_atomic(file_at(root,name),data)
        require(digest(read(root,name))==after,'Write verification failed')
    for name in manifest:
        file_at(stage,name).unlink(missing_ok=True)
    if stage.is_dir():
        stage.rmdir()
    file_at(root,LOCK).unlink()
    sync_dir(root)


def migrate(card,mode,report=print,dry_run=False):
    require(mode in ('history','full','delete','keep','resume'),'Unknown operation')
    if mode=='keep':
        report('Keeping the fresh start. Nothing changed.')
        return
    root,archive,marker=archive_for(card)
    if file_at(root,LOCK).exists():
        require(mode=='resume','Interrupted migration. Choose Resume first.')
        if not dry_run:
            resume(root)
            report('Migration completed.')
        else:
            report('An interrupted migration is waiting. Apply Resume to finish it.')
        return
    require(mode!='resume','No interrupted migration.')
    if mode=='delete':
        require(archive.is_dir(),'No archive found.')
        for i,name in enumerate(ARCHIVED):
            if u32(marker,4)&(1<<i) and not dry_run:
                file_at(archive,name).unlink(missing_ok=True)
        if not dry_run:
            sync_dir(archive)
        report('Archive deletion preview only.' if dry_run else 'Archived driving data deleted. Current drives kept.')
        return
    verify_archive(archive,marker)
    prior=read(root,'histimp.dat')
    if prior is not None:
        require(prior in (b'history',b'full'),'Unrecognised import receipt.')
        if prior==b'full' or mode=='history':
            report('Already imported. Nothing changed.')
            return
    require(not any(file_at(root,n).exists() for n in ('mobility.tmp','mobml.tmp','mobni.tmp')),
            'Pending model save. Start the car and shut it down fully before importing.')
    logs=[file_at(archive,n) for n in ('oldprev.dat','histprev.dat','history.dat')
          if u32(marker,4)&(1<<ARCHIVED.index(n))]
    outputs={} if prior else merge_history(root,archive,logs,report,u32(marker,4))
    if mode=='full':
        outputs.update(merge_pace(root,logs,report))
    if not outputs:
        report('No additional journeys fit in the current history.')
        return
    outputs['histimp.dat']=mode.encode()
    if dry_run:
        report('Preview only. Nothing written.')
        return
    stage=safe(root/STAGE)
    stage.mkdir(exist_ok=True)
    require(all(p.name in TARGETS|{'histwr.tmp'} for p in stage.iterdir()),'Unexpected staging contents')
    # Only unlocked, abandoned staging files can be discarded here.
    for path in stage.iterdir():
        file_at(stage,path.name).unlink()
    manifest={}
    for name,data in outputs.items():
        write_atomic(file_at(stage,name),data)
        manifest[name]=[digest(read(root,name)),digest(data)]
    write_atomic(file_at(root,LOCK),json.dumps(manifest).encode())
    resume(root)
    report('Migration complete. The original GPS logs remain in the archive.')
