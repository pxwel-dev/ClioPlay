/* Real compositor with a controlled clock: cadence, isolation and concurrency. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static void setup(int status,u32 now){
 memzero(&deck_view,sizeof(deck_view));
 dash_expanded=pref.dash_card=pref.map_right=0;dash_pages[0]=dash_pages[1]=0;hud_capture_clock=1;hud_capture_ms=now;screen=SCR_MAP;modal=MOD_NONE;pref.debug=0;pref.language=0;
 mapok=0;gps.fix=0;gps.mph10=0;track_valid=1;gps.hour=12;gps.min=35;car.tempok=0;
 track_lat=track_lon=gps.lat=gps.lon=0;track_course=display_course=70;display_course_valid=1;
 visual_snap_reset();
 trip.active=0;route_status=hud_observed_route=status;route_n=0;freecam=freecam_preview_framed=0;map_tilt_q8=256;freecam_anim_mode=FC_ANIM_NONE;
 hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();render_runtime_reset(now);apply_palette(1);
}
static void at(u32 now,int model){hud_capture_ms=now;render_runtime_step(now,model);}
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
   case 2:dash_expanded=1;break;
   case 6:copystr(btui.title,sizeof(btui.title),"Second song");break;
   case 9:key_handle(K_MENU);break;
   case 14:menu_open(P_PHONE,0,hud_capture_ms);screen=menu_screen(sheet_page);break;
   case 18:modal=MOD_INTELLIGENCE_NOTICE;break;
   case 22:pref.map_right=!pref.map_right;break;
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
/* Drive the real scheduler at 1 ms resolution. V6 moves the camera together
 * with the UI, so checking a separate HUD-only sequence here would be wrong. */
static void service_until(u32 begin,u32 end){
 for(u32 t=begin;t<end;t++){
  u32 before=render_stats.presents;
  hud_capture_ms=t;
  if(rp_active)rp_service(t);
  at(t,t==begin||t%100==0);
  if(before!=render_stats.presents){
   assert(render_stats.presents==before+1);
   assert_device_frame();
  }
 }
}
static void dynamics_motion_checks(void){
 setup(R_IDLE,320000);pref.dash_card=DASH_CARD_DYNAMICS;pref.dash_motion=0;
 gps.fix=1;btui.connected=btui.playing=1;set_band("CD");
 copystr(btui.title,sizeof(btui.title),"Playing while the graph scrolls");
 service_until(320000,321000);
 assert(dash_controls.visible);
 dynamics_reset();
 for(int i=0;i<=11;i++)dynamics_sample(310000+1000*i,i*1000,20*i);
 u32 partial=render_stats.controls_only,shown=render_stats.presents;
 for(u32 t=321000;t<=321350;t++){
  at(t,t==321000);
  if(dash_g_progress(menu_presented_at)==256)break;
 }
 assert(render_stats.presents>=shown+6&&render_stats.controls_only==partial);
 assert(dash_g_progress(menu_presented_at)==256);
 service_until(321351,321800);
 assert(render_stats.controls_only>partial);
 dynamics_reset();
}
static void suggestion_overlay_checks(void){
 setup(R_IDLE,310000);
 trip.count=0;pref.learn_history=pref.destination_predictions=1;pref.nav_autonomy=NI_ASSISTED;
 mob_declined_n=mob_suggest_valid=0;ni_inv_reset(&hud_inv_book,mob_session_generation);
 btui.connected=btui.playing=1;set_band("CD");
 copystr(btui.title,sizeof(btui.title),"Bluetooth playback during navigation suggestions");
 service_until(310000,311000);
 assert(!dash_suggest_visible());
 /* A widget prepared before the suggestion acquired its slot must never
  * reach the display afterwards, even within the same model tick. */
 mob_suggest_point=(struct MobPoint){5346320,-229100};
 mob_suggest_valid=1;mob_suggest_serial=42;
 overlay_invalidate();assert(overlay_allocate());
 overlay.model=overlay_model();overlay.due=renderer.ui.next;
 overlay_build(renderer.ui.next);
 dash_slide.active=dash_slide.valid=1;
 dash_sug_sample(311000);
 assert(!dash_slide.active&&!dash_slide.valid);
 assert(dash_suggest_visible()&&dash_sug.kind==HUD_INV_SUGGESTION);
 assert(!overlay_take(0));
 for(u32 t=311000;t<312500;t++){
  if(t==311600)key_handle(K_DOWN);
  if(t==311800)copystr(btui.title,sizeof(btui.title),"Next title");
  u32 frames=render_stats.presents;
  at(t,t%100==0);
  if(frames==render_stats.presents||t<311300)continue;
  assert(dash_suggest_visible()&&dash_sug.focus==(t>=311600));
  assert(hud_suggestion_invited==mob_suggest_serial);
  assert_device_frame();
 }
 assert(dash_player_visible()&&hud_inv_book.count==1);
 /* Try to cover the live widget with the first frame of a saved panel. */
 struct HudBox box=dash_body_pose(iabs32(dash_motion.side),dash_motion.side>0,dash_stack.extra);
 int pixel=(box.y+24)*W+box.x+24;
 u16 live=display_fb[pixel];
 dash_change.active=1;dash_change.mask=DX_PANEL;dash_change.side=pref.map_right;
 dash_change.width=dash_panel_width();dash_change.at=312500;dash_change.ms=280;
 dash_change.ink[pixel]=live^0x7ffe;
 u8 rows[H]={0};dash_change_paint(312500,rows);
 assert(display_fb[pixel]==live);
 dash_change.active=0;
 key_handle(K_BACK);service_until(312500,313000);
 assert(!dash_suggest_visible()&&!dash_sug.trans_active&&!hud_suggestion_invited);
 mob_suggest_valid=0;ni_inv_reset(&hud_inv_book,mob_session_generation);
}
static void media_motion_checks(void){
 for(int mode=0;mode<3;mode++){
  u32 start=250000u+mode*10000u;
  setup(R_IDLE,start);pref.dash_motion=mode;pref.map_right=mode&1;pref.wide_map=mode==2;
  gps.fix=1;btui.connected=btui.playing=1;btui.pos=71;btui.dur=212;
  set_band("CD");copystr(btui.title,sizeof(btui.title),mode?"A long track name that scrolls while controls animate":"Motion check");
  if(mode)copystr(btui.artist,sizeof(btui.artist),"A long artist byline that also crosses the edge of the widget");
  if(mode==0)btui.artist[0]=btui.album[0]=0;
  hud_source.kind=0;
  service_until(start,start+6000);start+=5000;
  assert(dash_controls.visible&&dash_play_pose(start+1000)==256);
  u32 before=render_stats.controls_only,maps=render_stats.maps;
  int intermediate=0;
  for(u32 i=0;i<3600;i++){
   u32 t=start+1000+i;
   if(i==0||i==150||i==500||i==1200){
    int last=dash_play_pose(t);
    btui.playing=!btui.playing;hud_pulse_at(&bt_transport_press,BT_TRANSPORT_PLAY_PAUSE,t,BT_PRESS_MS);
    dash_controls_sample(t);assert(dash_play_pose(t)==last);
   }
   if(i==300)hud_pulse_at(&bt_transport_press,BT_TRANSPORT_NEXT,t,BT_PRESS_MS);
   u32 count=render_stats.controls_only;
   at(t,i%100==0||i==150);
   if(i%50==0&&dash_play_pose(t)>0&&dash_play_pose(t)<256)intermediate++;
   if(count==render_stats.controls_only)continue;
   /* Repaint the complete dashboard on an independent framebuffer. */
   u8 rows[H]={0};render_fb=&full_frames[0];render_copy(fb,*render_front);
   render_paint_overlay(t,rows);render_fb=&display_fb;
   assert(!memcmp(full_frames[0],display_fb,sizeof(display_fb)));
   assert_device_frame();
  }
  assert(intermediate>=8&&dash_play_pose(start+4600)==256);
  assert(render_stats.controls_only>before&&render_stats.maps==maps);
  fprintf(stderr,"motion=%d intermediate=%d controls-only=%u full map redraws=%u\n",
   mode,intermediate,render_stats.controls_only-before,render_stats.maps-maps);
 }
 pref.dash_motion=pref.map_right=pref.wide_map=0;
}
static void prepared_overlay_checks(void){
 for(int moving=0;moving<2;moving++){
  setup(R_IDLE,120000);gps.fix=1;gps.mph10=moving?400:0;
  lw_apply(LW_COND_CLOUD,13,60,"Cloudy",120000);forecast_panel_dirty=1;
  btui.connected=btui.playing=1;set_band("CD");btui.pos=15;btui.dur=180;
  copystr(btui.title,sizeof(btui.title),"Now playing");hud_source.kind=0;
  service_until(120000,121000);
  u32 maps=render_stats.maps,ready=render_stats.overlay_frames;
  key_handle(K_SR);service_until(121000,121150);
  assert(dash_slide.active&&dash_active_card()==DASH_CARD_WEATHER);
  key_handle(K_ESC);service_until(121150,121600);
  assert(!dash_slide.active&&dash_active_card()==DASH_CARD_GPS);
  assert(render_stats.overlay_frames>ready);
  fprintf(stderr,"moving=%d maps=%u prepared=%u\n",moving,render_stats.maps-maps,render_stats.overlay_frames-ready);assert(render_stats.maps-maps<=(moving?6u:0u));
  set_volume(18);service_until(121600,121850);
  assert(dash_corner.to&&dash_stack.media);
  key_handle(K_BACK);service_until(121850,122000);
  assert(dash_expanded&&dash_motion.active&&drive_cx<W/2);
  key_handle(K_BACK);service_until(122000,122450);
  assert(!dash_expanded&&deck_view.only&&!dash_motion.active&&drive_cx==(W-dash_panel_width()+DASH_MARGIN)/2);
  assert(render_stats.dash_prepared>0);
  key_handle(K_MENU);at(122460,0);
  assert(sheet_page==P_SETTINGS&&!dash_motion.active&&drive_cx==(W-DASH_BALANCED+DASH_MARGIN)/2);
  service_until(122461,123000);
  assert(sheet_page==P_SETTINGS&&!dash_change.active&&!dash_motion.active);
  key_handle(K_DOWN);service_until(123000,123020);
  assert(!overlay.batch_count&&sheet_focus==1&&!menu_pending);
  key_handle(K_DOWN);at(123020,0);assert(sheet_focus==2&&!menu_pending);
  key_handle(K_BACK);service_until(123021,123750);
  assert(!sheet_page&&!dash_change.active);
  modal=MOD_INTELLIGENCE_NOTICE;service_until(123750,123800);
  modal=MOD_NONE;service_until(123800,124350);
  assert(!popup_pose(124350).a&&!dash_change.active);
  /* Input while the allocator is unavailable must still reach the display. */
  overlay_release();overlay.alloc_failed=1;key_handle(K_RIGHT);
  service_until(124350,124900);assert(!overlay.frames&&!overlay.batch_count);
  assert(bt_transport_press.kind==BT_TRANSPORT_NEXT);
 }
}
static void trips_camera_checks(void){
 for(int phase=0;phase<4;phase++){
  u32 base=140000u+phase*5000u;
  setup(R_IDLE,base);gps.fix=1;gps.mph10=phase==0?0:350;
  set_band("FM");set_volume(14);service_until(base,base+800);
  if(phase==3)overlay.alloc_failed=1;
  key_handle(K_MAP);assert(rp_active);
  u32 pressed=base+800,at_menu=pressed+(phase==0?2:phase==1?180:900);
  service_until(pressed,at_menu);
  assert(rp_active);
  if(phase>=2)assert(!freecam_transition_active()&&render_stats.rotations);
  if(phase==2){
   u32 maps_before=render_stats.maps;
   key_handle(K_RIGHT);at(at_menu+10,0);
   assert(rp_idle_focus==1&&!rp_focus_animating(at_menu+10));
   assert(render_stats.maps==maps_before);
   service_until(at_menu+11,at_menu+120);
   assert(!rp_focus_animating(at_menu+120));
   at_menu+=120;
  }
  if(phase==0){key_handle(K_BACK);}
  else{
   key_handle(K_MENU);service_until(at_menu,at_menu+600);
   assert(sheet_page==P_SETTINGS&&!rp_active&&dash_page(sheet_page));
   key_handle(K_BACK);service_until(at_menu+600,at_menu+1200);
   assert(!sheet_page&&!rp_active);
   at_menu+=1200;
  }
  service_until(at_menu,at_menu+1400);
  assert(!rp_active&&!freecam&&!freecam_transition_active()&&!explore.frames);
  assert(!dash_change.active&&!overlay.batch_count&&map_tilt_q8==256);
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
 assert(render_stats.maps>=parked_draws&&render_stats.maps<render_stats.presents&&render_stats.presents>=9);
 parked_draws=render_stats.maps;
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

 /* A steady playing Bluetooth playback bar, speed, distance and clock values can use
  * the full 20 Hz HUD cadence while the moving map stays at 10 Hz. */
 setup(R_READY,70000);gps.fix=1;roadctx.valid=1;roadctx.speed=80;roadctx.speed_flags=2;roadctx.street[0]=0;
 trip.active=1;nav_man_type=MAN_RIGHT;nav_man_idx=1;nav_man_m=1000;
 set_band("CD");hud_source.kind=HUD_NONE;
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
 assert(renderer.ui_period==50&&streq(dash_track.first,"Track two"));
 for(u32 t=78002;t<79000;t++)at(t,t%100==0);
 assert(renderer.ui_period==50&&!render_transition_active(hud_now_ms()));
 /* Animate repeated values without scheduling a full transition. */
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
 btui.playing=0;
 hud_capture_ms=83000;set_volume(21);
 for(u32 t=83000;t<83700;t++)at(t,t%100u==0);
 hud_capture_ms=83700;set_volume(22);at(83700,1);
 assert(!render_transition_active(83700)&&!overlay.batch_count&&dash_notice_animating(83700));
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
 dynamics_motion_checks();
 suggestion_overlay_checks();
 prepared_overlay_checks();
 media_motion_checks();
 trips_camera_checks();
 memory_and_overlay_model_checks();
 lcd_contrast_checks();
 /* Once revealed, the in-call timer changes only the live digits. */
 setup(R_IDLE,120000);menu_reset(120000);rp_close();
 dash_expanded=hw_bluetooth_enabled=1;handset.state=CALL_ACTIVE;call_seconds=9;
 dash_corner_sample(120000);
 struct DashItem*timer=&dash_corner.item;
 assert(timer->key==DN_CALL&&strstr(timer->notice.title,"0:09"));
 u32 entered=timer->at,text_at=timer->text_at,serial=dash_corner.serial;
 int pill_w=timer->target.w;
 call_seconds=10;dash_corner_sample(121000);
 assert(timer->at==entered&&timer->text_at==text_at&&!timer->change);
 assert(timer->target.w==pill_w&&dash_corner.serial!=serial&&strstr(timer->notice.title,"0:10"));
 /* Selection scroll snaps directly to the target row within the saved clip. */
 dash_controls=(struct DashControlMotion){.group=DASH_CARD_PHONE,.row=4,.old_row=3,.row_from=768,.focus_ms=120,.focus_at=121000};
 int cy=clip_y,cb=clip_bottom;
 struct DashScroll list=dash_scroll_begin(DASH_CARD_PHONE,4,10,4,82,100,121060);
 assert(list.first==2&&list.end==4&&list.shift==0&&list.offset==512);
 assert(clip_y==82&&clip_bottom==182);dash_scroll_end(list);
 assert(clip_y==cy&&clip_bottom==cb);
 /* A map swap between presentations must never turn road pixels into
  * retained HUD ink just because a pill occupies the same scanline. */
 dash_change.mask=DX_WORKSPACE;dash_change.trip=dash_change.full=1;
 dash_change.width=0;dash_clock_footprint=dash_change.clock_box=(struct HudBox){0};
 dash_presented_glass.count=1;dash_presented_glass.box[0]=hud_box(10,10,90,32);
 int row=20*W;
 (*render_front)[row+50]=(*render_front)[row+200]=0;
 display_fb[row+50]=display_fb[row+200]=0xffff;
 dash_capture_trip();
 assert(dash_change.ink[row+50]==0xffff&&dash_change.ink[row+200]==1);
 puts("Partial framebuffer output matches full presentation across pills, menus, popups, and map changes; a failed band restores the full frame.");
 puts("Prepared overlays and Explore play at 20 Hz without dropping queued frames, with immediate input, camera and route interrupts.");
 puts("Dashboard lookahead, camera reversals, Trips, menu interrupts and allocation fallback passed.");
 puts("Frame renderer: 20 Hz transitions and steady HUD, 10 Hz live maps, whole-UI 5 Hz calculation cap, routing budget, clean background yields, independent Explore and debug-only profiles passed.");
}
