#!/usr/bin/env python3
"""E05: frozen G8e aggregate-gap residual learning, prequential development."""
import argparse,json,statistics as st
from collections import Counter
from pathlib import Path
import evaluate_navigation as ev
import replay_history as rh
import selected_acquisition as sa
import evaluate_kinematic as ek
import evaluate_driving_estimator as e02
import hierarchical_estimator as he
import latent_gap_estimator as lg


def run(training,targets,gaps,graph):
    models={}
    for kind,level in [('total','context'),('total','road'),('low','road')]:
        name=f'A6-{kind}-{level}-capped'
        models[name]=he.Hierarchy(graph,kind,level,cap=True)
        for mode in ('weighted','uniform','unique'):
            for residual_level in ('global','class'):
                models[f'{name}+L-{mode}-{residual_level}']=lg.Residual(he.Hierarchy(graph,kind,level,cap=True),mode,residual_level)
    models['A3']=ev.ClassModel(512,512)
    errors={n:[] for n in models}
    for i,(obs,target,gs) in enumerate(zip(training,targets,gaps)):
        for n,m in models.items():
            if i>=16:errors[n].append([m.predict(o)-o.actual_ds for o in target])
            if isinstance(m,lg.Residual):m.commit(obs,gs)
            else:m.commit(obs)
    return {n:dict(pooled=e02.metrics(g),blocks=[e02.metrics(g[i:i+16]) for i in range(0,len(g),16)],**(dict(gap_sessions=models[n].sessions,trained_gaps=models[n].gaps,final_residual_by_class=models[n].coef) if isinstance(models[n],lg.Residual) else {})) for n,g in errors.items()}


def diagnostic(gaps):
    class Static:
        @staticmethod
        def predict(o):return o.base_ds
    result={}
    for label,selected in [('all',[g for group in gaps for g in group]),('unique',[g for group in gaps for g in group if len(g.paths)==1]),('ambiguous',[g for group in gaps for g in group if len(g.paths)>1])]:
        result[label]={}
        for mode in ('weighted','uniform'):
            rows=[lg.exposure(g,Static(),mode) for g in selected]
            ratios=[y+1 for x,y in rows if x is not None]
            result[label][mode]=dict(n=len(ratios),mean_elapsed_to_static=st.mean(ratios) if ratios else None,median_elapsed_to_static=st.median(ratios) if ratios else None,below_static=sum(r<1 for r in ratios),mean_gap_s=st.mean(g.elapsed_ds/10 for g in selected) if selected else None)
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('history','maps','manifest'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--region',required=True);a=p.parse_args()
    entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr'];h=ev.sha(a.maps)
    if h!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph mismatch')
    raw,valid,corrupt=rh.parse_history_files([a.history]);structure=ev.record_structure([a.history])
    if corrupt or a.history.stat().st_size%rh.REC_STRUCT.size or any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):p.error('invalid history')
    sessions=[s for s in raw if s.completed];packs=rh.discover_route_packs(a.maps);counts=Counter();original=Counter();audit=Counter();topologies={};training=[];common=[];gaps=[]
    try:
        if len(packs)!=1 or len(sessions)<=16:p.error('one graph and >16 sessions required')
        for s in sessions:
            r=sa.acquire_session(s.samples,packs,counts,strict_cache=ek.strict_matches(s.samples,packs),topologies=topologies)
            old=ev.acquire(s.samples,packs,original);lookup={o.token:o for o in r.timing}
            common.append([o for o in old if lookup.get(o.token)==o]);training.append(r.timing)
            gaps.append(lg.prepare(s.samples,r.timing,r.turns,audit))
    finally:
        for pk in packs:pk.close()
    out=dict(schema=1,experiment='E05',graph_sha256=h,history_sha256=ev.sha(a.history),sessions=len(sessions),warmup=16,block_size=16,acquisition_counts=dict(counts),gap_audit=dict(audit),eligible_gap_sessions=sum(bool(g) for g in gaps),gap_diagnostic=diagnostic(gaps),parameters=dict(ridge=lg.RIDGE,coefficient_bound=lg.BOUND,residual_clip=1,weights='frozen G8e / uniform on same candidates / unique only',overlap='exclude positive intersection with any accepted timing or earlier accepted gap',constraint='one normalized expected partial-path residual per gap; equal journey weight; prior-session base model; no per-road time labels'),results={n:run(training,t,gaps,h) for n,t in [('common',common),('selected',training)]})
    print(json.dumps(out,indent=2,sort_keys=True,allow_nan=False))
if __name__=='__main__':main()
