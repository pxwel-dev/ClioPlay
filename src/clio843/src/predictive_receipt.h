/* One private, RAM-only receipt candidate per route revision/session. Debug
 * log at confirmed single-leg destination arrival only; no IDs/coordinates
 * in output, no retrospective forecasts, no probability/coverage claim. */
#ifndef CLIO_PREDICTIVE_RECEIPT_H
#define CLIO_PREDICTIVE_RECEIPT_H
struct PeReceipt {
 u32 graph,revision,session,at,nominal,predicted,legacy,learned,context;
 u32 robust,robust_support,point,point_j2,point_a7;
 u32 adaptive,adaptive_support,weather,weather_support;
 s32 lat,lon;
 int seen,active;
};
static struct PeReceipt pe_receipt,pe_later;
static void predictive_receipt_clear(void){memzero(&pe_receipt,sizeof(pe_receipt));memzero(&pe_later,sizeof(pe_later));memzero(&pe_runtime,sizeof(pe_runtime));}
static int pe_receipt_route(u32 now){
 return pref.debug&&ni_history_enabled()&&trip.active&&!trip.paused&&trip.count==1&&trip.active_idx==0&&!rp_active&&!trip_preview_replaced_route&&!atlas_future_cost&&route_status==R_READY&&routeok&&!atlas_probe&&gps.fix&&mob_rmc_fix&&now-mob_rmc_ms<=2500u&&!route_query_avoid_soft;
}
static int pe_receipt_same(const struct PeReceipt*r){return r->graph==route_data_generation&&r->revision==traffic_route_revision&&r->session==mob_session_generation&&trip.count==1&&trip.target[0].lat==r->lat&&trip.target[0].lon==r->lon;}
static void pe_receipt_drop(struct PeReceipt*r,u32 now,int later){if(r->active&&(!pe_receipt_route(now)||!pe_receipt_same(r))){r->active=0;if(pref.debug&&ni_history_enabled())debug_log(STATE_LOG,later?"PE LATER DROP v1":"PE DROP v1");}}
static void pe_receipt_issue(struct PeReceipt*r,u32 now,u32 legacy,int later){
 r->graph=route_data_generation;r->revision=traffic_route_revision;r->session=mob_session_generation;r->at=now;r->lat=trip.target[0].lat;r->lon=trip.target[0].lon;
 r->nominal=pe_runtime.result.nominal;r->predicted=pe_runtime.result.expected;r->legacy=legacy;r->learned=pe_runtime.result.learned;r->context=pe_runtime.result.context;r->robust=pe_runtime.robust;r->robust_support=pe_runtime.robust_support;r->adaptive=pe_runtime.adaptive;r->adaptive_support=pe_runtime.adaptive_support;r->weather=pe_runtime.weather;r->weather_support=pe_runtime.weather_support;r->point=pe_runtime.point.ds;r->point_j2=pe_runtime.point.j2_support;r->point_a7=pe_runtime.point.a7_support;r->seen=r->active=1;debug_log(STATE_LOG,later?"PE LATER ISSUE v1":"PE ISSUE v1");
}
static void predictive_receipt_service(u32 now){
 pe_receipt_drop(&pe_receipt,now,0);pe_receipt_drop(&pe_later,now,1);
 if(!pe_receipt_route(now)||!pe_runtime.diagnostic||!pe_runtime.valid||now-pe_runtime.attempt_ms>=60000u||!pe_eligible(now)||pe_runtime.graph!=route_data_generation||pe_runtime.revision!=traffic_route_revision||pe_runtime.session!=mob_session_generation||pe_runtime.head!=route_head||pe_runtime.nominal!=route_result_cost||!pe_runtime.result.nominal||!pe_runtime.result.learned)return;
 int first=!(pe_receipt.seen&&pe_receipt_same(&pe_receipt));
 /* One extra landmark: first adaptive- or weather-supported prediction at least a
  * minute after the primary issue, same still-active route. Keep separate
  * evaluation cohort; never treat the pair as independent journeys. */
 int later=!first&&pe_receipt.active&&now-pe_receipt.at>=60000u&&(pe_runtime.adaptive_support||pe_runtime.robust_support||pe_runtime.weather_support)&&!(pe_later.seen&&pe_receipt_same(&pe_later));
 if(!first&&!later)return;u32 legacy=traffic_remaining_cost();if(legacy==ROUTE_INF)return;
 if(first)pe_receipt_issue(&pe_receipt,now,legacy,0);else pe_receipt_issue(&pe_later,now,legacy,1);
}
static void pe_receipt_emit(struct PeReceipt*r,u32 now,int later){
 int valid=r->active&&pe_receipt_route(now)&&pe_receipt_same(r)&&now-r->at<=86400000u;r->active=0;if(!valid)return;
 u32 v[]={r->nominal,r->predicted,r->legacy,r->learned,r->context,(now-r->at)/100u};
 static const char*const names[]={" nominal_ds="," a6_ds="," legacy_ds="," supported_ds="," context_ds="," elapsed_ds="};
 char b[640];b[0]=0;appendstr(b,sizeof(b),later?"PE LATER RECEIPT v5":"PE RECEIPT v5");
 for(unsigned i=0;i<6;i++){if(v[i]>0x7fffffffu)return;appendstr(b,sizeof(b),names[i]);append_int(b,sizeof(b),(int)v[i]);}
 u32 x[]={r->adaptive,r->adaptive_support,r->robust,r->robust_support,r->weather,r->weather_support,r->point,r->point_j2,r->point_a7};
 static const char*const k[]={" adaptive_ds="," adaptive_support_ds="," robust_ds="," robust_support_ds="," a7_ds="," weather_support_ds="," point_ds="," point_j2_support_ds="," point_a7_support_ds="};
 for(unsigned i=0;i<9;i++){if(x[i]>0x7fffffffu)return;appendstr(b,sizeof(b),k[i]);append_int(b,sizeof(b),(int)x[i]);}
 debug_log(STATE_LOG,b);
}
static void predictive_receipt_arrival(u32 now){pe_receipt_emit(&pe_receipt,now,0);pe_receipt_emit(&pe_later,now,1);}
#endif
