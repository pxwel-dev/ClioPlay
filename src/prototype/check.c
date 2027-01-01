#include "runtime.c"
#include <assert.h>
static FILE*motion;
static void frames(int n){
 for(int i=0;i<n;i++){em_clock_offset+=40;demo_frame();
  if(dash_stack.ready){assert(dash_stack.media>=0);assert(dash_stack.media<=DASH_MEDIA_H);}
  if(motion)fwrite(display_fb,1,sizeof(display_fb),motion);}
}
static void capture(const char*name){
 char path[128];snprintf(path,sizeof(path),"%s.raw",name);FILE*f=fopen(path,"wb");
 fwrite(display_fb,1,sizeof(display_fb),f);fclose(f);
 if(sheet_page==P_PAIR||qr_pill_active==1){
  snprintf(path,sizeof(path),"%s.payload",name);
  f=fopen(path,"wb");assert(f);fputs(sheet_page==P_PAIR?qr_connect_url:qr_pill_frame_text,f);fclose(f);
 }
 fprintf(stderr,"%s page=%d focus=%d route=%d points=%d modal=%d speed=%d status=%d gps=%d card=%d\n",
  name,sheet_page,sheet_focus,route_status,route_n,modal,em_speed,hud_tween[HC_STATUS].target.kind,gps.fix,dash_active_card());
}
static void snap(const char*name){frames(13);capture(name);}
static void key(int code){demo_key(code);frames(3);}
/* The handset is polled on model ticks, independently of UI frames.
 * Sample the actual transition even when the reply arrives a tick later. */
static void dial_from_list(void){
 int height=dash_stack.media;
 assert(height>0&&handset.state==CALL_IDLE);
 demo_key(K_ENTER);
 for(int i=0;i<10;i++){
  frames(1);
  if(handset.state==CALL_DIAL&&dash_change.active&&dash_change.reveal_y&&
     dash_stack.media>0&&dash_stack.media<height)return;
 }
 assert(0&&"missing contact reveal and player retraction");
}
static void trip_transition(int opening){
 struct HudBox clock=dash_clock_box();
 demo_key(K_MAP);int samples=0,levels=0;
 int last=freecam_frame_from_zoom_q8;
 /* A live recalculation can supply a new overview after the initial
  * departure. Verify the same time bound for each distinct camera move. */
 u32 serial=freecam_anim_serial;
 int age=0;
 for(int i=0;i<56&&(i<16||freecam_transition_active());i++){
  frames(1);
  if(serial!=freecam_anim_serial){
   fprintf(stderr,"Camera retargeted at tick %d, tilt %d, route %d\n",i,map_tilt_q8,route_status);
   serial=freecam_anim_serial;age=0;
  }
  assert(++age<=28);
  if(!dash_expanded&&!hud_box_eq(clock,dash_presented_clock)){
   fprintf(stderr,"clock mismatch open=%d step=%d side=%d tilt=%d shown=%d,%d %dx%d expected=%d,%d %dx%d\n",opening,i,dash_motion.side,map_tilt_q8,dash_presented_clock.x,dash_presented_clock.y,dash_presented_clock.w,dash_presented_clock.h,clock.x,clock.y,clock.w,clock.h);
   assert(hud_box_eq(clock,dash_presented_clock));
  }
  assert(hud_box_eq(clock,dash_clock_box()));
  if(i==2)capture(pref.map_right?(opening?"opening-left":"closing-left"):(opening?"opening":"closing"));
  if(!freecam_transition_active())continue;
  int x,y;display_car_screen_xy(freecam_render_zoom(active_zoom()),&x,&y);
  if(freecam_frame_zoom_q8!=last)levels++;
  last=freecam_frame_zoom_q8;
  fprintf(stderr,"Trip tilt=%d, marker=(%d,%d)\n",map_tilt_q8,x,y);
  assert(x>=0&&x<W&&y>=0&&y<H);samples++;
 }
 assert(samples>=3&&!freecam_transition_active());
 if(freecam_frame_from_zoom_q8!=freecam_frame_zoom_q8)assert(levels>=2);
}
static void editor(int page,const char*name){
 if(page==P_SET_MAP||page==P_SET_COLOURS){appearance_begin_edit();if(page==P_SET_MAP)appearance_edit_role=MP_LAND;}
 menu_open(page,0,hud_now_ms());snap(name);
 assert(sheet_page==page);menu_close(hud_now_ms());frames(10);
}
/* Synthetic row numbers catch destructive in-place copies in either
 * direction and verify both the widget and the shorter companion motion. */
static void verify_slide(void){
 for(int dir=-1;dir<=1;dir+=2)for(int small=0;small<2;small++){
  int h=small?DASH_MEDIA_H:DASH_BODY_H,w=DASH_MAX_COLUMN;
  dash_slide.h=h;dash_slide.w=w;dash_slide.x=W-w-6;dash_slide.y=H-h-6;
  dash_slide.at=0;dash_slide.ms=300;dash_slide.dir=dir;dash_slide.active=1;
  for(int ms=0;ms<300;ms+=15){
   u8 rows[H]={0};
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    dash_slide.previous[y*w+x]=(u16)(1+y);
    display_fb[(dash_slide.y+y)*W+dash_slide.x+x]=(u16)(1000+y);
   }
   dash_slide_paint(ms,rows);
   int span=h,dy=(span*frame_ease(ms,300)+128)>>8;
   for(int y=0;y<h;y++){
    int i=y+dir*dy,j=i-dir*span;
    int expected=i>=0&&i<h?1+i:j>=0&&j<h?1000+j:0;
    assert(rows[dash_slide.y+y]);
    if(expected)for(int x=0;x<w;x++)assert(display_fb[(dash_slide.y+y)*W+dash_slide.x+x]==expected);
   }
  }
 }
 dash_slide_reset();
}
static void check_full(void){
 assert(dash_expanded&&!dash_motion.side&&drive_cy==184);
 assert(dash_presented_clock.h==(dash_journey()?DASH_FULL_H+DASH_FULL_JOURNEY_H:DASH_FULL_H));
}
static void verify_panel_geometry(void){
 int cases=0;
 for(int wide=0;wide<2;wide++)for(int side=0;side<2;side++){
  int column=wide?DASH_WIDE:DASH_BALANCED;
  int boundary=column-DASH_MARGIN;
  struct HudBox deck=dash_drive_box(side?boundary:0,W-boundary,DASH_MARGIN);
  struct HudBox left=dash_half(deck,0),right=dash_half(deck,1);
  assert(left.x+left.w==right.x&&left.w==right.w&&left.y==right.y);
  assert(deck.y+deck.h==H-2*DASH_MARGIN);
  int saved_side=pref.map_right;pref.map_right=side;
  for(int t=0;t<=256;t++){
   int extent=hud_lerp(column,0,t);
   int pad=dash_map_seam(t),edge=extent-pad;
   struct HudBox base=dash_drive_box(side?edge:0,W-edge,pad);
   struct HudBox speed=base;speed.w=hud_lerp(deck.w/2,HUD_SIDE_W,t);
   struct HudBox turn=speed;turn.x=base.x+base.w-turn.w;
   speed=dash_slot(base,speed);turn=dash_slot(base,turn);
   assert(side?speed.x+speed.w==W-DASH_MARGIN-pad:speed.x==DASH_MARGIN+pad);
   assert(side?turn.x+turn.w<=speed.x:speed.x+speed.w<=turn.x);
   if(t==256)assert(side?turn.x==DASH_MARGIN:turn.x+turn.w==W-DASH_MARGIN);
  }
  /* Every intermediate sheet width and ETA height must use the same
   * widget text metrics, including the compact player and two-line title. */
  pref.wide_map=wide;
  for(int extent=column;extent<=DASH_MENU_W;extent++)for(int extra=0;extra<=DASH_JOURNEY_H;extra++){
   struct HudBox pose=hud_box(side?DASH_MARGIN:W-extent+DASH_MARGIN,DASH_BODY_Y+extra,extent-2*DASH_MARGIN,DASH_BODY_H-extra);
   for(int route=0;route<=1;route++)for(int k=0;k<=1;k++){
    dash_stack.route=route;dash_stack.target=k?DASH_MEDIA_H:0;
    struct HudBox text=dash_widget_content(pose,DASH_DOTS_H);
    assert(text.w==column-2*DASH_MARGIN&&text.x==(side?DASH_MARGIN:W-column+DASH_MARGIN));
    assert(text.h==DASH_BODY_H-route*DASH_JOURNEY_H-dash_media_space(dash_stack.target)-DASH_DOTS_H);
   }
  }
  dash_stack=(struct DashStack){0};pref.wide_map=0;
  pref.map_right=saved_side;
  for(int extra=0;extra<=DASH_JOURNEY_H;extra++)for(int h=0;h<=DASH_MEDIA_H;h++){
   struct HudBox body=hud_box(side?DASH_MARGIN:W-column+DASH_MARGIN,DASH_BODY_Y+extra,column-2*DASH_MARGIN,DASH_BODY_H-extra);
   struct DashPanels p=dash_panels(body,h);
   assert(p.widget.y==body.y&&p.widget.h>=116);
   assert(p.media.y+p.media.h==H-DASH_MARGIN);
   assert(p.media.y-p.widget.y-p.widget.h==(h<DASH_GAP?h:DASH_GAP));
   assert(side?p.widget.x+p.widget.w+2*DASH_MARGIN==deck.x:deck.x+deck.w+2*DASH_MARGIN==p.widget.x);
   cases++;
  }
 }
 fprintf(stderr,"Panel heights and mirrored driving halves checked in %d layouts\n",cases);
}

int main(void){
 verify_panel_geometry();
 verify_slide();
 demo_init(1);assert(mapok&&routeok);frames(120);
 if(modal==MOD_INTELLIGENCE_NOTICE){snap("welcome");key(K_ENTER);}
 frames(110);snap("start");assert(dash_available(s_now_ms())&&dash_active_card()==DASH_CARD_GPS);

 /* Exercise the actual Trips → Explore controls, including cancellation. */
 key(K_MAP);frames(35);assert(rp_mode==RP_MODE_IDLE);
 for(int i=0;i<RP_IDLE_COUNT&&rp_idle_focus!=RP_IDLE_EXPLORE;i++)key(K_RIGHT);
 assert(rp_idle_focus==RP_IDLE_EXPLORE);frames(10);
 motion=fopen("prompt.rgb565","wb");frames(6);
 key(K_ENTER);frames(18);assert(rp_mode==RP_MODE_EXPLORE);
 key(K_LEFT);frames(12);key(K_ENTER);frames(23);capture("prompt");
 assert(!modal&&!popup.key&&rp_explore_confirm&&rp_dock_pose(hud_now_ms()).h==RP_DOCK_HEIGHT);
 key(K_RIGHT);frames(12);assert(rp_explore_focus==1);
 key(K_ENTER);frames(16);assert(!rp_explore_confirm&&rp_active&&!trip.active);
 fclose(motion);motion=0;key(K_MAP);frames(35);assert(!rp_active&&!freecam);

 /* Media transport controls & rotary knob with Reverse knob check. */
 key(K_ENTER);assert(!btui.playing);key(K_ENTER);assert(btui.playing);
 key(K_ROTCW);assert(song==1&&!dash_pages[0]);
 pref.reverse_knob=1;key(K_ROTCW);assert(!song);pref.reverse_knob=0;
 key(K_RIGHT);assert(song==1);key(K_LEFT);assert(song==0);key(K_DOWN);snap("gps-card");assert(dash_pages[0]);key(K_UP);frames(12);
 key(K_RIGHT);key(K_RIGHT);snap("long");assert(dash_stack.media==DASH_MEDIA_H);key(K_RIGHT);frames(8);snap("radio");assert(!hud_playback.valid);key(K_RIGHT);

 motion=fopen("widgets.rgb565","wb");assert(motion);frames(10);key(K_SR);assert(pref.dash_card==DASH_CARD_WEATHER&&dash_slide.active);snap("weather-card");assert(!dash_slide.active&&forecast_panel.slot[5].valid);
 key(K_SR);assert(pref.dash_card==DASH_CARD_NAV);snap("go-card");
 key(K_SR);assert(pref.dash_card==DASH_CARD_INTEL);snap("intel-idle");
 key(K_DOWN);snap("intel-profile");assert(dash_pages[DASH_CARD_INTEL]==1);key(K_UP);frames(8);
 key(K_SR);assert(pref.dash_card==DASH_CARD_TRIP);snap("trip-card");
 key(K_SR);assert(dash_active_card()==DASH_CARD_DYNAMICS);snap("driving-dynamics");
 key(K_SR);assert(pref.dash_card==DASH_CARD_NEARBY&&dash_nearby_cat==0);snap("nearby-card");
 key(K_SR);assert(dash_nearby_cat==1&&!dash_nearby_sel);snap("parking-card");
 assert(nearby_count>1);
 key(K_ROTCW);assert(dash_nearby_sel==1&&!song);
 key(K_ROTCCW);assert(!dash_nearby_sel&&!song);
 key(K_RIGHT);assert(song==1&&dash_nearby_cat==1);key(K_LEFT);assert(!song);
 key(K_SR);assert(dash_nearby_cat==2);snap("hospital-card");
 key(K_SR);assert(pref.dash_card==DASH_CARD_PHONE);snap("phone-card");
 key(K_SR);assert(dash_active_card()==DASH_CARD_PHONE&&dash_phone_recent());snap("recents-card");
 key(K_SR);assert(pref.dash_card==DASH_CARD_GPS);frames(14);fclose(motion);motion=0;
 key(K_SR);frames(12);key(K_ROTCW);assert(song==1&&!dash_pages[1]);
 key(K_ROTCCW);assert(!song);key(K_ESC);frames(14);assert(!dash_slide.active&&dash_active_card()==DASH_CARD_GPS);

 /* BACK toggles between the two dashboard views. */
 int split_cx=(W-dash_panel_width()+DASH_MARGIN)/2;
 frames(15);assert(drive_cx==split_cx&&drive_cy==dash_target_y(dash_motion.side));
 key(K_BACK);frames(15);assert(dash_expanded&&drive_cx==240);snap("full");check_full();
 assert(dash_presented_clock.w==(dash_card(HC_CLOCK)->detail[0]?DASH_FULL_WEATHER:80)&&dash_presented_clock.h==DASH_FULL_H);
 motion=fopen("transport.rgb565","wb");frames(6);
 key(K_RIGHT);snap("full-track");assert(song==1&&dash_expanded&&streq(dash_corner.item.notice.title,btui.title));
 key(K_ENTER);snap("full-pause");assert(!btui.playing&&streq(dash_corner.item.notice.title,"Paused"));
 key(K_ENTER);snap("full-play");assert(btui.playing&&streq(dash_corner.item.notice.title,"Playing"));
 key(K_LEFT);snap("full-previous");assert(!song&&dash_expanded&&streq(dash_corner.item.notice.title,btui.title));
 fclose(motion);motion=0;
 /* Replay a complete name lifetime on the real free-driving map. */
 motion=fopen("street.rgb565","wb");frames(5);
 assert(gps.fix&&roadctx.valid&&roadctx.street[0]);
 hud_last_road[0]=0;render_background_dirty=1;
 int entering=0,leaving=0;
 for(int i=0;i<16;i++){frames(1);if(dash_presented_road.a>0&&dash_presented_road.a<256)entering++;}
 assert(entering&&dash_presented_road.a==256);capture("street");
 hud_road_at=hud_now_ms()-HUD_ROAD_NAME_MS;render_background_dirty=1;
 for(int i=0;i<16;i++){frames(1);if(dash_presented_road.a>0&&dash_presented_road.a<256)leaving++;}
 assert(leaving&&!dash_presented_road.a);fclose(motion);motion=0;
 key(K_UP);frames(15);assert(!dash_expanded&&drive_cx==split_cx&&!dash_pages[0]);
 for(int i=0;i<DASH_CARD_COUNT+NEARBY_CAT_COUNT&&dash_active_card()!=DASH_CARD_PHONE;i++)key(K_SR);
 frames(12);assert(dash_active_card()==DASH_CARD_PHONE);
 int saved_contact=contact_index;
 for(int dir=0;dir<2;dir++){
  key(K_BACK);frames(12);assert(dash_expanded);
  key(dir?K_SR:K_ESC);frames(12);
  assert(!dash_expanded&&dash_active_card()==DASH_CARD_PHONE&&contact_index==saved_contact);
 }
 key(K_BACK);frames(14);key(K_ROTCW);assert(song==1&&contact_index==saved_contact&&dash_expanded);
 key(K_ROTCCW);assert(!song&&dash_expanded);
 key(K_DOWN);frames(14);assert(!dash_expanded&&contact_index==saved_contact&&dash_active_card()==DASH_CARD_PHONE);
 key(K_SR);key(K_SR);frames(12);assert(dash_active_card()==DASH_CARD_GPS);

 motion=fopen("sources.rgb565","wb");assert(motion);frames(6);
 key(310);snap("fm");assert(!bt_source_selected()&&!dash_stack.media&&reading_present(btui.title));
 assert(dash_corner.to&&streq(dash_corner.item.notice.tag,"FM")&&streq(dash_corner.item.notice.title,"City FM  98.6"));
 frames(120);assert(!dash_stack.media&&!dash_corner.to);capture("fm-settled");
 key(K_SR);snap("weather-tall");
 for(int i=0;i<DASH_CARD_COUNT+NEARBY_CAT_COUNT&&dash_active_card()!=DASH_CARD_PHONE;i++)key(K_SR);
 snap("phone-tall");
 key(K_SR);snap("recents-tall");key(K_SR);frames(12);
 assert(dash_active_card()==DASH_CARD_GPS&&!dash_stack.media);
 key(310);snap("mw");assert(streq(dash_corner.item.notice.tag,"MW")&&streq(dash_corner.item.notice.title,"693 kHz")&&!dash_stack.media);
 key(310);snap("lw");assert(streq(dash_corner.item.notice.tag,"LW")&&streq(dash_corner.item.notice.title,"198 kHz")&&!dash_stack.media);
 key(310);snap("aux");assert(streq(af.band,"AUX")&&streq(dash_corner.item.notice.title,"AUX")&&!dash_stack.media);
 key(310);snap("no-metadata");assert(bt_controls_available()&&!dash_metadata()&&!dash_stack.media);
 key(310);snap("player");assert(dash_metadata()&&dash_stack.media==DASH_MEDIA_H);
 fclose(motion);motion=fopen("reconnect.rgb565","wb");assert(motion);frames(6);
 hud_pulse(&hud_source,HUD_TRACK,4200);frames(2);
 assert(!dash_corner.to);
 key(K_ENTER);snap("paused");assert(!btui.playing&&dash_stack.media==DASH_MEDIA_H&&!dash_corner.to);
 frames(65);assert(!dash_corner.to&&dash_stack.media&&dash_metadata());
 bt_parse_meta_line("LINK=1");frames(12);assert(!dash_stack.media);
 bt_parse_meta_line("LINK=0");frames(12);assert(dash_stack.media);
 hud_pulse(&hud_source,HUD_TRACK,4200);frames(10);
 assert(!dash_corner.to&&dash_stack.media);
 key(K_ENTER);frames(12);assert(btui.playing&&!dash_corner.to);
 key(K_ESC);frames(12);assert(dash_active_card()==DASH_CARD_PHONE&&dash_phone_recent());
 key(306);snap("disconnected");assert(!btui.connected&&!dash_stack.media);
 assert(dash_dock_count()==7&&!dash_recents_visible()&&dash_active_card()==DASH_CARD_GPS);
 key(K_ESC);assert(dash_slide.dir==-1);frames(10);assert(dash_active_card()==DASH_CARD_NEARBY);
 key(K_SR);assert(dash_slide.dir==1);frames(10);assert(dash_active_card()==DASH_CARD_GPS);
 key(306);snap("reconnected");assert(btui.connected&&!btui.playing&&dash_stack.media==DASH_MEDIA_H);
 assert(dash_dock_count()==8&&dash_active_card()==DASH_CARD_GPS);
 key(K_ENTER);frames(12);assert(dash_stack.media==DASH_MEDIA_H);
 fclose(motion);motion=0;frames(230);

 /* A rapid double BACK opens the instruments, then one press restores Split. */
 key(K_BACK);int halfway=drive_cx;key(K_BACK);assert(drive_cx<=halfway);
 frames(15);assert(drive_cx==split_cx&&!dash_expanded&&deck_view.only);
 key(K_BACK);frames(14);assert(!deck_view.only&&!dash_expanded);

 /* Notices keep both widgets and clock intact. */
 assert(dash_stack.media==DASH_MEDIA_H);
 struct HudBox before=dash_presented_clock;
 motion=fopen("notice.rgb565","wb");assert(motion);frames(10);
 hud_queue_notice("Emulator Link",HUD_INFO,"Message preview");snap("message");
 assert(dash_available(hud_now_ms())&&drive_cx==split_cx);
 assert(dash_card(HC_STATUS)->flags&HUD_MSG_TITLE);
 assert(dash_stack.media==DASH_MEDIA_H&&!dash_slide.active);
 assert(dash_corner.to==DASH_TOP_H+DASH_GAP);
 struct HudBox status=dash_notice_pose(&dash_corner.item,hud_now_ms());
 assert(status.x==DASH_MARGIN&&status.y==before.y&&status.x+status.w+DASH_GAP<=before.x);
 assert(hud_box_eq(before,dash_presented_clock)&&dash_card(HC_CLOCK)->kind);
 frames(118);assert(dash_card(HC_STATUS)->kind==HUD_NONE&&!dash_corner.active&&!dash_corner.to);fclose(motion);motion=0;

 /* A message and the independent volume readout share one surface. */
 audio_source_live=1;copystr(af.band,sizeof(af.band),"CD");
 set_volume(18);hud_bt_notice("Phone connected");
 hud_queue_notice("Waiting",HUD_INFO,"After volume");snap("volume");
 assert(dash_available(hud_now_ms())&&dash_corner.to&&hud_event_visible<0);
 assert(dash_corner.item.notice.message&&dash_corner.to==DASH_TOP_H+DASH_GAP);
 assert(dash_corner.volume_to&&streq(dash_corner.volume,"VOL 18"));
 frames(65);assert(dash_corner.item.notice.message);
 frames(120);assert(!dash_corner.to);
 audio_source_live=0;af.band[0]=0;

 /* Standalone native call flow: Ring -> Answer -> Minimize -> Restore -> Actions -> End. */
 key(308);snap("ring");assert(handset.state==CALL_RING&&dash_active_card()==DASH_CARD_PHONE);
 key(K_ENTER);snap("active");assert(handset.state==CALL_ACTIVE);
 char clock[10];gps_time_text(clock,sizeof(clock));
 assert(dash_notice_blocked());
 hud_queue_notice("Queued message",HUD_INFO,"After the call");frames(12);assert(hud_event_visible<0);
 assert(slen(clock)==8&&clock[2]==':'&&clock[5]==':');
 motion=fopen("call-map.rgb565","wb");frames(5);
 key(K_BACK);snap("call-map");
 assert(dash_expanded&&!dash_call_minimized&&!dash_motion.side&&handset.state==CALL_ACTIVE);
 assert(dash_corner.to&&starts(dash_corner.item.notice.title,"In call"));
 key(K_BACK);snap("call-return");assert(!dash_expanded&&dash_phone_overlay()&&!dash_call_minimized);
 fclose(motion);motion=0;
 key(K_SR);frames(15);capture("queued");assert(hud_event_visible>=0);frames(115);snap("call-minimized");assert(dash_call_minimized&&dash_active_card()!=DASH_CARD_PHONE);
 key(K_SR);
 for(int i=0;i<DASH_CARD_COUNT+NEARBY_CAT_COUNT&&dash_active_card()!=DASH_CARD_PHONE;i++)key(K_SR);
 frames(12);assert(!dash_call_minimized);
 key(K_ENTER);snap("actions");assert(call_actions);
 key(K_ROTCW);key(K_ROTCW);key(K_ENTER);assert(handset.state==CALL_IDLE);frames(20);
 pref.dash_card=DASH_CARD_GPS;

 /* The host answers only the local request file, including outgoing calls. */
 pref.dash_card=DASH_CARD_PHONE;frames(18);assert(handset.state==CALL_IDLE&&dash_phone_count(0)>=2);
 key(K_ROTCW);assert(contact_index==1);pref.reverse_knob=1;key(K_ROTCW);assert(!contact_index);
 pref.reverse_knob=0;key(K_DOWN);assert(contact_index==1);
 motion=fopen("calls.rgb565","wb");frames(10);dial_from_list();
 snap("dialling");assert(handset.state==CALL_DIAL);
 frames(32);assert(handset.state==CALL_ACTIVE);key(308);frames(16);assert(handset.state==CALL_IDLE);
 key(K_SR);frames(12);assert(dash_recents_visible()&&dash_phone_count(1)>=2);
 key(K_ROTCW);assert(recent_index==1);frames(12);dial_from_list();snap("recent-dial");
 assert(handset.state==CALL_DIAL&&streq(handset.number,recent_calls[1].number));
 key(308);frames(16);assert(handset.state==CALL_IDLE);
 pref.dash_card=DASH_CARD_GPS;frames(12);

 fclose(motion);motion=0;
 /* Route Preview unified clock alignment check: Map Left (clock RIGHT, rp_pill LEFT). */
 motion=fopen("hub.rgb565","wb");
 key(K_MAP);frames(55);capture("hub");assert(rp_active);
 int mode=rp_mode;
 fclose(motion);motion=fopen("preview-status.rgb565","wb");
 audio_source_live=1;copystr(af.band,sizeof(af.band),"CD");
 hud_pulse(&hud_source,HUD_TRACK,BT_TRACK_MS);snap("hub-track");
 assert(rp_active&&dash_corner.to&&dash_corner.item.notice.media);
 set_volume(21);frames(9);capture("hub-stack");
 assert(dash_corner.volume_to&&dash_corner.item.key==DN_SOURCE);
 assert(dash_corner.item.target.y==DASH_MARGIN&&dash_corner.item.target.h==DASH_TOP_H);
 demo_key(314);frames(2);assert(dash_corner.volume_change&&dash_notice_animating(hud_now_ms()));
 assert(streq(dash_corner.volume,"VOL 22"));
 frames(52);assert(!dash_corner.volume_to&&dash_corner.item.key==DN_SOURCE);
 key(308);frames(34);capture("hub-ring");
 assert(!rp_active&&!dash_expanded&&dash_active_card()==DASH_CARD_PHONE&&dash_phone_overlay()&&dash_corner.item.key!=DN_CALL);
 key(K_DOWN);key(K_ENTER);frames(18);assert(handset.state==CALL_IDLE&&!rp_active);
 key(K_MAP);frames(35);assert(rp_active&&rp_mode==mode);
 audio_source_live=0;af.band[0]=0;frames(45);
 fclose(motion);motion=fopen("trips-menu.rgb565","wb");
 key(K_MENU);snap("trips-settings");
 assert(sheet_page==P_SETTINGS&&!rp_active&&!dash_expanded&&dash_presented_clock.w==212);
 key(308);snap("menu-ring");
 assert(!sheet_page&&!rp_active&&!dash_expanded&&dash_active_card()==DASH_CARD_PHONE&&dash_phone_overlay());
 key(K_DOWN);key(K_ENTER);frames(18);assert(handset.state==CALL_IDLE&&!sheet_page);
 key(K_MENU);frames(15);assert(sheet_page==P_SETTINGS);
 key(K_MENU);frames(15);assert(!sheet_page&&!rp_active&&!dash_expanded&&dash_presented_clock.w==212);
 fclose(motion);motion=0;
 key(K_MAP);frames(35);assert(rp_active&&rp_mode==mode);
 struct HudBox dock=rp_dock_pose(hud_now_ms());struct RpMode1Layout L;rp_mode1_layout(dock,&L);
 struct HudBox explore_btn=L.btn[RP_IDLE_EXPLORE],more=L.btn[RP_IDLE_MORE];
 assert(L.div_x-3-explore_btn.x-explore_btn.w==8&&more.x-L.div_x-3==8&&dock.x+dock.w-more.x-more.w==8);
 {
  struct HudBox clk=dash_clock_box();
  int pl=0,pr=0;rp_pill_bounds(&pl,&pr);
  assert(clk.w==212&&clk.y==DASH_MARGIN&&clk.h==DASH_TOP_H&&clk.x>W/2);
  assert(pl==DASH_MARGIN&&pr==clk.x-DASH_GAP);
 }
 key(K_MAP);frames(18);assert(!rp_active);

 /* Active navigation route + camera + Trip card during route. */
 key(301);frames(253);assert(route_status==R_READY&&route_n>10&&em_speed>0);
 for(int i=0;i<50&&renderer.pending;i++){em_clock_offset+=10;demo_frame();}
 assert(!renderer.pending);capture("route");
 assert(dash_motion.y1==dash_target_y(dash_motion.side)&&dash_stack.extra==DASH_JOURNEY_H&&dash_stack.media==DASH_MEDIA_H);
 struct HudBox sign=dash_half(dash_drive_box(0,W-dash_column_width()+DASH_MARGIN,DASH_MARGIN),1);
 assert(dash_label_blocked(sign.x,sign.y-2,sign.x+20,sign.y+4));
 assert(sign.y==DASH_PILL_Y-DASH_MARGIN&&sign.x==split_cx);
 assert(DASH_PILL_Y==206&&DASH_BODY_Y==56&&DASH_BODY_H==210);
 FILE*map=fopen("underlay.raw","wb");assert(map);
 fwrite(*render_front,1,sizeof(*render_front),map);fclose(map);
 int changed=0;
 for(int y=0;y<H;y++)for(int x=W-dash_panel_width();x<W;x++)
  if((*render_front)[y*W+x]!=(*render_front)[W-1])changed++;
 assert(changed>200);
 motion=fopen("guidance.rgb565","wb");assert(motion);
 if(dash_card(HC_TURN_NEXT)->box.a){
  key(307);frames(8);capture("guidance-pair");
  assert(camera_visible&&dash_card(HC_ROAD)->kind);
  sample_camera=0;camera_clear();frames(10);
 }
 frames(6);key(302);snap("guidance-notice");
 assert(dash_corner.to==32+DASH_GAP&&dash_card(HC_TURN)->box.a&&dash_motion.y1==dash_target_y(dash_motion.side));
 for(int i=0;i<=dash_corner.to;i++){
  struct HudBox moving=dash_notice_pose(&dash_corner.item,dash_corner.item.at+i*DN_MOVE/dash_corner.to);
  assert(moving.y+moving.h<sign.y&&hud_box_eq(sign,dash_half(dash_drive_box(0,W-dash_column_width()+DASH_MARGIN,DASH_MARGIN),1)));
  assert(moving.x+moving.w+DASH_GAP<=dash_presented_clock.x);
 }
 frames(110);assert(!dash_corner.to);fclose(motion);motion=0;
 key(K_SR);snap("weather-active");assert(dash_active_card()==DASH_CARD_WEATHER);
 key(K_ESC);assert(dash_active_card()==DASH_CARD_GPS);

 /* Composite native signboard and lane masks onto the live route. */
 struct LgRecord record={.flags=LG_FLAG_LANES|LG_FLAG_SIGN,.tier=LG_TIER_MWAY,.lane_count=4,
  .lanes={LG_LANE_THRU,LG_LANE_THRU,LG_LANE_THRU|LG_LANE_SRIGHT,LG_LANE_SRIGHT}};
 copystr(record.shield_ref,sizeof(record.shield_ref),"M60");copystr(record.exit_ref,sizeof(record.exit_ref),"J12");
 copystr(record.dest,sizeof(record.dest),"Manchester / Salford");
 /* Hold at this junction until both the sign and alert have been shown. */
 int old_lg=lg_ok,old_speed=em_speed;em_follow=0;em_speed=0;em_gps();
 /* Let the last moving fix clear the tracking filter. Otherwise a turn
  * reached during the hold invalidates the fixture's manoeuvre index. */
 frames(24);
 lg_set_test_record(&record,LG_LANE_SRIGHT);
 snap("lanes");
 assert(lg_hud_cache.valid&&dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD&&dash_available(hud_now_ms()));
 motion=fopen("motorway.rgb565","wb");frames(6);key(307);snap("lanes-camera");
 assert(camera_visible&&dash_card(HC_ROAD)->kind&&dash_card(HC_ROAD)->kind!=HUD_ROAD_SIGNBOARD);
 assert(drive_cy+18<=DASH_PILL_Y-4-dash_alert_height()-4-LG_HUD_H);
 sample_camera=0;camera_clear();frames(14);
 assert(dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD);
 fclose(motion);motion=0;
 key(K_BACK);snap("lanes-full");assert(dash_expanded&&lg_hud_cache.valid);
 key(K_BACK);frames(14);lg_set_test_record(0,0);lg_ok=old_lg;em_speed=old_speed;em_follow=1;em_gps();frames(10);
 /* A call leaves the active route untouched, even from Full Map. */
 em_follow=0;em_speed=0;em_gps();key(K_BACK);frames(15);
 key(K_MAP);frames(40);assert(rp_active&&trip.active);
 motion=fopen("route-call.rgb565","wb");frames(6);
 set_volume(19);frames(8);assert(!dash_corner.to);
 key(308);frames(34);capture("route-ring");
 assert(!rp_active&&!freecam&&!dash_expanded&&trip.active&&route_status==R_READY&&dash_phone_overlay());
 key(K_DOWN);key(K_ENTER);frames(20);assert(handset.state==CALL_IDLE&&trip.active);
 fclose(motion);motion=0;em_follow=1;em_speed=old_speed;em_gps();
 /* Exercise the smallest panel in every selection. */
 key(K_RIGHT);key(K_RIGHT);frames(14);
 assert(dash_stack.media==DASH_MEDIA_H);
 motion=fopen("journey.rgb565","wb");
 capture("road-short");key(K_SR);snap("weather-short");key(K_SR);snap("journey-short");
 key(K_DOWN);frames(6);assert(!dash_pages[DASH_CARD_NAV]);
 key(K_SR);assert(dash_active_card()==DASH_CARD_INTEL);
 /* A segment boundary invalidates the previous ETA+ sample. Allow the
  * next model ticks to qualify the new route head before checking it. */
 for(int i=0;i<12&&!route_prediction(hud_now_ms()).personal;i++)frames(1);
 assert(route_prediction(hud_now_ms()).personal==1);
 snap("intel-route");frames(24);key(K_DOWN);snap("intel-breakdown");frames(24);assert(dash_pages[DASH_CARD_INTEL]==1);key(K_UP);frames(8);
 key(K_SR);snap("trip-short");key(K_SR);snap("dynamics-short");key(K_SR);snap("nearby-short");
 /* Clicking a POI during an active route opens the inline Add as stop / Route as new picker. */
 if(dash_nearby_row_count()>0){
  key(K_ENTER);snap("nearby-pick");assert(dash_nearby_pick&&dash_nearby_pick_sel==0);
  key(K_DOWN);snap("nearby-pick-new");assert(dash_nearby_pick&&dash_nearby_pick_sel==1);
  key(K_BACK);frames(8);assert(!dash_nearby_pick&&!dash_expanded);
 }
 key(K_SR);key(K_SR);key(K_SR);snap("phone-short");key(K_SR);snap("recents-short");key(K_SR);key(K_RIGHT);key(K_RIGHT);frames(15);
 assert(dash_active_card()==DASH_CARD_GPS&&dash_stack.media==DASH_MEDIA_H);

 fclose(motion);motion=0;
 /* Route Preview during active route (Map Left) and Map Right! */
 motion=fopen("motion.rgb565","wb");assert(motion);frames(15);
 key(K_BACK);snap("navigation");check_full();
 assert(dash_presented_clock.w==DASH_FULL_JOURNEY&&dash_presented_clock.h==DASH_FULL_H+DASH_FULL_JOURNEY_H);
 trip_transition(1);snap("full-trips");assert(rp_active&&dash_expanded);
 key(K_MENU);snap("route-settings");assert(sheet_page==P_SETTINGS&&!rp_active&&dash_expanded&&dash_presented_clock.w==212);
 key(K_BACK);frames(14);assert(!sheet_page&&!rp_active&&dash_expanded);
 trip_transition(1);trip_transition(0);frames(12);assert(!rp_active&&dash_expanded&&!dash_motion.side);
 key(K_BACK);frames(14);
 trip_transition(1);snap("preview");assert(rp_active);
 assert(rp_pill.target.x==DASH_MARGIN&&rp_pill.target.w==250&&rp_pill.target.h==44);
 assert(rp_pill.target.x+rp_pill.target.w+DASH_GAP==dash_presented_clock.x);
 for(int i=0;i<6&&!(rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);i++)key(K_RIGHT);
 key(K_ENTER);snap("itinerary");assert(rp_drawer_open);key(K_BACK);frames(10);
 trip_transition(0);frames(20);capture("resumed");assert(!rp_active);

 fclose(motion);motion=0;motion=fopen("menu.rgb565","wb");frames(6);key(K_MENU);assert(dash_presented_clock.w==212);snap("menu");assert(sheet_page==P_SETTINGS);
 menu_open(P_SET_HUD,0,hud_now_ms());
 assert(menu_count(P_SET_HUD)==3);
 for(int i=0;i<menu_count(P_SET_HUD);i++){int r=settings_row(P_SET_HUD,i);assert(r!=10&&r!=11);}
 menu_close(hud_now_ms());frames(3);assert(dash_presented_clock.w==212);frames(13);fclose(motion);motion=0;

 /* Display and Dashboard are adjacent entries in the root settings list. */
 key(K_MENU);key(302);key(307);snap("toast");assert(sheet_focus==0&&camera_visible&&dash_corner.to);
 assert(menu_count(P_SETTINGS)==4+settings_first_group());
 for(int i=0;i<settings_first_group();i++)key(K_DOWN);
 assert(streq(menu_group_label(sheet_focus),"Display"));
 key(K_DOWN);snap("settings-order");assert(streq(menu_group_label(sheet_focus),"Dashboard"));
 key(K_ENTER);snap("layout");assert(sheet_page==P_LAYOUT);
 key(K_RIGHT);assert(pref.map_right);snap("mirrored");
 key(K_DOWN);key(K_RIGHT);assert(pref.wide_map);
 assert(menu_count(P_LAYOUT)==8&&settings_row(P_LAYOUT,2)==LAYOUT_ARRIVAL&&settings_row(P_LAYOUT,3)==GLASS_LEVEL&&settings_row(P_LAYOUT,5)==LAYOUT_WIDGETS);
 snap("dashboard-settings");

 key(K_DOWN);key(K_RIGHT);assert(pref.dash_arrival==0);
 key(K_DOWN);assert(settings_row(P_LAYOUT,sheet_focus)==GLASS_LEVEL);
 key(K_DOWN);key(K_RIGHT);assert(pref.dash_motion==1);

 /* Persistence check. */
 save_prefs();
 pref.wide_map=pref.map_right=pref.dash_card=pref.dash_arrival=pref.dash_motion=0;
 load_prefs();
 assert(pref.map_right&&pref.wide_map&&pref.dash_card==DASH_CARD_GPS&&
        pref.dash_arrival==0&&pref.dash_motion==1);

 /* Reset confirmation check (No selected by default). */
 motion=fopen("confirm.rgb565","wb");frames(6);key(K_DOWN);assert(settings_row(P_LAYOUT,sheet_focus)==LAYOUT_WIDGETS);
 key(K_DOWN);assert(settings_row(P_LAYOUT,sheet_focus)==LAYOUT_MEDIA&&!pref.dash_media_status);
 key(K_ENTER);snap("now-playing-setting");assert(pref.dash_media_status);
 save_prefs();pref.dash_media_status=0;load_prefs();assert(pref.dash_media_status);
 key(K_LEFT);assert(!pref.dash_media_status);
 key(K_DOWN);key(K_ENTER);snap("reset");assert(sheet_page==P_CONFIRM&&sheet_focus==1);
 key(K_LEFT);frames(5);assert(!sheet_focus);key(K_RIGHT);frames(5);assert(sheet_focus==1);
 key(K_ENTER);assert(sheet_page==P_LAYOUT&&pref.map_right);frames(14);fclose(motion);motion=0;
 key(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==settings_first_group()+1);key(K_BACK);frames(130);assert(!camera_visible&&!dash_card(HC_ROAD)->kind);

 /* Route Preview with Map Right: clock MUST stay on LEFT, rp_pill on RIGHT! */
 pref.dash_card=DASH_CARD_GPS;frames(15);
 motion=fopen("mirrored.rgb565","wb");assert(motion);snap("wide");
 assert(drive_cx==(W+dash_panel_width()-DASH_MARGIN)/2);
 trip_transition(1);frames(15);snap("preview-mirrored");assert(rp_active);
 {
  struct HudBox clk=dash_clock_box();
  int pl=0,pr=0;rp_pill_bounds(&pl,&pr);
  assert(clk.w==182&&clk.x==DASH_MARGIN&&clk.y==DASH_MARGIN&&clk.h==DASH_TOP_H);
  assert(pl==clk.x+clk.w+DASH_GAP&&pr==W-DASH_MARGIN);
  assert(rp_pill.target.x==pl&&rp_pill.target.w==280&&rp_pill.target.h==44);
 }
 trip_transition(0);frames(20);assert(!rp_active);fclose(motion);motion=0;

 key(300);snap("day");
 motion=fopen("sides.rgb565","wb");frames(8);
 key(307);snap("camera-split");assert(camera_visible&&dash_card(HC_TURN)->box.a);
 key(K_BACK);frames(18);snap("camera-full");assert(camera_visible);check_full();
 assert(dash_presented_clock.x==DASH_MARGIN&&dash_presented_clock.w==DASH_FULL_JOURNEY);
 key(K_RIGHT);snap("navigation-track");
 assert(dash_corner.to&&dash_notice_pose(&dash_corner.item,hud_now_ms()).x>=DASH_MARGIN+DASH_FULL_JOURNEY+DASH_GAP);
 key(K_LEFT);
 pref.dash_arrival=1;frames(12);capture("right-eta");pref.dash_arrival=0;
 fclose(motion);motion=0;
 key(K_BACK);frames(20);
 hud_queue_notice("Emulator Link",HUD_INFO,"Message preview");snap("mirror-message");
 assert(dash_corner.to&&dash_notice_pose(&dash_corner.item,hud_now_ms()).x+dash_notice_pose(&dash_corner.item,hud_now_ms()).w==W-DASH_MARGIN);
 pref.map_right=0;pref.wide_map=0;pref.dash_card=0;
 key(301);frames(120);


 frames(12);snap("free-drive");assert(dash_clock_box().w==212);
 pref.dash_motion=2;key(K_SR);assert(!dash_slide.active);key(K_ESC);assert(!dash_slide.active);
 key(K_BACK);frames(5);assert(drive_cx==240&&!dash_motion.active);
 key(302);snap("full-notice");
 assert(!dash_corner.active&&dash_corner.to);check_full();
 frames(110);assert(!dash_corner.to);
 key(K_BACK);frames(5);assert(drive_cx==split_cx&&drive_cy==dash_target_y(dash_motion.side));pref.dash_motion=0;
 /* Docked personalisation editors & scrolling Navigation settings values. */
 editor(P_SET_MAP,"colours");editor(P_SET_COLOURS,"hud-colours");
 menu_open(P_SET_HISTORY,1,hud_now_ms());snap("nav-intel-settings");
 assert(sheet_page==P_SET_HISTORY);menu_close(hud_now_ms());frames(10);
 menu_open(P_GUIDANCE,2,hud_now_ms());snap("nav-guidance-settings");
 assert(sheet_page==P_GUIDANCE);menu_close(hud_now_ms());frames(10);
 motion=fopen("pairing.rgb565","wb");frames(6);menu_open(P_PHONE,0,hud_now_ms());frames(12);
 struct HudBox phone_box=dash_qr_box(256);
 int phone_cx=drive_cx;
 demo_key(K_ENTER);
 for(int i=0;i<16;i++){
  frames(1);
  assert(sheet_page==P_PAIR&&!menu_pair_connected&&dash_motion.side==-DASH_BALANCED);
  assert(drive_cx==phone_cx&&hud_box_eq(dash_qr_box(256),phone_box));
  assert(hud_box_eq(dash_presented_clock,dash_clock_box()));
 }
 capture("pair");
 key(306);frames(12);key(306);snap("connected");assert(menu_pair_connected);
 key(K_ENTER);menu_close(hud_now_ms());frames(12);key(K_ENTER);frames(10);fclose(motion);motion=0;
 editor(P_NAME,"keyboard");
 ts_last.valid=1;assert(ts_open(TS_REVIEW,hud_now_ms()));snap("summary");key(K_ENTER);frames(10);
 key(309);snap("sensor");
 assert(!lw_valid(hud_now_ms())&&!dash_card(HC_CLOCK)->kind&&!dash_card_enabled(DASH_CARD_WEATHER));
 /* Clock with neither weather nor vehicle temperature stays compact and centred. */
 car.tempok=0;snap("clock-notemp");
 assert(!dash_card(HC_CLOCK)->kind&&!dash_card(HC_CLOCK)->detail[0]);
 key(K_BACK);snap("full-notemp");
 assert(dash_expanded&&dash_presented_clock.w==80&&dash_presented_clock.h==DASH_FULL_H);
 key(K_BACK);frames(14);car.tempok=1;frames(10);
 key(303);snap("no-fix");assert(!gps.fix&&hud_event_visible<0&&dash_corner.to&&streq(dash_corner.item.notice.title,"Waiting for GPS"));key(303);
 key(309);snap("rain");assert(dash_card(HC_CLOCK)->kind==LW_COND_RAIN+1);
 key(309);snap("hourly");assert(forecast_panel.slot[5].valid);key(K_SR);snap("forecast");
 key(K_RIGHT);key(K_RIGHT);snap("compact-forecast");assert(dash_stack.media==DASH_MEDIA_H);
 /* The compact player leaves space for all six hours on the first page. */
 assert(dash_hours(&forecast_panel,0)&&dash_hours(&forecast_panel,3));
 key(K_DOWN);snap("forecast-hours");assert(!dash_pages[1]);key(K_UP);key(K_RIGHT);key(K_RIGHT);frames(12);
 key(310);snap("forecast-fm");key(K_ESC);snap("road-outlook");key(K_SR);key(310);key(310);key(310);key(310);key(310);frames(15);
 key(K_ESC);key(309);frames(12);
 /* Metadata is independent of transport state. Stale and placeholder
  * fields should not expand the card on the wrong source. */
 key(310);key(310);key(310);key(310);key(310);frames(12);
 copystr(btui.title,sizeof(btui.title),"--");copystr(btui.artist,sizeof(btui.artist),"  ");
 assert(!dash_metadata()&&!dash_stack.media);
 btui.playing=1;frames(15);
 fprintf(stderr,"Stream media=%d target=%d valid=%d source=%d batch=%u\n",dash_stack.media,dash_stack.target,hud_playback.valid,em_source,overlay.batch_count);
 assert(dash_stack.media==DASH_MEDIA_H&&!hud_playback.valid);capture("stream");
 btui.playing=0;frames(15);
 copystr(btui.artist,sizeof(btui.artist),"Northern Signals");
 frames(15);assert(dash_stack.media&&dash_metadata());
 btui.playing=1;frames(15);assert(dash_stack.media==DASH_MEDIA_H);capture("artist-only");
 btui.artist[0]=0;copystr(btui.album,sizeof(btui.album),"Tidal Patterns");
 assert(dash_metadata());key(310);frames(14);
 key(306);snap("offline");assert(!btui.connected);
 key(306);frames(90);assert(!btui.playing&&dash_metadata()&&dash_stack.media==DASH_MEDIA_H);key(K_ENTER);frames(15);
 key(305);assert(sheet_page==P_LAYOUT&&settings_row(sheet_page,0)==LAYOUT_SIDE);
 key(K_BACK);assert(sheet_page==P_SETTINGS&&sheet_focus==settings_first_group()+1);
 key(K_BACK);frames(15);assert(!sheet_page);
 motion=fopen("themes.rgb565","wb");
 for(int theme=0;theme<2;theme++)for(int night=0;night<2;night++){
  ap_preset(&appearance,theme?AP_CLIO_ORANGE:AP_LAGUNA);pref.theme=night?THEME_NIGHT:THEME_DAY;
  apply_palette(night);render_background_dirty=1;pref.dash_card=0;
  snap(theme?(night?"orange-night":"orange-day"):(night?"silver-night":"silver-day"));
  assert(dash_accent()==appearance_role(AP_ACCENT,C_CYAN));frames(18);
 }
 fclose(motion);motion=0;
 pref.map_right=1;frames(15);key(K_BACK);frames(14);
 motion=fopen("sync-full.rgb565","wb");frames(5);key(311);snap("sync-left");
 assert(qr_pill_presenting()&&dash_motion.side==DASH_BALANCED&&dash_qr_box(256).x==DASH_MARGIN);
 key(K_BACK);frames(14);assert(dash_expanded&&!dash_motion.side&&!qr_pill_active);
 fclose(motion);motion=0;
 key(K_BACK);frames(14);pref.map_right=0;frames(14);
 motion=fopen("sync.rgb565","wb");frames(6);assert(phone_qr_start(hud_now_ms()));snap("sync");
 assert(qr_pill_presenting()&&dash_qr_box(256).x==W-DASH_BALANCED+DASH_MARGIN);
 assert(phone_qr_command('A',1));snap("sync-next");
 for(int i=2;i<qr_pill_total;i++){
  char label[24];snprintf(label,sizeof(label),"sync-%02d",i);key(311);frames(7);
  assert(qr_pill_idx==i);capture(label);
 }
 key(311);snap("synced");assert(qr_pill_active==2);frames(26);assert(!qr_pill_active);fclose(motion);motion=0;
 key(312);frames(12);assert(ts_active&&ts_mode==TS_SHUTDOWN&&qr_pill_active==1);
 key(311);frames(8);assert(ts_scan_paused||qr_pill_active==2);
 key(312);frames(12);assert(!ts_active&&!qr_pill_active);
 /* Use a completed receipt so these captures exercise the real power paths. */
 for(int side=0;side<=1;side++){
  pref.map_right=side;pref.wide_map=side;pref.fast_wake=side;
  pref.theme=side?THEME_NIGHT:THEME_DAY;apply_palette(side);render_background_dirty=1;
  frames(14);
  ts_live.started=ts_live.history_committed=ts_live.cur.valid=1;
  ts_live.cur.dist_m=32890;ts_live.cur.dur_s=2440;
  ts_live.cur.avg_mph10=302;ts_live.cur.max_mph10=560;
  copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Old Trafford");
  motion=fopen(side?"suspend.rgb565":"shutdown.rgb565","wb");
  frames(4);assert(ts_open(TS_SHUTDOWN,hud_now_ms()));
  snap(side?"suspend":"shutdown");
  assert(dash_qr_box(256).w==DASH_BALANCED-2*DASH_MARGIN);
  assert(phone_qr_command('A',1));assert(!ts_service(hud_now_ms(),1));frames(6);
  assert(ts_scan_paused);assert(phone_qr_command('D',0));frames(5);
  assert(iabs32(dash_motion.side)==DASH_BALANCED);
  ts_close();frames(12);assert(iabs32(dash_motion.side)==dash_column_width());
  fclose(motion);motion=0;
 }
 /* Both intermediate stop arrival and destination arrival use status notifications, never modal takeovers. */
 clear_trip();trip.active=1;trip.count=2;trip.active_idx=0;
 trip.target[0].lat=car_lat();trip.target[0].lon=car_lon();
 trip.target[1].lat=5346320;trip.target[1].lon=-229100;gps.fix=1;gps.mph10=0;
 arrival_ticks=ARRIVAL_TICKS-1;trip_service();
 assert(trip.active&&trip.active_idx==1&&!trip.paused&&modal==MOD_NONE);
 frames(4);assert(streq(dash_corner.item.notice.title,"Arrived at stop"));
 clear_trip();trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0].lat=car_lat();trip.target[0].lon=car_lon();gps.fix=1;gps.mph10=0;
 arrival_ticks=ARRIVAL_TICKS-1;trip_service();
 assert(!trip.active&&modal==MOD_NONE);snap("arrival");
 assert(streq(dash_corner.item.notice.title,"Destination reached"));
 /* Reversing during a tab transition must not move focus into another
  * widget. The compact player must keep its geometry with UTF-8 metadata. */
 pref.dash_card=DASH_CARD_NEARBY;dash_select_category(0);frames(15);
 motion=fopen("tabs.rgb565","wb");frames(6);
 key(K_SR);key(K_ESC);frames(8);assert(dash_nearby_cat==0&&dash_active_card()==DASH_CARD_NEARBY);
 key(K_SR);frames(8);key(K_SR);frames(8);key(K_SR);snap("phone-wide");
 assert(dash_active_card()==DASH_CARD_PHONE&&!dash_phone_recent());
 const char*phone_tabs[]={"Favourites","Recents"};
 int edge[3],tabw=dash_column_width()-2*DASH_MARGIN-16-49;
 int face=dash_tab_edges(0,tabw,2,phone_tabs,edge);
 assert(edge[2]==tabw&&width(phone_tabs[0],face)<=edge[1]-4&&width(phone_tabs[1],face)<=tabw-edge[1]-4);
 key(K_SR);snap("recent-wide");assert(dash_phone_recent()&&dash_active_card()==DASH_CARD_PHONE);
 key(K_ESC);frames(8);key(K_ESC);frames(12);assert(dash_nearby_cat==NEARBY_CAT_HOSPITAL);
 fclose(motion);motion=0;
 copystr(btui.title,sizeof(btui.title),"Northern Lights – Live at the Riverside");
 copystr(btui.artist,sizeof(btui.artist),"Northern Signals · featuring Mira Vale");
 frames(16);assert(dash_stack.media==DASH_MEDIA_H&&!dash_stack.active);
 assert(dash_track.scroll&&streq(dash_track.first,btui.title)&&streq(dash_track.detail,btui.artist));
 motion=fopen("marquee.rgb565","wb");capture("long-artist");
 frames(65);capture("scrolling");frames(115);fclose(motion);motion=0;
 /* Two short events fit the same 44 px envelope, newest above older. */
 hud_status_notice("Route saved",HUD_SUCCESS);frames(10);
 hud_status_notice("Phone connected",HUD_INFO);frames(10);capture("two-updates");
 assert(dash_corner.to==DASH_TOP_H+DASH_GAP&&streq(dash_corner.item.notice.title,"Phone connected"));
 assert(streq(dash_corner.item.notice.detail,"Route saved"));
 frames(110);assert(!dash_corner.to);
 /* Same controls, one transient surface with no persistent player. */
 pref.dash_media_status=1;frames(16);assert(!dash_stack.media&&!dash_player_visible());
 motion=fopen("audio-stack.rgb565","wb");frames(6);
 key(310);snap("source-first");
 set_volume(17);frames(12);capture("source-stack");
 assert(dash_corner.volume_to&&dash_corner.item.key==DN_SOURCE);
 key(310);assert(dash_corner.item.key==DN_SOURCE&&dash_corner.item.change);
 frames(9);capture("source-swap");assert(dash_corner.volume_to);
 key(310);frames(10);key(310);frames(12);key(310);frames(10);key(310);frames(60);
 fclose(motion);motion=fopen("media-status.rgb565","wb");pref.dash_card=DASH_CARD_GPS;frames(5);
 key(K_RIGHT);snap("status-track");
 assert(dash_corner.item.notice.media==D_MEDIA_TRACK&&streq(dash_corner.item.notice.title,btui.title));
 assert(hud_source.until-hud_source.changed==BT_TRACK_MS);
 int open=dash_corner.to;
 key(K_RIGHT);key(K_RIGHT);key(K_LEFT);snap("status-skip");
 assert(dash_corner.to==open&&streq(dash_corner.item.notice.title,btui.title)&&!dash_stack.media);
 key(313);frames(8);capture("status-level");assert(dash_corner.volume_to&&dash_corner.item.notice.media);
 assert(dash_corner.item.target.h<=DASH_TOP_H&&dash_corner.item.target.w<=dash_corner_room());
 key(K_ENTER);snap("status-pause");assert(!btui.playing&&dash_corner.item.notice.media==D_MEDIA_PAUSE);
 assert(dash_transport.until-dash_transport.changed==BT_ACTION_MS);
 key(K_ENTER);snap("status-play");assert(btui.playing&&dash_corner.item.notice.media==D_MEDIA_PLAY);
 frames(53);assert(!dash_corner.to&&!dash_stack.media);
 btui.pos=btui.dur-1;music_at=s_now_ms()-1100;frames(16);
 assert(dash_corner.item.notice.media==D_MEDIA_TRACK);capture("status-auto");
 frames(109);assert(!dash_corner.to);fclose(motion);motion=0;
 pref.dash_media_status=0;frames(14);assert(dash_stack.media==DASH_MEDIA_H);

 for(int old=0;old<=4;old++){
  char setting[32];snprintf(setting,sizeof(setting),"dash_card=%d",old);
  parse_pref_line(setting);assert(pref.dash_card==(old==2?1:old==4?2:0));
 }
 demo_close();puts("Dashboard v" CLIOPLAY_VERSION " standalone checks passed.");
}
