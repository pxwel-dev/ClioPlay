/* Retain only outgoing UI pixels. The map always comes from the current
 * renderer front, including during zoom, rotation and a reversed transition.
 * This buffer is shared by mutually exclusive changes of workspace. */
enum { DX_DRIVE, DX_TRIPS, DX_CALL, DX_SYNC, DX_SUMMARY, DX_POPUP, DX_MENU=64 };
enum { DX_PANEL=1, DX_INSTRUMENTS=2, DX_WORKSPACE=4, DX_CORNER=8, DX_CLOCK=16, DX_RECEIPT=32 };
/* A dirty scanline can contain both a pill and moving scenery. Preserve
 * only glass rectangles from the frame actually shown, even if another
 * camera frame has already been prepared. Never translate the map. */
struct DashFootprint {unsigned count;struct HudBox box[HUD_GLASS_CACHE_COUNT];};
static struct DashFootprint dash_presented_glass;
static void dash_record_glass(struct DashFootprint*out){
 out->count=hud_glass_calls;
 for(unsigned i=0;i<out->count;i++)out->box[i]=hud_glass_painted[i];
}
struct DashScene {int mode,side,full,call,lower,guidance,theme,journey,panel_w,notice;};
static struct {
 struct DashScene last;
 int ready,active,mask,alert_swap,call_swap,trip,trip_enter,reveal_y,closing_popup,side,width,full;
 u32 at,ms;
 struct HudBox clock_box;
 u16 ink[FB_PIX];
} dash_change;
/* When Answer becomes a timer, fade the old controls to clean glass
 * before painting the new content. The phone card itself never blinks. */
static int dash_call_ink(u32 now){
 if(!dash_change.active||!dash_change.call_swap)return 16;
 int q=frame_ease(now-dash_change.at,dash_change.ms);
 return q<=128?0:(q-128+4)/8;
}
static struct DashScene dash_scene(void){
 int mode=ts_active?DX_SUMMARY:qr_pill_presenting()?DX_SYNC:
  modal?DX_POPUP:sheet_page?DX_MENU+sheet_page:rp_active?DX_TRIPS:
  dash_phone_overlay()?DX_CALL:DX_DRIVE;
 const struct HudCard*t=dash_card(HC_TURN),*r=dash_card(HC_ROAD),*s=dash_card(HC_STATUS);
 int panel_w=(!sheet_page&&!ts_active&&modal==MOD_NONE&&!qr_pill_presenting()&&dash_expanded)?0:dash_panel_width();
 return (struct DashScene){mode,pref.map_right,dash_expanded,
   mode==DX_CALL?handset.state*2+!!call_actions:0,
   (t->box.a?1:0)|(dash_card(HC_TURN_NEXT)->box.a?2:0)|(r->kind<<2)|
   (dash_card(HC_SPEED)->box.a?256:0)|(lg_hud_to?512:0),
   dash_guidance(s),theme_resolved,dash_journey(),panel_w,dash_corner.to!=0};
}
static int dash_box_padded(struct HudBox b,int x,int y){
 return b.w>0&&b.h>0&&(unsigned)(x-(b.x-2))<(unsigned)(b.w+4)&&(unsigned)(y-(b.y-1))<(unsigned)(b.h+5);
}
static int dash_clock_pixel(int x,int y){
 return dash_box_padded(dash_clock_footprint,x,y)||dash_box_padded(dash_change.clock_box,x,y);
}
static int dash_change_region(int x,int y){
 int side=dash_change.side?x:W-1-x;
 if(dash_change.mask&DX_RECEIPT)return side>=dash_change.width;
 if(dash_change.mask&DX_WORKSPACE){
  /* The rounded map starts exactly at the panel boundary. Keep its
   * entire footprint, including the inner six pixels of the speed card. */
  if(dash_change.trip&&dash_change.trip_enter&&!dash_change.full&&side<dash_change.width)return 0;
  return y>=DASH_BODY_Y||side>=dash_change.width;
 }
 /* Keep the recessed frosted glass bay surround and cut-glass seam 100% live
  * and undisturbed; only crossfade the card interiors inside the bay. */
 int in_bay=side>=DASH_MARGIN&&side<dash_change.width-DASH_MARGIN;
 if(y<DASH_BODY_Y+DASH_JOURNEY_H&&side<dash_change.width){
  if((dash_change.mask&DX_CLOCK)&&y>=DASH_MARGIN)return in_bay;
  if(y>=DASH_BODY_Y&&(dash_change.mask&DX_PANEL))return in_bay;
  return 0;
 }
 if(side<dash_change.width&&(dash_change.mask&DX_PANEL))
  return in_bay&&y>=DASH_BODY_Y&&y<H-DASH_MARGIN+3;
 if(y>=128)return (dash_change.full||side>=dash_change.width)&&(dash_change.mask&DX_INSTRUMENTS);
 return y<110&&(dash_change.mask&DX_CORNER);
}
/* Sample before a map rebuild, never during speculative overlay rendering. */
/* Every row is made of two contiguous ranges separated by the panel
 * boundary. Skip untouched ranges before reading a single pixel. */
static int dash_change_span(int y,int *first,int *end){
 int split=dash_change.side?dash_change.width:W-dash_change.width;
 int lx=dash_change.side?(split>DASH_MARGIN?DASH_MARGIN:0):0;
 int rx=dash_change.side?(W-1):(W-1-DASH_MARGIN>=split?W-1-DASH_MARGIN:W-1);
 int l=split>0&&dash_change_region(lx,y),r=split<W&&dash_change_region(rx,y);
 *first=l?0:split;*end=r?W:split;
 return l||r;
}
static void dash_capture_trip(void){
 for(int i=0;i<FB_PIX;i++)dash_change.ink[i]=1;
 for(unsigned k=0;k<dash_presented_glass.count;k++){
  struct HudBox b=dash_presented_glass.box[k];
  int top=b.y>0?b.y:0,end=b.y+b.h+4;
  int left=b.x>1?b.x-1:0,right=b.x+b.w+1;
  if(end>H)end=H;
  if(right>W)right=W;
  for(int y=top;y<end;y++)for(int x=left;x<right;x++){
   if(!dash_change_region(x,y)||dash_clock_pixel(x,y))continue;
   int i=y*W+x;u16 old=display_fb[i];
   if(old!=(*render_front)[i])dash_change.ink[i]=old==1?0:old;
  }
 }
}
static void dash_change_sample(u32 now){
 if(pref.dash_motion==2||!renderer.valid||boot_fade.image||
    renderer.last_fade||renderer.theme!=theme_resolved){
  dash_change.active=dash_change.ready=0;return;
 }
 struct DashScene a=dash_change.last,b=dash_scene();
 dash_change.last=b;
 /* Optical codes must never be blended with retained labels or replayed
  * after dismissal. The live sheet owns its entrance and the map reframe. */
 if(b.mode==DX_SYNC||a.mode==DX_SYNC||b.mode==DX_SUMMARY){
  dash_change.active=0;dash_change.ready=1;return;
 }
 if(!dash_change.ready){dash_change.ready=1;return;}
 if(a.side!=b.side||a.theme!=b.theme){dash_change.active=0;return;}
 int mask=0,trip=(a.mode==DX_TRIPS)!=(b.mode==DX_TRIPS);
 int wide=(a.mode>=DX_MENU&&!dash_page(a.mode-DX_MENU))||
          (b.mode>=DX_MENU&&!dash_page(b.mode-DX_MENU));
 int resizing=a.panel_w!=b.panel_w;
 if(a.mode!=b.mode){
  mask=trip||wide?DX_WORKSPACE:DX_PANEL;
 }else if(a.call!=b.call)mask=DX_PANEL;
 if(a.guidance!=b.guidance||(a.notice&&b.notice&&a.notice!=b.notice)||
    ((a.notice||b.notice)&&a.mode!=b.mode))mask|=DX_CORNER;
 if(!trip&&a.mode!=DX_TRIPS){
  /* Dashboard Only live-animates alert-row and lane handoffs directly into
   * the speed card, so avoid ghosting a static snapshot over the expansion. */
  int deck_live=deck_view.only&&!a.full&&!b.full&&(a.lower&1)&&(b.lower&1)&&
   ((a.lower^b.lower)&~(2|512|(63<<2)))==0&&
   (((a.lower>>2)&63)!=HUD_ROAD_SIGNBOARD&&((b.lower>>2)&63)!=HUD_ROAD_SIGNBOARD);
  if(a.lower!=b.lower&&!deck_live)mask|=DX_INSTRUMENTS;
  if(a.journey!=b.journey)mask|=DX_CLOCK;
 }
 /* When the column width changes (e.g. Dashboard <-> Menu or Full Map <-> Menu),
  * dash_motion, dash_stack and dash_settings animate the live rounded pills directly.
  * Never overlay a fixed-width static snapshot across resizing pills or the moving map. */
 if(resizing&&!(mask&DX_WORKSPACE)){
  mask&=~(DX_PANEL|DX_CLOCK|DX_INSTRUMENTS);
  if(dash_change.active&&!(dash_change.mask&DX_WORKSPACE))dash_change.active=0;
 }
 /* Release only the statistics half over the map. The live clock and
  * incoming widgets stay crisp and no optical payload is retained. */
 if(a.mode==DX_SUMMARY){mask=DX_WORKSPACE|DX_RECEIPT;trip=0;}
 if(!mask)return;
 /* Interruptions start at the last presented frame, including concurrent
  * corner and instrument changes. A new workspace owns the whole scene. */
 if(dash_change.active&&!(mask&DX_WORKSPACE)&&!(dash_change.mask&DX_WORKSPACE))
  mask|=dash_change.mask;
 dash_change.full=a.full&&b.full&&a.mode<DX_MENU&&b.mode<DX_MENU;
 /* Signs and camera warnings own the same rectangle. Fade through
  * clear glass there, never composite two competing sets of text. */
 int prev=(a.lower>>2)&63,next=(b.lower>>2)&63;
 dash_change.alert_swap=prev&&next&&((prev==HUD_ROAD_SIGNBOARD)!=(next==HUD_ROAD_SIGNBOARD))&&
  !(mask&DX_WORKSPACE)&&a.full==b.full;
 dash_change.call_swap=a.mode==DX_CALL&&b.mode==DX_CALL&&a.call!=b.call&&
  !resizing&&!a.full&&!b.full&&(mask&DX_PANEL);
 dash_change.mask=mask;dash_change.side=b.side;
 dash_change.width=dash_change.full?DASH_FULL_JOURNEY+DASH_MARGIN:
  (a.panel_w>b.panel_w?a.panel_w:b.panel_w);
 if(mask&DX_RECEIPT)dash_change.width=a.panel_w;
 dash_change.trip=trip;dash_change.trip_enter=trip&&b.mode==DX_TRIPS;
 dash_change.closing_popup=a.mode==DX_POPUP;
 dash_change.clock_box=dash_clock_footprint;
 /* Grow the call surface out of the selected contact. The old list stays
  * readable outside the moving boundary until the call controls reach it. */
 dash_change.reveal_y=a.mode==DX_DRIVE&&!a.full&&b.mode==DX_CALL&&
    handset.state==CALL_DIAL&&dash_widget_id(pref.dash_card)==DASH_CARD_PHONE?dash_contact_y:0;
 dash_change.at=now;dash_change.ms=trip?400u:a.mode>=DX_MENU&&b.mode>=DX_MENU?150u:mask==DX_INSTRUMENTS?200u:280u;
 if(pref.dash_motion==1)dash_change.ms/=2;
 if(trip){dash_capture_trip();dash_change.active=1;return;}
 for(int y=0;y<H;y++){
  int first,end;if(!dash_change_span(y,&first,&end))continue;
  for(int x=first;x<end;x++){
   if(!dash_change_region(x,y)){dash_change.ink[y*W+x]=1;continue;}
   int i=y*W+x;
   u16 old=display_fb[i];
   /* Reserve one near-black value for transparency in the transient layer. */
   dash_change.ink[i]=!renderer.last_overlay[y]||old==(*render_front)[i]?1:old==1?0:old;
  }
 }
 dash_change.active=1;
}
static void dash_change_paint(u32 now,u8*rows){
 if(!dash_change.active)return;
 int q=frame_ease(now-dash_change.at,dash_change.ms);
 if(q>=256||pref.dash_motion==2){dash_change.active=0;return;}
 int out=(256-q+8)>>4,in=16-out;
 /* A single tall instrument face spans the old header/body cut line.
  * Dissolve it intact before the map is exposed under the Trips dock. */
 int leaving_deck=dash_change.trip&&dash_change.trip_enter&&deck_view.only;
 int origin=dash_change.reveal_y;
 int radius=origin-DASH_BODY_Y;
 if(radius<H-origin)radius=H-origin;
 int reach=((radius+16)*q+128)>>8;
 /* When exiting Trips Preview back to Dashboard, keep the live incoming
  * frosted glass bay completely crisp with zero ghosting from the Trips dock. */
 int live_bay=0;
 /* The invitation already animates its own handoff. A retained panel
  * from a closing sheet or call must not paint over it afterwards. */
 struct HudBox invitation={0};
 if(dash_suggest_visible()){
  int side=dash_motion.side;
  if(side)invitation=dash_panels(dash_body_pose(iabs32(side),side>0,dash_stack.extra),dash_stack.media).widget;
 }
 if(dash_change.trip&&!dash_change.trip_enter&&!dash_expanded&&freecam_transition_active()){
  int tilt=map_tilt_q8<0?0:map_tilt_q8>256?256:map_tilt_q8;
  int panel=dash_column_width();
  int vis=panel-hud_lerp(panel,0,tilt);
  if(vis>0)live_bay=vis+DASH_MARGIN;
 }
 for(int y=0;y<H;y++){
  int first,end;if(!dash_change_span(y,&first,&end))continue;
  int sy=y;
  if(dash_change.trip&&!leaving_deck)sy+=y<DASH_BODY_Y?(q*48+128)>>8:-((q*20+128)>>8);
  int valid=sy>=0&&sy<H&&((sy<DASH_BODY_Y)==(y<DASH_BODY_Y));
  int blend=in;
  if(origin){
   blend=reach-(y>origin?y-origin:origin-y);
   if(blend<0)blend=0;
   if(blend>16)blend=16;
  }
  int dirty=0;
  for(int x=first;x<end;x++){
   if(!dash_change_region(x,y))continue;
   if(invitation.w&&dash_box_padded(invitation,x,y))continue;
   if(dash_change.trip&&dash_clock_pixel(x,y))continue;
   if(live_bay&&(dash_change.side?x<live_bay:x>=W-live_bay))continue;
   int i=y*W+x;
   u16 old=valid&&(sy==y||dash_change_region(x,sy))?dash_change.ink[sy*W+x]:1;
   u16 back=(*render_front)[i],fresh=fb[i];
   /* Opening Trips already animates the aperture. Don't fade it twice
    * where the sliding widget column previously ended. */
   if(leaving_deck){
    if(old!=1&&in<8){fb[i]=hud_mix16(old,fresh,(unsigned)(in*2));dirty=1;}
    continue;
   }
   if(old==1&&dash_change.trip&&dash_change.trip_enter&&y<DASH_PILL_Y-8)continue;
   if(old==1&&fresh==back)continue;
   if(old==1)old=back;
   int mix=blend;
   if(dash_change.call_swap&&y>=DASH_BODY_Y&&(dash_change.side?x:W-1-x)<dash_change.width){
    if(in>=8)continue;
    mix=in*2;
   }else if(dash_change.trip&&y>=DASH_PILL_Y-8){
    /* The Trips dock shares these rows with speed and turn instructions. */
    if(in<8){fresh=back;mix=in*2;}
    else{old=back;mix=(in-8)*2;}
   }else if(dash_change.alert_swap&&(dash_change.full?
      (y>=DASH_PILL_Y&&x>=HUD_SIDE_W+DASH_MARGIN&&x<W-HUD_SIDE_W-DASH_MARGIN):
      (y>=DASH_PILL_Y-DASH_ALERT_H-DASH_GAP&&y<DASH_PILL_Y))){
    if(in<8){fresh=back;mix=in*2;}
    else{old=back;mix=(in-8)*2;}
   }
   if(old==fresh)continue;
   fb[i]=hud_mix16(old,fresh,(unsigned)mix);
   dirty=1;
  }
  if(dirty)rows[y]=1;
 }
 /* Only a visible, live invitation may take ownership of OK or BACK. */
 if(in<8&&(dash_change.mask&(DX_WORKSPACE|DX_CORNER))){hud_inv_disarm();ni_action_drawn=0;}
}
