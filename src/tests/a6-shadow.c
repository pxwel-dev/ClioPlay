/* Real host recorder lifecycle and native G2C staging; no private history. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include "intelligence-fixture.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
static void eligible(u32 start){
 u32 epoch=mob_epoch(2026,1,1,12,0,0);mob_session_begin(start,1,5000000,100000);
 for(unsigned i=1;i<=70;i++){mob_rmc(start+i*1000u,epoch+i,1,5000000+(s32)i*10,100000,250,0);mob_sample(start+i*1000u);}
 assert(mob_started&&mob_live.duration>=60&&mob_live.distance>=150);
 a6_runtime_context(route_data_generation,atlas_route_region,mob_session_generation,1);
 fixture_a6_add(3,100,200,100,100,18000,0,0,2000);
 assert(a6_runtime.journey.nodes[0].count==1);
}
static void lifecycle(void){
 pref.learn_history=1;ni_notice_pending=0;pref.debug=0;route_data_generation=4;atlas_route_region=2;mob_clear();
 eligible(1000);assert(!a6_runtime.model.nodes[0].count&&ld_counts[LD_a6_observations]==1&&ld_counts[LD_a6_recovered]==1&&ld_counts[LD_a6_predicted_ds]==100);
 assert(mob_finish(72000));assert(a6_runtime.model.nodes[0].count==1&&!a6_runtime.active);
 eligible(100000);assert(ld_counts[LD_a6_predicted_ds]>100);assert(mkdir(MOB_TEMP,0700)==0);assert(!mob_finish(171000));assert(rmdir(MOB_TEMP)==0);assert(a6_runtime.model.nodes[0].count==1);
 eligible(200000);route_data_generation++;a6_runtime_context(route_data_generation,atlas_route_region,mob_session_generation,1);assert(!a6_runtime.active&&a6_runtime.blocked&&a6_runtime.model.nodes[0].count==1);assert(mob_finish(271000));assert(a6_runtime.model.nodes[0].count==1);
 eligible(300000);a6_runtime_context(route_data_generation,atlas_route_region,mob_session_generation,0);assert(!a6_runtime.active&&a6_runtime.blocked);a6_runtime_context(route_data_generation,atlas_route_region,mob_session_generation,1);assert(!a6_runtime.active);assert(mob_finish(371000));assert(a6_runtime.model.nodes[0].count==1);
 eligible(400000);assert(mob_finish(471000));assert(a6_runtime.model.nodes[0].count==2);
 pref.learn_history=0;mob_stop_recording();assert(!a6_runtime.ready);pref.learn_history=1;eligible(500000);assert(mob_finish(571000));mob_clear();assert(!a6_runtime.ready);
}
static void pipeline(void){
 struct Fixture {struct CprTile tile;u32 ref;struct CprBase base;struct CprPoint pts[2];u32 way[2];} g={0};
 s32 lat=5000192,lon=100000;g.tile=(struct CprTile){tile_div(lon,6),tile_div(lat,6),0,1};g.base.cost=100;g.base.geom_count=2;g.base.cls=3;g.pts[0]=(struct CprPoint){lat,lon};g.pts[1]=(struct CprPoint){lat+200,lon};g.way[0]=42;
 FILE*f=tmpfile();assert(f&&fwrite(&g,sizeof(g),1,f)==1&&!fflush(f));routefd=fileno(f);routeok=1;memzero(&rh,sizeof(rh));rh.flags=2;rh.tiles=rh.tile_refs=rh.base_edges=1;rh.geom_points=2;
 rh.tile_off=offsetof(struct Fixture,tile);rh.tref_off=offsetof(struct Fixture,ref);rh.base_off=offsetof(struct Fixture,base);rh.geom_off=offsetof(struct Fixture,pts);rh.minlat=lat;rh.maxlat=lat+200;rh.minlon=rh.maxlon=lon;cpr_bcache_count=0;route_geom_map_ok=0;
 memzero(cpr_tcache_count,sizeof(cpr_tcache_count));memzero(cpr_gcache_count,sizeof(cpr_gcache_count));memzero(cpr_rcache_count,sizeof(cpr_rcache_count));
 pref.learn_history=1;pref.debug=0;ni_notice_pending=0;mob_recording=mob_started=1;route_status=R_IDLE;atlas_ready=atlas_probe=0;atlas_route_region=0;mob_rmc_speed=250;mob_rmc_heading=0;
 for(int gap=0;gap<2;gap++){
  mob_session_generation++;traffic_learning_reset();ld_reset();mob_stage_n=0;memzero(ml_stage_cls,sizeof(ml_stage_cls));
  unsigned pos[]={5,30,60,85,115,140,165,190};unsigned ms[]={1000,3000,5000,7000,9000,11000,13000,15000};
  for(unsigned i=0;i<8;i++){if(gap&&i==3)continue;mob_rmc_point=(struct MobPoint){lat+(s32)pos[i],lon};mob_rmc_ms=ms[i]+(u32)gap*20000u;mob_rmc_epoch=1000+mob_rmc_ms/1000u;traffic_learn_sample();}
  assert(ld_counts[LD_g2c_accepted]==1&&ld_counts[LD_a6_observations]==1&&ld_counts[LD_a6_recovered]==(unsigned)gap);
  assert(ld_counts[LD_traversal_accepted]==(gap?0u:1u));assert(mob_stage_n==(gap?0u:1u)&&ml_stage_cls[3].count==(gap?0u:1u));
  a6_runtime_finish(1,route_data_generation,atlas_route_region,mob_session_generation);assert(a6_runtime.model.nodes[0].count==(unsigned)gap+1);
 }
 fclose(f);routeok=0;routefd=-1;mob_clear();
}
int main(void){lifecycle();pipeline();printf("A6 persisted lifecycle and real G2C acquisition PASS; model=%zu stage=%zu runtime=%zu bytes\n",sizeof(struct A6Model),sizeof(struct A6Journey),sizeof(a6_runtime));return 0;}
