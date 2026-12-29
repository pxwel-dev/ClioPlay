/* State transitions, bounded composition, queue display time and menu clipping. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static struct HudCard*card(void){return &hud_tween[HC_STATUS].target;}
static void prepare(u32 now,int map){hud_capture_ms=now;screen=map?SCR_MAP:SCR_SET;hud_prepare(5,now,map);}
static int contains(const char*text){struct HudCard*c=card();return c->box.a&&(strstr(c->title,text)||strstr(c->detail,text)||strstr(c->connection,text)||strstr(c->feedback,text));}
static void baseline(void){
 hud_capture_clock=1;hud_capture_ms=10000;gps.fix=mapok=track_valid=1;gps.hour=12;gps.min=35;
 mh.minlat=mh.minlon=-90000000;mh.maxlat=mh.maxlon=90000000;
 trip.active=1;trip.paused=0;route_status=R_READY;hud_observed_route=R_READY;
 freecam=0;modal=MOD_NONE;car.tempok=0;pref.language=0;
 hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 audio_source_live=1;copystr(af.band,sizeof(af.band),"CD");btui.connected=1;
 hud_reset_animations();prepare(10000,1);
 assert(dash_journey()&&!card()->box.a);
}
int main(void){
 for(int row=0;row<4;row++){
  hud_status_reset();struct HudCard m={0};modal=MOD_NONE;
  if(row)m.kind=HUD_JOURNEY;
  if(row==1||row==2)copystr(m.feedback,sizeof(m.feedback),"Occupied");
  if(row==1)copystr(m.connection,sizeof(m.connection),"Connected");
  hud_queue_notice("Jo: A",HUD_INFO,"At six");hud_status_compose(&m,9000);
  if(row==1||row==2){
   assert(!m.flags&&hud_events[HUD_EVENT_ACTION].left==4200);
   m.connection[0]=m.feedback[0]=0;hud_status_compose(&m,9010);
   assert(m.flags&HUD_MSG_FEEDBACK&&streq(m.feedback+5,"At six"));
   hud_clear_messages();continue;
  }
  assert(m.flags&(HUD_MSG_TITLE<<row));
  if(!row)assert(streq(m.title,"Jo: A")&&streq(m.detail,"At six"));
  else assert(m.message_prefix==5&&streq((row==1?m.detail:row==2?m.connection:m.feedback)+5,"At six"));
  hud_clear_messages();assert(!hud_events[HUD_EVENT_ACTION].left);
 }
 hud_status_reset();
 baseline();gps.fix=0;set_volume(16);prepare(10100,1);
 assert(card()->kind==HUD_VOLUME&&!contains("Acquiring GPS"));
 u32 entered=hud_tween[HC_STATUS].position_at;
 prepare(10260,1);assert(hud_pose(&hud_tween[HC_STATUS],10260).a>0);
 assert(hud_tween[HC_STATUS].position_at==entered);
 prepare(14500,1);assert(!contains("Acquiring GPS"));
 prepare(20000,1);assert(!contains("Acquiring GPS")); /* no periodic spam */
 gps.fix=1;prepare(21000,0);assert(!contains("GPS active")); /* menu also observes recovery */
 assert(card()->box.y+card()->box.h<MENU_BODY_Y);

 baseline();mapok=0;gps.fix=0;route_status=R_UNREACHABLE;
 prepare(10100,1);assert(card()->kind==HUD_FAILURE&&!contains("Acquiring GPS"));
 assert(hud_events[HUD_EVENT_MAP].left==4200);
 prepare(14500,1);assert(!contains("Acquiring GPS"));
 assert(contains("Map data missing"));
 mapok=1;gps.fix=1;prepare(18900,1);assert(!hud_events[HUD_EVENT_MAP].left);
 assert(!contains("GPS active")); /* stale missing-map event is cancelled */
 trip.active=0;route_status=R_IDLE;prepare(20000,1);assert(!contains("No active route"));
 prepare(25000,1);assert(!contains("No active route"));
 prepare(30000,1);assert(!contains("No active route"));
 trip.active=1;route_status=R_CALC;prepare(30100,1);assert(!contains("No active route"));

 baseline();route_status=R_CALC;
 copystr(btui.title,sizeof(btui.title),"Night Drive");
 copystr(hud_connected_name,sizeof(hud_connected_name),"Demo phone");
 copystr(hud_bt_text,sizeof(hud_bt_text),"Reconnecting");
 hud_pulse_at(&hud_connection,HUD_CONNECTION,10000,4200);
 hud_pulse_at(&hud_bt_feedback,HUD_BT_FEEDBACK,10000,2500);
 set_volume(18);notice_fail("Stop not added");
 prepare(10100,1);assert(card()->flags&HUD_PROGRESS);
 assert(streq(card()->badge,"VOL 18")&&card()->box.h<=96);
 assert(!contains("Stop not added")); /* all three existing rows are in use */
 prepare(12000,1);assert(hud_events[HUD_EVENT_ACTION].left==4200);
 prepare(12600,1);assert(!contains("Stop not added")&&card()->box.h<=96);
 assert(bt_controls_available());assert(card()->flags&HUD_PROGRESS);
 prepare(12680,1);fill(0,0,W,H,0x1234);dash_sample_camera(12680,1);dashboard_paint(12680);
 route_status=R_IDLE;prepare(15000,0);assert(contains("Stop not added")&&card()->box.h<=96);
 fill(0,0,W,H,0x1234);hud_draw_guidance(15320);
 for(int i=(card()->box.y+card()->box.h+3)*W;i<W*H;i++)assert(fb[i]==0x1234);

 baseline();screen=SCR_SHEET;modal=MOD_INTELLIGENCE_NOTICE;
 notice_success("Favourite saved");notice_success("Stop moved");
 prepare(11000,0);prepare(18000,0);
 assert(hud_events[HUD_EVENT_ACTION].left==4200); /* dialog does not consume lifetime */
 modal=MOD_NONE;prepare(19000,0);assert(contains("Favourite saved"));
 prepare(23400,0);assert(contains("Stop moved"));
 prepare(27800,0);assert(!card()->box.a);
 /* Exit is animated and leaves the clock alone. */
 assert(hud_pose(&hud_tween[HC_STATUS],27960).a>0);
 assert(!hud_pose(&hud_tween[HC_STATUS],28120).a);

 baseline();mh.flags=1;prepare(10100,1);assert(contains("Test map"));
 prepare(14500,1);assert(!contains("Test map"));mh.flags=0;

 baseline();hud_capture_ms=0xfffffff0u;notice_success("Saved");prepare(0xfffffff0u,1);
 prepare(0x100u,1);assert(contains("Saved"));
 prepare(0x1200u,1);assert(!contains("Saved"));
 puts("Shared status notifications: transitions, deferred display, expiry, wraparound, menu bounds and busy BT/route composition passed.");
}
