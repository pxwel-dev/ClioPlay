/* Driving layouts, shared clock, contextual instruments and input dispatch. */
enum {
 DASH_BODY_Y = DASH_MARGIN + DASH_TOP_H + DASH_GAP,
 DASH_BODY_H = H - DASH_MARGIN - DASH_BODY_Y,
 DASH_PILL_H = 60,
 DASH_PILL_Y = H - DASH_MARGIN - DASH_PILL_H,
 DASH_BACK_WINDOW_MS = 350
};

/* Keep Trips and modal ownership orthogonal to the driving layout.
 * BACK is armed only when it actually changed the driving view. */
static struct {
 int only,from,to,armed,was_only,wait_split;
 u32 last,at,ms;
} deck_view;
static int deck_fraction(u32 now){
 if((s32)(now-deck_view.at)<0)return deck_view.from;
 return hud_lerp(deck_view.from,deck_view.to,frame_ease(now-deck_view.at,deck_view.ms));
}
static int deck_moving(u32 now){
 return deck_view.ms&&(s32)(now-deck_view.at)<(s32)deck_view.ms;
}
static void deck_request(int only,u32 now){
 deck_view.from=deck_fraction(now);
 deck_view.to=only?256:0;deck_view.only=only;deck_view.at=now;
 deck_view.ms=pref.dash_motion==2?0:pref.dash_motion?150u:300u;
 render_background_dirty=1;
}
static void deck_back(u32 now){
 if(deck_view.armed&&now-deck_view.last<=DASH_BACK_WINDOW_MS){
  int was=deck_view.was_only;
  dash_expanded=was;deck_request(!was,now);
  deck_view.wait_split=!was&&pref.dash_motion!=2;
  deck_view.armed=0;return;
 }
 deck_view.wait_split=0;deck_view.armed=1;deck_view.last=now;deck_view.was_only=deck_view.only;
 if(deck_view.only)deck_request(0,now);
 else dash_expanded=!dash_expanded;
}
static int dash_pages[DASH_CARD_COUNT];
static int dash_go_sel,dash_nearby_cat,dash_nearby_sel;
static int dash_nearby_pick,dash_nearby_pick_sel;
static struct NearbyPoi dash_nearby_pick_poi;
static int dash_call_minimized;
static int dash_last_call_state,dash_contact_y;

static int dash_phone_recent(void){return pref.dash_card==DASH_PREF_RECENTS;}
static int dash_weather_available(void){
 if(forecast_weather_disabled())return 0;
 int state=forecast_panel_snapshot(hud_now_ms())->state;
 return state==WX_PANEL_OK||state==WX_PANEL_EXPIRED;
}
static int dash_intel_available(void){
 return ni_history_enabled()&&pref.nav_autonomy!=NI_MANUAL;
}
static int dash_phone_cards_available(void){
 return hw_bluetooth_enabled&&((btui.connected&&pref.calls)||handset.state>=CALL_RING);
}
static int dash_card_enabled(int card){
 if(card<0||card>=DASH_CARD_COUNT||card==DASH_PREF_RECENTS)return 0;
 if(card==DASH_CARD_WEATHER&&!dash_weather_available())return 0;
 if(card==DASH_CARD_INTEL&&!dash_intel_available())return 0;
 if(card==DASH_CARD_PHONE&&!dash_phone_cards_available())return 0;
 if(pref.dash_widgets_off&(1<<card))return 0;
 return 1;
}
static int dash_dock_list(int out[DASH_CARD_COUNT]){
 int n=0;
 for(int i=0;i<DASH_WIDGETS;i++){
  int c=dash_widget_ids[dash_order[i]-'0'];
  if(dash_card_enabled(c))out[n++]=c;
 }
 if(!n)out[n++]=DASH_CARD_GPS;
 return n;
}
static int dash_dock_index(int card){
 int list[DASH_CARD_COUNT],n=dash_dock_list(list);
 for(int i=0;i<n;i++)if(list[i]==card)return i;
 return 0;
}

/* The native tweens retain outgoing content after the target disappears.
 * Reading the old payload directly would pin stale alerts to the dashboard. */
static const struct HudCard*dash_card(int id){
 static const struct HudCard empty={0};
 const struct HudCard*c=&hud_tween[id].target;
 return c->box.a?c:&empty;
}

static int dash_dock_count(void){
 int list[DASH_CARD_COUNT];
 return dash_dock_list(list);
}
static int dash_recents_visible(void){
 return !dash_expanded&&screen==SCR_MAP&&!sheet_page&&!rp_active&&!freecam&&
  !qr_pill_presenting()&&modal==MOD_NONE&&dash_card_enabled(DASH_CARD_PHONE)&&dash_phone_recent()&&handset.state==CALL_IDLE;
}
static int dash_phone_count(int recents){
 if(!recents)return contact_count;
 return directory_enabled()?recent_count:0;
}

static int dash_sync_call_state(void){
 int st=hw_bluetooth_enabled?handset.state:CALL_OFF;
 if(st<CALL_RING){
  dash_call_minimized=0;
 }else if(dash_last_call_state<CALL_RING){
  dash_call_minimized=0;
  dash_expanded=0;deck_view.armed=0;
 }
 dash_last_call_state=st;
 return st;
}
/* Unify incoming call presentation globally: exit Trips Preview (idle or active),
 * Menu/Settings, Explore, or Full Map straight back to the Dashboard call card. */
static int dash_call_interrupt(u32 now){
 if(!hw_bluetooth_enabled||handset.state!=CALL_RING||modal!=MOD_NONE||ts_active||qr_pill_presenting())return 0;
 int changed=0;
 if(sheet_page||screen!=SCR_MAP){menu_close(now);changed=1;}
 if(rp_active){rp_exit_to_driving(now);changed=1;}
 else if(freecam){leave_freecam();changed=1;}
 if(dash_expanded||dash_call_minimized){dash_expanded=0;dash_call_minimized=0;changed=1;}
 if(changed)render_background_dirty=1;
 return changed;
}

static u32 dash_arrival_interrupted;
/* Bring the "Still on this trip?" check straight into half-dash like an
 * incoming call, once per prompt serial (never overriding an incoming ring). */
static int dash_arrival_interrupt(u32 now){
 if(!mob_stop_prompt_active()||dash_arrival_interrupted==mob_stop_prompt_serial)return 0;
 if((hw_bluetooth_enabled&&handset.state==CALL_RING)||modal!=MOD_NONE||ts_active||qr_pill_presenting())return 0;
 dash_arrival_interrupted=mob_stop_prompt_serial;
 int changed=0;
 if(sheet_page||screen!=SCR_MAP){menu_close(now);changed=1;}
 if(rp_active){rp_exit_to_driving(now);changed=1;}
 else if(freecam){leave_freecam();changed=1;}
 if(dash_expanded){dash_expanded=0;deck_view.armed=0;changed=1;}
 if(changed)render_background_dirty=1;
 return changed;
}

static int dash_call_yielded(void){
 return hw_bluetooth_enabled&&handset.state==CALL_ACTIVE&&!dash_call_minimized&&!dash_expanded&&
  screen==SCR_MAP&&!sheet_page&&!rp_active&&!freecam&&!ts_active&&modal==MOD_NONE&&!qr_pill_presenting()&&
  mob_stop_prompt_active();
}

static int dash_active_card(void){
 int st=dash_sync_call_state();
 if(st>=CALL_RING&&!dash_call_minimized&&!dash_call_yielded())return DASH_CARD_PHONE;
 int list[DASH_CARD_COUNT],n=dash_dock_list(list);
 int c=dash_widget_id(pref.dash_card);
 if(dash_call_minimized&&c==DASH_CARD_PHONE)for(int i=0;i<n;i++)if(list[i]!=DASH_CARD_PHONE)return list[i];
 for(int i=0;i<n;i++)if(list[i]==c)return c;
 return list[0];
}

static int dash_page(int p){
 return p==P_PAIR||p==P_PHONE_ACTIONS||p==P_CONFIRM||p==P_PHONE||phone_page(p)||p==P_SETTINGS||p==P_HOME||
  p==P_SOURCE||p==P_LANG||settings_group(p)>=0;
}

static int dash_eligible(u32 now){
 if(freecam||rp_active||
    ts_active||update_state)return 0;
 (void)now;
 if(sheet_page?!dash_page(sheet_page):screen!=SCR_MAP)return 0;

 return 1;
}
static int dash_guidance(const struct HudCard*s){
 return s->traffic_title[0]||s->traffic_detail[0]||s->traffic_serial||hud_inv_timed_card(s)||
  (s->flags&(HUD_INV_STACKED|HUD_PASSIVE_NOTICE|HUD_MSG_DETAIL|HUD_MSG_CONNECTION))||s->kind==HUD_TRAFFIC;
}

static int dash_available(u32 now){
 return (!dash_expanded||qr_pill_presenting()||sheet_page||modal!=MOD_NONE)&&dash_eligible(now);
}

static void dash_line(int x,int y,int w,int h,int face,const char*text,u16 ink){
 if(!text||!*text||w<=0)return;
 char line[193];fitted_text(line,text,face,w);
 struct Ink a=*ink_bounds(line,face);
 label(x-a.l,y+(h-a.h)/2-a.t,face,line,ink,0);
}

static void dash_time(char*b,unsigned size,u32 sec){
 append_int(b,size,sec/60);appendstr(b,size,sec%60<10?":0":":");append_int(b,size,sec%60);
}

enum { DASH_ALERT_H=44, DASH_ALERT_COMPACT_H=40 };
enum { DASH_BALANCED=224,DASH_WIDE=194,DASH_MENU_W=254,DASH_FULL_WEATHER=152,DASH_FULL_JOURNEY=166,DASH_FULL_H=32,DASH_FULL_JOURNEY_H=22 };
static int dash_column_width(void){return pref.wide_map?DASH_WIDE:DASH_BALANCED;}
static int dash_resizing_column(void);
/* The edge between columns already supplies one outer margin. Use the
 * same measurement for the vehicle, crop, glass opening and instrument row. */
static int dash_expansion(int extent){
 if(dash_resizing_column())return 0;
 int w=dash_column_width();
 return extent>=w?0:256-extent*256/w;
}
static int dash_map_seam(int expand){return hud_lerp(DASH_MARGIN,0,expand);}
static int dash_menu_docked(void){return sheet_page&&dash_page(sheet_page);}
static int dash_panel_width(void){
 /* Docked pages, calls and optical transfers inherit the widget column.
  * Only the separate shutdown workspace and disclosures have their own size. */
 if(ts_active)return DASH_BALANCED;
 if(modal!=MOD_NONE&&!qr_pill_presenting())return DASH_MENU_W;
 return dash_column_width();
}
static struct HudBox dash_clock_box(void){
 int w=dash_panel_width()-2*DASH_MARGIN;
 return hud_box(pref.map_right?DASH_MARGIN:W-DASH_MARGIN-w,DASH_MARGIN,w,DASH_TOP_H);
}
static struct HudBox dash_qr_box(int q){
 struct HudBox b=dash_clock_box();b.y=DASH_BODY_Y;b.h=DASH_BODY_H;b.a=q;return b;
}
#ifdef HOST_TEST
static struct HudBox dash_presented_clock,dash_presented_road;
#endif
/* The clock is never a notification surface. Share the production HUD
 * queue and its expiry rules, including feedback during a source change. */
static int dash_idle_preview(void){
 return rp_active&&rp_mode==RP_MODE_IDLE&&!trip.active&&!sheet_page&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting();
}
static int dash_notice_blocked(void){
 if(dash_idle_preview())return freecam_transition_active();
 if(rp_active||ts_active||qr_pill_presenting()||freecam_transition_active())return 1;
 if(sheet_page)return !dash_page(sheet_page)||sheet_page==P_CONFIRM||
   (phone_page(sheet_page)&&sheet_page!=P_TELEPHONE);
 return !dash_expanded&&hw_bluetooth_enabled&&handset.state>=CALL_RING&&!dash_call_minimized&&!dash_call_yielded();
}
#include "sport_readouts.h"
#include "dashboard_style.h"
#include "dashboard_layout.h"
#include "dashboard_controls.h"
enum { D_MEDIA_TRACK=4,D_MEDIA_PLAY,D_MEDIA_PAUSE };
struct DashNotice {char title[193],detail[193],tag[32];u16 ink;int message,weather,progress,value,media,counter;};
static int dash_notice(struct DashNotice*out,const struct HudCard*s){
 const char*title=s->title,*detail="";
 out->ink=hud_status_colour(s->ink&3,C_WHITE);
 if(s->kind==HUD_SOURCE){
  if(!s->title[0])title=s->tag;
  else copystr(out->tag,sizeof(out->tag),s->tag);
  detail=s->detail;
  if(streq(s->tag,"BT")&&s->title[0]&&bt_controls_available()){
   out->media=dash_transport.kind?dash_transport.kind:D_MEDIA_TRACK;
   if(out->media==BT_TRANSPORT_PLAY_PAUSE)
    out->media=bt_transport_playing(hud_status_frame_at)?D_MEDIA_PLAY:D_MEDIA_PAUSE;
   /* Use the full AVRCP strings instead of the short generic HUD detail. */
   if(out->media==D_MEDIA_TRACK&&reading_present(btui.artist))detail=btui.artist;
   if(out->media==D_MEDIA_PLAY||out->media==D_MEDIA_PAUSE)detail=hud_track();
  }
 }else{
  out->weather=s->flags&HUD_WEATHER_ICON;
  out->progress=s->flags&HUD_PROGRESS?s->flags:0;
  if(s->kind==HUD_CALC&&(s->flags&HUD_PROGRESS_FILL))out->counter=2;
  out->value=s->value<0?0:s->value>256?256:s->value;
 }
 if(!*title||streq(title,ui_tr("No active route")))return 0;
 copystr(out->title,sizeof(out->title),title);copystr(out->detail,sizeof(out->detail),detail);
 return 1;
}

#include "dashboard_corner.h"

static struct ForecastPanelSnapshot dash_weather(u32 now){
 struct ForecastPanelSnapshot s=*forecast_panel_snapshot(now);
 if(s.state==WX_PANEL_OK&&lw_valid(now)){
  if(!s.has_wind){s.has_wind=1;s.wind_kmh=lw_state.wind_kmh;}
  if(!s.has_vis){s.has_vis=1;s.vis_10m=lw_state.vis_km*100;}
 }
 return s;
}
/* Link's current-only packet has no probability field. Distribute
 * existing readings proportionally to their widths so narrow Wide-map
 * columns never truncate wind or visibility while rain has spare room. */
static void dash_weather_strip(struct HudBox b,const struct ForecastPanelSnapshot*s,int right_pad){
 int ids[3],widths[3],count=0,used=0;
 char texts[3][24];
 for(int i=0;i<3;i++){
  if(!(i==0?s->has_pop:i==1?s->has_wind:s->has_vis))continue;
  texts[count][0]=0;
  if(!i){append_int(texts[count],sizeof(texts[count]),s->pop_pct);appendstr(texts[count],sizeof(texts[count]),"%");}
  else if(i==1)wx_format_wind(texts[count],sizeof(texts[count]),s->wind_kmh);
  else wx_format_vis(texts[count],sizeof(texts[count]),s->vis_10m);
  ids[count]=i;
  widths[count]=width(texts[count],0)+15;
  used+=widths[count];
  count++;
 }
 if(!count)return;
 int total=b.w-12-right_pad,spare=total-used,x=b.x+6;
 for(int k=0;k<count;k++){
  int i=ids[k];
  int w=spare>=0?widths[k]+(spare*(k+1)+count/2)/count-(spare*k+count/2)/count
                :(total*(k+1)+count/2)/count-(total*k+count/2)/count;
  u16 ink=i==0&&s->pop_pct>=10?C_CYAN:(i==1&&s->wind_kmh>=55)||(i==2&&s->vis_10m<100)?C_WARN:C_WHITE;
  int need=width(texts[k],0)+13;
  int left=x+(w-need)/2;if(left<x+2)left=x+2;
  if(k>0)hud_rect_ink(x,b.y+32,1,12,C_BORDER);
  wx_draw_micro_icon(left,b.y+34,i,ink==C_WHITE?C_MUTED:ink);
  compact_fit(left+13,b.y+31,x+w-left-14,0,texts[k],ink);
  x+=w;
 }
}
static struct HudBox dash_clock_footprint;
/* R.S. clock group: keeps hours, accent seconds, weather icon and temp aligned. */
static void sp_clock_group(struct HudBox b,const char*clock,const char*seconds,
                           const char*temp,int glyph,int compact){
 int icon=glyph>=0?27:0;
 int have=icon||*temp;
 int face=compact?0:1,tf=0;
 int hour,sec,weather,gap;
 for(;;){
  hour=sp_reading_width(clock,face);
  sec=compact?0:sp_reading_width(seconds,face-1);
  weather=icon+(*temp?sp_reading_width(temp,tf):0);
  gap=have?b.w-hour-sec-weather-14:0;
  if(!have||gap>=10)break;
  if(face>0)face--;
  else if(tf==0)tf--;
  else break;
 }
 if(gap>24)gap=24;
 if(gap<0)gap=0;
 int x=b.x+(b.w-hour-sec-weather-gap)/2;
 int tx=x+(pref.map_right?0:weather+gap);
 int wx=x+(pref.map_right?hour+sec+gap:0);
 int cy=b.y+b.h/2,ht=sp_glyphs[face*SP_FACE_N].h;
 int top=cy-ht/2;
 sp_reading_run(tx,top,face,clock,C_WHITE,1);
 if(sec){
  int sh=sp_glyphs[(face?0:5)*SP_FACE_N].h;
  sp_reading_run(tx+hour,top+ht-sh,face-1,seconds,sp_accent_colour(),1);
 }
 if(have){
  if(gap>=8)dash_divider(x+(pref.map_right?hour+sec:weather)+gap/2,cy-8,16);
  if(icon)dash_sky_glyph(wx+13,cy,lw_current_glyph(glyph));
  if(*temp)sp_reading(wx+icon,b.y,weather-icon,b.h,tf,temp,C_WHITE,0);
 }
}
/* Full Map keeps a compact weather + time bar (and appends the route ETA row
 * cleanly underneath during active navigation without replacing weather). */
static void dash_clock_view(struct HudBox b,int extra,u32 now,int compact){
 int saved=hud_ink_alpha,ox=clip_x,orr=clip_right,ob=clip_bottom;
 const struct HudCard*c=dash_card(HC_CLOCK);
 int has_icon=c->kind!=0;
 int has_temp=c->detail[0]!=0&&!streq(c->detail,"--");
 int has_wx=has_icon||has_temp;
 int trip=(extra||compact)&&dash_journey();
 int full_extra=trip?(extra?(extra*DASH_FULL_JOURNEY_H+DASH_JOURNEY_H/2)/DASH_JOURNEY_H:DASH_FULL_JOURNEY_H):0;
 int base_full_w=has_icon&&has_temp?DASH_FULL_WEATHER:has_temp?122:has_icon?106:80;
 int j_q=trip?(extra?extra*256/DASH_JOURNEY_H:256):0;
 int width_full=hud_lerp(base_full_w,DASH_FULL_JOURNEY,j_q);
 struct HudBox glass=b;
 glass.w=hud_lerp(b.w,width_full,compact);
 int top_h=hud_lerp(b.h,DASH_FULL_H,compact);
 int row_extra=hud_lerp(extra,full_extra,compact);
 glass.h=top_h+row_extra;
 if(!pref.map_right)glass.x+=b.w-glass.w;
 dash_clock_footprint=glass;
 dash_glass(glass,0);
 if(row_extra&&clip_bottom>glass.y+glass.h-2)clip_bottom=glass.y+glass.h-2;
 if(compact){
  if(clip_x<glass.x+3)clip_x=glass.x+3;
  if(clip_right>glass.x+glass.w-3)clip_right=glass.x+glass.w-3;
  if(clip_bottom>glass.y+glass.h-3)clip_bottom=glass.y+glass.h-3;
 }
#ifdef HOST_TEST
 dash_presented_clock=compact?glass:b;
#endif
 char clock[10];gps_time_text(clock,sizeof(clock));
 char seconds[4]={':',clock[6],clock[7],0};clock[5]=0;
 /* Draw the bottom journey row continuously across Dashboard <-> Full Map
  * so ETA and distance glide smoothly with the resizing pill without blinking. */
 if(trip&&row_extra>=12){
  hud_ink_alpha=saved;
  dash_journey_line(hud_box(glass.x,glass.y,glass.w,top_h),row_extra,now,0);
 }
 if(dash_sport_digits()){
  int small=compact>=128;
  struct HudBox area=glass;area.h=top_h;
  hud_ink_alpha=(saved*iabs32(compact-128)+64)>>7;
  sp_clock_group(area,clock,seconds,has_temp?c->detail:"",has_icon?c->kind-1:-1,small);
  hud_ink_alpha=saved;clip_x=ox;clip_right=orr;clip_bottom=ob;
  return;
 }
 int dash_a=compact?(compact<128?(saved*(128-compact)+64)>>7:0):saved;
 if(dash_a){
  hud_ink_alpha=dash_a;
  int cy=b.y+b.h/2,header=(b.w>=205||!has_wx)?5:4;
  int sec_face=header==5?3:1;
  struct Ink hm=*ink_bounds(clock,header),h0=*ink_bounds("00",header);
  struct Ink sm=*ink_bounds(seconds,sec_face),s0=*ink_bounds("88",sec_face);
  int sec_gap=header==5?3:2;
  int sec_w=width(":88",sec_face);
  int time_w=hm.w+sec_gap+sec_w;
  int term=b.w-time_w-26;
  int iw=has_icon?(has_temp?28:26):0;
  int tf=has_temp?dash_fit(c->detail,term-iw,header==5?4:3):3;
  int weather=has_wx?iw+(has_temp?width(c->detail,tf):0):0;
  int gap=has_wx?(b.w-weather-time_w)/2:0;
  if(has_wx&&gap<12)gap=12;
  if(has_wx&&gap>24)gap=24;
  int span_all=weather+(has_wx?gap:0)+time_w;
  int start=b.x+(b.w-span_all)/2;
  int tx=start+(pref.map_right?0:(has_wx?weather+gap:0));
  int wx=start+(pref.map_right?time_w+gap:0);
  int top_y=b.y+(b.h-h0.h)/2;
  label(tx-hm.l,top_y-h0.t,header,clock,C_WHITE,0);
  /* Align seconds to the visual baseline of the clock digits using matching
   * bold weight so seconds look integrated rather than tacked on. */
  int base_y=top_y+h0.h-1;
  u16 sec_col=hud_mix16(C_MUTED,dash_accent(),11u);
  label(tx+hm.w+sec_gap-sm.l,base_y-s0.h-s0.t,sec_face,seconds,sec_col,0);
  if(has_wx){
   dash_divider(start+(pref.map_right?time_w:weather)+gap/2,cy-10,20);
   if(has_icon)dash_sky_glyph(wx+13,cy,lw_current_glyph(c->kind-1));
   if(has_temp)dash_line(wx+iw,b.y,weather-iw+1,b.h,tf,c->detail,C_WHITE);
  }
 }
 if(compact>128){
  hud_ink_alpha=(saved*(compact-128)+64)>>7;
  int cy=glass.y+top_h/2;
  if(has_wx){
   int tw=width(clock,4);
   int iw=has_icon?(has_temp?27:24):0;
   int tf=has_temp?dash_fit(c->detail,glass.w-tw-iw-24,3):3;
   int ww=iw+(has_temp?width(c->detail,tf):0);
   int gap=(glass.w-ww-tw)/2;
   if(gap<10)gap=10;
   if(gap>20)gap=20;
   int total=ww+gap+tw;
   int start=glass.x+(glass.w-total)/2;
   int tx=start+(pref.map_right?0:ww+gap);
   int wx=start+(pref.map_right?tw+gap:0);
   dash_line(tx,glass.y,tw+2,top_h,4,clock,C_WHITE);
   dash_divider(start+(pref.map_right?tw:ww)+gap/2,cy-8,16);
   if(has_icon)dash_sky_glyph(wx+12,cy,lw_current_glyph(c->kind-1));
   if(has_temp)dash_line(wx+iw,glass.y,ww-iw+2,top_h,tf,c->detail,C_WHITE);
  }else{
   call_text(glass.x+4,glass.y,glass.w-8,top_h,4,clock,C_WHITE);
  }
 }
 hud_ink_alpha=saved;clip_x=ox;clip_right=orr;clip_bottom=ob;
}
static void dash_clock(struct HudBox b){dash_clock_view(b,0,hud_now_ms(),0);}

/* Keep the Link matrix square, with integral modules on an opaque white field. */
static void dash_pair_panel(struct HudBox b){
 int pair=sheet_page==P_PAIR,idx=pair?-1:menu_phone_index();
 if(!pair&&idx<0)return;
 int linked=pair?menu_pair_connected:btdev[idx].connected;
 const char*name=pair?(linked?btui.device:bt_status_text()):bt_display_name(idx);
 int x=b.x+9,w=b.w-18,cx=b.x+b.w/2;
 int bottom=b.y+b.h-6-29;
 if(pair&&linked){
  char title[193]="";copystr(title,sizeof(title),ui_tr("Connected"));
  if(*name){appendstr(title,sizeof(title)," · ");appendstr(title,sizeof(title),name);}
  call_text(x,b.y+1,w,28,1,title,C_WHITE);
 }else{
  call_text(x,b.y+2,w,25,3,pair?ui_tr("Pair new phone"):name,C_WHITE);
  /* Reserve the Done row for status so connecting cannot move the code. */
  if(pair)call_text(x,bottom,w,29,1,name,dash_accent());
 }
 int code=pair||linked;
 int buttons=pair?linked:2;
 if(code){
  int top=b.y+29;
  int h=bottom-top-16;
  if(qr_connect_ensure())qr_draw_matrix(&qr_connect_mat,cx,top+h/2,h,hud_ink_alpha);
  call_text(x,bottom-16,w,16,0,ui_tr("Scan for ClioPlay Link"),C_MUTED);
 }
 const char*options[6]={0};
 if(!pair)menu_options(P_PHONE_ACTIONS,options);
 for(int i=0;i<buttons;i++){
  int sel=sheet_focus==i,tw=code?(w-6*(buttons-1))/buttons:w;
  int tx=code?x+i*(tw+6):x,ty=code?bottom:b.y+55+i*58,th=code?29:48;
  round_rect(tx,ty,tw,th,8,sel?C_ACTIVE:C_BORDER,sel?15:4);
  call_text(tx+3,ty,tw-6,th,1,ui_tr(pair?"Done":options[i]),sel?C_ACTIVE_TEXT:C_WHITE);
 }
}
static int dash_settings_scroll;
/* Modern v6.0 HUD colour preview bar inside the docked settings sheet.
 * Renders every editable role (HUD, menu, text, muted, focus, focus text,
 * accent, indicator line and border) live against the period map canvas. */
static void dash_hud_colour_preview(struct HudBox b,const struct Appearance*profile,int mode){
 const u16*c=appearance_preview_colours(profile,mode);
 int x=b.x+10,y=b.y+b.h-36,w=b.w-20,h=28;
 round_rect(x,y,w,h,6,map_canvas[mode],15);
 int px=x+4,py=y+3,pw=78,ph=h-6;
 round_rect(px,py,pw,ph,5,c[AP_BORDER],15);
 round_rect(px+1,py+1,pw-2,ph-2,4,c[AP_HUD],15);
 dash_line(px+5,py,38,ph,0,"13:35",c[AP_TEXT]);
 dash_line(px+44,py,30,ph,0,"14°C",c[AP_MUTED]);
 int mx=px+pw+5,mw=w-pw-13;
 round_rect(mx,py,mw,ph,5,c[AP_BORDER],15);
 round_rect(mx+1,py+1,mw-2,ph-2,4,c[AP_MENU],15);
 int fx=mx+4,fy=py+3,fw=(mw-12)/2,fh=ph-6;
 round_rect(fx,fy,fw,fh,4,c[AP_FOCUS],15);
 call_text(fx,fy,fw,fh,0,ui_tr("Menu"),c[AP_FOCUS_TEXT]);
 int ax=fx+fw+4,aw=mw-8-fw-4;
 call_text(ax,py+1,aw,ph-5,0,"ETA+",c[AP_ACCENT]);
 round_rect(ax+4,py+ph-4,aw-8,2,1,c[AP_LINE],15);
}
static void dash_settings_rows(struct HudBox b,u32 now){
 dash_settings_scroll=0;
 if(sheet_page==P_PAIR||sheet_page==P_PHONE_ACTIONS){dash_pair_panel(b);return;}
 if(sheet_page==P_CONFIRM){
  char detail[193]="",a[193],d[193];menu_confirmation_detail(detail);
  int w=b.w-20;
  const char*title=ui_tr(menu_title(P_CONFIRM));
  int history=(confirm_kind==4&&menu_suggestion_current());
  if(width(title,2)>w&&hud_split_title(title,2,w,a,d)){
   box_text(b.x+10,b.y+14,w,22,2,a,C_WHITE);
   box_text(b.x+10,b.y+36,w,22,2,d,C_WHITE);
  }else call_text(b.x+10,b.y+22,w,28,2,title,C_WHITE);
  if(width(detail,0)>w&&hud_split_title(detail,0,w,a,d)){
   box_text(b.x+10,b.y+68,w,18,0,a,C_MUTED);box_text(b.x+10,b.y+87,w,18,0,d,C_MUTED);
  }else box_text(b.x+10,b.y+70,w,22,0,detail,C_MUTED);
  if(history)box_text(b.x+9,b.y+112,w,20,0,ui_tr("Based on driving history"),C_CYAN);
  int step=(b.w-12)/2,bw=(b.w-24)/2,pose=menu_focus_pose(now);
  int focus=(pose*step+128)/256;
  round_rect(b.x+9+focus,b.y+b.h-58,bw,42,9,C_ACTIVE,15);
  for(int i=0;i<2;i++){
   int x=b.x+9+i*step;
   box_text(x,b.y+b.h-58,bw,42,1,ui_tr(i?"No":"Yes"),hud_mix16(C_WHITE,C_ACTIVE_TEXT,focus_light(pose,i)));
  }
  return;
 }
 if(phone_page(sheet_page)&&sheet_page!=P_TELEPHONE){
  phone_menu_draw(sheet_page,b,sheet_focus,16);hud_ink_alpha=16;return;
 }
 {
  int g=settings_group(sheet_page);
  const char*title=phone_page(sheet_page)?phone_menu_title(sheet_page):g<0?menu_title(sheet_page):settings_groups[g].title;
  int rtl=ui_language_rtl();
  if(rtl){
   int tw=width(ui_tr(title),2);if(tw>b.w-28)tw=b.w-28;
   dash_line(b.x+b.w-14-tw,b.y+2,tw+2,32,2,ui_tr(title),C_CYAN);
  }else dash_line(b.x+14,b.y+2,b.w-28,32,2,ui_tr(title),C_CYAN);
 }
 struct HudBox full=b;
 int map_edit=sheet_page==P_SET_MAP,hud_edit=sheet_page==P_SET_COLOURS;
 int preview=(map_edit||hud_edit)&&b.h>=130;
 b.y+=34;b.h-=34;
 if(preview)b.h-=map_edit?56:42;
 int rtl=ui_language_rtl();
 int focus=sheet_page==P_LANG&&language_keyboard?kbd_pick:sheet_focus;
 int count=sheet_page==P_LANG?UI_LANGUAGE_COUNT:menu_count(sheet_page);
 int max_vis=preview?4:5;
 int visible=count<max_vis?count:max_vis;
 if(!count)return;
 int pose=focus==sheet_focus?menu_focus_pose(now):focus*256;
 int scroll=pose-256;
 if(scroll>(count-visible)*256)scroll=(count-visible)*256;
 if(scroll<0)scroll=0;
 const char*options[6]={0};
 if(sheet_page==P_HOME||sheet_page==P_SOURCE)menu_options(sheet_page,options);
 int pitch=(b.h-8)/visible;if(pitch>42)pitch=42;
 int line_h=pitch-2<18?pitch-2:18;
 int top=b.y+4,offset=(scroll*pitch+128)/256;
 int cy=clip_y,cb=clip_bottom;
 if(clip_y<top)clip_y=top;
 if(clip_bottom>top+pitch*visible)clip_bottom=top+pitch*visible;
 round_rect(b.x+(rtl?9:5),top+(pose*pitch+128)/256-offset,b.w-14,pitch-2,8,C_ACTIVE,15);
 for(int i=offset/pitch;i<count&&i*pitch<offset+visible*pitch;i++){
  int y=top+i*pitch-offset,active=focus==i;
  int row_id=settings_group(sheet_page)>=0?settings_row(sheet_page,i):-1;
  char buf[96]={0};const char*name,*val="";
  if(sheet_page==P_SETTINGS)name=menu_group_label(i);
  else if(sheet_page==P_HOME||sheet_page==P_SOURCE)name=ui_tr(options[i]);
  else if(sheet_page==P_LANG)name=kbd_layouts[i].name;
  else if(sheet_page==P_TELEPHONE)phone_row_text(sheet_page,i,buf,&name,&val);
  else if(sheet_page==P_PHONE){
   if(!i)name=ui_tr("Pair new phone");
   else{name=bt_display_name(i-1);val=ui_tr(btdev[i-1].connected?"Connected":"Saved");}
  }
  else val=menu_setting_text(row_id,&name,buf);
  int tx=b.x+(rtl?18:14),room=b.w-32;
  if(active&&sheet_page==P_SET_AUTO_THEME&&!pref.auto_solar){
   if(row_id==8||row_id==9){
    char value[96]="";copystr(value,sizeof(value),val);
    appendstr(value,sizeof(value),theme_time_part?"  (min)":"  (h)");
    copystr(buf,sizeof(buf),value);val=buf;
   }
  }
  int light=focus_light(pose,i);
  u16 ink=hud_mix16(C_WHITE,C_ACTIVE_TEXT,light);
  u32 scroll_age=active?(now-menu_interaction_at):0u;
  int line_y=y+(pitch-2-line_h)/2;
  if(!*val){
   int action=settings_ok_action(row_id);
   int child=sheet_page==P_SETTINGS||sheet_page==P_HOME||sheet_page==P_SOURCE||sheet_page==P_PHONE||
    (sheet_page==P_TELEPHONE&&i!=PHONE_REFRESH)||action==SET_OK_GUIDANCE||action==SET_OK_BRIGHT||
    action==SET_OK_AUTO_THEME||action==SET_OK_HUD_MENU||action==SET_OK_ROUTE_OPTS||action==SET_OK_SMART||
    action==SET_OK_WIDGETS||action==SET_OK_THEMES||action==SET_OK_MAP||action==SET_OK_LANGUAGE||action==SET_OK_COLOURS;
   int avail=room-(child?16:0);
   int nw=ink_bounds(name,1)->w;
   if(rtl){
    if(nw>avail){
     dash_media_line(tx+room-avail,line_y,avail,line_h,1,name,ink,scroll_age,0);
     if(active)dash_settings_scroll=1;
    }else dash_line(tx+room-nw,y,nw+1,pitch-2,1,name,ink);
    if(child)menu_chevron(b.x+23,y+pitch/2,-1,active?ink:C_MUTED);
   }else{
    if(nw>avail){
     dash_media_line(tx,line_y,avail,line_h,1,name,ink,scroll_age,0);
     if(active)dash_settings_scroll=1;
    }else dash_line(tx,y,avail,pitch-2,1,name,ink);
    if(child)menu_chevron(b.x+b.w-23,y+pitch/2,1,active?ink:C_MUTED);
   }
  }else{
   if(active&&sheet_page==P_SET_WIDGETS){
    if(i>0)menu_chevron(tx+4,y+pitch/2,-1,ink);
    if(i+1<count)menu_chevron(tx+room-4,y+pitch/2,1,ink);
    tx+=12;room-=24;
   }
   int swatch=(hud_edit&&row_id==28)||(map_edit&&row_id==MAP_ELEMENT);
   int sw_pad=swatch?14:0;
   int avail_room=room-sw_pad;
   int nw=ink_bounds(name,1)->w;
   int vw=ink_bounds(val,0)->w+2;
   int gap=10;
   int name_w=nw,val_w=vw;
   if(name_w+val_w+gap>avail_room){
    int min_val=avail_room*38/100;
    if(val_w<=min_val)name_w=avail_room-val_w-gap;
    else if(name_w<=avail_room-min_val-gap)val_w=avail_room-name_w-gap;
    else{name_w=avail_room*54/100;val_w=avail_room-name_w-gap;}
    if(name_w<24)name_w=24;
    if(val_w<24)val_w=24;
   }
   u16 val_ink=hud_mix16(C_MUTED,C_ACTIVE_TEXT,light);
   int nx=rtl?tx+room-name_w:tx;
   int vx=rtl?tx:tx+room-val_w;
   if(nw>name_w){
    dash_media_line(nx,line_y,name_w,line_h,1,name,ink,scroll_age,0);
    if(active)dash_settings_scroll=1;
   }else dash_line(nx,y,name_w+2,pitch-2,1,name,ink);
   if(swatch){
    u16 sc=0;
    if(hud_edit)sc=appearance_preview_colours(&appearance_draft,appearance_edit_mode)[appearance_edit_role];
    else{u16 mc[MP_ROLES];mp_resolve(&appearance_draft,appearance_edit_mode,mc);sc=mc[appearance_edit_role];}
    int sx=rtl?vx+val_w+3:vx-13,sy=y+(pitch-12)/2;
    round_rect(sx,sy,10,10,3,C_BORDER,15);
    round_rect(sx+1,sy+1,8,8,2,sc,15);
   }
   if(vw>val_w){
    dash_media_line(vx,line_y,val_w,line_h,0,val,val_ink,scroll_age,0);
    if(active)dash_settings_scroll=1;
   }else dash_line(vx,y,val_w+1,pitch-2,0,val,val_ink);
  }
 }
 clip_y=cy;clip_bottom=cb;
 if(sheet_page==P_PHONE&&!nbtdev)box_text(b.x+9,b.y+106,b.w-18,40,1,ui_tr("No saved phones"),C_MUTED);
 if(count>visible){
  int h=(b.h-18)*visible/count;if(h<6)h=6;
  round_rect(b.x+(rtl?4:b.w-6),b.y+9+scroll*(b.h-18-h)/((count-visible)*256),2,h,1,C_CYAN,15);
 }
 if(preview){
  dash_rule(full,full.y+full.h-(map_edit?56:42));
  if(map_edit)mp_preview(full,hud_ink_alpha);
  else dash_hud_colour_preview(full,&appearance_draft,appearance_edit_mode);
 }
}

static void dash_settings(struct HudBox b,u32 now){
 /* Keep pairing on the live menu glass, even during a rapid page change. */
 dash_glass(b,0);
 int ox=clip_x,orr=clip_right,oa=hud_ink_alpha;
 if(clip_x<b.x+4)clip_x=b.x+4;
 if(clip_right>b.x+b.w-4)clip_right=b.x+b.w-4;
 if(sheet_old_page!=sheet_page&&pref.dash_motion!=2){
  int q=frame_ease(now-menu_at,pref.dash_motion?100:190);
  if(sheet_page==P_PAIR||sheet_page==P_PHONE_ACTIONS){
   /* Fade in place like Sync to phone. Never translate the matrix. */
   hud_ink_alpha=(q*16+128)>>8;
  }else{
   b.x+=hud_lerp(pref.map_right?-14:14,0,q);
   hud_ink_alpha=6+q*10/256;
  }
 }
 dash_settings_rows(b,now);
 clip_x=ox;clip_right=orr;hud_ink_alpha=oa;
}


/* Cache glass beneath moving content only. Static text stays on screen
 * between model frames. Scrolling repaints the player, never the map. */
static struct {
 int ready,scroll;
 struct HudBox box;
 u16 strip[DASH_MEDIA_H][DASH_BALANCED];
} dash_underlay;
static void render_copy_pixels(u16*to,const u16*from,unsigned count);
static void dash_control_pixels(int save,u8*dirty){
 struct HudBox b=dash_underlay.box;
 for(int i=0;i<b.h;i++){
  int meter=!dash_underlay.scroll&&(!hud_playback.valid||i<b.h-DASH_CONTROL_ROWS);
  if(meter&&(i<3||i>=34))continue;
  int x=meter?b.w-29:0,w=meter?22:b.w;
  u16*cache=dash_underlay.strip[i]+x;
  u16*line=fb+(b.y+i)*W+b.x+x;
  if(save)render_copy_pixels(cache,line,w);
  else{render_copy_pixels(line,cache,w);dirty[b.y+i]=1;}
 }
}
static void dash_media_text_run(int x,int y,int w,const char*first,const char*detail,u32 age){
 int has_detail=detail[0]!=0;
 dash_media_line(x,y+(has_detail?0:7),w,18,3,first,C_WHITE,age,0);
 if(has_detail)dash_media_line(x,y+18,w,14,0,detail,C_MUTED,age,0);
}
static void dash_media_text(struct HudBox b,u32 now){
 int x=b.x+11,w=b.w-44;
 int base_y=b.y+(hud_playback.valid?2:10);
 u32 age=now-dash_track.at;
 if(!dash_track_sliding(now)){
  dash_media_text_run(x,base_y,w,dash_track.first,dash_track.detail,age);
  return;
 }
 /* Animate track titles directly over live frosted glass so the top bevel
  * and blurred backdrop never get copied or smeared across the pill. */
 u32 ms=pref.dash_motion?120u:180u;
 int q=frame_ease(now-dash_track.slide_at,ms);
 int span=22,dy=(span*q+128)>>8,dir=dash_track.slide_dir;
 int oy=clip_y,ob=clip_bottom,oa=hud_ink_alpha;
 int top_clip=b.y+3;
 int bot_clip=b.y+b.h-(hud_playback.valid?DASH_CONTROL_ROWS:4);
 if(clip_y<top_clip)clip_y=top_clip;
 if(clip_bottom>bot_clip)clip_bottom=bot_clip;
 if(clip_y<clip_bottom){
  int prev_y=b.y+(dash_track.prev_timed?2:10);
  int out_a=((256-q)*oa+128)>>8,in_a=(q*oa+128)>>8;
  if(out_a){hud_ink_alpha=out_a;dash_media_text_run(x,prev_y-dir*dy,w,dash_track.prev_first,dash_track.prev_detail,dash_track.prev_age);}
  if(in_a){hud_ink_alpha=in_a;dash_media_text_run(x,base_y+dir*(span-dy),w,dash_track.first,dash_track.detail,age);}
 }
 clip_y=oy;clip_bottom=ob;hud_ink_alpha=oa;
}
static void dash_draw_transport(struct HudBox b,u32 now){
 int x=b.x+11,w=b.w-22,cy=b.y+b.h-10;
 int dir=dash_controls.last_button==BT_TRANSPORT_PREVIOUS?-1:1;
 int light=dash_controls.last_button==BT_TRANSPORT_PLAY_PAUSE?0:dash_press_light(dir+1,now);
 dash_media_symbol(x+w-7,b.y+(hud_playback.valid?18:26),dash_play_pose(now),dir,light,now);
 if(!hud_playback.valid)return;
 char pos[20]="",remaining[20]="-";
 u32 elapsed=hud_playback_ms(now)/1000u;
 dash_time(pos,sizeof(pos),elapsed);
 dash_time(remaining,sizeof(remaining),(u32)hud_playback.raw_dur-elapsed);
 /* Reserve stable time slots, even when the minute count loses a digit. */
 int minutes=hud_playback.raw_dur/60;
 int slot=width("0:00",0);
 for(;minutes>=10;minutes/=10)slot+=width("0",0);
 int bar=x+slot+6,len=w-2*(slot+6)-width("-",0);
 int rw=width(remaining,0);
 dash_line(x,cy-8,slot+1,16,0,pos,C_MUTED);
 dash_line(x+w-rw,cy-8,rw+1,16,0,remaining,C_MUTED);
 if(len<8)return;
 int fill=(int)((hud_playback_fraction(now)*(u32)len+128u)>>8);
 round_rect(bar,cy-1,len,3,1,C_BORDER,10);
 hud_playback_strip(bar,cy-1,fill,dash_accent());
 gps_ring(bar*8+((fill+16)>>5),cy*8+4,21,0,dash_accent(),15);
}
static void dash_card_media(struct HudBox b,u32 now){
 if(render_fb==&display_fb&&b.h==DASH_MEDIA_H&&b.h==dash_stack.media&&b.w<=DASH_BALANCED&&
    b.x>=0&&b.x+b.w<=W&&b.y>=0&&b.y+b.h==H-DASH_MARGIN){
  dash_underlay.box=b;dash_underlay.ready=1;dash_underlay.scroll=dash_track.scroll;
  dash_control_pixels(1,0);
 }
 dash_media_text(b,now);
 dash_draw_transport(b,now);
}

/* Names and numbers stay in the existing phone directory and call flow. */
static void dash_monogram(int cx,int cy,int radius,const char*name,int light){
 char glyph[8]="";
 unsigned span=utf8_span(name);
 if(span&&span<sizeof(glyph))copystr(glyph,span+1,name);
 u16 ink=hud_mix16(dash_accent(),C_ACTIVE_TEXT,light);
 gps_ring(cx*8,cy*8,radius*8,0,ink,3);
 call_text(cx-radius+1,cy-radius,2*radius-2,2*radius,radius>=16?4:0,glyph,ink);
}
/* Give translated labels equal padding, so a short neighbour can lend
 * space to Favourites. Both edges follow the same motion as the text. */
static int dash_tab_edges(int x,int w,int count,const char*const*labels,int*edge){
 int face=1,spare;
 edge[0]=x;
 for(;;){
  for(int i=0;i<count;i++)edge[i+1]=edge[i]+width(ui_tr(labels[i]),face);
  spare=x+w-edge[count];
  if(!face||spare>=count*6)break;
  face--;
 }
 for(int i=1;i<=count;i++)
  edge[i]=spare>=count*4?edge[i]+(spare*i+count/2)/count:x+(w*i+count/2)/count;
 return face;
}
/* Tabs share one moving selection. The physical soft keys always move in
 * screen order, including when the column itself is mirrored. */
static int dash_tabs(int card,int x,int y,int w,int h,int selected,int count,const char*const*labels,u32 now){
 int pose=dash_controls.tab_card==card?dash_tab_pose(now):selected*256;
 int edge[NEARBY_CAT_COUNT+1];
 int face=dash_tab_edges(x,w,count,labels,edge);
 int i0=pose/256,i1=i0<count-1?i0+1:i0;
 int left=hud_lerp(edge[i0],edge[i1],pose%256);
 int right=hud_lerp(edge[i0+1],edge[i1+1],pose%256);
 u16 base=appearance_role(AP_HUD,C_PANEL),accent=dash_accent();
 u16 text=ap_contrast(accent,base,45)?base:ap_lum(accent)>1800?0u:0xffffu;
 round_rect(x,y,w,h,8,C_BORDER,3);
 round_rect(left+1,y+1,right-left-2,h-2,7,accent,15);
 /* Centre the row's combined ink once. Descenders in Parking and
  * Hospital must not move their baselines above Fuel's. */
 char lines[NEARBY_CAT_COUNT][193];
 int tx[NEARBY_CAT_COUNT],top=0,bottom=0;
 for(int i=0;i<count;i++){
  int room=edge[i+1]-edge[i]-4;
  fitted_text(lines[i],ui_tr(labels[i]),face,room);
  const struct Ink*m=ink_bounds(lines[i],face);
  tx[i]=edge[i]+2+(room-m->w)/2-m->l;
  if(!i||m->t<top)top=m->t;
  if(!i||m->t+m->h>bottom)bottom=m->t+m->h;
 }
 int ty=y+(h-(bottom-top))/2-top;
 for(int i=0;i<count;i++){
  int start=edge[i],end=edge[i+1];
  /* Clip the second pass to the travelling highlight, keeping both
   * halves of each glyph legible while the selection moves. */
  int covered=left<=start&&right>=end;
  label(tx[i],ty,face,lines[i],covered?text:C_MUTED,0);
  if(!covered&&left<end&&right>start){
   int ox=clip_x,orr=clip_right;
   if(clip_x<left+1)clip_x=left+1;
   if(clip_right>right-1)clip_right=right-1;
   if(clip_x<clip_right)label(tx[i],ty,face,lines[i],text,0);
   clip_x=ox;clip_right=orr;
  }
 }
 /* Give the new rows a short, directional entrance without retaining a
  * previous contact list or redrawing the map. */
 int delta=selected*256-pose;
 if(delta>256)delta=256;
 if(delta< -256)delta=-256;
 return pref.dash_motion==2?0:delta*5/256;
}
static void dash_card_phone(struct HudBox b,u32 now,int recents){
 int state=hw_bluetooth_enabled?handset.state:CALL_OFF;
 int x=b.x+8,y=b.y,w=b.w-16;
 if(state>=CALL_RING){
  const char*hdr=handset.failed?ui_tr("Call failed"):handset.busy?"...":call_label();
  const char*name=phone_lookup(handset.number);
  call_meters(b,y+18,14);
  call_text(x+26,y+3,w-52,28,1,hdr,handset.failed?C_WARN:dash_green());
  dash_rule(b,y+34);
  if(state==CALL_RING||call_actions){
   int n=call_actions&&state!=CALL_MULTI?3:2;
   int pitch=n==3?38:46,top=y+b.h-n*pitch-5;
   if(n==2)dash_monogram(b.x+b.w/2,y+56,16,name,0);
   int title=y+(n==2?72:36);
   call_text(x,title,w,top-title,4,name,C_WHITE);
   const char*actions[]={"Back","Phone only","End call"};
   for(int i=0;i<n;i++){
    int ty=top+i*pitch,light=dash_row_light(i,call_row,now);
    const char*text=call_actions?actions[i]:i?"Decline":"Answer";
    u16 tone=i==n-1?dash_red():call_actions?dash_accent():dash_green();
    /* Keep Answer unmistakably green and Decline/End call unmistakably red
     * even in neutral themes where C_ACTIVE is grey. */
    int semantic=!call_actions||i==n-1;
    u16 fill_col=semantic?tone:hud_mix16(tone,C_ACTIVE,light);
    u16 focus_ink=semantic?(ap_lum(tone)>3000?rgb(5,14,24):0xffff):C_ACTIVE_TEXT;
    round_rect(x,ty,w,pitch-5,6,fill_col,2+(light*13+8)/16);
    call_text(x+12,ty,w-24,pitch-5,3,ui_tr(text),hud_mix16(tone,focus_ink,light));
   }
  }else{
   char duration[16]="...";
   if(state==CALL_ACTIVE)call_time(duration);
   dash_monogram(b.x+b.w/2,y+60,19,name,0);
   call_text(x,y+79,w,30,4,name,C_WHITE);
   call_text(x,y+108,w,35,5,duration,dash_green());
   if(handset.rca){
    char source[32]="RCA  ";if(handset.rca>0)append_int(source,sizeof(source),handset.rca-1);
    call_text(x,y+143,w,18,1,handset.rca<0?(handset.rca==-1?"RCA mic off":"RCA ..."):source,handset.rca<0?C_WARN:dash_accent());
   }
   round_rect(x,y+b.h-44,w,36,6,dash_accent(),3);
   call_text(x+6,y+b.h-44,w-12,36,3,ui_tr("OK: Actions"),dash_accent());
  }
  return;
 }
 if(state<CALL_IDLE){
  call_text(x,y,w,b.h-37,3,call_label(),C_MUTED);
  round_rect(x,y+b.h-37,w,29,6,dash_accent(),3);
  call_text(x+6,y+b.h-37,w-12,29,1,ui_tr("OK: Phone"),dash_accent());
  return;
 }
 int compact=b.h<150,narrow=b.w<200,tab_h=compact?23:27,header=tab_h+(compact?8:12);
 int tab_y=y+(compact?5:7);
 call_meters(b,tab_y+tab_h/2,narrow?5:8);
 const char*labels[]={"Favourites","Recents"};
 x+=dash_tabs(DASH_CARD_PHONE,narrow?b.x+27:x+23,tab_y,narrow?b.w-56:w-49,tab_h,recents,2,labels,now);
 int total=dash_phone_count(recents),selected=recents?recent_index:contact_index;
 const struct Contact*rows=recents?recent_calls:contacts;
 if(!total){
  const char*empty=recents?(recent_refresh?ui_tr("Syncing"):directory_status.state==PB_READY?ui_tr("Empty"):directory_label()):ui_tr("Settings > Phone");
  call_text(x,y+header,w,b.h-header,1,empty,C_MUTED);return;
 }
 if(selected>=total)selected=total-1;
 int span=b.h-header-2,capacity=span/(compact?21:26);
 if(capacity<1)capacity=1;
 int visible=total>capacity?capacity:total;
 struct DashScroll list=dash_scroll_begin(DASH_CARD_PHONE,selected,total,visible,y+header,span,now);
 int rtl=ui_language_rtl();
 int tw=w-(total>visible?6:0),rx=x+(rtl&&total>visible?6:0);
 for(int i=0;i<list.end;i++){
  int idx=list.first+i,sel=idx==selected;
  int ty=y+header+span*i/visible-list.shift;
  int h=span*(i+1)/visible-span*i/visible-2;
  int extra=h>=37&&rows[idx].number[0]&&!streq(rows[idx].name,rows[idx].number);
  int radius=h>=40?(narrow?11:14):h>=25?(narrow?9:10):h>=21?9:8;
  int light=dash_row_light(idx,selected,now);
  if(sel)dash_contact_y=ty+h/2;
  if(light)round_rect(rx,ty,tw,h,6,C_ACTIVE,(15*light+8)/16);
  else if(i>0&&idx-1!=selected)round_rect(rx+(rtl?7:32),ty-2,tw-39,1,0,C_BORDER,6);
  u16 ink=hud_mix16(C_WHITE,C_ACTIVE_TEXT,light);
  int mpad=narrow?4:6,mgap=narrow?10:13;
  if(rtl){
   dash_monogram(rx+tw-mpad-radius,ty+h/2,radius,rows[idx].name,light);
   int right=rx+tw-2*radius-mpad-(mgap-mpad),left=rx+mpad;
   if(recents&&slen(rows[idx].time)==11){
    int time=width("88:88",0)+4;
    call_text(rx+4,ty,time,h,0,rows[idx].time+6,sel?ink:C_MUTED);
    left+=time+2;
   }
   int room=right-left;
   int face=dash_fit(rows[idx].name,room,h>=34?3:1),nw=width(rows[idx].name,face);
   if(nw>room)nw=room;
   dash_line(right-nw,ty,nw+1,h-(extra?16:0),face,rows[idx].name,ink);
   if(extra){
    int numw=width(rows[idx].number,0);if(numw>room)numw=room;
    dash_line(right-numw,ty+h/2+2,numw+1,17,0,rows[idx].number,sel?ink:C_MUTED);
   }
  }else{
   dash_monogram(rx+mpad+radius,ty+h/2,radius,rows[idx].name,light);
   int left=rx+2*radius+mgap,room=rx+tw-left-mpad;
   if(recents&&slen(rows[idx].time)==11){
    int time=width("88:88",0)+4;
    call_text(rx+tw-time-4,ty,time,h,0,rows[idx].time+6,sel?ink:C_MUTED);
    room-=time+2;
   }
   dash_line(left,ty,room,h-(extra?16:0),dash_fit(rows[idx].name,room,h>=34?3:1),rows[idx].name,ink);
   if(extra)dash_line(left,ty+h/2+2,room,17,0,rows[idx].number,sel?ink:C_MUTED);
  }
 }
 dash_scroll_end(list);
 if(total>visible){
  int thumb=span*visible/total;
  if(thumb<6)thumb=6;
  int offset=(span-thumb)*list.offset/((total-visible)*256);
  int sx=rtl?b.x+6:b.x+b.w-8;
  round_rect(sx,y+header,2,span,1,C_BORDER,6);
  round_rect(sx,y+header+offset,2,thumb,1,dash_accent(),15);
 }
}

#include "dashboard_widgets.h"

/* Width is signed so a reversal starts at the last presented camera pose.
 * The card and camera use the same eased displacement, including on a rapid
 * second BACK. Sampling happens once per UI frame, never per map vertex. */
static struct DashMotion {
 int ready,from,to,side,y0,y1,cy,active,clock0,clock1,clock,sync,resize;
 u32 at,duration;
} dash_motion;
static int dash_resizing_column(void){return dash_motion.active&&dash_motion.resize;}
static int dash_motion_from_full(void){
 return dash_motion.active&&dash_motion.from==0;
}

/* Reserve a street name only when the dashboard is actually showing it. */
static int dash_road_in_widget(void){
 if(!dash_motion.side||(dash_expanded&&!dash_motion.active)||sheet_page||modal!=MOD_NONE||
    freecam||rp_active||!gps_display_fix()||!roadctx.valid||!roadctx.street[0])return 0;
 if(dash_phone_overlay())return 0;
 if(dash_suggest_visible())return 0;
 return dash_active_card()==DASH_CARD_GPS&&!dash_pages[0];
}
static int dash_road_visible(void){
 /* The free-drive footer can name the street too. Do not print it a
  * second time on the road beneath, or hide it when a warning takes over. */
 if(dash_road_in_widget())return 1;
 return dash_motion.side&&!dash_expanded&&!freecam&&!rp_active&&gps_display_fix()&&
  !dash_card(HC_TURN)->box.a&&!dash_card(HC_ROAD)->kind&&roadctx.valid&&roadctx.street[0];
}
static int dash_label_margin(void){
 return !freecam&&!rp_active?dash_motion.side:0;
}

static int dash_has_camera(void);
static int dash_alert_height(void);
static int dash_guidance_stacked(int side){
 return side&&lg_hud_to&&(dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD||
  (dash_card(HC_TURN)->box.a&&(dash_has_camera()||dash_card(HC_TURN_NEXT)->box.a)));
}
static int dash_target_y(int side){
 if(!side)return 184;
 /* Keep a stable sightline for a whole drive. The main row and one
  * optional alert row fit below the car. Only dedicated lane guidance
  * needs a third row. A notice or camera never moves the car. */
 int guided=(trip.active&&!trip.paused)||lg_passive();
 int bottom=DASH_PILL_Y-DASH_MARGIN;
 if(guided)bottom-=DASH_ALERT_H+DASH_GAP;
 if(lg_hud_to)bottom-=LG_HUD_H+4;
 return bottom-23;
}
static int dash_label_top(int side){
 /* Transient glass sits over the label layer. Changing volume or adding
  * a stacked row must never invalidate the road map beneath it. */
 int top=dash_guidance(dash_card(HC_STATUS))?dash_card(HC_STATUS)->box.h+2*DASH_MARGIN:DASH_MARGIN;
 (void)side;
 return top+4;
}

static void dash_sample_camera(u32 now,int first){
 (void)forecast_panel_snapshot(now);
 struct DashMotion*m=&dash_motion;
 if(freecam||rp_active){m->active=0;m->to=m->side;m->y1=m->cy;return;}
 int want=(ts_active||dash_available(now))?dash_panel_width()*(pref.map_right?1:-1):0;
 int y=dash_target_y(want),clock=dash_panel_width();
 if(freecam_returning()&&!sheet_page)return;
 if(!m->ready||first||pref.dash_motion==2||freecam_returning()){
  *m=(struct DashMotion){.ready=1,.to=want,.side=want,.y1=y,.cy=y,.clock1=clock,.clock=clock};
 }else if(want!=m->to||y!=m->y1||clock!=m->clock1){
  int same_side=want&&m->to&&((want>0)==(m->to>0))&&((m->side>0)==(want>0))&&iabs32(m->side)>=DASH_WIDE;
  m->resize=same_side&&(want!=m->to||m->resize);
  m->clock0=m->clock;m->clock1=clock;
  m->from=m->side;m->y0=m->cy;m->to=want;m->y1=y;m->at=now;
  m->duration=pref.dash_motion==1?150u:300u;
  if(want==m->from&&y<m->y0)m->duration/=2;
  if(deck_view.wait_split&&want!=m->from&&want)m->duration=iabs32(want-m->from)>90?210:110;
  if(!want&&m->from&&deck_view.armed&&!deck_view.was_only&&pref.dash_motion==0)m->duration=410;
  m->active=1;
 }
 if(m->active){
  u32 age=now-m->at;
  int q=frame_ease(age,m->duration);
  /* Lift the card edges first so two taps do not fling the panel away. */
  if(m->duration==410)q=age<150?frame_ease(age,150)/32:8+hud_lerp(0,248,frame_ease(age-150,260));
  m->clock=hud_lerp(m->clock0,m->clock1,q);
  m->side=hud_lerp(m->from,m->to,q);m->cy=hud_lerp(m->y0,m->y1,q);
  if(q==256){m->active=0;m->resize=0;}
 }
 /* Do not flash a dashboard widget while the optical panel retracts to Full Map. */
 if(want||!m->side)m->sync=ts_active||qr_pill_presenting();
 int extent=iabs32(m->side);
 int seam=dash_map_seam(dash_expansion(extent));
 drive_cx=(W+m->side+(m->side<0?seam:-seam))/2;
 drive_cy=m->cy;
 /* Keep the marker above a warning until it has moved into the centre gap. */
 if(m->side&&m->from!=m->to&&(lg_hud_to||dash_has_camera()||dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD)){
  int ceiling=dash_target_y(m->side);
  if(extent<60)ceiling=hud_lerp(184,ceiling,extent*256/60);
  if(drive_cy>ceiling)drive_cy=ceiling;
 }
}

static struct HudBox dash_clock_pose(void){
 struct HudBox clock=dash_clock_box();
 if(dash_motion.active&&dash_motion.clock>0){
  clock.w=dash_motion.clock-2*DASH_MARGIN;
  clock.x=pref.map_right?DASH_MARGIN:W-DASH_MARGIN-clock.w;
 }
 return clock;
}
#include "dashboard_drive.h"
#include "driving_deck.h"

/* The speed and turn halves separate along the same curve as the map.
 * Keep follow-up instructions above the turn throughout. */
static void dash_followup(struct HudBox base,const struct HudCard*road,const struct HudCard*next,u32 now,int sign){
  int next_a=hud_pose(&hud_tween[HC_TURN_NEXT],now).a;
  const struct HudCard*nc=next->box.a?next:(next_a&&hud_tween[HC_TURN_NEXT].previous.box.a?&hud_tween[HC_TURN_NEXT].previous:0);
  if(sign&&nc&&next_a){
   struct HudBox then=dash_half(base,1);
   int gap=lg_hud_to?4:DASH_GAP;
   then.x+=DASH_GAP/2;then.w-=DASH_GAP/2;
   then.h=dash_alert_height();then.y-=then.h+gap;
   then.a=next_a;then.y+=(256-next_a)*gap/256;
   then=dash_slot(base,then);
   dash_glass(then,0);
   int ink=hud_ink_alpha;hud_ink_alpha=(next_a+8)>>4;
   dash_manoeuvre(then,nc,1);
   hud_ink_alpha=ink;
  }else if(!sign)dash_alert_row(base,road,next,now);
}
static void dash_free_tail(struct HudBox tail){
 const char*street=gps_display_fix()?hud_current_road_name():"";
 if(*street&&!dash_road_in_widget()){
  int room=tail.w-12;
  char line[193],rest[193];
  if(width(street,1)>room&&hud_split_title(street,1,room,line,rest)){
   call_text(tail.x+6,tail.y+tail.h/2-20,room,20,1,line,C_WHITE);
   call_text(tail.x+6,tail.y+tail.h/2,room,20,1,rest,C_WHITE);
  }else call_text(tail.x+6,tail.y,room,tail.h,3,street,C_WHITE);
 }else if(dash_active_card()==DASH_CARD_TRIP&&!dash_pages[DASH_CARD_TRIP]){
  char alt[24]="--";
  if(gps.alt_valid)gps_altitude_text(alt,sizeof(alt),gps.alt_dm);
  dash_metric(tail.x,tail.y,tail.w,tail.h,ui_tr("Altitude"),alt,dash_accent());
 }else{
  char dist[24]="";append_miles_hud(dist,sizeof(dist),ts_live.cur.dist_m);
  dash_metric(tail.x,tail.y,tail.w,tail.h,ui_tr("Distance"),dist,C_WHITE);
 }
}
static void dash_drive(int x,int w,int q,u32 now){
 const struct HudCard*speed=dash_card(HC_SPEED),*turn=dash_card(HC_TURN);
 const struct HudCard*road=dash_card(HC_ROAD),*next=dash_card(HC_TURN_NEXT);
 const struct HudCard*status=dash_card(HC_STATUS);
 int cluster=deck_fraction(now);
 int pad=hud_lerp(dash_map_seam(q),0,cluster);
 struct HudBox base=dash_drive_box(x,w,pad);
 struct HudBox left=dash_half(base,0),right=dash_half(base,1);
 /* Read the outgoing name as well as the target. Position and content
  * have independent clocks, so a street change can reverse a dismissal. */
 const struct HudTween*street=&hud_tween[HC_ROAD_NAME];
#ifdef HOST_TEST
 dash_presented_road=(struct HudBox){0};
#endif
 int fade=16,shift=0;
 const struct HudCard*label=hud_ink_card(street,now,&fade,&shift);
 int visibility=hud_pose(street,now).a;
 if(dash_guidance(status)){
  if(!dash_notice_blocked()&&modal==MOD_NONE){
   if(pad||q<256)hud_draw_guidance_in_map(now,base.x,pad,base.w,q);
   else hud_draw_guidance(now);
  }
 }else if(cluster<128||q){
  int saved=hud_ink_alpha;
  if(!q)hud_ink_alpha=saved*(256-2*cluster)/256;
  dash_paint_notices(now,base.x,pad,base.w,q,0);
  hud_ink_alpha=saved;
 }
 int camera=dash_has_camera(),sign=road->kind==HUD_ROAD_SIGNBOARD;
 int paired=turn->box.a||camera;
 /* Signboard shields keep regional colours. Lanes use the native cached
  * lane masks, with placement relative to this view's turn stack. */
 /* Signboards and cameras share the same slot. hud_driver_prepare
  * chooses the camera first and re-evaluates the sign after the alert. */
 int advisory=sign||camera;
 if(sign&&!q){
  struct HudBox plate=dash_sign_box(base,next->box.a!=0);
  dash_sign(dash_slot(base,plate),road);
 }
 if(lg_hud_cache.valid&&lg_hud_alpha_raw(now)){
  int above=(turn->box.a&&next->box.a)||((sign||(camera&&turn->box.a))&&q<256);
  int gap=(above&&!q)?4:DASH_GAP,lg_gap=(above&&!q)?4:LG_HUD_GAP;
  int ly=base.y-lg_gap-LG_HUD_H-(above?dash_alert_height()+gap:0);
  int lane_w=hud_lerp(lg_hud_cache.lw,base.w,q?0:cluster);
  struct HudBox lanes=hud_box(base.x+base.w-lane_w,ly,lane_w,LG_HUD_H);
  lanes.a=lg_hud_alpha_raw(now);lg_draw_strip(dash_slot(base,lanes));
 }
 int red=hud_speed_red(now);
 if(!turn->box.a&&camera&&hud_camera_red(now)>red)red=hud_camera_red(now);
 if(q){
  int from=(W-dash_column_width()-3*DASH_MARGIN)/2;
  right.w=left.w=hud_lerp(from,HUD_SIDE_W,q);
  right.x=base.x+base.w-right.w;
  int gap=right.x-left.x-left.w;
  int free_pill=!paired&&!advisory&&speed->box.a;
  int pill_w=free_pill?hud_lerp(2*from,HUD_SIDE_W,q):left.w;
  struct HudBox speed_box=dash_slot(base,left);
  if(free_pill){
   /* Morph the free-drive speed pill seamlessly between Full Map (HUD_SIDE_W)
    * and Split (2*from), fading the divider and tail inside the open glass. */
   struct HudBox pill=dash_slot(base,hud_box(left.x,base.y,pill_w,base.h));
   dash_glass(pill,hud_speed_red(now));
   dash_speed(speed_box,speed,now);
   if(q<96){
    int saved=hud_ink_alpha,ox=clip_x,orr=clip_right;
    int dx=pref.map_right?speed_box.x:speed_box.x+speed_box.w;
    int open_l=pref.map_right?pill.x+3:dx+2;
    int open_r=pref.map_right?dx-2:pill.x+pill.w-3;
    hud_ink_alpha=(saved*(96-q)+48)/96;
    if(hud_ink_alpha){
     if(clip_x<pill.x+3)clip_x=pill.x+3;
     if(clip_right>pill.x+pill.w-3)clip_right=pill.x+pill.w-3;
     dash_divider(dx,base.y+8,base.h-16);
     if(open_l>clip_x)clip_x=open_l;
     if(open_r<clip_right)clip_right=open_r;
     if(clip_x<clip_right){
      int open_cx=pref.map_right?(pill.x+dx)/2:(dx+pill.x+pill.w)/2;
      dash_free_tail(hud_box(open_cx-from/2,base.y,from,base.h));
     }
    }
    hud_ink_alpha=saved;clip_x=ox;clip_right=orr;
   }
  }else if(speed->box.a){dash_glass(speed_box,hud_speed_red(now));dash_speed(speed_box,speed,now);}
  if(turn->box.a){
   struct HudBox turn_box=dash_slot(base,right);
   dash_glass(turn_box,0);dash_manoeuvre(turn_box,turn,0);
   if(next->box.a){
    struct HudBox then=right;
    then.h=dash_alert_height();then.y-=then.h+DASH_GAP;
    /* A follow-up stays attached to the turn as the two halves split. */
    then=dash_slot(base,then);
    dash_glass(then,0);dash_manoeuvre(then,next,1);
   }
  }
  int name_gap=right.x-left.x-pill_w;
  if(advisory){
   struct HudBox cam=right;
   int end_w=W-2*(HUD_SIDE_W+2*DASH_MARGIN);
   if(turn->box.a||sign){
    /* Centre horizontally before descending into the gap. Until then the
     * complete camera card stays on the row above the speed and turn. */
    int step=gap<152?gap*256/152:256;
    int drop=gap>152?(gap-152)*256/(end_w+2*DASH_MARGIN-152):0;
    if(drop>256)drop=256;
    int start_w=next->box.a?from:2*from;
    int ah=dash_alert_height();
    /* A one-line sign can wrap as the instruments separate. Reserve the
     * second line before shrinking the available width. */
    if(sign&&road->title[0]&&ah<40)ah=40;
    cam.w=step<256?hud_lerp(start_w,140,step):hud_lerp(140,end_w,drop);
    cam.x=hud_lerp(base.x,base.x+(base.w-cam.w)/2,step);
    cam.y=hud_lerp(base.y-DASH_GAP-ah,base.y,drop);
    cam.h=hud_lerp(ah,base.h,drop);
   }else{
    cam.w=hud_lerp(from,end_w,q);
    cam.x=base.x+base.w-cam.w-hud_lerp(0,HUD_SIDE_W+DASH_GAP,q);
    if(cam.x<left.x+left.w+DASH_GAP)cam.x=left.x+left.w+DASH_GAP;
   }
   cam=dash_slot(base,cam);
   if(sign)dash_sign(cam,road);
   else{dash_glass(cam,hud_camera_red(now));dash_camera(cam,road,now);}
  }else if(visibility&&name_gap>2*DASH_GAP+24&&(!free_pill||q>128)){
   /* Blend in as space opens between the two moving instruments. */
   int room=name_gap-2*DASH_GAP;
   int fit=room>=120?256:(room-24)*256/96;
   if(free_pill)fit=(fit*(q-128)*2+128)>>8;
   struct HudBox name=hud_box(left.x+pill_w+DASH_GAP,base.y+base.h-34,room,34);
   name.a=(visibility*fit+128)>>8;
   name.y+=hud_lerp(9,0,name.a);
   name=dash_slot(base,name);
#ifdef HOST_TEST
   dash_presented_road=name;
#endif
   dash_glass(name,0);
   int save=hud_ink_alpha;
   hud_ink_alpha=(fade*name.a+128)>>8;
   if(hud_ink_alpha)call_text(name.x+8,name.y+shift,name.w-16,name.h,1,label->title,C_WHITE);
   hud_ink_alpha=save;
  }
  return;
 }
 if(cluster){
  int saved=hud_ink_alpha;
  int fade=cluster<128?256-2*cluster:0;
  if(!fade){
   if(turn->box.a)dash_followup(base,road,next,now,sign);
   if(cluster>128)deck_footer(base,turn,road,now,(cluster-128)*2);
   return;
  }
  hud_ink_alpha=(saved*fade+128)/256;
 }
 if(!paired&&speed->box.a){
  dash_glass(base,red);
  struct HudBox speed_box=dash_slot(base,left),tail=dash_slot(base,right);
  dash_speed(speed_box,speed,now);
  dash_divider(pref.map_right?speed_box.x:tail.x,base.y+8,base.h-16);
  dash_free_tail(tail);
  return;
 }
 if(!paired)return;
 struct HudBox speed_box=dash_slot(base,left),turn_box=dash_slot(base,right);
 dash_glass(speed->box.a?base:turn_box,red);
 if(speed->box.a)dash_speed(speed_box,speed,now);
 if(speed->box.a)dash_divider(pref.map_right?speed_box.x:turn_box.x,base.y+8,base.h-16);
 if(turn->box.a){
  dash_manoeuvre(turn_box,turn,0);
  dash_followup(base,road,next,now,sign);
 }else if(camera)dash_camera(turn_box,road,now);

}

/* --- Standalone Dashboard Input Dispatch --- */
static int dash_card_interactive(int card){
 if(card==DASH_CARD_PHONE)return 1;
 if(card==DASH_CARD_NEARBY)return 1;
 if(card==DASH_CARD_NAV&&!dash_journey())return 1;
 return 0;
}
/* Soft keys walk the tabs before crossing a widget boundary. Entering a
 * widget from the right selects its last tab, so each step is reversible. */
static void dash_select_category(int cat){
 dash_nearby_cat=cat;dash_nearby_sel=0;dash_nearby_pick=0;
}
static void dash_cycle_card(int dir){
 dash_nearby_pick=0;
 int list[DASH_CARD_COUNT],n=dash_dock_list(list);
 int current=dash_active_card(),calling=hw_bluetooth_enabled&&handset.state>=CALL_RING;
 if(dash_phone_overlay()){
  if(handset.state!=CALL_ACTIVE)return;
  dash_call_minimized=1;
  current=DASH_CARD_PHONE;
 }else if(current==DASH_CARD_NEARBY){
  int next=dash_nearby_cat+dir;
  if(next>=0&&next<NEARBY_CAT_COUNT){dash_select_category(next);return;}
 }else if(current==DASH_CARD_PHONE&&!calling&&dash_phone_recent()==(dir<0)){
  pref.dash_card=dir>0?DASH_PREF_RECENTS:DASH_CARD_PHONE;
  prefs_mark_dirty();return;
 }
 if(n==1&&list[0]==current)return;
 int idx=0;
 while(idx<n&&list[idx]!=current)idx++;
 int next=list[idx==n?(dir<0?n-1:0):wrap_focus(idx,dir,n)];
 if(next==DASH_CARD_NEARBY)dash_select_category(dir<0?NEARBY_CAT_COUNT-1:0);
 if(next==DASH_CARD_PHONE&&calling)dash_call_minimized=0;
 dash_slide.step=dir;
 pref.dash_card=next==DASH_CARD_PHONE&&!calling&&dir<0?DASH_PREF_RECENTS:next;
 prefs_mark_dirty();
}

static int dash_call_key(int code,u32 now){
 int st=dash_sync_call_state();
 if(st<CALL_RING||dash_call_minimized||dash_expanded||dash_call_yielded())return 0;
 if(st==CALL_RING&&(code==K_MENU||code==K_MAP))return 1;
 if(code==K_ESC||code==K_SR){
  if(st==CALL_ACTIVE&&!call_actions)dash_cycle_card(code==K_ESC?-1:1);
  return 1;
 }
 if(code==K_BACK){
  if(st==CALL_ACTIVE||st==CALL_DIAL){
   call_actions=call_row=0;call_serial++;
   memzero(&deck_view,sizeof(deck_view));
   dash_expanded=1;render_background_dirty=1;return 1;
  }
  if(call_actions){call_actions=call_row=0;call_serial++;return 1;}
  return 1;
 }
 if(code==K_UP||code==K_DOWN||code==K_LEFT||code==K_RIGHT||code==K_ROTCCW||code==K_ROTCW){
  int count=st==CALL_RING?2:call_actions?(st==CALL_MULTI?2:3):0;
  if(count){
   int dir=(code==K_UP||code==K_LEFT||code==K_ROTCCW)?-1:1;
   call_row=wrap_focus(call_row,dir,count);
   call_serial++;
  }
  return 1;
 }
 if(code==K_ENTER){
  if(now-call_guard<400||handset.busy||(call_pending&&now-call_pending<1800)||now-handset.stamp>2200)return 1;
  struct CallRequest r={now,handset.token,0,{0}};
  if(st==CALL_RING)r.action=call_row?CALL_END:CALL_ANSWER;
  else if(st>=CALL_DIAL){
   if(!call_actions||!call_row){call_actions=!call_actions;call_row=0;call_serial++;return 1;}
   r.action=call_row==1?CALL_RELEASE:CALL_END;
  }
  if(r.action&&call_write(CALL_REQUEST ".new",CALL_REQUEST,&r,sizeof(r))){
   call_pending=now;
   if(r.action==CALL_RELEASE){call_actions=call_row=0;call_serial++;}
  }
  return 1;
 }
 return 0;
}

static int dash_key(int code,u32 now){
 int card=dash_active_card();
 if(code==K_BACK&&!dash_expanded&&card==DASH_CARD_NEARBY&&dash_nearby_pick){
  dash_nearby_pick=0;return 1;
 }
 if(code==K_BACK||(dash_expanded&&(code==K_UP||code==K_DOWN||code==K_ESC||code==K_SR))){
  if(dash_expanded){
   int k=dash_suggest_live_kind(now);
   if(k)hud_inv_extend(k,now,15000u);
  }
  dash_nearby_pick=0;
  if(code==K_BACK)deck_back(now);
  else dash_expanded=0;
  render_background_dirty=1;return 1;
 }
 int phone=!dash_expanded&&card==DASH_CARD_PHONE;
 int interactive=!dash_expanded&&dash_card_interactive(card);
 /* Console rotation scrolls interactive lists, and skips BT tracks elsewhere. */
 if(!interactive&&(code==K_ROTCCW||code==K_ROTCW))code=code==K_ROTCW?K_RIGHT:K_LEFT;
 if(code==K_LEFT||code==K_RIGHT){
  if(bt_controls_available()&&handset.state<CALL_RING)
   bt_transport_command(code==K_LEFT?BT_TRANSPORT_PREVIOUS:BT_TRANSPORT_NEXT);
  return 1;
 }
 if(code==K_ESC||code==K_SR){dash_cycle_card(code==K_ESC?-1:1);return 1;}
 int recent=phone&&dash_phone_recent();
 int*sel=recent?&recent_index:&contact_index;
 if(code==K_UP||code==K_DOWN||code==K_ROTCCW||code==K_ROTCW){
  int dir=code==K_UP||code==K_ROTCCW?-1:1;
  if(phone&&handset.state==CALL_IDLE){
   int count=dash_phone_count(recent);
   if(count){*sel=wrap_focus(*sel,dir,count);call_serial++;}
  }else if(!dash_expanded&&card==DASH_CARD_NAV&&!dash_journey()){
   struct DashGoItem items[DASH_GO_MAX];
   int count=dash_go_items(items);
   if(count){dash_go_sel=wrap_focus(dash_go_sel,dir,count);}
  }else if(!dash_expanded&&card==DASH_CARD_NEARBY){
   if(dash_nearby_pick){dash_nearby_pick_sel=wrap_focus(dash_nearby_pick_sel,dir,2);}
   else{int count=dash_nearby_row_count();if(count){dash_nearby_sel=wrap_focus(dash_nearby_sel,dir,count);}}
  }else if(!phone){
   struct ForecastPanelSnapshot wx=dash_weather(now);
   int dots=dash_dock_count()>1?DASH_DOTS_H:0;
   int h=DASH_BODY_H-dash_stack.extra-dash_media_space(dash_stack.media)-dots;
   dash_pages[card]=wrap_focus(dash_pages[card],dir,dash_page_count(card,h,&wx));
  }
  return 1;
 }
 if(code!=K_ENTER)return 0;
 if(phone){
  if(handset.state<CALL_IDLE){menu_open(P_TELEPHONE,0,now);return 1;}
  if(handset.state==CALL_IDLE&&*sel>=0&&*sel<dash_phone_count(recent)&&now-call_guard>=400&&
     !handset.busy&&!(call_pending&&now-call_pending<1800)&&now-handset.stamp<=2200){
   struct CallRequest r={now,handset.token,CALL_START,{0}};
   copystr(r.number,sizeof(r.number),(recent?recent_calls:contacts)[*sel].number);
   if(r.number[0]&&call_write(CALL_REQUEST ".new",CALL_REQUEST,&r,sizeof(r)))call_pending=now;
  }
  return 1;
 }
 if(!dash_expanded&&card==DASH_CARD_NAV){
  if(dash_journey()){
   rp_open_itinerary(trip.active_idx,now);return 1;
  }
  struct DashGoItem items[DASH_GO_MAX];
  int count=dash_go_items(items);
  if(count&&dash_go_sel>=0&&dash_go_sel<count){
   trip_itinerary_new(items[dash_go_sel].name,items[dash_go_sel].lat,items[dash_go_sel].lon);
   rp_open_itinerary(0,now);
  }else rp_open_itinerary(trip_itinerary()->active_idx,now);
  return 1;
 }
 if(!dash_expanded&&card==DASH_CARD_INTEL){
  if(dash_journey()){
   if(traffic_offer_valid()){rp_open_itinerary(trip.active_idx,now);return 1;}
   if(ml_park_valid){menu_open_parking(now);return 1;}
   if(ml_stop_valid){menu_open_stop(now);return 1;}
  }else{
   struct SavedPlace sug;
   if(suggested_place(&sug)&&sug.name[0]){
    trip_itinerary_new(sug.name,sug.lat,sug.lon);
    rp_open_itinerary(0,now);
    return 1;
   }
  }
 }
 if(!dash_expanded&&card==DASH_CARD_NEARBY){
  if(dash_nearby_pick){
   const struct NearbyPoi poi=dash_nearby_pick_poi;
   int action=dash_nearby_pick_sel;
   dash_nearby_pick=0;
   ml_record_poi_use(poi.kind,poi.lat,poi.lon,poi.name);
   if(action==0&&trip.active){
    int idx=trip_itinerary_add(nearby_insert_index(&poi),poi.name,poi.lat,poi.lon);
    if(idx>=0)rp_open_itinerary(idx,now);
    else notice_fail(ui_tr("Trip full - stop not added"));
   }else{
    trip_itinerary_new(poi.name,poi.lat,poi.lon);
    rp_open_itinerary(0,now);
   }
   return 1;
  }
  int total=dash_nearby_row_count();
  if(dash_nearby_sel>=0&&dash_nearby_sel<total){
   const struct NearbyPoi*poi=&nearby_pois[dash_nearby_sel];
   if(trip.active){
    dash_nearby_pick=1;dash_nearby_pick_sel=0;dash_nearby_pick_poi=*poi;
   }else{
    ml_record_poi_use(poi->kind,poi->lat,poi->lon,poi->name);
    trip_itinerary_new(poi->name,poi->lat,poi->lon);
    rp_open_itinerary(0,now);
   }
  }
  return 1;
 }
 if(handset.state>=CALL_RING){
  dash_expanded=dash_call_minimized=0;render_background_dirty=1;
 }else if(bt_controls_available())bt_transport_command(BT_TRANSPORT_PLAY_PAUSE);
 else if(!dash_expanded&&card==DASH_CARD_GPS&&dash_pages[DASH_CARD_GPS]&&gps.fix){
  const char*nm=hud_current_road_name();
  add_fave_place(nm&&nm[0]?nm:"MAP POINT",gps.lat,gps.lon);
 }else if(bt_source_selected()&&hw_bluetooth_enabled&&!btui.connected)menu_open(P_PHONE,0,now);
 return 1;
}

#include "workspace.h"
/* Drive, Settings and both sync surfaces use exactly the same moving
 * column. A Full Map reveal translates the panel without scaling its text. */
static struct HudBox dash_body_pose(int extent,int left,int extra){
 int panel=dash_resizing_column()?extent:dash_panel_width();
 int sx=left?extent-panel+DASH_MARGIN:W-extent+DASH_MARGIN;
 return hud_box(sx,DASH_BODY_Y+extra,panel-2*DASH_MARGIN,DASH_BODY_H-extra);
}
#include "dashboard_sync.h"

static void dashboard_paint(u32 now){
 hud_inv_disarm();ni_action_drawn=0;
 dash_sync_call_state();
 if(ts_active)return;
 if(dash_wide_editor(now))return;

 /* Preview owns the map camera even while a sheet has input focus. Do
  * not resume the driving camera or draw a second dock underneath it. */
 if((rp_active||freecam)&&(sheet_page||modal!=MOD_NONE||qr_pill_presenting())){
  dash_bay_draw(dash_panel_width(),pref.map_right);
  struct HudBox clock=dash_clock_box();
  dash_clock(clock);
  if(qr_pill_presenting())dash_sync_draw(dash_qr_box(256),now);
  else if(sheet_page&&modal==MOD_NONE)
   dash_settings(hud_box(clock.x,DASH_BODY_Y,clock.w,DASH_BODY_H),now);
  return;
 }
 /* Entering or exiting Route Preview: smooth synchronized transition with unified top bar. */
 if(!sheet_page&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()&&
    freecam_transition_active()&&(freecam_returning()||(rp_active&&freecam_anim_tilt_from>0))){
  dash_preview_transition(now);return;
 }

 /* Keep the driving clock on the same edge throughout Trips. */
 if(!sheet_page&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()&&(rp_active)){
  rp_draw_overlay(now);
  if(dash_idle_preview())dash_paint_notices(now,0,0,W,256,0);
  dash_clock(dash_clock_box());
  return;
 }

 if(!dash_eligible(now)){dash_clock(dash_clock_box());return;}

 int side=dash_motion.side,extent=side<0?-side:side;
 int left=side>0||(!side&&pref.map_right);
 int x=left?extent:0,mw=W-extent;
 int extra=dash_stack.extra;
 int q=dash_expansion(extent);
 int seam=dash_map_seam(q);
 if(left)x-=seam;
 mw+=seam;
 if(extent)deck_surface(x,mw,q,now,256);
 int ink=hud_ink_alpha;
 dash_drive(x,mw,q,now);hud_ink_alpha=ink;
 dash_clock_view(dash_clock_pose(),extra,now,q);
 if(!extent||(!qr_pill_presenting()&&modal!=MOD_NONE))return;
 struct HudBox body=dash_body_pose(extent,left,extra);
 if(qr_pill_presenting())dash_sync_draw(body,now);
 else if(dash_motion.sync&&dash_expanded){
  body.a=256-frame_ease(now-dash_motion.at,dash_motion.duration);
  if(body.a)dash_glass(body,0);
 }
 else if(sheet_page)dash_settings(body,now);
 else if(qr_returning(now)){
  /* Bring the widgets back over clean glass, never a retained QR image. */
  int saved=hud_ink_alpha,q=frame_ease(now-qr_closed_ms,qr_transition_ms());
  hud_ink_alpha=(q*16+128)>>8;
  dash_draw_side_card(body,now);
  hud_ink_alpha=saved;
 }else dash_draw_side_card(body,now);
 return;
}
