/* 6.0.0: UI preferences, physical-hardware gating and layout geometry. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#include <sys/stat.h>

static void hardware_file(const char*s){
 mkdir(CLIO_HOST_ROOT "proc",0777);
 mkdir(CLIO_HOST_ROOT "proc/barcelona",0777);
 FILE*f=fopen(CLIO_HW_EXPORT_PATH,"w");assert(f);
 assert(fputs(s,f)>=0);assert(fclose(f)==0);
}
static void test_hardware(void){
 hw_bluetooth_enabled=1;
 hardware_file("# TomTom hardware\nexport hw_bluetooth=0\nhw_remote=1\n");
 hardware_load_bluetooth();assert(!hw_bluetooth_enabled);
 assert(menu_count(P_LAYOUT)==7&&settings_row(P_LAYOUT,6)==LAYOUT_RESET);
 hud_capture_clock=1;hud_capture_ms=10000;pref.language=0;
 screen=SCR_MAP;btui.connected=1;gps.fix=1;
 set_band("CD");assert(!bt_source_selected()&&!bt_controls_available());
 menu_reset(hud_now_ms());key_handle(K_MENU);assert(sheet_page==P_SETTINGS&&menu_count(P_SETTINGS)==SETTINGS_GROUP_COUNT);
 key_handle(K_ENTER);assert(sheet_page==P_SET_DISPLAY);
 key_handle(K_BACK);assert(sheet_page==P_SETTINGS);
 menu_open(P_PHONE,0,hud_now_ms());assert(sheet_page==P_SETTINGS);
 screen=SCR_MAP;menu_sync(hud_now_ms());key_handle(K_BACK);assert(dash_expanded);
 /* Without Bluetooth hardware, all weather UI/runtime is hidden and SOFT-RIGHT opens GPS directly. */
 pref.gps_hud=0;pref.dash_card=0;
 lw_reset();car.tempok=0;
 lw_apply((LW_COND_RAIN)|(35u<<8)|(4u<<16)|(LW_HAZ_HEAVY_RAIN<<24),11,60u,"Rain",hud_now_ms());
 assert(!lw_valid(hud_now_ms())&&!lw_banner_active(hud_now_ms()));
 assert(!lw_trigger_h2_banner(LW_COND_STORM,2,"Storm",hud_now_ms()));
 assert(forecast_panel_snapshot(hud_now_ms())->state==WX_PANEL_OFF);
 {int dc=0;assert(forecast_ambient_temperature_at(hud_now_ms(),&dc)==WX_TEMP_NONE);}
 car.tempok=1;car.temp=18;
 {int dc=0;assert(forecast_ambient_temperature_at(hud_now_ms(),&dc)==WX_TEMP_SENSOR&&dc==180);}
 hud_clock_prepare(hud_now_ms());
 assert(hud_tween[HC_CLOCK].target.kind==0&&strstr(hud_tween[HC_CLOCK].target.detail,"18"));
 pref.dash_card=DASH_CARD_GPS;pref.dash_widgets_off=0;
 if(dash_expanded){key_handle(K_SR);assert(!dash_expanded&&dash_active_card()==DASH_CARD_GPS);}
 /* Weather widget is hidden whenever weather is disabled or no forecast is synced. */
 assert(!dash_card_enabled(DASH_CARD_WEATHER)&&dash_card_enabled(DASH_CARD_INTEL)&&dash_dock_count()==6);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_NAV);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_INTEL);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_TRIP);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_DYNAMICS);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_cat==NEARBY_CAT_FUEL);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_cat==NEARBY_CAT_PARKING);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_cat==NEARBY_CAT_HOSPITAL);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_GPS);
 /* Drive Intel hides cleanly when Navigation Intelligence is set to Manual. */
 pref.nav_autonomy=NI_MANUAL;assert(!dash_card_enabled(DASH_CARD_INTEL)&&dash_dock_count()==5);
 pref.nav_autonomy=NI_INTELLIGENT;assert(dash_card_enabled(DASH_CARD_INTEL)&&dash_dock_count()==6);
 /* Customisable widget deck hides disabled widgets and persists cleanly. */
 pref.dash_widgets_off=(1<<DASH_CARD_NEARBY)|(1<<DASH_CARD_TRIP)|(1<<DASH_CARD_INTEL);
 assert(dash_dock_count()==3&&dash_active_card()==DASH_CARD_GPS);
 save_prefs();pref.dash_widgets_off=0;load_prefs();
 assert(pref.dash_widgets_off==((1<<DASH_CARD_NEARBY)|(1<<DASH_CARD_TRIP)|(1<<DASH_CARD_INTEL)));
 pref.dash_widgets_off=0;
 hw_bluetooth_enabled=btui.connected=pref.calls=1;
 lw_apply(LW_COND_CLOUD,13,60,"Cloudy",hud_now_ms());forecast_panel_dirty=1;
 assert(dash_card_enabled(DASH_CARD_WEATHER)&&dash_dock_count()==8);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_WEATHER);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_GPS);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_PHONE&&dash_phone_recent());
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_PHONE&&!dash_phone_recent());
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_cat==NEARBY_CAT_HOSPITAL);
 key_handle(K_ESC);assert(dash_nearby_cat==NEARBY_CAT_PARKING);
 key_handle(K_ESC);assert(dash_nearby_cat==NEARBY_CAT_FUEL);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_DYNAMICS);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_TRIP);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_INTEL);
 pref.dash_card=DASH_PREF_RECENTS;save_prefs();load_prefs();
 assert(dash_phone_recent()&&dash_widget_id(pref.dash_card)==DASH_CARD_PHONE);
 char partial[]="dash_widgets_off=4",both[]="dash_widgets_off=12";
 parse_pref_line(partial);assert(!(pref.dash_widgets_off&DASH_PHONE_BITS));
 parse_pref_line(both);assert((pref.dash_widgets_off&DASH_PHONE_BITS)==DASH_PHONE_BITS);
 pref.dash_card=DASH_CARD_GPS;pref.dash_widgets_off=0;
}
int main(void){
 test_hardware();load_font();
 for(int side=0;side<2;side++)for(int wide=0;wide<2;wide++){
  pref.map_right=side;pref.wide_map=wide;pref.dash_card=DASH_CARD_WEATHER;
  pref.dash_motion=wide;pref.dash_arrival=side;save_prefs();
  pref.map_right=!side;pref.wide_map=!wide;load_prefs();
  assert(pref.map_right==side&&pref.wide_map==wide&&pref.dash_card==DASH_CARD_WEATHER);
  assert(pref.dash_motion==wide&&pref.dash_arrival==side);
  for(int full=0;full<2;full++){
   dash_expanded=full;dash_sample_camera(hud_now_ms(),1);
   int extent=full?0:dash_column_width();
   int edge=full?0:extent-DASH_MARGIN;
   assert(drive_cx==(W+(side?edge:-edge))/2);
   struct HudBox deck=dash_drive_box(side?edge:0,W-edge,full?0:DASH_MARGIN);
   struct HudBox first=dash_slot(deck,dash_half(deck,0)),second=dash_slot(deck,dash_half(deck,1));
   assert(side?first.x>second.x:first.x<second.x);
   dash_clock_view(dash_clock_box(),0,hud_now_ms(),full?256:0);
   assert(side?dash_presented_clock.x==DASH_MARGIN:dash_presented_clock.x+dash_presented_clock.w==W-DASH_MARGIN);
  }
 }
 puts("Hardware gating, dashboard persistence and both map orientations passed.");
}
