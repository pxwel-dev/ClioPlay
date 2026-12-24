/* Production sheet workflows: real keys, persistence, asynchronous updates. */
#define HOST_TEST 1
#define CLIO_THEME_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#include "fixtures/itinerary-drawer.h"
#ifdef CLIO_CONSOLE_TEST
#include "fixtures/console-input.h"
#endif
static void reset(void){
 hud_capture_clock=1;hud_capture_ms=10000;screen=SCR_MAP;modal=MOD_NONE;pref.language=0;
 mapok=0;gps.fix=0;gps.hour=12;gps.min=35;route_status=hud_observed_route=R_IDLE;
 rp_close();trip_discard_draft();recenter_map();
 memset(&trip,0,sizeof(trip));nrecents=nfaves=0;coordinates_active=0;phone_dest.valid=0;
 hud_reset_animations();s_unlink(TRIP_PATH);s_unlink(RECENT_PATH);s_unlink(FAVES_PATH);s_unlink(BT_CMD_PATH);
 menu_reset(hud_now_ms());
}
static void choose(int row){
 while(sheet_focus<row)key_handle(K_DOWN);
 while(sheet_focus>row)key_handle(K_UP);
 assert(sheet_focus==row);key_handle(K_ENTER);
}
static void tabs(void){
 reset();for(int i=0;i<15;i++){char name[40];snprintf(name,sizeof(name),"Place %d",i);add_recent(name,100+i*100,200+i*100);add_fave_place(name,100+i*100,200+i*100);}
 /* Heights on either side of a row boundary keep the same pixel motion. */
 for(int height=130,last=0;height>=90;height--){
  struct MenuRows rows=menu_rows(54,height,22,12,7);
  assert(rows.offset==8*22-height&&(height==130||rows.offset==last+1));
  assert(rows.first<=7&&rows.end>7&&clip_y==54&&clip_bottom==54+height);
  int y=rows.top+7*22-rows.offset;
  assert(menu_row_opacity(rows,y,22,16)==16);
  assert(menu_row_opacity(rows,rows.top-11,22,16)==8);
  last=rows.offset;menu_rows_end(rows,450,22,12,16);
  assert(clip_y==0&&clip_bottom==H);
 }
 places_tab=0;menu_open(P_PLACES,0,hud_now_ms());key_handle(K_SR);key_handle(K_ESC);assert(sheet_page==P_PLACES&&!places_tab&&sheet_focus==0);
 key_handle(K_UP);assert(sheet_focus==nrecents-1);key_handle(K_DOWN);assert(sheet_focus==0);
 for(int i=0;i<10;i++)key_handle(K_DOWN);assert(sheet_focus==10);
 key_handle(K_RIGHT);assert(places_tab==1&&sheet_focus==0);key_handle(K_DOWN);
 key_handle(K_RIGHT);assert(sheet_page==P_NEARBY&&sheet_focus==0);key_handle(K_DOWN);assert(sheet_focus==1);
 key_handle(K_RIGHT);assert(sheet_page==P_PLACES&&!places_tab&&sheet_focus==10);
 key_handle(K_LEFT);assert(sheet_page==P_NEARBY&&sheet_focus==1);
 key_handle(K_LEFT);assert(sheet_page==P_PLACES&&places_tab==1&&sheet_focus==1);
 key_handle(K_MAP);key_handle(K_MENU);assert(sheet_page==P_SETTINGS&&sheet_focus==0);
 key_handle(K_MENU);assert(sheet_page==P_CLOSED&&screen==SCR_MAP);
}
static void saved_places(void){
 reset();add_recent("Museum",5498000,-164000);places_tab=0;menu_open(P_PLACES,0,hud_now_ms());key_handle(K_ENTER);
 assert(sheet_page==P_PLACE);choose(2);assert(sheet_page==P_NAME&&kbd_place_lat==5498000&&kbd_place_lon==-164000);
 copystr(kbd_text,sizeof(kbd_text),"My Museum");pk_focus=PK_SAVE;key_handle(K_ENTER);
 assert(sheet_page==P_PLACES&&places_tab==1&&nfaves==1&&faves[0].lat==5498000&&streq(faves[0].name,"My Museum"));
 key_handle(K_ENTER);choose(2);assert(sheet_page==P_NAME);copystr(kbd_text,sizeof(kbd_text),"Renamed");pk_focus=PK_SAVE;key_handle(K_ENTER);
 assert(streq(faves[0].name,"Renamed"));key_handle(K_ENTER);choose(0);
 assert(itinerary_drawer_visible()&&!trip.active&&trip_draft_valid&&trip_itinerary()->count==1&&trip_itinerary()->target[0].lat==5498000);
 itinerary_footer(0);assert(sheet_page==P_SOURCE);
 key_handle(K_ENTER);assert(sheet_page==P_PLACES&&places_picker);key_handle(K_ENTER);
 assert(sheet_page==P_REVIEW&&coordinates.action==DEST_PICK_ADD_STOP&&trip_itinerary()->count==1);
 key_handle(K_ENTER);assert(!trip.active&&trip_itinerary()->count==2&&itinerary_drawer_visible()&&trip_itinerary()->target[0].lat==5498000);
 /* Draft cancellation does not modify trip; back preserves the source. */
 itinerary_footer(0);choose(1);key_handle(K_ENTER);
 assert(sheet_page==P_REVIEW&&review_from_place);choose(1);assert(sheet_page==P_COORD);
 key_handle(K_ESC);key_handle(K_BACK);assert(sheet_page==P_REVIEW&&review_from_place&&coordinates_active);
 assert(streq(coordinates.value[0],"54.98000")&&streq(coordinates.name,"Renamed"));
 key_handle(K_BACK);assert(sheet_page==P_PLACES);
 key_handle(K_BACK);assert(sheet_page==P_SOURCE);key_handle(K_BACK);assert(itinerary_drawer_visible()&&trip_itinerary()->count==2);
}
static void itinerary(void){
 reset();set_destination("Home",100,200);assert(trip_add_stop("First",110,210));assert(trip_add_stop("Second",120,220));
 itinerary_open_row(1);key_handle(K_ENTER);itinerary_select_action(RPSUB_MOVE_UP);
 assert(itinerary_drawer_visible()&&streq(trip_itinerary()->target[0].name,"Second"));
 assert(trip_draft_valid&&streq(trip.target[0].name,"First"));
 itinerary_open_row(0);key_handle(K_ENTER);itinerary_select_action(RPSUB_REMOVE_STOP);
 assert(rp_sub==RP_SUB_CANCEL&&rp_confirm_remove==0&&rp_sub_focus==1);
 key_handle(K_ENTER);assert(trip_itinerary()->count==3&&itinerary_drawer_visible());
 key_handle(K_ENTER);itinerary_select_action(RPSUB_REMOVE_STOP);key_handle(K_LEFT);key_handle(K_ENTER);
 int count=trip_itinerary()->count;assert(count==2&&trip.count==3&&streq(trip_itinerary()->target[0].name,"First"));
 itinerary_open_row(1);key_handle(K_ENTER);itinerary_select_action(RPSUB_CHANGE_DEST);
 assert(sheet_page==P_SOURCE&&source_action==DEST_PICK_CHANGE_DEST);
 key_handle(K_BACK);assert(itinerary_drawer_visible());
 itinerary_open_row(count);rp_trip_footer_focus=0;key_handle(K_RIGHT);assert(rp_trip_footer_focus==1);
 key_handle(K_RIGHT);assert(rp_trip_footer_focus==2);key_handle(K_RIGHT);assert(rp_trip_footer_focus==0);
 key_handle(K_LEFT);key_handle(K_ENTER);assert(rp_sub==RP_SUB_CANCEL&&rp_sub_focus==1);
 key_handle(K_BACK);assert(trip.active&&rp_trip_footer_focus==2);
 key_handle(K_DOWN);assert(rp_drawer_focus==0);key_handle(K_UP);assert(rp_drawer_focus==count);
 key_handle(K_ENTER);key_handle(K_LEFT);key_handle(K_ENTER);
 assert(!trip.active&&!trip.count&&!trip_draft_valid);
}
static void manual_preview_rollback(void){
 reset();set_destination("Home",100,200);rp_close();trip_need_route=trip_route_defer=0;gps.fix=1;
 route_status=R_READY;route_head=0;route_n=2;
 route_lat[0]=95;route_lon[0]=190;route_lat[1]=100;route_lon[1]=200;
 route_seg_arc[1]=ROUTE_NOARC;
 trip_itinerary_add(0,"First",110,210);
 assert(trip.count==1&&trip_draft.count==2&&trip_start_pending&&route_status==R_READY&&!rp_active);
 rp_service(hud_now_ms());
 assert(trip_start_calculating&&!trip_manual_preview&&trip.count==1&&trip_preview_replaced_route&&trip_need_route);
 save_trip();
 FILE*f=fopen(TRIP_PATH,"rb");u32 magic=0;struct TripState saved;
 assert(f&&fread(&magic,4,1,f)==1&&magic==0x35525443u);
 assert(fread(&saved,sizeof(saved),1,f)==1&&!fclose(f)&&saved.count==1&&streq(saved.target[0].name,"Home"));
 trip_need_route=0;route_status=R_UNREACHABLE;rp_service(hud_now_ms());
 assert(trip_retry.waiting&&trip_start_calculating&&!trip_preview_failed&&trip_draft.count==2);
 /* A missing graph, unlike a temporary road match, still rolls the edit back. */
 route_status=R_NOFILE;rp_service(hud_now_ms());
 assert(itinerary_drawer_visible()&&trip.count==1&&trip_draft.count==2&&trip_preview_failed&&!trip_start_pending&&trip_need_route);
 assert(streq(trip_preview_status(),"Route unavailable"));
 key_handle(K_ENTER);
 assert(trip_manual_preview==TRIP_PREVIEW_ROUTING&&trip.count==2&&!trip_preview_failed);
 route_status=R_READY;route_head=0;route_n=2;trip_need_route=0;
 rp_enter(hud_now_ms());assert(rp_active&&sheet_page==P_CLOSED);
 key_handle(K_BACK);
 assert(!rp_active&&!trip_manual_preview&&!trip_draft_valid&&trip.count==1&&trip_need_route);
 /* A later stop enters the active itinerary without opening the preview. */
 assert(trip_add_stop("First",110,210));rp_close();
 route_status=R_READY;trip_need_route=0;
 assert(trip_itinerary_add(1,"Later",120,220)==1);
 assert(!trip_draft_valid&&!rp_active&&trip.count==3&&streq(trip.target[1].name,"Later")&&route_status==R_READY&&!trip_need_route);
}
/* Write the exact saved format so the migration checks can load it. */
static void write_trip_fixture(u32 magic,const void*data,size_t size){
 FILE*f=fopen(TRIP_PATH,"wb");assert(f);assert(fwrite(&magic,4,1,f)==1);assert(fwrite(data,size,1,f)==1);assert(!fclose(f));
}
static void long_itinerary(void){
 reset();assert(TRIP_MAX_TARGETS==24);set_destination("Home",100,200);
 for(int i=1;i<TRIP_MAX_TARGETS;i++){char name[32];snprintf(name,sizeof(name),"Stop %d",i);assert(trip_add_stop(name,100+i,200+i));}
 assert(trip.count==24&&streq(trip.target[23].name,"Home"));
 assert(!trip_add_stop("Overflow",0,0));
 itinerary_open_row(0);
 for(int i=1;i<=23;i++){key_handle(K_DOWN);assert(rp_drawer_focus==i);}
 key_handle(K_ENTER);assert(rp_sub==RP_SUB_STOP);key_handle(K_BACK);assert(rp_drawer_focus==23);
 key_handle(K_DOWN);assert(rp_drawer_focus==24);rp_trip_footer_focus=0;
 key_handle(K_ENTER);assert(itinerary_drawer_visible()&&trip.count==24&&streq(notice_text,ui_tr("Trip full - stop not added")));
 key_handle(K_LEFT);key_handle(K_ENTER);assert(rp_sub==RP_SUB_CANCEL&&rp_sub_focus==1);key_handle(K_BACK);
 rp_close();menu_close(hud_now_ms());phone_dest.valid=1;phone_dest.action='S';phone_destination_apply();assert(!phone_dest.valid&&trip.count==24&&streq(notice_text,ui_tr("Trip full - stop not added")));
 trip_change_destination("New home",500,600);assert(trip.count==24&&streq(trip.target[23].name,"New home"));
 trip_move_stop(22,-1);assert(streq(trip.target[21].name,"Stop 23"));trip_move_stop(21,1);
 trip_remove_stop(22);assert(trip.count==23&&streq(trip.target[22].name,"New home"));assert(trip_add_stop("Replacement",777,888));
 for(int i=0;i<4;i++)trip_continue_after_stop();assert(trip.active_idx==4);
 struct TripState saved=trip;memzero(&trip,sizeof(trip));load_trip();assert(!memcmp(&saved,&trip,sizeof(trip)));
 while(!trip_current_is_destination()){int i=trip.active_idx;trip_continue_after_stop();assert(trip.active_idx==i+1&&trip_current()==&trip.target[i+1]);}
 assert(trip.active_idx==23&&streq(trip_current()->name,"New home"));trip_continue_after_stop();assert(trip.active_idx==23);
 /* Legacy CTR4 (10-target v3.0.2 format) upgrades seamlessly on load! */
 struct TripStateV4 v4;memzero(&v4,sizeof(v4));v4.active=1;v4.count=2;v4.active_idx=0;
 v4.target[0]=(struct TripTargetV4){5498000,-165000,"Legacy Stop"};
 v4.target[1]=(struct TripTargetV4){5500000,-160000,"Legacy Dest"};
 write_trip_fixture(0x34525443u,&v4,sizeof(v4));load_trip();
 assert(trip.active&&trip.count==2&&streq(trip.target[0].name,"Legacy Stop")&&trip.target[0].flags==0);
 /* Unsupported versions & corrupt CTR4/CTR5 records are still rejected safely. */
 const u32 unsupported[]={0x31525443u,0x32525443u,0x33525443u,0};
 for(unsigned i=0;i<sizeof(unsupported)/sizeof(unsupported[0]);i++){
  write_trip_fixture(unsupported[i],&saved,sizeof(saved));load_trip();assert(!trip.active&&!trip.count);
  FILE*f=fopen(TRIP_PATH,"rb");u32 magic=0;assert(f&&fread(&magic,4,1,f)==1&&magic==unsupported[i]);fclose(f);
 }
 write_trip_fixture(0x35525443u,&saved,12);load_trip();assert(!trip.active&&!trip.count);
 struct TripState bad=saved;bad.count=255;write_trip_fixture(0x35525443u,&bad,sizeof(bad));load_trip();assert(!trip.active&&!trip.count);
 bad=saved;bad.active_idx=24;write_trip_fixture(0x35525443u,&bad,sizeof(bad));load_trip();assert(!trip.active&&!trip.count);
}
static void itinerary_connector_bounds(void){
 reset();load_font();set_destination("Destination",100,200);for(int i=0;i<9;i++)assert(trip_add_stop("Stop",i,i));
 itinerary_open_row(0);struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
 for(int night=0;night<2;night++)for(int n=1;n<=TRIP_MAX_TARGETS;n++){
  apply_palette(night);trip.count=n;struct HudBox b=rp_drawer_target_box(RP_DRAWER_TRIP,dock,hud_now_ms());
  assert(b.x>=0&&b.x+b.w<=W&&b.y>=0&&b.y+b.h<=RP_DOCK_Y);
  int list_top=b.y+RP_DRAWER_HEADER+RP_TRIP_EDIT_STATUS_H+2,footer=b.y+b.h-RP_TRIP_FOOTER_H-3;
  assert(footer-list_top-4>=RP_DRAWER_ROW-1);
  for(int sel=0;sel<=n;sel++){
   rp_drawer_focus=sel;rp_drawer_rect_seen=0;rp_drawer_from=256;rp_drawer_at=hud_now_ms()-RP_DRAWER_MS;
   fill(0,0,W,H,C_BG);rp_draw_drawer(dock,hud_now_ms());
   assert(clip_x==0&&clip_y==0&&clip_right==W&&clip_bottom==H&&hud_ink_alpha==16);
  }
 }
 rp_close();
}
static void bluetooth(void){
 reset();nbtdev=2;btui.connected=1;
 copystr(btdev[0].name,sizeof(btdev[0].name),"One");copystr(btdev[0].addr,18,"00:11:22:33:44:00");btdev[0].connected=0;
 copystr(btdev[1].name,sizeof(btdev[1].name),"Two");copystr(btdev[1].addr,18,"00:11:22:33:44:01");btdev[1].connected=1;
 /* The physical Menu key opens Settings, not the historical full-screen menu.
  * Enter Bluetooth, choose the second device with keys, and exercise the
  * canonical address-stable device action sheet. */
 key_handle(K_MENU);assert(sheet_page==P_SETTINGS&&sheet_focus==0);
 key_handle(K_ENTER);assert(sheet_page==P_PHONE&&sheet_focus==0);
 key_handle(K_DOWN);key_handle(K_DOWN);assert(sheet_focus==2);
 key_handle(K_SR);assert(sheet_page==P_PHONE&&sheet_focus==2);
 {FILE*none=fopen(BT_CMD_PATH,"r");assert(!none);}
 key_handle(K_DOWN);assert(sheet_focus==3);key_handle(K_DOWN);assert(sheet_focus==0);key_handle(K_ENTER);assert(sheet_page==P_PAIR);key_handle(K_BACK);assert(sheet_page==P_PHONE&&sheet_focus==0);
 key_handle(K_UP);assert(sheet_focus==3);key_handle(K_ENTER);assert(pref.calls);key_handle(K_ENTER);assert(!pref.calls);key_handle(K_UP);assert(sheet_focus==2);
 key_handle(K_ENTER);assert(sheet_page==P_PHONE_ACTIONS);
 struct BtDeviceUi temp=btdev[0];btdev[0]=btdev[1];btdev[1]=temp;menu_sync(hud_now_ms());assert(menu_phone_index()==0);
 key_handle(K_ENTER);assert(sheet_page==P_PHONE);
 FILE*f=fopen(BT_CMD_PATH,"r");assert(f);char cmd[128];assert(fgets(cmd,sizeof(cmd),f));fclose(f);assert(strstr(cmd,"DISCONNECT 00:11:22:33:44:01"));
 sheet_focus=1;key_handle(K_ENTER);nbtdev=0;menu_sync(hud_now_ms());assert(sheet_page==P_PHONE);
 key_handle(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==0);
 key_handle(K_BACK);assert(sheet_page==P_CLOSED&&screen==SCR_MAP);
}
static void nmea_line(const char*s){char b[128];snprintf(b,sizeof(b),"%s",s);parse_nmea(b);}
static void clock_fold(void){
 reset();load_font();apply_palette(1);
 for(int left=0;left<=1;left++)for(int mode=GPS_HUD_COMPACT;mode<=GPS_HUD_FULL;mode++){
  struct HudTween t={0};t.target.value=GPS_HUD_MIN;
  t.target.kind=4;copystr(t.target.title,193,"12:35:07");copystr(t.target.detail,112,"18°C");
  t.previous=t.target;t.previous.value=mode;t.content_at=1000;
  t.from=hud_box(left?8:W-178,8,170,mode==GPS_HUD_COMPACT?50:mode==GPS_HUD_MEDIUM?88:126);
  t.target.box=hud_box(left?8:W-172,8,164,27);t.position_at=1000;
  for(int dt=0;dt<320;dt+=10){
   int a,offset;const struct HudCard*card=hud_ink_card(&t,1000+dt,&a,&offset);
   struct HudBox b=hud_pose(&t,1000+dt);
   fill(0,0,W,36,0);hud_ink_alpha=a;gps_hud_draw(b,card,&t);
   int x=left?b.x+91:b.x+b.w-93;
   for(int y=12;y<=29;y++)assert(!!fb[y*W+x]==(y>=15&&y<27));
  }
 }
}
static void gps_panel(void){
 reset();assert(screen==SCR_MAP);
 memset(&gps,0,sizeof(gps));gps.hour=12;gps.min=35;track_course=-1;
 assert(gps_accuracy_dm()<0&&gps_panel_heading()<0);
 nmea_line("$GPRMC,123507,A,4729.887,N,01902.420,E,010.0,091.0,171126,,,A*00");
 nmea_line("$GPGGA,123507,4729.887,N,01902.420,E,1,07,1.4,120.0,M,,M,,*00");
 assert(gps.fix&&gps.sats==7&&gps.hdop10==14&&gps_accuracy_dm()==70&&gps.alt_valid&&gps.alt_dm==1200);
 /* Fresh GST error estimates take precedence over the HDOP estimate. */
 nmea_line("$GPGST,123507,1.2,2.1,1.6,30.0,3.0,4.0,4.0*00");assert(gps.gst_dm==50&&gps_accuracy_dm()==50);
 gps_gst_ms=s_now_ms()-GPS_GST_FRESH_MS-1;assert(gps_accuracy_dm()==70);
 nmea_line("$GPGST,123508,,,,,,,*00");assert(gps_accuracy_dm()==70);
 nmea_line("$GPGGA,123509,,,,,0,00,,,M,,M,,*00");assert(!gps.fix&&!gps.hdop10&&!gps.alt_valid&&gps_accuracy_dm()<0);
 nmea_line("$GPGGA,123510,3130.000,N,03530.000,E,1,05,1.0,-415.6,M,,M,,*00");assert(gps.alt_valid&&gps.alt_dm==-4156);
 nmea_line("$GPGGA,123511,3130.000,N,03530.000,E,1,05,1.0,,M,,M,,*00");assert(gps.fix&&!gps.alt_valid);
 /* Heading follows the map course, stays visible when stopped and needs a fix. */
 display_course_valid=0;track_course=-1;gps.fix=1;gps.course=91;gps.mph10=0;assert(gps_panel_heading()==91);
 display_course=200;display_course_valid=1;assert(gps_panel_heading()==200);
 gps.fix=0;assert(gps_panel_heading()<0);gps.fix=1;display_course_valid=0;
 char b[32];pref.units=1;gps_accuracy_text(b,sizeof(b),34);assert(streq(b,"3 m"));
 gps_accuracy_text(b,sizeof(b),2);assert(streq(b,"1 m"));gps_accuracy_text(b,sizeof(b),20000);assert(streq(b,">999 m"));
 gps_altitude_text(b,sizeof(b),1204);assert(streq(b,"120 m"));gps_altitude_text(b,sizeof(b),-4156);assert(streq(b,"-416 m"));
 pref.units=2;gps_accuracy_text(b,sizeof(b),40);assert(streq(b,"13 ft"));gps_altitude_text(b,sizeof(b),1200);assert(streq(b,"394 ft"));pref.units=0;
 pref.hoff=1;pref.moff=0;gps.hour=23;gps.min=59;gps.sec=7;gps_time_text(b,sizeof(b));assert(streq(b,"00:59:07"));pref.hoff=0;
 gps.hour=-1;gps_time_text(b,sizeof(b));assert(streq(b,"--:--:--"));gps.hour=12;gps.min=35;
 /* Degrees and decimal minutes: 2-digit latitude, 3-digit longitude degrees. */
 gps_coordinate_text(b,sizeof(b),4749811,'N','S');assert(streq(b,"47° 29.887' N"));
 gps_coordinate_text(b,sizeof(b),-165638,'E','W');assert(streq(b,"001° 39.383' W"));
 gps_coordinate_text(b,sizeof(b),-5,'N','S');assert(streq(b,"00° 00.003' S"));
 gps_coordinate_text(b,sizeof(b),17999999,'E','W');assert(streq(b,"179° 59.999' E"));
 gps_coordinate_text(b,sizeof(b),0,'E','W');assert(streq(b,"000° 00.000' E"));
 /* Direct toggle expands/collapses the live clock/GPS HUD without blocking the map. */
 pref.gps_hud=0;assert(gps_hud_mode()==GPS_HUD_OFF);
 gps_hud_toggle();assert(pref.gps_hud&&screen==SCR_MAP&&gps_hud_mode()==GPS_HUD_FULL);
 gps_hud_toggle();assert(!pref.gps_hud&&screen==SCR_MAP&&gps_hud_mode()==GPS_HUD_OFF);
 /* SOFT-RIGHT (K_SR) toggles the Right Pane (Weather <-> GPS) identically on remote and console;
  * UP flips between Weather and GPS while open, DOWN cycles and saves each widget's size independently,
  * and OK no longer double-toggles GPS. */
 hud_capture_clock=1;
 for(int has_fix=0;has_fix<2;has_fix++){
  reset();pref.gps_hud=0;pref.right_pane=0;pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_FULL;assert(screen==SCR_MAP);
  gps.fix=has_fix;trip.active=has_fix;route_status=has_fix?R_READY:R_IDLE;
  roadctx.valid=has_fix;copystr(roadctx.street,sizeof(roadctx.street),has_fix?"Quayside":"");
  hud_capture_ms=20000;key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud);
  hud_capture_ms=21000;key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud);
  hud_capture_ms=22000;key_handle(K_SR);assert(screen==SCR_MAP&&pref.gps_hud&&gps_hud_mode()==GPS_HUD_FULL&&pref.right_pane==0);
  hud_capture_ms=22200;key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==0&&pref.wx_hud_size==GPS_HUD_MEDIUM&&gps_hud_mode()==GPS_HUD_MEDIUM);
  hud_capture_ms=22500;key_handle(K_UP);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_FULL&&gps_hud_mode()==GPS_HUD_FULL);
  hud_capture_ms=22700;key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_MEDIUM);
  hud_capture_ms=22800;key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_COMPACT&&gps_hud_mode()==GPS_HUD_COMPACT);
  hud_capture_ms=22850;key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_FULL&&gps_hud_mode()==GPS_HUD_FULL);
  hud_capture_ms=22900;key_handle(K_UP);assert(pref.gps_hud&&pref.right_pane==0&&pref.wx_hud_size==GPS_HUD_MEDIUM&&gps_hud_mode()==GPS_HUD_MEDIUM);
  save_prefs();pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_COMPACT;load_prefs();
  assert(pref.wx_hud_size==GPS_HUD_MEDIUM&&pref.gps_hud_size==GPS_HUD_FULL);
  hud_capture_ms=23000;key_handle(K_SR);assert(!pref.gps_hud&&gps_hud_mode()==GPS_HUD_OFF);
  hud_capture_ms=23500;key_handle(K_UP);assert(!pref.gps_hud&&pref.right_pane==0&&!rp_active&&!freecam);
  pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_FULL;
 }
 /* Existing OK priorities (OK-to-review invitation, BT CTRL, Explore) always win. */
 reset();pref.gps_hud=0;gps.fix=track_valid=1;gps.lat=track_lat=5497800;gps.lon=track_lon=-161700;
 trip.active=trip.count=0;pref.learn_history=pref.destination_predictions=1;mob_declined_n=0;
 hud_capture_ms=50000;key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud);
 mob_suggest_valid=1;mob_suggest_serial++;
 mob_suggest_point=(struct MobPoint){5497800,-161700};nfaves=1;faves[0].lat=5497800;faves[0].lon=-161700;copystr(faves[0].name,sizeof(faves[0].name),"Home");
 assert(suggested_place(&hud_suggestion_place));hud_suggestion_invited=mob_suggest_serial;
 copystr(hud_tween[HC_STATUS].target.traffic_hint,sizeof(hud_tween[HC_STATUS].target.traffic_hint),hud_inv_hint());
 assert(hud_suggestion_shortcut_ready());
 hud_capture_ms=50500;key_handle(K_ENTER);assert(sheet_page==P_CONFIRM&&confirm_kind==4&&!pref.gps_hud);
 mob_suggest_valid=0;hud_suggestion_invited=0;pref.learn_history=0;key_handle(K_MAP);
 hud_capture_ms=60000;key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud);
 btui.connected=1;hw_bluetooth_enabled=1;set_band("CD");bt_control_mode=1;
 hud_capture_ms=60500;key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud&&bt_control_mode);
 bt_control_mode=0;
 hud_capture_ms=70000;key_handle(K_ENTER);assert(screen==SCR_MAP&&!pref.gps_hud);
 freecam=1;cam_lat=gps.lat;cam_lon=gps.lon;
 hud_capture_ms=70500;key_handle(K_ENTER);assert(modal==MOD_ROUTE_POINT&&!pref.gps_hud);
 modal=MOD_NONE;freecam=0;
 /* Adaptive tiers: FULL on drive map, COMPACT (52 px) for all popups keeping them
  * vertically centred, MIN (27 px, seconds still visible!) for Menus and Explore. */
 reset();load_font();pref.gps_hud=1;gps.fix=track_valid=1;gps.hour=12;gps.min=35;gps.sec=7;gps.sats=9;gps.hdop10=8;gps.alt_valid=1;gps.alt_dm=620;
 car.tempok=1;car.temp=18;screen=SCR_MAP;freecam=0;modal=MOD_NONE;
 hud_capture_ms=80000;hud_prepare(5,80000,1);
 assert(gps_hud_mode()==GPS_HUD_FULL&&hud_tween[HC_CLOCK].target.box.w==GPS_HUD_W&&hud_tween[HC_CLOCK].target.box.h==GPS_HUD_FULL_H);
 assert(streq(hud_tween[HC_CLOCK].target.title,"12:35:07"));
 /* Status pill stays cleanly beside the expanded GPS card without overlapping. */
 btui.connected=1;hw_bluetooth_enabled=1;set_band("CD");bt_control_mode=1;
 hud_prepare(5,80050,1);
 assert(hud_tween[HC_STATUS].target.box.x+hud_tween[HC_STATUS].target.box.w+8<=hud_tween[HC_CLOCK].target.box.x);
 bt_control_mode=0;
 /* Popups use COMPACT (52 px) and stay vertically centred identically to GPS-off. */
 pref.gps_hud=0;confirm_kind=2;menu_open(P_CONFIRM,1,80075);hud_prepare(5,80075,1);menu_prepare(80075);
 int centered_confirm_y=sheet_to_box.y;
 pref.gps_hud=1;hud_prepare(5,80100,1);menu_prepare(80100);
 assert(gps_hud_mode()==GPS_HUD_COMPACT&&hud_tween[HC_CLOCK].target.box.h==GPS_HUD_COMPACT_H);
 assert(sheet_to_box.y==centered_confirm_y&&streq(hud_tween[HC_CLOCK].target.title,"12:35:07"));
 menu_close(80125);pref.gps_hud=0;modal=MOD_RESUME_TRIP;hud_prepare(5,80125,1);popup_prepare(80125);
 int centered_modal_y=popup.to.y;
 pref.gps_hud=1;hud_prepare(5,80150,1);popup_prepare(80150);
 assert(gps_hud_mode()==GPS_HUD_COMPACT&&hud_tween[HC_CLOCK].target.box.h==GPS_HUD_COMPACT_H);
 assert(popup.to.y==centered_modal_y);
 modal=MOD_INTELLIGENCE_NOTICE;hud_prepare(5,80200,1);popup_prepare(80200);
 assert(gps_hud_mode()==GPS_HUD_COMPACT&&popup.to.y>=hud_tween[HC_CLOCK].target.box.y+hud_tween[HC_CLOCK].target.box.h+8);
 modal=MOD_NONE;
 /* Menus and Explore/Hub collapse smoothly to MIN (27 px) while keeping seconds visible. */
 key_handle(K_MENU);hud_prepare(5,80250,0);
 assert(sheet_page==P_SETTINGS&&gps_hud_mode()==GPS_HUD_MIN&&hud_tween[HC_CLOCK].target.box.h==27);
 assert(hud_tween[HC_CLOCK].target.box.w==W-HUD_CLOCK_X-8+HUD_CLOCK_SECONDS_W);
 assert(streq(hud_tween[HC_CLOCK].target.title,"12:35:07")&&streq(hud_tween[HC_CLOCK].target.detail,"18°C"));
 key_handle(K_MAP);hud_prepare(5,80300,1);
 assert(screen==SCR_MAP&&gps_hud_mode()==GPS_HUD_FULL);
 freecam=1;hud_prepare(5,80350,1);
 assert(gps_hud_mode()==GPS_HUD_MIN&&hud_tween[HC_CLOCK].target.box.h==27&&streq(hud_tween[HC_CLOCK].target.title,"12:35:07"));
 freecam=0;
 /* Render all active tiers in both Day/Night and Clock-left/Clock-right without clip leaks. */
 for(int night=0;night<2;night++)for(int swap=0;swap<2;swap++){
  apply_palette(night);pref.top_swap=swap;
  const int mods[]={MOD_NONE,MOD_RESUME_TRIP};
  for(unsigned k=0;k<2;k++){
   modal=mods[k];hud_prepare(5,80400+k*100,1);hud_settle_for_capture(80400+k*100);
   hud_draw_card(HC_CLOCK,80400+k*100);
   assert(clip_x==0&&clip_y==0&&clip_right==W&&clip_bottom==H&&hud_ink_alpha==16);
  }
 }
 modal=MOD_NONE;pref.top_swap=0;
 /* Persistence through real prefs.ini I/O. */
 mkdir(CLIO_HOST_ROOT "clio843",0777);
 pref.gps_hud=1;save_prefs();pref.gps_hud=0;load_prefs();assert(pref.gps_hud==1);
 pref.gps_hud=0;save_prefs();pref.gps_hud=1;load_prefs();assert(pref.gps_hud==0);
 hud_capture_clock=0;
 /* MENU opens Settings directly with Bluetooth at row 0 and Phone at row 1. */
 reset();menu_close(hud_now_ms());key_handle(K_MENU);
 assert(sheet_page==P_SETTINGS&&menu_count(P_SETTINGS)==SETTINGS_GROUP_COUNT+2);
 key_handle(K_ENTER);assert(sheet_page==P_PHONE);
 key_handle(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==0);
 key_handle(K_MENU);assert(sheet_page==P_CLOSED&&screen==SCR_MAP);
}
static void seed_poi_tile(int slot,u8 lvl,s32 tx,s32 ty,const int*kinds,const s32*lats,const s32*lons,const char*const*names,int count){
 struct Tile*t=&tc[slot];memzero(t,sizeof(*t));t->valid=1;t->lvl=lvl;t->tx=tx;t->ty=ty;t->age=++agec;
 u8*p=t->data;p[0]=0;p[1]=0;p[2]=(u8)count;p[3]=(u8)(count>>8);p[4]=p[5]=p[6]=p[7]=0;p+=8;
 int span=span_for_level((int)lvl);
 for(int i=0;i<count;i++){
  u32 lx=(u32)((lons[i]-tx*span)*4095LL/span),ly=(u32)((lats[i]-ty*span)*4095LL/span);
  int tl=(int)slen(names[i]);
  p[0]=(u8)kinds[i];p[1]=46;p[2]=(u8)lx;p[3]=(u8)(lx>>8);p[4]=(u8)ly;p[5]=(u8)(ly>>8);p[6]=(u8)tl;p[7]=0;p+=8;
  memcpy(p,names[i],(size_t)tl);p+=tl;
 }
 t->len=(u32)(p-t->data);
}
static void nearby_pois_workflow(void){
 reset();load_font();atlas_ready=0;memzero(tc,sizeof(tc));
 /* Missing map and missing GPS produce clean empty states. */
 mapok=0;gps.fix=0;track_valid=0;lastfix_valid=0;
 nearby_scan(NEARBY_CAT_FUEL);assert(nearby_count==0&&nearby_status==1);
 mapok=1;mh.minlvl=0;mh.maxlvl=6;mh.minlat=5490000;mh.maxlat=5510000;mh.minlon=-175000;mh.maxlon=-150000;
 nearby_scan(NEARBY_CAT_FUEL);assert(nearby_count==0&&nearby_status==2);
 /* Populate Z5 (inner city) and Z3 (regional) tiles with duplicate + distinct POIs. */
 gps.fix=1;gps.lat=track_lat=5497800;gps.lon=track_lon=-161700;track_valid=1;
 int cx5=tile_div(gps.lon,5),cy5=tile_div(gps.lat,5);
 int cx3=tile_div(gps.lon,3),cy3=tile_div(gps.lat,3);
 /* Fill empty negative entries only implicitly; seed two tiles with POIs. */
 int k5[]={6,8};s32 la5[]={5498000,5497950};s32 lo5[]={-161650,-161500};const char*n5[]={"Shell","Royal Victoria Infirmary"};
 seed_poi_tile(0,5,cx5,cy5,k5,la5,lo5,n5,2);
 /* Z3 has a generic duplicate near Shell (~15 m away) plus a farther Esso and a Parking lot. */
 int k3[]={6,6,7};s32 la3[]={5498010,5499200,5498300};s32 lo3[]={-161650,-161400,-161700};const char*n3[]={"FUEL","Esso","Grainger Car Park"};
 seed_poi_tile(1,3,cx3,cy3,k3,la3,lo3,n3,3);
 /* Fuel scan: Shell (closest, upgraded over generic FUEL dup) then Esso. */
 nearby_scan(NEARBY_CAT_FUEL);
 assert(nearby_count==2&&streq(nearby_pois[0].name,"Shell")&&streq(nearby_pois[1].name,"Esso"));
 assert(nearby_pois[0].dist_m<nearby_pois[1].dist_m);
 /* Hospital scan finds the inner-city Z5 hospital even when absent from Z3. */
 nearby_scan(NEARBY_CAT_HOSPITAL);
 assert(nearby_count==1&&streq(nearby_pois[0].name,"Royal Victoria Infirmary"));
 /* Distance formatting in metric and imperial. */
 char dist[24]="";pref.units=1;append_nearby_distance(dist,sizeof(dist),243);assert(streq(dist,"240 m"));
 dist[0]=0;append_nearby_distance(dist,sizeof(dist),1450);assert(streq(dist,"1.5 km"));
 dist[0]=0;pref.units=2;append_nearby_distance(dist,sizeof(dist),100);assert(streq(dist,"110 yd"));
 dist[0]=0;append_nearby_distance(dist,sizeof(dist),1609);assert(streq(dist,"1.0 mi"));
 pref.units=0;
 /* Full sheet navigation: Trip -> Left -> Nearby -> Fuel -> Shell -> Route as new. */
 menu_open(P_NEARBY,0,hud_now_ms());assert(sheet_page==P_NEARBY&&sheet_focus==0);
 key_handle(K_ENTER);assert(sheet_page==P_NEARBY_LIST&&nearby_count==2);
 key_handle(K_ENTER);assert(sheet_page==P_PLACE&&place_from_nearby&&menu_count(P_PLACE)==3);
 key_handle(K_ENTER);assert(itinerary_drawer_visible()&&!trip.active&&trip_itinerary()->count==1&&streq(trip_itinerary()->target[0].name,"Shell"));
 /* Add stop via P_SOURCE -> Nearby -> Parking -> Review -> Add stop. */
 itinerary_footer(0);assert(sheet_page==P_SOURCE);
 choose(2);assert(sheet_page==P_NEARBY&&places_picker);
 /* Left/Right in picker mode does not escape into Trip tabs. */
 key_handle(K_LEFT);assert(sheet_page==P_NEARBY&&places_picker);
 choose(1);assert(sheet_page==P_NEARBY_LIST&&nearby_count==1&&streq(nearby_pois[0].name,"Grainger Car Park"));
 key_handle(K_ENTER);assert(sheet_page==P_REVIEW&&review_from_place&&streq(coordinates.name,"Grainger Car Park"));
 key_handle(K_ENTER);assert(itinerary_drawer_visible()&&!trip.active&&trip_itinerary()->count==2&&streq(trip_itinerary()->target[0].name,"Grainger Car Park"));
 /* The following POI search uses a confirmed route fixture. */
 trip=*trip_itinerary();trip_discard_draft();
 /* Along-route ("On route") POI search: excludes behind-car & far-off-route POIs,
  * ranks forward corridor POIs chronologically, and toggles cleanly to Nearby via LEFT/RIGHT. */
 route_status=R_READY;route_head=0;route_n=4;route_result_m=3200;
 route_lat[0]=5497800;route_lon[0]=-161700;route_seg_m[0]=0;
 route_lat[1]=5498800;route_lon[1]=-161700;route_seg_m[1]=1110;
 route_lat[2]=5499800;route_lon[2]=-161700;route_seg_m[2]=1110;
 route_lat[3]=5500800;route_lon[3]=-161700;route_seg_m[3]=1110;
 {
  /* Seed Z5 tiles (0-5 km) + Z3 tile (15 km ahead) along northbound corridor:
   * - "Behind BP" 350 m south (behind car -> excluded in On route, visible in Nearby)
   * - "Off-Corridor Texaco" 1.8 km east (off corridor -> excluded in On route)
   * - "Ahead Shell" 650 m north right on route (off_m ~ 0 -> 1st in On route)
   * - "Junction Jet" 2.4 km north, 300 m east of corridor (off_m ~ 200 m -> 2nd)
   * - "Motorway Services" 12 km north on Z3 tile (3rd in On route via Z3 corridor pass!) */
  memzero(tc,sizeof(tc));
  mh.maxlat=5525000;
  route_n=5;route_lat[4]=5512000;route_lon[4]=-161700;route_seg_m[4]=12430;route_result_m=15760;
  int cy5a=tile_div(5498400,5),cy5n=tile_div(5500000,5),cy3far=tile_div(5510000,3);
  int rk0[]={6};s32 rla0[]={5497480};s32 rlo0[]={-161700};const char*rn0[]={"Behind BP"};
  seed_poi_tile(0,5,cx5,cy5,rk0,rla0,rlo0,rn0,1);
  int rk1[]={6};s32 rla1[]={5498400};s32 rlo1[]={-161700};const char*rn1[]={"Ahead Shell"};
  seed_poi_tile(1,5,cx5,cy5a,rk1,rla1,rlo1,rn1,1);
  int rk2[]={6};s32 rla2[]={5500000};s32 rlo2[]={-161300};const char*rn2[]={"Junction Jet"};
  seed_poi_tile(2,5,cx5,cy5n,rk2,rla2,rlo2,rn2,1);
  int rk3[]={6};s32 rla3[]={5498800};s32 rlo3[]={-158800};const char*rn3[]={"Off-Corridor Texaco"};
  seed_poi_tile(3,3,tile_div(-158800,3),tile_div(5498800,3),rk3,rla3,rlo3,rn3,1);
  int rk4[]={6};s32 rla4[]={5510000};s32 rlo4[]={-161650};const char*rn4[]={"Motorway Services"};
  seed_poi_tile(4,3,cx3,cy3far,rk4,rla4,rlo4,rn4,1);
  nearby_scan(NEARBY_CAT_FUEL);
  assert(nearby_scope==NEARBY_SCOPE_ROUTE);
  assert(nearby_count==3&&streq(nearby_pois[0].name,"Ahead Shell")&&streq(nearby_pois[1].name,"Junction Jet")&&streq(nearby_pois[2].name,"Motorway Services"));
  assert(nearby_pois[0].dist_m<nearby_pois[1].dist_m&&nearby_pois[1].dist_m<nearby_pois[2].dist_m);
  assert(nearby_pois[0].off_m<=120u&&nearby_pois[1].off_m>120u&&nearby_pois[2].off_m<=120u);
  /* Open unified P_NEARBY_LIST (no separate tabs): in-route auto-ranks along the corridor,
   * and adding a route POI inserts chronologically before downstream stops. */
  menu_open(P_NEARBY_LIST,0,hud_now_ms());
  assert(nearby_scope==NEARBY_SCOPE_ROUTE&&nearby_count==3&&streq(nearby_pois[0].name,"Ahead Shell"));
  /* Adding an On-route POI on Leg 0 of a 2-stop trip inserts BEFORE Stop 1 chronologically. */
  trip.active=1;trip.count=2;trip.active_idx=0;
  trip.target[0]=(struct TripTarget){5500800,-161700,"Mid Stop"};
  trip.target[1]=(struct TripTarget){5503000,-161700,"Final Dest"};
  key_handle(K_ENTER);assert(sheet_page==P_PLACE&&place_from_nearby);
  choose(1);assert(itinerary_drawer_visible()&&trip.count==2&&trip_draft.count==3);
  assert(streq(trip_draft.target[0].name,"Ahead Shell")&&streq(trip.target[0].name,"Mid Stop"));
  /* Without an active route, nearby_scan() automatically uses radial ranking (finds Behind BP). */
  route_status=R_IDLE;route_n=0;route_head=0;
  memzero(tc,sizeof(tc));
  seed_poi_tile(0,5,cx5,cy5,rk0,rla0,rlo0,rn0,1);
  seed_poi_tile(1,5,cx5,cy5a,rk1,rla1,rlo1,rn1,1);
  nearby_scan(NEARBY_CAT_FUEL);
  assert(nearby_scope==NEARBY_SCOPE_NEARBY);
  int saw_behind=0;for(int i=0;i<nearby_count;i++)if(streq(nearby_pois[i].name,"Behind BP"))saw_behind=1;
  assert(saw_behind);
 }
 route_status=R_IDLE;route_n=0;route_head=0;
 mapok=0;gps.fix=0;track_valid=0;memzero(tc,sizeof(tc));
}
static void bounds(void){
 reset();load_font();const int pages[]={P_HOME,P_SETTINGS,P_SET_DISPLAY,P_SET_HUD,P_SET_NAV,P_SET_HISTORY,P_SET_SYSTEM,P_PHONE,P_PLACES,P_NEARBY,P_NEARBY_LIST,P_SOURCE,P_COORD,P_NAME,P_REVIEW,P_CONFIRM};
 for(int night=0;night<2;night++)for(unsigned i=0;i<sizeof(pages)/sizeof(pages[0]);i++){
  apply_palette(night);menu_open(pages[i],0,hud_now_ms());hud_prepare(5,hud_now_ms(),1);hud_driver_prepare(hud_now_ms());menu_prepare(hud_now_ms());
  struct HudBox b=sheet_to_box;assert(b.x>=0&&b.x+b.w<=W&&b.y>=0&&b.y+b.h<=H);
  if(pages[i]==P_CONFIRM)assert(b.w==280&&b.h==92);
  if(compact_page(pages[i])&&hud_tween[HC_SPEED].target.box.a)assert(b.y+b.h+8<=hud_tween[HC_SPEED].target.box.y);
  menu_settle(hud_now_ms());menu_draw(hud_now_ms());assert(clip_x==0&&clip_y==0&&clip_right==W&&clip_bottom==H&&hud_ink_alpha==16);
 }
}
static void confirmation_typography(void){
 reset();load_font();struct HudBox b={100,90,280,92,256};
 static u16 expected[FB_PIX];
 for(int night=0;night<2;night++)for(int kind=0;kind<4;kind++){
  const int live[]={2,4,5,8};apply_palette(night);confirm_kind=live[kind];
  fill(0,0,W,H,C_BG);hud_ink_alpha=16;
  box_text(b.x+14,b.y+4,b.w-28,22,CONFIRMATION_FACE,ui_tr(menu_title(P_CONFIRM)),C_WHITE);
  memcpy(expected,fb,sizeof(fb));
  fill(0,0,W,H,C_BG);menu_contents(P_CONFIRM,0,b,16,hud_now_ms());
  for(int y=b.y+4;y<b.y+26;y++)assert(!memcmp(&expected[y*W],&fb[y*W],W*sizeof(u16)));
 }
 const int modals[]={MOD_ROUTE_POINT,MOD_RESUME_TRIP};
 for(unsigned i=0;i<sizeof(modals)/sizeof(modals[0]);i++){
  struct PopupView v;popup_build(&v,modals[i]);assert(v.count==3);
  for(int j=0;j<v.count;j++)assert(v.item[j].face==CONFIRMATION_FACE);
 }
}
/* Traverse every category (plus Bluetooth at row 0) with the real remote/console handler. */
static void settings_categories(void){
 reset();menu_close(hud_now_ms());key_handle(K_MENU);assert(sheet_page==P_SETTINGS&&sheet_focus==0);
 int bt_off=settings_first_group();
 if(bt_off){
  choose(0);assert(sheet_page==P_PHONE&&screen==SCR_BT);
  key_handle(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==0);
 }
 unsigned long long seen=1u; /* retired ordinary brightness ID 0 */
 int calibration_seen=0,ni_seen=0,date_seen=0;
 for(int g=0;g<SETTINGS_GROUP_COUNT;g++){
  choose(g+bt_off);assert(sheet_page==P_SET_DISPLAY+g&&sheet_focus==0&&screen==SCR_SET);
  key_handle(K_UP);assert(sheet_focus==menu_count(sheet_page)-1);
  key_handle(K_DOWN);assert(sheet_focus==0);
  for(int row=0;row<menu_count(sheet_page);row++){
   assert(sheet_focus==row);int id=settings_row(sheet_page,row);
   if(id==AP_EDIT_COLOURS){
    key_handle(K_ENTER);
    assert(sheet_page==P_SET_COLOURS&&sheet_focus==0&&screen==SCR_SET);
    for(int j=0;j<5;j++){
     int colour_id=settings_row(sheet_page,sheet_focus);
     assert(colour_id==27+j&&!(seen&(1u<<colour_id)));
     seen|=1u<<colour_id;
     key_handle(K_DOWN);
    }
    assert(settings_row(sheet_page,sheet_focus)==AP_RESET_PALETTE);
    key_handle(K_DOWN);
    assert(settings_row(sheet_page,sheet_focus)==AP_KEEP_COLOURS);
    key_handle(K_BACK);
    assert(sheet_page==P_SET_HUD&&sheet_focus==row);
   }else if(display_calibration_row(id)){
    assert(sheet_page==P_SET_DISPLAY&&row==id-DISPLAY_DAY_BRIGHT);
    int bit=1<<(id-DISPLAY_DAY_BRIGHT);assert(!(calibration_seen&bit));calibration_seen|=bit;
    int mode=display_calibration_mode(id),speed=gps.mph10,active=theme_resolved;
    int old_b[2]={display_brightness[0],display_brightness[1]},old_c[2]={display_contrast[0],display_contrast[1]},old_active=pref.bright;
    gps.mph10=0;
    if(display_calibration_is_contrast(id)){
     display_contrast[mode]=0;
     key_handle(K_RIGHT);assert(display_contrast[mode]==10&&display_contrast[1-mode]==old_c[1-mode]);
     key_handle(K_RIGHT);assert(display_contrast[mode]==20);
     key_handle(K_LEFT);assert(display_contrast[mode]==10);
     gps.mph10=50;key_handle(K_RIGHT);assert(display_contrast[mode]==10);gps.mph10=0;
     key_handle(K_ENTER);assert(display_contrast[mode]==0);
     assert(display_brightness[0]==old_b[0]&&display_brightness[1]==old_b[1]&&pref.bright==old_active);
    }else{
     display_brightness[mode]=50;if(mode==active)pref.bright=50;
     key_handle(K_RIGHT);assert(display_brightness[mode]==60&&display_brightness[1-mode]==old_b[1]);
     assert(pref.bright==(mode==active?60:old_active));
     key_handle(K_LEFT);assert(display_brightness[mode]==50);
     key_handle(K_ENTER);assert(display_brightness[mode]==50);
     assert(display_contrast[0]==old_c[0]&&display_contrast[1]==old_c[1]);
    }
    assert(theme_resolved==active);
    display_brightness[0]=old_b[0];display_brightness[1]=old_b[1];pref.bright=old_active;apply_brightness();
    display_contrast[0]=old_c[0];display_contrast[1]=old_c[1];gps.mph10=speed;
   }else if(id>=NI_SET_MODE&&id<=NI_SET_USUAL){
    int bit=1<<(id-NI_SET_MODE);assert(sheet_page==P_SET_HISTORY&&!(ni_seen&bit));ni_seen|=bit;
    int old=pref.nav_autonomy,od=pref.nav_auto_dest,ot=pref.nav_auto_traffic,ou=pref.nav_auto_usual;
    key_handle(K_RIGHT);
    if(id==NI_SET_MODE)assert(pref.nav_autonomy==(old+1)%3);
    if(id==NI_SET_DEST)assert(pref.nav_auto_dest!=od);
    if(id==NI_SET_TRAFFIC)assert(pref.nav_auto_traffic!=ot);
    if(id==NI_SET_USUAL)assert(pref.nav_auto_usual!=ou);
    pref.nav_autonomy=old;pref.nav_auto_dest=od;pref.nav_auto_traffic=ot;pref.nav_auto_usual=ou;
   }else if(id==DATE_OFFSET_ROW){
    assert(sheet_page==P_SET_SYSTEM&&row==6&&!date_seen);
    date_seen=1;
    int old=pref.date_offset_days;
    pref.date_offset_days=0;

    key_handle(K_ENTER);
    assert(pref.date_offset_days==CLIO_DATE_ROLLOVER_DAYS);

    key_handle(K_RIGHT);
    assert(pref.date_offset_days==CLIO_DATE_ROLLOVER_DAYS+1);

    key_handle(K_LEFT);
    assert(pref.date_offset_days==CLIO_DATE_ROLLOVER_DAYS);

    key_handle(K_ENTER);
    assert(pref.date_offset_days==0);

    key_handle(K_LEFT);
    assert(pref.date_offset_days==-1);

    key_handle(K_RIGHT);
    assert(pref.date_offset_days==0);

    pref.date_offset_days=old;
    clock_next_ms=0;
    clock_valid=0;
    solar_cache.valid=0;
   }else if(id==LG_OPEN){
    key_handle(K_ENTER);assert(sheet_page==P_GUIDANCE&&menu_count(P_GUIDANCE)==5);
    for(int k=0;k<5;k++){
     assert(sheet_focus==k);struct Prefs before=pref;
     key_handle(K_RIGHT);assert(memcmp(&before,&pref,sizeof(pref)));
     key_handle(K_LEFT);assert(!memcmp(&before,&pref,sizeof(pref)));
     if(k==1){assert(settings_row(P_GUIDANCE,k)==23);seen|=1u<<23;}
     if(k<4)key_handle(K_DOWN);
    }
    key_handle(K_BACK);assert(sheet_page==P_SET_NAV&&sheet_focus==row);
   }else if(id==MAP_OPEN){
    key_handle(K_RIGHT);assert(sheet_page==P_SET_HUD&&appearance.map.mode==MP_ORIGINAL);
    key_handle(K_LEFT);assert(appearance.map.mode==MP_MATCH);
    struct Appearance previous=appearance;
    key_handle(K_ENTER);assert(sheet_page==P_SET_MAP&&sheet_focus==0);
    key_handle(K_LEFT);assert(appearance_draft.map.mode==MP_CUSTOM);
    key_handle(K_DOWN);int m=appearance_edit_mode;key_handle(K_ENTER);assert(appearance_edit_mode!=m);
    key_handle(K_BACK);assert(sheet_page==P_SET_HUD&&sheet_focus==row&&ap_equal(&appearance,&previous));
   }else if(id==GLASS_LEVEL){
    assert(sheet_page==P_SET_HUD&&*settings_lr_hint(id));
    pref.glass=0;
    key_handle(K_LEFT);assert(pref.glass==3);
    key_handle(K_RIGHT);assert(pref.glass==0);
    key_handle(K_ENTER);assert(pref.glass==1);
    save_prefs();pref.glass=0;load_prefs();assert(pref.glass==1);
    key_handle(K_RIGHT);assert(pref.glass==2);
    char invalid[]="glass=9";parse_pref_line(invalid);assert(!pref.glass);
   }else if(id==AP_SAVED_THEMES){
    key_handle(K_ENTER);assert(sheet_page==P_SET_THEMES&&sheet_focus==0);
    key_handle(K_BACK);assert(sheet_page==P_SET_HUD&&sheet_focus==row);
   }else{
    assert(id>=0&&id<SETTING_COUNT&&!(seen&(1ULL<<id)));seen|=1ULL<<id;
   }
   if(row+1<menu_count(sheet_page))key_handle(K_DOWN);
  }
  key_handle(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==g+bt_off);
 }
 assert(seen==((1ULL<<SETTING_COUNT)-1)&&calibration_seen==15&&ni_seen==15&&date_seen==1);
 choose(3+bt_off);assert(menu_count(P_SET_HISTORY)==8);choose(7);assert(sheet_page==P_CONFIRM&&confirm_kind==2&&sheet_focus==1);
 key_handle(K_ENTER);assert(sheet_page==P_SET_HISTORY&&sheet_focus==7);
 key_handle(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==3+bt_off);
 choose(4+bt_off);choose(0);assert(sheet_page==P_LANG&&!language_keyboard);
 key_handle(K_UP);assert(sheet_focus==UI_LANGUAGE_COUNT-1);
 key_handle(K_DOWN);assert(sheet_focus==0);
 key_handle(K_ESC);assert(sheet_page==P_LANG);
 key_handle(K_BACK);assert(sheet_page==P_SET_SYSTEM&&sheet_focus==0);
 key_handle(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==4+bt_off);
 key_handle(K_MAP);assert(sheet_page==P_CLOSED&&screen==SCR_MAP);
}
static void settings_controls(void){
 reset();load_font();gps.mph10=0;
 struct Prefs old=pref;
 struct HudBox root=menu_box_at_top(P_SETTINGS,40);
 assert(root.h==38+menu_count(P_SETTINGS)*(settings_has_bt()?18:22));
 for(int p=P_SET_DISPLAY;p<=P_GUIDANCE;p++)for(int i=0;i<menu_count(p);i++){
  int row=settings_row(p,i);
  assert(row>=0);
  assert(settings_ok_action(row)!=SET_OK_NONE||row==DISPLAY_DAY_BRIGHT||row==DISPLAY_NIGHT_BRIGHT);
 }
 pref.theme=THEME_DAY;menu_open_setting(1,hud_now_ms());key_handle(K_ENTER);assert(pref.theme==THEME_NIGHT);
 pref.units=0;menu_open_setting(2,hud_now_ms());key_handle(K_ENTER);assert(pref.units==1);
 pref.cameras=0;menu_open_setting(4,hud_now_ms());key_handle(K_ENTER);assert(pref.cameras==1);
 pref.debug=0;menu_open_setting(6,hud_now_ms());key_handle(K_ENTER);assert(pref.debug==1);key_handle(K_ENTER);assert(!pref.debug);
 pref.top_swap=0;menu_open_setting(10,hud_now_ms());key_handle(K_ENTER);assert(pref.top_swap==1);
 pref.bottom_swap=0;menu_open_setting(11,hud_now_ms());key_handle(K_ENTER);assert(pref.bottom_swap==1);
 pref.sleep_timeout=15;menu_open_setting(25,hud_now_ms());key_handle(K_ENTER);assert(pref.sleep_timeout==60);
 pref.date_offset_days=0;menu_open_setting(DATE_OFFSET_ROW,hud_now_ms());
 key_handle(K_ENTER);assert(pref.date_offset_days==CLIO_DATE_ROLLOVER_DAYS);
 char value[96];assert(streq(date_offset_value(value),"+1024 weeks"));
 key_handle(K_ENTER);assert(!pref.date_offset_days);
 pref.auto_solar=1;menu_open_setting(8,hud_now_ms());
 key_handle(K_ENTER);assert(pref.auto_solar==1);
 pref.auto_solar=0;
 theme_time_part=0;key_handle(K_ENTER);assert(theme_time_part==1);
 pref=old;clock_next_ms=0;clock_valid=0;solar_cache.valid=0;refresh_theme();
 key_handle(K_MAP);
}

static void appearance_editor(void){
 reset();load_font();gps.mph10=0;pref.theme=THEME_DAY;
 ap_reset(&appearance);ap_reset(&appearance_custom);apply_palette(0);
 menu_open(P_SET_HUD,0,hud_now_ms());
 key_handle(K_RIGHT);
 assert(appearance_preset_index()==AP_CLIO_ORANGE);
 key_handle(K_DOWN);key_handle(K_LEFT);
 assert(ap_mode_id(&appearance,1)==AP_LAGUNA&&ap_mode_id(&appearance,0)==AP_CLIO_ORANGE);
 save_prefs();ap_reset(&appearance);load_prefs();
 apply_palette(1);assert(C_WHITE==ap_palette(AP_LAGUNA,1)[AP_TEXT]);
 apply_palette(0);assert(C_WHITE==ap_palette(AP_CLIO_ORANGE,0)[AP_TEXT]);
 key_handle(K_RIGHT);key_handle(K_UP);
 assert(!ap_active(&appearance,1));
 choose(4);
 assert(sheet_page==P_SET_COLOURS&&appearance_edit_mode==0);
 key_handle(K_RIGHT); /* Night draft previews without changing the live Day mode. */
 assert(appearance_edit_mode==1&&theme_resolved==0);
 key_handle(K_DOWN);key_handle(K_DOWN);key_handle(K_RIGHT);
 assert(!ap_equal(&appearance_draft,&appearance));
 key_handle(K_BACK);
 assert(sheet_page==P_SET_HUD&&appearance_preset_index()==AP_CLIO_ORANGE);
 choose(4);
 key_handle(K_DOWN);key_handle(K_DOWN);key_handle(K_LEFT);
 assert(!ap_equal(&appearance_draft,&appearance));
 key_handle(K_UP);key_handle(K_UP);key_handle(K_UP);
 key_handle(K_ENTER); /* Keep colours */
 assert(sheet_page==P_SET_HUD&&appearance_preset_index()==AP_CUSTOM&&appearance_custom.enabled);
 struct Appearance saved=appearance_custom;
 choose(0);
 assert(appearance_preset_index()==AP_FACTORY);
 save_prefs();load_prefs();
 assert(appearance_preset_index()==AP_FACTORY&&ap_equal(&appearance_custom,&saved));
 key_handle(K_LEFT);
 assert(appearance_preset_index()==AP_CUSTOM&&ap_equal(&appearance,&saved));
 choose(4);
 gps.mph10=60;key_handle(K_DOWN);key_handle(K_DOWN);
 struct Appearance draft=appearance_draft;
 key_handle(K_RIGHT);assert(ap_equal(&appearance_draft,&draft));
 gps.mph10=0;key_handle(K_MAP);
 assert(sheet_page==P_CLOSED&&ap_equal(&appearance,&saved));

 /* Saved slots remain independent across save/load and preset switching. */
 ap_library_reset(&appearance_library);appearance_slot=0;
 assert(settings_row(P_SET_HUD,4)==AP_EDIT_COLOURS&&settings_row(P_SET_HUD,5)==MAP_OPEN&&settings_row(P_SET_HUD,6)==AP_SAVED_THEMES);
 menu_open(P_SET_HUD,0,hud_now_ms());choose(6);
 assert(sheet_page==P_SET_THEMES);choose(1);
 assert(appearance_library.slot[0].enabled&&ap_equal(&appearance_library.slot[0],&saved));
 key_handle(K_BACK);choose(0); /* cycles to the factory palette */
 key_handle(K_RIGHT); /* Clio Orange */
 choose(6);key_handle(K_RIGHT);choose(1);
 assert(appearance_library.slot[1].enabled);
 save_prefs();load_prefs();assert(appearance_library.slot[0].enabled&&appearance_library.slot[1].enabled);
 key_handle(K_BACK);choose(6);choose(2);
 assert(ap_equal(&appearance,&saved));
 choose(3);assert(sheet_page==P_CONFIRM&&confirm_kind==8);key_handle(K_ENTER);
 assert(appearance_library.slot[0].enabled); /* default No */
 choose(3);key_handle(K_LEFT);key_handle(K_ENTER);
 assert(!appearance_library.slot[0].enabled&&appearance_library.slot[1].enabled);
 key_handle(K_MAP);
 menu_open(P_SET_HUD,5,hud_now_ms());key_handle(K_ENTER);
 key_handle(K_LEFT);assert(appearance_draft.map.saved);
 sheet_focus=6;struct Appearance map_draft=appearance_draft;
 key_handle(K_RIGHT);key_handle(K_LEFT);assert(ap_equal(&map_draft,&appearance_draft));
 choose(7);
 assert(sheet_page==P_SET_HUD&&appearance.map.mode==MP_CUSTOM);
 struct Appearance custom_map=appearance;
 save_prefs();ap_reset(&appearance);load_prefs();assert(ap_equal(&custom_map,&appearance));
 apply_palette(1);assert(C_MAP_BG==appearance.map.color[1][MP_LAND]);
 key_handle(K_MAP);
 /* Low-contrast stored choices remain valid and render a plain selection fill. */
 appearance.color[0][AP_FOCUS]=appearance.color[0][AP_MENU];
 appearance.color[0][AP_FOCUS_TEXT]=appearance.color[0][AP_TEXT];
 assert(ap_valid(&appearance));
 apply_palette(0);
 assert(C_ACTIVE==appearance.color[0][AP_FOCUS]);
 assert(C_ACTIVE_TEXT==appearance.color[0][AP_FOCUS_TEXT]);
 /* The old two-pixel inset mark occupied x+3/x+4 at the centre of a row.
  * Both pixels must now match the surrounding fill in the two render paths. */
 fill(0,0,W,H,C_BG);ui_choice(12,60,80,24,1);
 assert(fb[72*W+15]==fb[72*W+24]&&fb[72*W+16]==fb[72*W+24]);
 fill(0,0,W,H,C_BG);menu_tile(12,60,80,24,1,256);
 assert(fb[72*W+15]==fb[72*W+24]&&fb[72*W+16]==fb[72*W+24]);
 /* A retired v5.3.2 preset in prefs.ini falls back cleanly to Factory default
  * and persists the migrated preference, while custom edits stay intact. */
 {
  FILE *pf=fopen(PREF_PATH,"wb");assert(pf);
  fputs("version=10\nnavschema=1\nappearance=010178563412DEEFDFF766096A32DAA666098C020902935CE4004609FFEF3CBF8B12FFFF3B67DD9F765D\n",pf);
  fclose(pf);
  load_prefs();
  assert(!appearance.enabled&&ap_match_preset(&appearance)==AP_FACTORY&&appearance.revision==0x12345678u);
  assert(!pref_appearance_migrated||!appearance.enabled);
  /* Reloading the migrated prefs.ini is now a clean no-op. */
  load_prefs();
  assert(!pref_appearance_migrated&&!appearance.enabled&&appearance.revision==0x12345678u);
 }
 ap_reset(&appearance);ap_reset(&appearance_custom);apply_palette(0);
 s_unlink(PREF_PATH);
}
static void appearance_preview_line(void){
 load_font();
 for(int preset=AP_FACTORY;preset<=AP_CUSTOM;preset++){
  ap_preset(&appearance,preset==AP_CUSTOM?AP_LAGUNA:preset);
  if(preset==AP_CUSTOM){
   appearance.color[0][AP_LINE]=AP_RGB(120,45,0);
   assert(ap_valid(&appearance)&&ap_mode_id(&appearance,0)==AP_CUSTOM);
  }
  for(int night=0;night<2;night++){
   reset();gps.mph10=0;apply_palette(night);
   menu_open(P_SET_HUD,4,hud_now_ms());menu_settle(hud_now_ms());
   for(int visit=0;visit<2;visit++){
    key_handle(K_ENTER);
    assert(sheet_page==P_SET_COLOURS&&appearance_edit_mode==night);
    u16 expected=appearance_preview_colours(&appearance_draft,night)[AP_LINE];
    const u32 frames[]={200,220,320};
    for(unsigned i=0;i<sizeof(frames)/sizeof(frames[0]);i++){
     hud_capture_ms=menu_at+frames[i];
     fill(0,0,W,H,C_BG);
     hud_glass_frame_begin();menu_draw(hud_capture_ms);hud_glass_frame_end();
     struct HudBox b=menu_pose(hud_capture_ms);
     /* Sample the centre of the Trip underline after the content fade. */
     int x=b.x+92+(b.w-106)/6,y=b.y+b.h-15-SETTINGS_FOOTER_SHIFT;
     if(frames[i]>=220)assert(fb[y*W+x]==expected);
    }
    key_handle(K_BACK);
    assert(sheet_page==P_SET_HUD);
    menu_settle(hud_now_ms());
   }
  }
 }
 ap_reset(&appearance);apply_palette(0);
}
static void input_wrap(void){
 reset();menu_close(hud_now_ms());key_handle(K_MENU);key_handle(K_UP);assert(sheet_focus==menu_count(P_SETTINGS)-1);
 key_handle(K_DOWN);assert(sheet_focus==0);
 coordinates.step=COORD_REVIEW;menu_open(P_REVIEW,0,hud_now_ms());
 key_handle(K_UP);assert(sheet_focus==3);key_handle(K_DOWN);assert(sheet_focus==0);
 for(int lang=0;lang<UI_LANGUAGE_COUNT;lang++){
  pref_keyboard_language=lang;keyboard_open_fave_name(100,200);menu_open(P_NAME,0,hud_now_ms());
  pk_focus=PK_LANGUAGE;key_handle(K_UP);assert(pk_key_row(pk_focus)==pk_grid_rows()-1&&pk_focus<PK_LANGUAGE);
  key_handle(K_DOWN);assert(pk_focus==PK_LANGUAGE);
  key_handle(K_LEFT);assert(pk_focus==PK_SAVE);key_handle(K_RIGHT);assert(pk_focus==PK_LANGUAGE);
  key_handle(K_ENTER);assert(sheet_page==P_LANG&&language_keyboard);
  key_handle(K_UP);assert(kbd_pick==wrap_focus(lang,-1,UI_LANGUAGE_COUNT));
  key_handle(K_DOWN);assert(kbd_pick==lang);
  key_handle(K_ESC);assert(sheet_page==P_LANG);key_handle(K_BACK);assert(sheet_page==P_NAME);
 }
 pref_keyboard_language=-1;
}
int main(void){input_wrap();tabs();saved_places();nearby_pois_workflow();itinerary();manual_preview_rollback();long_itinerary();itinerary_connector_bounds();bluetooth();clock_fold();gps_panel();bounds();confirmation_typography();settings_categories();settings_controls();appearance_editor();appearance_preview_line();puts("Menu sheets: three source tabs/remembered selections, nearby POIs, compact scrolling places, naming/real coordinates, reviewed stops, ten-target persistence and unsupported-format rejection, reorder/remove/cancel, connector bounds, pinned pairing, address-stable phone actions, GPS panel accuracy/heading/toggle, theme/HUD bounds and appearance preview colours passed.");}
