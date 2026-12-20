#!/usr/bin/env python3
"""One guided desktop installer; existing map/card engines remain authoritative."""
import argparse
import contextlib
import hashlib
import json
import os
import re
import struct
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from desktop_resources import user_data,read_path
from desktop_download import atomic_json,catalog,download
from desktop_cards import Folder,choose,revalidate,revalidate_folder

ROOT=Path(__file__).resolve().parents[1]
BUILDER=ROOT/'navigation-builder'
TOOLS=BUILDER/'tools'
sys.path.insert(0,str(TOOLS))

MENU = ('1. Fresh installation / replace maps\n2. Software-only update\n3. Build maps only\n'
        '4. Resume previous build\n5. Verify desktop tools\n6. Dependency setup instructions\nEnter. Exit')


@contextlib.contextmanager
def exclusive(path):
    """OS releases the advisory lock when the installer exits or crashes."""
    path.parent.mkdir(parents=True,exist_ok=True)
    with path.open('a+b') as f:
        f.seek(0,2)
        if not f.tell():f.write(b'\0');f.flush()
        f.seek(0)
        try:
            if os.name=='nt':
                import msvcrt
                msvcrt.locking(f.fileno(),msvcrt.LK_NBLCK,1)
            else:
                import fcntl
                fcntl.flock(f.fileno(),fcntl.LOCK_EX|fcntl.LOCK_NB)
        except OSError as e:raise RuntimeError('Another ClioPlay installer owns this workspace') from e
        try:yield
        finally:
            f.seek(0)
            if os.name=='nt':msvcrt.locking(f.fileno(),msvcrt.LK_UNLCK,1)
            else:fcntl.flock(f.fileno(),fcntl.LOCK_UN)


def version():return (ROOT/'VERSION').read_text(encoding='utf-8').strip()


def yes(prompt):return input(prompt+' [y/N] ').strip().lower() in ('y','yes')


def cmd(*args, **kwargs):
    return subprocess.run([str(a) for a in args],check=True,**kwargs)


def doctor(full=True):
    from update_card import verify_release
    verify_release(ROOT)
    print('Runtime release and bootstrap checks passed.')
    try:import psutil
    except ImportError:raise RuntimeError('psutil missing. Start the root installer to set up card discovery.')
    if not full:return
    print(f'{psutil.cpu_count(logical=False) or os.cpu_count()} physical/estimated CPU cores; '
          f'{psutil.virtual_memory().available/1024**3:.1f} GiB RAM available.')
    from native_helper import bundled_helper, find_compiler
    for tool in ('osmium',):
        if not shutil.which(tool):raise RuntimeError(f'{tool} not found; run the root installer with --setup.')
    if not any(shutil.which(x) for x in ('cabextract','7zz','7z','7za')):
        raise RuntimeError('CAB extractor not found; run the root installer with --setup.')
    if os.environ.get('CLIOPLAY_NATIVE_DIR'):
        for name in ('ch_preprocess','build_qadj'):bundled_helper(name,TOOLS/(name+'.cpp'))
    else:cmd(find_compiler(),'--version',stdout=subprocess.DEVNULL)
    cmd('osmium','--version',stdout=subprocess.DEVNULL)
    from importlib.metadata import version as package_version
    for requirement in (BUILDER/'requirements.txt').read_text(encoding='utf-8').splitlines():
        if '==' in requirement:
            name,wanted=requirement.split('==',1)
            if package_version(name)!=wanted:raise RuntimeError(f'Local dependency mismatch: {name}; run --setup')
    import shapely,shapefile,osmium,tzdata
    probe_osmium()
    extractor=next(shutil.which(x) for x in ('cabextract','7zz','7z','7za') if shutil.which(x))
    cmd(extractor,'--version' if Path(extractor).stem.lower()=='cabextract' else 'i',stdout=subprocess.DEVNULL)
    print('Desktop tools ready.')


def choose_maps(data):
    paths=[]
    while True:
        print('\nMap sources: 1. Download from Geofabrik  2. Existing .osm.pbf  3. Finish selection')
        mode=input('Select: ').strip()
        if mode=='3' or not mode:
            if not paths:raise ValueError('No maps selected')
            if len(paths)>1 and not yes('All extracts must use the same provider and snapshot. Continue?'):
                continue
            return paths
        if mode=='2':
            path=read_path(input('Path to .osm.pbf: ')).resolve()
            if not path.is_file() or not path.name.lower().endswith('.osm.pbf'):
                print('Select an existing .osm.pbf file.');continue
        elif mode=='1':
            entries=catalog()
            query=input('Search region/country: ').strip().casefold()
            if not query:continue
            hits=[x for x in entries if query in (x[0]+' '+x[1]).casefold()]
            if not hits:print('No matching regions.');continue
            if len(hits)>40:print('Too many matches; use a more specific search.');continue
            for i,(ident,name,_) in enumerate(hits,1):print(f' {i}. {name} ({ident})')
            selection=input('Select number, or Enter to cancel: ').strip()
            if not selection.isdecimal() or not 1<=int(selection)<=len(hits):continue
            ident,name,url=hits[int(selection)-1]
            if not yes(f'Download {name} to {data / "downloads"}?'):continue
            last=[0.0]
            def progress(done,total):
                now=time.monotonic()
                if now-last[0]>=2 or done==total:
                    print(f'\rDownloading {done/1e6:.0f} MB'+(f' / {total/1e6:.0f} MB' if total else ''),end='',flush=True)
                    last[0]=now
            path=download(url,data/'downloads',progress).resolve();print('\nMap download verified.')
        else:continue
        if path not in paths:paths.append(path)
        print('Selected:',', '.join(p.name for p in paths))


def load_session(data):
    try:
        obj=json.loads((data/'last-build.json').read_text(encoding='utf-8'))
        release=obj['version']
        if not isinstance(release,str) or not re.fullmatch(r'[0-9]+(?:\.[0-9]+){2,3}',release):return None
        paths=[Path(x) for x in obj['paths']]
        guidance=bool(obj['guidance'])
        if not paths or (not all(p.is_file() for p in paths) and not (workspace(data,paths,guidance,release)/'output'/'build.json').is_file()):return None
        return paths,guidance,release
    except (OSError,ValueError,KeyError,TypeError):return None


def workspace(data,paths,guidance,release=None):
    key=hashlib.sha256(json.dumps([release or version(),sorted(map(str,paths)),guidance],ensure_ascii=False).encode()).hexdigest()[:20]
    return data/'jobs'/key


def build(data,paths,guidance):
    job=workspace(data,paths,guidance);job.mkdir(parents=True,exist_ok=True)
    output=job/'output';work=job/'work';cache=data/'cache'
    print(f'Workspace: {job}\nFree space: {shutil.disk_usage(job).free/1e9:.1f} GB')
    # Advisory check; actual scratch size depends strongly on regional density.
    pbf_bytes=sum(p.stat().st_size for p in paths)
    if shutil.disk_usage(job).free<max(2*1024**3,2*pbf_bytes):
        raise RuntimeError('Not enough free workspace storage. Choose --data-dir on a larger local disk.')
    atomic_json(data/'last-build.json',{'version':version(),'paths':list(map(str,paths)),'guidance':guidance})
    command=[sys.executable,BUILDER/'build_navigation.py',*paths,'--output',output,'--work',work,'--cache',cache]
    if guidance:command.append('--guidance')
    # The builder validates source metadata and asks for coverage approval itself.
    cmd(*command)
    from install_nav import validate_bundle
    validate_bundle(output)
    return output


def resume_output(data, paths, guidance, previous_version=None):
    """Reuse checksum-valid bundles, including compatible output from a prior release."""
    from install_nav import validate_bundle
    candidates=[workspace(data,paths,guidance)/'output']
    if previous_version and previous_version!=version():
        candidates.append(workspace(data,paths,guidance,previous_version)/'output')
    for output in candidates:
        if not (output/'build.json').is_file():continue
        try:
            validate_bundle(output)
        except (OSError,ValueError,KeyError,TypeError,struct.error) as e:
            print('Previous output needs rebuilding: '+str(e))
        else:
            print('Reusing verified completed maps:',output)
            return output
    if not all(p.is_file() for p in paths):
        raise ValueError('Previous map sources are missing and completed output could not be verified. Select the sources again.')
    return build(data,paths,guidance)


def checked_target(target, protected=()):
    current=revalidate_folder(target) if isinstance(target,Folder) else revalidate(target)
    # Do not install over the publication, build workspace, or their ancestors.
    path=current.path.resolve()
    for item in (ROOT.parent,*protected):
        item=Path(item).resolve()
        if path==item or path in item.parents or item in path.parents:
            raise ValueError('Target must be separate from the extracted ClioPlay source and map workspace.')
    return current


def select_target(target=None, *, update=False, protected=()):
    """Retry a changed/disconnected selection instead of throwing away the map build."""
    while True:
        if target is None:target=choose(update=update)
        if target is None:return None
        try:return checked_target(target,protected)
        except (ValueError,OSError) as e:
            print('Target cannot be used: '+str(e));target=None


def install(data, output, target=None):
    from prepare_card import prepare
    from install_nav import install as write_card
    from update_card import verify_release
    verify_release(ROOT)
    protected=(data,output)
    target=select_target(target,protected=protected)
    if target is None:
        print('Verified maps retained. Use Resume previous build to install or export later.')
        return
    # Prepare firmware in the user-owned workspace, not on the card.
    with tempfile.TemporaryDirectory(prefix='runtime-',dir=data) as tmp:
        stage=Path(tmp);prepare(stage,cache=data/'cache')
        target=select_target(target,protected=protected)
        if target is None:
            print('Verified maps retained. Use Resume previous build to install or export later.')
            return
        folder=isinstance(target,Folder)
        if folder:
            print(f'\nExport folder: {target.path}, {target.free/1e9:.1f} GB free.')
            print('This prepares a complete installation for later copying; it does not install to an SD card.')
            if not yes('Write complete installation to this exact empty folder?'):return
        else:
            print(f'\nTarget: {target.selection or target.path} ({target.label}), {target.total/1e9:.1f} GB, {target.free/1e9:.1f} GB free.')
            print('Turn the car off. Existing files are backed up; preferences and pairings are retained.')
            if not yes('Install onto this exact card?'):return
        lock=user_data()/'card-locks'/(hashlib.sha256(str(target.path).encode()).hexdigest()+'.lock')
        with exclusive(lock):
            checked_target(target,protected)
            backup=write_card(output,target.path,stage)
        if folder:
            # Empty fresh exports have no original files to back up.
            if backup.is_dir() and not any(backup.iterdir()):backup.rmdir()
            print('Export complete:',target.path)
            print('Copy the CONTENTS of this folder to a compatible FAT32 SD-card root. Do not copy the enclosing folder.')
            print('For an existing ClioPlay card, prefer the normal installer to preserve its preferences and saved data.')
        else:
            print('Installation complete. Backup:',backup)
            print('Safely eject the card using your operating system before starting the car.')


def update(data=None):
    from update_card import run_update,install as write_update
    doctor(False)
    protected=(data,) if data is not None else ()
    target=select_target(update=True,protected=protected)
    if target is None:return
    run_update(target.path,True)
    folder=isinstance(target,Folder)
    if yes(f'Update software on {target.path} without rebuilding maps?'):
        lock=user_data()/'card-locks'/(hashlib.sha256(str(target.path).encode()).hexdigest()+'.lock')
        with exclusive(lock):
            checked_target(target,protected)
            backup=write_update(target.path,ROOT)
        print('Update complete. Software backup:',backup)
        if folder:print('Local card copy updated; no SD-card write was performed.')
        else:print('Safely eject the card before using it in the car.')


def probe_osmium():
    """Fail early on broken Unicode CLI or PyOsmium paths."""
    with tempfile.TemporaryDirectory(prefix='ClioPlay test Łódź ') as tmp:
        d=Path(tmp)
        xml=d/'map input.osm';pbf=d/'map Łódź.osm.pbf'
        xml.write_text('<?xml version="1.0" encoding="UTF-8"?><osm version="0.6" generator="ClioPlay-smoke"><node id="1" version="1" lat="52.0" lon="21.0"/><node id="2" version="1" lat="52.001" lon="21.001"/><way id="3" version="1"><nd ref="1"/><nd ref="2"/><tag k="highway" v="residential"/></way></osm>',encoding='utf-8')
        # Exercise the resolved path used by map and route builds. A bare
        # command hides the Windows PATHEXT spelling from osmium's dispatcher.
        from build_map import find_osmium
        executable=find_osmium()
        cmd(executable,'cat',xml,'-o',pbf)
        info=json.loads(subprocess.check_output([executable,'fileinfo','-e','-j',str(pbf)],text=True,encoding='utf-8'))
        if info['data']['count']['nodes']!=2 or info['data']['count']['ways']!=1:raise RuntimeError('Osmium PBF fixture mismatch')
        # Exercise the Python native extension using the same Unicode path.
        import osmium
        count = sum(1 for _ in osmium.FileProcessor(str(pbf)))
        if count != 3:
            raise RuntimeError(f'PyOsmium Unicode fixture mismatch: {count}')
        print('Osmium CLI and PyOsmium Unicode paths verified.')


def smoke():
    """Native routing and QAD7 parity fixture, independent of map/firmware servers."""
    doctor()
    with tempfile.TemporaryDirectory(prefix='ClioPlay test Łódź ') as tmp:
        d=Path(tmp);route=d/'route.cpr';qadj=d/'route.qadj'
        # Cover the platform-specific coastline import and file lock on
        # every desktop runner without downloading the global dataset.
        import build_ocean
        from builder_platform import cache_lock
        for _ in range(2):
            with cache_lock(d/'coastline.lock'):
                pass
        cmd(sys.executable,TOOLS/'build_route.py','--demo','--out',route,'--work',d/'scratch')
        cmd(sys.executable,TOOLS/'inspect_route.py',route)
        cmd(sys.executable,TOOLS/'build_qadj.py',route,qadj)
        cmd(sys.executable,TOOLS/'inspect_qadj.py',qadj,route)
        before=hashlib.sha256(qadj.read_bytes()).hexdigest()
        cmd(sys.executable,TOOLS/'build_qadj.py',route,qadj)
        if hashlib.sha256(qadj.read_bytes()).hexdigest()!=before:raise RuntimeError('Non-deterministic QAD7 replacement')
        print('CPR2_SHA256='+hashlib.sha256(route.read_bytes()).hexdigest())
        print('QAD7_SHA256='+before)
    print('Native smoke passed; real map/card and vehicle checks are still required.')


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--doctor',action='store_true');parser.add_argument('--self-test',action='store_true')
    parser.add_argument('--data-dir',type=Path,default=user_data())
    parser.add_argument('--sequential',action='store_true')
    parser.add_argument('--action',choices=('1','2','3','4','5'),help=argparse.SUPPRESS)
    args=parser.parse_args(argv)
    if args.sequential:os.environ['CLIOPLAY_PIPELINE']='0'
    else:os.environ.setdefault('CLIOPLAY_PIPELINE','1')
    try:
        if args.self_test:smoke();return 0
        if args.doctor:doctor();return 0
        if not sys.stdin.isatty():raise RuntimeError('Open the installer in an interactive terminal.')
        data=args.data_dir.expanduser().resolve();data.mkdir(parents=True,exist_ok=True)
        with exclusive(data/'installer.lock'):
            if not args.action:print(f'\nClioPlay {version()} · {sys.platform}\nWorkspace: {data}')
            while True:
                if not args.action:print(MENU)
                choice=args.action or input('Select: ').strip()
                if not choice:return 0
                if choice=='2':
                    update(data)
                    if args.action:return 0
                    continue
                if choice=='5':
                    doctor()
                    if args.action:return 0
                    continue
                if choice=='6':
                    from desktop_setup import instructions
                    instructions();continue
                if choice not in ('1','3','4'):continue
                doctor()
                target=None
                if choice=='1':
                    print('\nCheck your installation target before downloading or building maps.')
                    target=select_target(protected=(data,))
                    if target is None and not yes('Build maps anyway and choose a target afterwards?'):
                        if args.action:return 0
                        continue
                if choice=='4':
                    session=load_session(data)
                    if session is None:
                        print('No resumable selection for this version.')
                        if args.action:return 0
                        continue
                    paths,guidance,previous_version=session
                    print('Previous build version:',previous_version)
                    print('Previous sources:',*[str(p) for p in paths],sep='\n')
                    if not yes('Reuse this selection and any compatible completed maps?'):
                        if args.action:return 0
                        continue
                else:
                    paths=choose_maps(data);guidance=yes('Include optional highway sign / lane guidance data?')
                output=resume_output(data,paths,guidance,previous_version) if choice=='4' else build(data,paths,guidance)
                print('Verified maps:',output)
                if choice=='1' or (choice=='4' and yes('Install or export verified output?')):install(data,output,target)
                if args.action:return 0
    except (KeyboardInterrupt,EOFError):
        print('\nCancelled. Completed regional caches are retained. If card writing had started, review rollback and the card backup.');return 130
    except (OSError,ValueError,RuntimeError,ImportError,subprocess.CalledProcessError) as e:
        print(f'\nInstallation stopped: {e}\nRerun to reuse verified downloads and completed build stages.',file=sys.stderr);return 1

if __name__=='__main__':raise SystemExit(main())
