/* Integration test for the real UK atlas. Invoke with tools/test_a1_guidance.py. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>

static void position(s32 la,s32 lo){
 gps.fix=track_valid=1;gps.lat=track_lat=la;gps.lon=track_lon=lo;
}
static void free_drive(int idx){
 route_cancel();trip.active=0;gps.mph10=470;display_course_valid=1;
 /* Start part way along the incoming carriageway, away from the split. */
 int i=idx-1;
 while(i>2&&nav_seg_m(route_lat[i],route_lon[i],route_lat[idx],route_lon[idx])<450)i--;
 position((route_lat[i]+route_lat[i-1])/2,(route_lon[i]+route_lon[i-1])/2);
 gps.course=display_course=track_course=nav_heading10(route_lat[i-1],route_lon[i-1],route_lat[i],route_lon[i]);
 for(u32 t=1000;t<=3000;t+=100)lg_passive_service(t);
 printf("Free drive %s %s, %u m\n",lg_free.sign.exit_ref,lg_free.sign.dest,lg_distance());
 assert(lg_passive()&&streq(lg_free.sign.exit_ref,"71"));
 lg_hud_refresh();assert(lg_active.lane_count==3&&!lg_active_rec_mask);
 gps.fix=0;lg_passive_service(3100);assert(!lg_passive());
}
/* Use real atlas data, with a controlled presentation clock. Leave the
 * preview after route initialisation but before the next CH work slice. */
static void handoff(void){
 u32 now=30000;
 hud_capture_clock=1;hud_capture_ms=now;gps.hour=12;gps.min=20;
 screen=SCR_MAP;apply_palette(1);load_font();menu_reset(now);hud_reset_animations();
 render_runtime_reset(now);render_runtime_step(now,1);
 hud_capture_ms=now+=500;render_runtime_step(now,1);
 rp_open_explore_direct(now);
 rp_live_new_trip("Metrocentre",5495680,-167400,now);
 assert(trip_need_route&&route_transition_pending(now));
 for(int i=0;i<500&&trip_need_route;i++){
  hud_capture_ms=now+=10;
  if(i%10==0){int busy=route_transition_pending(now);rp_service(now);trip_service();if(busy)assert(trip_need_route);}
  render_runtime_step(now,i%10==0);
 }
 assert(route_status==R_CALC&&!route_transition_pending(now));
 u32 expanded=route_expanded;
 key_handle(K_MAP);
 assert(!rp_active&&route_transition_pending(now));
 for(int i=0;i<500&&route_transition_pending(now);i++){
  hud_capture_ms=now+=10;
  if(i%10==0){rp_service(now);trip_service();}
  render_runtime_step(now,i%10==0);
 }
 assert(route_expanded==expanded&&route_status==R_CALC&&!trip_need_route&&!route_transition_pending(now));
 for(int i=0;i<10000&&route_status==R_CALC;i++)route_service_until(s_now_ms()+20);
 assert(route_status==R_READY&&!rp_active&&trip.active&&route_result_m>6000&&route_result_m<7200);
 printf("Preview exit resumed the original search in Navigation, %u m\n",route_result_m);
 u32 expected=route_result_m;
 route_cancel();route_status=R_UNREACHABLE;rp_service(now);
 assert(trip.active&&trip_retry.waiting&&!trip_need_route);
 gps.fix=0;hud_capture_ms=now+=4000;rp_service(now);trip_service();
 assert(trip.active&&trip_retry.waiting&&!trip_need_route);
 gps.fix=1;hud_capture_ms=now+=100;rp_service(now);trip_service();
 assert(route_status==R_CALC);
 for(int i=0;i<10000&&route_status==R_CALC;i++)route_service_until(s_now_ms()+20);
 assert(route_status==R_READY&&trip.active&&route_result_m==expected);
 printf("Recovered after simulated disconnected route and lost GPS fix, %u m\n",route_result_m);
}
int main(int argc,char**argv){
 assert(argc==2);setbuf(stdout,NULL);
 int back=streq(argv[1],"back"),north=streq(argv[1],"north"),through=streq(argv[1],"through");
 load_prefs();assert(load_map()&&atlas_ready&&load_route_data()&&load_regions());
 if(back)position(5495680,-167400);
 else if(north)position(5495308,-166226);
 else position(5498500,-166900);
 region_resolve(gps.lat,gps.lon);
 if(streq(argv[1],"handoff")){handoff();return 0;}
 trip.active=1;trip.count=1;screen=SCR_MAP;apply_palette(1);
 int destlat=back?5498500:north?5495476:through?5495453:5495680;
 int destlon=back?-166900:north?-167135:through?-166901:-167400;
 trip.target[0].lat=destlat;trip.target[0].lon=destlon;
 assert(route_start(destlat,destlon));
 for(int i=0;i<10000&&route_status==R_CALC;i++)route_service_until(s_now_ms()+20);
 assert(route_status==R_READY&&route_exact_to==ROUTE_NOARC&&lg_ok);
 printf("%s %u m, %d points\n",argv[1],route_result_m,route_n);
 int found=0;
 nav_maneuver_find();
 for(int i=0;i<route_n-2;i++){
  position(route_lat[i],route_lon[i]);route_trim_prefix(i);
  if(!nav_fork||nav_man_idx!=i+1)continue;
  lg_update_active();
  printf("  %s %s %s %s lanes=%d mask=%d\n",nav_man_text(),lg_active.exit_ref,lg_active.shield_ref,lg_active.dest,lg_active.lane_count,lg_active_rec_mask);
  if(!streq(lg_active.exit_ref,back?"75":"71"))continue;
  struct HudCard road={0};int w,h;
  assert(lg_signboard_prepare(10000,&road,208,&w,&h));
  assert(lg_signboard_prepare(16000,&road,208,&w,&h));
  assert(road.kind==HUD_ROAD_SIGNBOARD&&road.detail[0]);
  found=nav_man_idx;
  if(back){assert(nav_man_type==MAN_SLIGHT_LEFT);continue;}
  assert(lg_active.lane_count==3&&lg_hud_lane_y());
  assert(nav_fork==(through?FORK_KEEP:FORK_EXIT));
  for(int k=0;k<3;k++)assert(!!(lg_active_rec_mask&lg_active.lanes[k])==(through?k!=0:k==0));
 }
 assert(found);
 if(!back&&!through&&!north)free_drive(found);
 return 0;
}
