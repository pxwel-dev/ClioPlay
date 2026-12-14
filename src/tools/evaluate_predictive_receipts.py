#!/usr/bin/env python3
"""Read one private native state.log; aggregate only, no writes or external I/O.
Primary and later adaptive/weather landmarks are separate cohorts, not independent trips.
Point-only v5 receipts; older experimental readers are archived.
"""
import argparse
import json
import re
import statistics
from pathlib import Path

KEYS=('nominal_ds','a6_ds','legacy_ds','supported_ds','context_ds','elapsed_ds')
EXTRA=('adaptive_ds','adaptive_support_ds','robust_ds','robust_support_ds','a7_ds','weather_support_ds','point_ds','point_j2_support_ds','point_a7_support_ds')
ROW=re.compile(r'PE (LATER )?RECEIPT v5'+''.join(fr' {key}=([0-9]+)' for key in KEYS+EXTRA)+r'\Z')

def evaluate(lines):
    rows=[];later=[];bad=issued=dropped=later_issued=later_dropped=0
    for line in lines:
        line=line.rstrip('\r\n')
        if line=='PE ISSUE v1': issued+=1;continue
        if line=='PE DROP v1': dropped+=1;continue
        if line=='PE LATER ISSUE v1': later_issued+=1;continue
        if line=='PE LATER DROP v1': later_dropped+=1;continue
        if not line.startswith(('PE RECEIPT ','PE LATER RECEIPT ')):continue
        m=ROW.fullmatch(line)
        if not m:bad+=1;continue
        try:v=list(map(int,m.groups()[1:]));is_later=bool(m[1])
        except ValueError:bad+=1;continue
        n,a,l,s,c,e=v[:6]
        if not(0<n<=0x7fffffff and 0<=a<=0x7fffffff and 0<=l<=0x7fffffff and 0<s<=n and 0<=c<=s and 0<=e<=864000):bad+=1;continue
        adapt,asup,robust,rsup,wx,wsup,point,pj,pw=v[6:]
        if any(not(0<=sup<=c and 0<=pred<=0x7fffffff and (sup or pred==a)) for pred,sup in ((adapt,asup),(robust,rsup),(wx,wsup))):bad+=1;continue
        if not(0<=pj<=rsup and 0<=pw<=wsup and pj+pw<=c and 0<=point<=0x7fffffff and (pj or pw or point==a) and (not pj or pj==rsup) and (not pj or pw or point==robust) and (pj or pw!=wsup or point==wx)):bad+=1;continue
        if is_later and not(asup or rsup or wsup):bad+=1;continue
        (later if is_later else rows).append(v)
    def metric(cohort,j):
        err=[(row[j]-row[5])/10 for row in cohort]
        return dict(n=len(err),mae_s=statistics.mean(map(abs,err)),bias_s=statistics.mean(err),median_abs_s=statistics.median(map(abs,err))) if err else dict(n=0,mae_s=None,bias_s=None,median_abs_s=None)
    def compare(cohort,j,sup):
        matched=[row for row in cohort if len(row)>sup and row[sup]]
        return dict(candidate=metric(matched,j),a6_same_receipts=metric(matched,1),mean_nominal_support_fraction=statistics.mean(row[sup]/row[0] for row in matched) if matched else None)
    def adaptive_intersection(cohort):
        matched=[row for row in cohort if row[7] and row[9]]
        return dict(a6=metric(matched,1),j1=metric(matched,6),j2=metric(matched,8))
    return {'schema':'PE-v5-point-aggregate','issued_in_log':issued,'dropped_in_log':dropped,'valid_completed_receipts':len(rows),'malformed_or_unsupported_receipts':bad,
            'nominal':metric(rows,0),'a6':metric(rows,1),'legacy':metric(rows,2),
            'adaptive':compare(rows,6,7),'robust':compare(rows,8,9),'adaptive_intersection':adaptive_intersection(rows),'a7':compare(rows,10,11),'integrated':metric(rows,12),'integrated_corrected':metric([r for r in rows if r[13] or r[14]],12),
            'later_landmark':dict(issued=later_issued,dropped=later_dropped,valid=len(later),adaptive=compare(later,6,7),robust=compare(later,8,9),adaptive_intersection=adaptive_intersection(later),a7=compare(later,10,11),integrated=metric(later,12)),
            'mean_nominal_cost_support_fraction':statistics.mean(row[3]/row[0] for row in rows) if rows else None,
            'mean_exact_context_cost_support_fraction':statistics.mean(row[4]/row[0] for row in rows) if rows else None,
            'limitations':['Single-log counts are not a durable transaction ledger; rotation, opt-out, shutdown and incomplete arrivals may remove or omit records.', 'Receipts are selected comparable single-leg predictions from issue time, not necessarily trip departure; no independent journey grouping or calibration claim.', 'Later landmarks overlap primary arrivals; never pool as independent journeys. Candidate metrics use the same supported receipt subset as their A6 comparator.', 'Do not concatenate overlapping logs or treat repeated route revisions as independent.', 'A6 uses neutral weather; legacy may include existing weather/calibration penalties. Integrated candidate prefers J2 on supported groups, otherwise A7; no compounding. Alternative comparators remain separate.']}

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);a=p.parse_args()
    with a.log.open(encoding='utf-8',errors='replace') as f: result=evaluate(f)
    print(json.dumps(result,indent=2,allow_nan=False))
if __name__=='__main__':main()
