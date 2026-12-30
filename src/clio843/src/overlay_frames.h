/* Prepare the real overlay compositor against a finished map. Paint times are
 * sampled ahead, but preparation never advances the live menu or popup. */
enum {OVERLAY_MAX_TRANSITION_MS=BT_PRESS_MS,
 OVERLAY_FRAME_COUNT=(OVERLAY_MAX_TRANSITION_MS+FRAME_UI_MS-1u)/FRAME_UI_MS};
struct OverlayFrame {
 u16 pixels[FB_PIX];
 u8 rows[H];
 u32 at,suggestion,parking,stop,favourite;
 struct SavedPlace place;
 struct HudBox clock;
 struct DashFootprint glass;
 int contact_y;
#ifdef HOST_TEST
 struct HudBox shown_clock,road;
#endif
};
static struct {
 struct OverlayFrame *frames;
 unsigned built,shown,batch_count;
 u32 batch_audio,model,due,start,paint_ms,batch_ms,attempt_end,attempt_input,batch_qr;
 int follow,alloc_failed;
 int batch_page,batch_modal,batch_camera,batch_allow_moving,batch_rp_active,batch_rp_mode,batch_ts;
} overlay;

static void render_paint_overlay(u32 now,u8*rows){
 overlay_rows=rows;
 hud_glass_frame_begin();
 menu_paint(now);
 /* The retained dashboard layer already contains the departing prompt. */
 if(popup.key||!dash_change.active||!dash_change.closing_popup)popup_paint(now);
 ts_draw(now);
 hud_glass_frame_end();
 overlay_rows=0;
}

/* Short lookahead needs the current model because its clock stays live.
 * Include the raw menu inputs as well as the prepared HUD and popup views. */
static u32 overlay_model(void){
 u32 hash=2166136261u;
 const int context[]={pref.map_right,pref.wide_map,pref.dash_card,pref.dash_motion,pref.dash_arrival,dash_expanded,dash_call_minimized,(int)call_serial,screen,theme_resolved,pref.language,(int)forecast_panel_serial(),route_status,freecam,
  bt_controls_available(),hud_speed_over,hud_speed_from,
  traffic_offer_valid(),mob_suggest_valid,ml_park_valid,ml_stop_valid,ml_offer_kind,hw_bluetooth_enabled,
  sheet_page,sheet_old_page,sheet_focus,sheet_old_focus,places_tab,sheet_old_tab,
  bottom_from,bottom_to,modal,qr_pill_active,qr_pill_idx,qr_pill_total,menu_pair_connected,
  rp_active,rp_mode,rp_recalc,rp_drawer,rp_drawer_open,rp_drawer_focus,rp_nearby_in_list,
  rp_trip_footer_focus,rp_idle_focus,rp_pick_mode,rp_sub,rp_sub_open,rp_sub_focus,
  rp_sug_kind,rp_sug_focus,rp_explore_confirm,rp_explore_focus,rp_leg,
  rp_focus_zone,rp_action_focus,rp_selected,rp_count,rp_countdown_active,
  ts_active,ts_mode,ts_focus,ts_scan_paused,lw_banner_active(hud_now_ms()),
  pref.lane_guidance,pref.signs_off,pref.brief_signs,pref.glass,pref.passive_off,pref.advance,lg_ok,lg_active.valid,lg_hud_from,lg_hud_to,(int)lg_hud_cache.valid,(int)lg_hud_cache.count,(int)lg_hud_cache.rec_mask,
  nav_man_idx,(int)(nav_man_m/50u)};
 hash=mob_hash(hash,context,sizeof(context));
#define OVERLAY_HASH(value) hash=mob_hash(hash,&(value),sizeof(value))
 if(rp_active){
  OVERLAY_HASH(rp_entered_at);OVERLAY_HASH(rp_dock_at);OVERLAY_HASH(rp_dock_from);OVERLAY_HASH(rp_dock_to);
  OVERLAY_HASH(rp_drawer_at);OVERLAY_HASH(rp_drawer_from);OVERLAY_HASH(rp_drawer_x_at);
  OVERLAY_HASH(rp_drawer_rect_from);OVERLAY_HASH(rp_drawer_rect_to);
  OVERLAY_HASH(rp_sub_at);OVERLAY_HASH(rp_sub_from);
  OVERLAY_HASH(rp_crosshair_at);OVERLAY_HASH(rp_crosshair_from);OVERLAY_HASH(rp_crosshair_to);
  OVERLAY_HASH(rp_focus_from);OVERLAY_HASH(rp_focus_at);OVERLAY_HASH(rp_focus_group);OVERLAY_HASH(rp_focus_old);OVERLAY_HASH(rp_focus_cur);
  OVERLAY_HASH(rp_pill);
  if(rp_mode==RP_MODE_IDLE&&rp_drawer_open){
   if(rp_drawer==RP_DRAWER_RECENTS){OVERLAY_HASH(nrecents);hash=mob_hash(hash,recents,(unsigned)nrecents*sizeof(*recents));}
   else if(rp_drawer==RP_DRAWER_FAVES){OVERLAY_HASH(nfaves);hash=mob_hash(hash,faves,(unsigned)nfaves*sizeof(*faves));}
   else if(rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list){OVERLAY_HASH(nearby_count);hash=mob_hash(hash,nearby_pois,(unsigned)nearby_count*sizeof(*nearby_pois));}
  }
 }
 OVERLAY_HASH(lg_hud_at);OVERLAY_HASH(ts_opened_ms);OVERLAY_HASH(qr_pill_started_ms);
 OVERLAY_HASH(overlay_input_serial);OVERLAY_HASH(hud_glass_background);OVERLAY_HASH(qr_pill_serial);OVERLAY_HASH(rp_serial);if(rp_itinerary_edit){OVERLAY_HASH(trip_draft_valid);OVERLAY_HASH(trip_start_pending);OVERLAY_HASH(trip_preview_failed);OVERLAY_HASH(trip_draft);}OVERLAY_HASH(ts_serial);OVERLAY_HASH(lw_state.serial);
 OVERLAY_HASH(hud_tween);OVERLAY_HASH(hud_status_layout);OVERLAY_HASH(hud_progress_at);
 OVERLAY_HASH(deck_view);OVERLAY_HASH(nearby_detour_serial);OVERLAY_HASH(dash_order);OVERLAY_HASH(dash_nearby_cat);OVERLAY_HASH(dash_nearby_sel);OVERLAY_HASH(dash_nearby_pick);OVERLAY_HASH(dash_nearby_pick_sel);OVERLAY_HASH(dash_controls);OVERLAY_HASH(dash_pages);OVERLAY_HASH(dash_slide.at);OVERLAY_HASH(dash_slide.active);
 OVERLAY_HASH(dash_track.at);OVERLAY_HASH(dash_track.slide_active);OVERLAY_HASH(dash_track.slide_at);OVERLAY_HASH(dash_stack.at);OVERLAY_HASH(dash_stack.target);OVERLAY_HASH(dash_stack.route);OVERLAY_HASH(dash_stack.road);
 OVERLAY_HASH(dash_corner.serial);OVERLAY_HASH(dash_change.at);OVERLAY_HASH(dash_transport);
 OVERLAY_HASH(contact_index);OVERLAY_HASH(recent_index);OVERLAY_HASH(bt_link_stream);OVERLAY_HASH(btui.playing);
 OVERLAY_HASH(btui.title);OVERLAY_HASH(btui.artist);OVERLAY_HASH(btui.album);
 OVERLAY_HASH(hud_playback);OVERLAY_HASH(bt_transport_press);OVERLAY_HASH(hud_speed_at);
 OVERLAY_HASH(traffic_offer_serial);OVERLAY_HASH(ni_offer_view);OVERLAY_HASH(ni_passive_notice);OVERLAY_HASH(mob_suggest_serial);
 OVERLAY_HASH(ml_park_serial);OVERLAY_HASH(ml_stop_serial);OVERLAY_HASH(ni_favourite_serial);OVERLAY_HASH(ml_route_var_ds);
 OVERLAY_HASH(pe_runtime.valid);OVERLAY_HASH(pe_runtime.point.ds);OVERLAY_HASH(pe_runtime.result.expected);OVERLAY_HASH(traffic_warn);OVERLAY_HASH(mob.n);
 if(sheet_page||sheet_old_page){
  OVERLAY_HASH(sheet_from_box);OVERLAY_HASH(sheet_to_box);
  OVERLAY_HASH(menu_focus_from);OVERLAY_HASH(menu_focus_live);OVERLAY_HASH(menu_width_at);OVERLAY_HASH(menu_width_from);OVERLAY_HASH(menu_at);OVERLAY_HASH(focus_at);OVERLAY_HASH(bottom_at);OVERLAY_HASH(menu_interaction_at);
  OVERLAY_HASH(pref);OVERLAY_HASH(trip);OVERLAY_HASH(traffic_saving);
  if(sheet_page==P_SET_COLOURS||sheet_old_page==P_SET_COLOURS||sheet_page==P_SET_MAP||sheet_old_page==P_SET_MAP){
   OVERLAY_HASH(appearance_draft);OVERLAY_HASH(appearance_edit_mode);OVERLAY_HASH(appearance_edit_role);
  }
  OVERLAY_HASH(trip_draft_valid);OVERLAY_HASH(trip_manual_preview);OVERLAY_HASH(trip_preview_failed);
  OVERLAY_HASH(trip_need_route);OVERLAY_HASH(trip_legs);
  if(trip_draft_valid)OVERLAY_HASH(trip_draft);
  const u32 remaining[]={route_path_m(),traffic_remaining_cost(),atlas_future_cost,
   (u32)menu_suggestion_current(),(u32)menu_parking_current(),(u32)menu_stop_current()};
  OVERLAY_HASH(remaining);
  const int sheet_extra[]={confirm_kind,place_from_nearby,places_picker,nearby_category,nearby_scope,nearby_count,nearby_status};
  OVERLAY_HASH(sheet_extra);
  if(sheet_page==P_PLACES||sheet_old_page==P_PLACES){
   OVERLAY_HASH(nrecents);OVERLAY_HASH(nfaves);
   hash=mob_hash(hash,recents,(unsigned)nrecents*sizeof(*recents));
   hash=mob_hash(hash,faves,(unsigned)nfaves*sizeof(*faves));
  }
  if(sheet_page==P_NEARBY_LIST||sheet_old_page==P_NEARBY_LIST){
   hash=mob_hash(hash,nearby_pois,(unsigned)nearby_count*sizeof(*nearby_pois));
  }
  if(screen==SCR_BT||sheet_old_page==P_PHONE||sheet_old_page==P_PHONE_ACTIONS||sheet_old_page==P_PAIR){
   OVERLAY_HASH(nbtdev);OVERLAY_HASH(btui.status);OVERLAY_HASH(nbtname_cache);
   hash=mob_hash(hash,btdev,(unsigned)nbtdev*sizeof(*btdev));
   hash=mob_hash(hash,btname_cache,(unsigned)nbtname_cache*sizeof(*btname_cache));
  }
  if(screen==SCR_KEY||sheet_old_page==P_NAME||sheet_old_page==P_LANG){
   OVERLAY_HASH(kbd_text);OVERLAY_HASH(kbd_language);OVERLAY_HASH(kbd_pick);
   OVERLAY_HASH(pk_focus);OVERLAY_HASH(pk_stage);OVERLAY_HASH(pk_page);
   OVERLAY_HASH(pk_symbols);OVERLAY_HASH(pk_syllable);OVERLAY_HASH(pk_kana);
  }
  if(screen==SCR_COORDINATES||sheet_old_page==P_COORD||sheet_old_page==P_REVIEW) {
   OVERLAY_HASH(coordinates);
  }
 }
 {
  const int gps_state[]={gps.fix,local_clock_seconds(),gps.sats,gps.hdop10,gps.gst_dm,gps.alt_valid,gps.alt_dm,gps.lat,gps.lon,gps_accuracy_dm(),gps_panel_heading()};
  OVERLAY_HASH(gps_state);
 }
 if(popup.from.a||popup.to.a){
  OVERLAY_HASH(popup.card);OVERLAY_HASH(popup.previous);
  OVERLAY_HASH(popup.from);OVERLAY_HASH(popup.to);
  OVERLAY_HASH(popup.focus_from);OVERLAY_HASH(popup.focus_to);
  OVERLAY_HASH(popup.at);OVERLAY_HASH(popup.content_at);OVERLAY_HASH(popup.focus_at);
 }
#undef OVERLAY_HASH
 return hash;
}
static void overlay_invalidate(void){overlay.built=overlay.shown=overlay.batch_count=0;overlay.follow=0;}
static void overlay_release(void){
 if(overlay.frames)s_munmap(overlay.frames,OVERLAY_FRAME_COUNT*sizeof(*overlay.frames));
 overlay.frames=0;overlay_invalidate();
}
static int overlay_eligible(void){
 if(dash_motion.active||deck_moving(menu_presented_at))return 0;
 return !(screen==SCR_MAP&&!freecam&&!rp_active&&modal==MOD_NONE&&traffic_offer_valid())&&
  !(hud_tween[HC_STATUS].target.box.a&&hud_tween[HC_STATUS].target.traffic_serial)&&!ni_passive_notice_live(hud_now_ms())&&
  !ni_action_live(hud_now_ms())&&!hud_inv_timed_card(&hud_tween[HC_STATUS].target)&&renderer.valid&&!renderer.pending&&!renderer.building&&renderer.theme==theme_resolved&&
  renderer.page==screen&&!route_throttled&&
  !boot_fade.image&&!renderer.last_fade&&!explore.frames&&(!freecam_transition_active()||renderer.camera_deferred)&&!renderer.camera_pending;
}
/* Scrolling and button focus cannot queue behind page or map animations.
 * Prepare just the immediate response across Menus, Trips, Phone lists and popups. */
static int overlay_stepping(u32 now){
 if(sheet_page&&menu_interaction_at!=menu_at&&now-menu_interaction_at<MENU_FOCUS_MS)return 1;
 if(rp_active&&rp_interaction_at&&now-rp_interaction_at<RP_FOCUS_MS)return 1;
 if(dash_tab_moving(now))return 1;
 if(dash_controls.group&&dash_controls.focus_ms&&now-dash_controls.focus_at<dash_controls.focus_ms)return 1;
 if(modal!=MOD_NONE&&popup.to.a&&now-popup.focus_at<160u)return 1;
 return 0;
}
static int overlay_batch_moving_allowed(u32 now){
 if(!rp_active&&!freecam&&!freecam_transition_active()&&dash_journey())return 0;
 return rp_active||freecam||freecam_transition_active()||
  sheet_page||menu_animating(now)||
  ts_active||qr_pill_presenting()||modal!=MOD_NONE||popup_animating(now)||lg_hud_animating(now);
}
/* Disconnection or a new source must not replay a prepared phone screen.
 * Position updates deliberately leave the short batch intact. */
static u32 overlay_audio_state(void){
 const int state[]={bt_link_stream,btui.connected,btui.playing,hw_bluetooth_enabled,audio_source_live,
  (int)call_serial,(int)hud_audio.changed,(int)hud_source.changed,(int)hud_bt_feedback.changed,
  (int)hud_connection.changed,(int)hud_event_order,(int)dash_transport.changed};
 u32 hash=mob_hash(2166136261u,state,sizeof(state));
 hash=mob_hash(hash,af.band,slen(af.band));
 hash=mob_hash(hash,btui.device_addr,slen(btui.device_addr));
 hash=mob_hash(hash,btui.title,slen(btui.title));
 hash=mob_hash(hash,btui.artist,slen(btui.artist));
 return mob_hash(hash,btui.album,slen(btui.album));
}
static int overlay_batch_current(void){
 return overlay_eligible()&&(!renderer.moving||overlay.batch_allow_moving)&&
  overlay.attempt_input==overlay_input_serial&&
  overlay.batch_audio==overlay_audio_state()&&overlay.batch_page==sheet_page&&overlay.batch_modal==modal&&overlay.batch_camera==camera_visible&&
  overlay.batch_qr==qr_pill_serial&&overlay.batch_rp_active==rp_active&&
  overlay.batch_rp_mode==rp_mode&&overlay.batch_ts==ts_active;
}
static void overlay_cancel_batch(u32 now){
 overlay_invalidate();renderer.ui.next=now;renderer.model_pending=1;
 render_stats.overlay_aborts++;
}
static int overlay_has_work(u32 now){
 if(!overlay_eligible()||!render_transition_active(now)||overlay.batch_count||overlay.alloc_failed||overlay.built>=OVERLAY_FRAME_COUNT||
    (s32)(renderer.ui.next-now)<=(s32)(FRAME_GUARD_MS+overlay.paint_ms))return 0;
 u32 sample=overlay.built?overlay.start+overlay.built*FRAME_UI_MS:renderer.ui.next;
 /* Keep speculative work short and interruptible even on a held map. */
 unsigned ahead=overlay.built-overlay.shown;
 if(overlay_stepping(now)&&ahead)return 0;
 if(dashboard_overlay_active()&&ahead>=(renderer.moving?1u:3u))return 0;
 return !renderer.moving||!frame_due(sample,renderer.map_at);
}
static int overlay_allocate(void){
 if(!overlay.frames){
  overlay.frames=s_mmap2(0,OVERLAY_FRAME_COUNT*sizeof(*overlay.frames),
    PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
  if(!overlay.frames)overlay.alloc_failed=1;
 }
 return overlay.frames!=0;
}
static void overlay_build(u32 sample){
 struct OverlayFrame*f=&overlay.frames[overlay.built];
 f->at=sample;
 render_copy(f->pixels,*render_front);
 memzero(f->rows,sizeof(f->rows));
 u16(*saved)[FB_PIX]=render_fb;
 int x=clip_x,y=clip_y,right=clip_right,bottom=clip_bottom,ink=hud_ink_alpha;
 u32 suggestion=hud_suggestion_invited,parking=hud_parking_invited,stop=hud_stop_invited,favourite=hud_favourite_invited;
 struct SavedPlace place=hud_suggestion_place;
 render_fb=&f->pixels;clip_x=clip_y=0;clip_right=W;clip_bottom=H;hud_ink_alpha=16;
 /* Predict only the geometry. Preserve the live hit targets and animation
  * state until the prepared pixels actually reach the framebuffer. */
 struct DashStack live=dash_stack;
 struct HudBox clock=dash_clock_footprint;
 int contact=dash_contact_y;
#ifdef HOST_TEST
 struct HudBox shown=dash_presented_clock,road=dash_presented_road;
#endif
 dash_stack_pose(sample);
 render_paint_overlay(f->at,f->rows);dash_record_glass(&f->glass);
 /* Include the outgoing glass and widget pixels in the prepared rows.
  * Future samples never finish a live transition or arm a prompt. */
 int slide=dash_slide.active,change=dash_change.active,action=ni_action_drawn;
 dash_slide_paint(sample,f->rows);dash_change_paint(sample,f->rows);
 dash_slide.active=slide;dash_change.active=change;ni_action_drawn=action;
 f->clock=dash_clock_footprint;f->contact_y=dash_contact_y;
 dash_clock_footprint=clock;dash_contact_y=contact;dash_stack=live;
#ifdef HOST_TEST
 f->shown_clock=dash_presented_clock;f->road=dash_presented_road;
 dash_presented_clock=shown;dash_presented_road=road;
#endif
 f->suggestion=hud_suggestion_invited;
 f->parking=hud_parking_invited;f->stop=hud_stop_invited;f->favourite=hud_favourite_invited;
 f->place=hud_suggestion_place;
 hud_suggestion_invited=suggestion;hud_parking_invited=parking;hud_stop_invited=stop;hud_favourite_invited=favourite;hud_suggestion_place=place;
 render_fb=saved;clip_x=x;clip_y=y;clip_right=right;clip_bottom=bottom;hud_ink_alpha=ink;
 overlay.built++;
}

static void overlay_prepare_one(u32 now){
 if(overlay.batch_count)return;
 if(!overlay_eligible()||!render_transition_active(now)){overlay_release();return;}
 if(!overlay_has_work(now))return;
 u32 model=overlay_model();
 if(overlay.built&&(overlay.due!=renderer.ui.next||overlay.model!=model)){
  overlay_invalidate();
  if(!overlay_has_work(now))return;
 }
 if(!overlay_allocate())return;
 if(!overlay.built){
  overlay.model=model;overlay.start=overlay.due=renderer.ui.next;
 }
 overlay_build(overlay.start+overlay.built*FRAME_UI_MS);
 /* Reserve time for the next live presentation on moving maps. */
 u32 elapsed=hud_now_ms()-now;
 overlay.paint_ms=elapsed<FRAME_UI_MS?elapsed:FRAME_UI_MS-FRAME_GUARD_MS-1u;
}

static void overlay_extend(u32 now,u32 began,u32 duration,u32*remaining){
 u32 age=now-began;
 if(age<duration&&duration-age>*remaining)*remaining=duration-age;
}
static u32 overlay_transition_remaining(u32 now){
 u32 remaining=0;
 if(rp_active){
  overlay_extend(now,rp_entered_at,RP_ENTER_MS,&remaining);
  if(rp_focus_at&&pref.dash_motion!=2)overlay_extend(now,rp_focus_at,RP_FOCUS_MS,&remaining);
  if(rp_dock_seen&&!hud_box_eq(rp_dock_from,rp_dock_to))overlay_extend(now,rp_dock_at,RP_DOCK_MS,&remaining);
  if(rp_drawer_from!=(rp_drawer_open?256:0))overlay_extend(now,rp_drawer_at,RP_DRAWER_MS,&remaining);
  if(rp_drawer_rect_seen&&!hud_box_eq(rp_drawer_rect_from,rp_drawer_rect_to))overlay_extend(now,rp_drawer_x_at,RP_DRAWER_GLIDE_MS,&remaining);
  if(rp_sub_from!=(rp_sub_open?256:0))overlay_extend(now,rp_sub_at,RP_SUB_MS,&remaining);
  if(rp_crosshair_from!=rp_crosshair_to)overlay_extend(now,rp_crosshair_at,RP_CROSSHAIR_MS,&remaining);
  if(rp_pill.seen){
   if(!hud_box_eq(rp_pill.from,rp_pill.target))overlay_extend(now,rp_pill.pos_at,RP_PILL_POS_MS,&remaining);
   if(!rp_pill_content_eq(&rp_pill.prev,&rp_pill.cur))overlay_extend(now,rp_pill.text_at,RP_PILL_TEXT_MS,&remaining);
  }
 }
 if(lg_hud_from!=lg_hud_to)overlay_extend(now,lg_hud_at,LG_HUD_FADE_MS,&remaining);
 if(ts_active)overlay_extend(now,ts_opened_ms,ts_transition_ms(),&remaining);
 if(qr_pill_presenting()||(ts_active&&qr_pill_active==2))overlay_extend(now,qr_transition_at(),qr_transition_ms(),&remaining);
 if(qr_returning(now))overlay_extend(now,qr_closed_ms,qr_transition_ms(),&remaining);
 for(int id=0;id<HC_COUNT;id++){
  const struct HudTween*t=&hud_tween[id];
  if(!t->seen||(!t->from.a&&!t->target.box.a))continue;
  overlay_extend(now,t->position_at,320,&remaining);
  overlay_extend(now,t->fast_content_at,220,&remaining);
 }
 if(hud_tween[HC_STATUS].from.a||hud_tween[HC_STATUS].target.box.a)
  overlay_extend(now,hud_status_layout.at,320,&remaining);
 overlay_extend(now,hud_speed_at,360,&remaining);
 overlay_extend(now,hud_camera_at,360,&remaining);
 if(sheet_page||sheet_from_box.a){
  overlay_extend(now,menu_at,320,&remaining);
  if(sheet_page)overlay_extend(now,menu_width_at,320,&remaining);
  overlay_extend(now,bottom_at,320,&remaining);
  overlay_extend(now,menu_interaction_at,MENU_FOCUS_MS,&remaining);
  overlay_extend(now,focus_at,MENU_FOCUS_MS,&remaining);
 }
 if(popup.from.a||popup.to.a){
  overlay_extend(now,popup.at,320,&remaining);
  if(popup.to.a){
   overlay_extend(now,popup.content_at,320,&remaining);
   overlay_extend(now,popup.focus_at,160,&remaining);
  }
 }
 return remaining;
}
static u32 overlay_hud_clock(u32 now){
 return !overlay.batch_count&&overlay.attempt_input==overlay_input_serial&&frame_due(menu_presented_at,now)
  ? menu_presented_at : now;
}
static int overlay_batch_pending(u32 now){
 if(overlay_stepping(now)||dashboard_overlay_active()||overlay.batch_count||!overlay_eligible()||overlay.alloc_failed)return 0;
 if(renderer.moving&&!overlay_batch_moving_allowed(now))return 0;
 if(!render_transition_active(now))return 0;
 u32 remaining=overlay_transition_remaining(now);
 if(!remaining||remaining>OVERLAY_MAX_TRANSITION_MS)return 0;
 u32 end=now+remaining;
 return !(overlay.attempt_end==end&&overlay.attempt_input==overlay_input_serial);
}

/* On a held map, finish a finite transition before presenting its first
 * frame. Build one sample per scheduler iteration so input/model service
 * can interrupt preparation. A moving map keeps using short lookahead. */
static int overlay_batch_step(u32 now,int interrupted){
 if(overlay.batch_count){
  if(!overlay_batch_current()){
   overlay_cancel_batch(now);
   return 0;
  }
 }else{
  int allow_moving=overlay_batch_moving_allowed(now);
  if(interrupted||overlay_stepping(now)||dashboard_overlay_active()||!overlay_eligible()||(renderer.moving&&!allow_moving)||overlay.alloc_failed||!render_transition_active(now))return 0;
  u32 remaining=overlay_transition_remaining(now);
  if(!remaining||remaining>OVERLAY_MAX_TRANSITION_MS)return 0;
  u32 end=now+remaining;
  if(overlay.attempt_end==end&&overlay.attempt_input==overlay_input_serial)return 0;
  overlay.attempt_end=end;overlay.attempt_input=overlay_input_serial;
  if(!overlay_allocate())return 0;
  overlay_invalidate();
  overlay.start=now;
  overlay.batch_audio=overlay_audio_state();
  overlay.batch_page=sheet_page;overlay.batch_modal=modal;overlay.batch_camera=camera_visible;overlay.batch_qr=qr_pill_serial;
  overlay.batch_allow_moving=allow_moving;overlay.batch_rp_active=rp_active;overlay.batch_rp_mode=rp_mode;overlay.batch_ts=ts_active;
  overlay.batch_ms=remaining;
  overlay.batch_count=(remaining+FRAME_UI_MS-1u)/FRAME_UI_MS;
 }
 if(overlay.built==overlay.batch_count){
  renderer.ui.next=overlay.due;
  return 0;
 }
 u32 elapsed=(overlay.built+1u)*FRAME_UI_MS;
 if(elapsed>overlay.batch_ms)elapsed=overlay.batch_ms;
 overlay_build(overlay.start+elapsed);
 if(overlay.built==overlay.batch_count){
  u32 done=hud_now_ms(),delay=done-overlay.start;
  overlay.due=done;
  if(delay>render_stats.overlay_prep_ms)render_stats.overlay_prep_ms=delay;
 }
 return 1;
}
static const struct OverlayFrame*overlay_take(int full){
 if(!overlay.built)return 0;
 if(full||!overlay_eligible()||overlay.due!=renderer.ui.next||overlay.shown==overlay.built||
    (overlay.batch_count?overlay.built!=overlay.batch_count:overlay.model!=overlay_model())){
  overlay_invalidate();return 0;
 }
 const struct OverlayFrame*f=&overlay.frames[overlay.shown++];
 unsigned count=overlay.batch_count?overlay.batch_count:OVERLAY_FRAME_COUNT;
 if(overlay.shown==count)overlay_invalidate();
 else overlay.follow=1;
 render_stats.overlay_frames++;
 return f;
}
