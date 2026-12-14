#!/usr/bin/env python3
"""Read-only P0/P1 research: aggregate GPS replay and prequential class estimates.

Never writes mobility files, raw coordinates, timestamps, road IDs or per-trip
records. Legacy map-rebuild replay is unchanged. This is conditional on accepted
arcs, not a planned-route ETA benchmark or a native map-matcher parity claim.
"""
from __future__ import annotations
import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import statistics
import sys
import time
import replay_history as rh
import traversal_recovery as tr
import kinematic_recovery as kr

@dataclass(frozen=True)
class Observation:
    cls: int
    base_ds: int
    actual_ds: int
    covered_u: int
    total_u: int
    moving_ms: int
    slow_ms: int
    stopped_ms: int
    # Private in-memory pairing identity; never emitted by aggregate report.
    token: tuple = ()
    unknown_ms: int = 0
    # Durations are on observed portion only, never extrapolated to full arc.


def acquire(samples, packs, counts, *, continuity=False, recover_gaps=False, topologies=None, kinematic=None, strict_cache=None, turn_observer=None):
    """Legacy replay acceptance plus diagnostics and observed duration split.

    Samples are in recording order. Discontinuous/reversed timestamps reset
    tracking. Candidate retains the already matched arc only on a close tie.
    Midpoint speed proxy uses adjacent samples, not a causal delay label.
    """
    observations = []
    active = -1; pack = None; armed = done = False
    last_ms = last_u = first_ms = first_u = total = 0
    epoch = rh.MOB_UNKNOWN; key = 0; stop = None; prev_speed = 0
    durations = [0, 0, 0]; first_index = 0
    unknown_ms=0; stable=0; anchor=None; pending=False; previous_anchor=None
    if topologies is None:topologies={}
    def abandon(reason):
        nonlocal active, armed, done, stop, stable, anchor, pending, previous_anchor
        if armed and not done:
            counts['abandoned_' + reason] += 1
        active = -1; armed = done = False; stop = None; stable=0; anchor=None; pending=False; previous_anchor=None
    for sample_index,smp in enumerate(samples):
        counts['gps_samples'] += 1
        pk = rh.pick_pack(packs, smp.lat, smp.lon)
        if pk is None:
            counts['no_graph'] += 1; abandon('no_graph'); continue
        counts['graph_available'] += 1
        continuous = pk is pack and active >= 0 and 0 < smp.elapsed-last_ms <= 3000
        # For baseline reproduce the desktop replay's active arc on a gap.
        # Candidate must have a recent continuous match to retain it on a tie.
        hit = pk.snap(smp.lat, smp.lon, smp.mph10, smp.heading,
                      active if pk is pack else -1, diagnostics=counts,
                      retain_active=continuity and continuous, previous_along=last_u)
        strict=None
        if recover_gaps and smp.mph10>=32:
            strict=(strict_cache[sample_index][1] if strict_cache is not None else
                    pk.snap(smp.lat,smp.lon,smp.mph10,smp.heading,require_unique=True))
        fix=tr.Fix(*strict,smp.elapsed,smp.mph10,smp.epoch) if strict else None
        bridge=False
        gap=smp.elapsed-last_ms
        eligible=(recover_gaps and pk is pack and anchor is not None and stable>=2
                  and 0<gap<=tr.MAX_GAP_MS and anchor.ms==last_ms)
        if hit is None:
            counts['unmatched'] += 1
            if eligible:
                pending=True;counts['gap_pending_samples']+=1;continue
            abandon('unmatched');continue
        counts['matched'] += 1
        arc, along, length, _ = hit
        margin = max(5, min(20, length//8))
        had_gap=pending or gap>3000
        if recover_gaps and had_gap and eligible:
            counts['gap_attempts']+=1
            if fix is not None and strict==hit:
                following=None
                if kinematic in ('G5','G6') and strict_cache is not None and sample_index+1<len(samples):
                    next_pack,next_hit=strict_cache[sample_index+1];n=samples[sample_index+1]
                    if next_pack is pk and next_hit is not None:
                        following=tr.Fix(*next_hit,n.elapsed,n.mph10,n.epoch)
                if (kr.same_arc(kinematic,anchor,fix,previous_anchor,following) if kinematic else tr.same_arc(anchor,fix)):
                    bridge=True;counts['gap_same_arc_recovered']+=1
                elif fix.arc!=anchor.arc:
                    if pk not in topologies:topologies[pk]=tr.Topology(pk)
                    if turn_observer is not None:
                        next_fix=None
                        if strict_cache is not None and sample_index+1<len(samples):
                            np,nh=strict_cache[sample_index+1]; ns=samples[sample_index+1]
                            if np is pk and nh is not None:next_fix=tr.Fix(*nh,ns.elapsed,ns.mph10,ns.epoch)
                        turn_observer(pk,anchor,fix,previous_anchor,next_fix)
                    status,path=(kr.connecting_path(kinematic,topologies[pk],anchor,fix,previous_anchor,following)
                                 if kinematic else tr.connecting_path(topologies[pk],anchor,fix))
                    counts['turn_'+status]+=1
                    if path is not None:counts['turn_intermediate_arcs']+=len(path)-2
                else:counts['gap_same_arc_rejected']+=1
            else:counts['gap_endpoint_not_unique']+=1
        reason = ('region' if pk is not pack else 'arc_change' if active != arc else
                  'gap' if not (bridge or (not pending and 0 < gap <= 3000)) else
                  'regression' if along+20 < last_u else None)
        pending=False
        if reason is not None:
            abandon(reason)
            pack, active, total = pk, arc, length
            key = pk.traffic_key(arc); epoch = smp.epoch
            first_ms, first_u, first_index = smp.elapsed, along, sample_index
            durations = [0, 0, 0]; unknown_ms=0
            counts['tracking_starts'] += 1
            if not key: counts['entry_no_key'] += 1
            elif epoch == rh.MOB_UNKNOWN: counts['entry_unknown_epoch'] += 1
            elif along > margin: counts['entry_too_late'] += 1
            elif smp.mph10 < 32: counts['entry_low_speed'] += 1
            else: armed = True; counts['armed_starts'] += 1
        elif armed and not done:
            # Split the actual matched elapsed interval using mean endpoint
            # speed, <1 mph stationary, <3.2 mph creeping, otherwise moving.
            if bridge:unknown_ms+=gap
            else:
                speed = (prev_speed+smp.mph10)//2
                durations[2 if speed<10 else 1 if speed<32 else 0] += gap
        if smp.mph10 < 10:
            if stop is None: stop = smp.elapsed
            elif smp.elapsed-stop>600000 and armed and not done:
                counts['abandoned_long_stop'] += 1; armed = False
        else: stop = None
        if recover_gaps:
            if fix is not None and strict==hit and fix.d2<=tr.MAX_D2:
                stable=(stable+1 if anchor is not None and anchor.arc==fix.arc and
                        0<gap<=3000 and fix.along>=anchor.along and not bridge else 1)
                previous_anchor=anchor if stable>=2 else None
                anchor=fix
            else:stable=0;anchor=None;previous_anchor=None
        last_u,last_ms,prev_speed = along,smp.elapsed,smp.mph10
        if armed and not done and along+margin>=total and along>first_u:
            covered = along-first_u; elapsed = (smp.elapsed-first_ms)//100
            if covered<total*3//4: counts['exit_insufficient_coverage'] += 1; continue
            if not 10<=elapsed<=36000: counts['exit_elapsed_range'] += 1; continue
            ds = elapsed*total//covered
            if not 10<=ds<=36000: counts['exit_scaled_range'] += 1; continue
            # Never infer a speed split; cap the uncertain share of a recovered traversal.
            if unknown_ms and unknown_ms*3>smp.elapsed-first_ms:
                counts['gap_excess_unknown']+=1;continue
            done = True; counts['accepted_traversals'] += 1
            if unknown_ms:counts['accepted_with_gap']+=1
            b=pk.read_base(arc)
            if b is None: counts['class_missing_base'] += 1; continue
            cost,_,_,_,_,_,cls,flags=b
            c=0 if flags & rh.CPR_BASE_ROUNDABOUT else cls if 1<=cls<8 else -1
            if c<0 or not 20<=cost<=36000: counts['class_ineligible'] += 1; continue
            counts['class_observations'] += 1
            observations.append(Observation(c,cost,ds,covered,total,*durations,(key,first_index,sample_index),unknown_ms))
    abandon('session_end')
    return observations


class ClassModel:
    """Warm-only exact integer class estimator, configurable experimental caps."""
    def __init__(self, raw_cap=384, applied_cap=384):
        self.raw_cap=raw_cap; self.applied_cap=applied_cap
        self.ratios=[256]*8; self.counts=[0]*8
    def factor(self,c):
        n=min(32,self.counts[c]); q=(8*256+n*self.ratios[c])//(8+n) if self.counts[c]>=4 else 256
        return max(230,min(self.applied_cap,q))
    def predict(self,o):
        return max(1,(o.base_ds*self.factor(o.cls)+128)//256)
    def commit(self, observations):
        byclass=defaultdict(list)
        for o in observations:
            if len(byclass[o.cls])<200:
                byclass[o.cls].append(max(180,min(512,(o.actual_ds*256+o.base_ds//2)//o.base_ds)))
        for c,values in byclass.items():
            obs=(sum(values)+len(values)//2)//len(values); n=min(32,self.counts[c])
            self.ratios[c]=max(218,min(self.raw_cap,(self.ratios[c]*n+obs)//(n+1)))
            self.counts[c]=min(60000,self.counts[c]+1)


def compare(sessions, warmup, evaluate_on=None):
    models={'static':None,'original':ClassModel(),'wider_raw':ClassModel(512,384),'wider_both':ClassModel(512,512)}
    results={name:[] for name in models}
    for i,obs in enumerate(sessions):
        target=obs if evaluate_on is None else evaluate_on[i]
        for name,model in models.items():
            if i>=warmup and target:
                results[name].append([(model.predict(o) if model else o.base_ds)-o.actual_ds for o in target])
            if model: model.commit(obs)
    out={}
    for name,groups in results.items():
        errors=[e/10 for g in groups for e in g]; sums=[sum(g)/10 for g in groups]
        out[name]={'traversals':len(errors),'contributing_sessions':len(groups),
                   'mae_seconds':statistics.mean(map(abs,errors)) if errors else None,
                   'bias_seconds':statistics.mean(errors) if errors else None,
                   'session_subset_mae_seconds':statistics.mean(map(abs,sums)) if sums else None,
                   'session_subset_bias_seconds':statistics.mean(sums) if sums else None,
                   'median_absolute_error_seconds':statistics.median(map(abs,errors)) if errors else None}
        if models[name]: out[name]['final_support']=models[name].counts; out[name]['final_raw_q8']=models[name].ratios
    return out


def sha(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
    return h.hexdigest()


def record_structure(paths):
    """Check explicit session boundaries independently of the permissive rebuild reader.

    Missing ends are expected after interrupted drives. Samples or end markers
    without a preceding begin, unknown record types and invalid sample positions
    are not silently accepted by the strict research entry point.
    """
    counts=Counter({k:0 for k in ('begin_records','end_records','new_begin_before_end',
                   'sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')})
    active=False
    for path in paths:
        raw=path.read_bytes()
        usable=len(raw)-len(raw)%rh.REC_STRUCT.size
        for kind,_,_,lat,lon,_,_,_ in rh.REC_STRUCT.iter_unpack(raw[:usable]):
            if kind==rh.MOB_BEGIN:
                counts['begin_records']+=1
                if active:counts['new_begin_before_end']+=1
                active=True
            elif kind==rh.MOB_SAMPLE:
                if not active:counts['sample_without_begin']+=1
                if not rh.point_ok(lat,lon):counts['invalid_sample_position']+=1
            elif kind==rh.MOB_END:
                counts['end_records']+=1
                if not active:counts['end_without_begin']+=1
                active=False
            else:counts['unknown_record_kind']+=1
    counts['open_session_at_end']=int(active)
    return counts


def audit_legacy_models(mob_path=None, ml_path=None):
    """Read aggregate MOB1/MML1 metadata only; never seed evaluation from it."""
    out={}
    def checked(path,size,magic):
        data=path.read_bytes()
        if len(data)!=size+4 or rh.struct.unpack_from('<I',data)[0]!=magic or rh.fnv1a(data[:-4])!=rh.struct.unpack_from('<I',data,size)[0]:
            raise ValueError('legacy model size, magic or checksum mismatch')
        return data
    if mob_path is not None:
        data=checked(mob_path,rh.MOB_MODEL_SIZE,rh.MOB_MAGIC)
        _,serial,n,head=rh.struct.unpack_from('<4I',data)
        if n>rh.MOB_JOURNEYS or head>=rh.MOB_JOURNEYS or n>serial:raise ValueError('invalid MOB1 header')
        out['mobility']={'checksum_valid':True,'serial':serial,'journeys':n}
    if ml_path is not None:
        data=checked(ml_path,rh.MOB_ML_SIZE,rh.MOB_ML_MAGIC)
        _,ver,serial=rh.struct.unpack_from('<3I',data)
        if ver!=rh.MOB_ML_VER:raise ValueError('unsupported MML1 version')
        model=ClassModel(); rows=[]
        for c in range(8):
            q,n,cold,cn,_=rh.struct.unpack_from('<IHHHH',data,32+c*12)
            if not 180<=q<=512 or not 180<=cold<=512 or n>60000 or cn>60000:raise ValueError('invalid MML1 class statistics')
            model.ratios[c]=q;model.counts[c]=n
            rows.append({'class':c,'raw_q8':q,'journeys':n,'cold_q8':cold,'cold_journeys':cn,'warm_applied_q8':model.factor(c)})
        out['mobility_ml']={'checksum_valid':True,'serial':serial,'classes':rows}
    if 'mobility' in out and 'mobility_ml' in out:
        out['serial_difference']=out['mobility']['serial']-out['mobility_ml']['serial']
    return out


def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--history',type=Path,nargs='+',required=True,help='recording order, oldest file first')
    p.add_argument('--maps',type=Path,required=True,help='one CPR2 v5 file')
    p.add_argument('--manifest',type=Path,help='verify exact graph hash against build.json')
    p.add_argument('--region',help='region path in manifest, e.g. r0028')
    p.add_argument('--warmup',type=int,default=37)
    p.add_argument('--stored-mobility',type=Path,help='optional read-only MOB1 audit (never used to train)')
    p.add_argument('--stored-ml',type=Path,help='optional read-only MML1 audit (never used to train)')
    mode=p.add_mutually_exclusive_group()
    mode.add_argument('--continuity',action='store_true',help='experimental near-tie retention, not production')
    mode.add_argument('--paired-gap-recovery',action='store_true',help='experimental fixed-lag recovery compared on shared observations')
    mode.add_argument('--paired-gap-continuity',action='store_true',help='both experimental acquisition changes versus original on shared observations')
    mode.add_argument('--paired-continuity',action='store_true',help='both modes, evaluated on exact shared observations')
    p.add_argument('--masked-gap-check',action='store_true',help='compare hidden-fix predictions with full-data strict map-match reference')
    a=p.parse_args(argv)
    if a.warmup<0 or not a.maps.is_file() or any(not f.is_file() for f in a.history):p.error('require existing input files and nonnegative warmup')
    try:stored=audit_legacy_models(a.stored_mobility,a.stored_ml)
    except (OSError,ValueError) as exc:p.error(str(exc))
    graph_hash=sha(a.maps)
    if a.manifest:
        if not a.region:p.error('--manifest requires --region')
        entry=json.loads(a.manifest.read_text())['files'][a.region+'/route.cpr']
        if graph_hash!=entry['sha256'] or a.maps.stat().st_size!=entry['bytes']:p.error('graph hash or size does not match manifest')
    raw,valid,corrupt=rh.parse_history_files(a.history)
    trailing=sum(f.stat().st_size%rh.REC_STRUCT.size for f in a.history)
    # Fail closed for damaged research inputs; the legacy recovery tool is unaffected.
    if corrupt or trailing:p.error('corrupt or truncated record(s); repair or isolate before strict evaluation')
    structure=record_structure(a.history)
    if any(structure[k] for k in ('sample_without_begin','end_without_begin','unknown_record_kind','invalid_sample_position')):
        p.error('unexpected raw record structure; isolate or repair before strict evaluation')
    completed=[s for s in raw if s.completed]
    if a.warmup>=len(completed):p.error('warmup must leave a nonempty evaluation period')
    quality=Counter({k:0 for k in ('unknown_epoch_samples','nonincreasing_elapsed','gaps_over_3s','epoch_regressions')})
    for session in completed:
        for sample in session.samples:
            if sample.epoch==rh.MOB_UNKNOWN:quality['unknown_epoch_samples']+=1
        for x,y in zip(session.samples,session.samples[1:]):
            if y.elapsed<=x.elapsed:quality['nonincreasing_elapsed']+=1
            if y.elapsed-x.elapsed>3000:quality['gaps_over_3s']+=1
            if x.epoch!=rh.MOB_UNKNOWN and y.epoch!=rh.MOB_UNKNOWN and y.epoch<x.epoch:quality['epoch_regressions']+=1
    starts=[next((x.epoch for x in s.samples if x.epoch!=rh.MOB_UNKNOWN),None) for s in completed]
    quality['session_epoch_regressions']=sum(x is not None and y is not None and y<x for x,y in zip(starts,starts[1:]))
    packs=rh.discover_route_packs(a.maps); counts=Counter(); start=time.monotonic()
    paired=None; masked=None
    try:
        sessions=[acquire(s.samples,packs,counts,continuity=a.continuity) for s in completed]
        if a.paired_continuity or a.paired_gap_recovery or a.paired_gap_continuity:
            other_counts=Counter()
            candidate=[acquire(s.samples,packs,other_counts,continuity=a.paired_continuity or a.paired_gap_continuity,recover_gaps=a.paired_gap_recovery or a.paired_gap_continuity) for s in completed]
            common=[]
            for original,new in zip(sessions,candidate):
                # Exact identity and observed values, not just same road/class.
                lookup={o.token:o for o in new}
                common.append([o for o in original if lookup.get(o.token)==o])
            paired={'candidate_acquisition':dict(other_counts),
                    'candidate_unknown_ms':sum(o.unknown_ms for group in candidate for o in group),
                    'candidate_comparison':compare(candidate,a.warmup),
                    'common_traversals':sum(map(len,common)),
                    'baseline_only_traversals':sum(map(len,sessions))-sum(map(len,common)),
                    'candidate_only_traversals':sum(map(len,candidate))-sum(map(len,common)),
                    'original_on_common':compare(sessions,a.warmup,common),
                    'candidate_on_common':compare(candidate,a.warmup,common)}
        if a.masked_gap_check:
            mask_counts=Counter();topologies={}
            for session in completed:tr.masked_reference(session.samples,packs,mask_counts,topologies)
            masked=dict(mask_counts)
    finally:
        for pack in packs:pack.close()
    classes=[]
    for c in range(8):
        obs=[o for group in sessions for o in group if o.cls==c]
        ratios=[o.actual_ds/o.base_ds for o in obs]
        classes.append({'class':c,'traversals':len(obs),'contributing_sessions':sum(any(o.cls==c for o in g) for g in sessions),
                        'median_ratio':statistics.median(ratios) if ratios else None,
                        'observed_ms':{'moving':sum(o.moving_ms for o in obs),'slow':sum(o.slow_ms for o in obs),'stopped':sum(o.stopped_ms for o in obs)}})
    ratios=[o.actual_ds/o.base_ds for group in sessions for o in group]
    result={'schema':1,'scope':'completed-session desktop conditional class replay; not full route ETA or exact native matching',
            'graph_sha256':graph_hash,'manifest_verified':bool(a.manifest),'valid_records':valid,'corrupt_records':corrupt,'trailing_bytes':trailing,
            'stored_model_audit':stored,'record_structure':dict(structure),'raw_sessions':len(raw),'completed_sessions':len(completed),'all_gps_samples':sum(len(s.samples) for s in raw),
            'warmup_sessions':a.warmup,'evaluation_sessions':len(completed)-a.warmup,'continuity_candidate':a.continuity,
            'acquisition':dict(counts),'classes':classes,'median_ratio':statistics.median(ratios) if ratios else None,
            'at_or_above_1_5':sum(r>=1.5 for r in ratios),'at_or_above_2':sum(r>=2 for r in ratios),
            'comparison':compare(sessions,a.warmup),'quality':dict(quality),
            'paired_continuity':paired if a.paired_continuity else None, 'paired_gap_recovery':paired if a.paired_gap_recovery else None, 'paired_gap_continuity':paired if a.paired_gap_continuity else None, 'masked_gap_reference':masked,'elapsed_host_seconds':round(time.monotonic()-start,2)}
    print(json.dumps(result,indent=2,sort_keys=True));return 0

if __name__=='__main__':sys.exit(main())
