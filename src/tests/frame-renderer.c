/* Real compositor with a controlled clock: cadence, isolation and concurrency. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static void setup(int status,u32 now){
 hud_capture_clock=1;hud_capture_ms=now;screen=SCR_MAP;modal=MOD_NONE;pref.debug=0;pref.language=0;
 mapok=0;gps.fix=0;gps.mph10=0;track_valid=1;gps.hour=12;gps.min=35;car.tempok=0;
 track_lat=track_lon=gps.lat=gps.lon=0;track_course=display_course=70;display_course_valid=1;
 visual_snap_reset();
 trip.active=0;route_status=hud_observed_route=status;route_n=0;freecam=freecam_preview_framed=0;map_tilt_q8=256;freecam_anim_mode=FC_ANIM_NONE;
 bt_control_mode=0;hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();render_runtime_reset(now);apply_palette(1);
}
static void at(u32 now,int model){hud_capture_ms=now;render_runtime_step(now,model);}
/* Drive a Phase 1 HUD overlay batch to completion while verifying that no map
 * camera frames or background redraws preempt the HUD animation. */
static u32 run_hud_phase(u32 start,int model,int with_rp_service,s32 lock_lat,s32 lock_lon){
 u32 maps_before=render_stats.maps,rots_before=render_stats.rotations;
 u32 ov_before=render_stats.overlay_frames;
 u32 t=start;
 if(with_rp_service){hud_capture_ms=t;rp_service(t);assert(cam_lat==lock_lat&&cam_lon==lock_lon);}
 at(t,model);
 unsigned count=overlay.batch_count;
 assert(count>0&&overlay.built==1&&!explore.frames&&render_stats.rotations==rots_before&&render_stats.maps==maps_before);
 for(unsigned i=1;i<count;i++){
  t+=10u;
  if(with_rp_service){
   track_lat+=6;track_lon-=4;track_lat4=track_lat*16;track_lon4=track_lon*16;track_q4_valid=1;
   track_sync_lat=track_lat;track_sync_lon=track_lon;visual_snap.dlat4+=2;
   hud_capture_ms=t;rp_service(t);assert(cam_lat==lock_lat&&cam_lon==lock_lon);
  }
  at(t,model);
  assert(overlay.built==i+1&&overlay.shown==0&&!explore.frames&&render_stats.rotations==rots_before&&render_stats.maps==maps_before);
 }
 for(unsigned i=0;i<count;i++){
  t=overlay.due;
  if(with_rp_service){hud_capture_ms=t;rp_service(t);assert(cam_lat==lock_lat&&cam_lon==lock_lon);}
  at(t,model);
  assert(render_stats.overlay_frames==ov_before+i+1&&!explore.frames&&render_stats.rotations==rots_before&&render_stats.maps==maps_before);
 }
 assert(!overlay.batch_count);
 return t;
}
enum {COMPOSITE_FRAMES=36};
static u16 full_frames[COMPOSITE_FRAMES][FB_PIX];
static u16 written_frame[FB_PIX];

static void assert_device_frame(void){
 FILE*f=fopen(FB_PATH,"rb");assert(f);
 assert(fread(written_frame,sizeof(written_frame),1,f)==1);
 assert(fclose(f)==0);
 assert(!memcmp(written_frame,display_fb,sizeof(written_frame)));
}

static void composite_sequence(int full_only){
 setup(R_IDLE,100000);
 car.volume[0]=0;
 btui.connected=btui.playing=1;btui.pos=20;btui.dur=170;
 copystr(btui.title,sizeof(btui.title),"First song");
 copystr(btui.artist,sizeof(btui.artist),"Test artist");
 set_band("CD");
 renderer.valid=renderer.pending=1;renderer.theme=theme_resolved;
 for(int i=0;i<COMPOSITE_FRAMES;i++){
  hud_capture_ms=100000u+(u32)i*FRAME_UI_MS;
  switch(i){
   case 0:
   case 25:
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)
     (*render_front)[y*W+x]=rgb((x+y+i)%256,(x+2*y)%256,(x^y)%256);
    hud_glass_background_changed();renderer.pending=1;
    break;
   case 2:bt_control_mode=1;break;
   case 6:copystr(btui.title,sizeof(btui.title),"Second song");break;
   case 9:key_handle(K_MENU);break;
   case 14:menu_open(P_PHONE,0,hud_capture_ms);screen=menu_screen(sheet_page);break;
   case 18:modal=MOD_ROUTE_POINT;modal_choice=0;break;
   case 22:modal_choice=1;break;
   case 23:modal=MOD_NONE;break;
   case 28:key_handle(K_MAP);break;
   case 32:set_volume(14);break;
  }
  renderer.page=screen;
  if(full_only)renderer.pending=1;
  render_present();
  assert_device_frame();
  if(full_only)memcpy(full_frames[i],display_fb,sizeof(display_fb));
  else if(memcmp(full_frames[i],display_fb,sizeof(display_fb))){
   int n=0;
   for(int pix=0;pix<FB_PIX;pix++)if(full_frames[i][pix]!=display_fb[pix]&&++n==1)
    fprintf(stderr,"Composite differs at %d,%d on frame %d: %04x != %04x\n",pix%W,pix/W,i,full_frames[i][pix],display_fb[pix]);
   fprintf(stderr,"%d differences on frame %d\n",n,i);
   abort();
  }
 }
 if(full_only)assert(render_stats.fb_partial==0&&render_stats.fb_bytes==COMPOSITE_FRAMES*sizeof(fb));
 else{
  assert(frame_fb_verified&&!frame_fb_legacy&&render_stats.fb_partial>0);
  assert(render_stats.fb_bytes<COMPOSITE_FRAMES*sizeof(fb));
 }
}

static void framebuffer_checks(void){
 composite_sequence(1);
 composite_sequence(0);
 /* A failed write retries the whole frame through the legacy path. */
 assert(s_close(frame_fb_fd)==0);
 frame_fb_fd=(int)s_open(FB_PATH,O_RDONLY_,0);assert(frame_fb_fd>=0);
 hud_capture_ms+=FRAME_UI_MS;render_present();
 assert(frame_fb_legacy&&frame_fb_fd<0);
 assert_device_frame();
}
static int fb_test_scan_page,fb_test_flips,fb_test_reject_flip;
static u16 fb_test_scanned_pixel;
static long fake_pan_device(int fd,u32 request,long arg){
 if(request==FB_GET_MODE){
  *(struct FrameFbMode*)arg=(struct FrameFbMode){.width=W,.height=H,.virtual_width=W,.virtual_height=H*2,.bits=16};
  return 0;
 }
 if(request==FB_GET_FIXED){
  *(struct FrameFbFixed*)arg=(struct FrameFbFixed){.stride=W*2,.length=2*sizeof(fb),.ypan=1};
  return 0;
 }
 assert(request==FB_PAN);
 const struct FrameFbMode*m=(const struct FrameFbMode*)arg;
 int page=(int)m->y_offset/H;
 assert((page==0||page==1)&&page!=fb_test_scan_page&&m->activate==FB_ACTIVATE_VBLANK);
 u16 old;
 assert(pread(fd,&old,sizeof(old),(off_t)fb_test_scan_page*sizeof(fb))==sizeof(old));
 assert(old==fb_test_scanned_pixel);
 assert(pread(fd,written_frame,sizeof(written_frame),(off_t)page*sizeof(fb))==sizeof(written_frame));
 assert(!memcmp(written_frame,display_fb,sizeof(written_frame)));
 if(fb_test_reject_flip)return -1;
 fb_test_scanned_pixel=written_frame[0];
 fb_test_scan_page=page;
 fb_test_flips++;
 return 0;
}
static void camera_page_checks(void){
 u8 rows[H]={0};
 frame_fb_legacy=0;
 frame_fb_pan_support=0;
 frame_fb_test_ioctl=fake_pan_device;
 const u16 old=rgb(0,12,0),next=rgb(225,84,42),last=rgb(40,104,225);
 for(int i=0;i<FB_PIX;i++)display_fb[i]=old;
 assert(frame_fb_present(1,rows,0));
 fb_test_scanned_pixel=old;
 for(int i=0;i<FB_PIX;i++)display_fb[i]=next;
 assert(frame_fb_present(1,rows,1)&&frame_fb_page==1&&fb_test_flips==1);
 for(int i=0;i<FB_PIX;i++)display_fb[i]=last;
 assert(frame_fb_present(1,rows,0)&&frame_fb_page==0&&fb_test_flips==2);
 assert_device_frame();
 for(int i=0;i<FB_PIX;i++)display_fb[i]=old;
 fb_test_reject_flip=1;
 assert(frame_fb_present(1,rows,1)&&frame_fb_page==0&&fb_test_flips==2&&frame_fb_pan_support<0);
 assert_device_frame();
 frame_fb_test_ioctl=0;
}
static void prepared_overlay_checks(void){
 for(int family=0;family<3;family++){
  u32 start=120000u+3000u*(u32)family;
  setup(R_IDLE,start);gps.fix=1;
  for(u32 t=start;t<start+650u;t++)at(t,t%100u==0);
  u32 input=start+700u;
  hud_capture_ms=input;
  if(family==0){set_band("FM");car.volume[0]=0;set_volume(17);}
  if(family==1)key_handle(K_MENU);
  if(family==2)modal=MOD_ROUTE_POINT;
  u32 shown=render_stats.presents,buffered=render_stats.overlay_frames;
  at(input,1);
  unsigned count=overlay.batch_count;
  assert(count==7&&overlay.built==1&&render_stats.presents==shown);
  for(unsigned i=1;i<count;i++){
   at(input+i*100u,1);
   assert(overlay.built==i+1&&overlay.shown==0&&render_stats.presents==shown);
  }
  /* Preparation has run past the wall-clock end. Play every sample in
   * order, even when a screen update wakes several frame intervals late. */
  for(unsigned i=0;i<count;i++){
   const struct OverlayFrame*f=&overlay.frames[i];
   assert(f->at==input+((i+1u)*FRAME_UI_MS>320u?320u:(i+1u)*FRAME_UI_MS));
   memcpy(full_frames[0],f->pixels,sizeof(display_fb));
   u32 due=overlay.due;
   at(due+(i==1?180u:0u),1);
   assert(render_stats.overlay_frames==buffered+i+1&&render_stats.presents==shown+i+1);
   assert(!memcmp(full_frames[0],display_fb,sizeof(display_fb)));
   assert_device_frame();
   if(i+1<count){
    assert(overlay.batch_count==count&&overlay.due==renderer.present_at+50u);
    at(overlay.due-1u,0);
    assert(render_stats.overlay_frames==buffered+i+1&&render_stats.presents==shown+i+1);
   }
  }
  assert(!overlay.batch_count&&menu_presented_at==input+320u);
 }
 /* The Bluetooth position poll and clock update must not cancel or
  * advance a menu transition which is already being prepared or played. */
 setup(R_IDLE,140000);gps.fix=1;set_band("CD");
 btui.connected=btui.playing=1;btui.dur=120;btui.pos=15;
 copystr(btui.title,sizeof(btui.title),"Playing");
 for(u32 t=140000;t<140650;t++)at(t,t%100u==0);
 hud_capture_ms=140700;key_handle(K_MENU);at(140700,1);
 unsigned frames=overlay.batch_count;
 u32 prepared_before=render_stats.overlay_frames;
 assert(frames==7&&overlay.built==1);
 for(unsigned i=1;i<frames;i++){
  if(i==2)btui.pos++;
  at(140700+i*100u,1);
  assert(overlay.batch_count==frames&&overlay.built==i+1);
 }
 for(unsigned i=0;i<frames;i++){
  if(i==1)gps.min++;
  u32 due=overlay.due;
  memcpy(full_frames[0],overlay.frames[i].pixels,sizeof(display_fb));
  at(due,1);
  assert(render_stats.overlay_frames==prepared_before+i+1);
  assert(menu_presented_at==140700u+((i+1u)*FRAME_UI_MS>320u?320u:(i+1u)*FRAME_UI_MS));
  assert(!memcmp(full_frames[0],display_fb,sizeof(display_fb)));
 }
 assert(!overlay.batch_count);
 at(renderer.ui.next,0);
 assert(hud_playback.raw_pos==16&&hud_tween[HC_CLOCK].target.title[4]=='6'&&!render_stats.overlay_aborts);

 /* An actual camera alert is composed immediately, even mid-preparation. */
 hud_capture_ms=141700;key_handle(K_MAP);at(141700,1);
 assert(overlay.batch_count&&overlay.built==1);
 camera_visible=1;camera_distance=220;
 at(141701,1);
 assert(!overlay.batch_count&&render_stats.overlay_aborts==1&&hud_tween[HC_ROAD].target.kind==1);
 camera_clear();

 setup(R_IDLE,132000);gps.fix=1;
 for(u32 t=132000;t<132650;t++)at(t,t%100u==0);
 hud_capture_ms=132700;key_handle(K_MENU);at(132700,1);
 assert(overlay.batch_count&&overlay.built==1);
 u32 shown=render_stats.overlay_frames;
 hud_capture_ms=132725;key_handle(K_DOWN);at(132725,1);
 assert(!overlay.batch_count&&render_stats.overlay_frames==shown&&sheet_focus==1);
 at(132726,0);assert(overlay.batch_count);
 route_status=R_CALC;at(132727,0);
 assert(!overlay.frames&&renderer.ui_period==FRAME_CALC_MAP_MS&&render_stats.overlay_frames==shown);

 /* Moving-car Trips Preview & new v4.0 animations must pre-process and play
  * out smoothly once ready without being aborted by 10 Hz moving telemetry. */
 {
  u32 mv=150000u;
  setup(R_IDLE,mv);gps.fix=1;gps.mph10=400;
  for(u32 t=mv;t<mv+200u;t+=50u)at(t,t%100u==0);
  /* Enter Trips Preview hub while moving + mutating car/visual_snap mid-prep.
   * HUD entry (dock + pill + driving pill fade-out) runs FIRST over the static
   * map; only after the HUD settles does the 10-frame camera rotation prepare
   * and play. Calling rp_service() every tick must NOT disturb cam_lat/cam_lon
   * during either phase; once both finish, rp_service() tracks the car cleanly. */
  hud_capture_ms=mv+250u;key_handle(K_MAP);
  assert(rp_active&&freecam&&freecam_transition_active());
  s32 entry_cam_lat=cam_lat,entry_cam_lon=cam_lon;
  u32 map_before=render_stats.maps;
  u32 hud_done=run_hud_phase(mv+251u,1,1,entry_cam_lat,entry_cam_lon);
  assert(renderer.camera_deferred&&render_runtime_deadline(hud_done)==hud_done);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   u32 t=hud_done+1u+i*30u;
   track_lat=(s32)(i+1)*12;track_lon=-(s32)(i+1)*8;
   track_lat4=track_lat*16;track_lon4=track_lon*16;track_q4_valid=1;
   track_sync_lat=track_lat;track_sync_lon=track_lon;
   visual_snap.dlat4=(int)(i+1)*3;visual_snap.dlon4=-(int)(i+1)*2;
   hud_capture_ms=t;rp_service(t);
   assert(cam_lat==entry_cam_lat&&cam_lon==entry_cam_lon);
   at(t,1);
   assert(explore.built==i+1&&explore.shown==0);
  }
  assert(!explore_preparing());
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   u32 t=renderer.ui.next;
   hud_capture_ms=t;rp_service(t);
   assert(cam_lat==entry_cam_lat&&cam_lon==entry_cam_lon);
   at(t,1);
   assert(render_stats.rotations==i+1);
  }
  assert(!explore.frames&&!freecam_transition_active()&&render_stats.maps==map_before);
  /* Immediately after entry finishes, rp_service() follows the moving car cleanly. */
  u32 flw=renderer.ui.next+50u;
  hud_capture_ms=flw;rp_service(flw);
  assert(cam_lat==q4_to_unit_round(display_car_lat4())&&cam_lon==lon_delta(q4_to_unit_round(display_car_lon4())));
  at(flw,1);assert(render_stats.maps==map_before+1);
  /* Opening a drawer inside Trips Preview while moving pre-processes in overlay.batch
   * while rp_service() pauses car-follow so the drawer animation is never aborted. */
  u32 dr=flw+50u;
  hud_capture_ms=dr;overlay_input_serial++;
  rp_set_drawer_kind(RP_DRAWER_MORE,1,dr);
  s32 dr_cam_lat=cam_lat,dr_cam_lon=cam_lon;
  u32 shown_dr=render_stats.presents,maps_dr=render_stats.maps;
  rp_service(dr);assert(cam_lat==dr_cam_lat&&cam_lon==dr_cam_lon);
  at(dr,1);
  unsigned dr_count=overlay.batch_count;
  assert(dr_count>=5&&overlay.built==1&&render_stats.presents==shown_dr);
  for(unsigned i=1;i<dr_count;i++){
   u32 t=dr+i*20u;
   track_lat+=10;track_lat4=track_lat*16;track_sync_lat=track_lat;
   visual_snap.dlat4+=4;
   hud_capture_ms=t;rp_service(t);
   assert(cam_lat==dr_cam_lat&&cam_lon==dr_cam_lon);
   at(t,1);
   assert(overlay.built==i+1&&overlay.shown==0&&render_stats.presents==shown_dr);
  }
  for(unsigned i=0;i<dr_count;i++){
   u32 t=overlay.due;
   hud_capture_ms=t;rp_service(t);
   assert(cam_lat==dr_cam_lat&&cam_lon==dr_cam_lon);
   at(t,1);
   assert(render_stats.presents==shown_dr+i+1);
  }
  assert(!overlay.batch_count&&render_stats.maps==maps_dr);
  /* Once drawer animation finishes, car-follow resumes immediately. */
  u32 post_dr=hud_capture_ms+50u;
  hud_capture_ms=post_dr;rp_service(post_dr);
  assert(cam_lat==q4_to_unit_round(display_car_lat4()));
  /* Shutdown Trip Summary entrance also pre-processes while moving. */
  rp_close();recenter_map();
  u32 ts_t=160000u;
  setup(R_IDLE,ts_t);gps.fix=1;gps.mph10=380;
  ts_live.started=1;ts_live.cur.dist_m=1200u;ts_live.cur.dur_s=120u;ts_live.cur.valid=1;
  at(ts_t,1);
  hud_capture_ms=ts_t+100u;
  assert(ts_open(TS_SHUTDOWN,ts_t+100u));
  u32 ts_shown=render_stats.presents;
  at(ts_t+100u,1);
  assert(overlay.batch_count==7&&overlay.built==1&&render_stats.presents==ts_shown);
  ts_close();
 }

 /* Transport feedback runs longer than a sheet transition. */
 setup(R_IDLE,135000);gps.fix=1;set_band("CD");
 btui.connected=btui.playing=bt_control_mode=1;btui.dur=120;btui.pos=15;
 copystr(btui.title,sizeof(btui.title),"Playing");
 for(u32 t=135000;t<135650;t++)at(t,t%100u==0);
 hud_pulse_at(&bt_transport_press,BT_TRANSPORT_NEXT,135700,BT_PRESS_MS);
 at(135700,1);
 assert(overlay.batch_count==9&&overlay.batch_count==OVERLAY_FRAME_COUNT&&overlay.batch_ms==BT_PRESS_MS);
}

static void hud_priority_before_map_checks(void){
 /* 1. Active Route Trips Preview (RP_MODE_ROUTE): HUD dock + pill + driving
  *    pill fade-out complete FIRST before the 10-frame route framing runs;
  *    exiting back to driving plays HUD exit + driving pill fade-in FIRST. */
 {
  u32 t=220000u;
  setup(R_READY,t);gps.fix=1;gps.mph10=0;auto_zoom_level=-1;
  gps.lat=track_lat=5498000;gps.lon=track_lon=-170000;
  memzero(&trip,sizeof(trip));trip.active=1;trip.count=1;trip.active_idx=0;
  trip.target[0]=(struct TripTarget){5498000,-158000,"Dest",0};
  route_head=0;route_n=3;
  route_lat[0]=5498000;route_lon[0]=-170000;route_seg_cost[0]=0;route_seg_m[0]=0;route_seg_arc[0]=ROUTE_NOARC;
  route_lat[1]=5498000;route_lon[1]=-164000;route_seg_cost[1]=900;route_seg_m[1]=2800;route_seg_arc[1]=ROUTE_NOARC;
  route_lat[2]=5498000;route_lon[2]=-158000;route_seg_cost[2]=900;route_seg_m[2]=2800;route_seg_arc[2]=ROUTE_NOARC;
  route_result_cost=1800;route_result_m=5600;
  for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  u32 enter_t=t+750u;hud_capture_ms=enter_t;
  key_handle(K_MAP);
  assert(rp_active&&rp_mode==RP_MODE_ROUTE&&freecam&&freecam_anim_mode==FC_ANIM_FRAME_ROUTE);
  u32 maps_before=render_stats.maps;
  u32 hud_done=run_hud_phase(enter_t+1u,1,0,0,0);
  assert(map_tilt_q8==256&&view_lat()==5498000&&view_lon()==-170000);
  assert(renderer.camera_deferred&&render_runtime_deadline(hud_done)==hud_done);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(hud_done+1u+i,0);assert(explore.built==i+1&&explore.shown==0);
  }
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(renderer.ui.next,0);assert(render_stats.rotations==i+1);
  }
  assert(!explore.frames&&!freecam_transition_active()&&map_tilt_q8==0&&render_stats.maps==maps_before);
  assert(view_lat()==cam_lat&&view_lon()==cam_lon);
  /* Exit back to driving: HUD exit + driving pill fade-in play FIRST. */
  u32 exit_t=renderer.ui.next+50u;hud_capture_ms=exit_t;
  key_handle(K_MAP);
  assert(!rp_active&&rp_exit.active&&!freecam&&freecam_anim_mode==FC_ANIM_FRAME_CAR);
  u32 exit_hud=run_hud_phase(exit_t+1u,1,0,0,0);
  assert(map_tilt_q8==0&&render_stats.rotations==EXPLORE_FRAME_COUNT);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(exit_hud+1u+i,0);assert(explore.built==i+1);
  }
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(renderer.ui.next,0);assert(render_stats.rotations==EXPLORE_FRAME_COUNT+i+1);
  }
  assert(!explore.frames&&!freecam_transition_active()&&map_tilt_q8==256&&view_course()==70);
  rp_close();clear_trip();
 }

 /* 2. Trips Preview drawers (open Recents -> glide Favourites -> scroll DOWN ->
  *    close BACK): every drawer/pill HUD animation plays FIRST before pin/car framing. */
 {
  u32 t=240000u;
  setup(R_IDLE,t);gps.fix=1;gps.mph10=0;auto_zoom_level=-1;
  gps.lat=track_lat=5498000;gps.lon=track_lon=-170000;
  nrecents=2;
  recents[0]=(struct SavedPlace){5499500,-165000,"Airport"};
  recents[1]=(struct SavedPlace){5496500,-174000,"Central"};
  nfaves=2;
  faves[0]=(struct SavedPlace){5501000,-162000,"Home"};
  faves[1]=(struct SavedPlace){5495000,-178000,"Work"};
  for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  hud_capture_ms=t+750u;key_handle(K_MAP);
  u32 p=run_hud_phase(t+751u,1,0,0,0);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(p+1u+i,0);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(renderer.ui.next,0);
  assert(!freecam_transition_active()&&rp_mode==RP_MODE_IDLE&&!rp_drawer_open);

  const int keys[4]={K_ENTER,K_RIGHT,K_DOWN,K_BACK};
  for(int step=0;step<4;step++){
   u32 kt=renderer.ui.next+50u;hud_capture_ms=kt;
   u32 rots_before=render_stats.rotations;
   key_handle(keys[step]);
   assert(freecam_anim_mode==FC_ANIM_FRAME_ROUTE);
   u32 h_done=run_hud_phase(kt+1u,1,0,0,0);
   assert(render_stats.rotations==rots_before&&!explore.frames&&renderer.camera_deferred);
   for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
    at(h_done+1u+i,0);assert(explore.built==i+1);
   }
   for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(renderer.ui.next,0);
   assert(!freecam_transition_active()&&render_stats.rotations==rots_before+EXPLORE_FRAME_COUNT);
  }
  assert(!rp_drawer_open&&!rp_pin_valid&&view_lat()==5498000&&view_lon()==-170000);
  rp_close();recenter_map();
 }

 /* 3. Cancelling during Phase 1 (MAP -> BACK, or open Recents -> BACK) avoids
  *    rendering a single map camera frame when the camera has not moved yet. */
 {
  u32 t=260000u;
  setup(R_IDLE,t);gps.fix=1;gps.mph10=0;auto_zoom_level=-1;
  gps.lat=track_lat=5498000;gps.lon=track_lon=-170000;
  for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  hud_capture_ms=t+750u;key_handle(K_MAP);
  assert(rp_active&&freecam_transition_active());
  at(t+751u,1);at(t+761u,1);
  assert(overlay.batch_count&&renderer.camera_deferred&&render_stats.rotations==0);
  hud_capture_ms=t+770u;key_handle(K_BACK);
  assert(!rp_active&&!freecam&&!freecam_transition_active()&&map_tilt_q8==256);
  at(t+770u,1);
  u32 done=run_hud_phase(t+771u,1,0,0,0);
  at(done+1u,0);
  assert(render_stats.rotations==0&&!explore.frames&&!freecam_transition_active());
  /* Same zero-map-frame cancel for opening Recents drawer then BACK during Phase 1. */
  nrecents=1;recents[0]=(struct SavedPlace){5499500,-165000,"Airport"};
  hud_capture_ms=done+100u;key_handle(K_MAP);
  u32 h=run_hud_phase(done+101u,1,0,0,0);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(h+1u+i,0);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(renderer.ui.next,0);
  u32 rots=render_stats.rotations;
  u32 open_t=renderer.ui.next+50u;hud_capture_ms=open_t;key_handle(K_ENTER);
  assert(rp_drawer_open&&freecam_transition_active());
  at(open_t+1u,1);assert(overlay.batch_count&&renderer.camera_deferred);
  hud_capture_ms=open_t+10u;key_handle(K_BACK);
  assert(!rp_drawer_open&&!freecam_transition_active());
  at(open_t+10u,1);
  u32 close_done=run_hud_phase(open_t+11u,1,0,0,0);
  at(close_done+1u,0);
  assert(render_stats.rotations==rots&&!explore.frames&&!freecam_transition_active());
  rp_close();recenter_map();
 }

 /* 4a. Pressing MENU while Phase 2 camera frames are preparing pauses explore
  *     with zero extra map draws, plays Settings FIRST, then resumes all 10 frames. */
 {
  u32 t=280000u;
  setup(R_IDLE,t);gps.fix=1;for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  hud_capture_ms=t+750u;key_handle(K_MAP);
  u32 h=run_hud_phase(t+751u,1,0,0,0);
  u32 maps_before=render_stats.maps;
  for(unsigned i=0;i<3;i++){at(h+1u+i,0);assert(explore.built==i+1&&explore.shown==0);}
  hud_capture_ms=h+10u;key_handle(K_MENU);
  assert(sheet_page==P_SETTINGS);
  u32 set_done=run_hud_phase(h+10u,1,0,0,0);
  assert(render_stats.maps==maps_before&&render_stats.rotations==0&&renderer.camera_deferred&&renderer.camera_deferred_elapsed==0);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(set_done+1u+i,0);assert(explore.built==i+1&&explore.count==EXPLORE_FRAME_COUNT);
  }
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(renderer.ui.next,0);
  assert(!explore.frames&&!freecam_transition_active()&&map_tilt_q8==0&&sheet_page==P_SETTINGS);
  menu_close(hud_capture_ms);rp_close();recenter_map();
 }

 /* 4b. Pressing MENU mid-playback (explore.shown==3) holds the exact displayed
  *     mid-rotation pose with 1 clean background, plays Settings FIRST, then
  *     builds and plays only the remaining 7 camera frames cleanly. */
 {
  u32 t=300000u;
  setup(R_IDLE,t);gps.fix=1;for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  hud_capture_ms=t+750u;key_handle(K_MAP);
  u32 h=run_hud_phase(t+751u,1,0,0,0);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(h+1u+i,0);
  for(unsigned i=0;i<3;i++)at(renderer.ui.next,0);
  assert(explore.shown==3&&render_stats.rotations==3);
  int mid_tilt=map_tilt_q8,mid_course=freecam_course;
  assert(mid_tilt>0&&mid_tilt<256);
  u32 maps_before=render_stats.maps;
  u32 mt=renderer.ui.next-20u;hud_capture_ms=mt;key_handle(K_MENU);
  at(mt,1);
  assert(!explore.frames&&renderer.camera_deferred&&renderer.camera_deferred_elapsed==150u);
  assert(render_stats.maps==maps_before+1&&map_tilt_q8==mid_tilt&&freecam_course==mid_course);
  assert(render_runtime_deadline(mt)==mt);
  u32 set_done=run_hud_phase(mt+1u,1,0,0,0);
  assert(map_tilt_q8==mid_tilt&&freecam_course==mid_course&&render_stats.rotations==3);
  assert(renderer.camera_deferred&&render_runtime_deadline(set_done)==set_done);
  for(unsigned i=0;i<7;i++){
   at(set_done+1u+i,0);assert(explore.built==i+1&&explore.count==7&&explore.start_ms==150u);
  }
  assert(!explore_preparing());
  for(unsigned i=0;i<7;i++){
   at(renderer.ui.next,0);assert(render_stats.rotations==3u+i+1u);
  }
  assert(!explore.frames&&!freecam_transition_active()&&map_tilt_q8==0&&freecam_course==0&&sheet_page==P_SETTINGS);
  menu_close(hud_capture_ms);rp_close();recenter_map();
 }

 /* 5. Pure focus move on Idle Hub dock during explore_preparing() (no tween,
  *    same map scene) presents the moved focus immediately in 1 frame, then resumes. */
 {
  u32 t=320000u;
  setup(R_IDLE,t);gps.fix=1;for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  hud_capture_ms=t+750u;key_handle(K_MAP);
  u32 h=run_hud_phase(t+751u,1,0,0,0);
  for(unsigned i=0;i<2;i++)at(h+1u+i,0);
  assert(explore_preparing()&&explore.built==2&&explore.shown==0);
  u32 pres_before=render_stats.presents,maps_before=render_stats.maps;
  hud_capture_ms=h+5u;key_handle(K_RIGHT);
  assert(rp_idle_focus==1);
  at(h+5u,0);
  assert(!explore.frames&&renderer.camera_deferred&&render_stats.presents==pres_before+1&&render_stats.maps==maps_before);
  assert(renderer.hud_rp_serial==rp_serial&&render_runtime_deadline(h+5u)==h+5u);
  at(h+6u,0);
  assert(explore_preparing()&&explore.built==1&&explore.count==EXPLORE_FRAME_COUNT);
  rp_close();recenter_map();
 }

 /* 6. Pressing MENU while driving at 40 mph on a map_due tick animates Settings
  *    FIRST with zero map redraws until the menu transition finishes. */
 {
  u32 t=340000u;
  setup(R_IDLE,t);gps.fix=1;gps.mph10=400;
  for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  u32 due=renderer.map_at;
  hud_capture_ms=due;key_handle(K_MENU);
  u32 maps_before=render_stats.maps;
  u32 set_done=run_hud_phase(due,1,0,0,0);
  assert(render_stats.maps==maps_before&&sheet_page==P_SETTINGS);
  /* Moving map resumes cleanly after Settings settles. */
  at(renderer.map_at,1);
  assert(render_stats.maps==maps_before+1);
  menu_close(hud_capture_ms);
 }

 /* 7. Continuous non-finite HUD states (playing BT progress bar, sustained
  *    overspeed warning) never block Phase 2 camera animations after HUD settles. */
 {
  u32 t=360000u;
  setup(R_IDLE,t);gps.fix=1;gps.mph10=900;roadctx.valid=1;roadctx.speed=30;roadctx.speed_flags=2;
  set_band("CD");btui.connected=btui.playing=bt_control_mode=1;btui.pos=20;btui.dur=180;
  copystr(btui.title,sizeof(btui.title),"Steady Track");
  for(u32 x=t;x<t+900u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count&&hud_speed_over);
  hud_capture_ms=t+950u;key_handle(K_MAP);
  u32 h=run_hud_phase(t+951u,1,0,0,0);
  assert(renderer.camera_deferred&&render_runtime_deadline(h)==h);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(h+1u+i,0);assert(explore.built==i+1);
  }
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(renderer.ui.next,0);
  assert(!explore.frames&&!freecam_transition_active()&&map_tilt_q8==0);
  rp_close();recenter_map();
 }

 /* 8. OOM fallback (overlay.alloc_failed=1): HUD still plays live at 20 FPS
  *    FIRST before the camera rotation starts. */
 {
  u32 t=380000u;
  setup(R_IDLE,t);gps.fix=1;for(u32 x=t;x<t+700u;x++)at(x,x%100u==0);
  assert(!overlay.batch_count);
  overlay.alloc_failed=1;
  u32 enter_t=t+750u;hud_capture_ms=enter_t;key_handle(K_MAP);
  u32 pres_before=render_stats.presents;
  for(u32 x=enter_t;x<enter_t+320u;x+=50u){
   at(x,1);
   assert(!explore.frames&&renderer.camera_deferred&&map_tilt_q8==256&&render_stats.rotations==0);
  }
  assert(render_stats.presents>pres_before);
  /* Present final settled HUD frame at +320 ms, then Phase 2 camera starts. */
  at(enter_t+350u,1);
  assert(menu_presented_at==enter_t+350u);
  at(enter_t+351u,0);
  assert(explore_preparing()&&explore.built==1);
  rp_close();recenter_map();
 }
}
static void memory_and_overlay_model_checks(void){
 /* Pure /proc kB parser handles Linux 2.6 /proc/self/status and /proc/meminfo. */
 const char*status_sample="Name:\tclio040\nState:\tR (running)\nVmPeak:\t   28416 kB\nVmSize:\t   26112 kB\nVmRSS:\t    7428 kB\nVmData:\t    6144 kB\n";
 const char*meminfo_sample="MemTotal:        61440 kB\nMemFree:         24812 kB\nBuffers:          1024 kB\n";
 u32 rss=0,memfree=0,missing=99;
 assert(render_parse_kb_field(status_sample,"VmRSS:",&rss)&&rss==7428u);
 assert(render_parse_kb_field(meminfo_sample,"MemFree:",&memfree)&&memfree==24812u);
 assert(!render_parse_kb_field(status_sample,"MemFree:",&missing)&&missing==99u);
 assert(!render_parse_kb_field("VmRSS:\tabc kB\n","VmRSS:",&missing)&&missing==99u);
 assert(!render_parse_kb_field("","VmRSS:",&missing));

 /* Regression guard: overlay_model() must change when key UI/HUD/sheet fields mutate. */
 setup(R_READY,200000);gps.fix=1;trip.active=trip.count=1;
 nav_man_type=MAN_RIGHT;nav_man_idx=2;nav_man_m=200;nav_next_type=MAN_LEFT;nav_next_m=80;
 hud_prepare(5,200000,1);hud_driver_prepare(200000);
 u32 base=overlay_model();
 nav_next_type=MAN_UTURN;hud_driver_prepare(200000);
 assert(overlay_model()!=base);
 nav_next_type=MAN_LEFT;hud_driver_prepare(200000);
 menu_open(P_CONFIRM,0,200000);confirm_kind=2;u32 m0=overlay_model();
 confirm_kind=4;assert(overlay_model()!=m0);
 menu_open(P_NEARBY_LIST,0,200000);nearby_count=1;nearby_pois[0].dist_m=120;copystr(nearby_pois[0].name,sizeof(nearby_pois[0].name),"Shell");
 u32 n0=overlay_model();
 nearby_pois[0].dist_m=340;assert(overlay_model()!=n0);
 copystr(nearby_pois[0].name,sizeof(nearby_pois[0].name),"Esso");assert(overlay_model()!=n0);
 nearby_count=0;menu_close(200000);nav_next_type=MAN_NONE;
}

/* Exhaust the per-channel integer curve, then exercise the real framebuffer
 * writer, its readback comparison, neutral transition and legacy write. */
static void lcd_contrast_checks(void){
 for(int k=0;k<=DISPLAY_CONTRAST_MAX;k++){
  for(unsigned pivot=16;pivot<=32;pivot*=2){
   unsigned previous=0;
   for(unsigned x=0;x<2*pivot;x++){
    unsigned y=display_contrast_channel(x,pivot,k);
    assert(y>=previous&&y<2*pivot&&y>=x);
    if(!k||!x||x>=pivot)assert(y==x);
    previous=y;
   }
  }
 }
 assert(display_contrast_channel(3,16,100)>3);
 if(frame_fb_fd>=0)s_close(frame_fb_fd);
 frame_fb_fd=-1;frame_fb_legacy=frame_fb_ready=frame_fb_verified=0;
 frame_fb_pan_support=frame_fb_page=0;frame_fb_test_ioctl=0;
 render_fb=&display_fb;apply_palette(1);
 display_contrast[0]=0;display_contrast[1]=60;
 for(unsigned i=0;i<FB_PIX;i++)display_fb[i]=(u16)(i&65535u);
 static u16 logical[FB_PIX];memcpy(logical,display_fb,sizeof(logical));
 u8 rows[H]={0};
 assert(frame_fb_present(1,rows,0)&&frame_fb_check());
 assert(!memcmp(logical,display_fb,sizeof(logical)));
 const u16*expected=display_output_pixels(display_fb,FB_PIX);
 assert(expected!=display_fb&&expected[0]==0&&expected[65535]==65535u);
 FILE*f=fopen(FB_PATH,"rb");assert(f);
 assert(fread(written_frame,sizeof(written_frame),1,f)==1);fclose(f);
 assert(!memcmp(written_frame,expected,sizeof(written_frame)));
 /* Only one changed row should be transferred at the same contrast level. */
 u32 partial=render_stats.fb_partial;
 rows[23]=1;display_fb[23*W+5]=0x18c3;
 assert(frame_fb_present(0,rows,0)&&frame_fb_check());
 assert(render_stats.fb_partial==partial+1);
 assert(display_fb[23*W+5]==0x18c3);
 /* Switching calibration with no dirty rows must still repaint the display. */
 memzero(rows,sizeof(rows));apply_palette(0);
 assert(display_contrast_level()==0);
 assert(frame_fb_present(0,rows,0)&&frame_fb_check());
 assert_device_frame();
 assert(display_output_pixels(display_fb,FB_PIX)==display_fb);
 /* Settings persist independently. Malformed/out-of-range values clamp. */
 display_brightness[0]=90;display_brightness[1]=30;pref.bright=90;
 display_contrast[0]=20;display_contrast[1]=80;save_prefs();assert(prefs_last_write_ok);
 display_contrast[0]=display_contrast[1]=0;load_prefs();
 assert(display_contrast[0]==20&&display_contrast[1]==80);
 assert(display_brightness[0]==90&&display_brightness[1]==30);
 pref.learn_history=0;pref.theme=THEME_NIGHT;refresh_theme();assert(pref.bright==30);
 pref.theme=THEME_DAY;refresh_theme();assert(pref.bright==90);
 char old_contrast[]="nightcontrast=3";parse_pref_line(old_contrast);assert(display_contrast[1]==60);
 char bad_day[]="daycontrastpct=-5",bad_night[]="nightcontrastpct=999";
 parse_pref_line(bad_day);parse_pref_line(bad_night);
 assert(display_contrast[0]==0&&display_contrast[1]==DISPLAY_CONTRAST_MAX);
 apply_palette(1);
 assert(fb_flush());expected=display_output_pixels(display_fb,FB_PIX);
 f=fopen(FB_PATH,"rb");assert(f);
 assert(fread(written_frame,sizeof(written_frame),1,f)==1);fclose(f);
 assert(!memcmp(written_frame,expected,sizeof(written_frame)));
 display_contrast[0]=display_contrast[1]=0;
 display_brightness[0]=display_brightness[1]=pref.bright=50;
 s_unlink(PREF_PATH);
 puts("LCD contrast: monotonic RGB565 shadows, independent settings, full/partial and legacy output, neutral passthrough passed.");
}

int main(void){
 struct FrameClock clock={0};unsigned frames=0;
 for(u32 t=0;t<1000;t++)if(frame_due(t,clock.next)){frames++;frame_advance_ui(&clock,t,frame_ui_period(0));}
 assert(frames==20&&clock.next==1000);
 for(u32 t=1000;t<5000;t++)if(frame_due(t,clock.next)){frames++;frame_advance_ui(&clock,t,frame_ui_period(0));}
 assert(frames==100&&clock.next==5000);
 clock=(struct FrameClock){0xffffff00u};u32 before=clock.next;frame_advance_ui(&clock,before,frame_ui_period(0));assert(clock.next-before==50);
 assert(frame_ui_period(0)==50&&frame_ui_period(1)==200);
 assert(frame_after(100,450,100)==500&&frame_after(0xfffffff0u,0x30u,100u)==0x54u);
 assert(frame_route_budget(100,101)==0&&frame_route_budget(100,110)==5&&frame_route_budget(100,104)==2);

 setup(R_IDLE,10000);
 for(u32 t=10000;t<11000;t++)at(t,t%100==0);
 assert(render_stats.maps==1&&render_stats.presents>10&&render_stats.presents<=20); /* 20 Hz during entrance, idle thereafter */
 assert(render_stats.rotations==0);
 for(int i=0;i<FB_PIX;i++)assert((*render_front)[i]==C_MAP_BG); /* no pills in background */
 setup(R_CALC,10000);
 for(u32 t=10000;t<11000;t++)at(t,t%100==0);
 assert(render_stats.maps==1&&render_stats.presents==5); /* parked calculation still caps the HUD */
 renderer.building=1;hud_capture_ms=renderer.ui.next;renderer.model_pending=1;
 render_checkpoint();assert(render_stats.presents==5);renderer.building=0;
 route_rerouting=1;gps.fix=1;gps.mph10=400;
 for(u32 t=11000;t<12000;t++)at(t,t%100==0);
 assert(render_stats.maps==6&&render_stats.presents==10); /* moving reroutes rebuild at 5 Hz */
 route_status=R_READY;at(12000,1);assert(renderer.map_period==100&&renderer.map_at==12100);

 /* Repeated page changes and dirty inputs cannot bypass the calculation cap. */
 setup(R_CALC,13000);
 for(u32 t=13000;t<14000;t++){
  screen=(t%40<20)?SCR_MENU:SCR_SHEET;render_background_dirty=1;
  at(t,t%100==0);
 }
 assert(render_stats.presents==5&&render_stats.maps==1);
 assert(render_runtime_deadline(14000)==14000);
 /* Explore and an active volume/route pill also share the same five frames. */
 setup(R_CALC,15000);gps.fix=1;set_band("FM");car.volume[0]=0;set_volume(16);
 enter_freecam();u32 calc_term=hud_audio.until;
 for(u32 t=15000;t<16000;t++)at(t,t%100==0);
 assert(render_stats.presents==5&&!explore.frames);
 assert(!freecam_transition_active()&&hud_audio.until==calc_term);
 /* Enter/leave on an arbitrary millisecond, including failure/cancellation. */
 const int exits[]={R_READY,R_ERROR,R_IDLE};
 for(unsigned e=0;e<sizeof(exits)/sizeof(exits[0]);e++){
  setup(R_IDLE,17000);at(17000,1);route_status=R_CALC;at(17011,1);
  u32 shown=render_stats.presents;assert(renderer.ui.next==17211);
  for(u32 t=17012;t<17211;t++){render_background_dirty=1;at(t,t%100==0);}
  assert(render_stats.presents==shown);
  route_status=exits[e];at(17210,1);
  assert(render_stats.presents==shown+1&&renderer.ui.next==17260&&renderer.map_period==100);
  for(u32 t=17211;t<17310;t++)at(t,t%100==0);
  assert(render_stats.presents>=shown+2); /* 20 Hz animation resumes */
 }

 setup(R_IDLE,20000);at(20000,1);at(20400,1);
 /* Yielding a partial background presents only the last finished image. */
 render_fb=render_work;fill(0,0,W,H,0xf81f);renderer.building=1;
 map_mask_active=1;map_mask_shift=10;map_coverage[20]=31u<<10;
 renderer.model_pending=1;u32 yield_count=render_stats.presents;
 hud_capture_ms=20450;renderer.ui.next=20450;render_checkpoint();assert(render_stats.presents==yield_count+1);
 assert(render_fb==render_work&&(*render_work)[100*W+250]==0xf81f);
 assert(display_fb[100*W+250]==C_MAP_BG&&(*render_front)[100*W+250]==C_MAP_BG);
 assert(map_mask_active==1&&map_mask_shift==10&&map_coverage[20]==31u<<10);
 renderer.building=0;map_mask_active=0;map_coverage[20]=0;render_fb=&display_fb;
 /* A fully restored clean backdrop cannot retain old glyph/pill rectangles. */
 at(21000,1);u16 reference[FB_PIX];render_copy(reference,display_fb);
 for(int row=0;row<H;row++)if(renderer.last_overlay[row])fill(0,row,W,1,0xf81f);
 hud_capture_ms=21033;render_present();
 assert(!memcmp(reference,display_fb,sizeof(reference)));
 apply_palette(0);at(21100,1);assert(renderer.theme==0&&C_MAP_BG==0xffff&&display_fb[150*W+250]==C_MAP_BG);

 /* A parked map must repaint on a same-period appearance change. */
 apply_palette(1);at(21150,1);assert(renderer.theme==1&&display_fb[150*W+250]==C_MAP_BG);
 struct Appearance prior=appearance,amber=appearance;
 ap_preset(&amber,AP_MEGANE);
 u16 original_bg=C_MAP_BG;u32 before_palette=render_stats.maps;
 appearance_commit_local(&amber);at(21200,1);
 assert(C_MAP_BG!=original_bg&&render_stats.maps==before_palette+1);
 assert(display_fb[150*W+250]==C_MAP_BG);
 at(21300,1);assert(render_stats.maps==before_palette+1);
 prior.revision=appearance.revision;appearance_commit_local(&prior);at(21400,1);
 assert(display_fb[150*W+250]==original_bg);

 /* All representable tile coordinates, every supported tile span. */
 for(unsigned span=256;span<=16384;span*=2)for(unsigned local=0;local<=65535;local++)
  assert(map_tile_offset(local,span)==(int)(local*span/4095u));
 /* 500 ms camera trajectory has identical results at any sampling cadence. */
 setup(R_IDLE,30000);gps.fix=1;enter_freecam();
 freecam_orientation_anim_update(30166);int angle=freecam_course,tilt=map_tilt_q8;
 freecam_orientation_anim_update(30333);assert(freecam_course<angle&&map_tilt_q8<tilt);
 freecam_orientation_anim_update(30500);assert(!freecam_transition_active()&&freecam_course==0&&map_tilt_q8==0);
 recenter_map();hud_capture_ms=30000;enter_freecam();freecam_orientation_anim_update(30166);
 assert(freecam_course==angle&&map_tilt_q8==tilt);
 freecam_orientation_anim_update(31000);assert(!freecam_transition_active());
 hud_capture_ms=31000;leave_freecam();freecam_orientation_anim_update(31500);
 assert(!freecam_transition_active()&&map_tilt_q8==256&&view_course()==70);

 /* GPS jitter and HUD-only changes keep the last parked map. Live input,
  * a new route, and a theme or fix change can still invalidate it. */
 setup(R_IDLE,40000);gps.fix=1;set_band("FM");car.volume[0]=0;set_volume(16);
 at(40000,1);u32 parked_draws=render_stats.maps;
 for(u32 t=40001;t<41000;t++){
  if(t%100u==0){track_lat+=1;track_lon-=2;gps.min=(int)(t/100)%60;}
  if(t==40300){hud_capture_ms=t;key_handle(K_MENU);}
  if(t==40600){hud_capture_ms=t;key_handle(K_MAP);}
  at(t,t%100u==0);
 }
 assert(render_stats.maps==parked_draws&&render_stats.presents>=9);
 route_status=R_READY;route_n=2;at(41000,1);assert(render_stats.maps==++parked_draws);
 route_head=1;at(41100,1);assert(render_stats.maps==++parked_draws);
 gps.mph10=700;auto_zoom_level=-1;at(41200,1);assert(render_stats.maps==++parked_draws);
 gps.mph10=0;auto_zoom_level=-1;
 apply_palette(0);at(41300,1);assert(render_stats.maps==++parked_draws);
 gps.fix=0;at(41400,1);assert(render_stats.maps==++parked_draws);
 gps.fix=1;gps.mph10=20;at(41500,1);assert(render_stats.maps==++parked_draws);
 at(41600,1);assert(render_stats.maps==++parked_draws);
 gps.mph10=0;at(41700,1);assert(render_stats.maps==++parked_draws);
 at(41800,1);assert(render_stats.maps==parked_draws);

 /* HUD animations always play FIRST before map camera transitions. After the
  * HUD settles, prepare every camera frame before showing any, even with audio
  * notices active. Late screen service consumes exactly one queued frame. */
 assert(EXPLORE_FRAME_COUNT==10);
 for(int leaving=0;leaving<2;leaving++){
  u32 start=46000u+(u32)leaving*3000u;
  setup(R_IDLE,start);gps.fix=1;pref.autozoom=1;
  if(leaving){freecam=1;freecam_course_valid=1;freecam_course=0;map_tilt_q8=0;}
  set_band("FM");car.volume[0]=0;set_volume(16);
  at(start,1);u32 term=hud_audio.until;
  u16 (*held)[FB_PIX]=render_front;
  key_handle(K_MAP);
  /* Phase 1: HUD completes first with camera frozen at start tilt. */
  u32 hud_done=run_hud_phase(start+1u,1,0,0,0);
  assert(render_front==held&&map_tilt_q8==(leaving?0:256)&&render_stats.rotations==0);
  assert(renderer.camera_deferred&&render_runtime_deadline(hud_done)==hud_done);
  /* Phase 2: Camera sequence prepares and plays smoothly over settled HUD. */
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   at(hud_done+1u+i*40u,1);
   assert(explore.built==i+1&&explore.shown==0&&render_front==held);
   assert(map_tilt_q8==(leaving?0:256)&&render_stats.rotations==0);
  }
  assert(!explore_preparing()&&render_stats.explore_prep_ms>=360);
  for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
   u32 due=renderer.ui.next;
   at(due+(i==3?210u:0u),1);
   assert(render_stats.rotations==i+1);
   if(i+1<EXPLORE_FRAME_COUNT){
    assert(explore.shown==i+1&&render_front==&explore.frames[i]);
    assert(renderer.ui.next==renderer.present_at+50u);
    at(renderer.ui.next-1u,0);
    assert(render_stats.rotations==i+1&&explore.shown==i+1);
   }
  }
  assert(!explore.frames&&!freecam_transition_active()&&render_front==held);
  assert(map_tilt_q8==(leaving?256:0)&&view_course()==(leaving?70:0));
  assert(hud_audio.until==term&&render_stats.maps==1);
  at(renderer.ui.next,1);assert(render_stats.maps==1);
 }
 /* Route framing plays HUD fade-out first, then eases centre, zoom and tilt. */
 setup(R_IDLE,52000);gps.fix=1;gps.mph10=80;auto_zoom_level=8;
 at(52000,1);
 enter_freecam_at(300,600,5);
 assert(view_lat()==0&&view_lon()==0&&freecam_render_zoom(active_zoom())==8);
 u32 fr_done=run_hud_phase(52001u,0,0,0,0);
 assert(view_lat()==0&&view_lon()==0&&freecam_render_zoom(active_zoom())==8);
 for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
  at(fr_done+1u+i,0);
  assert(explore.built==i+1&&view_lat()==0&&view_lon()==0);
 }
 int last_zoom=8*256;
 for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
  s32 last_lat=view_lat();
  at(renderer.ui.next,0);
  assert(view_lat()>last_lat&&render_stats.rotations==i+1);
  if(i+1<EXPLORE_FRAME_COUNT){
   assert(freecam_frame_zoom_q8<last_zoom&&freecam_frame_zoom_q8>5*256);
   last_zoom=freecam_frame_zoom_q8;
  }
 }
 assert(!explore.frames&&!freecam_transition_active());
 assert(view_lat()==300&&view_lon()==600&&active_zoom()==5&&map_tilt_q8==0);
 leave_freecam();assert(!freecam&&freecam_anim_mode==FC_ANIM_FRAME_CAR);
 u32 returning_at=run_hud_phase(hud_capture_ms+1u,0,0,0,0);
 assert(view_lat()==300&&view_lon()==600);
 for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
  at(returning_at+1u+i,0);
  assert(explore.built==i+1&&view_lat()==300&&view_lon()==600);
 }
 for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++){
  s32 last_lat=view_lat();
  at(renderer.ui.next,0);
  assert(view_lat()<last_lat&&render_stats.rotations==EXPLORE_FRAME_COUNT+i+1);
 }
 assert(!explore.frames&&!freecam_transition_active());
 assert(view_lat()==0&&view_lon()==0&&active_zoom()==8&&map_tilt_q8==256&&view_course()==70);

 /* Panning during map preparation discards the stale sequence and goes live.
  * A new route calculation also releases the queue and keeps the 5 Hz cap. */
 for(int calculating=0;calculating<2;calculating++){
  u32 base=56000u+(u32)calculating*2000u;
  setup(R_IDLE,base);gps.fix=1;at(base,1);overlay_input_serial++;rp_open_explore_direct(base);
  u32 hud_end=run_hud_phase(base+1u,1,0,0,0);
  at(hud_end+1u,1);assert(explore_preparing()&&freecam_buffered);
  hud_capture_ms=hud_end+2u;
  if(calculating)route_status=R_CALC;else key_handle(K_RIGHT);
  at(hud_end+2u,1);
  assert(!explore.frames&&!freecam_buffered&&freecam_transition_active());
  if(calculating)assert(renderer.ui_period==FRAME_CALC_MAP_MS);
 }
 /* Reversing during playback without a HUD change starts from the last
  * displayed angle and prepares immediately with zero extra HUD delay. */
 setup(R_IDLE,60000);gps.fix=1;at(60000,1);key_handle(K_MAP);
 u32 rev_hud=run_hud_phase(60001u,0,0,0,0);
 for(unsigned i=0;i<EXPLORE_FRAME_COUNT;i++)at(rev_hud+1u+i,0);
 at(renderer.ui.next,0);assert(explore.shown==1);
 int displayed=freecam_course;
 hud_capture_ms+=210u;leave_freecam();assert(freecam_anim_from==displayed);
 at(hud_capture_ms,0);assert(explore_preparing()&&explore.shown==0&&explore.built==1);

 /* A steady playing BT CTRL bar, speed, distance and clock values can use
  * the full 20 Hz HUD cadence while the moving map stays at 10 Hz. */
 setup(R_READY,70000);gps.fix=1;roadctx.valid=1;roadctx.speed=80;roadctx.speed_flags=2;roadctx.street[0]=0;
 trip.active=1;nav_man_type=MAN_RIGHT;nav_man_idx=1;nav_man_m=1000;
 set_band("CD");hud_source.kind=HUD_NONE;bt_control_mode=1;
 btui.connected=btui.playing=1;btui.pos=30;btui.dur=120;
 copystr(btui.title,sizeof(btui.title),"Track one");copystr(btui.artist,sizeof(btui.artist),"Artist");
 gps.mph10=350;
 for(u32 t=70000;t<77000;t++)at(t,t%100==0);
 u32 steady=render_stats.presents,steady_maps=render_stats.maps;
 for(u32 t=77000;t<78000;t++){
  if(t%100==0){gps.mph10=350+(int)(t%300)/100;nav_man_m=1000-(int)(t-77000)/10;btui.pos=37+(int)(t-77000)/500;gps.min=(int)(t/100)%60;}
  at(t,t%100==0);
 }
 assert(render_stats.presents-steady==20&&render_stats.maps-steady_maps==10&&renderer.ui_period==50);
 /* New metadata promotes immediately without having to change pill size. */
 hud_capture_ms=78001;copystr(btui.title,sizeof(btui.title),"Track two");at(78001,1);
 assert(renderer.ui_period==50&&hud_tween[HC_STATUS].fast_content_at==78001);
 for(u32 t=78002;t<79000;t++)at(t,t%100==0);
 assert(renderer.ui_period==50&&!render_transition_active(hud_now_ms()));
 /* Adding volume is new information; repeated same-size values are not. */
 hud_capture_ms=79000;car.volume[0]=0;set_volume(15);at(79000,1);
 assert(renderer.ui_period==50);u32 volume_entry=hud_tween[HC_STATUS].fast_content_at;
 for(u32 t=79001;t<80000;t++){
  if(t%100==0){hud_capture_ms=t;set_volume(15+(int)(t%300)/100);}
  at(t,t%100==0);
 }
 assert(renderer.ui_period==50&&hud_tween[HC_STATUS].fast_content_at==volume_entry&&!render_transition_active(hud_now_ms()));
 steady=render_stats.presents;
 for(u32 t=80000;t<81000;t++){
  if(t%100==0){hud_capture_ms=t;set_volume(15+(int)(t%300)/100);}
  at(t,t%100==0);
 }
 assert(render_stats.presents-steady==20);
 /* Paused audio leaves a numeric-only fade to schedule its own second
  * frame, before the next map update. */
 btui.playing=0;bt_control_mode=0;
 hud_capture_ms=83000;set_volume(21);
 for(u32 t=83000;t<83700;t++)at(t,t%100u==0);
 hud_capture_ms=83700;set_volume(22);at(83700,1);
 assert(!render_transition_active(83700)&&!overlay.batch_count);
 steady=render_stats.presents;steady_maps=render_stats.maps;
 at(83749,0);assert(render_stats.presents==steady);
 at(83750,0);assert(render_stats.presents==steady+1&&render_stats.maps==steady_maps);
 /* Eased warning colours remain genuine animations, including the safe fade. */
 gps.mph10=900;at(84000,1);assert(renderer.ui_period==50&&hud_speed_over);
 steady=render_stats.presents;
 for(u32 t=84001;t<=85000;t++)at(t,t%100==0);
 assert(render_stats.presents-steady==20); /* 20 complete 50 ms intervals after the first presentation. */
 gps.mph10=350;at(85001,1);assert(renderer.ui_period==50&&!hud_speed_over);
 for(u32 t=85002;t<85500;t++)at(t,t%100==0);
 assert(renderer.ui_period==50&&!render_transition_active(hud_now_ms()));

 /* Profiling stays in memory unless Debug is explicitly enabled. */
 s_unlink(STATE_LOG);pref.debug=0;render_profile_service(50000);render_profile_service(56000);
 assert(s_open(STATE_LOG,O_RDONLY_,0)<0);
 pref.debug=1;render_profile_service(60000);render_profile_service(65000);
 long fd=s_open(STATE_LOG,O_RDONLY_,0);assert(fd>=0);char log[400]={0};assert(s_read((int)fd,log,sizeof(log)-1)>0);s_close((int)fd);
 assert(strstr(log,"FRAME 5S HUD=")&&strstr(log,"FB_PARTIAL=")&&strstr(log,"MAXFLUSH_MS=")&&strstr(log,"OVERLAY_ABORT="));s_unlink(STATE_LOG);pref.debug=0;
 framebuffer_checks();
 camera_page_checks();
 prepared_overlay_checks();
 hud_priority_before_map_checks();
 memory_and_overlay_model_checks();
 lcd_contrast_checks();
 puts("Partial framebuffer output matches full presentation across pills, menus, popups, and map changes; a failed band restores the full frame.");
 puts("Prepared overlays and Explore play at 20 Hz without dropping queued frames, with immediate input, camera and route interrupts.");
 puts("HUD animations always complete before map camera transitions across Trips Preview, drawers, menus, OOM fallback and mid-playback interrupts.");
 puts("Frame renderer: 20 Hz transitions and steady HUD, 10 Hz live maps, whole-UI 5 Hz calculation cap, routing budget, clean background yields, independent Explore and debug-only profiles passed.");
}
