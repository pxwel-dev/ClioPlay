#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
struct Fixture {struct CprTile tile;u32 refs[4];struct CprNode node[5];u32 incoming[3];struct CprBase base[4];u32 sources[1];struct CprArc arc[3];struct CprPoint geom[8];u32 ways[8];};
static void install_fixture(struct Fixture*f){
 memset(f,0,sizeof(*f));f->node[1].first_edge=0;f->node[1].edge_count=1;f->node[3].first_edge=1;f->node[3].edge_count=2;
 for(unsigned i=0;i<3;i++)f->incoming[i]=i;
 f->arc[0]=(struct CprArc){.from=0,.to=1,.left=0};f->arc[1]=(struct CprArc){.from=1,.to=3,.left=2};f->arc[2]=(struct CprArc){.from=1,.to=3,.left=3};
 for(unsigned i=0;i<4;i++)f->base[i]=(struct CprBase){.cost=100,.geom_first=i*2,.geom_count=2};
 f->base[1].src_count=1;f->sources[0]=3;
 f->geom[0]=(struct CprPoint){0,-100};f->geom[1]=(struct CprPoint){0,0};
 f->geom[2]=(struct CprPoint){0,20};f->geom[3]=(struct CprPoint){0,120};
 f->geom[4]=(struct CprPoint){0,0};f->geom[5]=(struct CprPoint){0,20};
 /* second path's geometry stored reversed; directed endpoint and tangent match */
 f->geom[6]=(struct CprPoint){0,20};f->geom[7]=(struct CprPoint){0,0};f->base[3].flags=CPR_ARC_GEOM_REVERSED;f->base[3].cost=200;
 memset(&rh,0,sizeof(rh));rh.nodes=5;rh.route_edges=rh.ch_arcs=3;rh.base_edges=4;rh.src_refs=1;rh.geom_points=8;
 rh.node_off=offsetof(struct Fixture,node);rh.edge_off=offsetof(struct Fixture,incoming);rh.base_off=offsetof(struct Fixture,base);rh.src_off=offsetof(struct Fixture,sources);rh.arc_off=offsetof(struct Fixture,arc);rh.geom_off=offsetof(struct Fixture,geom);
}
static struct G8Workspace work;static struct G8CprContext ctx;
static enum G8Status run(struct Fixture*f,size_t size){FILE*fp=tmpfile();assert(fp&&fwrite(f,1,size,fp)==size&&!fflush(fp));routefd=fileno(fp);routeok=1;route_status=R_IDLE;atlas_probe=0;route_data_generation++;struct G8Fix a={0,90,100,0,1000,250,1},b={1,10,100,0,7000,250,7};enum G8Status s=g8_cpr_recover(&a,&b,0,0,&ctx,&work);fclose(fp);routeok=0;routefd=-1;return s;}
static void live_pipeline(void){
 struct Fixture f;install_fixture(&f);s32 origin=1124;
 for(unsigned i=0;i<8;i++)f.geom[i].lon+=origin;
 f.tile=(struct CprTile){tile_div(origin,6),tile_div(0,6),0,4};for(unsigned i=0;i<4;i++){f.refs[i]=i;f.ways[i*2]=42+i;}
 rh.flags=2;rh.tiles=1;rh.tile_refs=4;rh.tile_off=offsetof(struct Fixture,tile);rh.tref_off=offsetof(struct Fixture,refs);rh.minlon=origin-100;rh.maxlon=origin+120;rh.minlat=rh.maxlat=0;
 FILE*fp=tmpfile();assert(fp&&fwrite(&f,sizeof f,1,fp)==1&&!fflush(fp));routefd=fileno(fp);routeok=1;route_status=R_IDLE;atlas_probe=atlas_ready=0;atlas_route_region=0;route_data_generation++;
 cpr_bcache_count=0;route_geom_map_ok=0;memzero(cpr_tcache_count,sizeof(cpr_tcache_count));memzero(cpr_gcache_count,sizeof(cpr_gcache_count));memzero(cpr_rcache_count,sizeof(cpr_rcache_count));
 pref.learn_history=1;ni_notice_pending=0;pref.debug=0;mob_recording=mob_started=1;mob_rmc_speed=250;mob_rmc_heading=90;
 for(unsigned cycle=0;cycle<3;cycle++){
  mob_session_generation++;traffic_learning_reset();ld_reset();mob_stage_n=0;memzero(ml_stage_cls,sizeof(ml_stage_cls));
  s32 pos[]={-30,-10,30,50};u32 ms[]={1000,3000,9000,11000};
  for(unsigned i=0;i<4;i++){
   if(i==3){assert(g8_runtime.pending&&ld_counts[LD_g8_pending]==1&&!ld_counts[LD_g8_attempts]);if(cycle==1)route_data_generation++;if(cycle==2){pref.learn_history=0;mob_stop_recording();pref.learn_history=1;break;}}
   mob_rmc_point=(struct MobPoint){0,origin+pos[i]};mob_rmc_ms=ms[i]+cycle*20000u;mob_rmc_epoch=1000+mob_rmc_ms/1000u;traffic_learn_sample();
  }
  if(!cycle){assert(ld_counts[LD_g8_attempts]==1&&ld_counts[LD_g8_assigned]==1&&ld_counts[LD_g8_ambiguous]==1&&ld_counts[LD_g8_contextual]==1&&ld_counts[LD_g8_paths]==2);}
  else if(cycle==1)assert(!ld_counts[LD_g8_attempts]&&ld_counts[LD_g8_dropped]==1);
  else assert(!g8_runtime.valid&&!ld_counts[LD_g8_attempts]);
  assert(!g8_runtime.pending&&!g8_runtime_work.count&&!mob_stage_n&&!ml_stage_cls[0].count);
 }
 /* G8e may arm a directly measured suffix only after a uniquely feasible
  * transition. The missing six seconds are NEVER counted as traversal time. */
 for(unsigned cycle=0;cycle<3;cycle++){
  f.node[3].edge_count=cycle==1?2:1;f.base[1].cls=3;
  assert(!fseek(fp,0,SEEK_SET)&&fwrite(&f,sizeof f,1,fp)==1&&!fflush(fp));
  route_data_generation++;cpr_bcache_count=0;memzero(cpr_gcache_count,sizeof(cpr_gcache_count));memzero(cpr_rcache_count,sizeof(cpr_rcache_count));
  mob_recording=mob_started=1;mob_session_generation++;traffic_learning_reset();ld_reset();mob_stage_n=0;memzero(ml_stage_cls,sizeof(ml_stage_cls));
  s32 pos[]={-30,-10,40,65,90,119};u32 ms[]={1000,3000,9000,11000,13000,15000};
  for(unsigned i=0;i<6;i++){
   mob_rmc_point=(struct MobPoint){0,origin+pos[i]};mob_rmc_ms=ms[i]+100000u+cycle*30000u+(cycle==2&&i>=4?3000u:0u);mob_rmc_epoch=1000+mob_rmc_ms/1000u;traffic_learn_sample();
   if(i==2)assert(g8_runtime.pending&&!g2c.armed&&g2c.first_u>g2c.last.total/8u);
   if(i==3)assert(g2c.recovered_entry==(cycle!=1));
  }
  assert(ld_counts[LD_g8_entry_armed]==(cycle!=1));
  assert(ld_counts[LD_g8_entry_accepted]==(cycle==0));
  assert(ld_counts[LD_g2c_accepted]==(cycle==0));
  if(!cycle){assert(g2c.first_u==20&&g2c.first_ms==109000u&&g2c.moving_ms==6000u&&!g2c.unknown_ms);}
  assert(a6_runtime.journey.nodes[0].count==(cycle==0));
  assert(!mob_stage_n&&!ml_stage_cls[3].count); /* no legacy mutation */
 }
 fclose(fp);routefd=-1;routeok=0;traffic_learning_reset();mob_stop_recording();puts("G8e actual fixed-lag hook: unique late-entry suffix, ambiguous/second-gap abstention, no inferred timing or legacy staging PASS");
}
int main(void){
 struct Fixture f;install_fixture(&f);assert(run(&f,sizeof f)==G8_COMPLETE&&work.count==2);assert(work.path[0].distance==40&&work.path[1].distance==40);assert(g8_occupancy(&work,0)==G8_ONE&&g8_occupancy(&work,1)==G8_ONE);assert(work.path[0].weight>work.path[1].weight);assert(work.path[0].weight+work.path[1].weight==G8_ONE);
 uint32_t reads=ctx.reads;f.node[3].edge_count=1;assert(run(&f,sizeof f)==G8_COMPLETE&&work.count==1&&work.path[0].weight==G8_ONE);f.node[3].edge_count=2;
 f.arc[2].flags=CPR_ARC_SHORTCUT;assert(run(&f,sizeof f)==G8_INVALID&&!work.count);f.arc[2].flags=0;
 f.arc[2].to=4;assert(run(&f,sizeof f)==G8_INVALID&&!work.count);f.arc[2].to=3;
 assert(run(&f,offsetof(struct Fixture,ways)-1)==G8_INVALID&&!work.count);f.sources[0]=5;assert(run(&f,sizeof f)==G8_INVALID&&!work.count);f.sources[0]=3;
 assert(g8_cpr_units((struct CprPoint){0,17999990},(struct CprPoint){0,-17999990})==20);
 struct G8CprVector v;assert(!g8_cpr_vector((struct CprPoint){0,17999990},(struct CprPoint){0,-17999990},&v));
 assert(g8_cpr_cos(0)==1u<<30&&g8_cpr_cos(18000000)==0);
 live_pipeline();printf("CPR raw-reader fixture: legal paths, reverse geometry, restriction and truncation rejection PASS; reads=%u, adapter=%zu, search=%zu bytes\n",reads,sizeof ctx,sizeof work);return 0;
}
