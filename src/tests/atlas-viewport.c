/* Match device boot ordering: load the atlas before any live GPS position. */
#define HOST_TEST 1
#define CLIO_UNICODE 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static u16 outside_pixels[W*H];
static const char*out;
static void shot(const char*name){char p[1024];snprintf(p,sizeof(p),"%s/%s.rgb565",out,name);FILE*f=fopen(p,"wb");assert(f&&fwrite(fb,1,sizeof(fb),f)==sizeof(fb));fclose(f);}
static int outside_frame(int z){
 fill(0,MAP_TOP,W,MAP_BOTTOM-MAP_TOP,C_MAP_BG);memcpy(outside_pixels,fb,sizeof(fb));
 perspective_scale_update();draw_map_geometry(z);
 return !memcmp(fb+MAP_TOP*W,outside_pixels+MAP_TOP*W,(MAP_BOTTOM-MAP_TOP)*W*sizeof(u16));
}
static void position(s32 lat,s32 lon){gps.lat=track_lat=cam_lat=lat;gps.lon=track_lon=cam_lon=lon;track_valid=1;}
static void check_view_coverage(int covered){
 assert(map_view_covered(view_lat(),view_lon())==covered);
 /* A covered tile can still be empty. Only uncovered views must be blank. */
 if(!covered)assert(outside_frame(6));
}
int main(int argc,char**argv){
 assert(argc==2||argc==3);out=argv[1];assert(load_font());assert(cliou_load(CLIO_HOST_ROOT "clio843/maps/fonts.cpf"));
 memzero(&gps,sizeof(gps));gps.hour=-1;pref.language=0;pref.autozoom=0;pref.theme=THEME_NIGHT;gps.mph10=350;auto_zoom_level=6;apply_palette(1);
 lastfix_valid=1;lastfix_lat=5497548;lastfix_lon=-164050;lastfix_course=0;
 assert(startup_present_map(-1,0)&&atlas_ready&&atlas_nr>1);struct CpmHeader boot_header=mh;
 assert(renderer.valid&&render_stats.presents==1&&!routeok);
 int owner=atlas_owner(view_lat(),view_lon());assert(owner>0&&atlas_route_region==owner);
 assert(map_atlas_region==owner);
 for(int i=0;i<4;i++)assert(atlas_map_id[i]!=owner);
 assert(view_lat()>=mh.minlat&&view_lat()<=mh.maxlat&&view_lon()>=mh.minlon&&view_lon()<=mh.maxlon);
 printf("Cold boot: opened %s directly from the saved Newcastle fix.\n",atlas_regions[owner].path);
 int rejected=outside_frame(6);shot("newcastle-saved-fix");
 if(argc==3){assert(!strcmp(argv[2],"--expect-bug")&&rejected);puts("Reproduced: valid Newcastle atlas coverage incorrectly renders Outside map area.");return 0;}
 assert(!rejected);

 /* Fast wake opens fresh map files while the GPS is still acquiring a fix. */
 atlas_unload();
 lastfix_valid=0;
 assert(startup_present_map(owner,1)&&atlas_ready&&atlas_route_region==owner);
 assert(map_atlas_region==owner);
 for(int i=0;i<4;i++)assert(atlas_map_id[i]!=owner);
 lastfix_valid=1;
 sleep_restore_parked_view();
 update_smooth_track();
 assert(!gps.fix&&track_valid&&atlas_owner(view_lat(),view_lon())==owner);
 assert(!outside_frame(6));
 assert(!memcmp(&mh,&boot_header,sizeof(mh)));
 /* A retained route pack takes precedence over the parked position. */
 atlas_unload();assert(load_map_for_region(0)&&atlas_route_region==0);
 assert(map_view_covered(lastfix_lat,lastfix_lon)&&!outside_frame(6));
 atlas_unload();assert(load_map_for_region((int)ATLAS_MAX_REGIONS)&&atlas_route_region==owner);
 puts("Fast wake: opened the retained region once and rendered the parked view before GPS.");

 /* Live GPS must also work without changing the initially opened region. */
 gps.fix=1;position(lastfix_lat,lastfix_lon);update_road_context();assert(roadctx.valid);
 for(int night=0;night<2;night++){pref.theme=night?THEME_NIGHT:THEME_DAY;apply_palette(night);for(int z=4;z<=9;z++){freecam=z>6;map_tilt_q8=freecam?0:256;assert(!outside_frame(z));}freecam=0;map_tilt_q8=256;gps.mph10=350;auto_zoom_level=6;draw();shot(night?"newcastle-night":"newcastle-day");}
 unsigned frames=0;
 for(u32 i=0;i<atlas_nr;i++){
  struct AtlasRegion*r=&atlas_regions[i];position(r->south+(r->north-r->south)/2,r->west+(r->east-r->west)/2);assert(atlas_owner(gps.lat,gps.lon)==(int)i);check_view_coverage(1);frames++;
  /* Explore can cross either side of every shared core edge. */
  const s32 lat[4]={r->south+(r->north-r->south)/2,r->south+(r->north-r->south)/2,r->south,r->north};
  const s32 lon[4]={r->west,r->east,r->west+(r->east-r->west)/2,r->west+(r->east-r->west)/2};
  freecam=1;map_tilt_q8=0;
  for(int e=0;e<4;e++)for(int delta=-1;delta<=1;delta++){position(lat[e]+(e>=2?delta:0),lon[e]+(e<2?delta:0));check_view_coverage(atlas_owner(view_lat(),view_lon())>=0);frames++;}
  freecam=0;map_tilt_q8=256;
 }
 position(4000000,0);assert(atlas_owner(gps.lat,gps.lon)<0&&outside_frame(6));shot("outside-installed-atlas");
 /* A physical child header remains physical; never overwrite its index bounds. */
 assert(!memcmp(&mh,&boot_header,sizeof(mh)));
 atlas_ready=0;position(mh.minlat-3,mh.minlon+(mh.maxlon-mh.minlon)/2);check_view_coverage(0);
 position(mh.minlat-2,mh.minlon+(mh.maxlon-mh.minlon)/2);check_view_coverage(1);
 printf("Atlas viewport passed: saved/live fixes after GPS-free startup, Day/Night zooms 4..9, %u regions and %u core/seam frames, genuine outside coverage and unchanged single-pack edge tolerance.\n",atlas_nr,frames);
 return 0;
}
