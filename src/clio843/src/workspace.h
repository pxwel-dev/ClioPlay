/* Secondary workspaces (wide editors, popups, and Route Preview transitions)
 * sharing the unified Dashboard 44 px top clock bar and Map side alignment. */
static int dash_wide_editor(u32 now){
 if(!sheet_page||dash_page(sheet_page)||ts_active||qr_pill_presenting()||modal!=MOD_NONE)return 0;
 if(compact_page(sheet_page)&&!rp_active&&!freecam)dash_drive(0,W,256,now);
 struct HudBox b=menu_pose(now);
 if(pref.dash_motion==2)b=menu_box(sheet_page);
 if(b.a){
  int q=pref.dash_motion==2?256:frame_ease(now-menu_at,pref.dash_motion?130:220);
  int ox=clip_x,oy=clip_y,orr=clip_right,ob=clip_bottom,oa=hud_ink_alpha;
  dash_glass(b,0);
  clip_x=b.x+4;clip_right=b.x+b.w-4;clip_y=b.y+4;clip_bottom=b.y+b.h-4;
  b.y+=(256-q)*12/256;
  menu_contents(sheet_page,sheet_focus,b,q*b.a/4096,now);
  clip_x=ox;clip_y=oy;clip_right=orr;clip_bottom=ob;hud_ink_alpha=oa;
 }
 dash_clock(dash_clock_pose());
 return 1;
}

static void dash_popup_layout(struct PopupView*v,u32 now){
 if(!v->box.a||(!dash_available(now)&&!rp_active&&!freecam))return;
 int w=dash_panel_width()-2*DASH_MARGIN;
 /* Long disclosures can grow over the map instead of losing a line. */
 for(int i=0;i<v->count;i++){
  struct PopupItem*t=&v->item[i];
  int need=width(t->text,t->face)+28;
  if(w<need)w=need;
 }
 if(w>W-2*DASH_MARGIN)w=W-2*DASH_MARGIN;
 int x=pref.map_right?DASH_MARGIN:W-DASH_MARGIN-w;
 v->box=hud_box(x,DASH_BODY_Y,w,DASH_BODY_H);
 for(int i=0;i<v->count;i++){
  struct PopupItem*t=&v->item[i];
  t->x=x+12;t->w=w-24;
  t->y=DASH_BODY_Y+(t->button?168:20+i*30);
 }
}

/* The travelling clock is live throughout. Slide the full-height frosted
 * glass bay and dashboard widgets smoothly off/onto the screen edge in sync
 * with the 3D map tilt so entering and exiting Trips Preview are symmetric. */
static void dash_preview_transition(u32 now){
 int tilt=map_tilt_q8;
 if(tilt<0)tilt=0;
 if(tilt>256)tilt=256;
 int panel=dash_column_width(),left=pref.map_right;
 int extent=dash_expanded?0:panel;
 int off=hud_lerp(panel,0,tilt);
 int vis=extent>off?extent-off:0;
 int extra=!rp_active&&dash_phone_overlay()?0:hud_lerp(0,dash_stack.extra,tilt);
 int seam=hud_lerp(0,DASH_MARGIN,tilt);
 if(vis>0)deck_surface(left?vis-seam:0,W-vis+seam,256-tilt,now,tilt);
 if(!rp_active){
  int ink=hud_ink_alpha;
  int gap=extent?DASH_MARGIN:0;
  dash_drive(left?extent-gap:0,W-extent+gap,dash_expanded?256:0,now);hud_ink_alpha=ink;
 }
 if(vis>0){
  int ox=clip_x,orr=clip_right;
  if(left){if(clip_right>vis)clip_right=vis;}
  else{if(clip_x<W-vis)clip_x=W-vis;}
  dash_draw_side_card(hud_box(left?DASH_MARGIN-off:W-panel+DASH_MARGIN+off,DASH_BODY_Y+extra,
     panel-2*DASH_MARGIN,DASH_BODY_H-extra),now);
  clip_x=ox;clip_right=orr;
 }
 if(rp_active)rp_draw_overlay(now);
 dash_clock_view(dash_clock_box(),extra,now,dash_expanded?tilt:0);
}
