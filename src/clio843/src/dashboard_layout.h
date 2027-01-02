/* Only confirmed playback on the selected input owns a player. Metadata
 * can survive pause, a radio source change or even a phone disconnect. */
enum { DASH_JOURNEY_H=24, DASH_MEDIA_H=52, DASH_DOTS_H=10, DASH_CONTROL_ROWS=18 };
static int dash_playing(void){
 return bt_controls_available()&&btui.playing&&handset.state<CALL_RING;
}
/* Retain the paused session for the same peer across a radio link drop.
 * A fresh peer must start playback. Never resume the phone from the UI. */
static char dash_media_peer[sizeof(btui.device_addr)];
static int dash_player_visible(void){
 if(!bt_source_selected()){dash_media_session=0;return 0;}
 if(bt_link_stream)return 0;
 if(!btui.connected){
  if(!dash_media_peer[0])dash_media_session=0;
  return 0;
 }
 if(!streq(dash_media_peer,btui.device_addr)){
  if(!btui.device_addr[0]&&!btui.playing)return 0;
  copystr(dash_media_peer,sizeof(dash_media_peer),btui.device_addr);dash_media_session=0;
 }
 if(dash_playing())dash_media_session=1;
 return dash_media_session&&!pref.dash_media_status&&handset.state<CALL_RING;
}
static int dash_metadata(void){
 return bt_controls_available()&&(reading_present(btui.title)||reading_present(btui.artist)||reading_present(btui.album));
}
static int dash_journey(void){
 return route_status==R_READY&&trip.active&&!trip.paused;
}
static int dash_phone_overlay(void){
 return hw_bluetooth_enabled&&handset.state>=CALL_RING&&!dash_call_minimized&&!dash_call_yielded();
}
struct DashStack {
 int ready,active,target,route,media,extra,from_media,from_extra;
 int road,from_road,road_extra;
 u32 at,ms;
};
static struct DashStack dash_stack;
/* One track and one byline. Keep the player footprint and controls stable
 * through long titles, partial metadata, pauses and track changes. */
static struct {
 char first[193],detail[193];
 char prev_first[193],prev_detail[193];
 int room,scroll,shown,timed,prev_timed,slide_active,slide_dir;
 u32 hash,at,prev_age,slide_at;
} dash_track;
static int dash_track_sliding(u32 now){
 if(!dash_track.slide_active||pref.dash_motion==2)return 0;
 u32 ms=pref.dash_motion?120u:180u;
 return (s32)(now-dash_track.slide_at)<(s32)ms;
}
static int dash_media_height(u32 now){
 int visible=dash_player_visible();
 int shown=visible&&!dash_expanded&&!sheet_page&&!rp_active&&!freecam&&!ts_active&&modal==MOD_NONE&&!qr_pill_presenting();
 if(shown&&!dash_track.shown){dash_track.at=now;dash_track.slide_active=0;}
 dash_track.shown=shown;
 if(!visible){dash_track.slide_active=0;return 0;}
 const char*title=reading_present(btui.title)?btui.title:
   reading_present(btui.artist)?btui.artist:reading_present(btui.album)?btui.album:ui_tr("Bluetooth");
 const char*byline=reading_present(btui.artist)&&!streq(title,btui.artist)?btui.artist:
   reading_present(btui.album)&&!streq(title,btui.album)?btui.album:"";
 int room=dash_column_width()-2*DASH_MARGIN-22-22;
 if(room==dash_track.room&&streq(title,dash_track.first)&&streq(byline,dash_track.detail)){
  dash_track.timed=hud_playback.valid;
  if(dash_track.slide_active&&!dash_track_sliding(now))dash_track.slide_active=0;
  return DASH_MEDIA_H;
 }
 int track_changed=dash_track.first[0]&&(!streq(title,dash_track.first)||!streq(byline,dash_track.detail));
 if(shown&&track_changed&&pref.dash_motion!=2&&room==dash_track.room){
  copystr(dash_track.prev_first,sizeof(dash_track.prev_first),dash_track.first);
  copystr(dash_track.prev_detail,sizeof(dash_track.prev_detail),dash_track.detail);
  dash_track.prev_timed=dash_track.timed;
  dash_track.prev_age=now-dash_track.at;
  dash_track.slide_at=now;
  dash_track.slide_dir=(bt_transport_press.kind==BT_TRANSPORT_PREVIOUS&&hud_pulse_live(&bt_transport_press,now))?-1:1;
  dash_track.slide_active=1;
 }else if(room!=dash_track.room)dash_track.slide_active=0;
 copystr(dash_track.first,sizeof(dash_track.first),title);
 copystr(dash_track.detail,sizeof(dash_track.detail),byline);
 dash_track.room=room;dash_track.at=now;dash_track.timed=hud_playback.valid;
 dash_track.scroll=ink_bounds(title,3)->w>room||(*byline&&ink_bounds(byline,0)->w>room);
 u32 hash=mob_hash(2166136261u,title,slen(title)+1);
 dash_track.hash=mob_hash(hash,byline,slen(byline));
 return DASH_MEDIA_H;
}
static int dash_media_space(int h){return h+(h<DASH_GAP?h:DASH_GAP);}

static void dash_stack_pose(u32 now){
 struct DashStack*s=&dash_stack;
 if(!s->active)return;
 int q=frame_ease(now-s->at,s->ms);
 s->media=hud_lerp(s->from_media,s->target,q);
 s->extra=hud_lerp(s->from_extra,s->route?DASH_JOURNEY_H:0,q);
 s->road_extra=hud_lerp(s->from_road,s->road,q);
 if(q==256)s->active=0;
}
static void dash_stack_sample(u32 now){
 struct DashStack*s=&dash_stack;
 /* Keep the departing dashboard card heights stable while sliding out into
  * Trips Preview even if a live-origin route recalculation starts on entry. */
 if(s->ready&&rp_active&&freecam_transition_active())return;
 int route=dash_journey()&&!ts_active&&!sheet_page&&!qr_pill_presenting()&&(!dash_phone_overlay()||dash_expanded)&&modal==MOD_NONE,media=dash_media_height(now);
 /* The instrument header belongs to the route, even while another
  * surface temporarily needs the ETA row on the widget side. */
 int road=dash_journey()?DASH_JOURNEY_H:0;
 int extra=route?DASH_JOURNEY_H:0;
 if(dash_phone_overlay()&&freecam_returning()){
  *s=(struct DashStack){.ready=1,.road=road,.road_extra=road};return;
 }
 if(pref.dash_motion==2||rp_active||freecam||!s->ready){
  *s=(struct DashStack){.ready=1,.target=media,.route=route,.media=media,.extra=extra,.road=road,.road_extra=road};
  return;
 }
 if(s->target!=media||s->route!=route||s->road!=road){
  s->from_road=s->road_extra;s->road=road;
  s->from_media=s->media;s->from_extra=s->extra;s->target=media;s->route=route;
  s->at=now;s->ms=pref.dash_motion?145:250;s->active=1;
 }
 dash_stack_pose(now);
}

static void dash_journey_line(struct HudBox b,int extra,u32 now,int compact){
 if(!dash_journey()||extra<12)return;
 char text[48]="",dist[32]="",duration[40];
 struct RoutePrediction prediction=route_prediction(now);
 int arrival=pref.dash_arrival&&local_clock_minutes()>=0;
 const char*gap=b.w<190?" ":"  ";
 if(arrival){
  appendstr(text,sizeof(text),prediction.personal?"ETA+":"ETA");
  appendstr(text,sizeof(text),gap);
  append_arrival_clock(text,sizeof(text),prediction.total_ds);
 }else{
  hud_journey_duration(duration,sizeof(duration),prediction);
  if(prediction.personal){
   appendstr(text,sizeof(text),"ETA+");
   appendstr(text,sizeof(text),gap);
  }
  appendstr(text,sizeof(text),duration);
 }
 append_miles_hud(dist,sizeof(dist),route_path_m());
 int ink=hud_ink_alpha,cy=b.y+b.h+extra/2;
 hud_ink_alpha=extra>=22?ink:extra*ink/22;
 int pad=b.w<176?8:10,x=b.x+pad,w=b.w-2*pad;
 if(compact<128)dash_rule(b,b.y+b.h);
 if(dash_sport_digits()&&(sp_has_digits(text)||sp_has_digits(dist))){
  int face=0;
  if(sp_reading_width(dist,face)+sp_reading_width(text,face)+6>w)face=-1;
  int right=sp_reading_width(dist,face);
  if(right+sp_reading_width(text,face)+6<=w){
   sp_reading(x,cy-10,w-right-6,20,face,text,dash_accent(),-1);
   sp_reading(x+w-right,cy-10,right,20,face,dist,C_MUTED,1);
   hud_ink_alpha=ink;
   return;
  }
 }
 int right=width(dist,1);
 int face=dash_fit(text,w-right-6,3);
 dash_line(x,cy-10,w-right-6,20,face,text,dash_accent());
 dash_line(x+w-right,cy-10,right,20,1,dist,C_MUTED);
 hud_ink_alpha=ink;
}
