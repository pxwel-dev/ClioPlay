/* Importance colours are theme-aware so Day confirmations stay legible. */
static u16 hud_status_colour(int level,u16 normal){
 switch(level){
 case HUD_SUCCESS:return theme_resolved?rgb(113,221,171):rgb(20,108,72);
 case HUD_WARNING:return C_WARN;
 case HUD_ERROR:return theme_resolved?rgb(255,113,129):rgb(190,42,50);
 default:return normal;
 }
}
/* Small, allocation-free queue for state changes and action confirmations.
 * A message's lifetime is spent on screen, not while waiting behind controls.
 * Map events coalesce to their latest state; actions retain order. */
enum {HUD_EVENT_MAP,HUD_EVENT_WEATHER,HUD_EVENT_ACTION,HUD_EVENT_COUNT=HUD_EVENT_ACTION+5};
struct HudEvent {char text[112],preview[96];int message;u32 order,left,changed,shown;int level;};
static struct HudEvent hud_events[HUD_EVENT_COUNT];
static u32 hud_event_order,hud_event_at,hud_event_displayed_order;
static int hud_event_visible=-1,hud_seen_map=-1;

static void hud_status_reset(void){
 memzero(hud_events,sizeof(hud_events));hud_event_order=hud_event_at=hud_event_displayed_order=0;
 hud_event_visible=-1;hud_seen_map=-1;
}
static void hud_event_set(int slot,const char*text,int level){
 struct HudEvent*e=&hud_events[slot];
 if(!text||!text[0]){e->left=0;return;}
 if(e->left&&streq(e->text,text))return;
 e->message=0;e->preview[0]=0;copystr(e->text,sizeof(e->text),text);e->level=level;
 e->left=4200;e->order=++hud_event_order;e->changed=hud_now_ms();e->shown=0;
}
static void hud_clear_messages(void){
 for(int i=HUD_EVENT_ACTION;i<HUD_EVENT_COUNT;i++)
  if(hud_events[i].message)memzero(&hud_events[i],sizeof(hud_events[i]));
}
static void hud_queue_notice(const char*text,int level,const char*preview){
 int slot=-1,oldest=HUD_EVENT_ACTION;
 for(int i=HUD_EVENT_ACTION;i<HUD_EVENT_COUNT;i++){
  if(!preview&&hud_events[i].left&&streq(hud_events[i].text,text))return;
  if(!hud_events[i].left&&slot<0)slot=i;
  if((s32)(hud_events[i].order-hud_events[oldest].order)<0)oldest=i;
 }
 /* A bounded burst drops the oldest action, never the map status. */
 if(slot<0)slot=oldest;
 struct HudEvent*e=hud_events+slot;
 if(preview)e->left=0;
 hud_event_set(slot,text,level);
 if(preview){e->message=1;copystr(e->preview,sizeof(e->preview),preview);}
}
static void hud_status_notice(const char*text,int level){
 hud_queue_notice(text,level,0);
}
static void hud_status_observe(int map){
 if(!map)return;
 int state=!mapok?1:((gps.fix||freecam||track_valid)&&!map_view_covered(view_lat(),view_lon())?2:(mh.flags&1?3:0));
 if(state!=hud_seen_map){
  hud_seen_map=state;
  hud_event_set(HUD_EVENT_MAP,state==1?ui_tr("Map data missing"):state==2?ui_tr("Outside map area"):state==3?ui_tr("Test map"):0,state==1?HUD_ERROR:state==2?HUD_WARNING:HUD_INFO);
 }
}
static void hud_status_compose(struct HudCard*c,u32 now){
 for(int i=0;i<HUD_EVENT_COUNT;i++){
  struct HudEvent*e=&hud_events[i];
  if(e->left&&((i==hud_event_visible&&e->order==hud_event_displayed_order)||e->shown==e->order)){
   e->shown=0;
   u32 elapsed=now-hud_event_at;e->left=elapsed>=e->left?0:e->left-elapsed;
   if(!e->left&&e->message)memzero(e,sizeof(*e));
  }
 }
 hud_event_at=now;hud_event_visible=-1;
 /* Action dialogs own the user's attention. Pending notifications wait. */
 if(modal!=MOD_NONE||((dash_notice_blocked()||
    (dash_expanded&&hw_bluetooth_enabled&&handset.state==CALL_ACTIVE))))return;
 /* Safety alerts occupy the same corner as track info. They can preempt
  * it without delaying or restarting the transport timer. */
 if(c->kind==HUD_SOURCE&&streq(c->tag,"BT")&&!c->feedback[0]&&!c->connection[0]&&!c->badge[0]){
  for(int i=0;i<HUD_EVENT_COUNT;i++)if(hud_events[i].left&&hud_events[i].level>=HUD_WARNING){
   memzero(c,sizeof(*c));break;
  }
 }
 /* Finish the current short confirmation before spending queued messages.
  * The dashboard has one corner for notifications. */
 if((c->feedback[0]||c->connection[0]||c->badge[0]||
    c->kind==HUD_SOURCE||c->kind==HUD_VOLUME||c->kind==HUD_BT_FEEDBACK||c->kind==HUD_CONNECTION||
    c->kind==HUD_FAILURE||c->kind==HUD_CONGESTION||c->kind==HUD_SLOWDOWN||c->kind==HUD_CALC))return;
 char*line=0;unsigned cap=0;int shift=0;
 if(!c->kind){line=c->title;cap=sizeof(c->title);shift=0;}
 else{line=c->feedback;cap=sizeof(c->feedback);shift=6;}
 int selected=-1;
 for(int i=0;i<HUD_EVENT_COUNT;i++)if(hud_events[i].left){
  if(selected<0||((hud_events[i].level>=HUD_WARNING)>(hud_events[selected].level>=HUD_WARNING))||
     ((hud_events[i].level>=HUD_WARNING)==(hud_events[selected].level>=HUD_WARNING)&&
      (s32)(hud_events[i].order-hud_events[selected].order)<0))selected=i;
 }
 if(selected<0)return;
 struct HudEvent*e=&hud_events[selected];
 if(e->message){
  /* Flag the actual row selected above. Preserve the exact UTF-8 boundary
   * even when a sender name contains punctuation. */
  c->flags|=HUD_MSG_TITLE<<(shift/2);
  if(c->kind){
   utf8_copy(line,cap,e->text,14);
   c->message_prefix=slen(line);
   if(e->preview[0])utf8_copy(line+c->message_prefix,cap-c->message_prefix,e->preview,95);
  }else{
   copystr(line,cap,e->text);
   copystr(c->detail,sizeof(c->detail),e->preview);
  }
 }else copystr(line,cap,e->text);
 c->ink|=e->level<<shift;
 if(!c->kind){c->kind=HUD_SYSTEM;if(selected==HUD_EVENT_WEATHER)c->flags|=HUD_WEATHER_ICON;}
 hud_event_visible=selected;hud_event_displayed_order=e->order;
}
