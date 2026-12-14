#!/usr/bin/env python3
"""P2.1 aggregate-only chronological development evaluation, selected G8e."""
import argparse
from collections import Counter
import json
from pathlib import Path
import statistics as st
import evaluate_navigation as ev
import replay_history as rh
import evaluate_kinematic as ek
import selected_acquisition as sa
import driving_estimator as de
NAMES={0:'A3-parity',1:'A4a',2:'A4b',3:'A4ab',4:'A4c',5:'A4ac',6:'A4bc',7:'A4abc'}

def metrics(groups):
    errors=[x/10 for g in groups for x in g];sums=[sum(g)/10 for g in groups if g]
    return dict(traversals=len(errors),contributing_sessions=len(sums),
                mae_s=st.mean(map(abs,errors)) if errors else None,
                median_s=st.median(map(abs,errors)) if errors else None,
                bias_s=st.mean(errors) if errors else None,
                rmse_s=st.mean(x*x for x in errors)**.5 if errors else None,
                session_subset_mae_s=st.mean(map(abs,sums)) if sums else None)

def compare(training,targets,warmup=16,block_size=16):
    if len(training)!=len(targets) or not 0<=warmup<len(training) or block_size<1:raise ValueError('invalid chronological split')
    models={'A0':None,'A1':ev.ClassModel(),'A2':ev.ClassModel(512,384),'A3':ev.ClassModel(512,512),**{n:de.Model(f) for f,n in NAMES.items()}}
    errors={n:[] for n in models}
    for i,(obs,target) in enumerate(zip(training,targets)):
        for n,m in models.items():
            if i>=warmup:errors[n].append([(m.predict(o) if m else o.base_ds)-o.actual_ds for o in target])
            if m:m.commit(obs)
        assert all(models['A3'].factor(c)==models['A3-parity'].factor(c) for c in range(8))
    assert errors['A3']==errors['A3-parity']
    return {n:{'pooled':metrics(groups),'blocks':[metrics(groups[j:j+block_size]) for j in range(0,len(groups),block_size)]} for n,groups in errors.items()}

def duration_audit(groups):
    result=[]
    for name,obs in [('all',[o for g in groups for o in g]),('direct',[o for g in groups for o in g if not o.unknown_ms]),('recovered',[o for g in groups for o in g if o.unknown_ms])]:
        ms={k:sum(getattr(o,k+'_ms') for o in obs) for k in ('moving','slow','stopped','unknown')}
        result.append(dict(group=name,n=len(obs),observed_portion_ms=ms,quality_q8_mean=st.mean(de.quality(o) for o in obs) if obs else None))
    return result

def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('history','maps','manifest'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--region',required=True);a=p.parse_args(argv)
    entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr'];graph_hash=ev.sha(a.maps)
    if graph_hash!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph mismatch')
    raw,valid,corrupt=rh.parse_history_files([a.history]);structure=ev.record_structure([a.history])
    if corrupt or a.history.stat().st_size%rh.REC_STRUCT.size or any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):p.error('invalid history')
    sessions=[s for s in raw if s.completed]
    if len(sessions)<=16:p.error('need more than 16 completed sessions')
    packs=rh.discover_route_packs(a.maps);counts=Counter();original=Counter();topologies={};training=[];targets=[]
    try:
        for s in sessions:
            result=sa.acquire_session(s.samples,packs,counts,strict_cache=ek.strict_matches(s.samples,packs),topologies=topologies)
            old=ev.acquire(s.samples,packs,original);lookup={o.token:o for o in result.timing}
            targets.append([o for o in old if lookup.get(o.token)==o]);training.append(result.timing)
    finally:
        for pk in packs:pk.close()
    result=dict(schema=1,experiment='E02',acquisition=sa.SELECTED,history_sha256=ev.sha(a.history),graph_sha256=graph_hash,
                sessions=len(sessions),warmup=16,block_size=16,block_sessions=[min(16,len(sessions)-i) for i in range(16,len(sessions),16)],
                acquisition_counts=dict(counts),original_qualified=original['class_observations'],common_qualified=sum(map(len,targets)),timing_qualified=sum(map(len,training)),
                parameters=dict(quality='Q8 coverage times known duration fraction',robust='Q8 ratio winsorisation ±128 after >=4 journeys and mass>=1024',recency='245/256 per completed session',max_mass_q8=8192,prior_mass_q8=2048,minimum_journeys=4),
                common_targets=compare(training,targets),all_selected_targets=compare(training,training),duration_audit=duration_audit(training),
                interpretation='Reused D01; prequential development blocks, not independent or journey ETA; turn evidence not used for time learning')
    print(json.dumps(result,indent=2,sort_keys=True))
if __name__=='__main__':main()
