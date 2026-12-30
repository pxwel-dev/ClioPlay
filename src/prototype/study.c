/* Native host-only dashboard regression drives. No vehicle I/O. */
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
 if(movie&&sample_camera&&camera_visible&&camera_current.id==98765){
  assert(camera_current.lat==em_camera.lat&&camera_current.lon==em_camera.lon);
  assert(camera_distance==em_camera_remaining()&&camera_distance>5&&camera_distance<=(u32)em_camera_span+2);
 }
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

/* Simulated fixes along the B5158. The actual atlas supplies the speed
 * change, street names and direction. No display values are injected. */
static void speed_run(void){
 pref.units=2;em_speed_trace();
 cabin(AP_SCENIC,1);widget(DASH_CARD_WEATHER);wait_ticks(42);
 fprintf(stderr,"Atlas at %s %d -> %d in %u m\n",roadctx.street,dial.limit,dial.drop,dial.metres);
 if(!dial.drop){fprintf(stderr,"No matching B5158 limit in this atlas, skipping optional trace.\n");return;}
 assert(dial.drop<dial.limit&&dial.metres>0);
 em_follow=1;begin("speed",58);
 press(315,34);assert(!deck_view.only);
 press(K_BACK,36);assert(dash_expanded);
 press(K_BACK,25);press(315,20);assert(deck_view.only);
 wait_ticks(112);finish();
 fprintf(stderr,"End of B5158 trace at %s, limit %d, drop %d\n",roadctx.street,dial.limit,dial.drop);
 assert(!dial.drop&&dial.limit==30);
}
/* A host-only, paired camera fixture. The device camera service reads it
 * through its normal CPC record reader and receives real simulated fixes. */
static void average_run(void){
 int saved_fd=camerafd;u32 saved_count=camera_count,saved_size=camera_recsize;
 FILE*fixture=tmpfile();assert(fixture);
 /* CPC1 v1 has a 32-byte little-endian record with a reserved tail. */
 u8 record[32]={0};
 const u32 words[]={5343910,(u32)-238892,5344000,(u32)-238949,812,340|(40u<<16)};
 for(int i=0;i<6;i++)for(int j=0;j<4;j++)record[i*4+j]=(u8)(words[i]>>(8*j));
 record[24]=2;record[25]=3;record[26]='G';record[27]='B';
 u8 header[16]={'C','P','C','1',1,0,32,0,1,0,0,0,16};
 assert(fwrite(header,1,sizeof(header),fixture)==sizeof(header));
 assert(fwrite(record,1,sizeof(record),fixture)==sizeof(record));fflush(fixture);
 camera_clear();camera_count=1;camera_recsize=32;camerafd=fileno(fixture);pref.cameras=1;
 em_speed_trace();em_speed=350;drive_target_speed=370;drive_reset();em_gps();
 cabin(AP_CLIO_ORANGE,1);wait_ticks(50);assert(camera_visible&&!camera_average);
 em_follow=1;begin("average",85);assert(camera_average);
 for(int i=0;i<75&&camera_average_speed<0;i++)wait_ticks(1);
 assert(camera_average_speed>=0&&camera_average_m&&camera_distance);
 fprintf(stderr,"Paired section average %d km/h after %u m, %u m remaining\n",camera_average_speed,camera_average_m,camera_distance);
 press(315,31);assert(camera_average);
 wait_ticks(135);assert(!camera_average);finish();
 camerafd=saved_fd;camera_count=saved_count;camera_recsize=saved_size;
 fclose(fixture);camera_clear();
}
/* Compare the actual presented glass rectangles during each intermediate
 * frame. Include mirrored columns, signs, lanes, and the full instrument. */
static void pinned(int key,int ticks){
 struct DashFootprint before=dash_presented_glass;
 struct HudBox view=map_window.box;
 int side=dash_motion.side,cx=drive_cx,cy=drive_cy;
 assert(side&&iabs32(side)==dash_column_width());
 int band=pref.map_right?W-view.x:view.x+view.w;
 demo_key(key);
 for(int n=0;n<ticks;n++){
  wait_ticks(1);
  assert(dash_motion.side==side&&drive_cx==cx&&drive_cy==cy);
  assert(hud_box_eq(view,map_window.box));
  int checked=0;
  for(unsigned k=0;k<before.count;k++){
   struct HudBox b=before.box[k];
   if((pref.map_right?W-b.x:b.x+b.w)>band)continue;
   if(!deck_view.only&&b.y<100)continue; /* temporary map notices */
   int match=0;
   for(unsigned j=0;j<dash_presented_glass.count;j++)
    if(hud_box_eq(b,dash_presented_glass.box[j]))match=1;
   if(!match)fprintf(stderr,"Moved driving glass at %d,%d (%d x %d), key %d frame %d\n",b.x,b.y,b.w,b.h,key,n);
   assert(match);checked++;
  }
  assert(checked>=(deck_view.only?3:1));
 }
}
static void twice(void){press(K_BACK,4);press(K_BACK,19);}
int main(void){
 demo_init(1);assert(mapok&&routeok);wait_ticks(110);
 if(modal==MOD_INTELLIGENCE_NOTICE)press(K_ENTER,23);
 wait_ticks(130);
 cabin(AP_LAGUNA,1);widget(DASH_CARD_WEATHER);
 begin("parked",24);twice();assert(deck_view.only);wait_ticks(32);press(K_BACK,24);finish();
 press(301,180);assert(route_status==R_READY);
 begin("study",33);
 press(K_BACK,41);assert(dash_expanded);
 twice();assert(deck_view.only&&!dash_expanded);
 wait_ticks(35);press(307,54);
 sample_camera=0;camera_clear();wait_ticks(24);
 press(K_BACK,34);assert(!deck_view.only&&!dash_expanded);
 assert(!camera_visible&&!dash_has_camera()&&drive_cy==dash_target_y(dash_motion.side));
 press(K_MAP,78);assert(rp_active);
 press(K_MAP,48);assert(!rp_active);
 finish();
 em_follow=0;em_speed=0;em_gps();wait_ticks(25);
 pref.map_right=1;pref.wide_map=1;cabin(AP_CLIO_ORANGE,0);
 widget(DASH_CARD_GPS);
 begin("day",32);
 assert(map_window.box.x==DASH_WIDE&&map_window.box.h==H-2*DASH_MARGIN);
 assert(drive_cx==map_window.box.x+map_window.box.w/2);
 pinned(K_MENU,18);pinned(K_BACK,18);
 twice();wait_ticks(30);press(K_SR,38);press(K_MAP,74);press(K_MAP,45);assert(deck_view.only);
 press(K_BACK,25);finish();
 pref.map_right=0;pref.wide_map=0;cabin(AP_LAGUNA,1);widget(DASH_CARD_WEATHER);
 press(315,23);assert(deck_view.only);
 begin("actions",21);
 int before=dash_active_card();
 pinned(K_MENU,25);assert(sheet_page);
 pinned(K_BACK,22);assert(!sheet_page&&deck_view.only);
 press(K_SR,27);assert(dash_active_card()!=before);
 pinned(308,33);assert(dash_phone_overlay());
 pinned(K_ENTER,42);assert(handset.state==CALL_ACTIVE);
 press(K_BACK,38);assert(dash_expanded&&!deck_view.only);
 press(308,22);press(K_BACK,26);finish();
 assert(!dash_expanded&&!deck_view.only);
 for(int i=0;i<3;i++){
  pref.dash_motion=i;
  twice();assert(deck_view.only&&!dash_expanded);
  press(K_MENU,16);press(K_BACK,16);assert(deck_view.only&&!sheet_page);
  twice();assert(dash_expanded&&!deck_view.only);
  press(K_DOWN,18);assert(!dash_expanded&&!deck_view.only);
 }
 pref.dash_motion=0;wait_ticks(20);
 pref.map_right=pref.wide_map=1;render_background_dirty=1;
 press(315,32);
 pinned(K_MENU,25);pinned(K_BACK,22);
 pinned(308,33);pinned(308,36);
 pref.map_right=pref.wide_map=0;render_background_dirty=1;
 widget(DASH_CARD_WEATHER);wait_ticks(68);
 begin("header",20);
 press(314,10);press(314,55);press(302,18);press(314,73);
 pref.dash_media_status=1;press(K_RIGHT,34);press(314,35);wait_ticks(85);finish();
 pref.dash_media_status=0;press(315,24);assert(!deck_view.only);
 fprintf(stderr,"Driving glass stable across docked menus and incoming calls.\n");
 em_follow=1;wait_ticks(40);
 int anchor=drive_cy;
 struct HudBox fixed=map_window.box;
 assert(fixed.y==DASH_MARGIN&&fixed.h==H-2*DASH_MARGIN);
 assert(drive_cx==fixed.x+fixed.w/2);
 begin("overlay",24);
 press(307,21);assert(dash_has_camera());
 press(302,10);press(314,28);
 assert(hud_box_eq(fixed,map_window.box));
 assert(dash_corner.item.key);
 assert(anchor+12<DASH_PILL_Y-DASH_MARGIN-DASH_ALERT_H-DASH_GAP);
 assert(drive_cy==anchor);
 sample_camera=0;camera_clear();wait_ticks(56);
 assert(drive_cy==anchor);
 press(K_BACK,43);press(K_BACK,44);
 assert(!dash_expanded&&drive_cy==anchor);
 assert(hud_box_eq(fixed,map_window.box));
 finish();
 /* Keep camera, lanes and the turn active together. Restore the original
  * route sources and test a real loss of the simulated GPS fix. */
 em_follow=0;em_speed=0;em_gps();wait_ticks(32);
 struct LgRecord lanes={.flags=LG_FLAG_LANES|LG_FLAG_SIGN,.tier=LG_TIER_MWAY,.lane_count=4,
  .lanes={LG_LANE_THRU,LG_LANE_THRU,LG_LANE_THRU|LG_LANE_SRIGHT,LG_LANE_SRIGHT}};
 copystr(lanes.shield_ref,sizeof(lanes.shield_ref),"M60");copystr(lanes.exit_ref,sizeof(lanes.exit_ref),"J12");
 copystr(lanes.dest,sizeof(lanes.dest),"Manchester / Salford");
 int old_lg=lg_ok;
 lg_set_test_record(&lanes,LG_LANE_SRIGHT);
 wait_ticks(25);assert(lg_hud_cache.valid);
 begin("junction",24);
 pinned(K_MENU,19);assert(lg_hud_to);pinned(K_BACK,19);
 assert(map_window.box.h==fixed.h&&drive_cy+18<DASH_PILL_Y-DASH_MARGIN-DASH_ALERT_COMPACT_H-8-LG_HUD_H);
 dash_turns_refresh();
 if(dash_card(HC_TURN)->box.a)assert(dash_turns.after>=nav_man_idx);
 if(dash_card(HC_TURN_NEXT)->box.a)assert(dash_turns.after>=nav_next_idx);
 twice();wait_ticks(19);assert(deck_view.only);
 press(307,37);assert(dash_has_camera());
 press(314,22);
 sample_camera=0;camera_clear();wait_ticks(35);
 assert(dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD);
 lg_set_test_record(0,0);lg_ok=old_lg;wait_ticks(41);
 press(K_BACK,25);finish();
 press(316,88);assert(!trip.active&&cruise.n>0&&em_speed>0);
 widget(DASH_CARD_GPS);
 begin("local",22);assert(!dash_card(HC_TURN)->box.a&&dash_card(HC_SPEED)->box.a);
 twice();wait_ticks(21);assert(deck_view.only&&!trip.active);
 u32 still=render_stats.maps;
 wait_ticks(13);assert(render_stats.maps==still);
 press(K_SR,31);press(302,48);wait_ticks(62);press(K_BACK,25);finish();
 press(316,14);assert(!cruise.n&&!em_speed);
 press(315,20);press(303,24);assert(!gps.fix);
 begin("signal",21);press(303,75);assert(gps.fix);finish();
 speed_run();average_run();
 fprintf(stderr,"Layout controls, cold start, Trips, menus, calls and all motion modes passed.\n");
 return 0;
}
