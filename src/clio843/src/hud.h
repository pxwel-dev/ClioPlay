/* HUD presentation. The route, camera and audio services own their data. */
#define HUD_CLOCK_X 354
enum {HUD_BOTTOM_MARGIN=8,HUD_SIDE_W=128,HUD_TURN_X=W-HUD_BOTTOM_MARGIN-HUD_SIDE_W,
 HUD_TURN_NEXT_H=24,HUD_TURN_NEXT_RBT_H=43,HUD_TURN_NEXT_GAP=4,
 HUD_BOTTOM_GAP=4,HUD_ROAD_PAD=12,HUD_CAMERA_PAD=9,HUD_CAMERA_ICON_W=14,HUD_CAMERA_GAP=6,HUD_CAMERA_DIST_GAP=8};

enum {HUD_KEYS=1, HUD_PROGRESS=2, HUD_PROGRESS_FILL=4, HUD_PLAYBACK=8, HUD_WEATHER_ICON=16, HUD_ROAD_SIGNBOARD=16, HUD_PASSIVE_NOTICE=32, HUD_INV_STACKED=64, HUD_CALL_LINE=128,HUD_MSG_TITLE=256,HUD_MSG_DETAIL=512,HUD_MSG_CONNECTION=1024,HUD_MSG_FEEDBACK=2048};
#include "hud_glass.h"
#include "hud_turn_masks.h"
#include "hud_status.h"
#include "hud_playback.h"

enum {GPS_HUD_OFF,GPS_HUD_MIN,GPS_HUD_COMPACT,GPS_HUD_MEDIUM,GPS_HUD_FULL};
enum {HUD_CLOCK_Y=8,HUD_CLOCK_SECONDS_W=24,GPS_HUD_W=170,GPS_HUD_MIN_H=27,
 GPS_HUD_COMPACT_H=50,GPS_HUD_MEDIUM_H=88,GPS_HUD_FULL_H=126};
static int gps_hud_mode(void);
static int gps_hud_effective_pane(void){return hw_bluetooth_enabled?(call_clock_pane()?2:pref.right_pane):1;}
static void gps_time_text(char*b,unsigned cap);
static void gps_hud_draw(struct HudBox b,const struct HudCard*c,const struct HudTween*t);

static int hud_kind,hud_observed_route=R_IDLE;
static int hud_status_map=-1,hud_status_page=-1;
static u32 hud_status_frame_at;
static u32 hud_progress_at;
enum {HUD_MENU_TITLE_X=12,HUD_MENU_GAP=8};
static struct {
 const char*text;
 char first[193],second[193];
 int face,w;
} hud_menu_title;

static const char* hud_page_title(void){
 switch(screen){
 case SCR_MENU:return ui_tr("Menu");
 case SCR_SHEET:return ui_tr("Trip");
 case SCR_BT:return bt_label();
 case SCR_KEY:return ui_tr("Rename");
 case SCR_COORDINATES:return coordinates_title();
 default:return ui_tr("Settings");
 }
}
static int hud_split_title(const char*text,int face,int limit,char*first,char*second){
 int found=0,best_words=0,best_width=0x7fffffff;
 char a[193],b[193];
 for(const char*p=text;*p;){
  unsigned n=utf8_span(p);p+=n?n:1;
  if(!*p)break;
  int end=(int)(p-text);
  while(end>0&&text[end-1]==' ')end--;
  const char*tail=p;while(*tail==' ')tail++;
  if(!end||!*tail)continue;
  for(int i=0;i<end;i++)a[i]=text[i];a[end]=0;
  copystr(b,sizeof(b),tail);
  int aw=width(a,face),bw=width(b,face),widest=aw>bw?aw:bw;
  if(widest>limit)continue;
  int words=p[-1]==' '||*p==' ';
  if(words<best_words||(words==best_words&&widest>=best_width))continue;
  found=1;best_width=widest;best_words=words;
  copystr(first,193,a);copystr(second,193,b);
 }
 return found;
}
static void hud_menu_title_prepare(void){
 const char*text=hud_page_title();
 if(hud_menu_title.text==text)return;
 hud_menu_title.text=text;hud_menu_title.second[0]=0;hud_menu_title.face=3;
 copystr(hud_menu_title.first,sizeof(hud_menu_title.first),text);
 int w=width(text,3);
 // Cache wrapping by page title so notices and temperature never reflow it.
 if(w>140){
  hud_menu_title.face=1;
  if(!hud_split_title(text,1,140,hud_menu_title.first,hud_menu_title.second)&&
     !hud_split_title(text,1,166,hud_menu_title.first,hud_menu_title.second)){
   hud_menu_title.face=0;
   hud_split_title(text,0,166,hud_menu_title.first,hud_menu_title.second);
  }
  w=width(hud_menu_title.first,hud_menu_title.face);
  int second=width(hud_menu_title.second,hud_menu_title.face);if(second>w)w=second;
 }
 if(w<72)w=72;if(w>166)w=166;hud_menu_title.w=w;
}
static struct HudBox hud_status_pose(u32 now){
 struct HudBox b=hud_pose(&hud_tween[HC_STATUS],now);
 if(hud_status_map==0&&b.a){
  // Follow the clock's live edge while retaining the notice's size and fade tween.
  if(pref.top_swap)b.x=W-8-b.w;
  else{
   int left=HUD_MENU_TITLE_X+hud_menu_title.w+HUD_MENU_GAP;
   struct HudBox clock=hud_pose(&hud_tween[HC_CLOCK],now);
   int right=(clock.a?clock.x:HUD_CLOCK_X+50)-HUD_MENU_GAP;
   if(b.w>right-left)b.w=right-left;
   b.x=left+(right-left-b.w)/2;
  }
 }
 return b;
}
static const char* hud_route_error(void){
 switch(route_status){
 case R_NOFILE:return ui_tr("Routing data missing");
 case R_NOROAD:return ui_tr("No road near point");
 case R_UNREACHABLE:return ui_tr("No connected route");
 case R_MEMORY:return ui_tr("Routing memory full");
 default:return ui_tr("Routing data error");
 }
}
static void hud_journey_text(char*b,unsigned cap,struct RoutePrediction prediction){
 b[0]=0;
 appendstr(b,cap,"~");
 u32 total_ds=prediction.total_ds,var_ds=prediction.variance_ds;
 if(var_ds>=1800u){
  u32 lo_ds=total_ds>var_ds/3u?total_ds-var_ds/3u:total_ds;
  u32 hi_ds=sat_add32(total_ds,var_ds);
  u32 lo_m=udiv32(lo_ds+300u,600u),hi_m=udiv32(hi_ds+300u,600u);
  if(hi_m>=lo_m+3u&&lo_m<60u&&hi_m<120u){
   append_int(b,cap,(int)lo_m);appendstr(b,cap,"-");append_int(b,cap,(int)hi_m);appendstr(b,cap," min  /  ");
   unsigned distance=slen(b);
   append_miles_hud(b,cap,route_path_m());
   for(char*p=b+distance;*p;p++)if(*p>='A'&&*p<='Z')*p+=32;
   return;
  }
 }
 u32 minutes=udiv32(sat_add32(total_ds,300u),600u);
 if(minutes>=60u){append_int(b,cap,minutes/60u);appendstr(b,cap,"h ");minutes%=60u;}
 append_int(b,cap,minutes);appendstr(b,cap," min  /  ");
 unsigned distance=slen(b);
 append_miles_hud(b,cap,route_path_m());
 for(char*p=b+distance;*p;p++)if(*p>='A'&&*p<='Z')*p+=32;
}
static const char* hud_audio_tag(void){
 return bt_source_selected()?bt_source_label():af.band;
}
static const char* hud_track(void){
 return reading_present(btui.title)?btui.title:"";
}
static void hud_source_text(char*b,unsigned cap){
 b[0]=0;
 if(bt_source_selected()){if(btui.connected)copystr(b,cap,hud_track());return;}
 if(reading_present(af.station)){
  copystr(b,cap,af.station);
  if(reading_present(af.freq)){appendstr(b,cap,"  ");appendstr(b,cap,af.freq);}
 }else if(reading_present(af.freq))copystr(b,cap,af.freq);
 else if(reading_present(car.source)&&!streq(car.source,af.band))copystr(b,cap,car.source);
}

enum {HUD_STATUS_TITLE,HUD_STATUS_BODY,HUD_STATUS_DETAIL,HUD_STATUS_CONNECTION,
 HUD_STATUS_FEEDBACK,HUD_STATUS_TRANSPORT,HUD_STATUS_TRAFFIC_TITLE,HUD_STATUS_TRAFFIC_DETAIL,HUD_STATUS_LAYOUT_COUNT};
static struct {
 int from[HUD_STATUS_LAYOUT_COUNT],to[HUD_STATUS_LAYOUT_COUNT];
 u32 at;
} hud_status_layout;

static int hud_status_offset(int row,int q){
 int to=hud_status_layout.to[row];
 return q==256?to:hud_lerp(hud_status_layout.from[row],to,q);
}
/* Keep the playback strip and transport buttons together, above notices.
 * The transport height is zero outside BT CTRL, preserving the original
 * non-media layout. Use the same interpolated row heights for every item. */
static int hud_status_row_top(const int layout[HUD_STATUS_LAYOUT_COUNT],int id){
 const int order[]={HUD_STATUS_DETAIL,HUD_STATUS_TRANSPORT,HUD_STATUS_CONNECTION,
  HUD_STATUS_FEEDBACK,HUD_STATUS_TRAFFIC_TITLE,HUD_STATUS_TRAFFIC_DETAIL};
 int y=layout[HUD_STATUS_BODY];
 for(unsigned i=0;i<sizeof(order)/sizeof(order[0]);i++){
  if(id==order[i])return y;
  y+=layout[order[i]];
 }
 return y;
}
enum {HUD_CALL_HEIGHT=18};
static int hud_call_extra(const struct HudCard*c){
 return (c->flags&HUD_CALL_LINE)&&c->kind!=HUD_CALL?HUD_CALL_HEIGHT:0;
}
static void hud_prepare_status_layout(const struct HudCard*c,u32 now,int was_visible){
 if(!c->box.a)return;
 const int extra=hud_call_extra(c);
 const int to[]={5+extra,25+extra+((c->flags&HUD_INV_STACKED)&&c->kind==HUD_TRAFFIC?14:0),c->detail[0]?16:0,
  c->connection[0]?14:0,c->feedback[0]?14:0,c->flags&HUD_KEYS?17:0,
  c->traffic_title[0]?15+((c->flags&HUD_INV_STACKED)?14:0):0,c->traffic_detail[0]?14:0};
 int changed=0;
 for(int i=0;i<HUD_STATUS_LAYOUT_COUNT;i++)changed|=hud_status_layout.to[i]!=to[i];
 if(was_visible&&!changed)return;
 int q=hud_ease(now-hud_status_layout.at,320);
 for(int i=0;i<HUD_STATUS_LAYOUT_COUNT;i++){
  hud_status_layout.from[i]=was_visible?hud_status_offset(i,q):to[i];
  hud_status_layout.to[i]=to[i];
 }
 hud_status_layout.at=now;
}
static struct HudBox hud_box(int x,int y,int w,int h){return (struct HudBox){x,y,w,h,256};}
static void keyboard_surface(int x,int y,int w,int h,int selected){
 u16 tint=selected?C_ACTIVE:appearance_role(AP_MENU,theme_resolved?rgb(26,39,54):rgb(226,235,244));
 u16 edge=selected?C_CYAN:appearance_role(AP_BORDER,theme_resolved?rgb(81,104,128):rgb(141,160,178));
 hud_glass_surface(hud_box(x,y,w,h),tint,edge,selected?12u:5u,0);
}
static void hud_clock_prepare(u32 now){
 struct HudCard c={0};
 if(pref.gps_hud||call_clock_pane())lg_hud_refresh();
 int mode=gps_hud_mode();
 c.value=mode;
 c.flags=gps_hud_effective_pane();
 int minute=local_clock_minutes();
 if(mode>GPS_HUD_MIN||(mode==GPS_HUD_MIN&&minute>=0)){
  gps_time_text(c.title,sizeof(c.title));
 }else if(minute>=0){
  int h=minute/60,m=minute%60;
  c.title[0]='0'+h/10;c.title[1]='0'+h%10;c.title[2]=':';c.title[3]='0'+m/10;c.title[4]='0'+m%10;
 }
 int dc=0,source=forecast_ambient_temperature_at(now,&dc);
 /* Preserve the published CLP3:W fallback for older phones. Both phone
  * sources are estimates, never measured vehicle temperatures. */
 if(source==WX_TEMP_NONE&&lw_valid(now)){source=WX_TEMP_FORECAST;dc=lw_temp_c()*10;}
 if(source!=WX_TEMP_NONE){
  int f=pref.units==2||(pref.units==0&&region_iso[0]=='U'&&region_iso[1]=='S');
  int value;
  if(source==WX_TEMP_SENSOR){int t=dc/10;value=f?t*9/5+32:t;}
  else { /* Round forecast directly in the selected unit. */
   int v=f?dc*9+1600:dc,den=f?50:10;
   value=v<0?-((-v+den/2)/den):(v+den/2)/den;
   appendstr(c.detail,sizeof(c.detail),"~");
  }
  append_int(c.detail,sizeof(c.detail),value);
  appendstr(c.detail,sizeof(c.detail),f?"°F":"°C");
 }
 int cond=forecast_local_display_condition_at(now);
 if(cond<0&&lw_valid(now))cond=lw_cond();
 if(cond>=0){c.kind=(u8)(cond+1);if(!c.detail[0])copystr(c.detail,sizeof(c.detail),"--");}
 if(c.flags==2&&mode==GPS_HUD_FULL){c.kind=0;c.detail[0]=0;}
 if(mode>GPS_HUD_MIN){
  const int heights[]={0,GPS_HUD_MIN_H,GPS_HUD_COMPACT_H,GPS_HUD_MEDIUM_H,GPS_HUD_FULL_H};
  c.box=hud_box(pref.top_swap?8:W-8-GPS_HUD_W,HUD_CLOCK_Y,GPS_HUD_W,heights[mode]);
 }else if(c.title[0]||c.detail[0]){
  int wx=(c.kind&&c.title[0]&&c.detail[0])?22:0;
  int x=c.title[0]&&c.detail[0]?(HUD_CLOCK_X-wx):HUD_CLOCK_X+50;
  int w=W-x-8;
  if(mode==GPS_HUD_MIN&&c.title[0])w+=HUD_CLOCK_SECONDS_W;
  c.box=hud_box(pref.top_swap?8:W-8-w,HUD_CLOCK_Y,w,GPS_HUD_MIN_H);
 }
 /* The outgoing body outlasts the ink crossfade and may span a clock tick. */
 if(mode>GPS_HUD_MIN){
  hud_tween[HC_CLOCK].clock_body_pane=c.flags;
  hud_tween[HC_CLOCK].clock_body_mode=mode;
 }
 hud_set_card(HC_CLOCK,c,now);
}
static const char*route_loading_text(void){
 if(!gps.fix&&(trip_need_route||trip_retry.waiting))return ui_tr("Acquiring GPS");
 if(trip_retry.waiting)return ui_tr("Retrying route");
 if(route_status!=R_CALC)return ui_tr("Calculating route");
 return route_dest_idx>0?ui_tr("Trying nearby road"):(route_rerouting?ui_tr("Rerouting"):ui_tr("Calculating route"));
}
static void hud_nav_text(struct HudCard*c,int z,int kind,int tag){
 switch(kind){
 case HUD_CALC:
  copystr(c->title,sizeof(c->title),route_loading_text());
  c->flags|=HUD_PROGRESS;break;
 case HUD_FAILURE:copystr(c->title,sizeof(c->title),hud_route_error());break;
 case HUD_JOURNEY:
  if(route_status==R_READY){u32 now=hud_now_ms();struct RoutePrediction prediction=route_prediction(now);if(tag)copystr(c->tag,sizeof(c->tag),prediction.personal?"ETA+":"ETA");hud_journey_text(c->title,sizeof(c->title),prediction);}break;
 case HUD_EXPLORE:copystr(c->title,sizeof(c->title),ui_tr("Explore"));break;
 case HUD_SLOWDOWN:copystr(c->title,sizeof(c->title),ui_tr(ml_slowdown_cold?"Cold-weather slowdown ahead":"Frequent slowdown ahead"));break;
 case HUD_CONGESTION:copystr(c->title,sizeof(c->title),ui_tr("Likely traffic ahead"));break;
 }
}
/* An OK shortcut is armed only by a drawn invitation for this exact
 * offer. A stale/fading card, Explore or BT CTRL can never steal OK. */
enum {HUD_INV_DIVERSION=0,HUD_INV_SUGGESTION=1,HUD_INV_PARKING=2,HUD_INV_STOP=3,HUD_INV_FAVOURITE=4};
static u32 hud_suggestion_invited,hud_parking_invited,hud_stop_invited,hud_favourite_invited;
static struct SavedPlace hud_suggestion_place;
#include "hud_invitation_runtime.h"
static int suggestion_same(const struct SavedPlace*a,const struct SavedPlace*b){return a->lat==b->lat&&a->lon==b->lon&&streq(a->name,b->name);}
static void hud_suggestion_title(char*out,unsigned cap,const struct SavedPlace*p){
 copystr(out,cap,ui_tr("Suggested: "));appendstr(out,cap,place_display_name(p->name));
}
static int hud_suggestion_shortcut_ready(void){
 struct SavedPlace p;
 return screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&hud_suggestion_invited&&
  hud_suggestion_invited==mob_suggest_serial&&hud_inv_remaining(HUD_INV_SUGGESTION,hud_now_ms())&&suggested_place(&p)&&suggestion_same(&p,&hud_suggestion_place);
}
static int hud_parking_shortcut_ready(void){
 return pref.nav_autonomy!=NI_MANUAL&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&
  trip.active&&route_status==R_READY&&ml_park_valid&&hud_parking_invited&&hud_parking_invited==ml_park_serial&&hud_inv_remaining(HUD_INV_PARKING,hud_now_ms());
}
static int hud_stop_shortcut_ready(void){
 return pref.nav_autonomy!=NI_MANUAL&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&
  trip.active&&trip.count==1&&route_status==R_READY&&ml_stop_valid&&hud_stop_invited&&hud_stop_invited==ml_stop_serial&&hud_inv_remaining(HUD_INV_STOP,hud_now_ms());
}
/* A numeric deadline is distinct from media progress. Keep the width fixed
 * for 1..30 seconds, and wrap the review hint only on constrained layouts. */
#define HUD_DIVERSION_GAP 6
static int hud_diversion_line_width(const char*title,const char*hint){
 return width(title,0)+HUD_DIVERSION_GAP+width(hint,0);
}
static void hud_inv_seconds_text(char*b,unsigned cap,u32 remaining){
 b[0]=0;if(!remaining)return;
 if(remaining>NI_INV_DURATION_MS)remaining=NI_INV_DURATION_MS;
 append_int(b,cap,(int)((remaining+999u)/1000u));appendstr(b,cap,"s");
}
static void hud_rect_ink(int x,int y,int w,int h,u16 ink);
static int hud_inv_timer_width(void){return width("88s",0)+12;}
static void hud_draw_invitation_line(int x,int y,int w,const char*title,int inv_kind,u32 now,int stacked,int room){
 const char*hint=hud_inv_hint();char timer[12];
 hud_inv_seconds_text(timer,sizeof(timer),hud_inv_remaining(inv_kind,now));
 int tw=width(title,0),hw=width(hint,0),timer_w=hud_inv_timer_width();
 int rtl=ui_language_rtl(),available=w-timer_w;
 if(!timer[0]||available<8)return;
 /* Don't arm a shortcut until its complete hint AND timer can be seen.
  * The title may be ellipsised in constrained or long-name layouts. */
 int title_room=stacked?available:available-HUD_DIVERSION_GAP-hw;
 int minimum=inv_kind==HUD_INV_SUGGESTION?width(ui_tr("Suggested: "),0)+width("…",0):stacked?width("…",0):tw;
 if(title_room<minimum||hw>(stacked?w:available)||room<(stacked?25:11))return;
 if(tw>title_room)tw=title_room;
 int text_x=x+(rtl?timer_w:0);
 int timer_x=rtl?x:x+w-timer_w;
 int sep=rtl?timer_x+timer_w-5:timer_x+4;
 hud_rect_ink(sep,y+1,1,10,C_BORDER);
 compact_fit(rtl?timer_x:timer_x+9,y,timer_w-10,0,timer,C_MUTED);
 if(stacked){
  compact_fit(text_x+(rtl?available-tw:0),y,tw,0,title,hud_status_colour(HUD_SUCCESS,C_WHITE));
  compact_fit(x+(rtl?w-hw:0),y+14,hw,0,hint,C_ACCENT);
 }else{
  int start=rtl?text_x+available-tw-HUD_DIVERSION_GAP-hw:text_x;
  compact_fit(start+(rtl?hw+HUD_DIVERSION_GAP:0),y,tw,0,title,hud_status_colour(HUD_SUCCESS,C_WHITE));
  compact_fit(start+(rtl?0:tw+HUD_DIVERSION_GAP),y,hw,0,hint,C_ACCENT);
 }
 if(hud_ink_alpha>=8){
  if(inv_kind==HUD_INV_SUGGESTION){struct SavedPlace p;if(suggested_place(&p)){hud_suggestion_place=p;hud_suggestion_invited=mob_suggest_serial;}}
  else if(inv_kind==HUD_INV_PARKING)hud_parking_invited=ml_park_serial;
  else if(inv_kind==HUD_INV_STOP)hud_stop_invited=ml_stop_serial;
  else if(inv_kind==HUD_INV_FAVOURITE)hud_favourite_invited=ni_favourite_serial;
 }
}
/* One shared whole-minute presentation for all intelligence estimates. */
static void hud_passive_duration(char*b,unsigned cap,u32 minutes){
 b[0]=0;
 if(minutes>=60u){append_int(b,cap,(int)(minutes/60u));appendstr(b,cap,"h ");append_int(b,cap,(int)(minutes%60u));appendstr(b,cap,"min");}
 else{append_int(b,cap,(int)minutes);appendstr(b,cap," min");}
}
static void hud_passive_template(char*b,unsigned cap,const char*fmt,u32 minutes){
 char duration[32];hud_passive_duration(duration,sizeof(duration),minutes);b[0]=0;
 /* One %s token, with the rest of the translation copied verbatim. */
 const char*p=fmt;while(*p&&!(p[0]=='%'&&p[1]=='s'))p++;
 unsigned n=(unsigned)(p-fmt);if(n>=cap)n=cap-1;
 for(unsigned i=0;i<n;i++)b[i]=fmt[i];b[n]=0;
 appendstr(b,cap,duration);if(*p)appendstr(b,cap,p+2);
}
static void hud_passive_benefit(char*b,unsigned cap,int compact){
 if((!ni_offer_view_current()||!ni_offer_view.delta_known)&&!traffic_saving){
  copystr(b,cap,ui_tr(ml_offer_kind==1?"Based on your usual route":"Based on driving history"));return;
 }
 s32 minutes=ni_offer_display_minutes();
 if(!minutes){copystr(b,cap,ui_tr("Similar journey time"));return;}
 u32 magnitude=(u32)(minutes<0?-minutes:minutes);
 if(compact&&minutes>0){copystr(b,cap,ui_tr("Save ~"));char dur[32];hud_passive_duration(dur,sizeof(dur),magnitude);appendstr(b,cap,dur);return;}
 hud_passive_template(b,cap,ui_tr(minutes<0?"~%s longer":ml_offer_kind==1?"~%s faster":"Alternative saves ~%s"),magnitude);
}
static void hud_passive_distance(char*b,unsigned cap,u32 metres){
 b[0]=0;if(!metres){copystr(b,cap,ui_tr("Now"));return;}
 /* Respect the existing units preference; show actual short distances, not
  * the turn-HUD's early 70 m 'Now' threshold. */
 if(metres<1000u){u32 d=display_imperial()?udiv32(metres*1094u+500u,1000u):metres;
  d=d<10u?d:((d+5u)/10u)*10u;if(!d)d=1;append_int(b,cap,(int)d);appendstr(b,cap,display_imperial()?" yd":" m");
 }else append_miles(b,cap,metres);
}
static int hud_passive_distance_width(void){
 char initial[48],current[48];hud_passive_distance(initial,sizeof(initial),ni_offer_view.initial_m);hud_passive_distance(current,sizeof(current),ni_offer_view.remaining_m);
 int a=width(initial,0),b=width(current,0),c=width(ui_tr("Now"),0),d=width(display_imperial()?"999 yd":"999 m",0);
 if(a<b)a=b;if(a<c)a=c;if(a<d)a=d;return a;
}
static void hud_traffic_compose(struct HudCard*c,int map){
 if(!map||screen!=SCR_MAP||freecam||modal!=MOD_NONE||route_status!=R_READY||(c->flags&HUD_PROGRESS))return;
 int offered=traffic_offer_valid();
 if(!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL||!pref.diversions)return;
 if(!offered&&!traffic_warn)return;
 const char*title=ui_tr(offered&&ml_offer_kind==1?"Usual route available":"Likely traffic ahead");
 if(!c->kind){c->kind=HUD_TRAFFIC;copystr(c->title,sizeof(c->title),title);c->ink|=offered&&ml_offer_kind==1?HUD_SUCCESS:HUD_WARNING;}
 else copystr(c->traffic_title,sizeof(c->traffic_title),title);
 if(offered){
  c->traffic_serial=traffic_offer_serial; /* passive choice, no review prompt */
  hud_passive_benefit(c->traffic_detail,sizeof(c->traffic_detail),0);
 }else copystr(c->traffic_detail,sizeof(c->traffic_detail),ui_tr("Based on driving history"));
}
static void hud_parking_compose(struct HudCard*c,int map){
 if(!map||screen!=SCR_MAP||freecam||modal!=MOD_NONE||!trip.active||route_status!=R_READY||!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL||!pref.destination_predictions||!ml_park_valid||(c->flags&HUD_PROGRESS)||!hud_inv_remaining(HUD_INV_PARKING,hud_now_ms()))return;
 const char*title=ui_tr("Usual parking available");
 if(!c->kind){c->kind=HUD_TRAFFIC;copystr(c->title,sizeof(c->title),title);c->ink|=HUD_SUCCESS;}
 else copystr(c->traffic_title,sizeof(c->traffic_title),title);
 copystr(c->traffic_hint,sizeof(c->traffic_hint),hud_inv_hint());
 c->parking_serial=ml_park_serial;
}
static void hud_stop_compose(struct HudCard*c,int map){
 if(!map||screen!=SCR_MAP||freecam||modal!=MOD_NONE||!trip.active||trip.count!=1||route_status!=R_READY||!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL||!pref.destination_predictions||!ml_stop_valid||(c->flags&HUD_PROGRESS)||!hud_inv_remaining(HUD_INV_STOP,hud_now_ms()))return;
 const char*title=ui_tr("Usual stop available");
 if(!c->kind){c->kind=HUD_TRAFFIC;copystr(c->title,sizeof(c->title),title);c->ink|=HUD_SUCCESS;}
 else copystr(c->traffic_title,sizeof(c->traffic_title),title);
 copystr(c->traffic_hint,sizeof(c->traffic_hint),hud_inv_hint());
 c->stop_serial=ml_stop_serial;
}
static void hud_suggestion_compose(struct HudCard*c,int map){
 struct SavedPlace p;
 if(!map||screen!=SCR_MAP||freecam||modal!=MOD_NONE||(c->flags&HUD_PROGRESS)||!hud_inv_remaining(HUD_INV_SUGGESTION,hud_now_ms())||!suggested_place(&p))return;
 char*title=c->kind?c->traffic_title:c->title;
 hud_suggestion_title(title,193,&p);
 if(!c->kind){c->kind=HUD_TRAFFIC;c->ink|=HUD_SUCCESS;}
 copystr(c->traffic_hint,sizeof(c->traffic_hint),hud_inv_hint());
 c->suggestion_serial=mob_suggest_serial;
}
static int hud_favourite_shortcut_ready(void){return screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&ni_favourite_valid&&hud_favourite_invited&&hud_favourite_invited==ni_favourite_serial&&frequent_current(ni_favourite_point,hud_now_ms())&&hud_inv_remaining(HUD_INV_FAVOURITE,hud_now_ms());}
static void hud_favourite_compose(struct HudCard*c,int map){
 if(!map||screen!=SCR_MAP||freecam||modal!=MOD_NONE||(c->flags&HUD_PROGRESS)||!ni_favourite_valid||!frequent_current(ni_favourite_point,hud_now_ms())||!hud_inv_remaining(HUD_INV_FAVOURITE,hud_now_ms()))return;
 const char*title=ui_tr("Add to favourites?");
 if(!c->kind){c->kind=HUD_TRAFFIC;copystr(c->title,sizeof(c->title),title);c->ink|=HUD_SUCCESS;}
 else copystr(c->traffic_title,sizeof(c->traffic_title),title);
 copystr(c->traffic_hint,sizeof(c->traffic_hint),hud_inv_hint());c->favourite_serial=ni_favourite_serial;
}
static void hud_prepare(int z,u32 now,int map){
 hud_inv_service(hud_now_ms());
 struct HudCard c={0};
 if(ts_active){
  for(int id=0;id<HC_COUNT;id++)hud_set_card(id,c,now);
  hud_status_frame_at=now;
  return;
 }
 // Navigation and the entire menu tree are two presentation contexts.
 // Moving between menu pages keeps the current entrance and notification term.
 if(hud_status_map!=map){
  memzero(&hud_tween[HC_STATUS],sizeof(hud_tween[HC_STATUS]));
  hud_status_map=map;
 }
 hud_status_page=screen;
 hud_clock_prepare(now);hud_playback_update(now);
 if(!map)hud_menu_title_prepare();
 /* No radio feed still has a valid BT source; volume requires a live feed. */
 if(!audio_source_detected()||!hud_pulse_live(&hud_audio,now)||!reading_present(car.volume))hud_audio.kind=HUD_NONE;
 if(!hud_pulse_live(&hud_source,now)||
    (hud_source.kind==HUD_TRACK&&(!btui.connected||!bt_source_selected()||!reading_present(btui.title))))hud_source.kind=HUD_NONE;
 if(!hud_pulse_live(&hud_navigation,now))hud_navigation.kind=HUD_NONE;
 if(!hw_bluetooth_enabled||!btui.connected||!hud_pulse_live(&hud_connection,now))hud_connection.kind=HUD_NONE;
 if(!hw_bluetooth_enabled||!hud_pulse_live(&hud_bt_feedback,now))hud_bt_feedback.kind=HUD_NONE;
 if(route_status!=hud_observed_route){
  hud_observed_route=route_status;
  if(route_status==R_READY)hud_pulse_at(&hud_navigation,HUD_JOURNEY,now,4200);
  else if(route_status>=R_NOFILE)hud_pulse_at(&hud_navigation,HUD_FAILURE,now,4200);
  else if(route_status==R_IDLE&&(hud_navigation.kind==HUD_JOURNEY||hud_navigation.kind==HUD_FAILURE))hud_navigation.kind=HUD_NONE;
 }
 int media=map&&screen==SCR_MAP&&!freecam&&!rp_active&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()&&bt_control_mode&&bt_controls_available();
 int active_call=call_active();
 int call_on_clock=active_call&&call_clock_pane()&&gps_hud_mode()>=GPS_HUD_COMPACT;
 int status_call=active_call&&!call_on_clock;
 int journey=map&&screen==SCR_MAP&&!freecam&&!rp_active&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()&&route_status==R_READY&&trip.active&&!trip.paused;
 int nav=hud_navigation.kind;
 int urgent=(route_status==R_CALC||trip_retry.waiting)?HUD_CALC:(nav==HUD_FAILURE?HUD_FAILURE:HUD_NONE);
 if(media){
  copystr(c.tag,sizeof(c.tag),"BT ");appendstr(c.tag,sizeof(c.tag),ui_tr("CTRL"));
  c.flags|=HUD_KEYS;if(hud_playback.valid)c.flags|=HUD_PLAYBACK;c.value=bt_transport_playing(now);
 }
 if(trip_stage.active){
  c.kind=HUD_CALC;
  copystr(c.title,sizeof(c.title),ui_tr("Receiving trip"));
  appendstr(c.title,sizeof(c.title)," ");
  append_int(c.title,sizeof(c.title),(int)trip_stage.received);
  appendstr(c.title,sizeof(c.title),"/");
  append_int(c.title,sizeof(c.title),(int)trip_stage.total);
  c.flags|=HUD_PROGRESS|HUD_PROGRESS_FILL;
  c.value=trip_stage.total?(int)((trip_stage.received*256u)/trip_stage.total):0;
 }else if(urgent){
  c.kind=urgent;hud_nav_text(&c,z,urgent,!media);
  if(urgent==HUD_FAILURE)c.ink|=HUD_ERROR;
  if(hud_source.kind){copystr(c.detail,sizeof(c.detail),hud_audio_tag());appendstr(c.detail,sizeof(c.detail),"  ");char source[96];hud_source_text(source,sizeof(source));appendstr(c.detail,sizeof(c.detail),source);}
  else if(media)copystr(c.detail,sizeof(c.detail),hud_track());
 }else if(media){
  c.kind=HUD_MEDIA;copystr(c.title,sizeof(c.title),hud_track());
  struct HudCard n={0};hud_nav_text(&n,z,!nav&&status_call&&journey?HUD_JOURNEY:nav,1);
  if(n.title[0]){
   if(n.tag[0]){copystr(c.detail,sizeof(c.detail),n.tag);appendstr(c.detail,sizeof(c.detail),"  ");}
   appendstr(c.detail,sizeof(c.detail),n.title);
  }else{
   if(reading_present(btui.artist))copystr(c.detail,sizeof(c.detail),btui.artist);
   if(reading_present(btui.album)){if(c.detail[0])appendstr(c.detail,sizeof(c.detail)," / ");appendstr(c.detail,sizeof(c.detail),btui.album);}
  }
 }else if(nav&&(!hud_source.kind||!time_before_u32(hud_navigation.changed,hud_source.changed))){
  c.kind=nav;hud_nav_text(&c,z,nav,1);
  if(nav==HUD_FAILURE)c.ink|=HUD_ERROR;
  else if(nav==HUD_SLOWDOWN||nav==HUD_CONGESTION)c.ink|=HUD_WARNING;
  if(hud_source.kind){copystr(c.detail,sizeof(c.detail),hud_audio_tag());appendstr(c.detail,sizeof(c.detail),"  ");char source[96];hud_source_text(source,sizeof(source));appendstr(c.detail,sizeof(c.detail),source);}
 }else if(hud_source.kind){
  c.kind=HUD_SOURCE;copystr(c.tag,sizeof(c.tag),hud_audio_tag());hud_source_text(c.title,sizeof(c.title));
  if(bt_source_selected()&&reading_present(btui.artist))copystr(c.detail,sizeof(c.detail),btui.artist);
 }
 int show_connection=hud_connection.kind;
 int has_device_name=reading_present(hud_connected_name);
 if(show_connection){
  char*text=c.kind?c.connection:c.title;
  unsigned cap=c.kind?sizeof(c.connection):sizeof(c.title);
  copystr(text,cap,ui_tr(has_device_name?"Connected to":"Connected"));
  if(has_device_name){appendstr(text,cap," ");appendstr(text,cap,hud_connected_name);}
  if(!c.kind){c.kind=HUD_CONNECTION;copystr(c.tag,sizeof(c.tag),bt_source_label());c.ink|=HUD_SUCCESS;}else c.ink|=HUD_SUCCESS<<4;
 }
 if(hud_bt_feedback.kind){
  if(c.kind){copystr(c.feedback,sizeof(c.feedback),hud_bt_text);c.ink|=hud_bt_level<<6;}
  else{c.kind=HUD_BT_FEEDBACK;copystr(c.title,sizeof(c.title),hud_bt_text);c.ink|=hud_bt_level;}
 }
 /* Volume is independent of source/route changes, and never replaces track
  * metadata or transport keys in BT CTRL. */
 if(hud_audio.kind){
  if(!c.kind){c.kind=HUD_VOLUME;copystr(c.tag,sizeof(c.tag),hud_audio_tag());copystr(c.title,sizeof(c.title),car.volume);}
  else copystr(c.badge,sizeof(c.badge),car.volume);
 }
 hud_status_observe(map,now);
 hud_status_compose(&c,now);
 if(hw_bluetooth_enabled&&!active_call&&map&&!c.kind&&handset.state>=CALL_RING&&(!call_show||gps_hud_mode()!=GPS_HUD_FULL)){
  c.kind=HUD_SYSTEM;copystr(c.title,sizeof(c.title),call_label());
 }
 if(map&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&!trip_stage.active&&phone_undo_active(now)){
  const char*title=ui_tr("Route replaced");
  const char*hint=ui_tr(phone_undo_can_add?"OK: Add stop / BACK: Undo":"BACK: Undo");
  if(!c.kind){c.kind=HUD_SYSTEM;copystr(c.title,sizeof(c.title),title);c.ink|=HUD_SUCCESS;}
  else copystr(c.traffic_title,sizeof(c.traffic_title),title);
  copystr(c.traffic_detail,sizeof(c.traffic_detail),hint);
 }else if(map&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&ni_action_live(now)&&!(c.flags&HUD_PROGRESS)){
  char title[193];int undo=ni_undo_live(now);
  if(undo){copystr(title,sizeof(title),ui_tr(ni_undo.kind==1?"Usual route selected":"Diversion applied"));if(ni_undo.display_minutes>0){appendstr(title,sizeof(title)," · ");appendstr(title,sizeof(title),ui_tr("Save ~"));char dur[32];hud_passive_duration(dur,sizeof(dur),(u32)ni_undo.display_minutes);appendstr(title,sizeof(title),dur);}}
  else {copystr(title,sizeof(title),ui_tr("Navigating to "));appendstr(title,sizeof(title),place_display_name(trip.target[0].name));}
  if(!c.kind){c.kind=HUD_SYSTEM;copystr(c.title,sizeof(c.title),title);c.ink|=HUD_SUCCESS;}
  else copystr(c.traffic_title,sizeof(c.traffic_title),title);
  copystr(c.traffic_detail,sizeof(c.traffic_detail),ui_tr(undo?"BACK to undo":"BACK to cancel"));
 }else if(map&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE&&!(c.flags&HUD_PROGRESS)&&!traffic_offer_valid()&&ni_passive_notice_live(now)){
  const char*title=ui_tr(ni_passive_notice.kind==1?"Usual route selected":"Alternative selected");
  if(!c.kind){c.kind=HUD_SYSTEM;copystr(c.title,sizeof(c.title),title);c.ink|=HUD_SUCCESS;}
  else copystr(c.traffic_title,sizeof(c.traffic_title),title);
  c.flags|=HUD_PASSIVE_NOTICE;
  if(ni_passive_notice.kind==0&&ni_passive_notice.display_minutes>0)hud_passive_template(c.traffic_detail,sizeof(c.traffic_detail),ui_tr("Estimated saving: ~%s"),(u32)ni_passive_notice.display_minutes);
 }else{
  hud_traffic_compose(&c,map);
  if(!c.traffic_serial&&!c.traffic_title[0]&&c.kind!=HUD_TRAFFIC){
   hud_parking_compose(&c,map);
   if(!c.parking_serial)hud_stop_compose(&c,map);
   if(!c.parking_serial&&!c.stop_serial)hud_favourite_compose(&c,map);
   if(!c.parking_serial&&!c.stop_serial&&!c.favourite_serial)hud_suggestion_compose(&c,map);
  }
 }
 if(!c.suggestion_serial||hud_suggestion_invited!=c.suggestion_serial)hud_suggestion_invited=0;
 if(!c.parking_serial||hud_parking_invited!=c.parking_serial)hud_parking_invited=0;
 if(!c.stop_serial||hud_stop_invited!=c.stop_serial)hud_stop_invited=0;
 if(!c.favourite_serial||hud_favourite_invited!=c.favourite_serial)hud_favourite_invited=0;
 if(!c.tag[0]&&!c.title[0]&&!c.badge[0]&&!c.flags)c.kind=HUD_NONE;
 /* Persistent slim ETA/ETA+ pill during active navigation when top-left is free. */
 if(!c.kind&&journey){
  c.kind=HUD_JOURNEY;hud_nav_text(&c,z,HUD_JOURNEY,1);
 }
 /* Compose the persistent call in status only when the clock-side pill is not
  * already showing it (full Phone widget or compact call strip underneath). */
 if(status_call){
  c.flags|=HUD_CALL_LINE;
  if(!c.kind)c.kind=HUD_CALL;
 }
 if(map&&rp_active){
  hud_suggestion_invited=hud_parking_invited=hud_stop_invited=hud_favourite_invited=0;
  memzero(&c,sizeof(c));
 }
 hud_kind=c.kind;
 if(c.kind){
  int has_inv=hud_inv_timed_card(&c);
  int y=8,h=27+hud_call_extra(&c)+(c.detail[0]?16:0)+(c.connection[0]?14:0)+(c.feedback[0]?14:0)+
   (c.flags&HUD_KEYS?17:0)+(c.flags&HUD_PROGRESS?7:0)+
   (c.traffic_title[0]?15:0)+(c.traffic_detail[0]?14:0);
  int w=20+width(c.title,c.kind==HUD_TRAFFIC&&has_inv?0:1)+(c.tag[0]?width(c.tag,0)+12:0)+(c.badge[0]?width(c.badge,0)+18:0)+((c.flags&(HUD_WEATHER_ICON|HUD_MSG_TITLE))?19:0);
  int detail_w=width(c.detail,0)+20;
  int connection_w=width(c.connection,0)+20,feedback_w=width(c.feedback,0)+20;
  if(c.flags&HUD_MSG_TITLE)detail_w+=19;
  if(c.flags&HUD_MSG_DETAIL)detail_w+=28;
  if(c.flags&HUD_MSG_CONNECTION)connection_w+=28;
  if(c.flags&HUD_MSG_FEEDBACK)feedback_w+=28;
  int minw=c.flags&HUD_KEYS?282:c.flags&HUD_PROGRESS?174:c.kind==HUD_VOLUME?128:62;
  if(c.flags&HUD_CALL_LINE){
   int cw=width(ui_tr("In call"),0)+width("888:88",0)+32;
   if(w<cw)w=cw;
  }
  if(w<detail_w)w=detail_w;if(w<minw)w=minw;
  if(w<connection_w)w=connection_w;if(w<feedback_w)w=feedback_w;
  int tw=width(c.traffic_title,0)+20;if(w<tw)w=tw;tw=width(c.traffic_detail,0)+20;if(c.traffic_serial&&ni_offer_view_current())tw+=HUD_DIVERSION_GAP+hud_passive_distance_width();if(w<tw)w=tw;
  int invitation_w=0;
  if(has_inv){invitation_w=hud_diversion_line_width(c.kind==HUD_TRAFFIC?c.title:c.traffic_title,c.traffic_hint)+hud_inv_timer_width()+21;if(w<invitation_w)w=invitation_w;}
  int x=8;
  if(pref.top_swap){
   int clock_right=hud_tween[HC_CLOCK].target.box.a?
     hud_tween[HC_CLOCK].target.box.x+hud_tween[HC_CLOCK].target.box.w:8;
   int left=map?clock_right+8:clock_right+HUD_MENU_GAP+hud_menu_title.w+HUD_MENU_GAP;
   int available=W-8-left;
   if(w>available)w=available;
   if(w<28)w=28;
   x=W-8-w;
  }else if(map){
   int clock_left=hud_tween[HC_CLOCK].target.box.a?hud_tween[HC_CLOCK].target.box.x:HUD_CLOCK_X;
   int limit=(clock_left<HUD_CLOCK_X?clock_left:HUD_CLOCK_X)-16;
   if(w>limit)w=limit;
  }
  else{
   int left=HUD_MENU_TITLE_X+hud_menu_title.w+HUD_MENU_GAP;
   struct HudBox clock=hud_tween[HC_CLOCK].target.box;
   int right=(clock.a?clock.x:HUD_CLOCK_X+50)-HUD_MENU_GAP;
   if(w>right-left)w=right-left;
  }
  int invitation_min=c.suggestion_serial?width(ui_tr("Suggested: "),0)+width("…",0)+HUD_DIVERSION_GAP+width(c.traffic_hint,0)+hud_inv_timer_width()+21:invitation_w;
  if(has_inv&&w<invitation_min){c.flags|=HUD_INV_STACKED;h+=14;}
  c.box=hud_box(x,y,w,h);
 }
 const struct HudCard*previous=&hud_tween[HC_STATUS].target;
 if((c.flags&HUD_PROGRESS)&&(!previous->box.a||!(previous->flags&HUD_PROGRESS)))hud_progress_at=now;
 hud_prepare_status_layout(&c,now,hud_status_pose(now).a>0);
 hud_set_card(HC_STATUS,c,now);
 struct HudBox b=hud_status_pose(now);
 nav_card_x=b.x;nav_card_y=b.y;nav_card_w=b.a?b.w:0;nav_card_h=b.h;
 hud_status_frame_at=now;
}

enum {HUD_ROAD_NAME_MS=4000};
static char hud_last_road[113];
static int hud_road_live;
static u32 hud_road_at;
static int hud_speed_over,hud_speed_from;
static u32 hud_speed_at;
static int hud_confirmed_limit(void){
 return roadctx.valid&&roadctx.speed>0&&!(roadctx.speed_flags&(1|4|8));
}
static int hud_is_overspeed(void){
 if(!gps.fix||!hud_confirmed_limit())return 0;
 if(roadctx.speed_flags&2)return gps.mph10>roadctx.speed*10;
 return (long long)gps.mph10*160934>=(long long)roadctx.speed*1000000+1;
}
static int hud_speed_red(u32 now){
 u32 age=now-hud_speed_at;
 if(age<360u)return hud_lerp(hud_speed_from,hud_speed_over?256:0,hud_ease(age,360));
 if(!hud_speed_over)return 0;
 /* Slow eased pulse, rim only, with no hard flashes. */
 u32 t=(age-360u)%1800u;
 return 256-hud_ease(t<=900u?t:1800u-t,900)*210/256;
}
static int hud_camera_over=0,hud_camera_from=0;
static u32 hud_camera_at=0;
static struct {
 int valid,mode; /* 1=approach (drains), 2=average zone (fills) */
 u32 cam_id,from_q16,target_q16,at;
} hud_camera_bar;
static int hud_camera_red(u32 now){
 u32 age=now-hud_camera_at;
 if(age<360u)return hud_lerp(hud_camera_from,hud_camera_over?256:0,hud_ease(age,360));
 if(!hud_camera_over)return 0;
 u32 t=(age-360u)%1800u;
 return 256-hud_ease(t<=900u?t:1800u-t,900)*210/256;
}
static u32 hud_camera_bar_fraction(u32 now){
 if(!hud_camera_bar.valid)return 0;
 return (u32)hud_lerp((int)hud_camera_bar.from_q16,(int)hud_camera_bar.target_q16,hud_ease(now-hud_camera_bar.at,320));
}
static void hud_handoff_status_from_box(struct HudBox from,u32 now){
 struct HudTween*t=&hud_tween[HC_STATUS];
 if(!t->target.box.a||!from.a)return;
 t->seen=1;
 t->from=from;
 t->position_at=now;
 memzero(&t->previous,sizeof(t->previous));
 t->content_at=now;
 t->fast_content_at=now;
}
static void hud_camera_bar_update(int active,u32 now){
 if(!active){
  if(!hud_tween[HC_ROAD].seen||hud_pose(&hud_tween[HC_ROAD],now).a==0)hud_camera_bar.valid=0;
  return;
 }
 int mode=camera_average?2:1;
 u32 target=0;
 if(camera_average){
  u32 total=camera_average_m+camera_distance;
  target=total?hud_playback_ratio(camera_average_m,total):0;
 }else{
  u32 span=camera_warn_span_m?camera_warn_span_m:600u;
  u32 d=camera_distance>span?span:camera_distance;
  target=hud_playback_ratio(d,span);
 }
 if(!hud_camera_bar.valid||hud_camera_bar.cam_id!=camera_current.id||hud_camera_bar.mode!=mode){
  hud_camera_bar.valid=1;hud_camera_bar.mode=mode;hud_camera_bar.cam_id=camera_current.id;
  hud_camera_bar.from_q16=target;hud_camera_bar.target_q16=target;hud_camera_bar.at=now-320u;
 }else if(target!=hud_camera_bar.target_q16){
  hud_camera_bar.from_q16=hud_camera_bar_fraction(now);
  hud_camera_bar.target_q16=target;hud_camera_bar.at=now;
 }
}
static const char* hud_current_road_name(void){
 return gps.fix&&roadctx.valid?roadctx.street:"";
}
static int hud_next_turn_height(void){
 if(nav_next_type==MAN_NONE||nav_man_m>ROUTE_NEXT_SHOW_M||screen!=SCR_MAP||modal!=MOD_NONE)return 0;
 return nav_next_type==MAN_ROUNDABOUT?HUD_TURN_NEXT_RBT_H:HUD_TURN_NEXT_H;
}
static void hud_driver_prepare(u32 now){
 if(ts_active)return;
 struct HudCard speed={0},road={0},road_name={0},turn={0},turn_next={0};
 int suppress=freecam||rp_active;
 int camera=gps.fix&&camera_visible&&!suppress;
 int show_speed=gps.fix&&!suppress;
 const char*name=hud_current_road_name();
 if(gps.fix&&roadctx.valid&&!streq(name,hud_last_road)){
  copystr(hud_last_road,sizeof(hud_last_road),name);hud_road_at=now;hud_road_live=name[0]!=0;
 }
 if(now-hud_road_at>=HUD_ROAD_NAME_MS)hud_road_live=0;
 int max_w=W-2*(HUD_BOTTOM_MARGIN+HUD_SIDE_W+HUD_BOTTOM_GAP);
 int sign_w=0,sign_h=0;
 int show_sign=!suppress&&!camera&&lg_signboard_prepare(now,&road,max_w,&sign_w,&sign_h);
 /* Active signboard suppresses the road name pill; speed camera replaces both. */
 int show_name=!suppress&&!camera&&!show_sign&&name[0]&&hud_road_live;
 if(show_name){
  // The name has its own tween. Its vertical offset is relative to the plate's bottom.
  road_name.box=hud_box(0,-23,1,1);
  copystr(road_name.title,sizeof(road_name.title),name);
 }
 int over=show_speed&&hud_is_overspeed();
 if(over!=hud_speed_over){hud_speed_from=hud_speed_red(now);hud_speed_over=over;hud_speed_at=now;}
 int cam_over=camera&&camera_is_overspeed();
 if(cam_over!=hud_camera_over){hud_camera_from=hud_camera_red(now);hud_camera_over=cam_over;hud_camera_at=now;}
 hud_camera_bar_update(camera,now);
 if(show_speed){
  speed.box=hud_box(pref.bottom_swap?HUD_TURN_X:HUD_BOTTOM_MARGIN,HUD_BOTTOM_Y,HUD_SIDE_W,43);
  append_int(speed.title,sizeof(speed.title),display_speed());
  append_road_limit(speed.detail,sizeof(speed.detail),&roadctx);
  speed.flags=hud_confirmed_limit();
 }
 if(trip.active&&!trip.paused&&gps.fix&&!suppress&&route_status==R_READY&&nav_man_type!=MAN_NONE&&nav_man_idx>=0){
  turn.box=hud_box(pref.bottom_swap?HUD_BOTTOM_MARGIN:HUD_TURN_X,HUD_BOTTOM_Y,HUD_SIDE_W,43);turn.kind=nav_man_type;
  turn.flags=region_flags&4;turn.value=nav_man_exit;
  append_nav_distance(turn.title,sizeof(turn.title),nav_man_m);
  copystr(turn.detail,sizeof(turn.detail),nav_man_text());
  int next_h=hud_next_turn_height();
  if(next_h){
   int is_rbt=nav_next_type==MAN_ROUNDABOUT;
   turn_next.box=hud_box(turn.box.x,HUD_BOTTOM_Y-HUD_TURN_NEXT_GAP-next_h,HUD_SIDE_W,next_h);
   turn_next.kind=nav_next_type;turn_next.flags=region_flags&4;turn_next.value=nav_next_exit;
   const char*then_word=ui_tr("Then");
   char combined[96];copystr(combined,sizeof(combined),then_word);
   if(nav_next_m>=70u){
    appendstr(combined,sizeof(combined)," ");append_nav_distance(combined,sizeof(combined),nav_next_m);
   }
   copystr(turn_next.title,sizeof(turn_next.title),width(combined,0)<=HUD_SIDE_W-53?combined:then_word);
   if(is_rbt){
    if(nav_next_exit>0&&nav_next_exit<100){
     copystr(turn_next.detail,sizeof(turn_next.detail),ui_tr("Take exit "));
     append_int(turn_next.detail,sizeof(turn_next.detail),nav_next_exit);
    }else copystr(turn_next.detail,sizeof(turn_next.detail),ui_tr("Roundabout"));
   }
  }
 }
 if(camera||show_sign||show_name){
  int w=show_name?width(name,1)+2*HUD_ROAD_PAD:(show_sign?sign_w:0);
  int h=show_sign?sign_h:29;
  if(camera){
   road.kind=camera_current.kind>=1&&camera_current.kind<=3?(int)camera_current.kind:1;
   road.flags=(camera_average?1:0)|(cam_over?2:0);
   road.ink=camera_alert_colour();
   camera_title_text(road.title,sizeof(road.title));
   camera_limit_text(road.detail,sizeof(road.detail));
   camera_distance_text(road.badge,sizeof(road.badge));
   int title_face=camera_average?1:0;
   int row1_w=2*HUD_CAMERA_PAD+HUD_CAMERA_ICON_W+HUD_CAMERA_GAP+width(road.title,title_face)+HUD_CAMERA_DIST_GAP+width(road.badge,0);
   if(title_face&&row1_w>max_w){
    title_face=0;
    row1_w=2*HUD_CAMERA_PAD+HUD_CAMERA_ICON_W+HUD_CAMERA_GAP+width(road.title,0)+HUD_CAMERA_DIST_GAP+width(road.badge,0);
   }
   road.value=title_face;
   int camera_w=row1_w;
   if(road.detail[0]){
    int row2_w=2*HUD_CAMERA_PAD+HUD_CAMERA_ICON_W+HUD_CAMERA_GAP+width(road.detail,0);
    if(row2_w>camera_w)camera_w=row2_w;
   }
   if(camera_w<124)camera_w=124;
   if(camera_w>w)w=camera_w;
   h=43;
  }
  if(w>max_w)w=max_w;
  road.box=hud_box((W-w)/2,HUD_BOTTOM_Y+43-h,w,h);
 }
 hud_set_card(HC_SPEED,speed,now);hud_set_card(HC_ROAD,road,now);hud_set_card(HC_TURN,turn,now);
 hud_set_card(HC_TURN_NEXT,turn_next,now);hud_set_card(HC_ROAD_NAME,road_name,now);
 lg_hud_prepare(now);
}

static void hud_rect_ink(int x,int y,int w,int h,u16 ink){
 for(int j=0;j<h;j++)for(int i=0;i<w;i++)blend_pixel(x+i,y+j,ink,15);
}
static void hud_play_triangle(int x,int y,int direction,u16 ink){
 for(int j=-5;j<=5;j++)for(int i=0;i<8;i++){
  int a=0;
  for(int yy=-3;yy<=3;yy+=2)for(int xx=-3;xx<=3;xx+=2){
   int v=j*8+yy;if(v<0)v=-v;
   a+=v*7<=5*(56-i*8-xx);
  }
  if(a)blend_pixel(x+i*direction,y+j,ink,(a*15+8)>>4);
 }
}
static void hud_draw_turn(int x,int y,const struct HudCard*c){
 int t=c->kind,idx=0,mirror=0;
 if(t==MAN_ROUNDABOUT){idx=4;mirror=!c->flags;}
 else if(t==MAN_UTURN){idx=3;mirror=!c->flags;}
 else{
  mirror=t==MAN_LEFT||t==MAN_SLIGHT_LEFT||t==MAN_SHARP_LEFT;
  idx=t==MAN_SLIGHT_LEFT||t==MAN_SLIGHT_RIGHT?1:t==MAN_SHARP_LEFT||t==MAN_SHARP_RIGHT?2:0;
 }
 for(int j=0;j<HUD_TURN_ICON;j++)for(int i=0;i<HUD_TURN_ICON;i++){
  int a=hud_turn_masks[idx][j*HUD_TURN_ICON+(mirror?HUD_TURN_ICON-1-i:i)];
  if(a)blend_pixel(x-HUD_TURN_ICON/2+i,y-HUD_TURN_ICON/2+j,C_CYAN,a);
 }
 if(t==MAN_ROUNDABOUT&&c->value>0&&c->value<100){
  char b[4]="";append_int(b,sizeof(b),c->value);compact_center(x,y-10,17,c->value>=10?0:1,b,C_WHITE);
 }
}
static void hud_draw_turn_small(int x,int y,const struct HudCard*c){
 int t=c->kind,idx=0,mirror=0;
 if(t==MAN_ROUNDABOUT){idx=4;mirror=!c->flags;}
 else if(t==MAN_UTURN){idx=3;mirror=!c->flags;}
 else{
  mirror=t==MAN_LEFT||t==MAN_SLIGHT_LEFT||t==MAN_SHARP_LEFT;
  idx=t==MAN_SLIGHT_LEFT||t==MAN_SLIGHT_RIGHT?1:t==MAN_SHARP_LEFT||t==MAN_SHARP_RIGHT?2:0;
 }
 for(int j=0;j<HUD_TURN_SMALL_ICON;j++)for(int i=0;i<HUD_TURN_SMALL_ICON;i++){
  int a=hud_turn_small_masks[idx][j*HUD_TURN_SMALL_ICON+(mirror?HUD_TURN_SMALL_ICON-1-i:i)];
  if(a)blend_pixel(x-HUD_TURN_SMALL_ICON/2+i,y-HUD_TURN_SMALL_ICON/2+j,C_CYAN,a);
 }
}
static void hud_draw_transport(int x,int w,int y,u32 now,int playing,int play_fade){
 int previous_x=x+w/4,play_x=x+w/2,next_x=x+3*w/4;
 u16 previous_ink=C_MUTED,next_ink=C_MUTED;
 if(bt_control_mode&&bt_controls_available()&&hud_pulse_live(&bt_transport_press,now)){
  enum {PRESS_RISE_MS=45,PRESS_HOLD_MS=140};
  u32 age=now-bt_transport_press.changed;
  int glow=hud_ease(age,PRESS_RISE_MS)>>4;
  if(age>PRESS_HOLD_MS)glow-=hud_ease(age-PRESS_HOLD_MS,BT_PRESS_MS-PRESS_HOLD_MS)>>4;
  int button=bt_transport_press.kind;
  int selected_x=button==BT_TRANSPORT_PREVIOUS?previous_x:button==BT_TRANSPORT_NEXT?next_x:play_x;
  round_rect(selected_x-22,y-7,44,15,5,C_CYAN,(glow+1)/2);
  if(button==BT_TRANSPORT_PREVIOUS)previous_ink=hud_mix16(C_MUTED,C_WHITE,glow);
  if(button==BT_TRANSPORT_NEXT)next_ink=hud_mix16(C_MUTED,C_WHITE,glow);
 }
 hud_rect_ink(previous_x-6,y-4,2,9,previous_ink);
 hud_play_triangle(previous_x+3,y,-1,previous_ink);
 int row_alpha=hud_ink_alpha;
 hud_ink_alpha=(row_alpha*play_fade+128)>>8;
 if(playing){
  hud_rect_ink(play_x-4,y-4,2,9,C_WHITE);
  hud_rect_ink(play_x+2,y-4,2,9,C_WHITE);
 }else hud_play_triangle(play_x-4,y,1,C_WHITE);
 hud_ink_alpha=row_alpha;
 hud_play_triangle(next_x-4,y,1,next_ink);
 hud_rect_ink(next_x+5,y-4,2,9,next_ink);
}
static int hud_status_ink(int alpha,int fade){return (alpha*fade+128)>>8;}
static int hud_status_row_ink(int alpha,int room){
 return hud_status_ink(alpha,hud_ease(room>0?(u32)room:0,3));
}
static void hud_draw_passive_detail(int x,int y,int w,const char*detail){
 char dist[48],benefit[112];hud_passive_distance(dist,sizeof(dist),ni_offer_view.remaining_m);copystr(benefit,sizeof(benefit),detail);
 int dw=width(dist,0),room=w-dw-HUD_DIVERSION_GAP,rtl=ui_language_rtl();
 if(room<0){compact_fit(x,y,w,0,dist,C_MUTED);return;}
 if(width(benefit,0)>room)hud_passive_benefit(benefit,sizeof(benefit),1);
 /* A signed numeric fallback preserves the comparison when a long localized
  * phrase cannot fit beside the distance (e.g. compact GPS HUD). */
 if(width(benefit,0)>room&&ni_offer_view.delta_known){s32 minutes=ni_offer_display_minutes();
  if(!minutes)copystr(benefit,sizeof(benefit),ui_tr("Similar journey time"));
  else{char dur[32];hud_passive_duration(dur,sizeof(dur),(u32)(minutes<0?-minutes:minutes));copystr(benefit,sizeof(benefit),minutes<0?"+~":"−~");appendstr(benefit,sizeof(benefit),dur);}
 }
 compact_fit(x+(rtl?dw+HUD_DIVERSION_GAP:0),y,room,0,benefit,ni_offer_view.delta_known&&ni_offer_display_minutes()>0?hud_status_colour(HUD_SUCCESS,C_WHITE):C_MUTED);
 compact_fit(x+(rtl?0:w-dw),y,dw,0,dist,C_MUTED);
}
static void hud_loading_sweep(int x,int y,int track,u32 now){
 int travel=track-28;if(travel<1)return;
 u32 p=((now-hud_progress_at)/22u)%(u32)(travel*2);
 int off=p<=(u32)travel?(int)p:2*travel-(int)p;
 hud_rect_ink(x+off,y,28,2,C_CYAN);
}
/* Speech bubble, drawn with the same opacity and clip as the row. */
static void hud_message_icon(int x,int y){
 hud_rect_ink(x+2,y,10,10,C_CYAN);hud_rect_ink(x,y+2,14,6,C_CYAN);
 hud_rect_ink(x+1,y+1,12,8,C_CYAN);
 for(int i=0;i<3;i++)hud_rect_ink(x+2,y+10+i,4-i,1,C_CYAN);
 for(int i=0;i<3;i++)hud_rect_ink(x+3+3*i,y+4,2,2,C_BG);
}
static void hud_message_row(int x,int y,int w,const struct HudCard*c,const char*line){
 if(w<19)return;
 hud_message_icon(x,y);x+=19;w-=19;
 char sender[64];unsigned n=c->message_prefix;
 if(n>=sizeof(sender)||n>slen(line))return;
 for(unsigned i=0;i<n;i++)sender[i]=line[i];
 sender[n]=0;
 int sw=width(sender,0),limit=line[n]?w*2/5:w;
 if(sw>limit)sw=limit;
 if(sw>0)compact_fit(x,y,sw,0,sender,C_CYAN);
 if(line[n]&&w>sw+12){
  hud_rect_ink(x+sw+5,y+1,1,10,C_BORDER);
  compact_fit(x+sw+11,y,w-sw-11,0,line+n,C_WHITE);
 }
}
static void hud_draw_status(struct HudBox b,const struct HudCard*c,u32 now){
 const struct HudTween*t=&hud_tween[HC_STATUS];
 const struct HudCard*old=&t->previous,*next=&t->target;
 u32 age=now-t->content_at;
 int phase=age<95u?256-hud_ease(age,95):hud_ease(age-95u,125);
 int q=hud_ease(now-hud_status_layout.at,320),layout[HUD_STATUS_LAYOUT_COUNT];
 for(int i=0;i<HUD_STATUS_LAYOUT_COUNT;i++)layout[i]=hud_status_offset(i,q);
 int full=(16*b.a+128)>>8,fade=hud_status_ink(full,phase);
 int x=b.x,y=b.y,w=b.w,bottom=y+b.h,badge=c->badge[0]?width(c->badge,0)+17:0,tx=x+10;
 if((c->flags&HUD_CALL_LINE)&&handset.state==CALL_ACTIVE){
  char duration[16];call_time(duration);
  const char*label=ui_tr("In call");
  int timer=width(duration,0),tw=width(label,0),room=w-32-timer;
  if(tw>room)tw=room;
  if(tw>0){
   int start=x+10,cy=y+7;
   hud_ink_alpha=((old->flags^next->flags)&HUD_CALL_LINE)?fade:full;
   compact_fit(start,cy,tw,0,label,C_CYAN);
   hud_rect_ink(start+tw+5,cy+1,1,11,C_BORDER);
   compact_fit(start+tw+12,cy,timer,0,duration,C_WHITE);
  }
  if(c->kind==HUD_CALL)return;
 }
 int title_y=y+layout[HUD_STATUS_TITLE],small_y=title_y+2;
 int end=x+w-9-badge;
 hud_ink_alpha=streq(old->tag,next->tag)&&streq(old->title,next->title)&&((old->ink^next->ink)&3)==0?full:fade;
 if(c->tag[0]){
  int tw=width(c->tag,0);
  compact_fit(tx,small_y,tw,0,c->tag,C_CYAN);tx+=tw;
  if(c->title[0]){hud_rect_ink(tx+5,small_y+1,1,11,C_BORDER);tx+=12;}
 }
 int live=next->traffic_serial&&next->traffic_serial==traffic_offer_serial&&traffic_offer_valid()&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE;
 int current=live&&c->traffic_serial==next->traffic_serial;
 struct SavedPlace suggested;
 int suggestion_live=next->suggestion_serial&&next->suggestion_serial==mob_suggest_serial&&hud_inv_remaining(HUD_INV_SUGGESTION,now)&&suggested_place(&suggested)&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE;
 int suggestion_current=suggestion_live&&c->suggestion_serial==next->suggestion_serial;
 if(suggestion_current){char title[193];hud_suggestion_title(title,sizeof(title),&suggested);suggestion_current=streq(c->kind==HUD_TRAFFIC?c->title:c->traffic_title,title);}
 int parking_live=next->parking_serial&&next->parking_serial==ml_park_serial&&hud_inv_remaining(HUD_INV_PARKING,now)&&ml_park_valid&&trip.active&&route_status==R_READY&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE;
 int parking_current=parking_live&&c->parking_serial==next->parking_serial;
 int stop_live=next->stop_serial&&next->stop_serial==ml_stop_serial&&hud_inv_remaining(HUD_INV_STOP,now)&&ml_stop_valid&&trip.active&&trip.count==1&&route_status==R_READY&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE;
 int stop_current=stop_live&&c->stop_serial==next->stop_serial;
 int favourite_current=next->favourite_serial&&next->favourite_serial==ni_favourite_serial&&c->favourite_serial==next->favourite_serial&&ni_favourite_valid&&frequent_current(ni_favourite_point,now)&&hud_inv_remaining(HUD_INV_FAVOURITE,now)&&screen==SCR_MAP&&!freecam&&modal==MOD_NONE;
 int inv_current=suggestion_current||parking_current||stop_current||favourite_current;
 int inv_kind=suggestion_current?HUD_INV_SUGGESTION:parking_current?HUD_INV_PARKING:favourite_current?HUD_INV_FAVOURITE:HUD_INV_STOP;
 int any_inv=hud_inv_timed_card(c);
 int notice_current=!(c->flags&HUD_PASSIVE_NOTICE)||((next->flags&HUD_PASSIVE_NOTICE)&&ni_passive_notice_live(now));
 int passive_current=current&&ni_offer_view_current();
 if(c->kind==HUD_TRAFFIC&&any_inv){
  if(inv_current)hud_draw_invitation_line(tx,small_y,end-tx,c->title,inv_kind,now,c->flags&HUD_INV_STACKED,layout[HUD_STATUS_BODY]-(small_y-y));
 }else{
  if(c->flags&HUD_MSG_TITLE){hud_message_icon(tx,title_y+2);tx+=19;}
  if(c->flags&HUD_WEATHER_ICON){
   lw_draw_icon(tx,title_y+1,lw_banner_icon_cond(),hud_ink_alpha);
   tx+=19;
  }
  if((c->kind!=HUD_TRAFFIC||!c->traffic_serial||current)&&(!(c->flags&HUD_PASSIVE_NOTICE)||c->traffic_title[0]||notice_current))compact_fit(tx,title_y,end-tx,1,c->title,hud_status_colour(c->ink&3,c->flags&(HUD_PROGRESS|HUD_MSG_TITLE)?C_CYAN:C_WHITE));
 }
 if(badge){
  hud_ink_alpha=streq(old->badge,next->badge)?full:fade;
  int right=x+w-8;
  hud_rect_ink(right-badge+4,small_y+1,1,11,C_BORDER);
  compact_fit(right-badge+12,small_y,badge-10,0,c->badge,C_CYAN);
 }
 const struct {const char*from,*to,*text;u16 ink;int same_colour;} lines[]={
  {old->detail,next->detail,c->detail,hud_status_colour((c->ink>>2)&3,C_MUTED),((old->ink^next->ink)&12)==0},
  {old->connection,next->connection,c->connection,hud_status_colour((c->ink>>4)&3,C_CYAN),((old->ink^next->ink)&48)==0},
  {old->feedback,next->feedback,c->feedback,hud_status_colour((c->ink>>6)&3,C_WHITE),((old->ink^next->ink)&192)==0},
 };
 // Reserve space gradually so existing rows move as neighbours arrive or leave.
 for(unsigned i=0;i<sizeof(lines)/sizeof(lines[0]);i++){
  int id=HUD_STATUS_DETAIL+(int)i;
  int height=layout[id],row=y+hud_status_row_top(layout,id);
  if(lines[i].text[0]){
   int room=bottom-row-13;
   if(room>height-11)room=height-11;
   hud_ink_alpha=hud_status_row_ink(streq(lines[i].from,lines[i].to)&&lines[i].same_colour?full:fade,room);
   if(hud_ink_alpha){
    if(c->flags&(HUD_MSG_DETAIL<<i))hud_message_row(x+10,row-2,w-20,c,lines[i].text);
    else if(!i&&(c->flags&HUD_MSG_TITLE)){if(w>39)compact_fit(x+29,row-2,w-39,0,c->detail,C_WHITE);}
    else compact_fit(x+10,row-2,w-20,0,lines[i].text,lines[i].ink);
   }
  }
 }
 int changed_flags=old->flags^next->flags;
 if(c->flags&HUD_KEYS){
  int row=y+hud_status_row_top(layout,HUD_STATUS_TRANSPORT);
  int room=bottom-row-14;
  if(room>layout[HUD_STATUS_TRANSPORT]-14)room=layout[HUD_STATUS_TRANSPORT]-14;
  hud_ink_alpha=hud_status_row_ink(changed_flags&HUD_KEYS?fade:full,room);
  if(hud_ink_alpha){
   int controls_alpha=hud_ink_alpha;
   if(c->flags&HUD_PLAYBACK){
    hud_ink_alpha=hud_status_ink(controls_alpha,changed_flags&HUD_PLAYBACK?phase:256);
    hud_draw_playback(x+10,row-3,w-20,now);hud_ink_alpha=controls_alpha;
   }else hud_rect_ink(x+9,row-3,w-18,1,C_BORDER);
   int play_fade=!(changed_flags&HUD_KEYS)&&old->value!=next->value?phase:256;
   hud_draw_transport(x,w,row+8,now,c->value,play_fade);
  }
 }
 int row=y+hud_status_row_top(layout,HUD_STATUS_TRAFFIC_TITLE);
 /* Passive choices use a headline and a benefit/distance row below media.
  * Historical warnings retain the existing explanatory row. */
 const char*traffic_lines[]={c->traffic_title,c->traffic_detail};
 const char*traffic_old[]={old->traffic_title,old->traffic_detail};
 const char*traffic_next[]={next->traffic_title,next->traffic_detail};
 for(int i=0;i<2;i++){
  int height=layout[HUD_STATUS_TRAFFIC_TITLE+i],room=bottom-row-12;
  if(room>height-11)room=height-11;
  if(traffic_lines[i][0]&&notice_current&&(!c->traffic_serial||current)&&(!c->suggestion_serial||suggestion_current)&&(!c->parking_serial||parking_current)&&(!c->stop_serial||stop_current)&&(!c->favourite_serial||favourite_current)){
   hud_ink_alpha=hud_status_row_ink(streq(traffic_old[i],traffic_next[i])?full:fade,room);
   if(hud_ink_alpha){
    if(i==0&&inv_current)hud_draw_invitation_line(x+10,row-2,w-20,traffic_lines[i],inv_kind,now,c->flags&HUD_INV_STACKED,height+2<bottom-row+2?height+2:bottom-row+2);
    else if(i==1&&passive_current)hud_draw_passive_detail(x+10,row-2,w-20,next->traffic_detail);
    else compact_fit(x+10,row-2,w-20,0,traffic_lines[i],i==0?((c->flags&HUD_PASSIVE_NOTICE)||(current&&ml_offer_kind==1)?hud_status_colour(HUD_SUCCESS,C_WHITE):C_WARN):C_MUTED);
    if(i==1&&hud_ink_alpha>=8&&ni_action_live(now)&&streq(traffic_lines[i],next->traffic_detail)&&
     streq(traffic_lines[i],ui_tr(ni_undo_live(now)?"BACK to undo":"BACK to cancel"))&&width(traffic_lines[i],0)<=w-20){ni_action_drawn=ni_action_serial;ni_action_drawn_kind=ni_undo_live(now)?2:1;}
   }
  }
  row+=height;
 }
 if(c->flags&HUD_PROGRESS){
  int track=w-20;if(track<8)return;
  hud_ink_alpha=hud_status_row_ink(changed_flags&HUD_PROGRESS?fade:full,bottom-row-5);
  int py=b.y+b.h-5;
  hud_rect_ink(x+10,py,track,2,C_BORDER);
  if(c->flags&HUD_PROGRESS_FILL){
   int v=c->value<0?0:c->value>256?256:c->value;
   int fw=(track*v+128)>>8;if(fw<4&&v>0)fw=4;if(fw>track)fw=track;
   if(fw>0)hud_rect_ink(x+10,py,fw,2,C_CYAN);
  }else{
   hud_loading_sweep(x+10,py,track,now);
  }
 }
}
/* Render outgoing HC_STATUS text fading out inside a morphing rp_pill box
 * during the 0..95 ms handoff so there is never a hard cut or double glass. */
static void hud_draw_status_handoff_out(struct HudBox b,const struct HudCard*c,int ink_a){
 if(ink_a<=0||!c->kind)return;
 int old_a=hud_ink_alpha;hud_ink_alpha=ink_a;
 int x=b.x,y=b.y,w=b.w,badge=c->badge[0]?width(c->badge,0)+17:0,tx=x+10,end=x+w-9-badge;
 int title_y=y+5,small_y=title_y+2;
 if(c->tag[0]){
  int tw=width(c->tag,0);
  compact_fit(tx,small_y,tw,0,c->tag,C_CYAN);tx+=tw;
  if(c->title[0]){hud_rect_ink(tx+5,small_y+1,1,11,C_BORDER);tx+=12;}
 }
 if(c->flags&HUD_MSG_TITLE){hud_message_icon(tx,title_y+2);tx+=19;}
 if(c->flags&HUD_WEATHER_ICON){lw_draw_icon(tx,title_y+1,lw_banner_icon_cond(),ink_a);tx+=19;}
 if(c->title[0]&&end>tx){
  int face=(c->kind==HUD_TRAFFIC&&(c->traffic_serial||c->suggestion_serial||c->parking_serial||c->stop_serial||c->favourite_serial))?0:1;
  compact_fit(tx,face?title_y:small_y,end-tx,face,c->title,hud_status_colour(c->ink&3,c->flags&(HUD_PROGRESS|HUD_MSG_TITLE)?C_CYAN:C_WHITE));
 }
 if(badge){
  int right=x+w-8;
  hud_rect_ink(right-badge+4,small_y+1,1,11,C_BORDER);
  compact_fit(right-badge+12,small_y,badge-10,0,c->badge,C_CYAN);
 }
 if(c->detail[0]&&b.h>=36&&(c->flags&HUD_MSG_DETAIL))hud_message_row(x+10,y+23,w-20,c,c->detail);
 else if(c->detail[0]&&b.h>=36&&(c->flags&HUD_MSG_TITLE)){if(w>39)compact_fit(x+29,y+23,w-39,0,c->detail,C_WHITE);}
 else if(c->detail[0]&&b.h>=36)compact_fit(x+10,y+23,w-20,0,c->detail,hud_status_colour((c->ink>>2)&3,C_MUTED));
 hud_ink_alpha=old_a;
}
static void hud_draw_camera_icon(int ox,int oy,int kind,int over,u16 ink){
 int icon=kind>=1&&kind<=3?kind-1:0;
 u16 red=theme_resolved?rgb(255,96,96):rgb(212,40,52);
 for(int j=0;j<14;j++)for(int i=0;i<14;i++){
  int at=j*14+i;
  int a=cam_hud_coverage[icon][at];
  if(a)blend_pixel(ox+i,oy+j,ink,(a*hud_ink_alpha+8)>>4);
  if(icon==1){
   int ra=cam_hud_coverage[3][at];
   if(ra)blend_pixel(ox+i,oy+j,over?ink:red,(ra*hud_ink_alpha+8)>>4);
  }
 }
}
static void hud_draw_camera(struct HudBox b,const struct HudCard*c,const struct HudTween*t,int shift,u32 now){
 int x=b.x,w=b.w,rtl=ui_language_rtl();
 int has_detail=c->detail[0]!=0;
 int over=(c->flags&2)!=0;
 int avg=(c->flags&1)!=0;
 int title_face=c->value?1:0;
 int full_alpha=(16*b.a+128)>>8;
 int fade_alpha=hud_ink_alpha;
 int same_head=t->previous.kind==t->target.kind&&t->previous.flags==t->target.flags&&
  t->previous.ink==t->target.ink&&t->previous.value==t->target.value&&
  streq(t->previous.title,t->target.title);
 int head_shift=same_head?0:shift;
 int head_alpha=same_head?full_alpha:fade_alpha;
 /* Single-row alerts (e.g. Red light) sit centred above the capsule bar. */
 int row1_off=has_detail?3:10;
 int y1=b.y+row1_off+head_shift;
 int dist_w=width(c->badge,0);
 int inner_w=w-2*HUD_CAMERA_PAD;
 int title_limit=inner_w-HUD_CAMERA_ICON_W-HUD_CAMERA_GAP-HUD_CAMERA_DIST_GAP-dist_w;
 if(title_limit<8)title_limit=8;
 int icon_x=rtl?(x+w-HUD_CAMERA_PAD-HUD_CAMERA_ICON_W):(x+HUD_CAMERA_PAD);
 int title_x=rtl?(x+HUD_CAMERA_PAD+dist_w+HUD_CAMERA_DIST_GAP):(icon_x+HUD_CAMERA_ICON_W+HUD_CAMERA_GAP);
 int dist_x=rtl?(x+HUD_CAMERA_PAD):(x+w-HUD_CAMERA_PAD-dist_w);
 u16 icon_ink=over?C_WARN:C_CYAN;
 u16 title_ink=over?(avg?C_WARN:C_WHITE):(avg?C_CYAN:C_WHITE);
 u16 dist_ink=C_WHITE;
 hud_ink_alpha=head_alpha;
 hud_draw_camera_icon(icon_x,y1+1,c->kind,over,icon_ink);
 int title_y=title_face?y1:(y1+2);
 if(rtl){
  int tw=width(c->title,title_face);if(tw>title_limit)tw=title_limit;
  compact_fit(title_x+title_limit-tw,title_y,title_limit,title_face,c->title,title_ink);
 }else{
  compact_fit(title_x,title_y,title_limit,title_face,c->title,title_ink);
 }
 int same_dist=same_head&&streq(t->previous.badge,t->target.badge);
 hud_ink_alpha=same_dist?full_alpha:fade_alpha;
 compact_fit(dist_x,b.y+row1_off+(same_dist?0:shift)+2,dist_w,0,c->badge,dist_ink);
 if(has_detail){
  int same_det=same_head&&streq(t->previous.detail,t->target.detail);
  hud_ink_alpha=same_det?full_alpha:fade_alpha;
  int det_limit=inner_w-HUD_CAMERA_ICON_W-HUD_CAMERA_GAP;
  int det_x=rtl?(x+HUD_CAMERA_PAD):(icon_x+HUD_CAMERA_ICON_W+HUD_CAMERA_GAP);
  int det_y=b.y+20+(same_det?0:shift);
  u16 det_ink=over?C_WARN:C_MUTED;
  if(rtl){
   int dw=width(c->detail,0);if(dw>det_limit)dw=det_limit;
   compact_fit(det_x+det_limit-dw,det_y,det_limit,0,c->detail,det_ink);
  }else{
   compact_fit(det_x,det_y,det_limit,0,c->detail,det_ink);
  }
 }
 /* BT-CTRL-style 3 px antialiased capsule progress bar. */
 int track=w-20;
 if(track>=24&&hud_camera_bar.valid){
  hud_ink_alpha=full_alpha;
  int bar_y=b.y+b.h-7;
  hud_playback_strip(x+10,bar_y,track*256,C_BORDER);
  int fill_q8=(int)((hud_camera_bar_fraction(now)*(u32)track)>>8);
  if(fill_q8>0){
   if(rtl){
    int fill_px=(fill_q8+255)>>8;
    hud_playback_strip(x+10+track-fill_px,bar_y,fill_q8,over?C_WARN:C_CYAN);
   }else{
    hud_playback_strip(x+10,bar_y,fill_q8,over?C_WARN:C_CYAN);
   }
  }
 }
 hud_ink_alpha=fade_alpha;
}
/* Keep actual speed on the outside and the speed-limit inset on the inside.
 * Use the animated box position so the contents mirror on either side. */
struct HudSpeedLayout {int speed_x,limit_x;};
static struct HudSpeedLayout hud_speed_content_layout(struct HudBox b){
 int left=b.x+b.w/2<W/2;
 int inner_offset=(b.w-54)/2;
 return (struct HudSpeedLayout){
  left?b.x+inner_offset:b.x+b.w-inner_offset,
  left?b.x+b.w-54:b.x+6
 };
}
static void hud_draw_speed(struct HudBox b,const struct HudCard*c){
 struct HudSpeedLayout layout=hud_speed_content_layout(b);
 struct HudBox limit={layout.limit_x,b.y+5,48,33,b.a};
 int speed_face=width(c->title,6)<=68?6:5;
 compact_center(layout.speed_x,b.y+(speed_face==6?3:7),68,speed_face,c->title,C_WHITE);

 u16 tint=theme_resolved?rgb(39,52,71):rgb(223,234,246);
 u16 edge=theme_resolved?rgb(119,143,171):rgb(126,148,172);
 if(ap_active(&appearance,theme_resolved)){
  tint=ap_mix(appearance.color[theme_resolved][AP_HUD],C_CYAN,14);
  edge=C_CYAN;
 }
 if(c->flags)edge=theme_resolved?rgb(225,100,110):rgb(187,48,62);
 /* Reuse the frost sampler on the glass already behind the inset. */
 hud_glass_surface_rim(limit,tint,edge,8u,0,2);

 int text_w=limit.w-8,face=5;
 while(face>3&&width(c->detail,face)>text_w)face--;
 int text_y=face==5?2:face==4?5:7;
 compact_center(limit.x+limit.w/2,limit.y+text_y,text_w,face,c->detail,C_WHITE);
}
/* Keep time against the outer screen edge and temperature towards the map,
 * regardless of which side the top HUD clock pill occupies. Use the animated
 * box position so its content follows the correct side during a swap. */
struct HudClockLayout {int time_x,temp_x,divider_x;};
static struct HudClockLayout hud_clock_content_layout(struct HudBox b){
 int left=b.x+b.w/2<W/2;
 return (struct HudClockLayout){
  left?b.x+33:b.x+b.w-33,
  left?b.x+b.w-25:b.x+b.w-93,
  left?b.x+b.w-49:b.x+b.w-69
 };
}
static struct HudClockLayout hud_clock_header_layout(struct HudBox b,int with_seconds){
 if(!with_seconds)return hud_clock_content_layout(b);
 int left=b.x+b.w/2<W/2;
 int divider=left?b.x+89:b.x+b.w-89;
 return (struct HudClockLayout){
  left?b.x+45:b.x+b.w-45,
  left?(divider+1+b.x+b.w-4)/2:(b.x+4+divider)/2,
  divider
 };
}
static void hud_draw_clock_header(struct HudBox b,const struct HudCard*c,
 const char*time_text,int seconds){
 /* Seconds, weather and the divider share a fixed baseline as the body folds. */
 int y=b.y;
 hud_ink_alpha=(16*b.a+128)>>8;
 if(!c->title[0]){
  if(c->kind&&b.w>=60){lw_draw_icon(b.x+7,y+6,(u8)(c->kind-1u),hud_ink_alpha);compact_center(b.x+(b.w+18)/2,y+5,b.w-28,1,c->detail,C_WHITE);}
  else compact_center(b.x+b.w/2,y+5,b.w-12,1,c->detail,C_WHITE);
  return;
 }
 /* Use the same weather and temperature slots, with room for :SS on the
  * outside edge. The glass and its inner edge stay on the animated box. */
 int left=b.x+b.w/2<W/2,extra=seconds?HUD_CLOCK_SECONDS_W:0;
 struct HudBox standard=b;
 standard.w-=extra;
 if(left)standard.x+=extra;
 struct HudClockLayout layout=hud_clock_content_layout(b);
 if(!left){layout.temp_x-=extra;layout.divider_x-=extra;}
 if(c->detail[0]&&standard.w>=99){
  hud_ink_alpha=hud_ink_alpha*hud_ease((u32)(standard.w-99),19)/256;
  if(c->kind&&standard.w>=128){
   int div_x=left?standard.x+67:standard.x+standard.w-69;
   int ix=left?(div_x+7):(standard.x+10);
   int tx=left?(ix+17+(standard.x+standard.w-8-(ix+17))/2):
    (ix+17+(div_x-4-(ix+17))/2);
   lw_draw_icon(ix,y+6,(u8)(c->kind-1u),hud_ink_alpha);
   compact_center(tx,y+6,42,0,c->detail,C_MUTED);
   hud_rect_ink(div_x,y+7,1,12,C_BORDER);
  }else{
   compact_center(layout.temp_x,y+6,44,0,c->detail,C_MUTED);
   hud_rect_ink(layout.divider_x,y+7,1,12,C_BORDER);
  }
 }
 hud_ink_alpha=(16*b.a+128)>>8;
 compact_center(layout.time_x+(left?extra:-extra)/2,b.y+4,58+extra,3,time_text,C_WHITE);
}
static u16 hud_weather_rim_colour(u8 cond){
 if(ap_active(&appearance,theme_resolved)&&cond>=2&&cond<=7)return C_CYAN;
 switch(cond){
 case 3:case 4:return theme_resolved?rgb(72,168,255):rgb(34,126,220); /* rain / heavy rain */
 case 5:case 7:return theme_resolved?rgb(104,226,255):rgb(24,158,216); /* snow / ice */
 case 2:case 6:return theme_resolved?rgb(246,184,64):rgb(214,132,14);   /* fog / storm */
 default:return 0;
 }
}
static void hud_draw_card(int id,u32 now){
 if(id==HC_STATUS){hud_suggestion_invited=hud_parking_invited=hud_stop_invited=hud_favourite_invited=0;ni_action_drawn=0;}
 struct HudTween*t=&hud_tween[id];if(!t->seen)return;
 struct HudBox b=id==HC_STATUS?hud_status_pose(now):hud_pose(t,now);if(b.a<=0)return;
 int alpha,shift;
 const struct HudCard*c=hud_ink_card(t,now,&alpha,&shift);
 int red=id==HC_SPEED?hud_speed_red(now):(id==HC_ROAD&&c->kind!=HUD_ROAD_SIGNBOARD?hud_camera_red(now):0);
 if(id==HC_ROAD&&c->kind==HUD_ROAD_SIGNBOARD)lg_draw_signboard_glass(b,c);
 else if(id==HC_CLOCK&&c->kind){
  u16 accent=hud_weather_rim_colour((u8)(c->kind-1u));
  if(accent)hud_glass_role_accent(b,AP_HUD,accent);
  else hud_glass(b,0);
 }
 else hud_glass(b,red);
 int ox=clip_x,oy=clip_y,or=clip_right,ob=clip_bottom;
 if(b.x+3>clip_x)clip_x=b.x+3;if(b.y+2>clip_y)clip_y=b.y+2;
 if(b.x+b.w-3<clip_right)clip_right=b.x+b.w-3;
 if(b.y+b.h-2<clip_bottom)clip_bottom=b.y+b.h-2;
 hud_ink_alpha=(alpha*b.a+128)>>8;
 int x=b.x,y=b.y+shift,w=b.w;
 switch(id){
 case HC_STATUS:hud_draw_status(b,c,now);break;
 case HC_CLOCK:{
  if(t->target.value>GPS_HUD_MIN||b.h>GPS_HUD_MIN_H)gps_hud_draw(b,c,t);
  else hud_draw_clock_header(b,&t->target,t->target.title,t->target.value==GPS_HUD_MIN);
  break;
 }
 case HC_SPEED:hud_draw_speed(b,c);break;
 case HC_ROAD:{
  if(c->kind==HUD_ROAD_SIGNBOARD){
   lg_draw_signboard_content(b,c,shift);
  }else if(c->kind){
   hud_draw_camera(b,c,t,shift,now);
  }else{
   struct HudTween*nt=&hud_tween[HC_ROAD_NAME];
   struct HudBox np=hud_pose(nt,now);
   int name_alpha,name_shift;
   const struct HudCard*nc=hud_ink_card(nt,now,&name_alpha,&name_shift);
   int name_y=b.y+b.h+np.y+name_shift;
   name_alpha=(name_alpha*(np.a<b.a?np.a:b.a)+128)>>8;
   hud_ink_alpha=name_alpha;
   if(name_alpha)compact_center(x+w/2,name_y,w-2*HUD_ROAD_PAD,1,nc->title,C_WHITE);
  }
  break;
 }
 case HC_TURN:
  hud_draw_turn(x+23,y+21,c);
  compact_fit(x+46,y+4,w-53,1,c->title,C_WHITE);
  compact_fit(x+46,y+23,w-53,0,c->detail,C_MUTED);break;
 case HC_TURN_NEXT:
  if(c->kind==MAN_ROUNDABOUT){
   hud_draw_turn(x+23,y+b.h/2,c);
   if(c->detail[0]){
    compact_fit(x+46,y+6,w-53,0,c->title,C_WHITE);
    compact_fit(x+46,y+23,w-53,0,c->detail,C_MUTED);
   }else compact_fit(x+46,y+(b.h-14)/2,w-53,0,c->title,C_WHITE);
  }else{
   hud_draw_turn_small(x+23,y+b.h/2,c);
   compact_fit(x+46,y+(b.h-14)/2,w-53,0,c->title,C_WHITE);
  }
  break;
 }
 hud_ink_alpha=16;clip_x=ox;clip_y=oy;clip_right=or;clip_bottom=ob;
}
static void hud_draw_all(u32 now,int map){
 if(map){hud_draw_card(HC_SPEED,now);hud_draw_card(HC_ROAD,now);hud_draw_card(HC_TURN,now);hud_draw_card(HC_TURN_NEXT,now);lg_draw_hud(now);}
 hud_draw_card(HC_CLOCK,now);hud_draw_card(HC_STATUS,now);
}
/* New content and geometry may request buffering. Include the final frame
 * after a transition ends. */
static int hud_menu_animating(u32 now){
 if(hud_status_page!=screen)return 1;
 const int ids[]={HC_STATUS,HC_CLOCK};
 for(unsigned i=0;i<sizeof(ids)/sizeof(ids[0]);i++){
  const struct HudTween*t=&hud_tween[ids[i]];
  if(!t->seen||(!t->from.a&&!t->target.box.a))continue;
  if(now-t->position_at<320u||hud_status_frame_at-t->position_at<320u||
     now-t->fast_content_at<220u||hud_status_frame_at-t->fast_content_at<220u)return 1;
 }
 const struct HudTween*t=&hud_tween[HC_STATUS];
 if(t->seen&&(t->from.a||t->target.box.a)){
  if(now-hud_status_layout.at<320u||hud_status_frame_at-hud_status_layout.at<320u)return 1;
  if(t->target.box.a&&(t->target.flags&HUD_PROGRESS))return 1;
 }
 return 0;
}
static void hud_draw_page_title(void){
 int face=hud_menu_title.face,w=hud_menu_title.w;
 int x=HUD_MENU_TITLE_X;
 if(pref.top_swap){
  struct HudBox clock=hud_tween[HC_CLOCK].target.box;
  x=clock.x+clock.w+HUD_MENU_GAP;
 }
 if(hud_menu_title.second[0]){
  compact_fit(x,4,w,face,hud_menu_title.first,C_WHITE);
  compact_fit(x,20,w,face,hud_menu_title.second,C_WHITE);
 }else compact_fit(x,11,w,face,hud_menu_title.first,C_WHITE);
}
static void header(void){
 u32 now=hud_now_ms();hud_prepare(active_zoom(),now,0);hud_draw_all(now,0);hud_draw_page_title();
}

#ifdef HOST_TEST
static void hud_reset_animations(void){
 ni_inv_reset(&hud_inv_book,mob_session_generation);
 rp_close();
 menu_reset(hud_now_ms());popup_reset();
 memzero(hud_tween,sizeof(hud_tween));hud_last_road[0]=0;hud_road_at=0;hud_road_live=0;lg_signboard_reset_hold();lg_hud_reset();
 hud_status_reset();hud_playback_reset();
 hud_speed_over=hud_speed_from=0;hud_speed_at=0;
 hud_camera_over=hud_camera_from=0;hud_camera_at=0;memzero(&hud_camera_bar,sizeof(hud_camera_bar));
 hud_status_map=hud_status_page=-1;hud_status_frame_at=0;hud_suggestion_invited=hud_parking_invited=hud_stop_invited=hud_favourite_invited=0;
 bt_transport_press.kind=0;bt_playback_request=-1;
}
static void hud_settle_for_capture(u32 now){
 popup_settle_for_capture(now);
 for(int i=0;i<HC_COUNT;i++)if(hud_tween[i].seen){hud_tween[i].pos_delay=0;hud_tween[i].position_at=now-320u;hud_tween[i].content_at=hud_tween[i].fast_content_at=now-220u;}
 hud_status_layout.at=now-320u;
 if(hud_camera_bar.valid)hud_camera_bar.at=now-320u;
 lg_hud_settle(now);
 rp_settle_for_capture(now);
}
#endif
