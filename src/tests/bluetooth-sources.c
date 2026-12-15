/* Real Focus/daemon inputs: source aliases, metadata, controls and output gate. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#ifdef CLIO_CONSOLE_TEST
#include "fixtures/console-input.h"
#endif
#define BT_TOGGLE_KEY K_ESC
static void file(const char*p,const char*s){FILE*f=fopen(p,"w");assert(f);assert(fputs(s,f)>=0&&fclose(f)==0);}
static struct HudCard*prepare(void){hud_prepare(5,hud_capture_ms,screen==SCR_MAP);return &hud_tween[HC_STATUS].target;}
static void gate(int expected){char b[4]={0};long fd=s_open(BT_ACTIVE_PATH,O_RDONLY_,0);assert(fd>=0);assert(s_read((int)fd,b,3)==2);s_close((int)fd);assert(b[0]=='0'+expected);}
static void command(const char*expected){char b[64]={0};long fd=s_open(BT_CMD_PATH,O_RDONLY_,0);assert(fd>=0);assert(s_read((int)fd,b,sizeof(b)-1)>0);s_close((int)fd);assert(strstr(b,expected));}
static void baseline(void){
 hud_capture_clock=1;hud_capture_ms=10000;screen=SCR_MAP;modal=MOD_NONE;freecam=bt_control_mode=0;
 pref.debug=pref.language=0;trip.active=1;trip.paused=0;route_status=hud_observed_route=R_READY;
 gps.fix=mapok=track_valid=1;gps.hour=12;gps.min=35;car.tempok=0;
 mh.minlat=mh.minlon=-90000000;mh.maxlat=mh.maxlon=90000000;
 memzero(&af,sizeof(af));memzero(&audio_presented,sizeof(audio_presented));memzero(&btui,sizeof(btui));
 car.source[0]=car.volume[0]=0;audio_source_live=0;bt_active_written=-1;nbtdev=0;bt_hud_link=0;bt_hud_peer[0]=0;
 hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();bt_playback_request=-1;bt_transport_press.kind=0;
 file(BT_DEVLIST_PATH,"COUNT=0\n");
}
static void metadata(const char*title,int position){
 char b[512];snprintf(b,sizeof(b),"DEVICE=Demo phone\nCONNECTED=1\nPLAYING=1\nTITLE=%s\nARTIST=Demo artist\nALBUM=Demo album\nPOS=%d\nDUR=180\n",title,position);
 file(BT_STATUS_PATH,"BT STREAMING\n");file(BT_META_PATH,b);bt_poll_status();bt_source_service();
}
/* Regression: queued actions must not shift the playback strip or buttons,
 * even while their own row animates. Test the actual HUD layout used to draw. */
static void status_below_controls(void){
 baseline();bt_source_service();metadata("Notification test track",12);
 bt_control_mode=1;hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 struct HudCard*c=prepare();
 /* Ignore unrelated initial GPS/map state notices from this fixture. */
 memzero(hud_events,sizeof(hud_events));hud_event_visible=-1;
 hud_capture_ms+=400u;prepare();
 assert((c->flags&(HUD_KEYS|HUD_PLAYBACK))==(HUD_KEYS|HUD_PLAYBACK));
 assert(streq(c->detail,"Demo artist / Demo album"));
 int media_y=hud_status_row_top(hud_status_layout.to,HUD_STATUS_TRANSPORT);
 int base_h=c->box.h;
 notice_success(ui_tr("Stop added"));prepare();
 assert(streq(c->feedback,"Stop added")&&((c->ink>>6)&3)==HUD_SUCCESS);
 assert(streq(c->detail,"Demo artist / Demo album")&&c->box.h==base_h+14);
 for(u32 dt=0;dt<=320u;dt+=20u){
  int layout[HUD_STATUS_LAYOUT_COUNT],q=hud_ease(dt,320);
  for(int i=0;i<HUD_STATUS_LAYOUT_COUNT;i++)layout[i]=hud_status_offset(i,q);
  assert(hud_status_row_top(layout,HUD_STATUS_TRANSPORT)==media_y);
  assert(hud_status_row_top(layout,HUD_STATUS_FEEDBACK)>=media_y+17);
 }
 hud_capture_ms+=4201u;prepare();assert(!c->feedback[0]&&c->box.h==base_h);
 for(u32 dt=0;dt<=320u;dt+=20u){
  int layout[HUD_STATUS_LAYOUT_COUNT],q=hud_ease(dt,320);
  for(int i=0;i<HUD_STATUS_LAYOUT_COUNT;i++)layout[i]=hud_status_offset(i,q);
  assert(hud_status_row_top(layout,HUD_STATUS_TRANSPORT)==media_y);
 }
 /* Streams with unknown duration still have the same transport row. */
 btui.dur=0;notice_fail(ui_tr("Stop not added"));prepare();
 assert((c->flags&HUD_KEYS)&&!(c->flags&HUD_PLAYBACK));
 assert(streq(c->feedback,"Stop not added")&&((c->ink>>6)&3)==HUD_ERROR);
 assert(hud_status_row_top(hud_status_layout.to,HUD_STATUS_FEEDBACK)>=media_y+17);
 /* Multiple simultaneous notifications use lower rows; overflow must wait,
  * not occupy the empty media metadata row or consume the queued lifetime. */
 hud_status_reset();
 struct HudCard busy={0};busy.kind=HUD_MEDIA;busy.flags=HUD_KEYS;
 copystr(busy.feedback,sizeof(busy.feedback),"Feedback");
 copystr(busy.connection,sizeof(busy.connection),"Connection");
 hud_status_notice("Queued action",HUD_SUCCESS);
 hud_status_compose(&busy,100u);hud_status_compose(&busy,500u);
 assert(!busy.detail[0]&&hud_event_visible<0&&hud_events[HUD_EVENT_ACTION].left==4200u);
 busy.connection[0]=0;hud_status_compose(&busy,600u);
 assert(streq(busy.connection,"Queued action")&&!busy.detail[0]);
 assert(((busy.ink>>4)&3)==HUD_SUCCESS&&hud_event_visible==HUD_EVENT_ACTION);
 /* Non-BT cards keep their existing detail fallback. */
 hud_status_reset();busy.flags=0;busy.ink=0;busy.detail[0]=0;
 hud_status_notice("Non-media action",HUD_ERROR);hud_status_compose(&busy,700u);
 assert(streq(busy.detail,"Non-media action")&&((busy.ink>>2)&3)==HUD_ERROR);
 hud_status_reset();
}
static void active_call_status(void){
 baseline();hud_status_reset();hw_bluetooth_enabled=1;pref.calls=1;
 handset.state=CALL_ACTIVE;call_seconds=59;call_show=0;call_compact=0;pref.gps_hud=0;
 prepare();memzero(hud_events,sizeof(hud_events));hud_event_visible=-1;
 hud_capture_ms+=400;struct HudCard*c=prepare();
 /* On the driving map with no Weather/GPS widget, the active call lives as a
  * compacted strip underneath the clock, with no duplicate in status. */
 assert(gps_hud_mode()==GPS_HUD_COMPACT&&hud_tween[HC_CLOCK].target.flags==2&&hud_tween[HC_CLOCK].target.box.h==GPS_HUD_COMPACT_H);
 assert(c->kind==HUD_JOURNEY&&!(c->flags&HUD_CALL_LINE)&&c->box.h==27);
 /* Full Phone widget also suppresses any duplicate status call row. */
 call_show=1;call_compact=0;prepare();
 assert(gps_hud_mode()==GPS_HUD_FULL&&!(c->flags&HUD_CALL_LINE)&&c->box.h==27);
 /* Switching the clock pane to Weather shows the persistent call in status. */
 call_show=0;pref.gps_hud=1;pref.right_pane=0;prepare();
 assert(c->kind==HUD_JOURNEY&&(c->flags&HUD_CALL_LINE)&&c->box.h==27+HUD_CALL_HEIGHT);
 u32 at=hud_tween[HC_STATUS].content_at;
 call_seconds=60;hud_capture_ms+=1000;prepare();
 assert(hud_tween[HC_STATUS].content_at==at);
 bt_source_service();metadata("Live track",12);bt_control_mode=1;
 hud_connection.kind=hud_navigation.kind=hud_bt_feedback.kind=HUD_NONE;
 notice_success("Stop added");prepare();
 assert((c->flags&HUD_KEYS)&&(c->flags&HUD_CALL_LINE)&&strstr(c->detail,"ETA"));
 assert(streq(c->feedback,"Stop added"));
 assert(hud_status_layout.to[HUD_STATUS_TITLE]==5+HUD_CALL_HEIGHT);
 bt_control_mode=0;trip.active=0;route_status=hud_observed_route=R_IDLE;
 hud_capture_ms+=10000;prepare();memzero(hud_events,sizeof(hud_events));prepare();
 assert(c->kind==HUD_CALL&&c->box.h==27&&!c->detail[0]);
 /* Opening a menu folds the clock widget and keeps In call anchored in the status corner. */
 pref.gps_hud=0;call_show=0;
 for(int swap=0;swap<=1;swap++){
  pref.top_swap=swap;
  menu_open(P_SETTINGS,0,hud_capture_ms);
  hud_prepare(5,hud_capture_ms,1);menu_prepare(hud_capture_ms);
  hud_capture_ms+=400;hud_prepare(5,hud_capture_ms,1);menu_prepare(hud_capture_ms);
  struct HudBox b=hud_status_pose(hud_capture_ms);
  assert(c->kind==HUD_CALL&&(c->flags&HUD_CALL_LINE));
  assert(b.a==256&&b.y==8&&b.x==(swap?W-8-b.w:8));
  assert(sheet_to_box.y>=b.y+b.h+8);
  menu_close(hud_capture_ms);screen=SCR_MAP;
 }
 pref.top_swap=0;pref.gps_hud=0;call_show=0;call_compact=0;
 handset.state=CALL_IDLE;prepare();assert(!c->box.a&&gps_hud_mode()==GPS_HUD_OFF);
 hud_status_reset();
}
int main(void){
 active_call_status();status_below_controls();
 const struct {const char*source;int phone,selected,enabled;const char*tag;} cases[]={
  {"CD",0,1,1,"BT"},{"CD",1,1,1,"BT"},{"AUX",0,0,0,"AUX"},{"AUX",1,0,0,"AUX"},
  {"FM",1,0,0,"FM"},{"MW",1,0,0,"MW"},{"LW",1,0,0,"LW"},{"--",0,1,1,"BT"},{"--",1,1,1,"BT"},
 };
 for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
  baseline();btui.connected=cases[i].phone;set_band(cases[i].source);rebuild_source();bt_source_service();
  assert(bt_source_selected()==cases[i].selected);gate(cases[i].enabled);
  assert(bt_controls_available()==(cases[i].phone&&cases[i].enabled));
  struct HudCard*c=prepare();assert(c->kind==HUD_SOURCE&&streq(c->tag,cases[i].tag));
  assert(!c->title[0]&&!c->badge[0]);
 }
 /* A phone connection never turns wired AUX into a Bluetooth playback path. */
 baseline();set_band("AUX");rebuild_source();bt_source_service();
 u32 until=hud_source.until;hud_capture_ms+=500;metadata("Phone track",65);
 struct HudCard*c=prepare();assert(streq(c->tag,"AUX")&&!c->title[0]&&hud_source.until==until);gate(0);
 assert(!bt_controls_available()&&!hud_playback.valid);
 key_handle(BT_TOGGLE_KEY);prepare();assert(!bt_control_mode&&!(c->flags&HUD_KEYS));
 /* A live CD event enables native integration even before a volume value exists. */
 assert(!car.volume[0]);set_band("CD");rebuild_source();bt_source_service();prepare();
 assert(streq(c->tag,"BT")&&bt_controls_available());gate(1);
 /* Follow the physical top cards in both layouts on remote and console. */
 pref.top_swap=1;pref.gps_hud=0;
 key_handle(K_ESC);assert(pref.gps_hud&&!bt_control_mode);
 key_handle(K_SR);assert(pref.gps_hud&&bt_control_mode);
 key_handle(K_ESC);assert(!pref.gps_hud&&bt_control_mode);
 key_handle(K_SR);assert(!pref.gps_hud&&!bt_control_mode);
 pref.top_swap=0;
 /* BACK never toggles BT CTRL. */
 key_handle(K_BACK);prepare();assert(!bt_control_mode&&!(c->flags&HUD_KEYS));
 key_handle(BT_TOGGLE_KEY);prepare();assert(bt_control_mode&&(c->flags&HUD_KEYS)&&(c->flags&HUD_PLAYBACK));
 key_handle(K_BACK);prepare();assert(bt_control_mode&&(c->flags&HUD_KEYS));
 /* No readable source permits independent BT, without inventing a volume. */
 baseline();bt_source_service();prepare();
 assert(streq(c->tag,"BT")&&!c->title[0]&&!c->badge[0]&&!bt_controls_available());gate(1);
 metadata("Independent phone track",12);prepare();
 assert(streq(c->title,"Independent phone track")&&bt_controls_available()&&hud_playback.valid&&!c->badge[0]);gate(1);
 key_handle(BT_TOGGLE_KEY);prepare();assert(bt_control_mode&&(c->flags&HUD_KEYS)&&(c->flags&HUD_PLAYBACK));
 key_handle(K_LEFT);command(" PREV\n");assert(bt_transport_press.kind==BT_TRANSPORT_PREVIOUS);
 key_handle(K_RIGHT);command(" NEXT\n");assert(bt_transport_press.kind==BT_TRANSPORT_NEXT);
 key_handle(K_ENTER);command(" PAUSE\n");assert(bt_playback_request==0);
 key_handle(K_ENTER);command(" PLAY\n");assert(bt_playback_request==1);
 u32 sequence=bt_cmd_seq;key_handle(K_UP);key_handle(K_DOWN);assert(bt_cmd_seq==sequence&&!car.volume[0]);
 key_handle(BT_TOGGLE_KEY);prepare();assert(!bt_control_mode);
 /* A previous radio/volume record does not disable BT or leak stale labels. */
 baseline();copystr(af.band,sizeof(af.band),"FM");copystr(car.source,sizeof(car.source),"FM Old station");
 copystr(car.volume,sizeof(car.volume),"VOL 99");bt_source_service();prepare();
 assert(streq(c->tag,"BT")&&!c->title[0]&&!c->badge[0]);gate(1);
 metadata("Connected phone track",12);prepare();
 assert(streq(c->tag,"BT")&&streq(c->title,"Connected phone track")&&bt_controls_available()&&hud_playback.valid);gate(1);
 until=hud_source.until;
 for(int i=0;i<5;i++){hud_capture_ms+=100;process_audio_source("UNKNOWN");bt_source_service();prepare();assert(hud_source.until==until);gate(1);}
 key_handle(BT_TOGGLE_KEY);prepare();assert(bt_control_mode&&(c->flags&HUD_KEYS));
 /* Persistent BT CTRL steps aside on FM/menus and resumes automatically on return to BT driving. */
 set_band("CD");rebuild_source();bt_source_service();assert(bt_controls_available());gate(1);
 set_band("FM");rebuild_source();bt_source_service();prepare();
 assert(streq(c->tag,"FM")&&!bt_controls_available()&&bt_control_mode&&!(c->flags&HUD_KEYS));gate(0);
 /* Losing the radio feed returns to BT once, with menu metadata available and BT CTRL dormant in Settings. */
 process_audio_source("UNKNOWN");bt_source_service();screen=SCR_SET;metadata("Independent menu track",0);prepare();
 assert(streq(c->tag,"BT")&&streq(c->title,"Independent menu track")&&bt_controls_available()&&bt_control_mode&&!(c->flags&HUD_KEYS));gate(1);
 screen=SCR_MAP;prepare();
 assert(bt_control_mode&&(c->flags&HUD_KEYS));
 /* Menus observe the same AUX rule, including unknown phone metadata. */
 set_band("AUX");rebuild_source();bt_source_service();screen=SCR_SET;metadata("Menu track",0);prepare();
 assert(streq(c->tag,"AUX")&&!c->title[0]&&!(c->flags&HUD_KEYS));gate(0);
 file(BT_STATUS_PATH,"BT CONNECTED\n");
 file(BT_META_PATH,"CONNECTED=1\nPLAYING=0\nDEVICE=--\nTITLE=--\nARTIST=--\nALBUM=--\n");
 bt_poll_status();bt_source_service();prepare();assert(streq(c->tag,"AUX")&&!bt_controls_available());gate(0);
 s_unlink(BT_CMD_PATH);s_unlink(BT_ACTIVE_PATH);s_unlink(BT_STATUS_PATH);s_unlink(BT_META_PATH);s_unlink(BT_DEVLIST_PATH);
 puts("Bluetooth sources: CD and independent BT output, wired AUX, no-source controls/progress, transport commands, first-boot unknown volume, cached readings, live source transitions and menus passed.");
}
