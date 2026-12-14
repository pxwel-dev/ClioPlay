/* Standalone policy foundation for future integration. This module does NOT
 * activate guidance by itself. ARM-friendly integer math, no libc or heap. */
#ifndef CLIO_NAV_CONFIDENCE_H
#define CLIO_NAV_CONFIDENCE_H
#define NI_BP 10000u
enum NiAction { NI_DESTINATION, NI_TRAFFIC, NI_USUAL, NI_STOP, NI_PARKING, NI_FAVOURITE };
enum NiMode { NI_MANUAL, NI_ASSISTED, NI_INTELLIGENT };
enum NiDecision { NI_SILENT, NI_TIMED, NI_PASSIVE, NI_AUTOMATIC };
struct NiEvidence {
 unsigned weight, total_weight, unknown_weight, runner_up;
 unsigned long long weight_sq;
 unsigned visits, days;
};
/* Bounded binary division with no 64-bit divide. Inputs <= 64-bit; avoid
 * overflow when comparing numerator*scale by working with a remainder. */
static inline unsigned ni_ratio_bp(unsigned long long n,unsigned long long d){
 if(!d)return 0;
 if(n>=d)return NI_BP;
 /* Long division computes a
  * Q16 ratio without overflowing even at UINT64_MAX. */
 unsigned q=0;
 for(unsigned i=0;i<16;i++){
  q<<=1;
  if(n>=d-n){n-=d-n;q|=1u;}else n+=n;
 }
 return (q*NI_BP+32768u)>>16;
}
static inline unsigned ni_raw_confidence(const struct NiEvidence*e){
 return ni_ratio_bp(e->weight,(unsigned long long)e->total_weight+e->unknown_weight);
}
static inline int ni_ess_at_least(const struct NiEvidence*e,unsigned required){
 if(!required||required>512u||!e->weight_sq)return 0;
 unsigned long long square=(unsigned long long)e->weight*e->weight, sum=0;
 for(unsigned i=0;i<required;i++){if(e->weight_sq>square-sum)return 0;sum+=e->weight_sq;}
 return 1;
}
struct NiReliability { unsigned correct, evaluated; };
/* Beta(1,1) posterior mean. This is NOT a confidence bound. The policy
 * requires a separately validated calibration gate and sample minimum. */
static inline unsigned ni_reliability_mean(const struct NiReliability*r){
 if(r->correct>r->evaluated)return 0;
 return ni_ratio_bp((unsigned long long)r->correct+1,(unsigned long long)r->evaluated+2);
}
struct NiProposal {
 enum NiAction action; enum NiMode mode;
 struct NiEvidence evidence; unsigned confidence_bp, calibrated_bp, calibration_n;
 int valid, feature_enabled, auto_enabled, stable, calibration_valid;
 int explicit_conflict, rejected, fresh_fix, departed, legal, notice_ok, extra_hazards;
 int benefit_valid; unsigned predicted_saving_ds, uncertainty_ds, remaining_ds, extra_ds;
};
static inline unsigned ni_robust_saving(unsigned saving,unsigned uncertainty){
 unsigned long long penalty=(unsigned long long)uncertainty+(uncertainty+1ull)/2ull;
 return penalty>=saving?0:saving-(unsigned)penalty;
}
/* Reasons describe the first failed policy group, not every upstream gate. */
enum NiDecisionReason {NI_REASON_NOT_EVALUATED,NI_REASON_MODE,NI_REASON_ACTION,NI_REASON_BASIC,NI_REASON_ROUTE_SAFETY,NI_REASON_BENEFIT,NI_REASON_MANUAL_ONLY,NI_REASON_AUTO_PREREQUISITES,NI_REASON_CONFIDENCE,NI_REASON_EVIDENCE,NI_REASON_ROBUST_BENEFIT,NI_REASON_AUTOMATIC};
static inline enum NiDecision ni_decide_detail(const struct NiProposal*p,enum NiDecisionReason*reason){
#define NI_RETURN(value,why) do{if(reason)*reason=why;return value;}while(0)
 int route=p->action==NI_TRAFFIC||p->action==NI_USUAL;
 if(p->mode!=NI_ASSISTED&&p->mode!=NI_INTELLIGENT)NI_RETURN(NI_SILENT,NI_REASON_MODE);
 if(p->action<NI_DESTINATION||p->action>NI_FAVOURITE)NI_RETURN(NI_SILENT,NI_REASON_ACTION);
 if(!p->feature_enabled||!p->valid||p->explicit_conflict||p->rejected||p->confidence_bp<7000u||p->confidence_bp>NI_BP)NI_RETURN(NI_SILENT,NI_REASON_BASIC);
 if(route&&(!p->legal||!p->fresh_fix||!p->notice_ok||!p->benefit_valid))NI_RETURN(NI_SILENT,NI_REASON_ROUTE_SAFETY);
 if(p->action==NI_TRAFFIC&&(!p->remaining_ds||p->predicted_saving_ds<1200u||p->predicted_saving_ds<(p->remaining_ds+9ull)/10ull))NI_RETURN(NI_SILENT,NI_REASON_BENEFIT);
 if(p->action==NI_USUAL&&p->extra_ds>1200u)NI_RETURN(NI_SILENT,NI_REASON_BENEFIT);
 enum NiDecision fallback=route?NI_PASSIVE:NI_TIMED;
 if(p->action!=NI_DESTINATION&&!route)NI_RETURN(fallback,NI_REASON_MANUAL_ONLY);
 if(p->mode!=NI_INTELLIGENT||!p->auto_enabled||!p->stable||!p->calibration_valid||p->calibration_n<30u||!p->fresh_fix||!p->legal)NI_RETURN(fallback,NI_REASON_AUTO_PREREQUISITES);
 unsigned threshold=p->action==NI_DESTINATION?9500u:9000u;
 if(p->calibrated_bp<threshold||p->calibrated_bp>NI_BP||p->confidence_bp<threshold)NI_RETURN(fallback,NI_REASON_CONFIDENCE);
 if(p->action==NI_DESTINATION){
  if(!p->departed||p->evidence.visits<8u||p->evidence.days<5u||!ni_ess_at_least(&p->evidence,6u))NI_RETURN(fallback,NI_REASON_EVIDENCE);
  unsigned long long w=p->evidence.weight,r=p->evidence.runner_up,t=p->evidence.total_weight;
  if(!t||w<r||(w-r)*4u<t)NI_RETURN(fallback,NI_REASON_EVIDENCE);
 }else if(p->action==NI_TRAFFIC){
  unsigned robust=ni_robust_saving(p->predicted_saving_ds,p->uncertainty_ds);
  if(p->evidence.visits<8u||p->evidence.days<5u||p->extra_hazards||robust<1800u||robust<(p->remaining_ds+9ull)/10ull)NI_RETURN(fallback,NI_REASON_ROBUST_BENEFIT);
 }else{
  if(p->evidence.visits<5u||p->evidence.days<3u||p->extra_hazards||!p->remaining_ds||p->extra_ds>600u||p->extra_ds>p->remaining_ds/20u)NI_RETURN(fallback,NI_REASON_ROBUST_BENEFIT);
 }
 NI_RETURN(NI_AUTOMATIC,NI_REASON_AUTOMATIC);
#undef NI_RETURN
}
static inline enum NiDecision ni_decide(const struct NiProposal*p){return ni_decide_detail(p,0);}

#endif
