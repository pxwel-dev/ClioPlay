#!/usr/bin/env python3
"""E04: fixed hierarchical ablations, aggregate-only chronological replay."""
import argparse,json,statistics as st
from collections import Counter
from pathlib import Path
import evaluate_navigation as ev
import replay_history as rh
import selected_acquisition as sa
import evaluate_kinematic as ek
import evaluate_pace_delay as ep
import evaluate_driving_estimator as e02
import pace_delay as pd
import hierarchical_estimator as he

def make_models(graph):
    models={'A0':None,'A3':ev.ClassModel(512,512),'A5-additive-capped':pd.SplitModel(additive=True),'A5-total-all-unbounded':pd.TotalModel()}
    for level in ('global','class','context','road'):
        for kind in ('total','low','stop'):
            models[f'A6-{kind}-{level}']=he.Hierarchy(graph,kind,level)
            models[f'A6-{kind}-{level}-capped']=he.Hierarchy(graph,kind,level,cap=True)
        models[f'A6-total-{level}-direct']=he.Hierarchy(graph,level=level,direct=True)
        models[f'A6-total-{level}-direct-capped']=he.Hierarchy(graph,level=level,cap=True,direct=True)
    return models

def evaluate(training,targets,graph):
    if len(training)!=len(targets) or len(training)<=ep.WARMUP:raise ValueError('invalid split')
    models=make_models(graph);errors={n:[] for n in models};events={n:[] for n,m in models.items() if isinstance(m,he.Hierarchy) and m.kind!='total'}
    for i,(obs,target) in enumerate(zip(training,targets)):
        for name,m in models.items():
            if i>=ep.WARMUP:
                errors[name].append([(m.predict(o) if m else o.base_ds)-o.actual_ds for o in target])
                if name in events:
                    for o in target:
                        if pd.split(o) is None:continue
                        _,p,d=m.components(o)
                        y=int(o.stopped_ms>0 or (m.kind=='low' and o.slow_ms>0))
                        events[name].append((p,y,d))
            if m:m.commit(obs)
    out={n:dict(pooled=e02.metrics(g),blocks=[e02.metrics(g[j:j+ep.BLOCK]) for j in range(0,len(g),ep.BLOCK)]) for n,g in errors.items()}
    for n,g in events.items():
        out[n]['event_diagnostic']=dict(n=len(g),observed_rate=st.mean(y for p,y,d in g) if g else None,mean_predicted_rate=st.mean(p for p,y,d in g) if g else None,brier=st.mean((p-y)**2 for p,y,d in g) if g else None)
    return out

def run(old,new,graph):
    common=[]
    for a,b in zip(old,new):
        by={o.token:o for o in b};common.append([o for o in a if by.get(o.token)==o])
    direct=[[o for o in g if not o.unknown_ms] for g in new]
    return {name:{label:evaluate(train,target,graph) for label,train in [('G0',old),('G2C-direct',direct),('G8e-T',new)]} for name,target in [('common',common),('selected',new)]}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('history','maps','manifest'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--region',required=True);a=p.parse_args()
    entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr'];h=ev.sha(a.maps)
    if h!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph mismatch')
    raw,valid,corrupt=rh.parse_history_files([a.history]);structure=ev.record_structure([a.history])
    if corrupt or a.history.stat().st_size%rh.REC_STRUCT.size or any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):p.error('invalid history')
    sessions=[s for s in raw if s.completed];packs=rh.discover_route_packs(a.maps);counts=Counter();old_counts=Counter();topologies={};old=[];new=[]
    try:
        if len(packs)!=1:p.error('one graph required for road identity scope')
        for s in sessions:
            r=sa.acquire_session(s.samples,packs,counts,strict_cache=ek.strict_matches(s.samples,packs),topologies=topologies)
            old.append(ev.acquire(s.samples,packs,old_counts));new.append(r.timing)
    finally:
        for pk in packs:pk.close()
    print(json.dumps(dict(schema=1,experiment='E04',graph_sha256=h,history_sha256=ev.sha(a.history),sessions=len(sessions),warmup=ep.WARMUP,block_size=ep.BLOCK,counts=dict(counts),original_counts=dict(old_counts),parameters=dict(priors=[8,8,4,4],mass_cap=32,stage_cap=200,base_duration_bins_ds=[50,150],neutral=[1,0,0],split='direct only; scaled target; low=creeping+stopped; stop=stopped; joint event-mass shrinkage; no unknown imputation',calendar='not used'),results=run(old,new,h)),indent=2,sort_keys=True,allow_nan=False))
if __name__=='__main__':main()
