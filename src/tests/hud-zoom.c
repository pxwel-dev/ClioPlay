/* Real remote input: one notice per mode entry, independent of zoom/pan. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#ifdef CLIO_CONSOLE_TEST
#include "fixtures/console-input.h"
#endif
static struct HudCard*card(void){return &hud_tween[HC_STATUS].target;}
static void prepare(u32 now){hud_capture_ms=now;freecam_orientation_anim_update(now);hud_prepare(active_zoom(),now,1);}
static void baseline(void){
 hud_capture_clock=1;hud_capture_ms=10000;screen=SCR_MAP;modal=MOD_NONE;
 pref.language=pref.debug=0;pref.autozoom=1;pref.units=0;
 gps.fix=track_valid=display_course_valid=mapok=1;gps.hour=12;gps.min=35;
 gps.mph10=240;gps.lat=track_lat=5498200;gps.lon=track_lon=-165638;
 track_course=display_course=70;car.tempok=0;
 mh.minlvl=0;mh.maxlvl=6;mh.flags=0;mh.minlat=mh.minlon=-90000000;mh.maxlat=mh.maxlon=90000000;
 trip.active=1;trip.paused=0;route_status=hud_observed_route=R_READY;
 btui.connected=0;audio_source_live=1;copystr(af.band,sizeof(af.band),"FM");
 freecam=0;freecam_anim_mode=FC_ANIM_NONE;map_tilt_q8=256;
 freecam_zoom=5;auto_zoom_level=-1;pref.gps_hud=0;pref.dash_card=0;
 lw_apply(LW_COND_CLOUD,13,60,"Cloudy",10000);forecast_panel_dirty=1;
 hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();prepare(10000);
}
static void point_confirmation(void){
 for(int stop=0;stop<2;stop++)for(int midway=0;midway<2;midway++)for(int temp=0;temp<2;temp++){
  baseline();car.tempok=temp;car.temp=18;prepare(10400);prepare(10800);
  trip.active=stop;trip.count=stop?1:0;trip.active_idx=0;nrecents=0;
  if(stop){trip.target[0].lat=5500000;trip.target[0].lon=-160000;copystr(trip.target[0].name,sizeof(trip.target[0].name),"Home");}
  else route_status=hud_observed_route=R_IDLE;
  struct HudBox clock=hud_pose(&hud_tween[HC_CLOCK],10800);
  u32 position=hud_tween[HC_CLOCK].position_at,content=hud_tween[HC_CLOCK].content_at;
  /* Explore is entered cleanly via MAP -> Explore; OK opens sleek bottom point capsule! */
  hud_capture_ms=11000;rp_open_explore_direct(11000);prepare(11000+(midway?125:500));
  assert(rp_active&&rp_mode==RP_MODE_EXPLORE&&freecam);
  key_handle(K_ENTER);assert(rp_explore_confirm&&rp_explore_focus==0);
  s32 lat=cam_lat,lon=cam_lon;
  key_handle(K_ENTER);
  /* Confirming routes directly into Mode 2 Route Preview without snapping! */
  assert(screen==SCR_MAP&&rp_active&&rp_mode==RP_MODE_ROUTE&&freecam);
  assert(trip.count==(stop?2:1)&&trip.target[0].lat==lat&&trip.target[0].lon==lon&&nrecents==1);
  if(stop)assert(streq(trip.target[1].name,"Home"));
  /* Clock stays rock-steady throughout Explore -> Capsule -> Route Preview -> Exit. */
  u32 at=hud_capture_ms;
  key_handle(K_MAP);
  assert(!rp_active&&!freecam);
  for(u32 dt=0;dt<=500;dt+=100){
   prepare(at+dt);
   assert(hud_box_eq(hud_pose(&hud_tween[HC_CLOCK],at+dt),clock));
   assert(hud_tween[HC_CLOCK].position_at==position&&hud_tween[HC_CLOCK].content_at==content);
  }
  assert(!freecam_transition_active()&&map_tilt_q8==256&&view_course()==70);
  route_status=R_READY;prepare(at+600);assert(hud_box_eq(hud_pose(&hud_tween[HC_CLOCK],at+600),clock));
 }
 /* Declining the Explore point capsule keeps Explore and creates no recent. */
 baseline();trip.active=trip.count=0;route_status=hud_observed_route=R_IDLE;nrecents=0;
 rp_open_explore_direct(10000);prepare(10600);
 key_handle(K_ENTER);assert(rp_explore_confirm);
 key_handle(K_RIGHT);key_handle(K_ENTER);
 assert(rp_active&&rp_mode==RP_MODE_EXPLORE&&!rp_explore_confirm&&freecam&&!trip.active&&!nrecents);
}
static void driving_controls(void){
 for(int guidance=0;guidance<2;guidance++){
  baseline();
  trip.active=guidance;route_status=hud_observed_route=guidance?R_READY:R_IDLE;
  prepare(15000);prepare(20000);hud_driver_prepare(20000);
  assert(dash_journey()==guidance);
  pref.dash_card=DASH_CARD_GPS;
  key_handle(K_SR);assert(dash_active_card()==DASH_CARD_WEATHER);
  key_handle(K_BACK);assert(dash_expanded);
  key_handle(K_DOWN);assert(!dash_expanded&&dash_active_card()==DASH_CARD_WEATHER);
  key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_GPS&&!rp_active&&!freecam);
 }
}
static void auto_zoom_bands(void){
 /* Default initial bands (Z9-Z4) when auto_zoom_level is unset. */
 const struct {int mph10,zoom;} initial[]={
  {0,9},{49,9},{50,8},{119,8},{120,7},{249,7},{250,6},{449,6},{450,5},{649,5},{650,4},{800,4}
 };
 for(unsigned i=0;i<sizeof(initial)/sizeof(initial[0]);i++){
  baseline();gps.mph10=initial[i].mph10;auto_zoom_level=-1;
  assert(speed_auto_zoom()==initial[i].zoom&&active_zoom()==initial[i].zoom);
 }
 /* Hysteresis when speeding up (Z9->Z4). */
 baseline();gps.mph10=0;auto_zoom_level=-1;assert(speed_auto_zoom()==9);
 gps.mph10=59;assert(speed_auto_zoom()==9);gps.mph10=60;assert(speed_auto_zoom()==8);
 gps.mph10=139;assert(speed_auto_zoom()==8);gps.mph10=140;assert(speed_auto_zoom()==7);
 gps.mph10=269;assert(speed_auto_zoom()==7);gps.mph10=270;assert(speed_auto_zoom()==6);
 gps.mph10=479;assert(speed_auto_zoom()==6);gps.mph10=480;assert(speed_auto_zoom()==5);
 gps.mph10=679;assert(speed_auto_zoom()==5);gps.mph10=680;assert(speed_auto_zoom()==4);
 /* Hysteresis when slowing down (Z4->Z9). */
 gps.mph10=621;assert(speed_auto_zoom()==4);gps.mph10=620;assert(speed_auto_zoom()==5);
 gps.mph10=421;assert(speed_auto_zoom()==5);gps.mph10=420;assert(speed_auto_zoom()==6);
 gps.mph10=231;assert(speed_auto_zoom()==6);gps.mph10=230;assert(speed_auto_zoom()==7);
 gps.mph10=101;assert(speed_auto_zoom()==7);gps.mph10=100;assert(speed_auto_zoom()==8);
 gps.mph10=41;assert(speed_auto_zoom()==8);gps.mph10=40;assert(speed_auto_zoom()==9);
 /* Large speed jumps step directly to the matching band in one call. */
 gps.mph10=700;assert(speed_auto_zoom()==4);
 gps.mph10=0;assert(speed_auto_zoom()==9);
}
int main(void){
 /* MAP from idle driving opens Mode 1 Idle Hub ("No active route") in 1 press;
  * soft keys do not zoom in Trips, while Explore zoom still uses SOFT-RIGHT / SOFT-LEFT / rotary! */
 baseline();trip.active=0;route_status=hud_observed_route=R_IDLE;prepare(10100);
 key_handle(K_MAP);prepare(10100);
 assert(freecam&&rp_active&&rp_mode==RP_MODE_IDLE&&!rp_pill.cur.count);
 int z_hub=freecam_zoom;
 prepare(10450);pref.debug=1;key_handle(K_SR);prepare(10450);
 assert(freecam_zoom==z_hub&&!rp_pill.cur.count);
 key_handle(K_ESC);prepare(10450);
 assert(freecam_zoom==z_hub&&!rp_pill.cur.count);
 key_handle(K_MAP);prepare(10550);
 assert(!freecam&&!rp_active&&!hud_navigation.kind);
 /* Inside Explore, SOFT-RIGHT / SOFT-LEFT still zoom smoothly across 0..MAX_EXPLORE_ZOOM. */
 rp_open_explore_direct(10600);prepare(10600);
 assert(freecam&&rp_active&&rp_mode==RP_MODE_EXPLORE);
 for(int i=0;i<20;i++){key_handle(K_SR);prepare(10650);}
 assert(freecam_zoom==MAX_EXPLORE_ZOOM);
 /* At full zoom rotate taps with the camera, then move exactly one unit
  * along the selected axis once north-up. Confirmation keeps the point. */
 s32 lat=cam_lat,lon=cam_lon;
 key_handle(K_RIGHT);assert(iabs32(cam_lat-lat)+iabs32(cam_lon-lon)==1);
 key_handle(K_LEFT);assert(cam_lat==lat&&cam_lon==lon);
 prepare(11600);
 key_handle(K_UP);assert(cam_lat==lat+1&&cam_lon==lon);
 key_handle(K_RIGHT);assert(cam_lat==lat+1&&cam_lon==lon+1);
 key_handle(K_ENTER);assert(rp_explore_confirm&&cam_lat==lat+1&&cam_lon==lon+1);
 key_handle(K_BACK);assert(!rp_explore_confirm);
 key_handle(K_DOWN);key_handle(K_LEFT);assert(cam_lat==lat&&cam_lon==lon);
 cam_lat=8500000;cam_lon=18000000;
 key_handle(K_UP);key_handle(K_RIGHT);assert(cam_lat==8500000&&cam_lon==-17999999);
 cam_lat=-8500000;cam_lon=-18000000;
 key_handle(K_DOWN);key_handle(K_LEFT);assert(cam_lat==-8500000&&cam_lon==17999999);
 cam_lat=lat;cam_lon=lon;
 key_handle(K_ROTCCW);key_handle(K_UP);assert(active_zoom()==MAX_EXPLORE_ZOOM-1&&cam_lat>lat+1);
 key_handle(K_ROTCW);lat=cam_lat;key_handle(K_DOWN);assert(cam_lat==lat-1);
 for(int i=0;i<20;i++){key_handle(K_ESC);prepare(12100);}
 assert(freecam_zoom==0);
 key_handle(K_MAP);prepare(12200);
 assert(!freecam&&!rp_active&&!hud_navigation.kind);
 struct HudBox driving_clock=dash_clock_box();
 rp_open_explore_direct(14500);prepare(14500);
 assert(freecam&&rp_active&&rp_mode==RP_MODE_EXPLORE&&streq(rp_pill.cur.seg[0].text,"Explore"));
 assert(hud_box_eq(driving_clock,dash_clock_box()));
 prepare(15100);key_handle(K_DOWN);prepare(15100);
 assert(freecam&&rp_mode==RP_MODE_EXPLORE);
 key_handle(K_MAP);prepare(15100);
 assert(!freecam&&!rp_active&&hud_box_eq(driving_clock,dash_clock_box()));
 pref.gps_hud=0;

 baseline();trip.active=0;route_status=hud_observed_route=R_IDLE;gps.fix=track_valid=0;
 key_handle(K_MAP);assert(!freecam&&rp_active&&rp_mode==RP_MODE_IDLE);
 key_handle(K_MAP);assert(!rp_active&&!freecam);
 /* MAP always opens Hub in 1 press; SOFT-LEFT/SOFT-RIGHT never alter driving zoom. */
 baseline();trip.active=0;route_status=hud_observed_route=R_IDLE;
 int z_drive=active_zoom();
 pref.dash_card=0;key_handle(K_SR);assert(dash_active_card()==DASH_CARD_WEATHER&&active_zoom()==z_drive&&!freecam);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_GPS&&active_zoom()==z_drive);
 key_handle(K_MAP);prepare(10400);assert(freecam&&rp_active&&rp_mode==RP_MODE_IDLE&&!rp_pill.cur.count);
 auto_zoom_bands();point_confirmation();driving_controls();
 struct Appearance a;assert(phone_appearance(&a,"BAAHAAAA_____6MIZxlcrqMIiwlogJBjgwiDCP__XufKGf___47a_Nd8gv__v-9WZXhMWr68plWeUOGD66MIKyryQ1dMQgBMGkorNvvo9Pp6v6MfAACj8E8A-A")&&a.revision==7&&a.map.color[1][MP_TRAFFIC]==63488);
 gps.fix=trip.active=1;trip.paused=trip_draft_valid=freecam=rp_active=trip_preview_replaced_route=0;
 gps.mph10=300;route_status=R_READY;nav_man_type=MAN_ROUNDABOUT;nav_man_idx=1;
 nav_man_m=220;junction_zoom_service();assert(!junction_zoom);
 nav_man_m=145;junction_zoom_service();assert(junction_zoom&&speed_auto_zoom()==6);
 nav_man_m=160;junction_zoom_service();assert(junction_zoom);
 nav_man_m=90;assert(hud_busy_approach());nav_man_m=500;assert(!hud_busy_approach());
 camera_visible=1;assert(hud_busy_approach());camera_visible=0;
 trip.paused=1;junction_zoom_service();assert(!junction_zoom);
 /* Cancelling a yielded cost query must not wipe the active CH result. */
 route_best=999;route_meet=18;route_expanded=77;
 tp_save_leg0();route_best=123;route_meet=4;route_expanded=9;tp_active=1;tp_leg=-1;
 tp_yield_slice();nearby_probe_cancel();
 assert(!tp_active&&route_best==999&&route_meet==18&&route_expanded==77);
 trip.active_idx=0;trip.count=2;route_result_m=1000;nearby_scope=NEARBY_SCOPE_ROUTE;
 trip_legs[1].status=TLEG_READY;trip_legs[1].dist_m=800;
 struct NearbyPoi poi={.dist_m=850};assert(nearby_insert_index(&poi)==0);
 poi.dist_m=1500;assert(nearby_insert_index(&poi)==1);
 int pace=0;struct RoutePrediction pr={0};traffic_warn=0;
 assert(dash_delay_level(&pr,&pace)<0&&!pace);
 pr.personal=1;pr.nominal_ds=6000;pr.contextual_ds=7200;
 assert(dash_delay_level(&pr,&pace)==2&&pace==2);
 pr.contextual_ds=5400;assert(dash_delay_level(&pr,&pace)==0&&pace==-1);
 puts("Selected-point routing & unified driving controls passed.");
}
