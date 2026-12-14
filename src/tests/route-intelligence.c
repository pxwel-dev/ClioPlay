/* Correctness fixture: real CPR base reads, matched fork/join and one-shot
 * start selection. No historical data or estimator tuning. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
static void learned(void){
 a6_runtime_clear();assert(a6_init(&a6_runtime.model,a6_compat,A6_TOTAL));
 for(unsigned i=0;i<A6_NODES;i++)a6_runtime.model.nodes[i]=(struct A6Moment){A6_RATIO_ONE,0,0,32};
 for(unsigned i=0;i<3;i++)a6_runtime.model.nodes[9+3*3+i].ratio=2*A6_RATIO_ONE;
 a6_runtime.model.nodes[1+3].ratio=2*A6_RATIO_ONE;
 a6_runtime.ready=1;a6_runtime.generation=route_data_generation;a6_runtime.region=atlas_route_region;
}
static void forecast_record(u8*r,u32 utc){
 u8 meta[28]={0},codes[80];wfc_put32(meta,1);wfc_put32(meta+12,utc);wfc_put32(meta+20,utc-utc%3600u);meta[24]=meta[25]=1;
 const u8 values[]={114,10,20,26,8,10,3,0};unsigned n=0;
 for(unsigned j=0;j<8;j++)for(unsigned k=0;k<h2_count[j];k++)codes[n++]=(j==4&&!k)?31:values[j];
 assert(n==80&&h2_pack(r,meta,codes,n));
}
int main(void){
 u32 now=s_now_ms();hud_capture_clock=1;hud_capture_ms=now;pref.learn_history=1;ni_notice_pending=0;pref.nav_autonomy=NI_INTELLIGENT;pref.diversions=1;pref.weather_off=1;
 FILE*f=tmpfile();assert(f);struct CprBase b[2]={{.cost=3000,.cls=3},{.cost=3000,.cls=4}};assert(fwrite(b,sizeof b,1,f)==1&&!fflush(f));
 routefd=fileno(f);rh.ver=5;rh.base_edges=2;rh.base_off=0;cpr_bcache_count=0;routeok=1;route_data_generation++;atlas_route_region=0;route_status=R_READY;
 gps.fix=mob_rmc_fix=1;mob_rmc_ms=now;gps.lat=gps.lon=0;route_head=0;route_n=4;trip.active=trip.count=1;trip.active_idx=0;
 learned();
 for(int i=0;i<4;i++){route_lat[i]=0;route_lon[i]=i*100;route_node[i]=i+1;route_seg_arc[i]=route_seg_phys[i]=0;route_seg_cost[i]=i==2?3000:0;}
 route_result_cost=3000;traffic_begin_idx=1;traffic_join_idx=2;traffic_offer_n=2;traffic_region=atlas_route_region;traffic_offer_revision=traffic_route_revision;
 traffic_path[0]=(struct TrafficPoint){0,100,2,0,ROUTE_NOARC,ROUTE_NOARC,0};traffic_path[1]=(struct TrafficPoint){0,200,3,3000,1,1,100};
 assert(traffic_offer_valid());u32 old=0,alt=0,baseline_old,baseline_alt;struct A6Moment m;
 assert(a6_predict(&a6_runtime.model,a6_compat,3,3000,&m,&baseline_old)&&a6_predict(&a6_runtime.model,a6_compat,4,3000,&m,&baseline_alt));
 assert(rp_fork_points(now,0,&old,&alt)&&old==baseline_old&&alt==baseline_alt&&old>alt);
 /* Exact-context support, legal join, stale GPS, opt-out, and soft avoid. */
 a6_runtime.model.nodes[9+3*4+2].count=0;assert(!rp_fork_points(now,0,&old,&alt));a6_runtime.model.nodes[9+3*4+2].count=32;
 traffic_path[1].node++;assert(!rp_fork_points(now,0,&old,&alt));traffic_path[1].node--;
 route_query_avoid_soft=1;assert(!rp_fork_points(now,0,&old,&alt));route_query_avoid_soft=0;
 pref.learn_history=0;assert(!rp_fork_points(now,0,&old,&alt));pref.learn_history=1;
 trip.count=2;assert(!rp_fork_points(now,0,&old,&alt));trip.count=1;
 assert(!rp_fork_points(now+2501u,0,&old,&alt));
 /* Weather correction uses a shared budget and nominal fork approach. */
 pref.weather_off=0;forecast_reset_session();mob_rmc_generation++;mob_rmc_epoch=1800000000u-946684800u;assert(forecast_clock_bind(1800000000u,now));
 forecast_store_ready=1;forecast_live.count=1;forecast_record(forecast_live.records[0],1800000000u);
 for(unsigned cls=3;cls<=4;cls++){pr_state.weather[cls][0]=(struct PrMoment){PR_ONE,16};pr_state.weather[cls][1]=(struct PrMoment){cls==3?PR_ONE+1000:PR_ONE+500,16};pr_state.weather[cls][3]=(struct PrMoment){PR_ONE,32};}
 /* The first H2 hourly rain slot is missing; query one hour ahead. */
 assert(pr_forecast_bin(now,3600,0,100)==1);
 assert(rp_fork_points(now,36000,&old,&alt)&&old==pr_scale(baseline_old,pr_weather_factor(&pr_state,3,1))&&alt==pr_scale(baseline_alt,pr_weather_factor(&pr_state,4,1))&&rp_wx_budget==30&&rp_fork_weather_used);
 pr_state.weather[4][1].count=0;pr_state.weather[4][2]=(struct PrMoment){PR_ONE+1000,16}; /* eligible class, wrong bin */
 assert(rp_fork_points(now,36000,&old,&alt)&&old==baseline_old&&alt==baseline_alt&&!rp_fork_weather_used);
 pref.weather_off=1;assert(rp_fork_points(now,36000,&old,&alt)&&old==baseline_old&&alt==baseline_alt);
 /* A real service update publishes the new saving but cannot borrow legacy
  * calibration. A later neutral point comparison withdraws the offer. */
 mob_recording=mob_started=1;mob_current_epoch=mob_rmc_epoch;mob_clock_ms=now;
 pref.nav_auto_traffic=1;gps.mph10=100;route_seg_m[1]=150;route_seg_cost[1]=300;
 traffic_offer_serial++;ni_offer_begin_view();
 ni_route_service(now);assert(traffic_offer_valid()&&ni_offer_view.delta_known&&traffic_saving==baseline_old-baseline_alt&&!ni_undo.valid);
 for(unsigned j=0;j<3;j++)a6_runtime.model.nodes[9+3*3+j].ratio=A6_RATIO_ONE;
 a6_runtime.model.nodes[1+3].ratio=A6_RATIO_ONE;
 now+=15000;hud_capture_ms=mob_rmc_ms=now;ni_route_service(now);assert(!traffic_offer_valid()&&!ni_undo.valid);
 route_seg_cost[1]=0;learned();
 /* Point recommendation is single use, respects autonomy and saved path. */
 static struct ChState fake;chst=&fake;route_query_lat=car_lat();route_query_lon=car_lon();route_target_lat=trip.target[0].lat;route_target_lon=trip.target[0].lon;
 rp_count=2;rp_wx_now=now;rp_alt[0].point_valid=rp_alt[1].point_valid=1;rp_alt[0].point_j2=5000;rp_alt[1].point_j2=4000;
 assert(rp_preview_capture(now)==1&&rp_auto_start_choice(&trip,1,0,now)==1);
 assert(rp_auto_start_choice(&trip,0,0,now)==-1&&rp_auto_start_choice(&trip,1,1,now)==-1);
 pref.nav_autonomy=NI_MANUAL;assert(rp_auto_start_choice(&trip,1,0,now)==-1);pref.nav_autonomy=NI_INTELLIGENT;
 trip.count=2;assert(rp_auto_start_choice(&trip,1,0,now)==-1);trip.count=1;
 route_head=1;route_seg_cost[1]=100;rp_point_preview.head=1;assert(rp_auto_start_choice(&trip,1,0,now)==-1);
 route_seg_cost[1]=0;assert(rp_auto_start_choice(&trip,1,0,now)==1);
 chst=0;fclose(f);puts("Personalised fork costs, common weather fallback, supported starts and explicit-choice guards PASS");return 0;
}
