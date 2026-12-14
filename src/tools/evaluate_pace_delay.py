#!/usr/bin/env python3
"""E03: paired acquisition, tail audit and pace/delay ablations; aggregate only."""
import argparse,json,math,statistics as st
from collections import Counter, defaultdict
from pathlib import Path
import evaluate_navigation as ev
import replay_history as rh
import selected_acquisition as sa
import evaluate_kinematic as ek
import evaluate_driving_estimator as e02
import driving_estimator as de
import pace_delay as pd

WARMUP=16; BLOCK=16

def evaluate(models,training,targets):
    errors={n:[] for n in models};rows=[]
    for i,(obs,target) in enumerate(zip(training,targets)):
        for name,m in models.items():
            if i>=WARMUP:
                es=[(m.predict(o) if m else o.base_ds)-o.actual_ds for o in target]
                errors[name].append(es)
                if name=='A3':rows.extend((i,o,e) for o,e in zip(target,es))
            if m:m.commit(obs)
    return ({n:{'pooled':e02.metrics(g),'blocks':[e02.metrics(g[j:j+BLOCK]) for j in range(0,len(g),BLOCK)]} for n,g in errors.items()},rows)

def audit(rows):
    def describe(rr):
        if not rr:return {'n':0}
        a=[abs(e)/10 for _,o,e in rr];ms=[sum((o.moving_ms,o.slow_ms,o.stopped_ms,o.unknown_ms)) for _,o,e in rr]
        total=sum(ms)
        return dict(n=len(rr),mae_s=st.mean(a),bias_s=st.mean(e/10 for _,o,e in rr),median_ae_s=st.median(a),rmse_s=st.mean(x*x for x in a)**.5,absolute_error_sum_s=sum(a),
                    ratio_median=st.median(o.actual_ds/o.base_ds for _,o,e in rr),coverage_mean=st.mean(o.covered_u/o.total_u for _,o,e in rr),
                    stationary_fraction=sum(o.stopped_ms for _,o,e in rr)/total if total else None,
                    unknown_fraction=sum(o.unknown_ms for _,o,e in rr)/total if total else None,
                    base_median_s=st.median(o.base_ds/10 for _,o,e in rr),actual_median_s=st.median(o.actual_ds/10 for _,o,e in rr),
                    extrapolation_mean_s=st.mean((o.actual_ds/10)*(1-o.covered_u/o.total_u) for _,o,e in rr))
    ranked=sorted(rows,key=lambda r:abs(r[2]),reverse=True);total=sum(abs(e) for _,o,e in rows)
    portion=defaultdict(list)
    for i,o,e in rows:portion[i].append(round(e*o.covered_u/o.total_u))
    # Descriptive proportional projection only: does not establish a true full-arc time.
    return_portion=e02.metrics(list(portion.values())) if portion else None
    return {'all':describe(rows),'blocks':[describe([r for r in rows if (r[0]-WARMUP)//BLOCK==i]) for i in range(3)],
            'road_classes':{str(c):describe([r for r in rows if r[1].cls==c]) for c in range(8)},
            'motion':{n:describe([r for r in rows if f(r[1])]) for n,f in [('stationary_observed',lambda o:o.stopped_ms>0),('no_stationary_observed',lambda o:o.stopped_ms==0),('recovered',lambda o:o.unknown_ms>0),('direct',lambda o:o.unknown_ms==0)]},
            'coverage':{n:describe([r for r in rows if f(r[1])]) for n,f in [('below_90pct',lambda o:o.covered_u*10<o.total_u*9),('at_least_90pct',lambda o:o.covered_u*10>=o.total_u*9)]},
            'top_errors':{str(k):{'summary':describe(ranked[:k]),'fraction_abs_error':sum(abs(e) for _,o,e in ranked[:k])/total if total else None} for k in (1,5,10)},
            'observed_portion_diagnostic':return_portion}

def prior_road_support(training,targets):
    # One verified graph input; road keys remain private, support is prior distinct journeys.
    seen=Counter(); buckets=Counter()
    for i,(g,t) in enumerate(zip(training,targets)):
        if i>=WARMUP:
            for o in t:
                n=seen[o.token[0]] if o.token else 0
                buckets['0' if n==0 else '1-2' if n<3 else '3-4' if n<5 else '5+']+=1
        seen.update({o.token[0] for o in g if o.token})
    return dict(buckets)

def run(original,selected):
    common=[]
    for old,new in zip(original,selected):
        by={o.token:o for o in new};common.append([o for o in old if by.get(o.token)==o])
    direct=[[o for o in g if not o.unknown_ms] for g in selected]
    result={}
    for label,targets in [('common',common),('selected',selected)]:
        acq={}
        for n,train in [('G0',original),('G2C-direct',direct),('G8e-T',selected)]:
            acq[n],_=evaluate({'A1':ev.ClassModel(),'A3':ev.ClassModel(512,512)},train,targets)
        models={'A0':None,'A3':ev.ClassModel(512,512),'A4a':de.Model(de.QUALITY),'A4a-relative':pd.QualityRelative(),
                'A5-ratio-capped':pd.SplitModel(), 'A5-additive-capped':pd.SplitModel(additive=True),
                'A5-ratio-unbounded':pd.SplitModel(cap=False),'A5-additive-unbounded':pd.SplitModel(additive=True,cap=False),
                'A5-total-direct-unbounded':pd.TotalModel(direct=True),'A5-total-all-unbounded':pd.TotalModel()}
        estimates,rows=evaluate(models,selected,targets)
        result[label]={'acquisition':acq,'estimator':estimates,'audit':audit(rows),'prior_road_support':prior_road_support(selected,targets)}
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('history','maps','manifest'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--region',required=True);a=p.parse_args()
    entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr'];h=ev.sha(a.maps)
    if h!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph mismatch')
    raw,valid,corrupt=rh.parse_history_files([a.history]);structure=ev.record_structure([a.history])
    if corrupt or a.history.stat().st_size%rh.REC_STRUCT.size or any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):p.error('invalid history')
    sessions=[s for s in raw if s.completed]
    if len(sessions)<=WARMUP:p.error('not enough completed sessions')
    packs=rh.discover_route_packs(a.maps);counts=Counter();old_counts=Counter();topologies={};old=[];new=[]
    try:
        for s in sessions:
            r=sa.acquire_session(s.samples,packs,counts,strict_cache=ek.strict_matches(s.samples,packs),topologies=topologies)
            old.append(ev.acquire(s.samples,packs,old_counts));new.append(r.timing)
    finally:
        for pk in packs:pk.close()
    print(json.dumps(dict(schema=1,experiment='E03',history_sha256=ev.sha(a.history),graph_sha256=h,sessions=len(sessions),warmup=WARMUP,block_size=BLOCK,counts=dict(counts),original_counts=dict(old_counts),
        split_policy='direct only; scaled moving/creeping/stopped components, no unknown imputation; equal journey support; neutral 8 prior; min4; cap32; capped predictions 230..512 Q8 equivalent; unbounded controls research only',
        training_counts={'G0':sum(map(len,old)),'G2C-direct':sum(not o.unknown_ms for g in new for o in g),'G8e-T':sum(map(len,new))},results=run(old,new)),indent=2,sort_keys=True,allow_nan=False))
if __name__=='__main__':main()
