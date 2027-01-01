/* Finished background, background under construction, and displayed composite.
 * A background yield can present only the finished image, never partial roads.
 * Pill/camera clocks are independent; a rotation never resets HUD state. */
static u16 render_maps[2][FB_PIX] __attribute__((aligned(4)));
static u16 (*render_front)[FB_PIX]=&render_maps[0],(*render_work)[FB_PIX]=&render_maps[1];
enum {SCENE_DASH_SIDE=32,SCENE_DASH_Y,SCENE_DASH_LABELS,SCENE_FIELD_COUNT};
struct RenderMapScene {
 int zoom,close_road_hud;
 u32 state[SCENE_FIELD_COUNT];
};
#define FRAME_PREVIEW_MAP_MS 1000u
static struct {
 struct FrameClock ui;
 struct RenderMapScene scene;
 u32 map_at,preview_map_at,check_at,present_at;
 u32 camera_deferred_serial,camera_deferred_elapsed,hud_input_serial,hud_rp_serial;
 int valid,page,theme,building,pending,model_pending,initialized,last_route,camera_pending;
 int camera_deferred,explore_resume_dirty,last_freecam;
 int last_fade,moving;
 u8 last_overlay[H];
 u32 map_period,ui_period;
} renderer;
/* Parked maps ignore ordinary HUD dirtiness. Use the same invalidation
 * as a day/night switch even when only the palette has changed. */
static void invalidate_map_palette(void){renderer.theme=-1;}
static struct {
 u32 at,presents,maps,rotations,late,max_late,max_present_ms,max_map_ms,route_ms;
 u32 controls_only,dash_prepared,fb_partial,fb_bytes,max_copy_ms,max_flush_ms,explore_prep_ms,overlay_frames,overlay_prep_ms,overlay_aborts;
} render_stats;
/* Align a shared halfword offset before word bursts. Keep a scalar fallback
 * for mismatched alignments; the RGB565 globals need only two-byte alignment. */
typedef u32 FrameWord __attribute__((__may_alias__));
static void render_copy_pixels(u16*to,const u16*from,unsigned count){
 if(((unsigned long)to^(unsigned long)from)&3u){for(unsigned i=0;i<count;i++)to[i]=from[i];return;}
 if((unsigned long)to&3u){*to++=*from++;count--;}
 FrameWord*d=(FrameWord*)to;const FrameWord*s=(const FrameWord*)from;
 unsigned i=0,words=count/2;
 for(;i+8<=words;i+=8){
  FrameWord a=s[i],b=s[i+1],c=s[i+2],e=s[i+3],f=s[i+4],g=s[i+5],h=s[i+6],j=s[i+7];
  d[i]=a;d[i+1]=b;d[i+2]=c;d[i+3]=e;d[i+4]=f;d[i+5]=g;d[i+6]=h;d[i+7]=j;
 }
 for(;i<words;i++)d[i]=s[i];
 if(count&1u)to[count-1]=from[count-1];
}
static void render_copy(u16*to,const u16*from){render_copy_pixels(to,from,FB_PIX);}

struct FrameBand {int first,end;};
static int frame_band_next(const u8*rows,int from,struct FrameBand*band){
 while(from<H&&!rows[from])from++;
 if(from==H)return 0;
 band->first=from;
 while(from<H&&rows[from])from++;
 band->end=from;
 return 1;
}
static void render_restore_rows(void){
 struct FrameBand band;
 for(int row=0;frame_band_next(renderer.last_overlay,row,&band);row=band.end){
  unsigned start=(unsigned)band.first*W;
  render_copy_pixels(fb+start,*render_front+start,(unsigned)(band.end-band.first)*W);
 }
}

static int frame_fb_fd=-1,frame_fb_ready=0,frame_fb_verified=0,frame_fb_legacy=0;
static int frame_contrast_presented;

/* Navcore's ttgfb exposes two RGB565 pages through the Linux framebuffer ABI.
 * Use the inactive page for camera frames while the LCD scans the current one. */
enum {FB_GET_MODE=0x4600,FB_GET_FIXED=0x4602,FB_PAN=0x4606,FB_BLANK=0x4611,FB_ACTIVATE_VBLANK=16};
struct FrameFbMode {
 u32 width,height,virtual_width,virtual_height,x_offset,y_offset,bits,grayscale;
 u32 colour_fields[12],nonstandard,activate,fields[18];
};
struct FrameFbFixed {
 char id[16];
 u32 memory,length,type,type_aux,visual;
 u16 xpan,ypan,ywrap,pad;
 u32 stride,fields[5];
};
_Static_assert(sizeof(struct FrameFbMode)==160,"framebuffer mode ABI");
_Static_assert(sizeof(struct FrameFbFixed)==68,"ARM framebuffer fixed-info ABI");
static struct FrameFbMode frame_fb_mode;
static int frame_fb_pan_support,frame_fb_page;
#ifdef HOST_TEST
static long (*frame_fb_test_ioctl)(int,u32,long);
#endif
static long frame_fb_ioctl(u32 req,void *arg){
#ifdef HOST_TEST
 if(frame_fb_test_ioctl)return frame_fb_test_ioctl(frame_fb_fd,req,(long)arg);
#endif
 return s_ioctl(frame_fb_fd,req,(long)arg);
}
static int frame_fb_probe_pan(void){
 if(frame_fb_pan_support)return frame_fb_pan_support>0;
 struct FrameFbFixed f={0};
 struct FrameFbMode m={0};
 frame_fb_pan_support=-1;
 if(frame_fb_ioctl(FB_GET_MODE,&m)!=0||frame_fb_ioctl(FB_GET_FIXED,&f)!=0)return 0;
 if(m.width!=W||m.height!=H||m.virtual_width!=W||m.virtual_height<2*H||
    m.x_offset||m.y_offset||m.bits!=16||m.nonstandard||f.type||
    f.stride!=W*sizeof(u16)||f.length<sizeof(fb)*2u||!f.ypan||H%f.ypan)return 0;
 frame_fb_mode=m;
 frame_fb_pan_support=1;
 return 1;
}
static int frame_fb_write_page(int page,int first,int end){
 unsigned offset=(unsigned)page*sizeof(fb)+(unsigned)first*W*sizeof(u16);
 unsigned bytes=(unsigned)(end-first)*W*sizeof(u16);
 if(s_lseek(frame_fb_fd,(long)offset,SEEK_SET_)!=(long)offset)return 0;
 const u16*output=display_output_pixels(fb+first*W,(unsigned)(end-first)*W);
 long written=s_write(frame_fb_fd,output,bytes);
 if(written>0)render_stats.fb_bytes+=(u32)written;
 return written==(long)bytes;
}
static int frame_fb_write(int first,int end){
 return frame_fb_write_page(frame_fb_page,first,end);
}
static int frame_fb_flip(int page){
 if(!frame_fb_write_page(page,0,H))return 0;
 struct FrameFbMode m=frame_fb_mode;
 m.y_offset=(u32)page*H;
 m.activate=FB_ACTIVATE_VBLANK;
 if(frame_fb_ioctl(FB_PAN,&m)!=0)return 0;
 frame_fb_page=page;
 frame_fb_ready=1;
 return 1;
}
static int frame_fb_restore_first_page(void){
 return !frame_fb_page||(frame_fb_fd>=0&&frame_fb_flip(0));
}
/* Check the full first partial update, including untouched rows. A driver
 * which ignores the seek or cannot verify readback uses the legacy write. */
static int frame_fb_check(void){
 const u16*expected=display_output_pixels(fb,FB_PIX);
 u16 pixels[2048];
 long offset=(long)frame_fb_page*(long)sizeof(fb);
 if(s_lseek(frame_fb_fd,offset,SEEK_SET_)!=offset)return 0;
 for(unsigned i=0;i<FB_PIX;i+=2048u){
  unsigned n=FB_PIX-i;if(n>2048u)n=2048u;
  if(s_read(frame_fb_fd,pixels,n*sizeof(*pixels))!=(long)(n*sizeof(*pixels)))return 0;
  for(unsigned j=0;j<n;j++)if(pixels[j]!=expected[i+j])return 0;
 }
 return 1;
}
static int frame_fb_present(int full,const u8*rows,int camera){
 /* Keep the model running but leave scanout alone while OEM video is active. */
 if(vehicle_can.screen_valid&&vehicle_can.screen_state){frame_fb_ready=0;return 0;}
 int level=display_contrast_level();
 if(level!=frame_contrast_presented){
  frame_contrast_presented=level;full=1;frame_fb_ready=frame_fb_verified=0;
 }
 if(!frame_fb_legacy){
  if(frame_fb_fd<0)frame_fb_fd=(int)s_open(FB_PATH,O_RDWR_|O_CREAT_,0666);
  if(frame_fb_fd>=0){
   if(camera&&frame_fb_probe_pan()){
    if(frame_fb_flip(1-frame_fb_page))return 1;
    frame_fb_pan_support=-1;
   }else if(!camera&&frame_fb_page){
    if(frame_fb_restore_first_page())return 1;
    full=1;
   }
   if(!full&&frame_fb_ready){
    struct FrameBand bands[8],b;
    unsigned n=0,coverage=0;
    for(int row=0;frame_band_next(rows,row,&b);row=b.end){
     if(n==sizeof(bands)/sizeof(bands[0])){full=1;break;}
     bands[n++]=b;
     coverage+=(unsigned)(b.end-b.first);
    }
    if(!n)return 1;
    /* Wide coverage costs nearly a full transfer. Use a single write. */
    if(!full&&coverage<=H*3u/4u){
     unsigned i=0;
     for(;i<n;i++)if(!frame_fb_write(bands[i].first,bands[i].end))break;
     if(i==n&&(frame_fb_verified||frame_fb_check())){
      frame_fb_verified=1;render_stats.fb_partial++;return 1;
     }
     /* A failed band may have reached the display. Restore the whole frame. */
    }else if(frame_fb_write(0,H))return 1;
   }else if(frame_fb_write(0,H)){frame_fb_ready=1;return 1;}
   if(frame_fb_page)return 0;
   s_close(frame_fb_fd);frame_fb_fd=-1;
  }
  frame_fb_legacy=1;
 }
 frame_fb_ready=0;
 if(!fb_flush())return 0;
 render_stats.fb_bytes+=sizeof(fb);
 return 1;
}

/* Keep labels steady through HUD animation. Close views refresh once when the
 * current street moves between the temporary HUD name and the map labels. */
static struct RenderMapScene render_map_scene(void){
 int z=active_zoom(),route=route_status==R_READY,offer=traffic_offer_valid(),cam_m=camera_marker_active();
 return (struct RenderMapScene){z,(z>6||dash_label_margin())&&crop_road_hud_shown(hud_now_ms()),{
  (u32)freecam,freecam?(u32)cam_lat:0,freecam?(u32)cam_lon:0,
  (u32)gps_display_fix(),(u32)track_valid,(u32)display_course_valid,(u32)mapok,(u32)mapfmt,
  (u32)route,route?(u32)route_n:0,route?(u32)route_head:0,
  route?traffic_route_revision:0,route?(u32)nav_man_idx:0,route?(u32)nav_man_type:0,
  (u32)(offer?1|((ni_offer_view_current()&&ni_offer_view.delta_known)?2:0)|(ml_offer_kind<<2):0),offer?traffic_offer_serial:0,offer?(u32)(ni_offer_view_current()&&ni_offer_view.delta_known?ni_offer_view.delta_ds:(s32)traffic_saving):0,offer?(u32)pref.language:0,
  (u32)visual_snap.dlat4,(u32)visual_snap.dlon4,
  (u32)cam_m,cam_m?camera_current.id:0,cam_m?(u32)(camera_average|(camera_is_overspeed()<<1)):0,
  (u32)rp_active,(u32)rp_mode,(u32)rp_recalc,(u32)rp_count,(u32)rp_selected,rp_active?rp_serial:0,(u32)((rp_sug_focus<<1)|(rp_sug_kind<<2)),(u32)rp_pin_valid,ni_slow_serial,
  [SCENE_DASH_SIDE]=(u32)dash_label_margin(),[SCENE_DASH_Y]=(u32)drive_cy,
  [SCENE_DASH_LABELS]=dash_label_margin()?(((u32)dash_label_top(dash_motion.side)<<10)|(lg_hud_to?512u:0u)|
     (dash_card(HC_TURN_NEXT)->box.a?(dash_card(HC_TURN_NEXT)->kind==MAN_ROUNDABOUT?128u:64u):0u)|
     (dash_card(HC_TURN)->box.a&&dash_card(HC_ROAD)->kind?256u:0u)):0u
 }};
}
/* A passive comparison is one map/HUD snapshot. Do not publish a new
 * numerical estimate over the previous cached map during a cooperative yield. */
static int render_same_comparison(const struct RenderMapScene*a,const struct RenderMapScene*b){
 return a->state[14]==b->state[14]&&a->state[15]==b->state[15]&&a->state[16]==b->state[16]&&a->state[17]==b->state[17];
}
static int render_same_scene(const struct RenderMapScene*a,const struct RenderMapScene*b){
 if(a->zoom!=b->zoom||a->close_road_hud!=b->close_road_hud)return 0;
 for(unsigned i=0;i<sizeof(a->state)/sizeof(a->state[0]);i++)if(a->state[i]!=b->state[i])return 0;
 return 1;
}
/* Structural map comparison for held/pre-processed transitions: ignores
 * transient live-car motion telemetry (visual snap, route head, street HUD,
 * focus serial) so moving cars never abort pre-processed camera/overlay batches. */
static int render_explore_same_scene(const struct RenderMapScene*a,const struct RenderMapScene*b){
 if(a->zoom!=b->zoom)return 0;
 static const u8 idx[]={0,1,2,3,6,7,8,9,11,14,15,16,17,23,24,25,26,27,29,30,31,32};
 for(unsigned i=0;i<sizeof(idx);i++)if(a->state[idx[i]]!=b->state[idx[i]])return 0;
 return 1;
}

static void render_prepare(u32 now);
static void render_paint_overlay(u32 now,u8*rows);
#include "dashboard_motion.h"
#include "dashboard_transitions.h"
#include "explore_frames.h"
static int dashboard_overlay_active(void){
 return deck_moving(menu_presented_at)||dash_change.active||dash_slide.active||dash_corner.active||dash_stack.active;
}
static int render_transition_active(u32 now){
 if(dashboard_overlay_active()||dash_track_sliding(now)||dash_sug_animating(now))return 1;
 if(rp_overlay_animating(now)||lg_hud_animating(now)||ts_animation_active(now)||boot_fade.image||renderer.camera_pending||hud_menu_animating(now)||popup_animating(now)||menu_animating(now)||qr_pill_animating(now))return 1;
 if(screen==SCR_MAP||bottom_pose(now)>0){
  for(int id=HC_SPEED;id<HC_COUNT;id++){
   struct HudTween*t=&hud_tween[id];if(!t->seen||(!t->from.a&&!t->target.box.a))continue;
   if(now-t->position_at<320u||hud_status_frame_at-t->position_at<320u||
      now-t->fast_content_at<220u||hud_status_frame_at-t->fast_content_at<220u)return 1;
  }
  if(hud_speed_over||now-hud_speed_at<360u||hud_status_frame_at-hud_speed_at<360u||
     hud_camera_over||now-hud_camera_at<360u||hud_status_frame_at-hud_camera_at<360u||
     (freecam_transition_active()&&!explore_preparing()&&!renderer.camera_deferred))return 1;
 }
 return 0;
}
static int route_throttled;
/* Keep drawing through the final settled frame even if only the player
 * would normally repaint between model updates. */
static int render_dynamics_sliding(u32 now){
 return pref.dash_card==DASH_CARD_DYNAMICS&&screen==SCR_MAP&&!dash_expanded&&
  !sheet_page&&!rp_active&&!freecam&&!ts_active&&modal==MOD_NONE&&!qr_pill_presenting()&&
  !dash_phone_overlay()&&!dash_suggest_visible()&&gps.fix&&dynamics_fresh(now)&&
  dash_g_progress(menu_presented_at)<256;
}
static int render_animation_active(u32 now){
 if(render_dynamics_sliding(now))return 1;
 if(deck_moving(menu_presented_at)||dash_motion.active||dash_controls_moving(menu_presented_at)||dash_notice_animating(menu_presented_at))return 1;
 if((screen==SCR_MAP&&!rp_active&&!freecam&&!ts_active&&speed_animating(menu_presented_at))||render_transition_active(now)||
    (screen==SCR_MAP&&(hud_inv_timed_card(&hud_tween[HC_STATUS].target)||dash_suggest_visible()||ni_action_live(now)||ni_action_presented))||
    ((rp_active&&rp_countdown_active)||rp_loading())||
    (ts_active&&(ts_mode==1||ts_mode==2))||
    (screen==SCR_MAP&&!freecam&&!rp_active&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()&&dash_controls.visible&&(dash_track.scroll||dash_controls.to||(hud_playback.valid&&(hud_playback.playing||now-hud_playback.at<320u))))||
    (sheet_page&&dash_page(sheet_page)&&dash_settings_scroll)||
    (screen==SCR_MAP&&hud_camera_bar.valid&&now-hud_camera_bar.at<320u))return 1;
 /* Value-only updates share the HUD cadence until their last fade frame.
  * An idle display still holds its last image without repainting it. */
 int cards=screen==SCR_MAP||bottom_pose(now)>0?HC_COUNT:HC_SPEED;
 for(int id=0;id<cards;id++){
  const struct HudTween*t=&hud_tween[id];
  if(t->target.box.a&&!frame_due(menu_presented_at,t->content_at+220u))return 1;
 }
 return 0;
}
static void render_prepare(u32 now){
 (void)dash_arrival_interrupt(now);
 hud_prepare(active_zoom(),now,1);hud_driver_prepare(now);menu_prepare(now);rp_prepare(now);dash_corner_sample(now);dash_stack_sample(now);dash_sug_sample(now);dash_controls_sample(now);
 if(menu_pending)renderer.model_pending=1;
}
#include "overlay_frames.h"
/* Only finite page and camera transitions gate route work. Live clocks,
 * progress bars, audio and warnings must never starve a search. */
static int route_transition_pending(u32 now){
 if(!renderer.initialized||!((rp_active&&(rp_mode==RP_MODE_ROUTE||trip_need_route))||route_exit_wait||
    trip_start_calculating||trip_manual_preview))return 0;
 return rp_overlay_animating(now)||menu_animating(now)||overlay.batch_count||
        renderer.camera_deferred||renderer.camera_pending||explore.frames||
        freecam_transition_active();
}


static int render_hud_animating_finite(u32 now){
 if(overlay.batch_count)return 1;
 u32 clock=overlay_hud_clock(now);
 if(overlay_stepping(now))return 1;
 if(overlay_transition_remaining(clock)>0)return 1;
 if(rp_overlay_animating(clock)||menu_animating(clock)||popup_animating(clock)||
    lg_hud_animating(clock)||ts_animation_active(clock))return 1;
 return 0;
}
static int render_camera_follow_blocked(u32 now){
 return freecam_transition_active()||renderer.camera_deferred||explore.frames!=0||overlay.batch_count!=0||
        rp_overlay_animating(now)||menu_animating(now)||popup_animating(now)||
        qr_pill_animating(now)||ts_animation_active(now)||renderer.camera_pending;
}

/* Never reuse the controls background across a map swap, event, model
 * tick, live prompt or another animation. No speculative full-screen
 * frames are allocated for a play/pause pulse. */
static int render_only_transport(u32 now){
 return dash_underlay.ready&&dash_controls.visible&&!renderer.model_pending&&!render_dynamics_sliding(now)&&
  !renderer.building&&!overlay.built&&!deck_moving(menu_presented_at)&&!dash_motion.active&&!dash_expanded&&
  !sheet_page&&!rp_active&&!freecam&&!ts_active&&modal==MOD_NONE&&
  !qr_pill_presenting()&&!dash_phone_overlay()&&!dash_suggest_visible()&&!dash_sug_animating(now)&&!bt_link_stream&&
  !hud_camera_bar.valid&&!dash_guidance(dash_card(HC_STATUS))&&!dash_corner.progress&&!dash_notice_animating(menu_presented_at)&&
  !ni_action_live(now)&&!ni_action_presented&&!render_transition_active(now)&&
  !dash_tab_moving(menu_presented_at)&&
  !(dash_controls.group&&dash_controls.focus_ms&&
    (s32)(menu_presented_at-dash_controls.focus_at)<(s32)dash_controls.focus_ms);
}
static void render_present(void){
 if(!renderer.valid||renderer.page!=screen||renderer.theme!=theme_resolved)return;
 u32 begin=hud_now_ms();
 int ox=clip_x,oy=clip_y,orr=clip_right,ob=clip_bottom,oa=hud_ink_alpha;
 render_fb=&display_fb;clip_x=clip_y=0;clip_right=W;clip_bottom=H;hud_ink_alpha=16;
 int fading=boot_fade.image!=0;
 int explore_idx=explore.presenting>0?explore.presenting-1:-1;
 explore.presenting=0;
 int camera=explore_idx>=0||(!renderer.camera_deferred&&
             (renderer.camera_pending||freecam_transition_active()));
 int full=renderer.pending||fading||renderer.last_fade||explore_idx>=0;
 if(fading||explore_idx>=0)dash_slide_reset();
 else dash_slide_begin(begin);
 u8 current[H]={0};
 u32 paint_at=0;
 int batched=0,composited=0;
 u32 now=0;
 int controls=!full&&!camera&&render_only_transport(begin);
 if(controls){
  now=paint_at=renderer.present_at=begin;
  dash_control_pixels(0,current);
  clip_bottom=dash_underlay.box.y+dash_underlay.box.h-2;
  if(dash_underlay.scroll)dash_media_text(dash_underlay.box,now);
  dash_draw_transport(dash_underlay.box,now);clip_bottom=H;
  render_stats.controls_only++;
 }else if(explore_idx>=0){
  dash_underlay.ready=0;
  render_copy(fb,explore.frames[explore_idx]);
  now=hud_now_ms();renderer.present_at=now;
  for(int row=0;row<H;row++)current[row]=explore.rows[explore_idx][row];
  ni_action_drawn=0;
  hud_suggestion_invited=explore.suggestion[explore_idx];
  hud_parking_invited=explore.parking[explore_idx];
  hud_stop_invited=explore.stop[explore_idx];hud_favourite_invited=explore.favourite[explore_idx];
  hud_suggestion_place=explore.place[explore_idx];
  paint_at=explore.frame_at[explore_idx];
  composited=batched=1;
 }else{
  dash_underlay.ready=0;
  if(full)render_copy(fb,*render_front);
  else render_restore_rows();
  /* Read the presentation clock after restoring the backdrop. */
  now=hud_now_ms();renderer.present_at=now;
  const struct OverlayFrame*prepared=overlay.batch_count?overlay_take(full):0;
  batched=prepared!=0;
  if(!batched){
   render_prepare(now);popup_prepare(now);
   prepared=overlay_take(full);
  }
  paint_at=now;
  if(prepared){
   composited=1;
   struct FrameBand band;
   for(int row=0;frame_band_next(prepared->rows,row,&band);row=band.end){
    unsigned start=(unsigned)band.first*W;
    render_copy_pixels(fb+start,prepared->pixels+start,(unsigned)(band.end-band.first)*W);
   }
   for(int row=0;row<H;row++)current[row]=prepared->rows[row];
   ni_action_drawn=0;
   hud_suggestion_invited=prepared->suggestion;
   hud_parking_invited=prepared->parking;hud_stop_invited=prepared->stop;hud_favourite_invited=prepared->favourite;
   hud_suggestion_place=prepared->place;paint_at=prepared->at;
   dash_presented_glass=prepared->glass;
   dash_clock_footprint=prepared->clock;dash_contact_y=prepared->contact_y;
#ifdef HOST_TEST
   dash_presented_clock=prepared->shown_clock;dash_presented_road=prepared->road;
#endif
  }else{
   render_paint_overlay(now,current);dash_record_glass(&dash_presented_glass);
  }
 }
 if(composited){
  if(dash_slide.active&&paint_at-dash_slide.at>=dash_slide.ms)dash_slide.active=0;
  if(dash_change.active&&paint_at-dash_change.at>=dash_change.ms)dash_change.active=0;
 }else{
  dash_slide_paint(paint_at,current);
  dash_change_paint(paint_at,current);
 }
 menu_note_presented(paint_at);popup.presented_at=paint_at;
 boot_fade_apply(now);
 u8 dirty[H];
 for(int row=0;row<H;row++){
  if(controls){dirty[row]=current[row];continue;}
  dirty[row]=current[row]|renderer.last_overlay[row];
  renderer.last_overlay[row]=current[row];
 }
 renderer.last_fade=fading;
 u32 flush_at=pref.debug?hud_now_ms():0;
 int shown=frame_fb_present(full||camera,dirty,camera);
 if(screen_return.report){
  control_log("SCREEN PRESENT",shown,frame_fb_page);
  screen_return.report=0;
 }
 if(shown){hud_inv_note_presented(hud_now_ms());ni_notice_note_presented(paint_at);}
 else{hud_inv_disarm();ni_action_presented=0;}
 if(shown&&startup_timing.active&&!startup_timing.fade_shown&&screen==SCR_MAP&&mapok){
  u32 presented=s_now_ms();
  if(!startup_timing.map_shown){
   startup_timing.map_shown=1;
   startup_timing_mark("MAP_VISIBLE",presented);
  }
  if(!boot_fade.image){
   startup_timing.fade_shown=1;
   startup_timing_mark("MAP_CLEAR",presented);
  }
 }
 clip_x=ox;clip_y=oy;clip_right=orr;clip_bottom=ob;hud_ink_alpha=oa;
 renderer.pending=!shown;
 renderer.hud_input_serial=overlay_input_serial;
 renderer.hud_rp_serial=rp_serial;
 if(!batched)renderer.model_pending=0;
 if(!batched||!overlay.batch_count)menu_pending=0;
 render_stats.presents++;
 u32 done=hud_now_ms(),elapsed=done-begin;
 if(elapsed>render_stats.max_present_ms)render_stats.max_present_ms=elapsed;
 if(pref.debug){
  u32 copy=now-begin,flush=done-flush_at;
  if(copy>render_stats.max_copy_ms)render_stats.max_copy_ms=copy;
  if(flush>render_stats.max_flush_ms)render_stats.max_flush_ms=flush;
 }
 if(frame_due(now,renderer.ui.next)&&now-renderer.ui.next>8u){
  u32 late=now-renderer.ui.next;render_stats.late++;if(late>render_stats.max_late)render_stats.max_late=late;
 }
}
static void render_checkpoint(void){
 /* During calculation or pre-processing, spend time finishing the batch. */
 if(dash_motion.active||route_status==R_CALC||overlay.batch_count||explore_preparing()||renderer.camera_pending||
    freecam_transition_active()||!renderer.building||!renderer.valid||
    renderer.page!=screen||renderer.theme!=theme_resolved)return;
 u32 now=hud_now_ms();if(!frame_due(now,renderer.check_at))return;
 renderer.check_at=now+2u;
 if(!frame_due(now,renderer.ui.next))return;
 if(!renderer.model_pending&&!render_animation_active(now))return;
 struct RenderMapScene current=render_map_scene();
 if(!render_same_comparison(&renderer.scene,&current))return;
 u16(*saved)[FB_PIX]=render_fb;
 struct ExploreView prepared;
 if(explore_live){
  prepared=explore_view();
  explore_set_view(*explore_live);
 }
 render_present();
 frame_advance_ui(&renderer.ui,hud_now_ms(),renderer.ui_period);
 if(explore_live)explore_set_view(prepared);
 render_fb=saved;
}
/* The spare map buffer is also the next dashboard camera frame. Keep
 * the displayed map immutable until its matching pose is due. No third
 * framebuffer, crossfade of map imagery or speculative input dispatch. */
static struct {
 struct RenderMapScene scene;
 int ready,theme,heading;
 s32 lat4,lon4;
 u32 due,input;
} dash_ahead;
static void dash_prepare_background(u32 now){
 if(!dash_motion.active||dash_ahead.ready||renderer.pending||!renderer.valid||
    freecam||rp_active||freecam_transition_active()||explore.frames||overlay.batch_count||
    boot_fade.image||route_throttled||renderer.camera_pending||render_background_dirty||
    (s32)(renderer.ui.next-now)<=(s32)FRAME_GUARD_MS)return;
 struct DashMotion live=dash_motion;
 int cx=drive_cx,cy=drive_cy;
 dash_sample_camera(renderer.ui.next,0);
 if(cx!=drive_cx||cy!=drive_cy){
  dash_ahead.scene=render_map_scene();dash_ahead.due=renderer.ui.next;
  dash_ahead.theme=theme_resolved;dash_ahead.input=overlay_input_serial;
  dash_ahead.lat4=track_lat4;dash_ahead.lon4=track_lon4;dash_ahead.heading=view_course();
  renderer.building=1;visual_snap_frozen=1;render_fb=render_work;
  dash_motion.active=1; /* Suppress cooperative presentation of a future pose. */
  draw_map_background();
  renderer.building=0;visual_snap_frozen=0;render_fb=&display_fb;dash_ahead.ready=1;
  u32 elapsed=hud_now_ms()-now;
  if(elapsed>render_stats.max_map_ms)render_stats.max_map_ms=elapsed;
 }
 drive_cx=cx;drive_cy=cy;dash_motion=live;
}
static void render_background(void){
 u32 begin=hud_now_ms();
 struct RenderMapScene scene=render_map_scene();
 if(dash_ahead.ready&&dash_ahead.due==renderer.ui.next&&frame_due(begin,dash_ahead.due)&&
    dash_ahead.input==overlay_input_serial&&dash_ahead.theme==theme_resolved&&
    track_lat4==dash_ahead.lat4&&track_lon4==dash_ahead.lon4&&view_course()==dash_ahead.heading&&
    render_same_scene(&dash_ahead.scene,&scene)){
  render_stats.dash_prepared++;
 }else{
  renderer.building=1;render_fb=render_work;
  draw_map_background();
  renderer.building=0;render_fb=&display_fb;
 }
 dash_ahead.ready=0;
 u16(*swap)[FB_PIX]=render_front;render_front=render_work;render_work=swap;
 hud_glass_background_changed();
 renderer.valid=renderer.pending=1;renderer.camera_pending=0;renderer.page=screen;renderer.theme=theme_resolved;render_background_dirty=0;
 u32 elapsed=hud_now_ms()-begin;if(elapsed>render_stats.max_map_ms)render_stats.max_map_ms=elapsed;
}
static void render_runtime_reset(u32 now){
 /* Settle a suspended transition and discard the old controller deadline. */
 deck_view.armed=deck_view.wait_split=0;
 if(dash_expanded)deck_view.only=0;
 deck_view.from=deck_view.to=deck_view.only?256:0;
 deck_view.at=now;deck_view.ms=0;
 dash_ahead.ready=0;dash_change.ready=dash_change.active=0;dash_presented_glass.count=0;
 dash_underlay.ready=0;dash_prepare_play_masks();memzero(&dash_controls,sizeof(dash_controls));
 dash_slide_reset();dash_sug_reset();dash_track.slide_active=0;memzero(&dash_stack,sizeof(dash_stack));memzero(&dash_corner,sizeof(dash_corner));memzero(&dash_motion,sizeof(dash_motion));drive_cx=MAP_ANCHOR_X;drive_cy=DRIVE_ANCHOR_Y;
 explore_dispose();overlay_release();overlay.alloc_failed=0;overlay.paint_ms=0;overlay.attempt_end=0;overlay.attempt_input=overlay_input_serial-1u;
 explore.attempted_serial=freecam_anim_serial-1u;
 memzero(&renderer,sizeof(renderer));memzero(&render_stats,sizeof(render_stats));
 frame_fb_ready=0;
 hud_glass_background_changed();popup_reset();
 route_throttled=route_status==R_CALC;route_exit_wait=0;renderer.initialized=1;renderer.page=-1;renderer.theme=-1;renderer.map_at=now;renderer.ui.next=now;
 renderer.hud_input_serial=overlay_input_serial;renderer.hud_rp_serial=rp_serial;renderer.last_freecam=freecam;
 renderer.last_route=route_status;renderer.map_period=route_status==R_CALC?FRAME_CALC_MAP_MS:FRAME_MAP_MS;
 renderer.ui_period=frame_ui_period(route_status==R_CALC);renderer.present_at=now-FRAME_MAP_MS;render_background_dirty=1;render_fb=&display_fb;
}
/* The OEM video switch can blank the panel, change scanout or erase the
 * framebuffer after PAC reports normal. Reclaim it without resetting the UI.
 * Retry twice to cover delayed switch-over, never on periodic normal reports. */
/* Carminat 8.843 CVehicleStatusObserver::SwitchFrameBuffer(0) and
 * CRearViewCamera::SwitchFrameBuffer(0) both pass this mask BY VALUE.
 * This selects the navigation plane independently of FB_PAN and FB_BLANK. */
enum {TT_FB_SELECT=0x40044604,TT_FB_NAV=0x00fff000};
static void render_screen_return(u32 now){
 if(!screen_return.remaining||!vehicle_can.screen_valid||vehicle_can.screen_state||
    (vehicle_can.user_valid&&vehicle_can.user_state!=1))return;
 if(screen_return.remaining<3&&!frame_due(now,screen_return.next))return;
 if(vehicle_status_pending()){poll_vehicle();return;}
 screen_return.remaining--;
 screen_return.next=now+(screen_return.remaining==2?250u:650u);
 if(frame_fb_fd>=0)s_close(frame_fb_fd);
 frame_fb_fd=(int)s_open(FB_PATH,O_RDWR_|O_CREAT_,0666);
 frame_fb_ready=frame_fb_verified=frame_fb_legacy=frame_fb_pan_support=0;
 control_log("SCREEN RESTORE",3-screen_return.remaining,frame_fb_fd);
 if(frame_fb_fd>=0){
  if(screen_return.select_source){
   long result=frame_fb_ioctl(TT_FB_SELECT,(void*)(long)TT_FB_NAV);
   if(!result)screen_return.select_source=0;
   control_log("SCREEN NAV",3-screen_return.remaining,(int)result);
  }
  struct FrameFbMode m={0};
  long mode=frame_fb_ioctl(FB_GET_MODE,&m);
  control_log("SCREEN MODE",(int)mode,(int)m.y_offset);
  if(!mode&&m.width==W&&m.height==H&&m.bits==16&&
     m.virtual_width==W&&!m.x_offset&&!m.nonstandard&&
     (!m.y_offset||(m.y_offset==H&&m.virtual_height>=2*H))){
   frame_fb_mode=m;frame_fb_page=m.y_offset==H;
  }
  long blank=frame_fb_ioctl(FB_BLANK,0);
  control_log("SCREEN UNBLANK",frame_fb_page,(int)blank);
 }
 apply_brightness();
 screen_return.report=1;renderer.pending=1;renderer.ui.next=now;
}
static void render_runtime_step(u32 now,int model_changed){
 if(!renderer.initialized)render_runtime_reset(now);
 render_screen_return(now);
 int transitioning=route_transition_pending(now);
 if(!transitioning)route_exit_wait=0;
 int calculating=route_status==R_CALC&&!transitioning;
 int route_changed=renderer.last_route!=route_status;
 if(calculating!=route_throttled||route_changed){
  renderer.ui.next=now;renderer.model_pending=1;
 }
 route_throttled=calculating;renderer.last_route=route_status;
 renderer.ui_period=frame_ui_period(calculating);
 int input_changed=renderer.hud_input_serial!=overlay_input_serial||renderer.hud_rp_serial!=rp_serial||
  menu_pending||renderer.last_freecam!=freecam;
 renderer.model_pending|=route_changed||model_changed||render_background_dirty||input_changed;
 u32 period=calculating?FRAME_CALC_MAP_MS:FRAME_MAP_MS;
 if(period!=renderer.map_period){renderer.map_period=period;renderer.map_at=now;}
 int map_due=frame_due(now,renderer.map_at);
 /* Input/model services still run while the whole display is capped at 5 Hz. */
 if(calculating&&!frame_due(now,renderer.ui.next))return;
 int batch_interrupted=overlay.batch_count&&(route_changed||!overlay_batch_current());
 if(batch_interrupted)overlay_cancel_batch(now);
 /* Model services keep running. Compose their routine updates after the
  * finite sequence so a clock tick or phone position cannot cut it short. */
 if(!overlay.batch_count){
  popup_prepare(now);
  if(renderer.model_pending||!renderer.valid||renderer.page!=screen||renderer.theme!=theme_resolved)render_prepare(now);
 }
 if(freecam||rp_active||freecam_transition_active()||explore.frames||input_changed||
    overlay_input_serial!=dash_ahead.input||!dash_motion.active||dash_ahead.due!=renderer.ui.next||
    route_changed||calculating||render_background_dirty)dash_ahead.ready=0;
 if(!renderer.valid||frame_due(now,renderer.ui.next))
  dash_sample_camera(dash_ahead.ready?dash_ahead.due:now,!renderer.valid);
 if(deck_view.wait_split){
  /* Sample only on the live pass, never while preparing future map frames. */
  deck_view.at=now;
  if(!dash_motion.active||pref.dash_motion==2||rp_active||freecam)deck_view.wait_split=0;
 }
 dash_change_sample(now);
 renderer.last_freecam=freecam;
 if(renderer.valid&&renderer.theme==theme_resolved)renderer.page=screen;
 struct RenderMapScene scene=render_map_scene();
 int invalid=!renderer.valid||renderer.theme!=theme_resolved;
 int hud_can_lead=!calculating&&!invalid&&!boot_fade.image&&!renderer.last_fade;
 int hud_finite=hud_can_lead&&render_hud_animating_finite(now);
 int explore_ui_dirty=explore.frames&&render_explore_same_scene(&explore.scene,&scene)&&
  (explore.input_serial!=overlay_input_serial||explore.page!=sheet_page||
   explore.modal!=modal||explore.camera!=camera_visible||explore.qr!=qr_pill_serial||explore.ts!=ts_active);
 int hud_input_dirty=hud_can_lead&&freecam_transition_active()&&!overlay.batch_count&&
  ((!explore.frames&&(renderer.hud_input_serial!=overlay_input_serial||
    renderer.hud_rp_serial!=rp_serial||menu_pending))||explore_ui_dirty);
 int immediate_select=(input_changed||menu_pending)&&
  !(sheet_page&&now-menu_at<FRAME_UI_MS)&&
  !(rp_active&&(now-rp_entered_at<FRAME_UI_MS||now-rp_drawer_at<FRAME_UI_MS||now-rp_sub_at<FRAME_UI_MS));
 /* Only the 3D tilt entry/exit shares a timeline with the camera. Inside
  * Trips Preview, scrolling and button focus always animate before the map. */
 int joint=freecam_transition_active()&&(freecam_returning()||(rp_active&&freecam_anim_tilt_from>0));
 int hud_camera_defer=!joint&&(hud_finite||hud_input_dirty);
 int comparison_changed=renderer.valid&&!render_same_comparison(&renderer.scene,&scene);
 int hud_map_defer=!joint&&!comparison_changed&&hud_can_lead&&(overlay.batch_count||immediate_select||(hud_finite&&overlay_batch_moving_allowed(now))||
  (hud_camera_defer&&freecam_transition_active()));
 /* Prioritize HUD animations ahead of camera transitions: pause/defer the map
  * animation at its displayed pose until the fast overlay pass completes. */
 u32 resume_elapsed=0;
 if(!freecam_transition_active()){
  renderer.camera_deferred=0;renderer.camera_deferred_elapsed=0;renderer.explore_resume_dirty=0;
 }else if(hud_camera_defer){
  if(explore.frames){
   int same_serial=explore.attempted_serial==freecam_anim_serial;
   u32 shown_ms=same_serial?(explore.start_ms+explore.shown*FRAME_UI_MS):0u;
   if(shown_ms>FREECAM_ORIENT_ANIM_MS)shown_ms=FREECAM_ORIENT_ANIM_MS;
   int had_shown=explore.shown>0;
   renderer.camera_deferred=1;
   renderer.camera_deferred_serial=freecam_anim_serial;
   renderer.camera_deferred_elapsed=shown_ms;
   explore_dispose();
   if(had_shown)renderer.explore_resume_dirty=1;
   explore.attempted_serial=freecam_anim_serial-1u;
  }else if(!renderer.camera_deferred||renderer.camera_deferred_serial!=freecam_anim_serial){
   renderer.camera_deferred=1;
   renderer.camera_deferred_serial=freecam_anim_serial;
   renderer.camera_deferred_elapsed=0;
  }
  freecam_anim_at=now-renderer.camera_deferred_elapsed;
  freecam_buffered=1;
  renderer.camera_pending=0;
 }else if(renderer.camera_deferred){
  resume_elapsed=renderer.camera_deferred_serial==freecam_anim_serial?renderer.camera_deferred_elapsed:0u;
  renderer.camera_deferred=0;renderer.camera_deferred_elapsed=0;renderer.explore_resume_dirty=0;
  freecam_anim_at=now-resume_elapsed;
  freecam_buffered=0;
 }
 int queued=0;
 if(!renderer.camera_deferred){
  /* A rotating map cannot reuse prepared overlay pixels. Reclaim their
   * buffer before allocating the camera's sequence. */
  if(overlay.frames&&freecam_transition_active())overlay_release();
  queued=explore_sync(now,calculating,&scene,resume_elapsed);
  if(queued)render_background_dirty=0;
  else{
   int was_rotation=freecam_transition_active();
   freecam_orientation_anim_update(now);
   if(was_rotation)renderer.camera_pending=1;
  }
 }
 int ui_due=frame_due(now,renderer.ui.next);
 int moving=gps.fix&&gps.mph10>=5; /* Under half a mile per hour, hold the parked view. */
 int track_live=!freecam&&gps.fix&&track_settling;
 int snap_settling=!freecam&&active_zoom()>=6&&visual_snap_settling();
 int camera_due=renderer.camera_pending&&ui_due;
 int hold_scene=freecam||overlay.batch_count||ts_active;
 int scene_changed=hold_scene
  ? !render_explore_same_scene(&renderer.scene,&scene)
  : (!render_same_scene(&renderer.scene,&scene)||renderer.moving!=moving);
 int live_map_due=0;
 if(overlay.batch_count||ts_active){
  live_map_due=0;
 }else if(freecam){
  if(rp_car_follow_active()&&active_zoom()>=6){
   live_map_due=(moving||track_settling||visual_snap_settling())&&!render_transition_active(now)&&(map_due||render_background_dirty);
  }else{
   live_map_due=moving&&!render_transition_active(now)&&frame_due(now,renderer.preview_map_at);
  }
 }else{
  live_map_due=(moving||track_live||snap_settling)&&(map_due||render_background_dirty);
 }
 if(!freecam&&!rp_active&&!overlay.batch_count&&
    (scene.state[SCENE_DASH_LABELS]!=renderer.scene.state[SCENE_DASH_LABELS]||
     scene.state[SCENE_DASH_Y]!=renderer.scene.state[SCENE_DASH_Y]||
     scene.state[SCENE_DASH_SIDE]!=renderer.scene.state[SCENE_DASH_SIDE])){
  hud_map_defer=0;scene_changed=1;
 }
 /* Keep the last clean map as a still backdrop for the frosted glass.
  * Tracking and routing continue. Refresh before unveiling the map. */
 int buried_sheet=!sheet_page||(dash_menu_docked()&&sheet_page!=P_SET_DISPLAY&&
  sheet_page!=P_SET_HUD&&sheet_page!=P_SET_COLOURS&&sheet_page!=P_SET_THEMES&&sheet_page!=P_SET_MAP);
 int buried=deck_view.only&&!deck_moving(now)&&!deck_view.wait_split&&
  !dash_motion.active&&!dash_expanded&&!freecam&&!rp_active&&!freecam_transition_active()&&
  buried_sheet&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()&&!queued&&
  !invalid&&renderer.theme==theme_resolved&&!camera_due;
 if(buried){scene_changed=live_map_due=0;render_background_dirty=0;}
 int showing_queued=queued&&!explore_preparing()&&ui_due;
 int resume_clean=renderer.explore_resume_dirty;
 if(showing_queued){
  explore_show_frame();
  renderer.scene=scene;renderer.moving=moving;
 }else if(!queued&&(invalid||resume_clean||(!hud_map_defer&&(!renderer.camera_pending||ui_due)&&
   (scene_changed||live_map_due||camera_due)))){
  render_background();
  renderer.explore_resume_dirty=0;
  renderer.scene=render_map_scene();renderer.moving=moving;
  renderer.preview_map_at=hud_now_ms()+FRAME_PREVIEW_MAP_MS;
  if(resume_clean)renderer.ui.next=hud_now_ms();
  if(camera_due)render_stats.rotations++;else render_stats.maps++;
 }else if(!queued&&!hud_map_defer&&!renderer.camera_pending&&(freecam||ts_active||(!moving&&!track_live&&!snap_settling)))render_background_dirty=0;
 if(map_due)renderer.map_at=frame_after(renderer.map_at,now,period);
 now=hud_now_ms();
 if(overlay_batch_step(now,route_changed||batch_interrupted||immediate_select))return;
 if((hud_input_dirty||immediate_select||((menu_pending||input_changed)&&overlay_stepping(now)))&&!frame_due(now,renderer.ui.next))renderer.ui.next=now;
 /* Hold presentation while pre-processing a camera sequence so all frames
  * play out together once ready; present prepared camera frames in order. */
 if(frame_due(now,renderer.ui.next)&&(!queued||showing_queued)){
  if(hud_input_dirty||overlay.batch_count||renderer.pending||renderer.model_pending||render_animation_active(now))render_present();
  if(showing_queued&&!freecam_transition_active()){
   explore_dispose();
   renderer.scene=render_map_scene();
   renderer.preview_map_at=hud_now_ms()+FRAME_PREVIEW_MAP_MS;
   frame_advance_ui(&renderer.ui,hud_now_ms(),renderer.ui_period);
  }else if(showing_queued||(overlay.batch_count&&overlay.follow)){
   /* Present each prepared frame in order. A late write lengthens the
    * animation instead of dropping frames or presenting several at once. */
   renderer.ui.next=renderer.present_at+FRAME_UI_MS;
   u32 done=hud_now_ms();if(frame_due(done,renderer.ui.next))renderer.ui.next=done;
  }else frame_advance_ui(&renderer.ui,hud_now_ms(),renderer.ui_period);
  if(overlay.follow){overlay.due=renderer.ui.next;overlay.follow=0;}
 }
 if(explore_preparing())explore_build_frame();
 else if(dash_motion.active)dash_prepare_background(hud_now_ms());
 else{
  u32 after=hud_now_ms();
  if(!overlay_batch_pending(after)&&!(renderer.camera_deferred&&!render_hud_animating_finite(after)))
   overlay_prepare_one(after);
 }
}
static u32 render_runtime_deadline(u32 now){
 if(route_status==R_CALC&&route_throttled)return renderer.ui.next;
 if(explore_preparing()||(overlay.batch_count&&overlay.built<overlay.batch_count)||
    overlay_batch_pending(now)||overlay_has_work(now)||
    (!overlay.batch_count&&renderer.camera_deferred&&!render_hud_animating_finite(now)))return now;
 if(overlay.batch_count)return overlay.due;
 if(explore.frames)return renderer.ui.next;
 u32 next=!renderer.camera_pending&&!freecam_transition_active()?renderer.map_at:now+FRAME_MODEL_MS;
 if(renderer.pending||renderer.model_pending||render_animation_active(now))next=frame_earlier(next,renderer.ui.next);
 return next;
}
static int render_parse_kb_field(const char*buf,const char*key,u32*out){
 if(!buf||!key||!out)return 0;
 unsigned klen=slen(key);if(!klen)return 0;
 const char*p=buf;
 while(*p){
  const char*line=p;
  while(*p&&*p!='\n')p++;
  if((unsigned)(p-line)>=klen&&starts(line,key)){
   const char*v=line+klen;
   while(v<p&&(*v==' '||*v=='\t'))v++;
   if(v<p&&*v>='0'&&*v<='9'){
    u32 n=0;
    while(v<p&&*v>='0'&&*v<='9'){
     u32 d=(u32)(*v-'0');
     if(n>(0xffffffffu-d)/10u){n=0xffffffffu;break;}
     n=n*10u+d;v++;
    }
    *out=n;return 1;
   }
  }
  if(*p=='\n')p++;
 }
 return 0;
}
static int render_read_kb_file(const char*path,const char*key,u32*out){
 long fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;
 char tmp[1536];long n=s_read((int)fd,tmp,sizeof(tmp)-1u);s_close((int)fd);
 if(n<=0)return 0;
 tmp[n]=0;
 return render_parse_kb_field(tmp,key,out);
}
static void render_profile_service(u32 now){
 if(!pref.debug){memzero(&render_stats,sizeof(render_stats));return;}
 if(!render_stats.at){render_stats.at=now;return;}
 if(now-render_stats.at<5000u)return;
 char b[448]="FRAME 5S HUD=";append_int(b,sizeof(b),(int)render_stats.presents);
 appendstr(b,sizeof(b)," MAP=");append_int(b,sizeof(b),(int)render_stats.maps);
 appendstr(b,sizeof(b)," CAMERA=");append_int(b,sizeof(b),(int)render_stats.rotations);
 appendstr(b,sizeof(b)," LATE=");append_int(b,sizeof(b),(int)render_stats.late);
 appendstr(b,sizeof(b)," MAXLATE_MS=");append_int(b,sizeof(b),(int)render_stats.max_late);
 appendstr(b,sizeof(b)," MAXHUD_MS=");append_int(b,sizeof(b),(int)render_stats.max_present_ms);
 appendstr(b,sizeof(b)," MAXBG_WALL_MS=");append_int(b,sizeof(b),(int)render_stats.max_map_ms);
 appendstr(b,sizeof(b)," ROUTE_MS=");append_int(b,sizeof(b),(int)render_stats.route_ms);
 appendstr(b,sizeof(b)," FB_PARTIAL=");append_int(b,sizeof(b),(int)render_stats.fb_partial);
 appendstr(b,sizeof(b)," FB_BYTES=");append_int(b,sizeof(b),(int)render_stats.fb_bytes);
 appendstr(b,sizeof(b)," MAXCOPY_MS=");append_int(b,sizeof(b),(int)render_stats.max_copy_ms);
 appendstr(b,sizeof(b)," MAXFLUSH_MS=");append_int(b,sizeof(b),(int)render_stats.max_flush_ms);
 appendstr(b,sizeof(b)," EXPLORE_PREP_MS=");append_int(b,sizeof(b),(int)render_stats.explore_prep_ms);
 appendstr(b,sizeof(b)," DASH_READY=");append_int(b,sizeof(b),(int)render_stats.dash_prepared);
 appendstr(b,sizeof(b)," OVERLAY_READY=");append_int(b,sizeof(b),(int)render_stats.overlay_frames);
 appendstr(b,sizeof(b)," OVERLAY_PREP_MS=");append_int(b,sizeof(b),(int)render_stats.overlay_prep_ms);
 appendstr(b,sizeof(b)," OVERLAY_ABORT=");append_int(b,sizeof(b),(int)render_stats.overlay_aborts);
 u32 rss_kb=0,free_kb=0;
 if(render_read_kb_file("/proc/self/status","VmRSS:",&rss_kb)){appendstr(b,sizeof(b)," RSS_KB=");append_int(b,sizeof(b),(int)rss_kb);}
 if(render_read_kb_file("/proc/meminfo","MemFree:",&free_kb)){appendstr(b,sizeof(b)," FREE_KB=");append_int(b,sizeof(b),(int)free_kb);}
 debug_log(STATE_LOG,b);memzero(&render_stats,sizeof(render_stats));render_stats.at=now;
}
