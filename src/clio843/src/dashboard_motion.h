/* Compare only presented UI states. Never take a snapshot from an overlay
 * pre-render, and never buffer or resample the map or navigation guidance. */
static void dash_slide_reset(void){dash_slide.valid=dash_slide.active=0;}
static void dash_slide_begin(u32 now){
 int step=dash_slide.step;dash_slide.step=0;
 if(dash_expanded||dash_motion.active||qr_pill_presenting()||qr_returning(now)||ts_active||
    sheet_page||modal!=MOD_NONE||popup_pose(now).a||freecam_transition_active()||
    dash_stack.active||dash_phone_overlay()||dash_suggest_visible()||dash_sug.trans_active||
    !dash_motion.side||!dash_eligible(now)){
  dash_slide_reset();return;
 }
 int card=dash_active_card(),count=dash_dock_count();
 int dots=count>1?DASH_DOTS_H:0;
 if(dash_pages[card]){
  struct ForecastPanelSnapshot wx=dash_weather(now);
  int h=DASH_BODY_H-dash_stack.extra-dash_media_space(dash_stack.media)-dots;
  if(dash_page_count(card,h,&wx)==1)dash_pages[card]=0;
 }
 struct DashViewKey next={.side=dash_motion.side,.theme=theme_resolved,.card=card,
   .media=dash_stack.media,.extra=dash_stack.extra,.page=dash_pages[card],
   .recent=dash_phone_recent(),.transport=dash_player_visible()&&dash_metadata(),
   .timed=hud_playback.valid,.content=dash_track.hash};
 const struct DashViewKey old=dash_slide.key;
 dash_slide.key=next;
 /* A disconnected or disabled widget must not be repainted as a departing list. */
 if(!dash_card_enabled(old.card)||(dash_slide.active&&!dash_card_enabled(dash_slide.outgoing))||
    !dash_slide.valid||old.side!=next.side||old.theme!=next.theme||old.media!=next.media||old.extra!=next.extra){
  dash_slide.valid=1;dash_slide.active=0;return;
 }
 int widget=old.card!=card;
 if(!widget&&old.page==next.page)return; /* Media track changes animate live text over stationary glass. */
 if(pref.dash_motion==2){dash_slide.active=0;return;}
 struct HudBox b=dash_clock_box();
 if(b.w>DASH_MAX_COLUMN||b.x<0||b.x+b.w>W){dash_slide_reset();return;}
 /* Preserve physical direction of travel across the enabled widget deck. */
 int old_idx=dash_dock_index(old.card),new_idx=dash_dock_index(card);
 int dir=widget&&step?step:wrap_focus(old_idx,-1,count)==new_idx?-1:1;
 if(!widget)dir=next.page>old.page?1:-1;
 int reverse=widget&&dash_slide.active&&dash_slide.widget&&card==dash_slide.outgoing&&dir!=dash_slide.dir;
 u32 elapsed=now-dash_slide.at;
 dash_slide.at=now;dash_slide.ms=pref.dash_motion?145u:260u;
 if(reverse&&elapsed<dash_slide.ms)dash_slide.at-=dash_slide.ms-elapsed;
 dash_slide.dir=dir;dash_slide.widget=widget;dash_slide.outgoing=old.card;dash_slide.outgoing_recent=old.recent;
 if(widget){dash_slide.active=1;return;}
 int start=H-DASH_MARGIN-next.media;
 dash_slide.y=DASH_BODY_Y+next.extra+4;
 dash_slide.h=(start-(next.media?DASH_GAP:0)-4-dots)-dash_slide.y;
 if(dash_slide.h<=0){dash_slide_reset();return;}
 dash_slide.w=b.w-13;dash_slide.x=b.x+4;
 for(int y=0;y<dash_slide.h;y++){
  const u16*src=display_fb+(dash_slide.y+y)*W+dash_slide.x;
  for(int x=0;x<dash_slide.w;x++)dash_slide.previous[y*dash_slide.w+x]=src[x];
 }
 dash_slide.active=1;
}
static void dash_slide_paint(u32 now,u8*rows){
 if(!dash_slide.active)return;
 int q=frame_ease(now-dash_slide.at,dash_slide.ms);
 if(q>=256){dash_slide.active=0;return;}
 if(dash_slide.widget)return; /* Both glass cards were painted over the live map. */
 int w=dash_slide.w,h=dash_slide.h,dir=dash_slide.dir;
 /* Move each row once. No crossfade between unrelated text, even when
  * the driver reverses mid-transition. The surrounding glass remains stationary. */
 int span=h,advance=(span*q+128)>>8;
 for(int i=0;i<h;i++){
  /* Copy incoming pixels before an outgoing row can overwrite them. */
  int row=dir>0?h-1-i:i;
  int old=row+dir*advance,fresh=old-dir*span;
  int at=(dash_slide.y+row)*W+dash_slide.x;
  rows[dash_slide.y+row]=1;
  u16*target=fb+at;
  if(old>=0&&old<h){
   const u16*src=dash_slide.previous+old*w;
   for(int x=0;x<w;x++)target[x]=src[x];
  }else if(fresh>=0&&fresh<h){
   const u16*src=fb+at+(fresh-row)*W;
   for(int x=0;x<w;x++)target[x]=src[x];
  }
 }
}
