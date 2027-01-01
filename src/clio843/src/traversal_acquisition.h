/* Shared GPS traversal acquisition: validated candidate geometry, selected
 * timing recovery, direct-only calibration and optional comparative diagnostics. */
#ifndef CLIO_TRAVERSAL_ACQUISITION_H
#define CLIO_TRAVERSAL_ACQUISITION_H
/* Match a continuous traversal, not instantaneous speeds. An entire
 * directed base arc must be observed from near its entrance to near its
 * exit. Reject ambiguous parallel roads and GPS discontinuities. */
/* Direct-only calibration evidence is intentionally distinct from recovered
 * timing. Both consume the same heading-compatible candidate list. */
static struct DirectTraversal {u32 dp_class,dp_round;u32 arc,key,epoch,first_ms,last_ms,first_u,last_u,total,stop_ms;int region,armed,done;} direct_traversal={.arc=ROUTE_NOARC,.region=-2};
static u32 traffic_un_cong_ms=0,traffic_un_cong_arc=ROUTE_NOARC;
#include "traversal_recovery.h"
#include "g2c_acquisition.h"
#include "trajectory_recovery.h"
static void traffic_tracking_reset(void){ni_route_match_unique=0;direct_traversal.arc=ROUTE_NOARC;direct_traversal.armed=direct_traversal.done=0;direct_traversal.stop_ms=0;traffic_un_cong_ms=0;traffic_un_cong_arc=ROUTE_NOARC;}
static void traffic_learning_reset(void){g8_runtime_reset();tg_reset();g2c_reset();traffic_tracking_reset();
 pr_wx_entry.valid=0;
}
static int traffic_heading_delta(int a,int b){int d=a-b;if(d<0)d=-d;return d>180?360-d:d;}
static void traffic_learn_sample(void){
 ld_inc(LD_learn_calls);
 if(!pref.debug&&tg_shadow.stable)tg_reset();
 int graph_available=mob_started&&routeok&&!atlas_probe;
 int region_valid=graph_available&&(!atlas_ready||atlas_owner(mob_rmc_point.lat,mob_rmc_point.lon)==atlas_route_region);
 a6_runtime_context(route_data_generation,atlas_route_region,mob_session_generation,!region_valid?A6_CONTEXT_INVALID:route_status==R_CALC?A6_CONTEXT_PAUSED:A6_CONTEXT_READY);
 int prev_unique=ni_route_match_unique;ni_route_match_unique=0;
 if(!mob_started||!routeok||atlas_probe||route_status==R_CALC){
  if(!mob_started)ld_inc(LD_not_started);else if(!routeok)ld_inc(LD_graph_missing);else if(atlas_probe)ld_inc(LD_atlas_probe);else ld_inc(LD_route_calculating);
  if(direct_traversal.armed&&!direct_traversal.done)ld_inc(LD_abandon_graph);traffic_learning_reset();return;
 }
 if(!region_valid){ld_inc(LD_region_mismatch);if(direct_traversal.armed&&!direct_traversal.done)ld_inc(LD_abandon_region);traffic_learning_reset();return;}
 struct RouteSnapCandidate raw[8];int n=route_snap_candidates(mob_rmc_point.lat,mob_rmc_point.lon,625u,0,0,raw,8);
 struct TgFix candidates[8];int count=0;
 g2c_context(route_data_generation,atlas_route_region,mob_session_generation,mob_rmc_ms);
 for(int i=0;i<n;i++){
  struct CprBase b;struct CprPoint a,z;if(!route_read_base(raw[i].arc,&b)||raw[i].geom_seg+1u>=b.geom_count||
    !route_base_point(&b,raw[i].geom_seg,&a)||!route_base_point(&b,raw[i].geom_seg+1u,&z))continue;
  int h=nav_heading10(a.lat,a.lon,z.lat,z.lon);
  if(mob_rmc_speed>=32&&(h<0||traffic_heading_delta(h,mob_rmc_heading)>45))continue;
  candidates[count++]=(struct TgFix){raw[i].arc,raw[i].along_u,raw[i].total_u,raw[i].d2,mob_rmc_ms,(u32)mob_rmc_speed,mob_rmc_epoch};
 }
 /* Same physical observations; two deliberately different match policies.
  * The direct policy retains the published ambiguity/low-speed rules. */
 int best=-1;u32 bd=0xffffffffu,second=0xffffffffu;
 for(int i=0;i<count;i++){
  const struct TgFix*f=&candidates[i];
  if(f->speed<32u&&(f->arc!=direct_traversal.arc||direct_traversal.region!=atlas_route_region))continue;
  if(f->d2<bd){second=bd;bd=f->d2;best=i;}else if(f->d2<second)second=f->d2;
 }
 u32 fresh_key_arc=ROUTE_NOARC,fresh_key=0;
 int gu=0,gi=g2c_pick(candidates,count,mob_rmc_ms,&gu);
 if(gi<0){g8_runtime_before(0,0,mob_rmc_ms);g2c_missing(mob_rmc_ms);g8_runtime_after(0);}
 else {
  struct TgFix*f=&candidates[gi];struct G2cObservation o;
  g8_runtime_before(f,gu,mob_rmc_ms);
  u32 key;
  if(g2c.valid&&g2c.last.arc==f->arc&&g2c.key)key=g2c.key;
  else{fresh_key_arc=f->arc;fresh_key=key=traffic_key_for_arc(f->arc,0);}
  int accepted=g2c_observe(f,gu,key,&o);
  if(g2c.first_ms==f->ms){pr_wx_entry.valid=0;if(g2c.armed&&gu&&a6_runtime.active&&!pref.weather_off){unsigned bin=pr_forecast_bin(f->ms,0,mob_rmc_point.lat,mob_rmc_point.lon);if(bin<PR_WEATHER_BINS){pr_wx_entry.at=f->ms;pr_wx_entry.arc=f->arc;pr_wx_entry.bin=bin;pr_wx_entry.valid=1;}}}
  if(accepted){
  struct CprBase ab;if(route_read_base(o.arc,&ab)){
  struct A6Observation observation={ab.cls,ab.cost,o.ds,o.covered,o.total,o.moving_ms,o.slow_ms,o.stopped_ms,o.unknown_ms};
  unsigned bin=!pref.weather_off&&pr_wx_entry.valid&&pr_wx_entry.at==g2c.first_ms&&pr_wx_entry.arc==o.arc?pr_wx_entry.bin:PR_NO_WEATHER;
  intelligence_observe(f->ms,&observation,bin);pr_wx_entry.valid=0;
  }
  }
  g8_runtime_after(f);
 }
 if(best<0){ld_inc(n?LD_no_directional:LD_no_candidates);if(direct_traversal.armed&&!direct_traversal.done)ld_inc(LD_abandon_match);if(pref.debug)tg_missed(route_data_generation,atlas_route_region,mob_rmc_ms);traffic_tracking_reset();return;}
 const struct TgFix*p=&candidates[best];
 /* Only retain an existing unambiguous match at a junction. Never learn
  * from a new road if multiple directional candidates are comparably close. */
 if(second!=0xffffffffu&&second<=bd+16u&&p->arc!=direct_traversal.arc){ld_inc(LD_ambiguous);if(direct_traversal.armed&&!direct_traversal.done)ld_inc(LD_abandon_match);if(pref.debug)tg_missed(route_data_generation,atlas_route_region,mob_rmc_ms);traffic_tracking_reset();return;}
 if(p->total<35u||p->total>100000u){ld_inc(LD_arc_length);if(direct_traversal.armed&&!direct_traversal.done)ld_inc(LD_abandon_match);if(pref.debug)tg_missed(route_data_generation,atlas_route_region,mob_rmc_ms);traffic_tracking_reset();return;}
 ld_inc(LD_matched);
 /* The historical G2/G3/G4 comparator has no production consumer. */
 if(pref.debug)tg_observe(route_data_generation,atlas_route_region,p,second==0xffffffffu||second>bd+16u);
 u32 margin=traversal_margin(p->total);
 if(direct_traversal.arc!=p->arc||direct_traversal.region!=atlas_route_region||mob_rmc_ms-direct_traversal.last_ms>3000u||
   (p->along+20u<direct_traversal.last_u)){
  if(prev_unique&&direct_traversal.arc!=ROUTE_NOARC&&direct_traversal.arc!=p->arc&&direct_traversal.region==atlas_route_region&&mob_rmc_ms-direct_traversal.last_ms<=2500u&&direct_traversal.total-direct_traversal.last_u<=25u&&p->along<=margin&&(second==0xffffffffu||second>bd+16u)){
   struct CprBase before,after;
   if(route_read_base(direct_traversal.arc,&before)&&route_read_base(p->arc,&after))for(unsigned k=0;k<after.src_count;k++){
    u32 source;if(!route_read_srcref(after.src_first+k,&source))break;
    if(source==before.to_state){ni_stage_choice(direct_traversal.key,traffic_key(p->arc,&after));break;}
   }
  }
  if(direct_traversal.armed&&!direct_traversal.done){
   if(direct_traversal.region!=atlas_route_region)ld_inc(LD_abandon_region);
   else if(direct_traversal.arc!=p->arc)ld_inc(LD_abandon_arc);
   else if(mob_rmc_ms-direct_traversal.last_ms>3000u)ld_inc(LD_abandon_gap);
   else ld_inc(LD_abandon_regression);
  }
  ld_inc(LD_track_starts);traffic_tracking_reset();direct_traversal.arc=p->arc;direct_traversal.region=atlas_route_region;direct_traversal.total=p->total;
  direct_traversal.key=fresh_key&&fresh_key_arc==p->arc?fresh_key:traffic_key_for_arc(p->arc,0);direct_traversal.first_u=p->along;direct_traversal.first_ms=mob_rmc_ms;direct_traversal.epoch=mob_rmc_epoch;
  struct CprBase road;
  direct_traversal.dp_class=8;direct_traversal.dp_round=0;
  if(route_read_base(p->arc,&road)){direct_traversal.dp_class=road.cls;direct_traversal.dp_round=(road.flags&4)!=0;}
  direct_traversal.armed=traversal_entry_eligible(p,direct_traversal.key);
  if(direct_traversal.armed)ld_inc(LD_armed_starts);
  else if(!direct_traversal.key)ld_inc(LD_entry_no_key);else if(direct_traversal.epoch==MOB_UNKNOWN)ld_inc(LD_entry_no_epoch);
  else if(p->along>margin)ld_inc(LD_entry_late);else ld_inc(LD_entry_slow);
 }
 if(mob_rmc_speed<10){if(!direct_traversal.stop_ms)direct_traversal.stop_ms=mob_rmc_ms;else if(mob_rmc_ms-direct_traversal.stop_ms>600000u){if(direct_traversal.armed&&!direct_traversal.done)ld_inc(LD_abandon_stop);direct_traversal.armed=0;}}
 else direct_traversal.stop_ms=0;
 direct_traversal.last_u=p->along;direct_traversal.last_ms=mob_rmc_ms;
 ni_route_match_unique=mob_rmc_speed>=32&&(second==0xffffffffu||second>bd+16u);ni_route_match_sample=mob_rmc_generation;
 if(second==0xffffffffu||second>bd+16u)
  dp_match(direct_traversal.key,direct_traversal.dp_class,direct_traversal.dp_round);
 ml_observe_decel(mob_rmc_ms,mob_rmc_speed,direct_traversal.key,mob_rmc_point.lat,mob_rmc_point.lon);
 if(direct_traversal.armed&&!direct_traversal.done&&p->along+margin>=direct_traversal.total&&p->along>direct_traversal.first_u){
  u32 covered=p->along-direct_traversal.first_u,elapsed=(mob_rmc_ms-direct_traversal.first_ms)/100u;
  if(covered<direct_traversal.total*3u/4u)ld_inc(LD_exit_coverage);else if(elapsed<10u||elapsed>36000u)ld_inc(LD_exit_elapsed);
  if(traversal_complete(covered,direct_traversal.total,elapsed)){
   ld_inc(LD_traversal_accepted);
   u32 ds=traversal_scaled_ds(elapsed,direct_traversal.total,covered);
   mob_stage_road(direct_traversal.key,direct_traversal.epoch,ds);
   struct CprBase b;
   if(route_read_base(direct_traversal.arc,&b)){
    if(ni_history_enabled()&&a6_runtime.active&&a6_runtime.generation==route_data_generation&&
       a6_runtime.region==atlas_route_region&&a6_runtime.session==mob_session_generation){
     struct A6Moment v;u32 predicted;
     if(a6_predict(&a6_runtime.model,a6_compat,b.cls,b.cost,&v,&predicted)&&v.count){
      struct DpStage*s=dp_stage(direct_traversal.key);
      if(s&&!s->actual){s->predicted=predicted;s->actual=ds;}
     }
    }
    int known=0;u32 predicted=mob_road_cost(direct_traversal.key,direct_traversal.epoch,b.cost,&known);
    ni_stage_road_cal(direct_traversal.key,direct_traversal.epoch,predicted,ds,known);
    ml_stage_class(b.cls,(b.flags&4)!=0,b.cost,ds,ml_is_cold());
   }else ld_inc(LD_base_read_failed);
   if(ml_is_cold())ml_session_saw_cold=1u;
   if(!ni_route_influenced)ml_stage_pref_arc(direct_traversal.key,10);
   direct_traversal.done=1;
  }
 }
}
#endif
