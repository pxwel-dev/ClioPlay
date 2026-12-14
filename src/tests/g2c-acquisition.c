/* Synthetic selected timing and independent direct road/class staging. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
static struct G2cObservation o;
static int observe(u32 arc,u32 along,u32 ms,unsigned unique){
 struct TgFix f={arc,along,300,4,ms,250,1000+ms/1000};
 g2c_context(1,2,3,ms);
 return g2c_observe(&f,unique,42,&o);
}
static void start(void){g2c_reset();assert(!observe(0,5,1000,1));assert(!observe(0,45,3000,1));}
/* Actual traffic_learn_sample integration with a single synthetic CPR arc.
 * It verifies the selected staging path, not just the state machine. */
static void pipeline(void){
 struct Fixture {struct CprTile tile;u32 ref;struct CprBase base;struct CprPoint pts[2];u32 way[2];} g={0};
 s32 lat=5000192,lon=100000; /* all points lie in one synthetic tile */
 g.tile=(struct CprTile){tile_div(lon,6),tile_div(lat,6),0,1};
 g.base.cost=100;g.base.geom_count=2;g.base.cls=3;g.pts[0]=(struct CprPoint){lat,lon};g.pts[1]=(struct CprPoint){lat+200,lon};g.way[0]=42;
 FILE*f=tmpfile();assert(f&&fwrite(&g,sizeof(g),1,f)==1&&!fflush(f));
 routefd=fileno(f);routeok=1;memzero(&rh,sizeof(rh));rh.flags=2;rh.tiles=rh.tile_refs=rh.base_edges=1;rh.geom_points=2;
 rh.tile_off=offsetof(struct Fixture,tile);rh.tref_off=offsetof(struct Fixture,ref);rh.base_off=offsetof(struct Fixture,base);rh.geom_off=offsetof(struct Fixture,pts);
 rh.minlat=lat;rh.maxlat=lat+200;rh.minlon=rh.maxlon=lon;cpr_bcache_count=0;route_geom_map_ok=0;
 memzero(cpr_tcache_count,sizeof(cpr_tcache_count));memzero(cpr_gcache_count,sizeof(cpr_gcache_count));memzero(cpr_rcache_count,sizeof(cpr_rcache_count));
 pref.learn_history=pref.debug=1;ni_notice_pending=0;mob_recording=mob_started=1;route_status=R_IDLE;atlas_ready=atlas_probe=0;atlas_route_region=0;
 mob_rmc_speed=250;mob_rmc_heading=0;
 for(int gap=0;gap<2;gap++){
  traffic_learning_reset();ld_reset();mob_stage_n=0;memzero(ml_stage_cls,sizeof(ml_stage_cls));
  unsigned pos[]={5,30,60,85,115,140,165,190};unsigned ms[]={1000,3000,5000,7000,9000,11000,13000,15000};
  for(unsigned i=0;i<8;i++){
   if(gap&&i==3)continue;
   mob_rmc_point=(struct MobPoint){lat+(s32)pos[i],lon};mob_rmc_ms=ms[i]+(u32)gap*20000u;mob_rmc_epoch=1000+mob_rmc_ms/1000u;traffic_learn_sample();
  }
  assert(ld_counts[LD_g2c_accepted]==1);
  assert(ld_counts[LD_g2c_accepted_gap]==(unsigned)gap);
  assert(ld_counts[LD_traversal_accepted]==(gap?0u:1u));
  unsigned expect=gap?0u:1u;
  assert(mob_stage_n==expect&&ml_stage_cls[3].count==expect);
  assert(ld_counts[LD_road_stage]==expect&&ld_counts[LD_class_stage]==expect);
 }
 fclose(f);routeok=0;routefd=-1;traffic_learning_reset();pref.debug=0;
}
int main(void){
 ld_reset();start();
 struct TgFix c[2]={{1,60,300,4,4000,250,1004},{0,70,300,10,4000,250,1004}};
 int unique=1;assert(g2c_pick(c,2,4000,&unique)==1&&!unique);
 assert(g2c_pick(c,2,7000,&unique)==-1);c[1].d2=21;assert(g2c_pick(c,2,4000,&unique)==0&&unique);
 /* Accepted recovered elapsed interval is unknown, not moving time. */
 start();assert(!observe(0,80,5000,1));g2c_missing(6000);
 assert(!observe(0,150,9000,1));assert(g2c.unknown_ms==4000);
 assert(!observe(0,200,11000,1));assert(!observe(0,250,13000,1));
 assert(observe(0,285,15000,1));assert(o.unknown_ms==4000&&o.moving_ms==10000&&!o.slow_ms&&!o.stopped_ms);
 assert(o.covered==280&&o.ds==150);assert(!observe(0,299,16000,1));
 assert(ld_counts[LD_g2c_accepted]==1&&ld_counts[LD_g2c_accepted_gap]==1);
 /* Excessive missing time is not accepted. Different arc/expired/ambiguous
  * endpoint cannot bridge; context switches discard the tentative state. */
 start();g2c_missing(4000);assert(!observe(0,200,11000,1));assert(!observe(0,290,13000,1));
 assert(ld_counts[LD_g2c_excess_unknown]==1);
 start();g2c_missing(4000);assert(!observe(1,150,7000,1));assert(!g2c.unknown_ms&&!g2c.armed);
 start();g2c_missing(4000);assert(!observe(0,150,7000,0));assert(!g2c.unknown_ms&&!g2c.armed);
 start();g2c_context(2,2,3,4000);assert(!g2c.valid);
 start();g2c_context(1,3,3,4000);assert(!g2c.valid);
 start();g2c_context(1,2,4,4000);assert(!g2c.valid);
 start();g2c_context(1,2,3,15001);assert(!g2c.valid);
 start();g2c_context(1,2,3,2999);assert(!g2c.valid);
 start();traffic_learning_reset();assert(!g2c.valid);
 /* Direct observed learning keeps duration categories, no gaps. */
 start();assert(!observe(0,110,5000,1));assert(!observe(0,190,7000,1));assert(observe(0,290,9000,1));
 assert(o.moving_ms==8000&&!o.unknown_ms&&o.ds==84);
 pipeline();
 printf("G2C continuity, bounded recovery, duration accounting, direct-only legacy staging and reset passed. tracker=%zu bytes\n",sizeof(g2c));return 0;
}
