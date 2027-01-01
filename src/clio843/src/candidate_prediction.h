/* Prospective route and fork prediction. Uses the selected prediction engine
 * primitives but retains its own candidate budgets, entry geometry, complete
 * comparison rules and legacy safety cost domain. Included after RouteOptions. */
#ifndef CLIO_CANDIDATE_PREDICTION_H
#define CLIO_CANDIDATE_PREDICTION_H
static struct {u32 at,graph,revision,session,residual,model,nominal,weather_generation;int head,count,valid,weather,choice;} rp_point_preview;
/* Score in travel order so each road uses the history bucket at arrival.
 * Preference affects ranking only, capped at 10% of free-flow time. */
struct RpEstimate {u32 epoch,eta; s32 preference;
 u32 flow_known,flow_cost,dp_delay;
 struct PeResult base;struct PePoint point;struct PrFactors j2;
 unsigned groups;int point_ok;
 /* Only collect weather work for real drawn candidates, never the pre-rank
  * pass. A whole-route certificate can cover >32 groups; direct fallback
  * retains at most 32 actual entry positions. */
 struct PeWxStratum wx_all;
 struct PwGroup wx_direct[PW_CAP];
 u32 wx_total,wx_eligible,wx_now,wx_offset;
 int wx_ok;
};
#define RP_POINT_GROUP_CAP 256u
#define RP_POINT_MARGIN_DS 300u
/* One shared work-item budget per alternative extraction, not per candidate.
 * Certificate or direct query consumes one item. Rejected alternatives do
 * not query until nominal/geometry viability is established. */
static int rp_wx_running;
static u32 rp_wx_budget,rp_wx_generation,rp_wx_now;
static void rp_point_begin(struct RpEstimate*e,u32 now,u32 total){
 if(!pe_model_available()||!a6_runtime.model.nodes[0].count||!pe_model_current()||route_query_avoid_soft||route_repair_active||atlas_probe||(trip_start_calculating?trip_draft.count:trip.count)>1||atlas_future_cost)return;
 e->point_ok=1;pr_robust_factors(&pr_state,now,&e->j2);
 e->wx_total=total;e->wx_now=now;
 e->wx_ok=rp_wx_running&&total&&total!=PE_INF&&pe_weather_allowed()&&forecast_store_ready&&pe_fix_fresh(now);
}
static void rp_point_arc(struct RpEstimate*e,u32 arc,u32 part,int entry_known,s32 lat,s32 lon){
 if(!e->point_ok||!part)return;
 if(++e->groups>RP_POINT_GROUP_CAP){e->point_ok=0;return;}
 struct CprBase b;int ok=arc!=ROUTE_NOARC&&route_read_base(arc,&b);
 if(arc!=ROUTE_NOARC&&(!ok||part>b.cost)){e->point_ok=0;return;}
 u32 base,robust,entry=e->base.nominal;int j2,exact;
 if(!pe_point_group(&e->base,&a6_runtime.model,a6_compat,ok?b.cls:8u,ok?b.cost:0u,part,&e->j2,&base,&robust,&j2,&exact)||!pe_point_add(&e->point,part,robust,j2)){e->point_ok=0;return;}
 if(ok)e->dp_delay=pe_add(e->dp_delay,dp_part_delay(arc,&b,part,base,exact,j2));
 if(!e->wx_ok||!ok||!exact||j2||!pr_weather_class(&pr_state,b.cls))return;
 if(entry>e->wx_total||part>e->wx_total-entry){e->wx_ok=0;return;}
 if(!entry_known){struct CprPoint p;if(!route_base_point(&b,0,&p)){e->wx_ok=0;return;}lat=p.lat;lon=p.lon;}
 if(!mob_point_ok((struct MobPoint){lat,lon})){e->wx_ok=0;return;}
 struct PwGroup g={e->wx_total-entry-part,part,base,lat,lon,b.cls};
 if(e->wx_all.n<PW_CAP)e->wx_direct[e->wx_all.n]=g;
 e->wx_eligible=pe_add(e->wx_eligible,part);
 if(e->wx_eligible==PE_INF||!pe_wx_sum(&e->wx_all,&g,0,0))e->wx_ok=0;
}
static int rp_point_weather(const struct RpEstimate*e,struct PePoint*out){
 *out=e->point;
 if(!e->wx_ok||!rp_wx_running||!pe_weather_current(rp_wx_generation))return 0;
 if(!e->wx_all.n)return 1;
 /* Nominal approach to the fork is part of prospective weather time. */
 if(e->wx_offset>864000u||e->wx_total>864000u-e->wx_offset)return 0;
 if(!rp_wx_budget)return 0;
 unsigned bin=PR_NO_WEATHER;
 const struct PeWxStratum*s=&e->wx_all;
 /* For longer routes try the same exact cache proof used by active ETA.
  * A successful proof must cover every weather-eligible group. */
 if(s->n>1){rp_wx_budget--;bin=pr_forecast_stratum_bin(e->wx_now,(e->wx_offset+e->wx_total-s->maxentry)/10u,(e->wx_offset+e->wx_total-s->minentry)/10u,s);}
 if(bin<PR_WEATHER_BINS){
  const struct PeWxBin*w=&s->bins[bin];
  return w->point_support==e->wx_eligible&&pe_point_weather(out,w->point_support,w->point_base,w->point_ds,0)&&pe_point_valid(out,&e->base);
 }
 if(s->n>PW_CAP||s->n>rp_wx_budget)return 0;
 for(unsigned i=0;i<s->n;i++){
  const struct PwGroup*g=&e->wx_direct[i];rp_wx_budget--;
  bin=pr_forecast_bin(e->wx_now,(e->wx_offset+e->wx_total-g->suffix-g->part)/10u,g->lat,g->lon);
  if(!pr_weather_supported(&pr_state,g->cls,bin)||!pe_point_weather(out,g->part,g->pred,pr_scale(g->pred,pr_weather_factor(&pr_state,g->cls,bin)),0))return 0;
 }
 return rp_wx_generation==pr_wx_generation&&pe_point_valid(out,&e->base)&&out->a7_support==e->wx_eligible;
}
static int rp_point_qualified(const struct RpEstimate*e,u32 nominal){
 return e->point_ok&&e->point.ds&&pe_supported_route(&e->base,nominal)&&pe_point_valid(&e->point,&e->base);
}
static void rp_point_finish(struct RouteAlt*a,const struct RpEstimate*e,u32 nominal){
 a->point_valid=a->point_weather_valid=0;a->point_integrated=a->point_a7_support=0;
 if(!rp_point_qualified(e,nominal))return;
 a->point_a6=e->base.expected;a->point_j2=e->point.ds;a->point_nominal=nominal;a->point_support=e->base.context;a->point_j2_support=e->point.j2_support;a->point_valid=1;
 a->point_integrated=a->point_j2;
 struct PePoint wx;
 if(rp_point_weather(e,&wx)){a->point_integrated=wx.ds;a->point_a7_support=wx.a7_support;a->point_weather_valid=1;}
}
/* Extraction-time comparison only. Same policy on all candidates. */
static int rp_point_use_weather(const struct RouteOptions*o){
 u32 mono;
 if(!forecast_monotonic_ms(&mono)||mono-rp_wx_now>2500u||!pe_fix_fresh(mono))return 0;
 if(!rp_wx_running||!pe_weather_current(rp_wx_generation)||o->count<2||o->count>ROUTE_ALT_MAX)return 0;
 int supported=0;
 for(int i=0;i<o->count;i++)if(o->alt[i].point_valid){if(!o->alt[i].point_weather_valid)return 0;if(o->alt[i].point_a7_support)supported=1;}
 return supported;
}
static u32 rp_point_cost(const struct RouteAlt*a,int weather){
 u32 cost=weather?a->point_integrated:a->point_j2;
 return ni_history_enabled()&&a->dp_delay<=a->point_a6/8u?pe_add(cost,a->dp_delay):cost;
}
struct RpForkPoint {u32 base,weather,weather_support;int weather_valid;};
static int rp_fork_path_point(int alt,u32 now,u32 approach,struct RpForkPoint*out){
 *out=(struct RpForkPoint){0};
 int i=alt?1:traffic_begin_idx+1,end=alt?traffic_offer_n-1:traffic_join_idx;
 if(i<1||i>end||end>=(alt?TRAFFIC_PATH_MAX:route_n))return 0;
 u32 total=0;for(int j=i;j<=end;j++)total=pe_add(total,alt?traffic_path[j].cost:route_seg_cost[j]);
 struct RpEstimate e={0};rp_point_begin(&e,now,total);e.wx_offset=approach;
 if(!e.point_ok)return 0;
 while(i<=end){
  int first=i-1;u32 arc=alt?traffic_path[i].arc:route_seg_arc[i],phys=alt?traffic_path[i].phys:route_seg_phys[i],part=0;
  do{part=pe_add(part,alt?traffic_path[i].cost:route_seg_cost[i]);i++;}while(i<=end&&(alt?traffic_path[i].arc:route_seg_arc[i])==arc&&(alt?traffic_path[i].phys:route_seg_phys[i])==phys);
  rp_point_arc(&e,arc,part,1,alt?traffic_path[first].lat:route_lat[first],alt?traffic_path[first].lon:route_lon[first]);
  if(!e.point_ok)return 0;
 }
 if(!rp_point_qualified(&e,total))return 0;
 out->base=e.point.ds;struct PePoint wx;
 if(rp_point_weather(&e,&wx)){out->weather=wx.ds;out->weather_support=wx.a7_support;out->weather_valid=1;}
 return 1;
}
/* Compare the two exact legal paths from the same fork, not two independently
 * stale snapshots. Shared 32-item weather budget and nominal approach offset.
 * No calibrated confidence is assigned to the new point prediction. */
static int rp_fork_weather_used;
static int rp_fork_points(u32 now,u32 approach,u32*old,u32*alt){
 rp_fork_weather_used=0;
 if(rp_wx_running||!traffic_offer_valid()||!trip.active||trip.paused||trip.count!=1||trip.active_idx||trip_preview_replaced_route||trip_draft_valid||!pe_fix_fresh(now))return 0;
 rp_wx_running=1;rp_wx_budget=PW_CAP;rp_wx_generation=pr_wx_generation;rp_wx_now=now;
 struct RpForkPoint a,b;int ok=rp_fork_path_point(0,now,approach,&a)&&rp_fork_path_point(1,now,approach,&b);
 u32 finish=hud_now_ms();
 int weather=ok&&a.weather_valid&&b.weather_valid&&(a.weather_support||b.weather_support)&&pe_weather_current(rp_wx_generation)&&forecast_clock_current(finish);
 rp_wx_running=0;
 if(!ok||!traffic_offer_valid()||finish-now>2500u||finish-mob_rmc_ms>2500u)return 0;
 rp_fork_weather_used=weather;*old=weather?a.weather:a.base;*alt=weather?b.weather:b.base;return 1;
}
/* Shared selection rule; preview requires all candidates, diagnostic comparison
 * may skip invalid alternatives. Neither writes legacy ranking. */
static int rp_best_point_choice(const struct RouteOptions*o,int weather){
 int best=0;for(int i=1;i<o->count;i++)if(o->alt[i].point_valid&&rp_point_cost(&o->alt[i],weather)<rp_point_cost(&o->alt[best],weather))best=i;
 return best&&rp_point_cost(&o->alt[0],weather)-rp_point_cost(&o->alt[best],weather)>=RP_POINT_MARGIN_DS?best:0;
}
static int rp_point_choice(const struct RouteOptions*o){
 if(o->count<2||o->count>ROUTE_ALT_MAX||!o->alt[0].point_valid)return -1;
 return rp_best_point_choice(o,rp_point_use_weather(o));
}
static void rp_estimate_arc_at(struct RpEstimate*e,u32 arc,u32 base,int entry,s32 lat,s32 lon){
 if(!base)return;
 rp_point_arc(e,arc,base,entry,lat,lon);
 u32 at=e->epoch==MOB_UNKNOWN?MOB_UNKNOWN:e->epoch+e->eta/10u;
 u32 cost=ni_history_enabled()?traffic_adjust(arc,at,base,0,0):base;
 e->eta=sat_add32(e->eta,cost);
 if(ni_history_enabled()){
  u32 key=traffic_key_for_arc(arc,0);
  struct DpRoad*r=dp_find(key,0);
  if(r&&r->passes>=3){
   e->flow_known=sat_add32(e->flow_known,base);
   e->flow_cost=sat_add32(e->flow_cost,(base/100u)*r->pressure+(base%100u)*r->pressure/100u);
  }
  int score=ml_pref_score(key);
  if(score>40)score=40;if(score< -40)score= -40;
  e->preference+=(s32)(base/400u)*score+(s32)(base%400u)*score/400;
 }
}

static void rp_estimate_arc(struct RpEstimate*e,u32 arc,u32 base){rp_estimate_arc_at(e,arc,base,0,0,0);}

static void rp_estimate_finish(struct RouteAlt*a,const struct RpEstimate*e,u32 now){
 a->flow_known=e->flow_known;a->flow_cost=e->flow_cost;a->dp_delay=e->dp_delay;
 a->cost_ds=lw_adjust_eta_ds(e->eta,now);
 a->rank_ds=e->preference<0?sat_add32(a->cost_ds,(u32)-e->preference):a->cost_ds>(u32)e->preference?a->cost_ds-(u32)e->preference:0u;
}

/* Offer a choice, never override a saved selection or change route geometry.
 * Require broad recent coverage on every option and a decisive advantage. */
static int rp_smoothest(const struct RouteOptions*o){
 if(!ni_history_enabled()||!dp.drives||o->count<2||o->count>ROUTE_ALT_MAX||atlas_future_cost)return -1;
 int best=-1;u32 lowest=101,next=101,fast=ROUTE_INF;
 for(int i=0;i<o->count;i++){
  const struct RouteAlt*a=o->alt+i;
  if(a->avoid_soft||!a->cost_ds||!a->flow_known||a->flow_known<(u32)((unsigned long long)a->cost_ds*2u/3u))return -1;
  u32 cost=(u32)(((unsigned long long)a->flow_cost*100)/a->flow_known);
  if(cost<lowest){next=lowest;lowest=cost;best=i;}else if(cost<next)next=cost;
  if(a->cost_ds<fast)fast=a->cost_ds;
 }
 return best>=0&&next>=lowest+8&&o->alt[best].cost_ds<=sat_add32(fast,1200u)?best:-1;
}
/* Only present comparable costs when EVERY candidate qualified. Do not
 * overwrite legacy rank/cost or cache predictive values as authoritative. */
static int rp_preview_capture(u32 now){
 rp_point_preview.valid=0;
 if(!pe_model_available()||!pe_fix_fresh(now)||now-rp_wx_now>2500u||rp_count<1||rp_count>ROUTE_ALT_MAX)return -1;
 for(int i=0;i<rp_count;i++)if(!rp_alt[i].point_valid||!rp_alt[i].point_j2||rp_alt[i].point_j2==PE_INF)return -1;
 rp_point_preview.at=now;rp_point_preview.graph=route_data_generation;rp_point_preview.revision=traffic_route_revision;rp_point_preview.session=mob_session_generation;rp_point_preview.residual=pr_session_revision;rp_point_preview.model=a6_runtime.model.nodes[0].count;rp_point_preview.nominal=route_result_cost;rp_point_preview.weather_generation=pr_wx_generation;rp_point_preview.head=route_head;rp_point_preview.count=rp_count;rp_point_preview.weather=rp_point_use_weather(&rp_main);rp_point_preview.valid=1;
 rp_point_preview.choice=rp_best_point_choice(&rp_main,rp_point_preview.weather);
 return rp_point_preview.choice;
}
static int rp_preview_current(const struct RouteOptions*o,u32 now){
 if(o!=&rp_main||!rp_point_preview.valid||!pe_model_available()||!pe_fix_fresh(now)||now-rp_point_preview.at>=15000u||!pe_identity_current(rp_point_preview.graph,rp_point_preview.revision,rp_point_preview.session,rp_point_preview.model)||rp_point_preview.residual!=pr_session_revision||rp_point_preview.head!=route_head||rp_point_preview.nominal!=route_result_cost||rp_point_preview.count!=o->count||route_status!=R_READY||route_query_avoid_soft||route_repair_active||atlas_future_cost)return 0;
 for(int i=0;i<o->count;i++)if(!o->alt[i].point_valid)return 0;
 if(rp_point_preview.weather&&(!pe_weather_current(rp_point_preview.weather_generation)||!forecast_clock_current(now)))return 0;
 return 1;
}
static u32 rp_preview_duration(const struct RouteOptions*o,int i,u32 now,int*personal){
 *personal=0;
 if(rp_preview_current(o,now)){*personal=1;return rp_point_cost(&o->alt[i],rp_point_preview.weather);}
 return o->alt[i].cost_ds;
}
#endif
