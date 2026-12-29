/* Native, host-only documentation drives. Keep rapid regression inputs and
 * interactive test artefacts out of the public recordings. No device I/O. */
#include <time.h>
#include <assert.h>
static time_t showcase_time(time_t *out){
 time_t epoch=1767272400; /* fixed simulated GPS time, independent of capture date */
 if(out)*out=epoch;
 return epoch;
}
#define time showcase_time
#include "runtime.c"
#undef time

static FILE *movie;
static void write_tick(const u16 *pixels){
 if(movie&&fwrite(pixels,2,FB_PIX,movie)!=FB_PIX)abort();
}
static void wait_ticks(int n){
 for(int i=0;i<n;i++){em_clock_offset+=40;write_tick(demo_frame());}
}
static void press(int code,int ticks){demo_key(code);wait_ticks(ticks);}
static void begin(const char *name,int lead){
 char path[128];snprintf(path,sizeof(path),"%s.rgb565",name);
 assert(!movie);movie=fopen(path,"wb");assert(movie);
 fprintf(stderr,"Recording %s\n",name);
 wait_ticks(lead);
}
static void finish(void){
 assert(movie);if(fclose(movie))abort();movie=NULL;
}
static void cabin(int id,int night){
 ap_preset(&appearance,id);pref.theme=night?THEME_NIGHT:THEME_DAY;
 apply_palette(night);render_background_dirty=1;
 FILE *recording=movie;movie=NULL;wait_ticks(18);movie=recording;
}
static void widget(int id){
 pref.dash_card=id;render_background_dirty=1;wait_ticks(16);
}
static void startup(void){
 /* Play the production wake cache, then run its real 250 ms compositor
  * against the first stable map. Do not re-implement the easing in GIF code. */
 static const int ids[]={AP_SCENIC,AP_CLIO_ORANGE,AP_MEGANE,AP_LAGUNA,AP_FACTORY};
 static u16 handoff[FB_PIX];
 begin("startup",0);
 for(int i=0;i<5;i++){
  cabin(ids[i],1);
  boot_fade_prepare_wake(1);assert(boot_fade.image&&wake_dial.base);
  for(int f=0;f<=WAKE_COUNT;f++){
   if(f)boot_wake_sample(f);
   write_tick(boot_fade.image);
  }
  boot_wake_release();
  for(int f=0;f<12;f++)write_tick(boot_fade.image);
  u16 (*saved)[FB_PIX]=render_fb;render_fb=&handoff;
  for(int t=0;t<=280;t+=40){
   memcpy(handoff,display_fb,sizeof(handoff));
   boot_fade_apply(1000+t);write_tick(handoff);
  }
  render_fb=saved;assert(!boot_fade.image);
  wait_ticks(26);
 }
 finish();
 begin("themes",0);
 for(int i=0;i<2;i++)for(int night=0;night<2;night++){
  cabin(i?AP_CLIO_ORANGE:AP_LAGUNA,night);wait_ticks(45);
 }
 finish();
}
static void parked(void){
 cabin(AP_SCENIC,1);
 begin("weather",29);press(K_DOWN,39);press(K_UP,23);press(K_SR,62);
 assert(dash_active_card()==DASH_CARD_WEATHER&&forecast_panel.slot[5].valid);
 press(K_ESC,18);finish();
 begin("widgets",22);
 for(int n=0;n<5;n++)press(K_SR,39);
 assert(dash_active_card()==DASH_CARD_NEARBY);finish();
 begin("tabs",34);for(int n=0;n<4;n++)press(K_SR,34);
 assert(dash_phone_recent());press(K_ESC,28);finish();
 begin("calls",19);press(K_DOWN,21);press(K_ENTER,65);assert(handset.state==CALL_ACTIVE);
 press(308,24);press(K_SR,34);press(K_DOWN,18);press(K_ENTER,58);assert(handset.state==CALL_ACTIVE);
 press(308,23);finish();
 widget(DASH_CARD_GPS);
 begin("menu",17);press(K_MENU,36);press(K_DOWN,20);press(K_BACK,24);finish();
 begin("layout",14);press(K_MENU,28);
 for(int i=0;i<=settings_first_group();i++)press(K_DOWN,10);
 press(K_ENTER,30);assert(sheet_page==P_LAYOUT);press(K_RIGHT,28);
 press(K_DOWN,15);press(K_RIGHT,25);press(K_BACK,16);press(K_BACK,44);
 assert(pref.map_right&&pref.wide_map&&!sheet_page);finish();
 begin("confirm",14);press(305,25);for(int i=0;i<7;i++)press(K_DOWN,9);
 press(K_ENTER,38);assert(sheet_page==P_CONFIRM&&sheet_focus==1);press(K_ENTER,26);finish();
 press(K_BACK,16);press(K_BACK,18);pref.map_right=pref.wide_map=0;wait_ticks(25);
 begin("hub",22);press(K_MAP,48);assert(rp_active);press(K_MAP,24);finish();
 begin("trips-menu",15);press(K_MAP,32);press(K_MENU,39);assert(sheet_page==P_SETTINGS&&!rp_active);
 press(K_BACK,28);finish();
 press(K_MAP,35);
 for(int i=0;i<RP_IDLE_COUNT&&rp_idle_focus!=RP_IDLE_EXPLORE;i++)press(K_RIGHT,10);
 assert(rp_idle_focus==RP_IDLE_EXPLORE);
 begin("prompt",21);press(K_ENTER,29);press(K_LEFT,22);press(K_ENTER,38);
 assert(rp_explore_confirm);press(K_RIGHT,20);press(K_ENTER,22);finish();
 press(K_MAP,32);
 widget(DASH_CARD_NAV);
 begin("quick-go",28);press(K_DOWN,25);press(K_ENTER,78);
 assert(trip.active&&route_status==R_READY);finish();press(301,40);
 assert(!trip.active&&!rp_active);
}
static void audio(void){
 song=0;sample_song();cabin(AP_CLIO_ORANGE,1);widget(DASH_CARD_WEATHER);
 begin("sources",22);for(int n=0;n<6;n++)press(310,35);finish();
 begin("reconnect",18);press(K_ENTER,32);press(306,39);press(306,54);
 assert(!btui.playing&&dash_stack.media);press(K_ENTER,26);finish();
 wait_ticks(105);
 begin("marquee",24);press(K_RIGHT,34);
 copystr(btui.title,sizeof(btui.title),"Northern Lights – Live at the Riverside");
 copystr(btui.artist,sizeof(btui.artist),"Northern Signals · featuring Mira Vale");
 wait_ticks(175);assert(dash_track.scroll);press(K_LEFT,27);finish();
 pref.dash_media_status=1;wait_ticks(100);
 begin("audio-stack",18);press(310,18);set_volume(17);wait_ticks(24);
 press(310,28);press(310,33);finish();
 for(int n=0;n<3;n++)press(310,15);
 wait_ticks(110);
 begin("media-status",18);press(K_RIGHT,34);press(K_ENTER,31);press(K_ENTER,31);press(K_LEFT,38);finish();
 wait_ticks(112);pref.dash_media_status=0;widget(DASH_CARD_GPS);
 press(K_BACK,32);assert(dash_expanded);
 begin("transport",22);press(K_RIGHT,33);press(K_ENTER,32);press(K_ENTER,30);press(K_LEFT,33);finish();
 wait_ticks(115);
 begin("street",17);hud_last_road[0]=0;render_background_dirty=1;wait_ticks(45);
 assert(dash_presented_road.a);hud_road_at=hud_now_ms()-HUD_ROAD_NAME_MS;
 render_background_dirty=1;wait_ticks(22);assert(!dash_presented_road.a);finish();
 press(K_BACK,24);
 begin("notice",18);hud_queue_notice("Alex Rivera",HUD_INFO,"Meet at the station");wait_ticks(119);finish();
 press(K_MAP,38);
 begin("preview-status",16);press(310,20);set_volume(21);wait_ticks(34);press(308,42);assert(dash_phone_overlay());
 press(K_DOWN,13);press(K_ENTER,24);finish();
 for(int n=0;n<5;n++)press(310,12);
 wait_ticks(110);
}
static void phone(void){
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 press(306,122);assert(!btui.connected);
 begin("pairing",17);menu_open(P_PHONE,0,hud_now_ms());wait_ticks(32);press(K_ENTER,54);
 assert(sheet_page==P_PAIR&&!menu_pair_connected);press(306,48);assert(menu_pair_connected);
 press(K_ENTER,19);menu_close(hud_now_ms());wait_ticks(32);finish();
 if(!btui.playing)press(K_ENTER,25);
 wait_ticks(108);
 begin("sync",21);press(311,34);assert(qr_pill_active==1);
 for(int i=1;i<qr_pill_total;i++)press(311,11);
 press(311,48);assert(!qr_pill_active);finish();
 begin("call-map",22);press(308,36);press(K_ENTER,40);assert(handset.state==CALL_ACTIVE);
 press(K_BACK,46);assert(dash_expanded);press(K_BACK,31);press(308,29);finish();
 ts_live.started=ts_live.history_committed=ts_live.cur.valid=1;
 ts_live.cur.dist_m=32890;ts_live.cur.dur_s=2440;
 ts_live.cur.avg_mph10=302;ts_live.cur.max_mph10=560;
 copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Old Trafford");
 begin("shutdown",19);assert(ts_open(TS_SHUTDOWN,hud_now_ms()));wait_ticks(51);
 assert(phone_qr_command('A',1));wait_ticks(20);assert(phone_qr_command('D',0));wait_ticks(36);
 ts_close();wait_ticks(24);finish();
}
static void drive(void){
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 song=0;sample_song();press(301,213);assert(trip.active&&route_status==R_READY&&em_speed>0);
 begin("motion",47);press(K_BACK,47);assert(dash_expanded);
 press(K_MAP,82);assert(rp_active&&rp_choice_tabs()>1);
 press(K_MAP,34);press(K_BACK,29);finish();
 begin("guidance",22);press(307,71);assert(camera_visible);
 sample_camera=0;camera_clear();wait_ticks(30);finish();
 em_follow=0;em_speed=0;em_gps();wait_ticks(50);
 begin("alternatives",16);press(K_MAP,48);assert(rp_active&&rp_choice_tabs()>1);
 int choices=rp_choice_tabs();
 for(int i=1;i<choices;i++)press(K_RIGHT,42);
 for(int i=0;i<6&&!(rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);i++)press(K_RIGHT,14);
 press(K_ENTER,41);assert(rp_drawer_open);press(K_BACK,23);press(K_MAP,24);finish();
 begin("journey",19);press(K_SR,37);press(K_SR,44);press(K_SR,49);
 assert(dash_active_card()==DASH_CARD_INTEL&&route_prediction(hud_now_ms()).personal);
 press(K_DOWN,45);assert(dash_pages[DASH_CARD_INTEL]);press(K_UP,15);press(K_SR,39);finish();
 press(K_SR,25);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_row_count()>0);
 begin("nearby",28);press(K_DOWN,24);press(K_ENTER,36);assert(dash_nearby_pick);
 press(K_DOWN,30);press(K_BACK,25);finish();
 widget(DASH_CARD_GPS);
 struct LgRecord record={.flags=LG_FLAG_LANES|LG_FLAG_SIGN,.tier=LG_TIER_MWAY,.lane_count=4,
  .lanes={LG_LANE_THRU,LG_LANE_THRU,LG_LANE_THRU|LG_LANE_SRIGHT,LG_LANE_SRIGHT}};
 copystr(record.shield_ref,sizeof(record.shield_ref),"M60");copystr(record.exit_ref,sizeof(record.exit_ref),"J12");
 copystr(record.dest,sizeof(record.dest),"Manchester / Salford");
 int old_lg=lg_ok;lg_set_test_record(&record,LG_LANE_SRIGHT);wait_ticks(23);
 assert(lg_hud_cache.valid);
 begin("motorway",35);press(307,43);assert(camera_visible);
 sample_camera=0;camera_clear();wait_ticks(45);press(K_BACK,42);press(K_BACK,24);finish();
 lg_set_test_record(0,0);lg_ok=old_lg;wait_ticks(22);
 press(K_MAP,41);begin("route-call",32);press(308,42);assert(!rp_active&&dash_phone_overlay());
 press(K_ENTER,45);assert(handset.state==CALL_ACTIVE&&trip.active);
 press(K_BACK,42);press(308,28);press(K_BACK,26);finish();
 pref.map_right=pref.wide_map=1;wait_ticks(29);
 begin("mirrored",27);press(K_MAP,54);press(K_MAP,37);finish();
 cabin(AP_LAGUNA,0);
 begin("sides",24);press(307,36);press(K_BACK,34);press(K_RIGHT,40);press(K_BACK,31);finish();
 wait_ticks(110);cabin(AP_SCENIC,1);
 assert(trip_add_stop("Meet Alex",5347124,-226045));
 wait_ticks(190);assert(route_status==R_READY&&trip.count==2);
 begin("itinerary",22);press(K_MAP,85);
 assert(rp_active&&rp_leg==0&&rp_future&&rp_view()->count);
 press(K_DOWN,62);assert(rp_leg==1&&rp_view()->count&&!rp_loading());
 press(K_DOWN,45);assert(rp_leg==0&&rp_view()->count);press(K_MAP,27);finish();
}
int main(void){
 demo_init(1);assert(mapok&&routeok);wait_ticks(110);
 if(modal==MOD_INTELLIGENCE_NOTICE)press(K_ENTER,23);
 copystr(btui.device,sizeof(btui.device),"Alex’s phone");
 add_fave_place("Science Museum",5347710,-225550);
 add_fave_place("Old Trafford",5346320,-229100);
 add_fave_place("Manchester Piccadilly",5347700,-223000);
 wait_ticks(175);
 startup();parked();audio();phone();drive();
 return 0;
}
