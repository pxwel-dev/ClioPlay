/* Live intelligence integration. Included after trip, menu, preview and HUD
 * definitions. No allocation; route adoption uses the existing exact-state
 * splice and progress accounting. */
#ifndef CLIO_NAV_ACTIONS_H
#define CLIO_NAV_ACTIONS_H
static struct {u32 session,serial,last_prediction,stable,monitor_at,bad,last_distance;int announced;} ni_dest;
/* Only a genuine policy evaluation updates this observer. A stale evaluation
 * is never reported as a current decision. No coordinates or evidence IDs. */
static struct {u32 session,at;unsigned action,decision,reason;} ni_diagnostic;
static enum NiDecision ni_decide_observed(const struct NiProposal*p,u32 now){
 enum NiDecisionReason reason;enum NiDecision result=ni_decide_detail(p,&reason);
 ni_diagnostic.session=mob_session_generation;ni_diagnostic.at=now;ni_diagnostic.action=p->action;ni_diagnostic.decision=result;ni_diagnostic.reason=reason;
 return result;
}
static int ni_diagnostic_current(u32 now){return ni_history_enabled()&&ni_diagnostic.reason&&ni_diagnostic.session==mob_session_generation&&now-ni_diagnostic.at<15000u;}

static int ni_ui_idle(void){return screen==SCR_MAP&&!freecam&&!rp_active&&!ts_active&&!qr_pill_presenting()&&modal==MOD_NONE&&sheet_page==P_CLOSED&&!trip_stage.active&&!trip_draft_valid&&!trip_start_pending&&!trip_start_calculating&&!trip_manual_preview&&!phone_dest.valid&&!phone_undo_active(hud_now_ms());}
static int ni_fresh(u32 now){return gps.fix&&mob_rmc_fix&&now-mob_rmc_ms<=2500u&&mob_time(now)!=MOB_UNKNOWN;}
static void ni_cancel_active(void){if(!ni_is_inferred())return;ni_destination_cancel_session=mob_session_generation;clear_trip();notice_success(ui_tr("Route cancelled"));}
static int ni_cancel_shortcut_ready(u32 now){
 return ni_action_live(now)&&ni_ui_idle()&&ni_is_inferred()&&ni_inferred_ready&&ni_inferred_session==mob_session_generation&&
 ni_action_presented==ni_action_serial&&ni_action_presented_kind==1&&hud_tween[HC_STATUS].target.box.a&&streq(hud_tween[HC_STATUS].target.traffic_detail,ui_tr("BACK to cancel"));
}
static void ni_start_inferred(const struct SavedPlace*p,u32 now){
 if(trip.active||trip.count||!ni_ui_idle())return;
 ni_inferred=1;ni_inferred_ready=0;ni_inferred_session=mob_session_generation;ni_inferred_point=(struct MobPoint){p->lat,p->lon};
 ni_dest.announced=0;ni_dest.bad=0;ni_dest.monitor_at=now;
 memzero(trip_leg_choices,sizeof(trip_leg_choices));memzero(&trip,sizeof(trip));trip.active=trip.count=1;
 trip_target_set(&trip.target[0],p->name,p->lat,p->lon);trip_schedule_route();trip_point_start_pending=1;
 /* No Recents, CTR5, automatic parking or stop acceptance. */
 ml_slowdown_seen_n=ml_congestion_seen_n=0;ml_check_parking_offer(p->lat,p->lon);
 ml_check_stop_offer(mob_live.origin,ni_inferred_point,mob_time(now));
 ni_learning_automatic(mob_suggest_point);ni_route_influenced=1;mob_suggest_valid=0;render_background_dirty=1;
}
static void ni_destination_service(u32 now){
 if(ni_dest.session!=mob_session_generation){memzero(&ni_dest,sizeof(ni_dest));ni_dest.session=mob_session_generation;}
 if(ni_inferred&&!ni_is_inferred()&&!trip_preview_replaced_route)ni_promote_trip();
 if(ni_is_inferred()){
  if(trip_preview_replaced_route||rp_active||trip_draft_valid||trip_start_calculating)return;
  if(!ni_history_enabled()||!pref.destination_predictions||pref.nav_autonomy!=NI_INTELLIGENT||!pref.nav_auto_dest){ni_cancel_active();return;}
  if(trip.paused)return;
  if(route_status>=R_NOFILE&&!trip_match_failed()){ni_destination_cancel_session=mob_session_generation;clear_trip();notice_fail(ui_tr("Route unavailable"));return;}
  if(route_status==R_READY&&!ni_dest.announced){ni_dest.announced=1;ni_inferred_ready=1;ni_inferred_notice_at=now;if(!++ni_action_serial)ni_action_serial++;render_background_dirty=1;}
  if(ni_inferred_ready&&now-ni_inferred_notice_at>=30000u){ni_inferred_ready=0;render_background_dirty=1;}
  if(!ni_fresh(now)||route_status!=R_READY||now-ni_dest.monitor_at<5000u)return;
  ni_dest.monitor_at=now;
  /* Near the destination the predictor intentionally withdraws completed
   * candidates, so do not interpret this as contradictory trajectory. */
  u32 distance=mob_dist(mob_last,ni_inferred_point);
  if(distance<=250u){ni_dest.bad=0;ni_dest.last_distance=distance;return;}
  int found=mob_predict(now);int contradict=found&&mob_dist(mob_suggest_point,ni_inferred_point)>200u&&mob_suggest_score>=70u;
  if(!found&&mob_live.trace_n>=4u&&ni_dest.last_distance&&distance>ni_dest.last_distance+50u&&(!ni_mob_evidence.total_weight||ni_raw_confidence(&ni_mob_evidence)<4500u))contradict=1;
  ni_dest.last_distance=distance;
  mob_suggest_valid=0;
  if(contradict){if(++ni_dest.bad>=3u)ni_cancel_active();}else ni_dest.bad=0;
  return;
 }
 if(!ni_history_enabled()||!pref.destination_predictions||!mob_recording||!mob_started||!mob_origin_confirmed||!mob_suggest_valid||!ni_fresh(now)||trip.active||trip.count)return;
 if(ni_dest.last_prediction==mob_predict_ms)return;
 ni_dest.last_prediction=mob_predict_ms;
 if(ni_dest.serial!=mob_suggest_serial){ni_dest.serial=mob_suggest_serial;ni_dest.stable=1;}else if(ni_dest.stable<3u)ni_dest.stable++;
 /* Collect shadow outcomes at the same evidence/stability checkpoint as
  * automation, including in Manual mode; never count guided compliance. */
 if(ni_dest.stable>=2u&&ni_mob_evidence.visits>=8u&&ni_mob_evidence.days>=5u&&ni_ess_at_least(&ni_mob_evidence,6u)&&mob_suggest_score>=95u)
  ni_learning_forecast(mob_suggest_point,mob_suggest_score);
 if(ni_destination_cancel_session==mob_session_generation||!ni_ui_idle()||(!routeok&&!atlas_ready))return;
 struct SavedPlace place;if(!suggested_place(&place))return;
 /* Use the actual inferred endpoint, not a nearby Favourite coordinate. */
 if(mob_dist((struct MobPoint){place.lat,place.lon},mob_suggest_point)>MOB_DEST_RADIUS)return;
 place.lat=mob_suggest_point.lat;place.lon=mob_suggest_point.lon;
 struct NiReliability r=ni_destination_reliability(mob_suggest_score);
 struct NiProposal p={0};p.action=NI_DESTINATION;p.mode=(enum NiMode)pref.nav_autonomy;p.evidence=ni_mob_evidence;
 p.confidence_bp=ni_raw_confidence(&p.evidence);p.calibrated_bp=ni_reliability_mean(&r);p.calibration_n=r.evaluated;p.calibration_valid=r.evaluated>=30u;
 p.valid=p.feature_enabled=p.fresh_fix=p.departed=p.legal=1;p.auto_enabled=pref.nav_auto_dest;p.stable=ni_dest.stable>=2u;
 if(ni_decide_observed(&p,now)==NI_AUTOMATIC)ni_start_inferred(&place,now);
}
/* Geometry lookup for a matched directed arc. The nearest segment must be
 * unique to the branch, and sufficiently close to the raw GPS observation.
 * No SD reads or graph searches: the 1 Hz road matcher supplied the arc. */
static int ni_branch_segment(int alternative,u32 arc,struct MobPoint here,u32*progress){
 int start=alternative?1:traffic_begin_idx+1,end=alternative?traffic_offer_n-1:traffic_join_idx;
 if(start<1||end<start||(!alternative&&end>=route_n))return -1;
 u32 accumulated=0,best=625u,best_progress=0;int hit=-1,cq=coslat_q15(here.lat);
 for(int i=start;i<=end;i++){
  u32 m=alternative?traffic_path[i].m:route_seg_m[i];
  u32 a=alternative?traffic_path[i].arc:route_seg_arc[i];
  int shared=alternative?traffic_shared_alt[i]:traffic_main_shared(i);
  if(a==arc&&!shared){
   s32 lat0=alternative?traffic_path[i-1].lat:route_lat[i-1],lon0=alternative?traffic_path[i-1].lon:route_lon[i-1];
   s32 lat1=alternative?traffic_path[i].lat:route_lat[i],lon1=alternative?traffic_path[i].lon:route_lon[i];
   u32 d=0,f=route_project_q16(lon_scale(lon0-here.lon,cq),lat0-here.lat,lon_scale(lon1-here.lon,cq),lat1-here.lat,&d);
   if(d<best){u32 along=route_mul_q16(m,f);best=d;hit=i;best_progress=sat_add32(accumulated,along);}
  }
  accumulated=sat_add32(accumulated,m);
 }
 if(hit>=0)*progress=best_progress;return hit;
}
static void ni_resolve_original(void){
 int a=traffic_begin_idx,b=traffic_join_idx;
 if(a>=0&&b>a&&b<route_n){
  for(int i=a+1;i<=b;i++)traffic_set_declined(i,1);
  traffic_scan_ms=0;
  if(ml_offer_kind==0&&traffic_warn){ni_slow_from=a;ni_slow_to=b;ni_slow_revision=traffic_route_revision;ni_slow_serial++;}
 }
 traffic_offer_n=0;traffic_saving=0;ml_offer_kind=0;ni_offer_view.valid=0;memzero(&ni_route_branch,sizeof(ni_route_branch));render_background_dirty=1;
}
static int ni_passive_progress(u32 now){
 if(!traffic_offer_valid()||!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL||!mob_recording||!mob_started||rp_active||atlas_probe){ni_route_branch.active=0;return 0;}
 if(!ni_route_branch.active||ni_route_branch.serial!=traffic_offer_serial||ni_route_branch.revision!=traffic_route_revision)ni_branch_begin(&ni_route_branch,traffic_offer_serial,traffic_route_revision);
 ni_route_influenced=1;
 if(!ni_fresh(now)){if(ni_route_branch.pending)ni_resolve_original();return 0;}
 u32 a_progress=0,o_progress=0;
 int good=ni_route_match_unique&&ni_route_match_sample==mob_rmc_generation&&direct_traversal.last_ms==mob_rmc_ms;
 int ai=good?ni_branch_segment(1,direct_traversal.arc,mob_rmc_point,&a_progress):-1;
 int oi=good?ni_branch_segment(0,direct_traversal.arc,mob_rmc_point,&o_progress):-1;
 enum NiBranch branch=ai>=0&&oi<0?NI_BRANCH_ALTERNATIVE:oi>=0&&ai<0?NI_BRANCH_ORIGINAL:NI_BRANCH_UNKNOWN;
 /* Don't suppress route progress on the common approach. Once a unique
  * branch or the fork is reached, hold the original head at the fork. */
 int gidx=route_path_index_for_car(0xfffffffeu);
 int after=ni_route_branch.pending||branch!=NI_BRANCH_UNKNOWN||gidx>=traffic_begin_idx;
 if(!after)return 0;
 if(!ni_route_branch.pending&&route_head<traffic_begin_idx&&gidx>=traffic_begin_idx)route_trim_prefix(traffic_begin_idx);
 enum NiBranchResult result=ni_branch_observe(&ni_route_branch,traffic_offer_serial,traffic_route_revision,mob_rmc_generation,now,branch,branch==NI_BRANCH_ALTERNATIVE?a_progress:o_progress,after,good);
 if(result==NI_BRANCH_WAIT){ni_offer_update_distance();route_offroute_checks=0;return 1;}
 if(result==NI_BRANCH_PICK_ALTERNATIVE&&ai>0&&traffic_begin_idx>=route_head){
  int a=traffic_begin_idx,b=traffic_join_idx,n=traffic_offer_n,kind=ml_offer_kind;u32 saving=traffic_saving;s32 display_minutes=ni_offer_display_minutes();
  if(route_n+n-1-(b-a)<=ROUTE_PATH_MAX){
   route_trim_prefix(a);
   if(traffic_splice_path(a,b,n,1)){
    route_trim_prefix(a+ai-1);route_offroute_checks=route_arc_check_tick=0;nav_maneuver_find();
    ni_route_influenced=1;traffic_reset_offer();
    ni_passive_notice.valid=1;ni_passive_notice.at=now;ni_passive_notice.kind=kind;ni_passive_notice.saving=saving;ni_passive_notice.display_minutes=display_minutes;
    ni_passive_notice.revision=traffic_route_revision;ni_passive_notice.session=mob_session_generation;
    render_background_dirty=1;return 1;
   }
  }
 }
 if(result==NI_BRANCH_PICK_ORIGINAL||result==NI_BRANCH_RECOVER||result==NI_BRANCH_PICK_ALTERNATIVE)ni_resolve_original();
 return 0;
}
/* Route evidence computed from the exact offered paths. Error rates are
 * empirical per-arc prequential coverage; use a union bound (not independence)
 * and additive tolerance. No assumption that an untravelled path was observed. */
struct NiRouteCost {u32 cost,uncertainty,miss_bp,visits,days,cal_n,hazards;int supported;};
static struct NiRouteCost ni_route_cost(int alternate,u32 epoch,u32 elapsed){
 struct NiRouteCost r={0,0,0,0xffffffffu,0xffffffffu,0xffffffffu,0,1};
 int i=alternate?1:traffic_begin_idx+1,end=alternate?traffic_offer_n-1:traffic_join_idx;
 while(i<=end){
  int first=i;u32 arc=alternate?traffic_path[i].arc:route_seg_arc[i],base=0,unique=0;
  do{
   u32 cost=alternate?traffic_path[i].cost:route_seg_cost[i];base=sat_add32(base,cost);
   if(!(alternate?traffic_shared_alt[i]:traffic_main_shared(i)))unique=sat_add32(unique,cost);
   i++;
  }while(i<=end&&(alternate?traffic_path[i].arc:route_seg_arc[i])==arc);
  u32 at=epoch+elapsed/10u;int known=0;u32 adjusted=traffic_adjust(arc,at,base,0,&known);
  r.cost=sat_add32(r.cost,adjusted);elapsed=sat_add32(elapsed,adjusted);
  /* Shared arcs may be reached at different times; retain their error budget. */
  (void)unique;
  u32 full=0,key=traffic_key_for_arc(arc,&full);
  if(key&&ml_hazard_level(key,ml_is_cold())>0)r.hazards++;
  struct NiRoadCal*cal=key?ni_road_find(key,ni_road_slot(at),0):0;
  if(!known||!cal||cal->visits<8u||cal->days<5u||cal->evaluated<30u||mob.serial<cal->stamp||mob.serial-cal->stamp>128u||!full){r.supported=0;continue;}
  struct NiReliability reliability={cal->within,cal->evaluated};
  r.miss_bp=sat_add32(r.miss_bp,NI_BP-ni_reliability_mean(&reliability));
  if(cal->visits<r.visits)r.visits=cal->visits;if(cal->days<r.days)r.days=cal->days;if(cal->evaluated<r.cal_n)r.cal_n=cal->evaluated;
  u32 prediction=mob_road_cost(key,at,full,0),u=ni_road_tolerance(prediction),mad=ml_road_mad(key,at);
  if(mad>u)u=mad;
  /* Fractional path segments need the full tolerance unless the scaling
   * has itself been calibrated. Conservative on short alternative arcs. */
  r.uncertainty=sat_add32(r.uncertainty,u);(void)first;
 }
 if(r.visits==0xffffffffu){r.visits=r.days=r.cal_n=0;r.supported=0;}
 return r;
}
static u32 ni_route_last_auto,ni_route_auto_block_session;
static u32 ni_route_eval_serial,ni_route_eval_at,ni_route_eval_count;
static u32 ni_route_eval_wx_generation;
static int ni_route_eval_weather_used;
static int ni_route_notice_ok(void){
 if(gps.mph10<20||!gps.fix||nav_man_type==MAN_ROUNDABOUT)return 0;
 u32 metres=0,ds=0;
 for(int i=route_head+1;i<=traffic_begin_idx;i++){metres=sat_add32(metres,route_seg_m[i]);ds=sat_add32(ds,route_seg_cost[i]);}
 /* Both legal static travel time and a speed-derived distance gate. */
 u32 min_m=(u32)gps.mph10*9u/10u;
 return ds>=200u&&metres>=min_m&&metres>=60u;
}
static int ni_execute_route(u32 now){
 int a=traffic_begin_idx,b=traffic_join_idx,n=b-a+1,newn=traffic_offer_n;
 if(!trip.active||!trip.count||trip.active_idx>=trip.count||!ni_fresh(now)||n<2||n>TRAFFIC_PATH_MAX||!traffic_offer_valid()||a<=route_head||!ni_route_notice_ok())return 0;
 ni_undo.valid=0;
 for(int i=0;i<n;i++){int j=a+i;ni_undo.original[i]=(struct TrafficPoint){route_lat[j],route_lon[j],route_node[j],route_seg_cost[j],route_seg_arc[j],route_seg_phys[j],route_seg_m[j]};}
 ni_undo.kind=ml_offer_kind;ni_undo.saving=traffic_saving;ni_undo.display_minutes=ni_offer_display_minutes();
 if(!traffic_accept())return 0;
 ni_undo.a=a;ni_undo.join=a+newn-1;ni_undo.n=n;ni_undo.region=atlas_route_region;ni_undo.session=mob_session_generation;ni_undo.revision=traffic_route_revision;ni_undo.at=now;
 ni_undo.target=(struct MobPoint){trip.target[trip.active_idx].lat,trip.target[trip.active_idx].lon};ni_undo.valid=1;
 ni_route_last_auto=now;ni_route_influenced=1;if(!++ni_action_serial)ni_action_serial++;render_background_dirty=1;return 1;
}
static void ni_undo_route(u32 now){
 if(!ni_undo_live(now))return;
 ni_undo.valid=0;ni_route_auto_block_session=mob_session_generation;ni_route_undo_stage++;
 int a=ni_undo.a,b=ni_undo.join,n=ni_undo.n;
 if(route_head<a&&a>=0&&b>a&&b<route_n&&n>1&&n<=TRAFFIC_PATH_MAX&&route_n+n-1-(b-a)<=ROUTE_PATH_MAX&&
 route_node[a]==ni_undo.original[0].node&&route_node[b]==ni_undo.original[n-1].node&&route_lat[a]==ni_undo.original[0].lat&&route_lon[a]==ni_undo.original[0].lon&&route_lat[b]==ni_undo.original[n-1].lat&&route_lon[b]==ni_undo.original[n-1].lon){
  for(int i=0;i<n;i++)traffic_path[i]=ni_undo.original[i];
  if(traffic_splice_path(a,b,n,1)){route_offroute_checks=route_arc_check_tick=0;nav_maneuver_find();traffic_reset_offer();notice_success(ui_tr("Previous route restored"));return;}
 }
 /* The old fork is behind us (or identity no longer matches). Do not
  * restore an unreachable prefix; request a legal route from the car. */
 trip_schedule_route();notice_success(ui_tr("Recalculating route"));
}
static int ni_undo_shortcut_ready(u32 now){return ni_ui_idle()&&ni_undo_live(now)&&ni_action_presented==ni_action_serial&&ni_action_presented_kind==2&&hud_tween[HC_STATUS].target.box.a&&streq(hud_tween[HC_STATUS].target.traffic_detail,ui_tr("BACK to undo"));}
static void ni_route_service(u32 now){
 if(ni_undo.valid&&!ni_undo_live(now)){ni_undo.valid=0;render_background_dirty=1;}
 if(ni_passive_notice.valid&&!ni_passive_notice_live(now)){ni_passive_notice.valid=0;render_background_dirty=1;}
 if(traffic_offer_valid())ni_offer_update_distance();
 if(!traffic_offer_valid()||!mob_recording||!mob_started||(ni_route_branch.active&&ni_route_branch.pending)||rp_active||!trip.active||!trip.count||trip.active_idx>=trip.count||!ni_fresh(now))return;
 ni_route_influenced=1;
 int same=ni_route_eval_serial==traffic_offer_serial;
 if(ni_route_eval_weather_used&&ni_route_eval_wx_generation!=pr_wx_generation)same=0;
 if(same&&now-ni_route_eval_at<15000u)return;
 if(!same)ni_route_eval_count=0;
 ni_route_eval_serial=traffic_offer_serial;ni_route_eval_at=now;if(ni_route_eval_count<2u)ni_route_eval_count++;
 u32 epoch=mob_time(now),elapsed=0;
 for(int i=route_head+1;i<=traffic_begin_idx;i++)elapsed=sat_add32(elapsed,route_seg_cost[i]);
 if(route_head<traffic_begin_idx){u32 spent=route_mul_q16(route_seg_cost[route_head+1],ni_offer_head_fraction());elapsed=elapsed>spent?elapsed-spent:0;}
 struct NiRouteCost old=ni_route_cost(0,epoch,elapsed),alt=ni_route_cost(1,epoch,elapsed);
 u32 saving=old.cost>alt.cost?old.cost-alt.cost:0,extra=alt.cost>old.cost?alt.cost-old.cost:0,remaining=traffic_remaining_cost();
 /* The existing legacy search, hazard checks and calibrated automatic gate
  * remain independent. New point costs update the displayed benefit and
  * can veto adoption; they never inherit the old estimator's calibration. */
 u32 shown_old=old.cost,shown_alt=alt.cost;
 (void)rp_fork_points(now,elapsed,&shown_old,&shown_alt);
 ni_route_eval_weather_used=rp_fork_weather_used;ni_route_eval_wx_generation=pr_wx_generation;
 u32 shown_saving=shown_old>shown_alt?shown_old-shown_alt:0,shown_extra=shown_alt>shown_old?shown_alt-shown_old:0;
 if((ml_offer_kind==0&&(shown_saving<TRAFFIC_MIN_SAVING_DS||shown_saving<remaining/10u))||(ml_offer_kind==1&&shown_extra>1200u)){ni_resolve_original();return;}
 ni_offer_set_costs(shown_old,shown_alt);
 if(pref.nav_autonomy!=NI_INTELLIGENT||ni_undo.valid||ni_route_auto_block_session==mob_session_generation||!ni_ui_idle()||!ni_route_notice_ok()||trip_leg_choices[trip.active_idx].path||(ni_route_last_auto&&now-ni_route_last_auto<120000u))return;
 struct NiProposal p={0};p.mode=NI_INTELLIGENT;p.action=ml_offer_kind==1?NI_USUAL:NI_TRAFFIC;p.valid=p.feature_enabled=p.fresh_fix=p.legal=p.notice_ok=p.benefit_valid=1;
 p.stable=ni_route_eval_count>=2u;p.remaining_ds=remaining;p.predicted_saving_ds=saving;p.extra_ds=extra;p.extra_hazards=alt.hazards>old.hazards;
 if(p.action==NI_TRAFFIC){
  p.auto_enabled=pref.nav_auto_traffic;p.calibration_valid=old.supported&&alt.supported;
  p.evidence.visits=old.visits<alt.visits?old.visits:alt.visits;p.evidence.days=old.days<alt.days?old.days:alt.days;
  p.calibration_n=old.cal_n<alt.cal_n?old.cal_n:alt.cal_n;
  u32 miss=sat_add32(old.miss_bp,alt.miss_bp);p.calibrated_bp=p.confidence_bp=miss>=NI_BP?0:NI_BP-miss;
  p.uncertainty_ds=sat_add32(old.uncertainty,alt.uncertainty);
 }else{
  p.auto_enabled=pref.nav_auto_usual;u32 in=traffic_key_for_arc(route_seg_arc[traffic_begin_idx],0),out=traffic_key_for_arc(traffic_path[1].arc,0);
  p.evidence=ni_choice_evidence(in,out,mob_live.origin,(struct MobPoint){trip.target[trip.active_idx].lat,trip.target[trip.active_idx].lon},mob_live.depart);
  p.confidence_bp=ni_raw_confidence(&p.evidence);struct NiReliability r=ni_usual_reliability(p.confidence_bp/100u);
  p.calibrated_bp=ni_reliability_mean(&r);p.calibration_n=r.evaluated;p.calibration_valid=r.evaluated>=30u;
 }
 /* New estimate must also meet the automatic point-benefit floor; the
  * legacy calibrated gate is evaluated using only its own costs above. */
 if((p.action==NI_TRAFFIC&&(shown_saving<1800u||shown_saving<(remaining+9ull)/10ull))||(p.action==NI_USUAL&&(shown_extra>600u||shown_extra>remaining/20u)))return;
 u32 finished=hud_now_ms();
 if(finished-now<=2500u&&ni_fresh(finished)&&ni_decide_observed(&p,finished)==NI_AUTOMATIC)(void)ni_execute_route(finished);
}
static int ni_route_offer_blocked(u32 now){return ni_undo_live(now);}
static void ni_service(u32 now,int fresh){(void)fresh;ni_destination_service(now);ni_route_service(now);}
#endif
