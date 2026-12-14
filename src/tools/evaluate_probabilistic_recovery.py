#!/usr/bin/env python3
"""RPTR ablation on fixed H01 windows and frozen G2C real gaps. Aggregate only."""
import argparse
from collections import Counter, defaultdict
import json, math, time
from pathlib import Path
import evaluate_navigation as ev
import evaluate_kinematic as ek
import replay_history as rh
import traversal_recovery as tr
import kinematic_recovery as kr
import probabilistic_recovery as pr


def masked_windows(samples,cache,c):
    # Reproduce H01 selection exactly, including alternating gap durations.
    ref=[(p,tr.Fix(*h,s.elapsed,s.mph10,s.epoch) if h and h[3]<=tr.MAX_D2 else None)
         for s,(p,h) in zip(samples,cache)]
    i=1
    while i+2<len(ref):
        p,a=ref[i];pp,prev=ref[i-1]
        if not a or not prev or p is not pp or prev.arc!=a.arc or a.along<prev.along or not 0<a.ms-prev.ms<=3000 or a.epoch<prev.epoch:
            i+=1;continue
        target=4000 if c['windows']%2==0 else 8000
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
        c['windows']+=1
        if a.arc==last.arc:c['same_windows']+=1
        else:
            c['turn_windows']+=1
            following=ref[j+1][1] if j+1<len(ref) and ref[j+1][0] is p else None
            yield p,a,last,prev,following,tuple(seq)
        i=j+1

class Evaluation:
    def __init__(self):
        self.topologies={};self.search=defaultdict(Counter);self.stats=defaultdict(Counter)
        self.scores=defaultdict(Counter);self.pair=Counter();self.masks=Counter();self.acquisition=Counter()
    def assess(self,kind,p,a,b,prev,following,ref=None):
        if p not in self.topologies:self.topologies[p]=pr.Topology(p)
        t=self.topologies[p]
        old_status,old=kr.paths(t,a,b)
        search={'legacy':pr.Search(old_status,old),'dfs':pr.enumerate_paths(t,a,b,pr.BASE,False,False),
                'pruned':pr.enumerate_paths(t,a,b,pr.BASE,True,True),
                'wide':pr.enumerate_paths(t,a,b,pr.WIDE,True,True)}
        for name,r in search.items():
            c=self.search[kind+'/'+name];c['windows']+=1;c[r.status]+=1
            c['states']+=r.states;c['edges']+=r.edges;c['pruned']+=r.pruned
            if r.reason:
                for reason in r.reason.split('+'):c['budget_'+reason]+=1
            if r.status=='complete':
                c['candidate_total']+=len(r.paths);c['max_candidates']=max(c['max_candidates'],len(r.paths));c['ambiguous']+=len(r.paths)>1
                if ref is not None:
                    c['reference_present' if ref in r.paths else 'reference_absent']+=1
                    if ref not in r.paths:
                        c['absent_ordered_subsequence' if any(pr.ordered_subsequence(ref,path) for path in r.paths) else 'absent_not_subsequence']+=1
        for x,y in [('legacy','pruned'),('dfs','pruned'),('pruned','wide')]:
            r,s=search[x],search[y]
            if r.status in ('complete','disconnected') and s.status in ('complete','disconnected'):
                self.pair[kind+'/'+x+'-'+y+'/both_complete']+=1
                if r.paths!=s.paths:self.pair[kind+'/'+x+'-'+y+'/mismatch']+=1
        m3=kr.motion(a,b);m5=kr.motion(a,b,prev,following)
        if m5 and m5.contextual:self.stats[kind]['contextual']+=1
        for name in ('pruned','wide'):
            r=search[name]
            if r.status!='complete':continue
            try:found={path:pr.features(t,path,d,a,b) for path,d in r.paths.items()}
            except (ValueError, OSError,ZeroDivisionError):
                self.stats[kind+'/'+name]['invalid_features']+=1;continue
            for mode in pr.MODES:
                w=pr.assign(mode,found,m3,m5);c=self.scores[kind+'/'+name+'/'+mode]
                c['eligible']+=1
                if not w:c['abstain']+=1;continue
                c['assigned']+=1;c['ambiguous']+=len(w)>1
                c['entropy_sum']-=sum(v*math.log(v) for v in w.values() if v>0)
                c['max_weight_sum']+=max(w.values());c['mass_error_max']=max(c['mass_error_max'],abs(1-sum(w.values())))
                occ=pr.occupancy(w);c['expected_dist_sum_m']+=sum(w[x]*found[x].distance*1.11 for x in w)
                c['expected_unique_arc_count_sum']+=sum(occ.values())
                pred=sum(w[x]*found[x].time_s for x in w)
                c['static_gap_time_absolute_error_sum_s']+=abs(pred-(b.ms-a.ms)/1000)
                if ref is None:continue
                mass=w.get(ref,0.);c['reference_mass_sum']+=mass;c['reference_zero_mass']+=mass==0
                c['compatible_mass_sum']+=sum(v for path,v in w.items() if pr.ordered_subsequence(ref,path))
                c['path_brier_sum']+=1-2*mass+sum(v*v for v in w.values())
                if mass>0:
                    c['positive_reference']+=1;c['positive_reference_nll_sum']-=math.log(mass)
                top=[x for x,v in w.items() if abs(v-max(w.values()))<=1e-12]
                c['top1_fractional_agreement_sum']+=(1/len(top) if ref in top else 0)
                # Fixed union of enumerated arcs and reference across weights.
                interior=(set().union(*map(set,found))|set(ref))-{a.arc,b.arc}
                if interior:
                    c['interior_windows']+=1
                    c['interior_brier_sum']+=sum((occ.get(x,0.)-(x in ref))**2 for x in interior)/len(interior)
                if len(found)>1:
                    c['multi_candidate_assigned']+=1;c['multi_candidate_reference_mass_sum']+=mass
                    c['multi_candidate_brier_sum']+=1-2*mass+sum(v*v for v in w.values())
    def result(self):
        scores={}
        for k,c in self.scores.items():
            s=dict(c);n=c['assigned'];positive=c['positive_reference'];multi=c['multi_candidate_assigned']
            if n:
                for key in ('entropy','max_weight','expected_dist','expected_unique_arc_count','static_gap_time_absolute_error'):
                    suffix='_sum_m' if key=='expected_dist' else '_sum_s' if key=='static_gap_time_absolute_error' else '_sum'
                    s[key+'_mean']=c[key+suffix]/n
                if k.startswith('masked/'):
                    for key in ('reference_mass','compatible_mass','path_brier','top1_fractional_agreement'):s[key+'_mean']=c[key+'_sum']/n
                    s['positive_reference_nll_mean']=c['positive_reference_nll_sum']/positive if positive else None
                    s['interior_brier_mean']=c['interior_brier_sum']/c['interior_windows'] if c['interior_windows'] else None
                    s['multi_candidate_reference_mass_mean']=c['multi_candidate_reference_mass_sum']/multi if multi else None
                    s['multi_candidate_brier_mean']=c['multi_candidate_brier_sum']/multi if multi else None
            scores[k]=s
        return {'search':{k:dict(v) for k,v in self.search.items()},'search_comparison':dict(self.pair),'diagnostics':{k:dict(v) for k,v in self.stats.items()},'scores':scores,'masked_windows':dict(self.masks),'frozen_acquisition':dict(self.acquisition)}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('history','maps','manifest'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--region',required=True);a=p.parse_args();start=time.monotonic()
    entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr'];digest=ev.sha(a.maps)
    if digest!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph manifest mismatch')
    raw,valid,corrupt=rh.parse_history_files([a.history]);structure=ev.record_structure([a.history])
    if corrupt or a.history.stat().st_size%rh.REC_STRUCT.size or any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):p.error('invalid history')
    sessions=[s for s in raw if s.completed];packs=rh.discover_route_packs(a.maps);e=Evaluation()
    try:
        for session in sessions:
            cache=ek.strict_matches(session.samples,packs)
            for win in masked_windows(session.samples,cache,e.masks):e.assess('masked',*win)
            ev.acquire(session.samples,packs,e.acquisition,continuity=True,recover_gaps=True,strict_cache=cache,
                       turn_observer=lambda *args:e.assess('real',*args))
    finally:
        for pk in packs:pk.close()
    result={'schema':1,'dataset':'D01/H01 reused development; no independent ground truth','graph_sha256':digest,'history_sha256':ev.sha(a.history),'valid_records':valid,'completed_sessions':len(sessions),'parameters':{'base':vars(pr.BASE),'wide':vars(pr.WIDE),'tau_s':pr.TAU_S,'distance_scale_m':pr.DISTANCE_SCALE_M,'turn_s':pr.TURN_S,'turn_deg':pr.TURN_DEG,'sharp_deg':pr.SHARP_DEG,'motion_scale':'existing G3/G5 tolerance, not calibrated SD'},'elapsed_host_seconds':round(time.monotonic()-start,2),**e.result()}
    print(json.dumps(result,indent=2,sort_keys=True))

if __name__=='__main__':main()
