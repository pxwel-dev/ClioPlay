/* Pre-processed camera + overlay frames for Explore / Trips Preview.
 * Every frame is rendered with its rotated/framed map AND frosted-glass HUD
 * before playback starts; the clean final map is preserved in *render_work
 * and installed into *explore.home when playback finishes. */
#define EXPLORE_FRAME_COUNT ((FREECAM_ORIENT_ANIM_MS+FRAME_UI_MS-1u)/FRAME_UI_MS)

struct ExploreView {
 struct FreecamPose pose;
 s32 track_lat,track_lon,track_lat4,track_lon4,track_sync_lat,track_sync_lon,snap_dlat4,snap_dlon4;
 int track_valid,track_q4_valid,track_course,display_course,display_course_valid;
 int card_x,card_y,card_w,card_h;
};
static struct {
 u16 (*frames)[FB_PIX],(*home)[FB_PIX];
 struct FreecamPose pose[EXPLORE_FRAME_COUNT];
 u8 rows[EXPLORE_FRAME_COUNT][H];
 u32 frame_at[EXPLORE_FRAME_COUNT];
 u32 suggestion[EXPLORE_FRAME_COUNT],parking[EXPLORE_FRAME_COUNT],stop[EXPLORE_FRAME_COUNT],favourite[EXPLORE_FRAME_COUNT];
 struct SavedPlace place[EXPLORE_FRAME_COUNT];
 struct HudBox clock[EXPLORE_FRAME_COUNT];
 struct DashFootprint glass[EXPLORE_FRAME_COUNT];
#ifdef HOST_TEST
 struct HudBox shown_clock[EXPLORE_FRAME_COUNT],road[EXPLORE_FRAME_COUNT];
#endif
 struct RenderMapScene scene;
 struct ExploreView view;
 u32 attempted_serial,at,hud_at,input_serial,qr;
 unsigned built,shown,start_ms,count;
 int heading,presenting,home_ready,page,modal,camera,ts;
} explore;
/* Only set during a background draw. A cooperative HUD yield temporarily
 * restores this real camera so synthetic poses never leak into the UI. */
static const struct ExploreView *explore_live;

static struct ExploreView explore_view(void){
 return (struct ExploreView){
  freecam_current_pose(),track_lat,track_lon,track_lat4,track_lon4,track_sync_lat,track_sync_lon,
  visual_snap.dlat4,visual_snap.dlon4,
  track_valid,track_q4_valid,track_course,display_course,display_course_valid,
  nav_card_x,nav_card_y,nav_card_w,nav_card_h
 };
}
static void explore_set_view(struct ExploreView v){
 freecam_set_pose(v.pose);
 track_lat=v.track_lat;track_lon=v.track_lon;track_lat4=v.track_lat4;track_lon4=v.track_lon4;
 track_sync_lat=v.track_sync_lat;track_sync_lon=v.track_sync_lon;
 visual_snap.dlat4=v.snap_dlat4;visual_snap.dlon4=v.snap_dlon4;
 track_valid=v.track_valid;track_q4_valid=v.track_q4_valid;track_course=v.track_course;
 display_course=v.display_course;display_course_valid=v.display_course_valid;
 nav_card_x=v.card_x;nav_card_y=v.card_y;nav_card_w=v.card_w;nav_card_h=v.card_h;
}
static int explore_preparing(void){return explore.frames&&explore.built<explore.count;}
static void explore_dispose(void){
 if(!explore.frames)return;
 if(explore.home_ready&&explore.shown==explore.count){
  render_copy(*explore.home,*render_work);
 }else if(explore.shown){
  render_background_dirty=1;
 }
 render_front=explore.home;
 hud_glass_background_changed();
 s_munmap(explore.frames,EXPLORE_FRAME_COUNT*sizeof(*explore.frames));
 explore.frames=0;explore.presenting=0;explore.home_ready=0;explore.start_ms=0;explore.count=0;freecam_buffered=0;
}
static int explore_sync(u32 now,int calculating,const struct RenderMapScene*scene,u32 start_ms){
 if(explore.frames){
  int ui_changed=explore.input_serial!=overlay_input_serial||explore.page!=sheet_page||
   explore.modal!=modal||explore.camera!=camera_visible||explore.qr!=qr_pill_serial||explore.ts!=ts_active;
  if(explore.attempted_serial!=freecam_anim_serial||!freecam_transition_active())explore_dispose();
  else if(calculating||renderer.theme!=theme_resolved||ui_changed||!render_explore_same_scene(&explore.scene,scene)){
   /* A pan, zoom, input, camera alert, route or theme change must take effect
    * on the live map. Continue the rotation from the point already shown. */
   u32 done_ms=explore.start_ms+explore.shown*FRAME_UI_MS;
   if(done_ms>FREECAM_ORIENT_ANIM_MS)done_ms=FREECAM_ORIENT_ANIM_MS;
   freecam_anim_at=now-done_ms;
   explore_dispose();
  }else return 1;
 }
 if(!freecam_transition_active()||explore.attempted_serial==freecam_anim_serial)return 0;
 /* Trips and the return to driving sample the same camera and HUD clock.
  * Reduced motion needs no frame queue. */
 if(pref.dash_motion==2)return 0;
 explore.attempted_serial=freecam_anim_serial;
 if(calculating||!renderer.valid||renderer.theme!=theme_resolved||boot_fade.image)return 0;
 if(start_ms>=FREECAM_ORIENT_ANIM_MS)return 0;
 u32 duration=pref.dash_motion==1?FREECAM_ORIENT_ANIM_MS/2:FREECAM_ORIENT_ANIM_MS;
 if(start_ms>=duration)return 0;
 u32 rem=duration-start_ms;
 unsigned count=(rem+FRAME_UI_MS-1u)/FRAME_UI_MS;
 if(count<1u)count=1u;
 if(count>EXPLORE_FRAME_COUNT)count=EXPLORE_FRAME_COUNT;
 explore.frames=s_mmap2(0,EXPLORE_FRAME_COUNT*sizeof(*explore.frames),
                       PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 if(!explore.frames)return 0;
 /* Prepare HUD / Trips Preview / menu / popup tweens at the settled HUD clock before sampling frames. */
 u32 hud_at=frame_due(menu_presented_at,now)?menu_presented_at:now;
 render_prepare(hud_at);popup_prepare(hud_at);
 explore.home=render_front;explore.scene=*scene;explore.view=explore_view();explore.heading=map_course();
 explore.built=explore.shown=0;explore.start_ms=start_ms;explore.count=count;
 explore.at=now;explore.hud_at=hud_at;explore.presenting=0;explore.home_ready=0;
 explore.input_serial=overlay_input_serial;explore.page=sheet_page;explore.modal=modal;
 explore.camera=camera_visible;explore.qr=qr_pill_serial;explore.ts=ts_active;
 freecam_buffered=1;renderer.camera_pending=0;
 if(gps.fix){
  explore.view.track_lat=car_lat();explore.view.track_lon=car_lon();explore.view.track_valid=1;
  explore.view.track_lat4=car_lat4();explore.view.track_lon4=car_lon4();
  explore.view.track_sync_lat=explore.view.track_lat;explore.view.track_sync_lon=explore.view.track_lon;
  explore.view.track_q4_valid=1;
  explore.view.track_course=shown_course();
 }
 return 1;
}
static void explore_build_frame(void){
 unsigned i=explore.built;
 struct ExploreView live=explore_view();
 explore_live=&live;
 explore_set_view(explore.view);
 u32 pose_ms=explore.start_ms+(i+1u)*FRAME_UI_MS;
 if(pose_ms>FREECAM_ORIENT_ANIM_MS)pose_ms=FREECAM_ORIENT_ANIM_MS;
 explore.pose[i]=freecam_sample_pose(pose_ms,explore.heading);
 freecam_set_pose(explore.pose[i]);
 renderer.building=1;visual_snap_frozen=1;render_fb=&explore.frames[i];
 draw_map_at_zoom(explore.scene.zoom);
 visual_snap_frozen=0;renderer.building=0;
 /* Blend the outgoing UI against the clean map at this exact pose.
  * The last unpainted map also becomes the new driving background. */
 if(i==explore.count-1u||dash_change.active)render_copy(*render_work,explore.frames[i]);
 if(i==explore.count-1u)explore.home_ready=1;
 u32 sample=explore.hud_at+(i+1u)*FRAME_UI_MS;
 explore.frame_at[i]=sample;
 memzero(explore.rows[i],sizeof(explore.rows[i]));
 int x=clip_x,y=clip_y,right=clip_right,bottom=clip_bottom,ink=hud_ink_alpha;
 u32 suggestion=hud_suggestion_invited,parking=hud_parking_invited,stop=hud_stop_invited,favourite=hud_favourite_invited;
 struct SavedPlace place=hud_suggestion_place;
 clip_x=clip_y=0;clip_right=W;clip_bottom=H;hud_ink_alpha=16;
 hud_glass_background_changed();
 struct HudBox clock=dash_clock_footprint;
#ifdef HOST_TEST
 struct HudBox shown=dash_presented_clock,road=dash_presented_road;
#endif
 render_paint_overlay(sample,explore.rows[i]);dash_record_glass(&explore.glass[i]);
 if(dash_change.active){
  u16 (*front)[FB_PIX]=render_front;
  int action=ni_action_drawn;
  render_front=render_work;
  dash_change_paint(sample,explore.rows[i]);
  dash_change.active=1;render_front=front;ni_action_drawn=action;
 }
 explore.clock[i]=dash_clock_footprint;dash_clock_footprint=clock;
#ifdef HOST_TEST
 explore.shown_clock[i]=dash_presented_clock;explore.road[i]=dash_presented_road;
 dash_presented_clock=shown;dash_presented_road=road;
#endif
 explore.suggestion[i]=hud_suggestion_invited;
 explore.parking[i]=hud_parking_invited;explore.stop[i]=hud_stop_invited;explore.favourite[i]=hud_favourite_invited;
 explore.place[i]=hud_suggestion_place;
 hud_suggestion_invited=suggestion;
 hud_parking_invited=parking;hud_stop_invited=stop;hud_favourite_invited=favourite;hud_suggestion_place=place;
 clip_x=x;clip_y=y;clip_right=right;clip_bottom=bottom;hud_ink_alpha=ink;
 render_fb=&display_fb;
 hud_glass_background_changed();
 explore_set_view(live);explore_live=0;
 if(++explore.built==explore.count){
  u32 done=hud_now_ms(),elapsed=done-explore.at;
  if(elapsed>render_stats.explore_prep_ms)render_stats.explore_prep_ms=elapsed;
  renderer.ui.next=done;
 }
}
static void explore_show_frame(void){
 unsigned i=explore.shown++;
 freecam_set_pose(explore.pose[i]);dash_clock_footprint=explore.clock[i];
 dash_presented_glass=explore.glass[i];
#ifdef HOST_TEST
 dash_presented_clock=explore.shown_clock[i];dash_presented_road=explore.road[i];
#endif
 render_front=&explore.frames[i];
 explore.presenting=(int)(i+1u);
 renderer.pending=1;
 render_stats.rotations++;
}
