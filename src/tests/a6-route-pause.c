/* Deterministic recorder + real CPR matching and storage; no wall clock,
 * generated GPS, rendering, live services or private traces. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
static const s32 lat=5000192,lon=100000;
static const u32 epoch=820000000u;
static FILE *fixture(void){
 struct Fixture {struct CprTile tile;u32 ref;struct CprBase base;struct CprPoint pts[2];u32 way[2];} g={0};
 g.tile=(struct CprTile){tile_div(lon,6),tile_div(lat,6),0,1};g.base.cost=100;g.base.geom_count=2;g.base.cls=3;g.pts[0]=(struct CprPoint){lat,lon};g.pts[1]=(struct CprPoint){lat+200,lon};g.way[0]=42;
 FILE*f=tmpfile();assert(f&&fwrite(&g,sizeof(g),1,f)==1&&!fflush(f));routefd=fileno(f);routeok=1;memzero(&rh,sizeof(rh));rh.flags=2;rh.tiles=rh.tile_refs=rh.base_edges=1;rh.geom_points=2;
 rh.tile_off=offsetof(struct Fixture,tile);rh.tref_off=offsetof(struct Fixture,ref);rh.base_off=offsetof(struct Fixture,base);rh.geom_off=offsetof(struct Fixture,pts);rh.minlat=lat;rh.maxlat=lat+200;rh.minlon=rh.maxlon=lon;
 cpr_bcache_count=0;route_geom_map_ok=0;memzero(cpr_tcache_count,sizeof(cpr_tcache_count));memzero(cpr_gcache_count,sizeof(cpr_gcache_count));memzero(cpr_rcache_count,sizeof(cpr_rcache_count));return f;
}
static void sample(u32 ms,s32 y,int learn){mob_rmc(ms,epoch+ms/1000,1,y,lon,250,0);assert(mob_sample(ms));if(learn)traffic_learn_sample();}
static void start(u32 ms){
 route_status=R_IDLE;routeok=1;atlas_ready=atlas_probe=0;atlas_route_region=0;pref.learn_history=1;pref.weather_off=1;pref.debug=0;ni_notice_pending=0;
 mob_session_begin(ms,1,lat-700,lon);traffic_learning_reset();
 /* Establish an eligible recorder journey on an approach not in the CPR
  * fixture; only the following arc is provided to the acquisition test. */
 for(unsigned i=1;i<=70;i++)sample(ms+i*1000,lat-700+(s32)i*10,0);
 assert(mob_started&&mob_live.duration>=60&&mob_live.distance>=150);
}
static void traversal(u32 ms){unsigned pos[]={5,30,60,85,115,140,165,190};for(unsigned i=0;i<8;i++)sample(ms+i*2000,lat+(s32)pos[i],1);}
static unsigned stored_count(void){struct A6Model m;struct A6Slot s={0,-1};int r=a6_store_load(&m,&s);assert(r>=0);return r?m.nodes[0].count:0;}
int main(void){
 pref.learn_history=1;ni_notice_pending=0;mob_clear();FILE*f=fixture();route_data_generation=1;
 start(1000);traversal(73000);assert(a6_runtime.journey.nodes[0].count==1&&ld_counts[LD_a6_observations]==1);
 route_status=R_CALC;sample(89000,lat+200,1);
 printf("same-graph calculation: staged=%u blocked=%d aborted=%u\n",a6_runtime.journey.nodes[0].count,a6_runtime.blocked,ld_counts[LD_a6_aborted]);fflush(stdout);
 assert(a6_runtime.active&&!a6_runtime.blocked&&a6_runtime.journey.nodes[0].count==1);
 assert(!g2c.valid&&direct_traversal.arc==ROUTE_NOARC); /* no traversal crosses the pause */
 route_status=R_IDLE;sample(91000,lat+200,1);assert(ld_counts[LD_a6_observations]==1);assert(mob_finish(92000)&&stored_count()==1);
 /* After a restart, a parked owner can plan a route or sync Link without
  * first recording a moving sample. Refreshing the model never starts a drive. */
 a6_runtime_clear();
 ni_notice_pending=1;
 a6_runtime_prepare(route_data_generation,atlas_route_region);
 assert(!a6_runtime.ready&&!a6_runtime.active);
 ni_notice_pending=0;
 a6_runtime_prepare(route_data_generation,atlas_route_region);
 assert(a6_runtime.ready&&!a6_runtime.active&&a6_runtime.model.nodes[0].count==1);
 u8 snapshot[IQ_BYTES];
 assert(intelligence_sync_encode(snapshot,92000)==IQ_BYTES&&a6_get(snapshot+2)==1);
 /* Calculation before the first observation cannot poison the journey. */
 start(100000);route_status=R_CALC;sample(171000,lat,1);route_status=R_IDLE;traversal(173000);assert(ld_counts[LD_a6_observations]==1);assert(mob_finish(189000)&&stored_count()==2);
 /* Genuine graph change during suspension must still discard staging. */
 start(200000);traversal(272000);assert(a6_runtime.journey.nodes[0].count==1);route_status=R_CALC;route_data_generation++;sample(288000,lat+200,1);assert(a6_runtime.blocked&&!a6_runtime.active);route_status=R_IDLE;sample(290000,lat+200,1);assert(mob_finish(291000)&&stored_count()==2);
 /* Missing graph remains a hard invalidation. */
 start(300000);traversal(372000);routeok=0;sample(388000,lat+200,1);assert(a6_runtime.blocked&&!a6_runtime.active);assert(mob_finish(389000)&&stored_count()==2);
 fclose(f);routefd=-1;mob_clear();puts("PASS: same-graph calculation, durable commit, first observation, graph change and missing graph");return 0;
}
