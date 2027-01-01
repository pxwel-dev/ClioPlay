/* Unified Dashboard Suggestion Card for Intelligent Navigation v6.0.
 * Renders timed invitations inside the main widget slot while keeping the
 * media playback widget below intact. Full Map shows a compact heads-up
 * corner pill ("BACK to review") that hands off seamlessly into this card. */
#pragma once

static void dash_cycle_card(int dir);
static int dash_motion_from_full(void);

struct DashSugSnap {
 int kind, count, focus;
 u32 serial, remaining_ms;
 struct SavedPlace dest;
 struct MobPoint point;
 char title[193];
};

static struct {
 int visible;
 int kind, count, focus, old_focus;
 u32 serial, shown_ms;
 struct SavedPlace dest;
 struct MobPoint point;
 char title[193];
 int trans_active, trans_entering;
 u32 trans_at, trans_ms;
 struct DashSugSnap departing;
 int focus_anim;
 u32 focus_at, focus_ms;
} dash_sug;

static int dash_suggest_eligible(void){
 return screen==SCR_MAP&&!sheet_page&&!rp_active&&!freecam&&!ts_active&&
  modal==MOD_NONE&&!qr_pill_presenting()&&!dash_phone_overlay();
}

static int dash_suggest_probe(u32 now,int*out_kind,u32*out_serial,struct SavedPlace*out_dest,
                              struct MobPoint*out_point,char*out_title,unsigned cap){
 if(out_title&&cap)out_title[0]=0;
 if(mob_stop_prompt_active()&&hud_inv_remaining(HUD_INV_ARRIVAL,now)){
  if(out_kind)*out_kind=HUD_INV_ARRIVAL;
  if(out_serial)*out_serial=mob_stop_prompt_serial;
  if(out_point)*out_point=mob_stop.anchor;
  if(out_title&&cap)copystr(out_title,cap,ui_tr("Still on this trip?"));
  return 1;
 }
 if(trip.active&&route_status==R_READY&&ni_history_enabled()&&pref.nav_autonomy!=NI_MANUAL&&
    pref.destination_predictions&&ml_park_valid&&hud_inv_remaining(HUD_INV_PARKING,now)){
  if(out_kind)*out_kind=HUD_INV_PARKING;
  if(out_serial)*out_serial=ml_park_serial;
  if(out_point)*out_point=ml_park_point;
  if(out_title&&cap){
   ml_resolve_point_name(ml_park_point,0,out_title,cap);
   if(!out_title[0])copystr(out_title,cap,ui_tr("Usual parking"));
  }
  return 1;
 }
 if(trip.active&&trip.count==1&&route_status==R_READY&&ni_history_enabled()&&pref.nav_autonomy!=NI_MANUAL&&
    pref.destination_predictions&&ml_stop_valid&&hud_inv_remaining(HUD_INV_STOP,now)){
  if(out_kind)*out_kind=HUD_INV_STOP;
  if(out_serial)*out_serial=ml_stop_serial;
  if(out_point)*out_point=ml_stop_habit.stop;
  if(out_title&&cap){
   if(ml_stop_habit.name[0])copystr(out_title,cap,ml_stop_habit.name);
   else ml_resolve_point_name(ml_stop_habit.stop,0,out_title,cap);
   if(!out_title[0])copystr(out_title,cap,ui_tr("Usual stop"));
  }
  return 1;
 }
 if(ni_favourite_valid&&frequent_current(ni_favourite_point,now)&&hud_inv_remaining(HUD_INV_FAVOURITE,now)){
  if(out_kind)*out_kind=HUD_INV_FAVOURITE;
  if(out_serial)*out_serial=ni_favourite_serial;
  if(out_point)*out_point=ni_favourite_point;
  if(out_title&&cap)copystr(out_title,cap,ui_tr("You come here often"));
  return 1;
 }
 struct SavedPlace p;
 if(!trip.active&&ni_history_enabled()&&pref.nav_autonomy!=NI_MANUAL&&
    pref.destination_predictions&&suggested_place(&p)&&hud_inv_remaining(HUD_INV_SUGGESTION,now)){
  if(out_kind)*out_kind=HUD_INV_SUGGESTION;
  if(out_serial)*out_serial=mob_suggest_serial;
  if(out_dest)*out_dest=p;
  if(out_point)*out_point=(struct MobPoint){p.lat,p.lon};
  if(out_title&&cap)copystr(out_title,cap,place_display_name(p.name));
  return 1;
 }
 return 0;
}

static int dash_suggest_live_kind(u32 now){
 int kind=0;
 if(!dash_suggest_eligible())return 0;
 return dash_suggest_probe(now,&kind,0,0,0,0,0)?kind:0;
}

static int dash_suggest_visible(void){
 return dash_sug.visible&&!dash_expanded&&dash_suggest_eligible();
}

static int dash_sug_animating(u32 now){
 if(dash_sug.trans_active&&(s32)(now-dash_sug.trans_at)<(s32)dash_sug.trans_ms)return 1;
 if(dash_sug.visible&&dash_sug.focus_anim&&(s32)(now-dash_sug.focus_at)<(s32)dash_sug.focus_ms)return 1;
 return 0;
}

static void dash_sug_reset(void){
 memzero(&dash_sug,sizeof(dash_sug));
}
static void dash_sug_settle(void){
 dash_sug.trans_active=0;
 dash_sug.focus_anim=0;
}

static void dash_sug_sample(u32 now){
 (void)dash_arrival_interrupt(now);
 if(dash_sug.trans_active&&(!dash_sug.trans_ms||(s32)(now-dash_sug.trans_at)>=(s32)dash_sug.trans_ms))
  dash_sug.trans_active=0;
 if(dash_sug.focus_anim&&(!dash_sug.focus_ms||(s32)(now-dash_sug.focus_at)>=(s32)dash_sug.focus_ms))
  dash_sug.focus_anim=0;

 int eligible=!dash_expanded&&dash_suggest_eligible();
 int kind=0;
 u32 serial=0;
 struct SavedPlace dest={0};
 struct MobPoint pt={0};
 char title[193]="";
 int found=eligible&&dash_suggest_probe(now,&kind,&serial,&dest,&pt,title,sizeof(title));

 if(found){
  /* A page slide can start before this frame samples the invitation.
   * Drop its saved widget rows before the final compositing pass. */
  dash_slide.valid=dash_slide.active=0;
  int changed=!dash_sug.visible||dash_sug.kind!=kind||dash_sug.serial!=serial;
  if(changed){
   int entering=!dash_sug.visible&&pref.dash_motion!=2&&!dash_motion_from_full();
   dash_sug.visible=1;
   dash_sug.kind=kind;
   dash_sug.serial=serial;
   dash_sug.count=kind==HUD_INV_FAVOURITE?2:3;
   dash_sug.focus=kind==HUD_INV_FAVOURITE?1:0;
   dash_sug.old_focus=dash_sug.focus;
   dash_sug.focus_anim=0;
   dash_sug.shown_ms=now;
   dash_sug.dest=dest;
   dash_sug.point=pt;
   copystr(dash_sug.title,sizeof(dash_sug.title),title);
   if(entering){
    dash_sug.trans_active=1;
    dash_sug.trans_entering=1;
    dash_sug.trans_at=now;
    dash_sug.trans_ms=pref.dash_motion==1?130u:240u;
   }else{
    dash_sug.trans_active=0;
   }
  }else{
   /* Refresh displayed place name if a favourite/recent was renamed while visible,
    * keeping dest snapshot intact for staleness checks on Enter. */
   if(kind==HUD_INV_SUGGESTION)copystr(dash_sug.title,sizeof(dash_sug.title),title);
  }
 }else if(dash_sug.visible){
  if(eligible&&pref.dash_motion!=2&&!dash_slide.active&&!freecam_transition_active()){
   dash_sug.departing=(struct DashSugSnap){
    .kind=dash_sug.kind,.count=dash_sug.count,.focus=dash_sug.focus,
    .serial=dash_sug.serial,.remaining_ms=hud_inv_remaining(dash_sug.kind,now),
    .dest=dash_sug.dest,.point=dash_sug.point
   };
   copystr(dash_sug.departing.title,sizeof(dash_sug.departing.title),dash_sug.title);
   dash_sug.trans_active=1;
   dash_sug.trans_entering=0;
   dash_sug.trans_at=now;
   dash_sug.trans_ms=pref.dash_motion==1?120u:220u;
  }else{
   dash_sug.trans_active=0;
  }
  dash_sug.visible=0;
  dash_sug.kind=0;
  dash_sug.serial=0;
  dash_sug.focus_anim=0;
 }
}

static void dash_sug_draw_card(struct HudBox b,int kind,int count,int focus,int old_focus,
                               int focus_q,const char*title,u32 rem_ms,u32 now,int live){
 int x=b.x+8,y=b.y,w=b.w-16;
 if(w<40||b.h<70)return;
 int compact=b.h<144;
 int hdr_h=compact?20:25;
 const char*hdr=kind==HUD_INV_ARRIVAL?ui_tr("Trip check"):
                kind==HUD_INV_PARKING?ui_tr("Usual parking"):
                kind==HUD_INV_STOP?ui_tr("Usual stop"):
                kind==HUD_INV_FAVOURITE?ui_tr("Add to favourites?"):
                ui_tr("Suggested trip");
 char timer[12]="";
 hud_inv_seconds_text(timer,sizeof(timer),rem_ms);
 int tw=timer[0]?width(timer,0)+4:0;
 int rtl=ui_language_rtl();
 if(rtl){
  if(tw)dash_line(x+2,y,tw,hdr_h,0,timer,C_MUTED);
  dash_line(x+2+tw,y,w-4-tw,hdr_h,dash_fit(hdr,w-4-tw,compact?1:3),hdr,dash_accent());
 }else{
  gps_ring((x+5)*8,(y+hdr_h/2)*8,22,0,dash_accent(),14);
  dash_line(x+13,y,w-15-tw,hdr_h,dash_fit(hdr,w-15-tw,compact?1:3),hdr,dash_accent());
  if(tw)dash_line(x+w-tw-2,y,tw,hdr_h,0,timer,C_MUTED);
 }
 dash_rule(b,y+hdr_h);

 /* Title / place name (+ subtle subtitle when vertical space allows) */
 int has_sub=(!compact&&b.h>=156&&kind!=HUD_INV_FAVOURITE);
 int title_h=compact?23:(has_sub?24:28);
 int sub_h=has_sub?15:0;
 int ty=y+hdr_h+(compact?2:4);
 int tface=dash_fit(title,w-4,compact?1:3);
 if(width(title,tface)>w-4){
  dash_media_line(x+2,ty,w-4,title_h,tface,title,C_WHITE,now-dash_sug.shown_ms,0);
 }else{
  call_text(x+2,ty,w-4,title_h,tface,title,C_WHITE);
 }
 if(has_sub){
  call_text(x+2,ty+title_h-1,w-4,sub_h,0,ui_tr(kind==HUD_INV_ARRIVAL?"Auto-finishing":"Based on driving history"),C_MUTED);
 }

 /* Vertical action buttons: Start / Preview / Dismiss (or Yes / No for favourite) */
 int bar_pad=9;
 int btn_top=ty+title_h+sub_h+(compact?3:5);
 int avail=b.y+b.h-bar_pad-btn_top;
 int gap=compact?3:5;
 int bh=(avail-(count-1)*gap)/count;
 int max_bh=count==2?38:32;
 if(bh>max_bh)bh=max_bh;
 if(bh<18)bh=18;
 int total_h=count*bh+(count-1)*gap;
 int top=btn_top+(avail-total_h)/2;
 if(top<btn_top)top=btn_top;

 /* Subtle hairline separators between rows; only the focused choice wears
  * the solid gliding C_ACTIVE pill + accent indicator so focus is unmistakable
  * across all five cabin palettes (including Laguna Silver). */
 for(int i=1;i<count;i++){
  int sy=top+i*(bh+gap)-(gap+1)/2;
  round_rect(x+10,sy,w-20,1,0,C_BORDER,6);
 }

 /* Smoothly gliding active focus highlight pill matching v6.0 widgets. */
 int fy_from=top+old_focus*(bh+gap);
 int fy_to=top+focus*(bh+gap);
 int fy=hud_lerp(fy_from,fy_to,focus_q);
 round_rect(x,fy,w,bh,7,C_ACTIVE,15);

 static const char*const arrival_opts[3]={"Finished driving","Temporary stop","Stuck in traffic"};
 static const char*const route_opts[3]={"Start","Preview","Dismiss"};
 static const char*const fave_opts[2]={"Yes","No"};
 int bface=bh>=30?3:1;
 for(int i=0;i<count;i++){
  int by=top+i*(bh+gap);
  int light=i==focus?(focus_q+8)>>4:(i==old_focus&&old_focus!=focus)?((256-focus_q)+8)>>4:0;
  u16 base_ink=(i==2&&count==3&&kind!=HUD_INV_ARRIVAL)?C_MUTED:hud_mix16(C_WHITE,C_MUTED,7u);
  u16 ink=hud_mix16(base_ink,C_ACTIVE_TEXT,light);
  const char*lbl=ui_tr(count==2?fave_opts[i]:kind==HUD_INV_ARRIVAL?arrival_opts[i]:route_opts[i]);
  call_text(x+8,by,w-16,bh,dash_fit(lbl,w-16,bface),lbl,ink);
 }

 /* Smooth continuous draining countdown progress bar along the bottom */
 int track=w-8,px=x+4,py=b.y+b.h-5;
 if(track>=8){
  round_rect(px,py,track,2,1,C_BORDER,8);
  if(rem_ms>0){
   u32 max_ms=kind==HUD_INV_ARRIVAL?MOB_STOP_PROMPT_MS:NI_INV_DURATION_MS;
   u32 clamped=rem_ms>max_ms?max_ms:rem_ms;
   int fw=(int)((clamped*(u32)track+max_ms/2)/max_ms);
   if(fw<2)fw=2;
   if(fw>track)fw=track;
   round_rect(rtl?px+track-fw:px,py,fw,2,1,dash_accent(),15);
  }
 }

 /* Mark presentation so hud_inv_note_presented commits the real 30s clock. */
 if(live&&hud_ink_alpha>=8){
  if(kind==HUD_INV_SUGGESTION){
   struct SavedPlace p;
   if(suggested_place(&p)){hud_suggestion_place=p;hud_suggestion_invited=mob_suggest_serial;}
  }else if(kind==HUD_INV_PARKING)hud_parking_invited=ml_park_serial;
  else if(kind==HUD_INV_STOP)hud_stop_invited=ml_stop_serial;
  else if(kind==HUD_INV_FAVOURITE)hud_favourite_invited=ni_favourite_serial;
 }
}

static void dash_card_suggestion(struct HudBox b,u32 now){
 int fq=dash_sug.focus_anim?frame_ease(now-dash_sug.focus_at,dash_sug.focus_ms):256;
 u32 rem=hud_inv_remaining(dash_sug.kind,now);
 dash_sug_draw_card(b,dash_sug.kind,dash_sug.count,dash_sug.focus,dash_sug.old_focus,
                    fq,dash_sug.title,rem,now,1);
}

static void dash_card_suggestion_departing(struct HudBox b,u32 now){
 const struct DashSugSnap*s=&dash_sug.departing;
 dash_sug_draw_card(b,s->kind,s->count,s->focus,s->focus,256,s->title,s->remaining_ms,now,0);
}

static int dash_suggest_key(int code,u32 now){
 if(!dash_suggest_visible())return 0;
 /* Keep Left / Right dedicated to BT track skipping! */
 if(code==K_LEFT||code==K_RIGHT)return 0;
 if(code==K_UP||code==K_DOWN||code==K_ROTCCW||code==K_ROTCW){
  int dir=(code==K_UP||code==K_ROTCCW)?-1:1;
  int next=wrap_focus(dash_sug.focus,dir,dash_sug.count);
  if(next!=dash_sug.focus){
   dash_sug.old_focus=dash_sug.focus;
   dash_sug.focus=next;
   dash_sug.focus_at=now;
   dash_sug.focus_ms=0u;
   dash_sug.focus_anim=0;
  }
  return 1;
 }
 if(code==K_BACK){
  hud_inv_expire(dash_sug.kind,now);
  return 1;
 }
 if(code==K_ESC||code==K_SR){
  int was_yielded=dash_call_yielded();
  hud_inv_expire(dash_sug.kind,now);
  dash_sug.visible=0;dash_sug.kind=0;dash_sug.serial=0;dash_sug.trans_active=0;
  if(!was_yielded)dash_cycle_card(code==K_ESC?-1:1);
  render_background_dirty=1;
  return 1;
 }
 if(code!=K_ENTER)return 0;

 int kind=dash_sug.kind,sel=dash_sug.focus;
 if(kind==HUD_INV_ARRIVAL){
  if(mob_stop_prompt_active()&&dash_sug.serial==mob_stop_prompt_serial){
   if(sel==0)(void)mob_stop_choose_finished(now);
   else if(sel==1)(void)mob_stop_choose_temp_stop(now);
   else (void)mob_stop_choose_traffic(now);
  }
  render_background_dirty=1;
  return 1;
 }
 if(kind==HUD_INV_SUGGESTION){
  struct SavedPlace cur;
  int fresh=dash_sug.serial==mob_suggest_serial&&suggested_place(&cur)&&suggestion_same(&cur,&dash_sug.dest);
  if(fresh){
   if(sel==0){
    hud_inv_expire(HUD_INV_SUGGESTION,now);
    set_destination(cur.name,cur.lat,cur.lon);
    mob_suggest_valid=0;
   }else if(sel==1){
    hud_inv_expire(HUD_INV_SUGGESTION,now);
    trip_itinerary_new(cur.name,cur.lat,cur.lon);
    rp_open_itinerary(0,now);
   }else{
    hud_inv_expire(HUD_INV_SUGGESTION,now);
    mob_reject_destination((struct MobPoint){cur.lat,cur.lon});
    mob_reject_suggestion();
   }
  }else{
   hud_inv_expire(HUD_INV_SUGGESTION,now);
  }
  return 1;
 }
 if(kind==HUD_INV_PARKING){
  int fresh=trip.active&&route_status==R_READY&&ml_park_valid&&dash_sug.serial==ml_park_serial;
  if(fresh){
   if(sel==0){
    char nm[113]="";
    ml_resolve_point_name(ml_park_point,0,nm,sizeof(nm));
    if(!nm[0])copystr(nm,sizeof(nm),"PARKING");
    struct MobPoint pt=ml_park_point;
    hud_inv_expire(HUD_INV_PARKING,now);
    ml_guided_target_valid=0;ml_park_valid=0;
    trip_change_destination_notice(nm,pt.lat,pt.lon,ui_tr("Usual parking selected"));
   }else if(sel==1){
    hud_inv_expire(HUD_INV_PARKING,now);
    rp_open_parking(now);
   }else{
    hud_inv_expire(HUD_INV_PARKING,now);
    ml_decline_parking_offer();
   }
  }else{
   hud_inv_expire(HUD_INV_PARKING,now);
  }
  return 1;
 }
 if(kind==HUD_INV_STOP){
  int fresh=trip.active&&trip.count==1&&route_status==R_READY&&ml_stop_valid&&dash_sug.serial==ml_stop_serial;
  if(fresh){
   if(sel==0){
    const char*nm=ml_stop_habit.name[0]?ml_stop_habit.name:"MAP POINT";
    struct MobPoint st=ml_stop_habit.stop;
    hud_inv_expire(HUD_INV_STOP,now);
    ml_stop_valid=0;
    if(trip_add_stop(nm,st.lat,st.lon))add_recent(nm,st.lat,st.lon);
   }else if(sel==1){
    hud_inv_expire(HUD_INV_STOP,now);
    rp_open_stop(now);
   }else{
    hud_inv_expire(HUD_INV_STOP,now);
    ml_decline_stop_offer();
   }
  }else{
   hud_inv_expire(HUD_INV_STOP,now);
  }
  return 1;
 }
 if(kind==HUD_INV_FAVOURITE){
  struct MobPoint p=dash_sug.point;
  int fresh=ni_favourite_valid&&dash_sug.serial==ni_favourite_serial&&frequent_current(p,now);
  if(fresh&&mob_fave_mark(p)){
   ni_favourite_valid=0;
   hud_inv_expire(HUD_INV_FAVOURITE,now);
   if(sel==0){
    struct SavedPlace draft;
    confirm_frequent=p;
    frequent_named_place(p,&draft);
    keyboard_open_fave_name(p.lat,p.lon);
    copystr_limit(kbd_text,sizeof(kbd_text),draft.name,KBD_TEXT_LIMIT);
    keyboard_origin=KBD_NAME_FREQUENT;sheet_depth=0;pk_reset();pk_prepare();
    menu_change(P_NAME,0,now);menu_pending=1;
   }
  }else{
   hud_inv_expire(HUD_INV_FAVOURITE,now);
  }
  return 1;
 }
 return 1;
}
