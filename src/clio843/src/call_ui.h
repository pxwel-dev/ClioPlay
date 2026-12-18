#include "calls.h"
static struct CallStatus handset;
static struct Contact contacts[20];
static int book_readonly;
static int contact_count,contact_index,call_show,call_auto,call_actions,call_row,call_hidden,call_compact;
static int call_active(void){return hw_bluetooth_enabled&&handset.state==CALL_ACTIVE;}
static int call_clock_pane(void){return hw_bluetooth_enabled&&(call_show||(!pref.gps_hud&&handset.state==CALL_ACTIVE));}
static int call_clock_compact(void){return call_active()&&((call_show&&call_compact)||(!call_show&&!pref.gps_hud));}
static u32 call_serial,call_guard,call_seconds,call_pending;
static void call_book_load(void){
 char data[2049];book_readonly=contact_count=contact_index=0;memzero(contacts,sizeof(contacts));
 int fd=s_open(CALL_BOOK,O_RDONLY_,0);if(fd<0){
#ifndef HOST_TEST
 book_readonly=fd!=-2;
#else
 book_readonly=errno!=ENOENT;
#endif
 return;}
 int n=s_read(fd,data,sizeof(data));s_close(fd);
 if(n<0||n>2048){book_readonly=1;return;}
 for(int a=0;a<n;){
  int end=a,bar=-1,valid=1;
  while(end<n&&data[end]!='\r'&&data[end]!='\n'){
   if((u8)data[end]<32)valid=0;
   if(data[end]=='|'){if(bar>=0)valid=0;bar=end;}
   end++;
  }
  data[end]=0;
  int previous=contact_count;
  if(contact_count<20&&valid&&bar>a&&end>bar+1&&end-bar<=56){
   data[bar]=0;
   if(call_number(data+a)&&bar-a>=5+(data[a]=='+')){
    copystr(contacts[contact_count].number,24,data+a);
    copystr(contacts[contact_count++].name,56,data+bar+1);
   }
  }
  if(a!=end&&previous==contact_count)book_readonly=1;
  a=end+1;
 }
}
#include "phonebook_ui.h"
static int messages_ready;
static int voice_settings_write(void){
 return call_write(VOICE_DSP ".new",VOICE_DSP,voice_settings,3);
}
static int phone_permissions(void){
 int ok=1;
 if(hw_bluetooth_enabled&&msg_peer[0]){
  if(!call_write(MSG_ENABLE ".new",MSG_ENABLE,msg_peer,18)){s_unlink(MSG_ENABLE);ok=0;}
 }else s_unlink(MSG_ENABLE);
 if(hw_bluetooth_enabled&&pref.calls&&voice_owner[0]){
  if(!voice_settings_write()||!call_write(VOICE_ENABLE ".new",VOICE_ENABLE,voice_owner,18)){s_unlink(VOICE_ENABLE);ok=0;}
 }else s_unlink(VOICE_ENABLE);
 return ok;
}
static void call_configure(void){
 call_show=call_auto=call_actions=call_row=call_hidden=call_compact=contact_count=0;
 call_recents=recent_index=recent_refresh=0;call_pending=0;memzero(&handset,sizeof(handset));call_serial++;
 s_unlink(CALL_REQUEST);
 if(hw_bluetooth_enabled)call_book_load();
 if(pref.calls&&hw_bluetooth_enabled){
  if(!call_write(CALL_ENABLE ".new",CALL_ENABLE,"1",1))pref.calls=0;
 }else s_unlink(CALL_ENABLE);
 phone_permissions();
 render_background_dirty=1;
}
static void call_update(struct CallStatus*s,u32 now){
 int state=s->state;
 if(state!=handset.state||s->token!=handset.token){
  if(state==CALL_IDLE&&call_recents)recent_refresh=1;
  call_row=call_actions=call_compact=0;call_guard=now;call_pending=0;
  if(state==CALL_RING&&handset.state!=CALL_RING&&!call_show){call_show=call_auto=1;call_hidden=0;}
  if(state<CALL_RING&&call_auto)call_show=call_auto=0;
 }
 u32 elapsed=state==CALL_ACTIVE?(now-s->since)/1000u:0;
 if(elapsed!=call_seconds||state!=handset.state||s->token!=handset.token||
    s->signal!=handset.signal||s->battery!=handset.battery||s->busy!=handset.busy||
    s->rca!=handset.rca||s->failed!=handset.failed||!streq(s->number,handset.number))call_serial++;
 handset=*s;call_seconds=elapsed;
}
static void call_poll(u32 now){
 if(!pref.calls||!hw_bluetooth_enabled)return;
 struct CallStatus s={0};
 if(!call_read(CALL_STATUS,&s,sizeof(s))||now-s.stamp>2200||s.state<0||s.state>CALL_MULTI)
  memzero(&s,sizeof(s));
 s.number[23]=0;call_update(&s,now);
}
static void call_time(char*b){
 b[0]=0;append_int(b,16,call_seconds/60);appendstr(b,16,":");
 if(call_seconds%60<10)appendstr(b,16,"0");
 append_int(b,16,call_seconds%60);
}
static const char*call_label(void){
 switch(handset.state){
 case CALL_CONNECT:return ui_tr("Connecting");
 case CALL_RELEASED:return ui_tr("Phone only");
 case CALL_FAILED:return ui_tr("Calls unavailable");
 case CALL_IDLE:return ui_tr(call_recents?"Recent calls":"Favourites");
 case CALL_RING:return ui_tr("Incoming call");
 case CALL_DIAL:return ui_tr("Calling");
 case CALL_ACTIVE:return ui_tr("In call");
 case CALL_MULTI:return ui_tr("Use phone");
 default:return ui_tr("Disconnected");
 }
}
