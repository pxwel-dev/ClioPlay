#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
int main(void){
 u32 now=s_now_ms(),out=0;hud_capture_clock=1;hud_capture_ms=now;
 pref.learn_history=1;ni_notice_pending=0;pref.weather_off=1;pref.nav_autonomy=NI_INTELLIGENT;
 routeok=1;route_status=R_READY;gps.fix=mob_rmc_fix=1;mob_rmc_ms=now;route_n=2;route_head=0;route_result_cost=18000;trip.active=1;trip.count=1;trip.active_idx=0;
 a6_runtime.ready=1;a6_runtime.generation=route_data_generation;a6_runtime.region=atlas_route_region;a6_runtime.model.nodes[0].count=3;
 pe_runtime.valid=1;pe_runtime.graph=route_data_generation;pe_runtime.revision=traffic_route_revision;pe_runtime.session=mob_session_generation;pe_runtime.model_count=3;pe_runtime.head=0;pe_runtime.count=2;pe_runtime.nominal=18000;pe_runtime.attempt_ms=now;
 pe_runtime.result=(struct PeResult){18000,21600,18000,14400,0};pe_runtime.robust=25200;pe_runtime.robust_support=14400;pe_runtime.point=(struct PePoint){27000,10000,4400};
 assert(route_prediction(now).personal&&route_prediction(now).regional_ds==25200&&route_prediction_reason(now)==PE_GATE_OK); /* J2, not legacy */
 assert(traffic_remaining_cost()==18000);char b[128];hud_journey_text(b,sizeof b,route_prediction(hud_now_ms()));assert(strstr(b,"42 min"));
 pr_session_revision++;assert(route_prediction(now).personal&&route_prediction(now).regional_ds==21600);pr_session_revision--;
 pe_runtime.result.context=14399;assert(!route_prediction(now).personal&&route_prediction_reason(now)==PE_GATE_SUPPORT);pe_runtime.result.context=14400;
 route_head=1;assert(!route_prediction(now).personal&&route_prediction_reason(now)==PE_GATE_IDENTITY);route_head=0;
 traffic_route_revision++;assert(!route_prediction(now).personal);traffic_route_revision--;
 mob_session_generation++;assert(!route_prediction(now).personal);mob_session_generation--;
 route_result_cost++;assert(!route_prediction(now).personal);route_result_cost--;
 trip.paused=1;assert(!route_prediction(now).personal&&route_prediction_reason(now)==PE_GATE_TRIP);trip.paused=0;trip.count=2;assert(!route_prediction(now).personal);trip.count=1;
 a6_store_fault=1;assert(!route_prediction(now).personal&&route_prediction_reason(now)==PE_GATE_MODEL);a6_store_fault=0;
 pref.learn_history=0;assert(!route_prediction(now).personal);pref.learn_history=1;
 mob_rmc_ms=now+15000;assert(!route_prediction(now+15000).personal);mob_rmc_ms=now;
 /* Same committed-route presentation for every consumer: draft, atlas and multi-leg guards. */
 struct RoutePrediction point=route_prediction(now);assert(point.personal&&point.total_ds==25200&&point.nominal_ds==18000&&point.contextual_ds==21600&&point.context_support_ds==14400&&point.j2_support_ds==14400&&!point.a7_support_ds&&!point.variance_ds);
 trip_draft_valid=1;point=route_prediction(now);assert(!point.personal&&point.total_ds==18000);trip_draft_valid=0;
 atlas_future_cost=1000;point=route_prediction(now);assert(!point.personal&&point.total_ds==19000);atlas_future_cost=0;
 trip.count=2;trip_legs[1].status=TLEG_READY;trip_legs[1].cost_ds=5000;int applied=1;
 assert(route_prediction_stop_cost(1,now,&applied)==23000&&!applied);
 trip_legs[1].status=TLEG_UNREACHABLE;assert(route_prediction_stop_cost(1,now,&applied)==ROUTE_INF&&!applied);trip.count=1;
 /* A7 clock failure drops to J2, not stale integrated point. */
 pref.weather_off=0;assert(route_prediction(now).personal&&route_prediction(now).regional_ds==25200);pref.weather_off=1;
 /* All-route comparison policy, snapshot guards and unchanged legacy ranks. */
 rp_count=2;rp_wx_now=now;rp_alt[0].point_valid=rp_alt[1].point_valid=1;
 rp_alt[0].point_j2=21600;rp_alt[1].point_j2=21000;rp_alt[0].cost_ds=18000;rp_alt[1].cost_ds=19000;rp_alt[0].rank_ds=18000;rp_alt[1].rank_ds=19000;
 assert(rp_preview_capture(now)==1&&rp_preview_current(&rp_main,now));int personal=0;
 /* Both selected prediction domains reject common identity changes. */
 route_data_generation++;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now));route_data_generation--;
 traffic_route_revision++;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now));traffic_route_revision--;
 mob_session_generation++;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now));mob_session_generation--;
 a6_runtime.model.nodes[0].count++;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now));a6_runtime.model.nodes[0].count--;
 a6_purge_pending=1;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now));a6_purge_pending=0;
 a6_store_fault=1;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now));a6_store_fault=0;
 mob_rmc_ms=now-2500u;assert(route_prediction(now).personal&&rp_preview_current(&rp_main,now));
 mob_rmc_ms=now-2501u;assert(!route_prediction(now).personal&&!rp_preview_current(&rp_main,now)&&route_prediction_reason(now)==PE_GATE_FIX);mob_rmc_ms=now;
 assert(rp_preview_duration(&rp_main,0,now,&personal)==21600&&personal);assert(rp_preview_duration(&rp_main,1,now,&personal)==21000&&personal);
 /* Match the highlighted tile even before applying it. With a stale
  * snapshot both the tile and the destination revert to ordinary time. */
 struct RpPillContent pill;
 gps.hour=23;gps.min=30;rp_mode=RP_MODE_ROUTE;
 copystr(trip.target[0].name,sizeof(trip.target[0].name),"Home");
 rp_selected=0;rp_pill_build(&pill,W,now);
 assert(pill.count>=2&&streq(pill.seg[1].text,"00:06"));
 rp_selected=1;rp_pill_build(&pill,W,now);
 assert(pill.count>=2&&streq(pill.seg[1].text,"00:05"));
 rp_pill_build(&pill,W,now+15000);
 assert(pill.count>=2&&streq(pill.seg[1].text,"00:02"));
 rp_mode=RP_MODE_NONE;rp_selected=0;
 assert(rp_alt[0].rank_ds==18000&&rp_alt[1].rank_ds==19000);
 rp_alt[1].point_valid=0;assert(!rp_preview_current(&rp_main,now));assert(rp_preview_duration(&rp_main,1,now,&personal)==19000&&!personal);assert(rp_preview_capture(now)==-1);
 rp_alt[1].point_valid=1;rp_alt[1].point_j2=21301;assert(rp_preview_capture(now)==0);rp_alt[1].point_j2=21300;assert(rp_preview_capture(now)==1);
 pref.learn_history=0;assert(!rp_preview_current(&rp_main,now));pref.learn_history=1;
 route_head=1;assert(!rp_preview_current(&rp_main,now));route_head=0;
 mob_rmc_ms=now+15000;assert(!rp_preview_current(&rp_main,now+15000));
 assert(forecast_route_outlook_reason(now)==WX_GATE_DISABLED);
 struct NiProposal diag={0};enum NiDecisionReason reason;assert(ni_decide_detail(&diag,&reason)==NI_SILENT&&reason==NI_REASON_MODE);
 puts("Controlled active ETA, legacy baseline, 80% gate, exact identity, preview parity and fallback PASS");return 0;
}
