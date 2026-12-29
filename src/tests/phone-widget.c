#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#include <sys/stat.h>
#define append_str appendstr
#include "../clio843/src/call_protocol.h"

static void reply(struct HandsFree*h,const char*str){
 while(*str)assert(hf_feed(h,str++,1,100));
}
static void protocol(void){
 struct HandsFree h={0};char dial[32];
 const char*responses[]={"+BRSF: 1024\rOK\r",
  "+CIND: (\"signal\",(0-5)),(\"callsetup\",(0-3)),(\"call\",(0,1)),(\"battchg\",(0-5)),(\"callheld\",(0-2))\rOK\r",
  "+CIND: 4,0,0,3,0\rOK\r","OK\r","ERROR\r"};
 for(int i=0;i<5;i++){
  assert(hf_next(&h,0,100,dial));assert(!hf_next(&h,0,100,dial));reply(&h,responses[i]);
 }
 assert(h.status.state==CALL_IDLE&&h.status.signal==4&&h.status.battery==3);
 struct CallRequest r={100,h.status.token,CALL_START,"123456\rATA"};
 assert(!hf_next(&h,&r,101,dial));
 strcpy(r.number,"+441234567");
 assert(!hf_next(&h,&r,2000,dial));
 assert(!strcmp(hf_next(&h,&r,101,dial),"ATD+441234567;\r"));
 reply(&h,"OK\r+CIEV: 2,2\r");assert(h.status.state==CALL_DIAL);
 reply(&h,"+CIEV: 2,0\rRING\r+CLIP: \"+441234567\",145\r");
 assert(h.status.state==CALL_RING&&!strcmp(h.status.number,r.number));
 r.action=CALL_ANSWER;assert(!hf_next(&h,&r,101,dial));
 r.token=h.status.token;assert(!strcmp(hf_next(&h,&r,101,dial),"ATA\r"));
 reply(&h,"OK\r+CIEV: 3,1\r+CIEV: 2,0\r");
 assert(h.status.state==CALL_ACTIVE);
 reply(&h,"+CIEV: 5,1\r");assert(h.status.state==CALL_MULTI);
 r.action=CALL_END;r.token=h.status.token;assert(!hf_next(&h,&r,101,dial));
 reply(&h,"+CIEV: 5,0\r");r.token=h.status.token;
 assert(!strcmp(hf_next(&h,&r,101,dial),"AT+CHUP\r"));
 reply(&h,"ERROR\r");assert(h.status.failed&&h.status.state==CALL_ACTIVE);
 reply(&h,"+CIEV: 3,0\r");assert(h.status.state==CALL_IDLE&&!h.status.number[0]);
}
static void layout(void){
 load_font();
 for(int side=0;side<2;side++)for(int night=0;night<2;night++){
  pref.map_right=side;apply_palette(night);
  struct HudBox b=dash_clock_box();b.y=DASH_BODY_Y;b.h=DASH_BODY_H;
  hw_bluetooth_enabled=btui.connected=pref.calls=1;
  for(int state=CALL_RING;state<=CALL_ACTIVE;state++){
   handset.state=state;fill(0,0,W,H,0);dash_card_phone(b,0,0);
   for(int y=0;y<H;y++)for(int x=0;x<W;x++)
    if(fb[y*W+x])assert(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h);
  }
 }
 handset.state=CALL_IDLE;pref.map_right=0;
}
static void sheet_geometry(void){
 hw_bluetooth_enabled=btui.connected=1;copystr(book_peer,18,"01:23:45:67:89:AB");
 copystr(btui.device_addr,18,book_peer);phone_choice_valid=1;
 for(int count=0;count<=20;count++){
  directory.count=recent_count=contact_count=count;
  for(int top=MENU_TOP;top<=menu_bottom(P_TELEPHONE)-MENU_MIN_BODY;top++){
   for(int p=P_TELEPHONE;p<=P_PHONE_ENTRY;p++){
    struct HudBox b=menu_box_at_top(p,top);
    int above=b.y-top,below=menu_bottom(p)-b.y-b.h;
    assert(above>=0&&below>=above&&below-above<=1&&b.x*2+b.w==W);
    int n=phone_menu_count(p);
    if(n){
     int height=b.h-phone_top(p,n,b.h)-7;
     assert(height>=phone_pitch(p)&&height%phone_pitch(p)==0&&height<=n*phone_pitch(p));
    }else assert(b.h==MENU_MIN_BODY);
   }
  }
 }
 directory_clear();contact_count=0;
}
static void directory_checks(void){
 hw_bluetooth_enabled=1;pref.calls=0;book_peer[0]=0;call_configure();
 assert(!contact_count);btui.connected=1;copystr(btui.device_addr,18,"01:23:45:67:89:AB");
 menu_open(P_SETTINGS,0,hud_now_ms());key_handle(K_DOWN);key_handle(K_ENTER);
 assert(sheet_page==P_TELEPHONE);
 assert(PHONE_VOICE==PHONE_CALLS+1&&PHONE_FAVOURITES==PHONE_OPTIONS-1);
 for(int row=0;row<PHONE_OPTIONS;row++)assert(phone_adjustable(P_TELEPHONE,row)==(row<=PHONE_SYNC));
 assert(!phone_adjustable(P_DIRECTORY,0));
 for(int row=PHONE_REFRESH;row<PHONE_OPTIONS;row++){
  unsigned request=directory_ctl.request;sheet_focus=row;key_handle(K_LEFT);key_handle(K_RIGHT);
  assert(sheet_page==P_TELEPHONE&&sheet_focus==row&&request==directory_ctl.request);
 }
 sheet_focus=PHONE_CALLS;key_handle(K_RIGHT);assert(pref.calls);
 sheet_focus=PHONE_VOICE;key_handle(K_LEFT);assert(streq(voice_owner,btui.device_addr));
 key_handle(K_RIGHT);assert(!voice_owner[0]);
 sheet_focus=PHONE_CALLS;key_handle(K_LEFT);assert(!pref.calls);
 sheet_focus=PHONE_MESSAGES;key_handle(K_LEFT);assert(streq(msg_peer,btui.device_addr));
 key_handle(K_RIGHT);assert(!msg_peer[0]);
 sheet_focus=PHONE_SYNC;key_handle(K_RIGHT);assert(directory_enabled());
 key_handle(K_LEFT);assert(!directory_enabled());
 for(int row=PHONE_ECHO;row<=PHONE_NOISE;row++){
  int old=voice_settings[row-PHONE_GAIN];sheet_focus=row;
  key_handle(K_LEFT);assert(voice_settings[row-PHONE_GAIN]!=old);
  key_handle(K_RIGHT);assert(voice_settings[row-PHONE_GAIN]==old);
 }
 assert(menu_count(P_PHONE)==nbtdev+1);
 menu_open(P_TELEPHONE,PHONE_CALLS,hud_now_ms());
 key_handle(K_RIGHT);assert(pref.calls&&sheet_page==P_TELEPHONE);
 key_handle(K_LEFT);assert(!pref.calls);
 key_handle(K_ENTER);assert(pref.calls);key_handle(K_ENTER);assert(!pref.calls);
 menu_open(P_TELEPHONE,0,hud_now_ms());
 sheet_focus=PHONE_GAIN;key_handle(K_LEFT);assert(voice_settings[0]==5);
 key_handle(K_RIGHT);assert(!voice_settings[0]);
 sheet_focus=PHONE_NOISE;key_handle(K_ENTER);assert(!voice_settings[2]);
 save_prefs();voice_settings[2]=1;load_prefs();assert(!voice_settings[2]);
 key_handle(K_ENTER);assert(voice_settings[2]);
 sheet_focus=PHONE_SYNC;key_handle(K_ENTER);
 assert(directory_enabled()&&directory_ctl.request&&!pref.calls);
 sheet_focus=PHONE_MESSAGES;phone_menu_key(K_ENTER,0,hud_now_ms());
 assert(streq(msg_peer,btui.device_addr));
 struct MsgStatus event={0};copystr(event.peer,18,msg_peer);event.ready=1;event.stamp=event.event=hud_now_ms()|1;
 assert(call_write(MSG_STATUS ".new",MSG_STATUS,&event,sizeof(event)));
 hud_status_reset();messages_poll(event.stamp);
 assert(messages_ready&&streq(hud_events[HUD_EVENT_ACTION].text,ui_tr("New message")));
 hud_status_reset();event.stamp=event.event+=10;
 copystr(event.sender,56,"Alex");copystr(event.text,96,"Hello there");
 assert(call_write(MSG_STATUS ".new",MSG_STATUS,&event,sizeof(event)));
 messages_poll(event.stamp);struct HudCard alert={0};hud_status_compose(&alert,event.stamp);
 assert(streq(alert.title,"Alex")&&streq(alert.detail,"Hello there"));
 phone_menu_key(K_ENTER,0,hud_now_ms());assert(!msg_peer[0]&&!hud_events[HUD_EVENT_ACTION].left);
 sheet_focus=PHONE_VOICE;pref.calls=1;phone_menu_key(K_ENTER,0,hud_now_ms());
 char owner[18];assert(call_read(VOICE_ENABLE,owner,18)&&streq(owner,btui.device_addr));
 phone_menu_key(K_ENTER,0,hud_now_ms());assert(!call_read(VOICE_ENABLE,owner,18));
 pref.calls=0;sheet_focus=PHONE_SYNC;
 save_prefs();book_peer[0]=0;load_prefs();assert(directory_enabled());
 u32 now=hud_now_ms();
 struct PbStatus s={0};copystr(s.peer,18,book_peer);s.stamp=now;s.request=directory_ctl.request;s.book_id=10;s.state=PB_READY;
 struct {u32 id;int count;struct Contact row[2];} data={10,2,{{"0123456","Alex"},{"0123457","Taylor"}}};
 assert(call_write(PB_BOOK ".new",PB_BOOK,&data,sizeof(data)));
 assert(call_write(PB_STATUS ".new",PB_STATUS,&s,sizeof(s)));
 directory_poll(now);assert(directory.count==2&&streq(phone_lookup("0123457"),"Taylor"));
 key_handle(K_DOWN);key_handle(K_DOWN);key_handle(K_DOWN);key_handle(K_ENTER);assert(sheet_page==P_DIRECTORY);
 key_handle(K_ENTER);assert(sheet_page==P_PHONE_ENTRY);key_handle(K_ENTER);
 assert(contact_count==1&&sheet_page==P_DIRECTORY);
 key_handle(K_DOWN);key_handle(K_ENTER);key_handle(K_ENTER);assert(contact_count==2);
 key_handle(K_BACK);key_handle(K_DOWN);key_handle(K_ENTER);
 assert(sheet_page==P_SPEED_DIAL);key_handle(K_RIGHT);assert(sheet_focus==1);
 call_book_load();assert(streq(contacts[0].name,"Taylor"));
 key_handle(K_ENTER);key_handle(K_ENTER);call_book_load();
 assert(contact_count==1&&streq(contacts[0].name,"Taylor"));
 key_handle(K_BACK);key_handle(K_UP);key_handle(K_UP);key_handle(K_ENTER);
 assert(sheet_page==P_CALL_LOG&&directory_ctl.recent);
 s.log_id=10;s.recent=directory_ctl.recent;
 assert(call_write(PB_LOG ".new",PB_LOG,&data,sizeof(data)));
 assert(call_write(PB_STATUS ".new",PB_STATUS,&s,sizeof(s)));
 directory_poll(now);assert(recent_count==2);key_handle(K_ENTER);assert(phone_choice_valid);
 btui.device_addr[0]='A';directory_poll(now);menu_sync(now);
 assert(!directory.count&&!recent_count&&!phone_choice_valid&&sheet_page!=P_PHONE_ENTRY);
 assert(streq(phone_lookup("0123456"),"0123456"));
 hw_bluetooth_enabled=0;pref.calls=1;call_configure();directory_request(0,now);
 assert(!contact_count&&!call_show&&!call_read(PB_CONTROL,&directory_ctl,sizeof(directory_ctl)));
 for(int p=P_TELEPHONE;p<=P_PHONE_ENTRY;p++){
  menu_open(p,0,now);assert(sheet_page==P_SETTINGS&&menu_count(p)==0);
 }
 s_unlink(CALL_BOOK);
}
int main(void){
 layout();protocol();mkdir(CLIO_HOST_ROOT "clio843",0700);
 const char book[]="+441234567|One\r\n1234;ATA|Bad\n567890|Two\n";
 assert(call_write(CALL_BOOK ".tmp",CALL_BOOK,book,sizeof(book)-1));
 hw_bluetooth_enabled=pref.calls=pref.gps_hud=1;screen=SCR_MAP;
 call_configure();assert(contact_count==2);
 pref.dash_card=DASH_CARD_PHONE;assert(dash_active_card()==DASH_CARD_PHONE);
 u32 now=hud_now_ms();
 struct CallStatus s={now,13,0,CALL_IDLE,3,4,0,0,{0}};
 call_update(&s,now-500);key_handle(K_DOWN);assert(contact_index==1);
 key_handle(K_ENTER);struct CallRequest r;
 assert(call_read(CALL_REQUEST,&r,sizeof(r))&&r.action==CALL_START&&streq(r.number,"567890"));
 s_unlink(CALL_REQUEST);key_handle(K_ENTER);assert(!call_read(CALL_REQUEST,&r,sizeof(r)));
 key_handle(K_UP);assert(contact_index==0);
 btui.connected=1;copystr(btui.device_addr,18,"11:22:33:44:55:66");copystr(book_peer,18,btui.device_addr);
 directory_ctl.request=1;directory_status.state=PB_READY;
 key_handle(K_SR);recent_service(now);assert(dash_active_card()==DASH_CARD_PHONE&&dash_recents_visible()&&directory_ctl.recent&&!dash_phone_count(1));
 struct {u32 id;int count;struct Contact row[2];} log={7,2,{{"4412345","Ana"},{"4454321","Jo"}}};
 struct PbStatus status={0};status.stamp=now;status.request=1;status.recent=directory_ctl.recent;
 status.state=PB_READY;status.log_id=7;copystr(status.peer,18,book_peer);
 assert(call_write(PB_LOG ".new",PB_LOG,&log,sizeof(log))&&call_write(PB_STATUS ".new",PB_STATUS,&status,sizeof(status)));
 directory_poll(now);assert(dash_phone_count(1)==2);
 key_handle(K_DOWN);assert(recent_index==1);
 u32 prior=directory_ctl.recent;
 key_handle(K_SR);recent_service(now+100);
 key_handle(K_ESC);recent_service(now+200);
 assert(directory_ctl.recent==prior&&dash_phone_count(1)==2&&recent_index==1);
 key_handle(K_ESC);assert(dash_active_card()==DASH_CARD_PHONE&&!dash_recents_visible()&&contact_index==0);
 key_handle(K_SR);assert(dash_recents_visible()&&recent_index==1);
 call_pending=0;call_guard=now-500;key_handle(K_ENTER);
 assert(call_read(CALL_REQUEST,&r,sizeof(r))&&r.action==CALL_START&&streq(r.number,"4454321"));s_unlink(CALL_REQUEST);
 key_handle(K_SR);assert(dash_active_card()==DASH_CARD_GPS);
 book_peer[0]=0;directory_clear();btui.connected=0;
 assert(dash_dock_count()==5);
 lw_apply(LW_COND_CLOUD,13,60,"Cloudy",now);forecast_panel_dirty=1;
 assert(dash_dock_count()==6);btui.connected=1;
 /* Incoming call exits Menu/Settings and idle Trips Preview directly to Dashboard. */
 menu_open(P_SETTINGS,0,now);assert(sheet_page==P_SETTINGS);
 s.state=CALL_RING;s.token++;call_update(&s,now-500);assert(call_show&&call_auto);
 assert(dash_call_interrupt(now)&&!sheet_page&&screen==SCR_MAP&&dash_active_card()==DASH_CARD_PHONE);
 key_handle(K_DOWN);key_handle(K_ENTER);assert(call_read(CALL_REQUEST,&r,sizeof(r))&&r.action==CALL_END);
 s.state=CALL_ACTIVE;s.token++;s.since=now-65000;call_update(&s,now-500);
 key_handle(K_BACK);assert(dash_expanded&&dash_phone_overlay());
 key_handle(K_BACK);assert(!dash_expanded&&dash_phone_overlay());
 key_handle(K_SR);assert(dash_call_minimized);
 key_handle(K_ENTER);assert(!dash_call_minimized);
 call_guard=now-500;key_handle(K_ENTER);key_handle(K_DOWN);key_handle(K_ENTER);
 assert(call_read(CALL_REQUEST,&r,sizeof(r))&&r.action==CALL_RELEASE);
 assert(call_show&&!call_actions&&handset.state==CALL_ACTIVE);
 s.state=CALL_IDLE;s.token++;call_update(&s,now-500);
 assert(handset.state==CALL_IDLE&&!call_pending);
 s.state=CALL_RING;s.token++;call_update(&s,now-500);
 assert(call_show&&handset.state==CALL_RING);
 pref.calls=0;call_configure();assert(!call_show&&contact_count==2);s_unlink(CALL_BOOK);sheet_geometry();directory_checks();
 return 0;
}
