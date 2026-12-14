/* Actual native predictor, clock/forecast query, acquisition and file tests. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include "intelligence-fixture.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
static const u32 UTC=1800000010u;
static void wx_pack(s32 lat,s32 lon,u8 rain){
 u8 meta[28]={0},codes[80];wfc_put32(meta,1);wfc_put32(meta+4,(u32)(lat/10));wfc_put32(meta+8,(u32)(lon/10));wfc_put32(meta+12,UTC);wfc_put32(meta+20,UTC-UTC%3600u);meta[24]=1;meta[25]=1;
 unsigned pos=0;for(unsigned j=0;j<8;j++)for(unsigned k=0;k<h2_count[j];k++)codes[pos++]=j==3?30:j==4&&k?rain:j==7?64:(1u<<h2_width[j])-1;
 forecast_live.count=1;assert(h2_pack(forecast_live.records[0],meta,codes,80));forecast_store_ready=1;pr_wx_generation++;
}
static void wx(u32 now,s32 lat,s32 lon,u8 rain){
 forecast_reset_session();pref.weather_off=0;pref.date_offset_days=0;mob_rmc_generation++;mob_rmc_ms=now;mob_rmc_fix=gps.fix=1;mob_rmc_epoch=UTC-946684800u;assert(forecast_clock_bind(UTC,now));wx_pack(lat,lon,rain);
}
static void kernel_and_store(void){
 struct PrState s={0};struct PrFactors f;pr_factors(&s,1000,&f);assert(f.q[3]==PR_ONE&&!f.n[3]);
 for(unsigned i=0;i<3;i++)pr_observe(&s,1000+i*1000,3,1200,600,5000,0,0,0,PR_NO_WEATHER);
 pr_factors(&s,3000,&f);assert(f.n[3]==3&&f.q[3]>PR_ONE&&f.q[3]<=6144&&f.q[2]==PR_ONE);pr_factors(&s,303000,&f);assert(!f.n[3]);
 pr_observe(&s,4000,3,1200,600,5000,0,0,1000,0);assert(!s.weather_stage[3][0].count);pr_observe(&s,4000,3,1200,600,1000,0,3000,0,0);assert(s.weather_stage[3][0].count==1&&s.recent_n==3);pr_abort(&s);assert(!s.weather_stage[3][0].count&&!s.recent_n);
 for(unsigned j=0;j<8;j++){for(unsigned i=0;i<3;i++)pr_observe(&s,1000,3,j<4?300:900,600,5000,0,0,0,j<4?0:2);pr_commit(&s);}
 assert(pr_weather_factor(&s,3,0)<PR_ONE&&pr_weather_factor(&s,3,2)>PR_ONE&&pr_weather_factor(&s,4,2)==PR_ONE);
 pref.weather_off=0;assert(a6_request_purge());struct A6Slot slot={0,-1},got;struct PrMoment w[8][4]={0};assert(a7_store_save(s.weather,&slot)&&a7_store_save(s.weather,&slot)&&a7_store_load(w,&got)&&got.generation==2&&!memcmp(w,s.weather,sizeof w));
 /* Corrupt newest weather record with valid CRC but out-of-range ratio. */
 u8 wire[A7_STORE_BYTES];int fd=(int)s_open(A7_BACKUP,O_RDWR_,0);assert(fd>=0&&s_read(fd,wire,sizeof wire)==sizeof wire);a6_put(wire+44+(3*4+2)*8,0);a6_put(wire+sizeof(wire)-4,a6_crc(wire,sizeof(wire)-4));assert(s_lseek(fd,0,SEEK_SET_)==0&&s_write(fd,wire,sizeof wire)==sizeof wire&&!s_close(fd));assert(a7_store_load(w,&got)&&got.generation==1&&!memcmp(w,s.weather,sizeof w));
 /* Two valid conflicting generations are not an invitation to reset history. */
 struct PrMoment different[8][4];memcpy(different,w,sizeof different);different[3][2].ratio=PR_ONE;struct A6Slot other={0,0};assert(a7_store_save(different,&other)&&a7_store_load(w,&got)==-1);
 assert(state_mark(A7_REVOKE)&&!a7_store_load(w,&got)&&!a7_store_save(s.weather,&got));assert(a7_request_purge()&&!a7_revoked());pr_weather_clear(&s);assert(pr_weather_factor(&s,3,2)==PR_ONE);
}
static void live(void){
 struct Fixture {struct CprTile tile;u32 ref;struct CprBase base;struct CprPoint pts[2];u32 way[2];} g={0};
 s32 lat=5000192,lon=100000;g.tile=(struct CprTile){tile_div(lon,6),tile_div(lat,6),0,1};g.base.cost=100;g.base.geom_count=2;g.base.cls=3;g.pts[0]=(struct CprPoint){lat,lon};g.pts[1]=(struct CprPoint){lat+200,lon};g.way[0]=42;
 FILE*f=tmpfile();assert(f&&fwrite(&g,sizeof(g),1,f)==1&&!fflush(f));routefd=fileno(f);routeok=1;route_data_generation++;memzero(&rh,sizeof(rh));rh.flags=2;rh.tiles=rh.tile_refs=rh.base_edges=1;rh.geom_points=2;
 rh.tile_off=offsetof(struct Fixture,tile);rh.tref_off=offsetof(struct Fixture,ref);rh.base_off=offsetof(struct Fixture,base);rh.geom_off=offsetof(struct Fixture,pts);rh.minlat=lat;rh.maxlat=lat+200;rh.minlon=rh.maxlon=lon;cpr_bcache_count=0;route_geom_map_ok=0;
 memzero(cpr_tcache_count,sizeof(cpr_tcache_count));memzero(cpr_gcache_count,sizeof(cpr_gcache_count));memzero(cpr_rcache_count,sizeof(cpr_rcache_count));
 pref.learn_history=1;pref.debug=0;ni_notice_pending=0;mob_clear();mob_recording=mob_started=1;route_status=R_IDLE;atlas_ready=atlas_probe=0;atlas_route_region=0;mob_rmc_speed=250;mob_rmc_heading=0;mob_session_generation++;traffic_learning_reset();a6_runtime_context(route_data_generation,0,mob_session_generation,1);
 /* Seed one accepted completed base-model observation to enable pre-update residuals. */
 fixture_a6_add(3,100,120,100,100,12000,0,0,0);a6_runtime_finish(1,route_data_generation,0,mob_session_generation);assert(a6_runtime.model.nodes[0].count==1);mob_session_generation++;a6_runtime_context(route_data_generation,0,mob_session_generation,1);
 u32 now=s_now_ms();wx(now,lat,lon,16);assert(pr_forecast_bin(now,0,lat,lon)==2);assert(pr_forecast_bin(now,0,lat+1000000,lon)==PR_NO_WEATHER);
 unsigned pos[]={5,30,60,85,115,140,165,190};
 for(unsigned i=0;i<8;i++){mob_rmc_point=(struct MobPoint){lat+(s32)pos[i],lon};mob_rmc_ms=now+i*2000u;mob_rmc_epoch=UTC-946684800u+i*2;traffic_learn_sample();if(!i)assert(pr_wx_entry.valid&&pr_wx_entry.bin==2);if(i==2){/* Replace forecast after entry; no retrospective relabelling. */wx_pack(lat,lon,0);}}
 assert(pr_state.weather_stage[3][2].count==1&&!pr_state.weather_stage[3][0].count&&!pr_wx_entry.valid);
 /* Completed weather moments, persisted only on successful A6 publication. */
 pr_abort(&pr_state);for(unsigned j=0;j<8;j++){for(unsigned i=0;i<3;i++){fixture_a6_add(3,100,120,100,100,12000,0,0,0);fixture_pr_observe(now,3,100,j<4?60:180,5000,0,0,0,j<4?0:2);}a6_runtime_finish(1,route_data_generation,0,mob_session_generation);mob_session_generation++;a6_runtime_context(route_data_generation,0,mob_session_generation,1);}
 assert(pr_weather_supported(&pr_state,3,2));struct PrMoment loaded[8][4];struct A6Slot got;assert(a7_store_load(loaded,&got)&&loaded[3][2].count==4);
 /* Restart and graph switch preserve both learned aggregates. */
 u32 a6count=a6_runtime.model.nodes[0].count;u32 wxq=pr_weather_factor(&pr_state,3,2);a6_runtime_clear();route_data_generation++;a6_runtime_context(route_data_generation,0,mob_session_generation,1);assert(a6_runtime.model.nodes[0].count==a6count&&pr_weather_factor(&pr_state,3,2)==wxq);
 now=s_now_ms();wx(now,lat,lon,16);assert(!pr_state.recent_n);
 route_status=R_READY;route_query_avoid_soft=0;route_n=2;route_head=0;route_result_cost=100;route_seg_arc[1]=0;route_seg_cost[1]=100;route_lat[0]=lat;route_lon[0]=lon;
 pref.debug=1;prediction_engine_service(now);assert(pe_runtime.valid&&pe_runtime.weather_support==100&&pe_runtime.weather>pe_runtime.result.expected);assert(pe_runtime.point.ds==pe_runtime.weather&&pe_runtime.point.a7_support==100&&!pe_runtime.point.j2_support);
 trip.active=1;trip.count=1;trip.active_idx=0;trip.paused=0;u32 active_ds;
 assert(route_prediction(now).personal&&route_prediction(now).regional_ds==pe_runtime.weather);
 pref.weather_off=1;assert(route_prediction(now).personal&&route_prediction(now).regional_ds==pe_runtime.result.expected);pref.weather_off=0;
 trip.active=0;trip.count=0;
 /* Real primary route extraction + alternative point candidate using actual
  * entry geometry. All-or-none forecast selection, direct and long-route
  * certificate, budget and invalidation. No live route selection changes. */
 static struct RouteOptions compare;memzero(&compare,sizeof(compare));compare.count=2;
 rp_wx_running=1;rp_wx_budget=PW_CAP;rp_wx_generation=pr_wx_generation;rp_wx_now=now;
 rp_fill_primary(now);assert(rp_alt[0].point_valid&&rp_alt[0].point_weather_valid&&rp_alt[0].point_integrated==pe_runtime.weather&&rp_alt[0].point_a7_support==100);
 compare.alt[0]=rp_alt[0];
 struct RpEstimate e={0};rp_point_begin(&e,now,4000);assert(e.point_ok&&e.wx_ok);
 for(unsigned i=0;i<40;i++)rp_point_arc(&e,0,100,0,0,0);
 rp_point_finish(&compare.alt[1],&e,4000);assert(compare.alt[1].point_valid&&compare.alt[1].point_weather_valid&&compare.alt[1].point_a7_support==4000&&rp_wx_budget==30);assert(rp_point_use_weather(&compare));pref.weather_off=1;assert(!rp_point_use_weather(&compare));pref.weather_off=0;rp_wx_now=now-2501;assert(!rp_point_use_weather(&compare));rp_wx_now=now;
 /* Neither route may be compared with a partially corrected alternative. */
 struct RpEstimate far={0};rp_point_begin(&far,now,200);rp_point_arc(&far,0,100,1,lat,lon);rp_point_arc(&far,0,100,1,lat+1000000,lon);rp_point_finish(&compare.alt[1],&far,200);
 assert(compare.alt[1].point_valid&&!compare.alt[1].point_weather_valid&&!compare.alt[1].point_a7_support&&compare.alt[1].point_integrated==compare.alt[1].point_j2&&!rp_point_use_weather(&compare));
 rp_wx_budget=0;rp_point_finish(&compare.alt[1],&e,4000);assert(!compare.alt[1].point_weather_valid);
 rp_wx_budget=PW_CAP;pr_wx_generation++;rp_point_finish(&compare.alt[1],&e,4000);assert(!compare.alt[1].point_weather_valid&&!rp_point_use_weather(&compare));rp_wx_running=0;
 /* Adaptive min exposure might be <300 ds depending on A6 model; supply longer evidence. */
 for(unsigned i=0;i<4;i++)pr_observe(&pr_state,now,3,1200,600,5000,0,0,0,2);
 pe_runtime.attempted=0;prediction_engine_service(now);assert(pe_runtime.valid&&pe_runtime.adaptive_support==100&&pe_runtime.adaptive>pe_runtime.result.expected&&pe_runtime.robust_support==100&&pe_runtime.robust>pe_runtime.result.expected);
 assert(pe_runtime.point.ds==pe_runtime.robust&&pe_runtime.point.j2_support==100&&!pe_runtime.point.a7_support);
 /* Same supported route in ordinary mode: no J1 or A7-only comparison. */
 struct PePoint diagnostic_point=pe_runtime.point;u32 diagnostic_queries=pe_runtime.weather_queries;
 pref.debug=0;pe_runtime.attempted=0;prediction_engine_service(now);
 assert(pe_runtime.valid&&!pe_runtime.diagnostic&&!pe_runtime.adaptive_work&&!pe_runtime.adaptive_support&&!pe_runtime.weather_support);
 assert(!memcmp(&pe_runtime.point,&diagnostic_point,sizeof diagnostic_point)&&pe_runtime.weather_queries==diagnostic_queries);
 pref.debug=1;pe_runtime.attempted=0;prediction_engine_service(now);
 assert(pe_runtime.diagnostic&&pe_runtime.adaptive_support==100&&pe_runtime.weather_support==100);

 rp_wx_running=1;rp_wx_budget=PW_CAP;rp_wx_generation=pr_wx_generation;rp_wx_now=now;rp_fill_primary(now);assert(rp_alt[0].point_valid&&rp_alt[0].point_weather_valid&&rp_alt[0].point_integrated==rp_alt[0].point_j2&&!rp_alt[0].point_a7_support&&rp_wx_budget==PW_CAP);rp_wx_running=0;
 trip.active=1;trip.paused=0;trip.count=1;trip.active_idx=0;trip.target[0].lat=lat+200;trip.target[0].lon=lon;pref.debug=1;
 predictive_receipt_service(now);assert(pe_receipt.active&&pe_receipt.weather_support==100&&pe_receipt.robust_support==100&&pe_receipt.point==pe_receipt.robust&&pe_receipt.point_j2==100&&!pe_receipt.point_a7);predictive_receipt_service(now+1);assert(!pe_later.active);
 /* Later landmark is separate, and is issued only after 60 s. */
 mob_rmc_ms=now+60000;prediction_engine_service(now+60000);predictive_receipt_service(now+60000);assert(pe_later.active);predictive_receipt_arrival(now+60001);assert(!pe_receipt.active&&!pe_later.active);
 FILE*log=fopen(STATE_LOG,"r");assert(log);char line[600];unsigned primary=0,later=0;while(fgets(line,sizeof line,log)){if(strstr(line,"PE RECEIPT v5"))primary++;if(strstr(line,"PE LATER RECEIPT v5"))later++;}fclose(log);assert(primary==1&&later==1);
 /* >32 groups: reuse only under an exact cache-derived certificate. */
 now=s_now_ms();wx(now,lat,lon,16);route_n=193;route_head=0;route_result_cost=0;
 for(int i=1;i<193;i++){route_seg_arc[i]=(i%2)?0:ROUTE_NOARC;route_seg_cost[i]=(i%2)?100:10;route_result_cost+=route_seg_cost[i];route_lat[i]=lat;route_lon[i]=lon;}
 pe_invalidate();pe_runtime.attempted=0;for(unsigned k=0;k<8&&!pe_runtime.valid;k++)prediction_engine_service(now);assert(pe_runtime.valid&&pe_runtime.running&&!pe_runtime.weather_support&&pe_runtime.weather==pe_runtime.result.expected);
 for(unsigned i=0;i<40&&pe_runtime.running;i++)prediction_engine_service(now);
 assert(pe_runtime.valid&&pe_runtime.weather_samples.stratified&&pe_runtime.weather_queries<=32&&!pe_runtime.weather_abstain&&pe_runtime.weather_support==9600&&pe_runtime.weather_reused==64&&pe_runtime.weather>pe_runtime.result.expected);
 printf("Long-route A7: %u work items, %u certified reused groups, %u/%u ds nominal support\n",pe_runtime.weather_queries,pe_runtime.weather_reused,pe_runtime.weather_support,pe_runtime.nominal);
 diagnostic_point=pe_runtime.point;diagnostic_queries=pe_runtime.weather_queries;u32 diagnostic_reused=pe_runtime.weather_reused;
 pref.debug=0;pe_invalidate();pe_runtime.attempted=0;
 for(unsigned i=0;i<48&&(!pe_runtime.valid||pe_runtime.running);i++)prediction_engine_service(now);
 assert(pe_runtime.valid&&!pe_runtime.running&&!pe_runtime.diagnostic&&!pe_runtime.adaptive_work&&!pe_runtime.weather_support);
 assert(!memcmp(&pe_runtime.point,&diagnostic_point,sizeof diagnostic_point)&&pe_runtime.weather_queries==diagnostic_queries&&pe_runtime.weather_reused==diagnostic_reused);
 pref.debug=1;

 /* Proof abstains for distant boxes, crossing rain intervals and discordant
  * anchors. Compare direct H2 query with certified entries (no learned fit). */
 struct PeWxStratum box={.minlat=lat,.maxlat=lat+100,.minlon=lon,.maxlon=lon+100,.n=2};
 assert(pr_forecast_stratum_bin(now,0,100,&box)==2);
 assert(pr_forecast_bin(now,0,lat,lon)==2&&pr_forecast_bin(now,100,lat+100,lon+100)==2);
 assert(pr_forecast_stratum_bin(now,0,3600,&box)==PR_NO_WEATHER);
 box.maxlat=lat+40000;assert(pr_forecast_stratum_bin(now,0,100,&box)==PR_NO_WEATHER);box.maxlat=lat+100;
 u8 first[92];memcpy(first,forecast_live.records[0],92);wx_pack(lat+100,lon+100,0);memcpy(forecast_live.records[1],first,92);wfc_put32(forecast_live.records[1],2);forecast_live.count=2;
 assert(pr_forecast_stratum_bin(now,0,100,&box)==PR_NO_WEATHER);wx_pack(lat,lon,16);
 /* Cache generation invalidation during optional work retains A6, no mixed
  * forecast generations. A moved head invalidates the stale point too. */
 pe_invalidate();pe_runtime.attempted=0;for(unsigned k=0;k<8&&!pe_runtime.valid;k++)prediction_engine_service(now);assert(pe_runtime.valid&&pe_runtime.running);
 pr_wx_generation++;prediction_engine_service(now);assert(pe_runtime.valid&&!pe_runtime.running&&!pe_runtime.weather_support&&pe_runtime.weather==pe_runtime.result.expected);
 pe_invalidate();pe_runtime.attempted=0;for(unsigned k=0;k<8&&!pe_runtime.valid;k++)prediction_engine_service(now);assert(pe_runtime.valid&&pe_runtime.running);
 route_head=1;route_result_cost-=route_seg_cost[1];prediction_engine_service(now);assert(!pe_runtime.valid&&!pe_runtime.running);route_head=0;route_result_cost+=route_seg_cost[1];
 /* Revocation drops A7 on disk and RAM, preserves A6. */
 assert(forecast_set_enabled(0));assert(!pr_state.weather[3][2].count&&!pe_runtime.valid&&!pe_receipt.seen&&a6_runtime.model.nodes[0].count==a6count);pref.debug=0;trip.active=0;
 a6_runtime_clear();a6_runtime_context(route_data_generation,0,mob_session_generation,1);assert(a6_runtime.model.nodes[0].count==a6count&&!pr_state.weather[3][2].count);assert(forecast_set_enabled(1));assert(!a7_store_load(loaded,&got));
 /* Failed A7 publication does not block a successful A6 commit. */
 assert(!mkdir(A7_FILE,0700));for(unsigned i=0;i<3;i++){fixture_a6_add(3,100,100,100,100,10000,0,0,0);fixture_pr_observe(now,3,100,100,10000,0,0,0,2);}a6_runtime_finish(1,route_data_generation,0,mob_session_generation);assert(a7_store_fault&&!a6_store_fault&&a6_runtime.model.nodes[0].count==a6count+1&&!pr_state.weather[3][2].count);assert(!rmdir(A7_FILE));
 /* Failed opt-out blocks re-enable and prevents stale restoration. */
 assert(!mkdir(A7_FILE,0700));assert(!forecast_set_enabled(0)&&pref.weather_off&&a7_purge_pending&&a7_revoked());assert(!forecast_set_enabled(1)&&pref.weather_off);assert(!rmdir(A7_FILE));assert(forecast_set_enabled(1)&&!pref.weather_off&&!a7_purge_pending&&!a7_revoked());
 mob_clear();fclose(f);routefd=-1;routeok=0;
}
int main(void){kernel_and_store();live();printf("Predictive residual: entry capture, A7 persistence and opt-out, A7 route, J1/J2, receipts PASS; state=%zu bytes, A7 slot=%u bytes\n",sizeof(struct PrState),A7_STORE_BYTES);return 0;}
