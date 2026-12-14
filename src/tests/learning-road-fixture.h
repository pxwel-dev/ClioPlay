/* One directed CPR segment preceded by an unmapped approach. */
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
