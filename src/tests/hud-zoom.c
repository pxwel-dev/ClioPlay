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
 bt_control_mode=0;btui.connected=0;audio_source_live=1;copystr(af.band,sizeof(af.band),"FM");
 freecam=0;freecam_anim_mode=FC_ANIM_NONE;map_tilt_q8=256;
 freecam_zoom=5;auto_zoom_level=-1;pref.gps_hud=0;pref.right_pane=0;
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
  if(guidance)assert(card()->kind==HUD_JOURNEY&&card()->box.h==27&&streq(card()->tag,"ETA"));
  else assert(!card()->box.a);
  /* Unified driving controls: SOFT-RIGHT toggles Right Pane, UP flips Weather <-> GPS,
   * DOWN cycles and saves per-widget size, D-pad never enters Explore from driving map, OK without invitation/BT CTRL stays silent. */
  pref.gps_hud=0;pref.right_pane=0;pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_FULL;
  key_handle(K_UP);assert(!rp_active&&!freecam&&!pref.gps_hud&&pref.right_pane==0);
  key_handle(K_SR);assert(screen==SCR_MAP&&pref.gps_hud&&gps_hud_mode()==GPS_HUD_FULL&&pref.right_pane==0);
  key_handle(K_UP);assert(pref.gps_hud&&pref.right_pane==1&&!rp_active&&!freecam);
  key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_MEDIUM&&!rp_active&&!freecam);
  key_handle(K_UP);assert(pref.gps_hud&&pref.right_pane==0&&pref.wx_hud_size==GPS_HUD_FULL&&!rp_active&&!freecam);
  key_handle(K_SR);assert(!pref.gps_hud&&gps_hud_mode()==GPS_HUD_OFF);
  key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud&&!rp_active);
  pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_FULL;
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
 assert(freecam&&rp_active&&rp_mode==RP_MODE_IDLE&&streq(rp_pill.cur.seg[0].text,"No active route"));
 int z_hub=freecam_zoom;
 prepare(10450);pref.debug=1;key_handle(K_SR);prepare(10450);
 assert(freecam_zoom==z_hub&&streq(rp_pill.cur.seg[0].text,"No active route"));
 key_handle(K_ESC);prepare(10450);
 assert(freecam_zoom==z_hub&&streq(rp_pill.cur.seg[0].text,"No active route"));
 key_handle(K_MAP);prepare(10550);
 assert(!freecam&&!rp_active&&!hud_navigation.kind);
 /* Inside Explore, SOFT-RIGHT / SOFT-LEFT still zoom smoothly across 0..MAX_EXPLORE_ZOOM. */
 rp_open_explore_direct(10600);prepare(10600);
 assert(freecam&&rp_active&&rp_mode==RP_MODE_EXPLORE);
 for(int i=0;i<20;i++){key_handle(K_SR);prepare(10650);}
 assert(freecam_zoom==MAX_EXPLORE_ZOOM);
 for(int i=0;i<20;i++){key_handle(K_ESC);prepare(12100);}
 assert(freecam_zoom==0);
 key_handle(K_MAP);prepare(12200);
 assert(!freecam&&!rp_active&&!hud_navigation.kind);
 /* Right Pane collapses to 27 px in Explore and returns smoothly on exit! */
 pref.gps_hud=1;prepare(14500);assert(gps_hud_mode()==GPS_HUD_FULL);
 rp_open_explore_direct(14500);prepare(14500);
 assert(freecam&&rp_active&&rp_mode==RP_MODE_EXPLORE&&streq(rp_pill.cur.seg[0].text,"Explore"));
 assert(gps_hud_mode()==GPS_HUD_MIN&&hud_tween[HC_CLOCK].target.box.h==27);
 prepare(15100);key_handle(K_DOWN);prepare(15100);
 assert(freecam&&rp_mode==RP_MODE_EXPLORE);
 key_handle(K_MAP);prepare(15100);
 assert(!freecam&&!rp_active&&gps_hud_mode()==GPS_HUD_FULL);
 pref.gps_hud=0;

 baseline();trip.active=0;route_status=hud_observed_route=R_IDLE;gps.fix=track_valid=0;
 key_handle(K_MAP);assert(!freecam&&rp_active&&rp_mode==RP_MODE_IDLE);
 key_handle(K_MAP);assert(!rp_active&&!freecam);
 /* MAP always opens Hub in 1 press; SOFT-LEFT/SOFT-RIGHT never alter driving zoom. */
 baseline();trip.active=0;route_status=hud_observed_route=R_IDLE;
 int z_drive=active_zoom();
 key_handle(K_SR);assert(pref.gps_hud&&active_zoom()==z_drive&&!freecam);
 key_handle(K_SR);assert(!pref.gps_hud&&active_zoom()==z_drive);
 key_handle(K_MAP);prepare(10400);assert(freecam&&rp_active&&rp_mode==RP_MODE_IDLE&&streq(rp_pill.cur.seg[0].text,"No active route"));
 auto_zoom_bands();point_confirmation();driving_controls();
 puts("Selected-point routing & unified driving controls passed.");
}
