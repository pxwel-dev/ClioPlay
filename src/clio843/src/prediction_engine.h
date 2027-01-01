/* Bounded route ETA pipeline. The production engine consumes the qualified
 * point estimate in presentation; CH and legacy diversion logic stay separate. */
#ifndef CLIO_PREDICTION_ENGINE_H
#define CLIO_PREDICTION_ENGINE_H
#include "predictive_eta.h"
#include "adaptive_robust.h"
#include "predictive_point.h"
#include "predictive_weather_sample.h"
#define PE_SLICE 64u
/* A stratum may represent multiple actual entry locations. Keep exact
 * per-group rounded correction sums for each of the existing three bins.
 * A cache-derived certificate must cover the entire bounding box and entry
 * time range before these sums can replace the directly sampled group. */
struct PeWxBin {u32 base,ds,support,point_base,point_ds,point_support;};
struct PeWxStratum {s32 minlat,maxlat,minlon,maxlon;u32 minentry,maxentry,n;struct PeWxBin bins[PR_WEATHER_BINS];};
static unsigned pr_forecast_stratum_bin(u32 now,u32 first,u32 last,const struct PeWxStratum*s);
static int pe_wx_sum(struct PeWxStratum*s,const struct PwGroup*g,int j2,int diagnostic){
 u32 entry=g->suffix+g->part;
 if(!s->n){s->minlat=s->maxlat=g->lat;s->minlon=s->maxlon=g->lon;s->minentry=s->maxentry=entry;}
 else{if(g->lat<s->minlat)s->minlat=g->lat;if(g->lat>s->maxlat)s->maxlat=g->lat;if(g->lon<s->minlon)s->minlon=g->lon;if(g->lon>s->maxlon)s->maxlon=g->lon;if(entry<s->minentry)s->minentry=entry;if(entry>s->maxentry)s->maxentry=entry;}
 s->n++;
 for(unsigned b=0;b<PR_WEATHER_BINS;b++)if(pr_weather_supported(&pr_state,g->cls,b)){
  if(j2&&!diagnostic)continue;
  struct PeWxBin*w=&s->bins[b];u32 ds=pr_scale(g->pred,pr_weather_factor(&pr_state,g->cls,b));
  if(diagnostic){w->base=pe_add(w->base,g->pred);w->ds=pe_add(w->ds,ds);w->support=pe_add(w->support,g->part);}
  if(!j2){w->point_base=pe_add(w->point_base,g->pred);w->point_ds=pe_add(w->point_ds,ds);w->point_support=pe_add(w->point_support,g->part);}
  if(w->base==PE_INF||w->ds==PE_INF||w->support==PE_INF||w->point_base==PE_INF||w->point_ds==PE_INF||w->point_support==PE_INF)return 0;
 }
 return 1;
}
static struct {
 struct PeResult result,work;
 u32 dp_work,dp_delay;
 struct PePoint point,point_work;
 struct PrFactors factors,robust_factors;
 u32 adaptive,adaptive_work,adaptive_support,adaptive_support_work,residual_revision;
 u32 robust,robust_work,robust_support,robust_support_work;
 int robust_abstain;
 u32 weather,weather_work,weather_support,weather_support_work,weather_queries,weather_generation;
 int weather_abstain,adaptive_abstain,weather_phase;
 struct PwSample weather_samples;struct PeWxStratum wx_strata[PW_CAP];unsigned weather_index,weather_reused;
 u32 graph,revision,session,model_count,nominal,arc,part,attempt_ms;
 int head,count,index,valid,running,attempted,have_arc,diagnostic;
} pe_runtime;
/* Shared prediction prerequisites. Active, preview and fork requests retain
 * their own route/geometry/lease gates; these predicates own only common facts. */
static int pe_model_available(void){return ni_history_enabled()&&!a6_purge_pending&&!a6_store_fault&&a6_runtime.ready;}
static int pe_model_current(void){return a6_runtime.generation==route_data_generation&&a6_runtime.region==atlas_route_region;}
static int pe_fix_fresh(u32 now){return gps.fix&&mob_rmc_fix&&now-mob_rmc_ms<=2500u;}
static int pe_weather_allowed(void){return !pref.weather_off&&!a7_purge_pending&&!a7_store_fault;}
static int pe_weather_current(u32 generation){return pe_weather_allowed()&&generation==pr_wx_generation;}
static int pe_identity_current(u32 graph,u32 revision,u32 session,u32 model){
 return graph==route_data_generation&&revision==traffic_route_revision&&session==mob_session_generation&&model==a6_runtime.model.nodes[0].count;
}
static void pe_invalidate(void){pe_runtime.running=pe_runtime.valid=0;}
/* Numeric reasons are a versioned diagnostic vocabulary, not a new gate. */
enum PeGate {PE_GATE_OK,PE_GATE_MODEL,PE_GATE_ROUTE,PE_GATE_FIX,PE_GATE_GEOMETRY,PE_GATE_REGION,PE_GATE_AVOID,PE_GATE_GRAPH,PE_GATE_LEASE,PE_GATE_IDENTITY,PE_GATE_SUPPORT,PE_GATE_TRIP,PE_GATE_REPAIR};
static enum PeGate pe_eligibility_reason(u32 now){
 if(!pe_model_available())return PE_GATE_MODEL;
 if(!routeok||atlas_probe||route_status!=R_READY)return PE_GATE_ROUTE;
 if(!pe_fix_fresh(now))return PE_GATE_FIX;
 if(route_n<=0||route_n>ROUTE_PATH_MAX||route_head<0||route_head>=route_n)return PE_GATE_GEOMETRY;
 if(atlas_ready&&atlas_owner(mob_rmc_point.lat,mob_rmc_point.lon)!=atlas_route_region)return PE_GATE_REGION;
 if(route_query_avoid_soft)return PE_GATE_AVOID;
 if(!pe_model_current())return PE_GATE_GRAPH;
 return PE_GATE_OK;
}
static int pe_eligible(u32 now){return pe_eligibility_reason(now)==PE_GATE_OK;}
/* Keep correction separate from the immutable contextual estimate.
 * A supported live or forecast model has priority on its own road. */
static u32 dp_part_delay(u32 arc,const struct CprBase*b,u32 part,u32 pred,int exact,int j2){
 if(!part||!exact||j2||!ni_history_enabled()||!dp.eligible||dp.drives<10||!b->cost||part>b->cost||
    (pe_weather_allowed()&&pr_weather_class(&pr_state,b->cls)))return 0;
 struct DpRoad*r=dp_find(traffic_key(arc,b),0);
 u32 full_pred=(u32)(((unsigned long long)pred*b->cost+part/2u)/part);
 u32 extra=dp_extra(r,full_pred,0);
 if(!extra)return 0;
 extra=route_cost_for_units(extra,part,b->cost);
 return extra<pred/8u?extra:pred/8u;
}
static int pe_flush(u32 now){
 if(!pe_runtime.have_arc)return 1;
 struct CprBase b;int ok=pe_runtime.arc!=ROUTE_NOARC&&route_read_base(pe_runtime.arc,&b);
 pe_runtime.have_arc=0;
 u32 suffix=pe_runtime.work.nominal,pred,robustpred;int has_j2,exact;
 if(!pe_point_group(&pe_runtime.work,&a6_runtime.model,a6_compat,ok?b.cls:8u,ok?b.cost:0u,pe_runtime.part,&pe_runtime.robust_factors,&pred,&robustpred,&has_j2,&exact))return 0;
 if(ok)pe_runtime.dp_work=pe_add(pe_runtime.dp_work,dp_part_delay(pe_runtime.arc,&b,pe_runtime.part,pred,exact,has_j2));
 /* Collect actual groups and exact per-bin candidate sums. On long routes,
  * reuse weather only with a cache-derived support certificate. */
 if(!pe_weather_current(pe_runtime.weather_generation))pe_runtime.weather_abstain=1;
 if(!pe_runtime.weather_abstain&&ok&&b.cls<8&&exact&&pr_weather_class(&pr_state,b.cls)){
  struct PwGroup g={suffix,pe_runtime.part,pred,route_lat[pe_runtime.index],route_lon[pe_runtime.index],b.cls};
  if(!pw_add(&pe_runtime.weather_samples,&g))pe_runtime.weather_abstain=1;
  else if(!pe_wx_sum(&pe_runtime.wx_strata[pw_bin(&pe_runtime.weather_samples,&g)],&g,has_j2,pe_runtime.diagnostic))pe_runtime.weather_abstain=1;
 }
 if(has_j2)pe_runtime.robust_support_work=pe_add(pe_runtime.robust_support_work,pe_runtime.part);
 pe_runtime.robust_work=pe_add(pe_runtime.robust_work,robustpred);if(pe_runtime.robust_work==PE_INF)pe_runtime.robust_abstain=1;
 if(pe_runtime.diagnostic){
  if(ok&&b.cls<8&&exact&&pe_runtime.factors.n[b.cls]){
   pred=pr_scale(pred,pe_runtime.factors.q[b.cls]);pe_runtime.adaptive_support_work=pe_add(pe_runtime.adaptive_support_work,pe_runtime.part);
  }
  pe_runtime.adaptive_work=pe_add(pe_runtime.adaptive_work,pred);if(pe_runtime.adaptive_work==PE_INF)pe_runtime.adaptive_abstain=1;
 }
 return 1;
}
/* Point ETA must not wait on optional weather queries. Publish it as soon
 * as nominal costs reconcile. A7 remains neutral until all selected groups
 * have been checked against the same still-current route snapshot. */
static void pe_publish_point(void){
 pe_runtime.result=pe_runtime.work;pe_runtime.dp_delay=pe_runtime.dp_work;
 int adok=pe_runtime.diagnostic&&!pe_runtime.adaptive_abstain&&pe_runtime.residual_revision==pr_session_revision;
 pe_runtime.adaptive=adok?pe_runtime.adaptive_work:pe_runtime.work.expected;pe_runtime.adaptive_support=adok?pe_runtime.adaptive_support_work:0;
 int rok=!pe_runtime.robust_abstain&&pe_runtime.residual_revision==pr_session_revision;
 pe_runtime.robust=rok?pe_runtime.robust_work:pe_runtime.work.expected;pe_runtime.robust_support=rok?pe_runtime.robust_support_work:0;
 pe_runtime.weather=pe_runtime.work.expected;pe_runtime.weather_support=0;
 pe_runtime.point=pe_runtime.point_work=(struct PePoint){pe_runtime.robust,pe_runtime.robust_support,0};
 pe_runtime.valid=1;
}
static void pe_publish_weather(void){
 int wxok=!pe_runtime.weather_abstain&&pe_runtime.residual_revision==pr_session_revision&&pe_weather_current(pe_runtime.weather_generation);
 pe_runtime.weather=wxok&&pe_runtime.diagnostic?pe_runtime.weather_work:pe_runtime.work.expected;pe_runtime.weather_support=wxok&&pe_runtime.diagnostic?pe_runtime.weather_support_work:0;
 pe_runtime.point=wxok&&!pe_runtime.robust_abstain&&pe_point_valid(&pe_runtime.point_work,&pe_runtime.result)?pe_runtime.point_work:(struct PePoint){pe_runtime.robust,pe_runtime.robust_support,0};
 pe_runtime.running=pe_runtime.weather_phase=0;
}
static void pe_weather_service(u32 now){
 if(!pe_weather_current(pe_runtime.weather_generation)||pe_runtime.residual_revision!=pr_session_revision)pe_runtime.weather_abstain=1;
 unsigned count=0;
 while(!pe_runtime.weather_abstain&&pe_runtime.weather_index<PW_CAP&&count<2){
  unsigned at=pe_runtime.weather_index++;const struct PwGroup*g=pw_at(&pe_runtime.weather_samples,at);if(!g)continue;
  if(g->suffix>pe_runtime.nominal||g->part>pe_runtime.nominal-g->suffix){pe_runtime.weather_abstain=1;break;}
  u32 ahead=(pe_runtime.nominal-g->suffix-g->part)/10u;
  int profile=pref.debug&&ni_history_enabled();u32 started=profile?s_now_ms():0;
  unsigned bin=PR_NO_WEATHER;const struct PeWxStratum*s=&pe_runtime.wx_strata[at];int reuse=0;
  if(pe_runtime.weather_samples.stratified&&s->n>1&&s->minentry<=s->maxentry&&s->maxentry<=pe_runtime.nominal){
   bin=pr_forecast_stratum_bin(now,(pe_runtime.nominal-s->maxentry)/10u,(pe_runtime.nominal-s->minentry)/10u,s);
   reuse=bin<PR_WEATHER_BINS;
  }
  if(!reuse)bin=pr_forecast_bin(now,ahead,g->lat,g->lon);count++;pe_runtime.weather_queries++;
  if(profile){ld_inc(LD_pe_wx_queries);ld_timing(LD_pe_wx_ms,LD_pe_wx_max_ms,started,s_now_ms());}
  if(reuse){
   const struct PeWxBin*w=&s->bins[bin];
   if(pe_runtime.point_work.ds<w->point_base){pe_runtime.weather_abstain=1;break;}
   if(pe_runtime.diagnostic){
    if(pe_runtime.weather_work<w->base){pe_runtime.weather_abstain=1;break;}
    pe_runtime.weather_work=pe_add(pe_runtime.weather_work-w->base,w->ds);pe_runtime.weather_support_work=pe_add(pe_runtime.weather_support_work,w->support);
    if(pe_runtime.weather_work==PE_INF||pe_runtime.weather_support_work==PE_INF){pe_runtime.weather_abstain=1;break;}
   }
   if(!pe_point_weather(&pe_runtime.point_work,w->point_support,w->point_base,w->point_ds,0)){pe_runtime.weather_abstain=1;break;}
   pe_runtime.weather_reused+=s->n-1u;if(profile){ld_inc(LD_pe_wx_certified);ld_add(LD_pe_wx_reused,s->n-1u);}
  }else if(pr_weather_supported(&pr_state,g->cls,bin)){
   int j2=pe_runtime.robust_factors.n[g->cls]!=0;
   if(!j2||pe_runtime.diagnostic){
    u32 corrected=pr_scale(g->pred,pr_weather_factor(&pr_state,g->cls,bin));
    if(corrected==PE_INF){pe_runtime.weather_abstain=1;break;}
    if(pe_runtime.diagnostic){
     if(pe_runtime.weather_work<g->pred){pe_runtime.weather_abstain=1;break;}
     pe_runtime.weather_work=pe_add(pe_runtime.weather_work-g->pred,corrected);
     pe_runtime.weather_support_work=pe_add(pe_runtime.weather_support_work,g->part);
     if(pe_runtime.weather_work==PE_INF||pe_runtime.weather_support_work==PE_INF)pe_runtime.weather_abstain=1;
    }
    if(!pe_point_weather(&pe_runtime.point_work,g->part,g->pred,corrected,j2))pe_runtime.weather_abstain=1;
   }
  }
 }
 if(pe_runtime.weather_abstain||pe_runtime.weather_index==PW_CAP||pe_runtime.weather_queries==pe_runtime.weather_samples.n)pe_publish_weather();
}
/* No stale snapshot can control the displayed ETA. Keep the baseline
 * independent so receipts and diversion comparisons remain meaningful. */
static int forecast_clock_current(u32 ms);
static enum PeGate pe_snapshot_reason(u32 now){
 if(atlas_future_cost||route_repair_active)return PE_GATE_REPAIR;
 enum PeGate gate=pe_eligibility_reason(now);if(gate!=PE_GATE_OK)return gate;
 if(!pe_runtime.valid||now-pe_runtime.attempt_ms>=15000u)return PE_GATE_LEASE;
 if(!pe_identity_current(pe_runtime.graph,pe_runtime.revision,pe_runtime.session,pe_runtime.model_count)||pe_runtime.head!=route_head||pe_runtime.count!=route_n||pe_runtime.nominal!=route_result_cost)return PE_GATE_IDENTITY;
 if(!pe_supported_route(&pe_runtime.result,route_result_cost))return PE_GATE_SUPPORT;
 return PE_GATE_OK;
}
static int pe_active_snapshot_detail(u32 now,u32*out,struct PePoint*detail){
 if(!out||pe_snapshot_reason(now)!=PE_GATE_OK)return 0;
 const struct PeResult*r=&pe_runtime.result;
 struct PePoint selected={r->expected,0,0};
 if(pe_runtime.residual_revision==pr_session_revision&&!pe_runtime.robust_abstain){
  /* J2 age is bounded by the 15s snapshot lease. A7 also requires an
   * unchanged forecast generation and currently trusted clock. */
  if(pe_runtime.robust&&pe_runtime.robust!=PE_INF)selected=(struct PePoint){pe_runtime.robust,pe_runtime.robust_support,0};
  if(pe_weather_current(pe_runtime.weather_generation)&&pe_point_valid(&pe_runtime.point,r)&&pe_runtime.point.ds&&(!pe_runtime.point.a7_support||forecast_clock_current(now)))selected=pe_runtime.point;
 }
 *out=selected.ds;if(detail)*detail=selected;return 1;
}
static void prediction_engine_service(u32 now){
 if(!history_locked)a6_privacy_service(now);
 if(!ni_history_enabled()){pe_invalidate();return;}
 if(!pe_eligible(now)){pe_invalidate();return;}
 /* Debug is an explicit opt-in. Turning it off stops comparator work even
  * mid-scan. Turning it on waits for a fresh complete diagnostic snapshot. */
 if(pe_runtime.diagnostic&&!pref.debug){
  pe_runtime.diagnostic=0;pe_runtime.adaptive=pe_runtime.weather=pe_runtime.result.expected;
  pe_runtime.adaptive_support=pe_runtime.weather_support=0;
 }
 u32 n=a6_runtime.model.nodes[0].count;
 if(!pe_identity_current(pe_runtime.graph,pe_runtime.revision,pe_runtime.session,pe_runtime.model_count)||pe_runtime.count!=route_n)pe_invalidate();
 /* Scan from destination backwards so normal forward progress in the
  * unscanned prefix does not restart a long route. Never reuse work if
  * the head has already consumed part of the scanned suffix. */
 if(pe_runtime.running){
  if(now-pe_runtime.attempt_ms>=60000u||(pe_runtime.weather_phase&&(route_head!=pe_runtime.head||route_result_cost!=pe_runtime.nominal))||route_head<pe_runtime.head||route_head>pe_runtime.index||(route_head==pe_runtime.head&&route_result_cost!=pe_runtime.nominal))pe_invalidate();
  else{pe_runtime.head=route_head;pe_runtime.nominal=route_result_cost;}
 }else if(pe_runtime.head!=route_head||pe_runtime.nominal!=route_result_cost)pe_invalidate();
 if(pe_runtime.valid&&pe_runtime.residual_revision!=pr_session_revision){pe_runtime.adaptive=pe_runtime.result.expected;pe_runtime.adaptive_support=0;pe_runtime.robust=pe_runtime.result.expected;pe_runtime.robust_support=0;pe_runtime.point=(struct PePoint){pe_runtime.result.expected,0,0};}
 if(pe_runtime.valid&&(!pe_weather_current(pe_runtime.weather_generation))){pe_runtime.weather=pe_runtime.result.expected;pe_runtime.weather_support=0;pe_runtime.point=(struct PePoint){pe_runtime.robust,pe_runtime.robust_support,0};}
 if(!pe_runtime.running){
  if(pe_runtime.attempted&&now-pe_runtime.attempt_ms<(pe_runtime.valid?5000u:2000u))return;
  pe_runtime.graph=route_data_generation;pe_runtime.revision=traffic_route_revision;pe_runtime.session=mob_session_generation;pe_runtime.head=route_head;pe_runtime.count=route_n;pe_runtime.nominal=route_result_cost;pe_runtime.model_count=n;pe_runtime.index=route_n-1;pe_runtime.work=(struct PeResult){0};pe_runtime.dp_work=0;pe_runtime.adaptive_work=pe_runtime.adaptive_support_work=0;pe_runtime.adaptive_abstain=0;pe_runtime.robust_work=pe_runtime.robust_support_work=0;pe_runtime.robust_abstain=0;pe_runtime.weather_work=pe_runtime.weather_support_work=pe_runtime.weather_queries=0;pe_runtime.weather_abstain=!pe_weather_allowed();pe_runtime.weather_phase=0;pe_runtime.weather_index=pe_runtime.weather_reused=0;memzero(pe_runtime.wx_strata,sizeof(pe_runtime.wx_strata));pw_begin(&pe_runtime.weather_samples,pe_runtime.nominal);pe_runtime.weather_generation=pr_wx_generation;pe_runtime.residual_revision=pr_session_revision;pe_runtime.diagnostic=pref.debug!=0;if(pe_runtime.diagnostic)pr_factors(&pr_state,now,&pe_runtime.factors);pr_robust_factors(&pr_state,now,&pe_runtime.robust_factors);pe_runtime.have_arc=0;pe_runtime.running=pe_runtime.attempted=1;pe_runtime.valid=0;pe_runtime.attempt_ms=now;
 }
 if(pe_runtime.weather_phase){pe_weather_service(now);return;}
 int profile=pref.debug&&ni_history_enabled();u32 started=profile?s_now_ms():0;
 for(unsigned i=0;i<PE_SLICE&&pe_runtime.index>pe_runtime.head;i++,pe_runtime.index--){
  int at=pe_runtime.index;u32 arc=route_seg_arc[at],part=route_seg_cost[at];
  if(pe_runtime.have_arc&&arc!=pe_runtime.arc&&!pe_flush(now)){pe_invalidate();return;}
  if(!pe_runtime.have_arc){pe_runtime.arc=arc;pe_runtime.part=0;pe_runtime.have_arc=1;}
  pe_runtime.part=pe_add(pe_runtime.part,part);if(pe_runtime.part==PE_INF){pe_invalidate();return;}
 }
 if(pe_runtime.index==pe_runtime.head){
  if(!pe_flush(now)||!pe_finish(&pe_runtime.work,pe_runtime.nominal)){pe_invalidate();return;}
  if(profile){ld_inc(LD_pe_scan_slices);ld_timing(LD_pe_scan_ms,LD_pe_scan_max_ms,started,s_now_ms());profile=0;}
  pe_runtime.weather_work=pe_runtime.work.expected;pe_runtime.weather_phase=1;pe_publish_point();pe_weather_service(now);
 }
 if(profile){ld_inc(LD_pe_scan_slices);ld_timing(LD_pe_scan_ms,LD_pe_scan_max_ms,started,s_now_ms());}
}
#endif
