#!/usr/bin/env python3
"""P1.3 paired research replay and hidden-fix ablation; aggregate output only."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import statistics
import time
import evaluate_navigation as ev
import replay_history as rh
import traversal_recovery as tr
import kinematic_recovery as kr


def strict_matches(samples,packs):
    out=[]
    for s in samples:
        p=rh.pick_pack(packs,s.lat,s.lon)
        out.append((p,p.snap(s.lat,s.lon,s.mph10,s.heading,require_unique=True) if p and s.mph10>=32 else None))
    return out


def masks(samples,cache,counts,topologies,errors):
    # Reproduce H01 selection exactly; no candidate can select its own windows.
    ref=[(p,tr.Fix(*h,s.elapsed,s.mph10,s.epoch) if h and h[3]<=tr.MAX_D2 else None)
         for s,(p,h) in zip(samples,cache)]
    i=1
    while i+2<len(ref):
        p,a=ref[i];pp,prev=ref[i-1]
        if not a or not prev or p is not pp or prev.arc!=a.arc or a.along<prev.along or not 0<a.ms-prev.ms<=3000 or a.epoch<prev.epoch:
            i+=1;continue
        target=4000 if counts['G2']['windows']%2==0 else 8000
        j=i+1;last=a;seq=[a.arc];valid=True
        while j<len(ref):
            q,b=ref[j]
            if not b or q is not p or not 0<b.ms-last.ms<=3000 or b.epoch<last.epoch or (b.arc==last.arc and b.along+20<last.along):
                valid=False;break
            if seq[-1]!=b.arc:seq.append(b.arc)
            last=b
            if b.ms-a.ms>=target:break
            j+=1
        if not valid or j>=len(ref) or last.ms-a.ms>tr.MAX_GAP_MS or j<=i+1:
            i+=1;continue
        following=ref[j+1][1] if j+1<len(ref) and ref[j+1][0] is p else None
        kind='same' if a.arc==last.arc else 'turn'
        found=None; status=None
        if kind=='turn':
            if p not in topologies:topologies[p]=tr.Topology(p)
            topology=topologies[p];status,found=kr.paths(topology,a,last)
            base_status,base_path=tr.connecting_path(topology,a,last)
        else:base_path=(a.arc,) if tr.same_arc(a,last) else None
        for mode,c in counts.items():
            c['windows']+=1;c[kind+'_windows']+=1
            m=kr.motion(a,last,prev,following) if mode in ('G5','G6') else kr.motion(a,last)
            if mode!='G2' and m is not None:
                if m.contextual:c['contextual_windows']+=1
                if kind=='same' and tuple(seq)==(a.arc,):errors[mode].append(abs(m.centre-(last.along-a.along))*1.11)
            if mode=='G2':path=base_path
            elif kind=='same':path=(a.arc,) if kr.same_arc(mode,a,last,prev,following) else None
            else:
                st,path=kr.choose(mode,found,m) if status=='complete' else (status,None)
                c['turn_'+st]+=1
            if path is None:c[kind+'_abstain']+=1
            else:
                c[kind+'_accepted']+=1
                c[kind+('_agree' if tuple(seq)==path else '_disagree')]+=1
        i=j+1


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('history','maps','manifest'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--region',required=True);p.add_argument('--warmup',type=int,default=37)
    a=p.parse_args();start=time.monotonic()
    entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr'];digest=ev.sha(a.maps)
    if digest!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph manifest mismatch')
    raw,valid,corrupt=rh.parse_history_files([a.history]);structure=ev.record_structure([a.history])
    if corrupt or a.history.stat().st_size%rh.REC_STRUCT.size or any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):p.error('invalid history')
    sessions=[s for s in raw if s.completed]
    if not 0<=a.warmup<len(sessions):p.error('invalid warmup')
    packs=rh.discover_route_packs(a.maps)
    modes=('G0','G2C')+kr.MODES
    counts={m:Counter() for m in modes};groups={m:[] for m in modes};mc={m:Counter() for m in ('G2',)+kr.MODES};errors=defaultdict(list);topologies={}
    try:
        for session in sessions:
            samples=session.samples;cache=strict_matches(samples,packs)
            for mode in modes:
                groups[mode].append(ev.acquire(samples,packs,counts[mode],continuity=mode!='G0',recover_gaps=mode!='G0',topologies=topologies,kinematic=mode if mode in kr.MODES else None,strict_cache=cache))
            masks(samples,cache,mc,topologies,errors)
    finally:
        for pk in packs:pk.close()
    # Freeze evaluation to the original G0 observations even if a candidate
    # loses some; the target is independent of candidate acquisition.
    reference=groups['G0'];out={}
    for mode in modes:
        own=groups[mode];shared=0
        for old,new in zip(reference,own):
            lookup={o.token:o for o in new};shared+=sum(lookup.get(o.token)==o for o in old)
        out[mode]={'acquisition':dict(counts[mode]),'original_preserved':shared,'unknown_ms':sum(o.unknown_ms for g in own for o in g),'on_original':ev.compare(own,a.warmup,reference)}
    result={'schema':1,'graph_sha256':digest,'valid_records':valid,'completed_sessions':len(sessions),'warmup':a.warmup,'runs':out,'masked':{k:dict(v) for k,v in mc.items()},'same_reference_distance_error_m':{k:{'n':len(v),'mae':statistics.mean(v),'median':statistics.median(v)} for k,v in errors.items() if v},'elapsed_host_seconds':round(time.monotonic()-start,2),'scope':'Exploratory GPS-only; full-data matching reference, not surveyed truth; G3-G6 combined with G1 continuity; no turn times inferred; G7 unavailable'}
    print(json.dumps(result,indent=2,sort_keys=True))

if __name__=='__main__':main()
