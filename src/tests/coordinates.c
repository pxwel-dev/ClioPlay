/* Real remote keys through decimal entry, naming, review and persisted trips. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#include "fixtures/itinerary-drawer.h"
#ifdef CLIO_CONSOLE_TEST
#include "fixtures/console-input.h"
#endif
static void baseline(void){
 rp_close();trip_discard_draft();recenter_map();
 coordinates_active=0;memzero(&coordinates,sizeof(coordinates));memzero(&trip,sizeof(trip));
 nrecents=nfaves=0;trip_need_route=trip_route_defer=0;gps.fix=0;screen=SCR_MAP;
 modal=MOD_NONE;
 phone_dest.valid=0;hw_bluetooth_enabled=1;pref.language=0;pref_keyboard_language=-1;kbd_picker=0;kbd_action=KBD_NAME_FAVE;
 hud_capture_clock=1;hud_capture_ms=10000;route_status=hud_observed_route=R_IDLE;
 hud_navigation.kind=hud_source.kind=hud_audio.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();menu_reset(hud_now_ms());s_unlink(RECENT_PATH);s_unlink(FAVES_PATH);s_unlink(TRIP_PATH);
}
static void digits(const char*s){
 while(*s){char c=*s++;assert(screen==SCR_COORDINATES&&coordinates.step!=COORD_REVIEW);
  coordinates.focus=c=='-'?COORD_SIGN:c=='.'?COORD_DOT:c=='0'?COORD_ZERO:c-'1';key_handle(K_ENTER);
 }
}
static void next(void){coordinates.focus=COORD_NEXT;key_handle(K_ENTER);}
static void name(const char*s){assert(screen==SCR_KEY&&kbd_action==KBD_NAME_COORDINATES);while(*s){int cp=utf8_code(&s);keyboard_type(cp);}pk_focus=PK_SAVE;key_handle(K_ENTER);assert(screen==SCR_COORDINATES&&coordinates.step==COORD_REVIEW);}
static void location(const char*lat,const char*lon,const char*title){digits(lat);key_handle(K_SR);assert(coordinates.step==COORD_LON);digits(lon);key_handle(K_SR);assert(coordinates.step==COORD_LAT);next();
 assert(screen==SCR_KEY);name(title);}
static void source(int action){
 rp_close();source_action=flow_action=action;menu_open(P_SOURCE,0,hud_now_ms());
 key_handle(K_DOWN);key_handle(K_DOWN);key_handle(K_DOWN);key_handle(K_ENTER);
 assert(coordinates_active&&coordinates.action==action&&sheet_page==P_COORD);
}
static void parser(void){
 const struct{const char*s;int limit,valid;s32 value;} rows[]={
  {"0",90,1,0},{"-0.0",90,1,0},{"+90.0000000",90,1,9000000},{"-90",90,1,-9000000},
  {"180",180,1,18000000},{"-180.00000",180,1,-18000000},{"54.97548",90,1,5497548},
  {"-1.640505",180,1,-164051},{"1.2345649",90,1,123456},{"1.2345650",90,1,123457},
  {"89.9999999",90,1,9000000},{"-179.9999999",180,1,-18000000},
  {"",90,0,0},{"-",90,0,0},{".",90,0,0},{"1.",90,0,0},{".5",90,0,0},{"90.000001",90,0,0},
  {"-180.0000001",180,0,0},{"91",90,0,0},{"181",180,0,0},{"999999999999999999",180,0,0},
  {"1.23456789",90,0,0},{"1,5",90,0,0},{"1e2",180,0,0},{"1.2.3",90,0,0},{"--1",90,0,0},
  {"12N",90,0,0},{"1 2",90,0,0},{" 1",90,0,0},{"NaN",90,0,0},{"inf",90,0,0},
 };
 for(unsigned i=0;i<sizeof(rows)/sizeof(rows[0]);i++){
  s32 v=777;assert(coordinate_parse(rows[i].s,rows[i].limit,&v)==rows[i].valid);
  if(rows[i].valid)assert(v==rows[i].value);else assert(v==777);
 }
 for(s32 v=-18000000;v<=18000000;v+=9973){char b[20];s32 back;coordinate_format(b,sizeof(b),v);assert(coordinate_parse(b,180,&back)&&back==v);}
}
static void entry_and_cancel(void){
 baseline();coordinates_open(DEST_PICK_NONE);menu_open(P_COORD,0,hud_now_ms());assert(screen==SCR_COORDINATES&&coordinates_active);
 key_handle(K_SR);assert(!coordinates.error&&coordinates.step==COORD_LON&&!nrecents);
 key_handle(K_SR);assert(coordinates.step==COORD_LAT);
 next();assert(coordinates.error&&coordinates.step==COORD_LAT);
 digits("90.000001");coordinates.focus=COORD_NEXT;key_handle(K_ENTER);assert(coordinates.error&&coordinates.step==COORD_LAT);
 while(coordinates.value[0][0])key_handle(K_ESC);
 assert(!coordinates.value[0][0]&&!coordinates.error);
 digits("54.97548");next();assert(coordinates.step==COORD_LON&&coordinates.error);digits("-1.64050");next();
 assert(screen==SCR_KEY);name("  東京 QUAY  ");
 assert(streq(coordinates.name,"東京 QUAY")&&!nrecents&&!trip.active);
 /* Editing from Review has Review as its previous page; cancel the edit. */
 sheet_focus=1;key_handle(K_ENTER);key_handle(K_ESC);key_handle(K_BACK);
 assert(sheet_page==P_REVIEW&&coordinates_active&&sheet_focus==1&&streq(coordinates.value[0],"54.97548"));
 sheet_focus=1;key_handle(K_ENTER);assert(coordinates.step==COORD_LAT);
 assert(streq(coordinates.value[0],"54.97548")&&streq(coordinates.value[1],"-1.64050"));
 key_handle(K_SR);assert(coordinates.step==COORD_LON);
 next();assert(streq(kbd_text,"東京 QUAY"));
 key_handle(K_BACK);assert(coordinates.step==COORD_LON&&screen==SCR_COORDINATES);
 key_handle(K_BACK);assert(sheet_page==P_REVIEW&&coordinates_active&&streq(coordinates.name,"東京 QUAY"));
 int depth=sheet_depth;sheet_focus=1;key_handle(K_ENTER);
 key_handle(K_ESC);digits("9");next();assert(sheet_page==P_NAME);name("");
 assert(sheet_page==P_REVIEW&&sheet_depth==depth&&coordinates.lat==5497549);
 key_handle(K_BACK);assert(sheet_page==P_NAME);key_handle(K_BACK);assert(sheet_page==P_COORD);
 key_handle(K_BACK);assert(sheet_page==P_CLOSED&&!coordinates_active&&!trip.active&&!nrecents);
 key_handle(K_MENU);assert(screen==SCR_SET&&sheet_page==P_SETTINGS&&!coordinates_active);
 /* BACK leaves either axis, even if a populated draft would validate. */
 source(DEST_PICK_ADD_STOP);digits("12");key_handle(K_SR);digits("34");key_handle(K_BACK);
 assert(sheet_page==P_SOURCE&&sheet_focus==3&&!coordinates_active&&!trip.active&&!nrecents);
 key_handle(K_ENTER);assert(sheet_page==P_COORD&&!coordinates.value[0][0]&&!coordinates.value[1][0]);
 digits("12");key_handle(K_BACK);assert(sheet_page==P_SOURCE&&!coordinates_active);
 baseline();coordinates_open(DEST_PICK_NONE);menu_open(P_COORD,0,hud_now_ms());digits("12");key_handle(K_BACK);assert(sheet_page==P_CLOSED&&!coordinates_active);
 source(DEST_PICK_ADD_STOP);key_handle(K_BACK);assert(sheet_page==P_SOURCE&&sheet_focus==3&&!coordinates_active);
 key_handle(K_BACK);coordinates_open(DEST_PICK_NONE);digits("-");key_handle(K_ENTER); /* +/- toggles sign */
 assert(!coordinates.value[0][0]);coordinates.focus=COORD_DOT;key_handle(K_ENTER);assert(streq(coordinates.value[0],"0."));
 key_handle(K_ENTER);assert(streq(coordinates.value[0],"0."));key_handle(K_ESC);assert(streq(coordinates.value[0],"0"));
 key_handle(K_MENU);assert(!coordinates_active&&screen==SCR_SET&&sheet_page==P_SETTINGS&&!nrecents);
 coordinates_open(DEST_PICK_NONE);location("0","0","");key_handle(K_MAP);assert(screen==SCR_MAP&&!coordinates_active&&!nrecents);
 /* Unified Hub More -> Coordinates round-trip submits directly into Mode 2. */
 rp_close();menu_close(hud_now_ms());screen=SCR_MAP;gps.fix=1;gps.lat=5497000;gps.lon=-161000;
 key_handle(K_MAP);assert(rp_active&&rp_mode==RP_MODE_IDLE&&!rp_drawer_open);
 key_handle(K_LEFT);assert(rp_idle_focus==RP_IDLE_MORE);
 key_handle(K_ENTER);assert(rp_drawer_open&&rp_drawer==RP_DRAWER_MORE);
 key_handle(K_ENTER);assert(sheet_page==P_COORD&&coordinates_active&&rp_active);
 location("54.97548","-1.64050","HUB COORD");
 key_handle(K_ENTER);
 assert(sheet_page==P_CLOSED&&!coordinates_active&&rp_active&&rp_mode==RP_MODE_ROUTE&&trip.active&&streq(trip.target[0].name,"HUB COORD"));
 clear_trip();rp_close();
}
static void soft_keys(void){
 baseline();coordinates_open(DEST_PICK_NONE);digits("54.97548");key_handle(K_SR);
 assert(screen==SCR_COORDINATES&&coordinates.step==COORD_LON);
 digits("-1.64050");key_handle(K_ESC);assert(streq(coordinates.value[1],"-1.6405"));
 key_handle(K_SR);assert(screen==SCR_COORDINATES&&coordinates.step==COORD_LAT);
 key_handle(K_SR);assert(coordinates.step==COORD_LON);next();
 assert(screen==SCR_KEY&&streq(hud_page_title(),"Rename"));
 keyboard_type('A');key_handle(K_SR);assert(screen==SCR_KEY&&streq(kbd_text,"A "));
 keyboard_type('B');key_handle(K_ESC);assert(streq(kbd_text,"A "));
 pk_focus=PK_SAVE;key_handle(K_ENTER);assert(screen==SCR_COORDINATES&&coordinates.step==COORD_REVIEW&&streq(hud_page_title(),"Review"));
}
static void keypad_navigation(void){
 baseline();coordinates_open(DEST_PICK_NONE);assert(coordinates.focus==0);
 key_handle(K_RIGHT);key_handle(K_RIGHT);key_handle(K_RIGHT);assert(coordinates.focus==0);
 key_handle(K_LEFT);assert(coordinates.focus==2);key_handle(K_DOWN);assert(coordinates.focus==5);
 key_handle(K_DOWN);assert(coordinates.focus==8);key_handle(K_DOWN);assert(coordinates.focus==COORD_NEXT);
 key_handle(K_DOWN);assert(coordinates.focus==2);key_handle(K_UP);assert(coordinates.focus==COORD_NEXT);
 coordinates.focus=0;key_handle(K_ROTCW);assert(coordinates.focus==1);
 key_handle(K_ROTCCW);assert(coordinates.focus==0);key_handle(K_ROTCCW);assert(coordinates.focus==COORD_NEXT);
 /* All thirteen keys are reachable; the split column preserves row wrapping. */
 for(int i=COORD_NEXT;i>=0;i--){assert(coordinates.focus==i);key_handle(K_ROTCCW);}
 assert(coordinates.focus==COORD_NEXT);key_handle(K_RIGHT);assert(coordinates.focus==COORD_SIGN);
 key_handle(K_RIGHT);assert(coordinates.focus==COORD_DOT);key_handle(K_RIGHT);assert(coordinates.focus==COORD_ZERO);
 key_handle(K_RIGHT);assert(coordinates.focus==COORD_NEXT);key_handle(K_LEFT);assert(coordinates.focus==COORD_ZERO);
 key_handle(K_UP);assert(coordinates.focus==7);key_handle(K_DOWN);assert(coordinates.focus==COORD_ZERO);
 key_handle(K_LEFT);assert(coordinates.focus==COORD_DOT);key_handle(K_UP);assert(coordinates.focus==6);
 key_handle(K_DOWN);assert(coordinates.focus==COORD_SIGN);
 for(int cw=70;cw<=132;cw++){
  int x[COORD_KEY_COUNT],w[COORD_KEY_COUNT];
  for(int i=0;i<COORD_KEY_COUNT;i++){coordinate_key_bounds(i,cw,5,&x[i],&w[i]);assert(w[i]>0&&x[i]>=0&&x[i]+w[i]<=3*cw);}
  assert(x[COORD_SIGN]==0&&x[COORD_DOT]==w[COORD_SIGN]+5&&x[COORD_DOT]+w[COORD_DOT]==cw-5);
  assert(x[COORD_ZERO]==cw&&x[COORD_NEXT]==2*cw&&w[COORD_NEXT]==cw-5);
 }
 coordinates_open(DEST_PICK_NONE);phone_dest.valid=1;phone_dest.action='N';
 phone_dest.lat=5497000;phone_dest.lon=-164000;copystr(phone_dest.name,sizeof(phone_dest.name),"PHONE");
 screen=SCR_MAP;phone_destination_apply();assert(!coordinates_active&&trip.active&&!phone_dest.valid);
}
static void save_and_reuse(void){
 baseline();coordinates_open(DEST_PICK_NONE);menu_open(P_COORD,0,hud_now_ms());location("54.97548","-1.64050","QUAYSIDE");
 phone_dest.valid=1;phone_dest.action='N';phone_dest.lat=100;phone_dest.lon=100;copystr(phone_dest.name,sizeof(phone_dest.name),"Incoming phone point");
 phone_destination_apply();assert(!trip.active&&phone_dest.valid&&!nrecents);
 key_handle(K_ENTER);assert(itinerary_drawer_visible()&&!coordinates_active&&!trip.active&&trip_draft_valid&&!phone_dest.valid);
 assert(trip_draft.target[0].lat==5497548&&trip_draft.target[0].lon==-164050&&streq(trip_draft.target[0].name,"QUAYSIDE"));
 assert(!nrecents&&!trip_need_route&&rp_itinerary_edit&&rp_drawer_focus==0);
 assert(trip_start_pending&&!trip_manual_preview&&streq(trip_preview_status(),"Acquiring GPS"));
 key_handle(K_BACK);assert(sheet_page==P_CLOSED&&trip_start_pending&&trip_draft_valid);
 gps.fix=1;rp_service(hud_now_ms());
 assert(trip_start_calculating&&!trip_manual_preview&&trip_preview_replaced_route&&trip_need_route);
 /* Supply a completed leg to exercise the real confirmation and persistence. */
 route_status=R_READY;route_head=0;route_n=2;route_lat[0]=5498000;route_lon[0]=-164000;
 route_lat[1]=5497548;route_lon[1]=-164050;route_seg_arc[1]=ROUTE_NOARC;trip_need_route=0;
 rp_route_ready(hud_now_ms());
 assert(!rp_active&&!trip_start_pending&&!trip_draft_valid&&trip.active&&screen==SCR_MAP);
 struct SavedPlace stored[RECENT_MAX];assert(read_places(RECENT_PATH,stored,RECENT_MAX)==1&&stored[0].lat==5497548);
 add_fave(&recents[0]);assert(nfaves==1&&faves[0].lon==-164050&&streq(faves[0].name,"QUAYSIDE"));
 memzero(&trip,sizeof(trip));load_trip();assert(trip.active&&trip.count==1&&streq(trip.target[0].name,"QUAYSIDE"));
 gps.fix=0;
 /* Choose the real itinerary Add stop action, then Coordinates. */
 itinerary_footer(0);
 assert(sheet_page==P_SOURCE&&source_action==DEST_PICK_ADD_STOP);
 for(int i=0;i<3;i++)key_handle(K_DOWN);key_handle(K_ENTER);location("54.98000","-1.64000","");
 assert(nrecents==1&&trip.count==1);key_handle(K_ENTER);
 assert(itinerary_drawer_visible()&&trip.count==1&&trip_draft.count==2&&trip_draft.target[0].lat==5498000);
 assert(streq(trip_draft.target[0].name,"54.98000, -1.64000")&&streq(trip_draft.target[1].name,"QUAYSIDE")&&nrecents==2);
 /* Replace the final destination in the draft. */
 itinerary_open_row(1);key_handle(K_ENTER);itinerary_select_action(RPSUB_CHANGE_DEST);
 assert(sheet_page==P_SOURCE&&source_action==DEST_PICK_CHANGE_DEST);
 for(int i=0;i<3;i++)key_handle(K_DOWN);key_handle(K_ENTER);location("54.99000","-1.65000","GOSFORTH");key_handle(K_ENTER);
 assert(trip.count==1&&trip_draft.count==2&&trip_draft.target[0].lat==5498000&&trip_draft.target[1].lat==5499000);
 assert(streq(trip_draft.target[1].name,"GOSFORTH")&&nrecents==3);
 source(DEST_PICK_CHANGE_DEST);location("54.99000","-1.65000","RENAMED");key_handle(K_ENTER);
 assert(nrecents==3&&streq(recents[0].name,"RENAMED"));
 assert(read_places(RECENT_PATH,stored,RECENT_MAX)==3&&streq(stored[0].name,"RENAMED"));
}
static void check_coordinate_bars(struct HudBox box){
 static u16 empty_bars[32*W];
 int y=box.y+27,w=(box.w-38)/2;
 fill(0,0,W,H,C_BG);
 for(int i=0;i<2;i++)menu_tile(box.x+14+i*(w+10),y,w,32,i==coordinates.step,16);
 memcpy(empty_bars,fb+y*W,sizeof(empty_bars));
 fill(0,0,W,H,C_BG);
 coord_content(box,16);
 for(int i=0;i<2;i++){
  int x=box.x+14+i*(w+10),top=32,bottom=-1,left=w,right=-1;
  for(int row=0;row<32;row++)for(int col=0;col<w;col++){
   int at=row*W+x+col;
   if(fb[y*W+at]==empty_bars[at])continue;
   if(row<top)top=row;if(row>bottom)bottom=row;
   if(col<left)left=col;if(col>right)right=col;
  }
  assert(bottom>=top&&abs(top-(31-bottom))<=1);
  assert(top>=2&&bottom<=29);
  assert(right>=left&&abs(left-(w-1-right))<=1);
 }
}
static void failures_and_layout(void){
 baseline();set_destination("HOME",5499000,-165000);source(DEST_PICK_ADD_STOP);location("54.98","-1.64","STOP");
 int before=nrecents;trip.count=TRIP_MAX_TARGETS;key_handle(K_ENTER);
 assert(coordinates_active&&coordinates.step==COORD_REVIEW&&nrecents==before&&trip.count==TRIP_MAX_TARGETS);
 trip.count=0;trip.active=0;key_handle(K_ENTER);assert(coordinates_active&&nrecents==before);
 sheet_focus=3;key_handle(K_ENTER);assert(screen==SCR_MAP&&rp_active&&rp_mode==RP_MODE_IDLE&&!coordinates_active&&nrecents==before);
 source(DEST_PICK_CHANGE_DEST);location("0","0","");key_handle(K_ENTER);assert(coordinates_active&&nrecents==before);
 /* Sheets stay below persistent HUD, in either theme and every locale. */
 coordinates.value[0][0]=0;
 copystr(coordinates.value[1],sizeof(coordinates.value[1]),"-179.1234567");
 load_font();for(int night=0;night<2;night++)for(int language=0;language<UI_LANGUAGE_COUNT;language++){
  pref.language=language;apply_palette(night);car.tempok=1;car.temp=18;gps.hour=12;gps.min=35;
  for(int step=0;step<=COORD_REVIEW;step++){
   coordinates.step=step;menu_open(step==COORD_REVIEW?P_REVIEW:P_COORD,0,hud_now_ms());
   hud_prepare(5,hud_capture_ms,1);menu_prepare(hud_capture_ms);menu_settle(hud_capture_ms);
   assert(sheet_to_box.y>=hud_tween[HC_CLOCK].target.box.y+hud_tween[HC_CLOCK].target.box.h);
   if(step<COORD_REVIEW)check_coordinate_bars(sheet_to_box);
   else menu_contents(sheet_page,sheet_focus,sheet_to_box,16,hud_now_ms());
  }
 }
}
static void render_dispatch(void){
 baseline();coordinates_open(DEST_PICK_NONE);render_runtime_reset(hud_capture_ms);
 render_runtime_step(hud_capture_ms,1);assert(renderer.page==SCR_COORDINATES&&render_stats.maps==1);
 assert(sheet_page==P_COORD&&sheet_to_box.a==256);render_fb=&display_fb;
}
int main(void){parser();entry_and_cancel();soft_keys();keypad_navigation();save_and_reuse();failures_and_layout();render_dispatch();
 s_unlink(RECENT_PATH);s_unlink(FAVES_PATH);s_unlink(TRIP_PATH);
 puts("Coordinates: bounded decimal parsing, real remote entry, editable/cancelled drafts, Unicode/optional names, review, persisted recents/favourites, stops, replacement, phone arbitration and theme/language layouts passed.");return 0;}
