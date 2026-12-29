/* Native verification of ClioPlay v4.0 Automatic Route Preview, CH Plateau
 * Route Alternatives, Flag-Preserving CH Avoid Preferences (Motorways / Tolls /
 * Ferries), Soft-Avoid Fallback, Legacy CPR2 cls==1 Fallback, Add-Stop Preview
 * & Undo, Inline Avoid Drawer, and Hands-Free Driving Auto-Start Countdown. */
#define HOST_TEST 1
#define main clio040_host_main
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void set_pos(s32 la,s32 lo,int mph10){
 gps.fix=1;gps.mph10=mph10;gps.course=90;gps.lat=la;gps.lon=lo;
 track_lat=la;track_lon=lo;track_valid=1;
 track_lat4=la*16;track_lon4=lo*16;track_q4_valid=1;
 display_course=90;display_course_valid=1;
}

static void finish_route_blocking(void){
 for(int i=0;i<20000&&route_status==R_CALC;i++)route_service_until(s_now_ms()+20u);
}

static u8 route_used_flags(void){
 u8 fl=0u;
 for(int i=route_head+1;i<route_n;i++){
  if(route_seg_arc[i]==ROUTE_NOARC)continue;
  if(!route_seg_m[i]&&!route_seg_cost[i])continue;
  struct CprBase b;
  if(route_read_base(route_seg_arc[i],&b)){
   fl|=(u8)(b.flags&CPR_ARC_AVOID_MASK);
   if(b.cls==1)fl|=CPR_ARC_HAS_MWAY;
  }
 }
 return fl;
}

static void test_unified_hub_and_smooth_transitions(void){
 u32 now=40000u;
 hud_capture_clock=1;hud_capture_ms=now;
 apply_palette(0);
 mapok=1;mh.minlvl=0;mh.maxlvl=6;
 mh.minlat=5400000;mh.maxlat=5600000;mh.minlon=-300000;mh.maxlon=-100000;
 hud_status_reset();hud_reset_animations();
 pref.avoid_motorways=0;pref.avoid_tolls=0;pref.avoid_ferries=0;
 pref.gps_hud=1;pref.lane_guidance=1;pref.top_swap=1;
 set_pos(5498000,-170000,350);
 gps.hour=13;gps.min=35;gps.sec=7;gps.sats=9;gps.hdop10=8;gps.alt_valid=1;gps.alt_dm=1200;
 car.tempok=1;car.temp=18;

 /* Seed a full driving scene with EVERY nav-mode pill active simultaneously:
  * - HC_SPEED (with confirmed speed limit)
  * - HC_ROAD (speed camera alert + draining progress bar)
  * - HC_TURN + HC_TURN_NEXT + lane arrows (3-lane guidance strip)
  * - HC_CLOCK (dashboard clock)
  * - HC_STATUS (ETA card) */
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5498000,-160000,"Airport"};
 route_status=hud_observed_route=R_READY;route_head=0;route_n=4;
 route_lat[0]=5498000;route_lon[0]=-170000;
 route_lat[1]=5499000;route_lon[1]=-166500;
 route_lat[2]=5499000;route_lon[2]=-163500;
 route_lat[3]=5498000;route_lon[3]=-160000;
 route_result_cost=1800;route_result_m=6600;
 nav_man_type=MAN_RIGHT;nav_man_idx=2;nav_man_m=280;nav_man_exit=0;
 nav_next_type=MAN_LEFT;nav_next_m=150;nav_next_exit=0;
 roadctx.valid=1;roadctx.speed=50;roadctx.speed_flags=2;copystr(roadctx.street,sizeof(roadctx.street),"Parkway");
 camera_visible=1;camera_current.kind=1;camera_current.id=42;camera_distance=300;camera_warn_span_m=600;
 struct LgRecord rec;memzero(&rec,sizeof(rec));
 rec.valid=1;rec.tier=LG_TIER_PRIMARY;rec.flags=LG_FLAG_LANES;rec.lane_count=3;
 rec.lanes[0]=LG_LANE_THRU;rec.lanes[1]=LG_LANE_THRU;rec.lanes[2]=LG_LANE_RIGHT;
 hud_reset_animations();
 lg_set_test_record(&rec,LG_LANE_RIGHT);
 hud_pulse_at(&hud_navigation,HUD_JOURNEY,now,4200);
 hud_prepare(7,now,1);hud_driver_prepare(now);hud_settle_for_capture(now+400u);
 now+=400u;hud_capture_ms=now;
 assert(hud_pose(&hud_tween[HC_CLOCK],now).h==DASH_TOP_H);
 assert(hud_pose(&hud_tween[HC_SPEED],now).a==256);
 assert(hud_pose(&hud_tween[HC_ROAD],now).a==256&&hud_camera_bar.valid);
 assert(hud_pose(&hud_tween[HC_TURN],now).a==256&&hud_pose(&hud_tween[HC_TURN_NEXT],now).a==256);
 assert(lg_hud_alpha_raw(now)==256&&lg_hud_cache.valid);
 assert(dash_journey());
 /* Up scrolls within the selected widget. Explore retains the same clock. */
 int pane_before=pref.dash_card;
 key_handle(K_UP);
 assert(!rp_active&&!freecam&&pref.dash_card==pane_before);
 pref.dash_card=pane_before;
 rp_open_explore_direct(now);
 assert(rp_active&&rp_mode==RP_MODE_EXPLORE&&freecam);
 hud_prepare(active_zoom(),now,1);hud_driver_prepare(now);rp_prepare(now);
 assert(hud_tween[HC_CLOCK].target.box.h==DASH_TOP_H);
 /* Mid-transition (now + 160 ms): every nav pill is partway through its smooth fade! */
 u32 mid=now+160u;
 struct HudBox clk_mid=hud_pose(&hud_tween[HC_CLOCK],mid);
 assert(clk_mid.h==DASH_TOP_H);
 assert(hud_pose(&hud_tween[HC_SPEED],mid).a>0&&hud_pose(&hud_tween[HC_SPEED],mid).a<256);
 assert(hud_pose(&hud_tween[HC_ROAD],mid).a>0&&hud_pose(&hud_tween[HC_ROAD],mid).a<256);
 assert(hud_camera_bar.valid); /* Camera bar stays intact while fading out! */
 assert(hud_pose(&hud_tween[HC_TURN],mid).a>0&&hud_pose(&hud_tween[HC_TURN],mid).a<256);
 assert(hud_pose(&hud_tween[HC_TURN_NEXT],mid).a>0&&hud_pose(&hud_tween[HC_TURN_NEXT],mid).a<256);
 assert(lg_hud_alpha_raw(mid)>0&&lg_hud_alpha_raw(mid)<256);
 assert(rp_pill.seen&&rp_pill.target.a);
 assert(rp_crosshair_alpha(mid)>0&&rp_crosshair_alpha(mid)<256);
 /* Render mid-transition frame cleanly with zero clip leaks. */
 fill(0,0,W,H,C_MAP_BG);hud_glass_background_changed();hud_glass_frame_begin();
 menu_paint(mid);hud_glass_frame_end();
 assert(clip_x==0&&clip_y==0&&clip_right==W&&clip_bottom==H&&hud_ink_alpha==16);
 /* At +320 ms: settled in Explore. */
 u32 end=now+360u;hud_capture_ms=end;
 hud_prepare(active_zoom(),end,1);hud_driver_prepare(end);rp_prepare(end);
 assert(hud_pose(&hud_tween[HC_CLOCK],end).h==DASH_TOP_H);
 assert(hud_pose(&hud_tween[HC_SPEED],end).a==0&&hud_pose(&hud_tween[HC_ROAD],end).a==0);
 assert(!hud_camera_bar.valid&&lg_hud_alpha_raw(end)==0);
 assert(rp_crosshair_alpha(end)==256&&streq(rp_pill.cur.seg[0].text,"Explore"));

 /* 2. Direct Explore -> Driving (MAP): smooth reverse transition of EVERY pill! */
 key_handle(K_MAP);
 assert(!rp_active&&!freecam);
 u32 exit_mid=end+160u;
 assert(hud_pose(&hud_tween[HC_CLOCK],exit_mid).h==DASH_TOP_H);
 assert(hud_pose(&hud_tween[HC_SPEED],exit_mid).a>0&&hud_pose(&hud_tween[HC_SPEED],exit_mid).a<256);
 assert(hud_pose(&hud_tween[HC_ROAD],exit_mid).a>0&&hud_pose(&hud_tween[HC_ROAD],exit_mid).a<256);
 assert(hud_pose(&hud_tween[HC_TURN],exit_mid).a>0&&hud_pose(&hud_tween[HC_TURN],exit_mid).a<256);
 assert(lg_hud_alpha_raw(exit_mid)>0&&lg_hud_alpha_raw(exit_mid)<256);
 fill(0,0,W,H,C_MAP_BG);hud_glass_background_changed();hud_glass_frame_begin();
 menu_paint(exit_mid);hud_glass_frame_end();
 u32 exit_end=end+400u;hud_capture_ms=exit_end;
 freecam_orientation_anim_update(exit_end);
 hud_prepare(active_zoom(),exit_end,1);hud_driver_prepare(exit_end);rp_prepare(exit_end);
 assert(hud_pose(&hud_tween[HC_CLOCK],exit_end).h==DASH_TOP_H);
 assert(hud_pose(&hud_tween[HC_SPEED],exit_end).a==256&&lg_hud_alpha_raw(exit_end)==256);

 /* 3. Mode 1 Idle Hub: drawers closed, horizontal drawer glide, place sub-popover,
  * Hub <-> Explore zero-tilt alignment, and MENU exit through Settings. */
 clear_trip();camera_clear();lg_set_test_record(0,0);pref.gps_hud=0;pref.top_swap=0;
 nrecents=0;nfaves=0;
 add_recent("Manchester Airport",5335370,-227490);
 add_fave_place("Home",5348080,-224260);
 now=exit_end+100u;hud_capture_ms=now;
 key_handle(K_MAP);rp_prepare(now);
 assert(rp_active&&rp_mode==RP_MODE_IDLE&&!rp_drawer_open&&freecam);
 assert(!rp_pill.cur.count);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 assert(map_tilt_q8==0);
 /* Open Recents drawer -> live pin framing & top pill shows place + dist + Recent. */
 key_handle(K_ENTER);assert(rp_drawer_open&&rp_drawer==RP_DRAWER_RECENTS&&rp_pin_valid);
 assert(streq(rp_pill.cur.seg[0].text,"Manchester Airport"));
 /* Smooth horizontal glide Right -> Favourites without closing drawer! */
 key_handle(K_RIGHT);assert(rp_drawer_open&&rp_drawer==RP_DRAWER_FAVES&&rp_drawer_rect_seen);
 assert(streq(rp_pill.cur.seg[0].text,"Home"));
 /* Press OK -> compact place sub-popover opens; BACK steps back 1 level to drawer. */
 key_handle(K_ENTER);assert(rp_sub_open&&rp_sub==RP_SUB_PLACE);
 key_handle(K_BACK);assert(!rp_sub_open&&rp_drawer_open&&rp_drawer==RP_DRAWER_FAVES);
 /* MENU from an open drawer exits Trips. A fresh MAP press opens a new hub. */
 int full=dash_expanded;
 key_handle(K_MENU);
 assert(sheet_page==P_SETTINGS&&!rp_active&&!freecam&&!rp_drawer_open);
 key_handle(K_MENU);
 assert(sheet_page==P_CLOSED&&!rp_active&&!freecam&&dash_expanded==full);
 hud_capture_ms+=600;freecam_orientation_anim_update(hud_capture_ms);
 key_handle(K_MAP);hud_capture_ms+=600;freecam_orientation_anim_update(hud_capture_ms);
 assert(rp_active&&rp_mode==RP_MODE_IDLE&&freecam);
 /* Select [ Explore ] from Idle Hub dock -> zero tilt reset (stays top-down)! */
 rp_idle_focus=RP_IDLE_EXPLORE;key_handle(K_ENTER);
 assert(rp_active&&rp_mode==RP_MODE_EXPLORE&&freecam&&map_tilt_q8==0);
 key_handle(K_BACK);assert(rp_active&&rp_mode==RP_MODE_IDLE&&freecam&&map_tilt_q8==0);
 key_handle(K_MAP);assert(!rp_active&&!freecam);
 rp_close();hud_capture_clock=0;
}

static void test_preview_ui_and_flows(void){
 u32 now=50000u;
 hud_capture_clock=1;hud_capture_ms=now;
 apply_palette(0);
 mapok=1;mh.minlvl=0;
 pref.avoid_motorways=0;pref.avoid_tolls=0;pref.avoid_ferries=0;
 pref.gps_hud=0;pref.top_swap=0;
 set_pos(5498000,-170000,0);

 /* Seed synthetic primary route + 2 alternatives + future multi-stop leg. */
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=2;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5498000,-160000,"City Centre"};
 trip.target[1]=(struct TripTarget){5499500,-155000,"Airport"};
 route_status=R_READY;route_head=0;route_n=4;
 route_lat[0]=5498000;route_lon[0]=-170000;route_seg_cost[0]=0;route_seg_m[0]=0;route_seg_arc[0]=ROUTE_NOARC;
 route_lat[1]=5499000;route_lon[1]=-166500;route_seg_cost[1]=600;route_seg_m[1]=2200;route_seg_arc[1]=ROUTE_NOARC;
 route_lat[2]=5499000;route_lon[2]=-163500;route_seg_cost[2]=600;route_seg_m[2]=2200;route_seg_arc[2]=ROUTE_NOARC;
 route_lat[3]=5498000;route_lon[3]=-160000;route_seg_cost[3]=600;route_seg_m[3]=2200;route_seg_arc[3]=ROUTE_NOARC;
 route_result_cost=1800;route_result_m=6600;

 /* Future Leg 1 cached in lavender. */
 trip_plan_reset();
 trip_future_lat[0]=5498000;trip_future_lon[0]=-160000;
 trip_future_lat[1]=5499500;trip_future_lon[1]=-155000;
 trip_future_used=2;
 trip_legs[1]=(struct TripLeg){TLEG_READY,5498000,-160000,5499500,-155000,1200,4500,0,2};

 rp_arm(RP_REASON_START,0);
 menu_open(P_SOURCE,0,now-320u);
 gps.hour=13;gps.min=35;
 hud_clock_prepare(now-320u);
 struct HudBox clock=hud_pose(&hud_tween[HC_CLOCK],now);
 assert(clock.a==256);
 rp_enter(now);
 assert(rp_active&&rp_mode==RP_MODE_ROUTE&&rp_count==1&&rp_selected==0&&freecam==1&&!rp_countdown_active);
 assert(!rp_show_confirm_button()&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);

 assert(!sheet_page&&menu_at==rp_entered_at&&rp_entered_at==now);
 assert(menu_pose(now).a>menu_pose(now+RP_ENTER_MS/2).a&&menu_pose(now+RP_ENTER_MS).a==0);
 struct HudBox dock_early=rp_dock_pose(now);
 struct HudBox dock_mid=rp_dock_pose(now+RP_ENTER_MS/2);
 struct HudBox dock_end=rp_dock_pose(now+RP_ENTER_MS);
 assert(!dock_early.a&&dock_early.y>dock_mid.y&&dock_mid.y>dock_end.y&&dock_mid.a>0&&dock_mid.a<256);
 assert(dock_end.a==256&&dock_end.y==RP_DOCK_Y&&dock_end.h==RP_DOCK_HEIGHT);
 assert(hud_box_eq(hud_pose(&hud_tween[HC_CLOCK],now+RP_ENTER_MS/2),clock));
 menu_presented_at=now+RP_ENTER_MS/2;
 assert(rp_overlay_animating(now+RP_ENTER_MS));
 menu_presented_at=now+RP_ENTER_MS;
 assert(!rp_overlay_animating(now+RP_ENTER_MS));

 /* Add a synthetic second route alternative diverging south, test rendering. */
 rp_alt[1]=rp_alt[0];
 rp_alt[1].cost_ds=2400;rp_alt[1].dist_m=7400;
 rp_alt[1].pt_lat[1]=5496500;rp_alt[1].pt_lat[2]=5496500;
 rp_alt[1].flags_used=0;
 rp_count=2;rp_focus_zone=RP_ZONE_ROUTES;
 rp_frame_camera();
 assert(freecam_anim_mode==FC_ANIM_FRAME_ROUTE);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));

 /* Active selected leg renders on top in normal route colour while non-selected
  * remaining legs persist underneath in purple (without stacking unselected alts). */
 fill(0,0,W,H,C_MAP_BG);
 int z=active_zoom();
 draw_route_overlay(z);
 rp_draw_overlay(now+RP_ENTER_MS);
 int px_sel=0,px_alt=0,px_fut=0;
 u16 alt_col=rgb(102,130,158);
 for(int y=0;y<H;y++){
  for(int x=0;x<W;x++){
   u16 c=fb[y*W+x];
   if(c==C_ROUTE)px_sel++;
   if(c==alt_col)px_alt++;
   if(c==C_ROUTE_FUTURE)px_fut++;
  }
 }
 assert(px_sel>80&&px_alt==0&&px_fut>20);

 /* Switching Leg 0 to Alt 1 (south) then moving Down to Leg 1 keeps Leg 0's
  * chosen Alt 1 persistently drawn in purple while Leg 1 renders in magenta
  * and the camera frames Leg 1. */
 assert(rp_key(K_RIGHT,now+50u)&&rp_focus_zone==RP_ZONE_ROUTES&&rp_selected==1);
 assert(freecam_anim_mode==FC_ANIM_FRAME_ROUTE);
 struct FreecamPose alt_mid=freecam_sample_pose(FREECAM_ORIENT_ANIM_MS/2,map_course());
 assert(alt_mid.lat!=freecam_frame_from_lat&&alt_mid.lat!=cam_lat);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 rp_fill_future_primary(&rp_future[1],1);
 assert(rp_key(K_DOWN,now+60u)&&rp_leg==1);
 struct FreecamPose leg_mid=freecam_sample_pose(FREECAM_ORIENT_ANIM_MS/2,map_course());
 assert(leg_mid.lon!=freecam_frame_from_lon&&leg_mid.lon!=cam_lon);
 assert(freecam_anim_mode==FC_ANIM_FRAME_ROUTE);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 assert(cam_lon>-161000&&cam_lon<-154000);
 int saved_zoom=freecam_zoom;
 freecam_zoom=z>1?z-1:z;
 int z_both=active_zoom();
 fill(0,0,W,H,C_MAP_BG);
 draw_route_overlay(z_both);
 int s0x,s0y,s1x,s1y,l1x,l1y;
 map_project_q8(5499000,-165000,z_both,&s0x,&s0y);s0x>>=8;s0y>>=8;
 map_project_q8(5496500,-165000,z_both,&s1x,&s1y);s1x>>=8;s1y>>=8;
 map_project_q8(5498750,-157500,z_both,&l1x,&l1y);l1x>>=8;l1y>>=8;
 int hit_alt0=0,hit_alt1_purple=0,hit_leg1_magenta=0;
 for(int dy=-3;dy<=3;dy++){
  for(int dx=-3;dx<=3;dx++){
   if(s0x+dx>=0&&s0x+dx<W&&s0y+dy>=0&&s0y+dy<H&&fb[(s0y+dy)*W+(s0x+dx)]!=C_MAP_BG)hit_alt0++;
   if(s1x+dx>=0&&s1x+dx<W&&s1y+dy>=0&&s1y+dy<H&&fb[(s1y+dy)*W+(s1x+dx)]==C_ROUTE_FUTURE)hit_alt1_purple++;
   if(l1x+dx>=0&&l1x+dx<W&&l1y+dy>=0&&l1y+dy<H&&fb[(l1y+dy)*W+(l1x+dx)]==C_ROUTE)hit_leg1_magenta++;
  }
 }
 assert(hit_alt0==0&&hit_alt1_purple>0&&hit_leg1_magenta>0);
 freecam_zoom=saved_zoom;
 rp_future[1].count=0;
 assert(rp_key(K_UP,now+70u)&&rp_leg==0&&rp_selected==1);
 assert(rp_key(K_LEFT,now+80u)&&rp_focus_zone==RP_ZONE_ROUTES&&rp_selected==0);

 /* Route alternatives retain a stable column opposite the clock. */
 assert(RP_DOCK_HEIGHT==43);
 assert(rp_focus_zone==RP_ZONE_ROUTES&&rp_selected==0);
 rp_prepare(now+RP_ENTER_MS);
 struct HudBox pill0=rp_pill_pose(now+RP_ENTER_MS+RP_PILL_POS_MS);
 assert(pill0.a==256&&pill0.x==DASH_MARGIN&&pill0.y==DASH_MARGIN&&pill0.h==DASH_TOP_H);
 assert(streq(rp_pill.cur.seg[0].text,"1/2")&&streq(rp_pill.cur.seg[1].text,"City Centre"));
 assert(streq(rp_pill.cur.seg[2].text,"Fastest"));
 u32 morph_at=now+RP_ENTER_MS+RP_PILL_POS_MS;
 assert(rp_key(K_RIGHT,morph_at)&&rp_focus_zone==RP_ZONE_ROUTES&&rp_selected==1);
 assert(rp_pill.cur.count==2&&rp_pill.target.w==pill0.w);
 struct HudBox pill_mid=rp_pill_pose(morph_at+RP_PILL_POS_MS/2);
 struct HudBox pill1=rp_pill_pose(morph_at+RP_PILL_POS_MS);
 assert(pill_mid.w==pill0.w&&pill_mid.w==pill1.w);
 assert(rp_overlay_animating(morph_at+RP_PILL_POS_MS/2));
 /* The preview mirrors with the dashboard. */
 pref.map_right=1;hud_clock_prepare(morph_at+RP_PILL_POS_MS);
 rp_prepare(morph_at+RP_PILL_POS_MS);
 assert(rp_pill.target.y==DASH_MARGIN&&rp_pill.target.x+rp_pill.target.w==W-DASH_MARGIN);
 pref.map_right=0;hud_clock_prepare(morph_at+RP_PILL_POS_MS);
 rp_prepare(morph_at+RP_PILL_POS_MS);

 /* Route tabs confirm directly. The dock wraps through Trip and Options. */
 assert(rp_key(K_RIGHT,now+120u)&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);
 assert(rp_key(K_RIGHT,now+130u)&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_OPTIONS);
 assert(!rp_show_confirm_button());
 assert(rp_key(K_RIGHT,now+140u)&&rp_focus_zone==RP_ZONE_ROUTES&&rp_selected==0);
 assert(rp_key(K_LEFT,now+160u)&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_OPTIONS);
 assert(rp_key(K_LEFT,now+180u)&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);

 /* Open Trip rising drawer: test 1-press Up wrap-around to always-pinned footer,
  * stop action sub-popover, and inline Cancel route? confirmation! */
 assert(rp_key(K_ENTER,now+200u)&&rp_drawer_open&&rp_drawer==RP_DRAWER_TRIP&&rp_drawer_focus==0);
 /* Up from Stop 0 reaches pinned footer [ + Add stop ] [ New ] [ Cancel ] in ONE press! */
 assert(rp_key(K_UP,now+210u)&&rp_drawer_focus==2&&rp_trip_footer_focus==0);
 assert(rp_key(K_LEFT,now+215u)&&rp_trip_footer_focus==2); /* Wraps to Cancel! */
 assert(rp_key(K_ENTER,now+220u)&&rp_sub_open&&rp_sub==RP_SUB_CANCEL&&rp_sub_focus==1); /* No pre-focused */
 assert(rp_key(K_ENTER,now+225u)&&!rp_sub_open&&trip.active); /* Declined cancel */
 /* Down wraps back to Stop 0; OK opens Stop action sub-popover (View leg / Remove stop). */
 assert(rp_key(K_DOWN,now+230u)&&rp_drawer_focus==0);
 assert(rp_key(K_ENTER,now+235u)&&rp_sub_open&&rp_sub==RP_SUB_STOP);
 assert(rp_key(K_BACK,now+240u)&&!rp_sub_open&&rp_drawer_open);
 assert(rp_key(K_BACK,now+245u)&&!rp_drawer_open&&rp_active);

 /* Open Options rising drawer after Trip finishes closing, toggle Avoid Motorways, verify recalculating pill & smooth close. */
 u32 opt_at=now+600u;
 assert(rp_key(K_RIGHT,opt_at-20u)&&rp_action_focus==RP_ACT_OPTIONS);
 assert(rp_key(K_ENTER,opt_at)&&rp_drawer_open==1&&rp_drawer==RP_DRAWER_OPTIONS&&rp_drawer_focus==0);
 struct HudBox early=rp_drawer_live_box(opt_at);
 struct HudBox mid=rp_drawer_live_box(opt_at+RP_DRAWER_MS/2);
 struct HudBox open=rp_drawer_live_box(opt_at+RP_DRAWER_MS);
 assert(!early.a&&mid.a>0&&mid.a<256&&open.a==256&&open.x+open.w<=W-RP_MARGIN);
 assert(rp_overlay_animating(opt_at+RP_DRAWER_MS/2));
 assert(rp_key(K_DOWN,opt_at+50u)&&rp_drawer_focus==1);
 assert(rp_key(K_UP,opt_at+100u)&&rp_drawer_focus==0);
 fill(0,0,W,H,C_MAP_BG);
 rp_draw_overlay(opt_at+120u);
 hud_capture_ms=opt_at+150u;
 assert(rp_key(K_ENTER,opt_at+150u)&&pref.avoid_motorways==1&&rp_recalc==1&&rp_drawer_open==1);
 assert(rp_loading()&&streq(route_loading_text(),"Calculating route")&&rp_pill.cur.count==2);
 struct HudBox before_back=rp_drawer_live_box(opt_at+200u);
 assert(rp_key(K_BACK,opt_at+200u)&&rp_drawer_open==0&&rp_active==1);
 assert(hud_box_eq(rp_drawer_live_box(opt_at+200u),before_back));
 assert(rp_drawer_live_box(opt_at+250u).a<before_back.a);
 assert(!rp_drawer_live_box(opt_at+200u+RP_DRAWER_MS).a);
 /* BACK leaves the new trip intact even while recalculating. */
 assert(rp_key(K_BACK,opt_at+250u)&&!rp_active&&trip.active&&trip_need_route);
 pref.avoid_motorways=0;

 /* Test Add-Stop Preview -> BACK restores previous trip intact! */
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5499500,-155000,"Original Dest"};
 struct TripState prev_trip=trip;
 assert(trip_add_stop("Coffee Stop",5498000,-160000));
 assert(trip.count==2&&strcmp(trip.target[0].name,"Coffee Stop")==0);
 route_status=R_READY;route_head=0;route_n=4;
 rp_prev_trip=prev_trip;
 rp_arm(RP_REASON_ADD_STOP,0);
 hud_capture_ms=now+1000u;rp_enter(hud_capture_ms);
 assert(rp_active&&rp_reason==RP_REASON_ADD_STOP);
 assert(rp_key(K_BACK,now+1100u)&&!rp_active);
 assert(trip.active&&trip.count==1&&strcmp(trip.target[0].name,"Original Dest")==0);

 /* Test Hands-Free 8s Auto-Start Countdown for phone-sent trip while moving. */
 set_pos(5498000,-170000,350); /* 35.0 mph */
 route_status=R_READY;route_head=0;route_n=4;
 rp_arm(RP_REASON_START,1);
 hud_capture_ms=now+2000u;rp_enter(hud_capture_ms);
 assert(rp_active&&rp_countdown_active&&rp_countdown_end==now+2000u+RP_AUTO_START_MS);
 rp_service(now+9900u);
 assert(rp_active&&rp_countdown_active);
 rp_service(now+10000u);
 assert(!rp_active&&!freecam&&trip.active);

 /* Any key press cancels countdown cleanly without leaving preview. */
 route_status=R_READY;route_head=0;route_n=4;
 rp_arm(RP_REASON_START,1);
 hud_capture_ms=now+11000u;rp_enter(hud_capture_ms);
 assert(rp_active&&rp_countdown_active);
 rp_alt[1]=rp_alt[0];rp_count=2;rp_focus_zone=RP_ZONE_ROUTES;
 assert(rp_key(K_RIGHT,now+11500u)&&rp_active&&!rp_countdown_active&&rp_selected==1);
 assert(rp_key(K_LEFT,now+11550u)&&rp_selected==0);
 assert(rp_key(K_ENTER,now+11600u)&&rp_active&&trip.active&&rp_reason==RP_REASON_BROWSE);
 assert(rp_key(K_MAP,now+11700u)&&!rp_active&&trip.active);

 /* Verify Settings -> Navigation has 7 rows including Trip summary, Road guidance, Route options (3 Avoid toggles), and Intelligent Navigation. */
 assert(settings_groups[2].count==7&&settings_row(P_SET_NAV,3)==22&&settings_row(P_SET_NAV,4)==LG_OPEN&&settings_row(P_SET_NAV,5)==ROUTE_OPTS_OPEN&&settings_row(P_SET_NAV,6)==NI_OPEN&&settings_row(P_SET_ROUTE_OPTS,0)==19&&settings_row(P_SET_ROUTE_OPTS,1)==20&&settings_row(P_SET_ROUTE_OPTS,2)==21&&settings_row(P_GUIDANCE,1)==23);
 hud_capture_clock=0;
}

static void mount_route_files(const char*cpr,const char*qad){
 route_cancel();trip_plan_reset();rp_close();
 mkdir(CLIO_HOST_ROOT "clio843",0777);
 mkdir(CLIO_HOST_ROOT "clio843/maps",0777);
 unlink(ROUTE_PATH);unlink(QADJ_PATH);
 assert(symlink(cpr,ROUTE_PATH)==0);
 if(qad&&qad[0])assert(symlink(qad,QADJ_PATH)==0);
 atlas_ready=0;
 assert(load_route_data());
}

static void test_multileg_preview(void){
 u32 now=hud_now_ms();
 clear_trip();rp_close();
 set_pos(5498000,-169500,0);
 set_destination("West City",5498000,-169700);
 rp_close();
 trip_target_set(&trip.target[1],"East City",5498000,-160500);
 trip_target_set(&trip.target[2],"West return",5498000,-169700);
 trip.count=3;
 save_trip();trip_request_route();finish_route_blocking();
 assert(route_status==R_READY);
 rp_open_hub(now);
 trip_request_route();finish_route_blocking();
 assert(rp_active&&rp_future&&rp_leg==0);
 rp_key(K_DOWN,now);
 assert(rp_leg==1);
 for(int i=0;i<100&&trip_plan_pending();i++)trip_plan_service_until(s_now_ms()+20u);
 rp_service(now);
 assert(rp_view()->count>=2&&rp_view()->selected==0&&rp_view()->applied==0);
 rp_key(K_RIGHT,now);
 assert(rp_view()->selected==1&&rp_view()->applied==0&&rp_draft_paths[1]&&trip_leg_choice(1)==0);
 u32 outbound=rp_draft_paths[1];
 rp_key(K_DOWN,now);
 assert(rp_leg==2);
 for(int i=0;i<100&&trip_plan_pending();i++)trip_plan_service_until(s_now_ms()+20u);
 rp_service(now);
 assert(rp_view()->count>=2&&rp_view()->selected==0&&rp_view()->applied==0);
 rp_key(K_RIGHT,now);
 assert(rp_view()->selected==1&&rp_view()->applied==0&&rp_draft_paths[2]&&trip_leg_choice(2)==0);
 u32 inbound=rp_draft_paths[2];
 rp_key(K_UP,now);
 assert(rp_leg==1&&rp_view()->selected==1&&rp_view()->applied==0);
 rp_key(K_ENTER,now);
 assert(rp_active&&rp_leg==1&&rp_view()->selected==1&&trip_leg_choice(1)==outbound&&trip_leg_choice(2)==inbound);
 assert(rp_future[1].applied==1&&rp_future[2].applied==1);
 assert(!rp_draft_paths[1]&&!rp_draft_paths[2]&&!rp_show_confirm_button());
 assert(rp_key(K_MAP,now)&&!rp_active&&trip.active);
 /* Reopen, edit and dismiss. The saved selections and route geometry remain. */
 rp_open_hub(now);
 assert(rp_active);
 rp_key(K_DOWN,now);
 for(int i=0;i<100&&trip_plan_pending();i++)trip_plan_service_until(s_now_ms()+20u);
 rp_service(now);
 assert(rp_view()->alt[rp_view()->selected].path_key==outbound);
 assert(rp_view()->alt[rp_view()->applied].path_key==outbound);
 rp_key(K_LEFT,now);
 assert(rp_view()->alt[rp_view()->applied].path_key==outbound);
 rp_key(K_BACK,now);
 assert(!rp_active&&trip_leg_choice(1)==outbound&&trip_leg_choice(2)==inbound);
 load_trip();
 assert(trip_leg_choice(1)==outbound&&trip_leg_choice(2)==inbound);
 set_pos(5498000,-169700,0);
 trip_continue_after_stop();trip_request_route();finish_route_blocking();
 assert(route_status==R_READY&&!rp_active&&!(route_used_flags()&CPR_ARC_HAS_MWAY));
 rp_fill_primary(now);
 assert(rp_alt[0].path_key==outbound);
 /* A previously selected future leg is now active. Alternatives survive
  * confirming, switching back, and reopening from either entry point. */
 assert(rp_cached_valid()&&rp_cached_count>=2);
 rp_open_hub(now);
 int count=rp_count;
 assert(rp_active&&rp_leg==trip.active_idx&&count>=2&&rp_selected==0&&rp_applied==0&&!rp_show_confirm_button());
 assert(rp_alt[0].path_key==outbound);
 assert(rp_key(K_RIGHT,now)&&rp_selected==1&&rp_applied==0);
 u32 changed=rp_alt[1].path_key;
 assert(changed&&changed!=outbound);
 assert(rp_key(K_ENTER,now)&&rp_active&&rp_count==count&&rp_selected==1&&rp_applied==1&&trip_leg_choice(1)==changed);
 assert(rp_key(K_LEFT,now)&&rp_selected==0&&rp_applied==1);
 assert(rp_key(K_ENTER,now)&&rp_active&&rp_count==count&&rp_selected==0&&rp_applied==0&&trip_leg_choice(1)==outbound);
 assert(rp_key(K_BACK,now)&&!rp_active&&trip.active&&trip_leg_choice(1)==outbound);
 rp_open_hub(now);
 assert(rp_active&&rp_count==count&&rp_selected==0&&rp_alt[0].path_key==outbound);
 assert(rp_key(K_RIGHT,now)&&rp_selected==1);
 assert(rp_key(K_ENTER,now)&&rp_active&&trip_leg_choice(1)==changed);
 assert(rp_key(K_MAP,now)&&!rp_active&&trip.active&&rp_cached_valid());
 rp_open_hub(now);
 assert(rp_active&&rp_count==count&&rp_selected==0&&rp_alt[0].path_key==changed);
 assert(rp_key(K_BACK,now)&&!rp_active&&trip.active&&trip_leg_choice(1)==changed);
 set_pos(5498000,-160500,0);
 trip_continue_after_stop();trip_request_route();finish_route_blocking();
 assert(route_status==R_READY&&!rp_active&&!(route_used_flags()&CPR_ARC_HAS_MWAY));
 rp_fill_primary(now);
 assert(rp_alt[0].path_key==inbound);
 rp_close();clear_trip();menu_close(now);
}

static void test_real_flag_preserving_ch(const char*cpr,const char*qad,const char*legacy_cpr){
 u32 now=100000u;
 /* 1. Load Flag-Preserving CPR2 v5 + QAD7. */
 mount_route_files(cpr,qad);
 assert((rh.flags&CPR_HDR_AVOID_FLAGS)!=0);
 if(qad&&qad[0])assert(qadjmode==7&&qadjok);

 /* Start West -> East across 4 distinct corridors:
  *   Corridor 1 (North): Motorway (fastest)
  *   Corridor 2 (Mid-North): Toll Primary (2nd fastest)
  *   Corridor 3 (Mid-South): Ferry Shortcut (3rd fastest)
  *   Corridor 4 (Far South): Free Secondary (4th fastest) */
 set_pos(5498000,-169500,0);
 pref.avoid_motorways=0;pref.avoid_tolls=0;pref.avoid_ferries=0;

 test_multileg_preview();
 set_pos(5498000,-169500,0);

 /* Confirming the destination starts guidance and keeps the preview optional. */
 clear_trip();
 trip_itinerary_new("East City",5498000,-160500);
 assert(!trip.active&&trip_draft_valid&&trip_start_pending&&!rp_armed&&!rp_active);
 rp_service(now);
 assert(trip_start_calculating&&sheet_page==P_CLOSED&&!rp_active);
 key_handle(K_BACK);
 assert(sheet_page==P_CLOSED&&trip_start_calculating&&trip_draft_valid);
 trip_request_route();finish_route_blocking();
 assert(!rp_active&&!trip_manual_preview&&!trip_draft_valid&&route_status==R_READY&&sheet_page==P_CLOSED);
 assert((route_used_flags()&CPR_ARC_HAS_MWAY)!=0);
 rp_open_hub(now);
 assert(rp_active&&rp_count>=2&&rp_selected==0&&rp_focus_zone==RP_ZONE_ROUTES&&!rp_show_confirm_button());
 key_handle(K_BACK);
 assert(!rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)!=0);
 clear_trip();

 /* Explore opens a new trip preview with the existing default route. */
 rp_open_hub(now);
 rp_live_new_trip("East City",5498000,-160500,now);
 trip_request_route();finish_route_blocking();
 assert(rp_active&&rp_reason==RP_REASON_START&&rp_selected==0&&rp_count>1);
 if(rp_focus_zone!=RP_ZONE_ROUTES)key_handle(K_DOWN);
 key_handle(K_RIGHT);assert(rp_selected==1);
 key_handle(K_BACK);
 assert(!rp_active&&trip.active&&route_status==R_READY&&rp_cached_valid());
 assert((route_used_flags()&CPR_ARC_HAS_MWAY)!=0);
 clear_trip();


 /* 1a. Direct start (set_destination / map point / phone) starts guidance
  * immediately without forcing Preview and populates rp_cached[] so Preview
  * trip opens instantaneously with CH Plateau alternatives. */
 set_destination("East City",5498000,-160500);
 trip_request_route();
 finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&route_n>=2&&rp_cached_valid());
 u32 cost_mway=route_result_cost;
 u8 fl_mway=route_used_flags();
 assert((fl_mway&CPR_ARC_HAS_MWAY)!=0);
 /* Opening Preview trip reuses cached CH Plateau alternatives immediately! */
 rp_open_hub(now);
 assert(rp_active&&rp_count>=2);
 printf("  CH Plateau extracted %d alternatives (alt0=%u ds, alt1=%u ds)\n",rp_count,rp_alt[0].cost_ds,rp_alt[1].cost_ds);
 assert(rp_alt[1].cost_ds>=rp_alt[0].cost_ds);
 /* Select Alt 1 and confirm -> unpacks Alt 1 cleanly into active route! */
 u32 want_alt1_cost=rp_alt[1].ch_cost;
 assert(rp_key(K_RIGHT,now+150u)&&rp_selected==1);
 assert(rp_key(K_ENTER,now+200u)&&rp_active&&rp_selected==1);
 assert(route_status==R_READY&&route_n>=2&&route_result_cost==want_alt1_cost);
 assert(rp_key(K_BACK,now+201u)&&!rp_active&&trip.active);
 u8 fl_alt1=route_used_flags();
 assert((fl_alt1&CPR_ARC_HAS_MWAY)==0);

 /* Learned estimates automatically select the best route on EVERY direct-start
  * path: Carminat menus, map-point/set_destination, phone CLP3 trips, resumed
  * trips, off-route full reroutes, and multi-stop leg advances! */
 pref.learn_history=1;pref.diversions=0;
 /* Populate all contexts in a controlled fixture, then extract real CH
  * alternatives. The legacy selected path must remain unchanged. */
 a6_runtime_clear();ni_notice_pending=0;a6_purge_pending=a6_store_fault=0;
 assert(a6_init(&a6_runtime.model,a6_compat,A6_TOTAL));struct A6Journey aj;a6_begin(&a6_runtime.model,&aj);
 for(u32 c=0;c<8;c++)for(u32 k=0;k<3;k++){
  u32 ds=k==0?30:k==1?100:300;struct A6Observation o={c,ds,ds,100,100,ds*100,0,0,0};assert(a6_stage(&a6_runtime.model,&aj,a6_compat,&o));
 }
 assert(a6_commit(&a6_runtime.model,&aj,a6_compat));a6_runtime.ready=1;a6_runtime.generation=route_data_generation;a6_runtime.region=atlas_route_region;pref.debug=1;
 u32 now_real=hud_now_ms();
 mob_current_epoch=mob_epoch(2026,1,15,14,30,0);mob_clock_ms=now_real;
 set_destination("East City",5498000,-160500);
 trip_request_route();finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)!=0);
 FILE*pl=fopen(STATE_LOG,"r");assert(pl);char line[512];int compared=0;while(fgets(line,sizeof(line),pl))if(strstr(line,"PE ROUTE POINT v1"))compared++;fclose(pl);assert(compared);for(int i=0;i<rp_cached_count;i++)assert(!rp_cached[i].point_valid);
 /* Qualified automatic start adopts a real alternate with different A6
  * costs, without legacy per-road learning or changed avoid flags. */
 pref.nav_autonomy=NI_INTELLIGENT;pref.weather_off=1;
 for(unsigned i=0;i<A6_NODES;i++)a6_runtime.model.nodes[i]=(struct A6Moment){A6_RATIO_ONE,0,0,32};
 a6_runtime.model.nodes[2].ratio=2*A6_RATIO_ONE;
 for(unsigned k=0;k<3;k++)a6_runtime.model.nodes[12+k].ratio=2*A6_RATIO_ONE;
 mob_rmc_fix=1;mob_rmc_ms=hud_now_ms();
 set_destination("East City",5498000,-160500);trip_request_route();finish_route_blocking();
 assert(!trip_point_start_pending&&route_status==R_READY&&rp_cached_valid());
 assert(!(route_used_flags()&CPR_ARC_HAS_MWAY));
 /* Manual mode retains nominal/legacy route choice, no preference rewrite. */
 pref.nav_autonomy=NI_MANUAL;mob_rmc_ms=hud_now_ms();
 set_destination("East City",5498000,-160500);trip_request_route();finish_route_blocking();
 assert(!trip_point_start_pending&&(route_used_flags()&CPR_ARC_HAS_MWAY));
 pref.nav_autonomy=NI_INTELLIGENT;pref.weather_off=0;
 puts("Real CH active start: personalised alternate selected, manual fallback PASS");
 pref.debug=0;a6_runtime_clear();puts("Real CH point alternatives: compared, neutral A6 preserves legacy selection, cache invalidated PASS");
 for(int i=route_head+1;i<route_n;i++){
  struct CprBase b;
  if(!route_read_base(route_seg_arc[i],&b)||b.cls!=1)continue;
  u32 key=traffic_key(route_seg_arc[i],&b);
  assert(key);
  ml_pref_find(key,1)->score=40;
  struct MobRoad*r=mob_road_find(key,mob_bucket(mob_current_epoch),1);
  assert(r);
  r->count=20;r->mean_ds=b.cost*5u;r->stamp=mob.serial;
 }
 /* (i) Direct set_destination automatically avoids congested motorway & caches Preview */
 set_destination("East City",5498000,-160500);
 trip_request_route();finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)==0&&rp_cached_valid());
 assert(rp_cached[0].cost_ds<rp_cached[1].cost_ds);

 /* (ii) Phone-sent CLP3:N trip goes straight to guidance on best-ranked route */
 clear_trip();
 mh.minlat=5400000;mh.maxlat=5600000;mh.minlon=-300000;mh.maxlon=-100000;
 phone_dest.valid=1;phone_dest.ver=3;phone_dest.seq=91;phone_dest.action='N';
 phone_dest.lat=5498000;phone_dest.lon=-160500;
 copystr(phone_dest.name,sizeof(phone_dest.name),"East City");
 phone_destination_apply();
 trip_request_route();finish_route_blocking();
 assert(!rp_active&&!rp_armed&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)==0&&rp_cached_valid());

 /* (iii) Resumed trip (load_trip + trip_schedule_route) selects best-ranked route & caches */
 save_trip();route_cancel();rp_cached_count=0;load_trip();
 trip_schedule_route();trip_request_route();finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)==0&&rp_cached_valid());

 /* (iv) Off-route full reroute selects best-ranked route & caches */
 rp_cached_count=0;
 assert(route_full_reroute("TEST OFFROUTE"));
 finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)==0&&rp_cached_valid());

 /* (v) Multi-stop leg advance (without saved choice) selects best-ranked route & caches */
 clear_trip();
 set_pos(5498000,-169500,0);
 set_destination("West City",5498000,-169700);
 trip_target_set(&trip.target[1],"East City",5498000,-160500);
 trip.count=2;
 save_trip();trip_request_route();finish_route_blocking();
 set_pos(5498000,-169700,0);
 rp_cached_count=0;
 trip_continue_after_stop();trip_request_route();finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)==0&&rp_cached_valid());

 rp_close();
 set_pos(5498000,-169500,0);
 trip_itinerary_new("East City",5498000,-160500);
 rp_service(now);
 trip_request_route();finish_route_blocking();
 assert(!rp_active&&!trip_draft_valid&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)==0);
 rp_open_hub(now);
 assert(rp_active&&rp_selected==0&&!(rp_alt[0].flags_used&CPR_ARC_HAS_MWAY));
 int motorway=0;
 for(int k=1;k<rp_count;k++)if(rp_alt[k].flags_used&CPR_ARC_HAS_MWAY)motorway=k;
 assert(motorway>0);
 rp_selected=motorway;
 key_handle(K_ENTER);
 assert(rp_active&&route_status==R_READY&&(route_used_flags()&CPR_ARC_HAS_MWAY)!=0);
 key_handle(K_MAP);
 assert(!rp_active&&trip.active);
 rp_open_hub(now);
 assert(rp_active&&rp_selected==0&&(rp_alt[0].flags_used&CPR_ARC_HAS_MWAY));

 rp_close();

 /* 1b. Avoid Motorways -> routes over Toll corridor (skips Motorway) in QAD7 mode! */
 pref.avoid_motorways=1;pref.avoid_tolls=0;pref.avoid_ferries=0;
 route_cancel();
 assert(route_start(5498000,-160500));
 finish_route_blocking();
 assert(route_status==R_READY&&!route_query_avoid_soft);
 u32 cost_nomway=route_result_cost;
 u8 fl_nomway=route_used_flags();
 assert((fl_nomway&CPR_ARC_HAS_MWAY)==0&&(fl_nomway&CPR_ARC_HAS_TOLL)!=0);
 assert(cost_nomway>cost_mway);
 printf("  Avoid Motorways (QAD7): cost=%u ds, flags=0x%02x\n",cost_nomway,fl_nomway);

 /* 1c. Avoid Motorways + Tolls -> routes over Ferry corridor! */
 pref.avoid_motorways=1;pref.avoid_tolls=1;pref.avoid_ferries=0;
 route_cancel();
 assert(route_start(5498000,-160500));
 finish_route_blocking();
 assert(route_status==R_READY&&!route_query_avoid_soft);
 u32 cost_notoll=route_result_cost;
 u8 fl_notoll=route_used_flags();
 assert((fl_notoll&(CPR_ARC_HAS_MWAY|CPR_ARC_HAS_TOLL))==0&&(fl_notoll&CPR_ARC_HAS_FERRY)!=0);
 assert(cost_notoll>cost_nomway);
 printf("  Avoid Motorways+Tolls (QAD7): cost=%u ds, flags=0x%02x\n",cost_notoll,fl_notoll);

 /* 1d. Avoid Motorways + Tolls + Ferries -> routes over clean Free Local Secondary! */
 pref.avoid_motorways=1;pref.avoid_tolls=1;pref.avoid_ferries=1;
 route_cancel();
 assert(route_start(5498000,-160500));
 finish_route_blocking();
 assert(route_status==R_READY&&!route_query_avoid_soft);
 u32 cost_free=route_result_cost;
 u8 fl_free=route_used_flags();
 assert((fl_free&CPR_ARC_AVOID_MASK)==0);
 assert(cost_free>cost_notoll);
 printf("  Avoid All 3 (QAD7): cost=%u ds, flags=0x%02x\n",cost_free,fl_free);

 /* 1e. Soft-Avoid Fallback: Island Town ONLY reachable via Ferry with avoid_ferries=1! */
 pref.avoid_motorways=0;pref.avoid_tolls=0;pref.avoid_ferries=1;
 set_destination("Island Town",5493500,-160000);
 trip_request_route();
 finish_route_blocking();
 assert(!rp_active&&route_status==R_READY&&route_query_avoid_soft==1&&rp_cached_valid());
 assert((route_used_flags()&CPR_ARC_HAS_FERRY)!=0);
 assert(rp_cached[0].avoid_soft==1);
 printf("  Soft-Avoid Fallback (Island Ferry): cost=%u ds, soft=%d\n",route_result_cost,route_query_avoid_soft);
 rp_close();

 /* 2. CPR2-only mode (no QAD7) produces exact same avoid results. */
 mount_route_files(cpr,0);
 assert(qadjmode==0);
 pref.avoid_motorways=1;pref.avoid_tolls=1;pref.avoid_ferries=1;
 assert(route_start(5498000,-160500));
 finish_route_blocking();
 assert(route_status==R_READY&&route_result_cost==cost_free&&(route_used_flags()&CPR_ARC_AVOID_MASK)==0);
 printf("  CPR2-only Avoid All 3 parity verified: cost=%u ds\n",route_result_cost);

 /* 3. Legacy map backwards compatibility (no HDR_FLAG_AVOID bit, WITH QAD7):
  *    Avoid Motorways transparently falls back to CPR2 cls==1 filtering! */
 if(legacy_cpr&&legacy_cpr[0]){
  mount_route_files(legacy_cpr,qad);
  assert((rh.flags&CPR_HDR_AVOID_FLAGS)==0);
  pref.avoid_motorways=1;pref.avoid_tolls=0;pref.avoid_ferries=0;
  assert(!ch_use_qadj7());
  assert(route_start(5498000,-160500));
  finish_route_blocking();
  assert(route_status==R_READY&&!route_query_avoid_soft);
  assert((route_used_flags()&CPR_ARC_HAS_MWAY)==0);
  printf("  Legacy v3.0.2 map Avoid Motorways fallback verified: cost=%u ds\n",route_result_cost);
 }
 pref.avoid_motorways=0;pref.avoid_tolls=0;pref.avoid_ferries=0;

 /* 4. Usual Parking & Usual Stop preview CH solver (tp_solve_preview_leg):
  *    solves proposed CH leg(s) without mutating the active route buffers. */
 mount_route_files(cpr,qad);
 set_pos(5498000,-169500,0);
 set_destination("East City",5498000,-160500);
 trip_request_route();finish_route_blocking();
 assert(route_status==R_READY&&route_n>=2);
 int saved_rn=route_n,saved_rh=route_head;
 s32 saved_end_lat=route_lat[route_n-1],saved_end_lon=route_lon[route_n-1];
 ml_park_valid=1;ml_park_serial=42;ml_park_point=(struct MobPoint){5498500,-165000};
 rp_open_parking(now);
 assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_PARKING&&rp_sug_focus==1);
 assert(rp_sug_leg[0].valid&&rp_sug_leg[0].pt_n>=2&&rp_sug_cost_ds>0u&&rp_sug_dist_m>0u);
 assert(route_n==saved_rn&&route_head==saved_rh&&route_lat[route_n-1]==saved_end_lat&&route_lon[route_n-1]==saved_end_lon);
 rp_key(K_BACK,now+100u);
 assert(!rp_active&&route_n==saved_rn&&route_status==R_READY);

 ml_park_valid=0;
 ml_stop_valid=1;ml_stop_serial=43;
 ml_stop_habit.stop=(struct MobPoint){5495000,-165000};
 copystr(ml_stop_habit.name,sizeof(ml_stop_habit.name),"Coffee Stop");
 rp_open_stop(now+200u);
 assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_STOP&&rp_sug_focus==1);
 assert(rp_sug_leg[0].valid&&rp_sug_leg[0].pt_n>=2&&rp_sug_leg[1].valid&&rp_sug_leg[1].pt_n>=2);
 assert(rp_sug_cost_ds>0u&&rp_sug_dist_m>0u);
 assert(route_n==saved_rn&&route_head==saved_rh&&route_lat[route_n-1]==saved_end_lat&&route_lon[route_n-1]==saved_end_lon);
 rp_key(K_BACK,now+300u);
 ml_stop_valid=0;
 printf("  Usual Parking & Usual Stop CH preview polylines verified.\n");

 route_cancel();rp_close();clear_trip();
}

static void test_preview_camera_follows_car(void){
 u32 now=90000u;
 hud_capture_clock=1;hud_capture_ms=now;
 apply_palette(0);
 mapok=1;mh.minlvl=0;mh.maxlvl=6;
 mh.minlat=5400000;mh.maxlat=5600000;mh.minlon=-300000;mh.maxlon=-100000;
 hud_status_reset();hud_reset_animations();
 pref.avoid_motorways=0;pref.avoid_tolls=0;pref.avoid_ferries=0;
 pref.gps_hud=0;pref.top_swap=0;
 clear_trip();rp_close();recenter_map();
 set_pos(5498000,-170000,300);

 /* 1. Idle Trips Preview (no route selected): entry animation is NOT disturbed
  *    by live movement; once finished, camera tracks the car cleanly in centre. */
 rp_open_hub(now);
 assert(rp_active&&rp_mode==RP_MODE_IDLE&&freecam&&freecam_transition_active());
 s32 entry_lat=cam_lat,entry_lon=cam_lon;
 set_pos(5498250,-169600,300);
 rp_service(now+100u);
 assert(cam_lat==entry_lat&&cam_lon==entry_lon); /* blocked while entering */

 now+=FREECAM_ORIENT_ANIM_MS;hud_capture_ms=now;
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 menu_presented_at=now;
 assert(!freecam_transition_active()&&!rp_overlay_animating(now));
 rp_service(now);
 assert(cam_lat==5498250&&cam_lon==-169600&&!freecam_transition_active());
 assert(rp_car_follow_active());

 /* Fractional Q4 visual snap stays locked dead-centre at (MAP_ANCHOR_X, FREECAM_ANCHOR_Y). */
 visual_snap.dlat4=6;visual_snap.dlon4=-5;
 int cx=0,cy=0;
 display_car_screen_xy(active_zoom(),&cx,&cy);
 assert(cx==MAP_ANCHOR_X&&cy==FREECAM_ANCHOR_Y);
 visual_snap.dlat4=0;visual_snap.dlon4=0;

 /* Soft keys are consumed as no-op (no zoom) in Trips; camera keeps tracking car. */
 int z_up=active_zoom();
 assert(rp_key(K_SR,now)&&rp_key(K_ESC,now)&&active_zoom()==z_up&&rp_idle_zoom==z_up);
 now+=100u;hud_capture_ms=now;
 set_pos(5498400,-169300,320);
 rp_service(now);
 assert(cam_lat==5498400&&cam_lon==-169300&&active_zoom()==z_up&&!freecam_transition_active());

 /* Parked tiny GPS jitter (< ~9 m) holds calm without chasing noise. */
 now+=100u;hud_capture_ms=now;
 set_pos(5498402,-169298,0);
 rp_service(now);
 assert(cam_lat==5498400&&cam_lon==-169300);

 /* Opening a Recent place frames the place; pressing BACK smoothly glides back
  * to the live car at rp_idle_zoom and resumes following once settled. */
 nrecents=0;add_recent("Manchester Airport",5335370,-227490);
 rp_idle_focus=RP_IDLE_RECENTS;
 now+=100u;hud_capture_ms=now;
 assert(rp_key(K_ENTER,now)&&rp_drawer_open&&rp_pin_valid);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 assert(cam_lat<5400000);
 now+=FREECAM_ORIENT_ANIM_MS;hud_capture_ms=now;menu_presented_at=now;
 assert(rp_key(K_BACK,now)&&!rp_drawer_open&&!rp_pin_valid);
 assert(cam_lat==5498402&&cam_lon==-169298&&freecam_zoom==z_up);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 now+=FREECAM_ORIENT_ANIM_MS;hud_capture_ms=now;menu_presented_at=now;

 /* Entering Explore and panning manually must NOT yank camera back to the car;
  * pressing BACK back to Idle Hub recentres onto the car. */
 rp_idle_focus=RP_IDLE_EXPLORE;
 assert(rp_key(K_ENTER,now)&&rp_mode==RP_MODE_EXPLORE);
 assert(rp_key(K_RIGHT,now));
 s32 exp_lat=cam_lat,exp_lon=cam_lon;
 assert(exp_lon>-169298);
 now+=400u;hud_capture_ms=now;menu_presented_at=now;
 set_pos(5499000,-168000,350);
 rp_service(now);
 assert(cam_lat==exp_lat&&cam_lon==exp_lon); /* Explore stays manually panned */
 assert(rp_key(K_BACK,now)&&rp_mode==RP_MODE_IDLE);
 assert(cam_lat==5499000&&cam_lon==-168000&&freecam_zoom==z_up);
 rp_close();recenter_map();

 /* 2. Active route (RP_MODE_ROUTE): car->stop leg updates camera to keep
  *    remaining route centred and trims driven tail, while stop->stop future
  *    leg keeps static framing untouched. */
 now+=1000u;hud_capture_ms=now;
 set_pos(5498000,-170000,400);
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=2;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5498000,-158000,"Stop One",0};
 trip.target[1]=(struct TripTarget){5499500,-153000,"Final Dest",0};
 route_status=R_READY;route_head=0;route_n=4;
 route_lat[0]=5498000;route_lon[0]=-170000;route_seg_cost[0]=0;route_seg_m[0]=0;route_seg_arc[0]=ROUTE_NOARC;
 route_lat[1]=5498000;route_lon[1]=-166000;route_seg_cost[1]=900;route_seg_m[1]=2800;route_seg_arc[1]=ROUTE_NOARC;
 route_lat[2]=5498000;route_lon[2]=-162000;route_seg_cost[2]=900;route_seg_m[2]=2800;route_seg_arc[2]=ROUTE_NOARC;
 route_lat[3]=5498000;route_lon[3]=-158000;route_seg_cost[3]=900;route_seg_m[3]=2800;route_seg_arc[3]=ROUTE_NOARC;
 route_result_cost=2700;route_result_m=8400;
 trip_plan_reset();
 trip_future_lat[0]=5498000;trip_future_lon[0]=-158000;
 trip_future_lat[1]=5499500;trip_future_lon[1]=-153000;
 trip_future_used=2;
 trip_legs[1]=(struct TripLeg){TLEG_READY,5498000,-158000,5499500,-153000,1200,3600,0,2};

 rp_enter(now);
 assert(rp_active&&rp_mode==RP_MODE_ROUTE&&rp_leg==0&&freecam_transition_active());
 s32 init_lon=cam_lon;
 int init_z=freecam_zoom;
 assert(init_lon>-164500&&init_lon<-163500); /* midpoint of -170000..-158000 */

 /* Moving during entry animation does NOT touch cam_lon yet. */
 set_pos(5498000,-168000,400);
 rp_service(now+100u);
 assert(cam_lon==init_lon);

 /* Finish entry animation -> moving halfway along Leg 0 recentres around -161000
  * and trims the driven route tail behind the car. */
 now+=FREECAM_ORIENT_ANIM_MS;hud_capture_ms=now;
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 menu_presented_at=now;
 set_pos(5498000,-164000,400);
 rp_service(now);
 assert(!freecam_transition_active());
 assert(rp_alt_on_route[0]&&rp_alt_head[0]==1);
 assert(cam_lon>-161500&&cam_lon<-160500&&cam_lon>init_lon);

 /* Verify rendered active leg no longer draws stale tail at -169000 while still
  * drawing the remaining car->stop path around -161000. */
 fill(0,0,W,H,C_MAP_BG);
 int rz=active_zoom();
 draw_route_overlay(rz);
 int tx,ty,rx,ry;
 map_project_q8(5498000,-169000,rz,&tx,&ty);tx>>=8;ty>>=8;
 map_project_q8(5498000,-161000,rz,&rx,&ry);rx>>=8;ry>>=8;
 int hit_tail=0,hit_rem=0;
 for(int dy=-3;dy<=3;dy++)for(int dx=-3;dx<=3;dx++){
  if(tx+dx>=0&&tx+dx<W&&ty+dy>=0&&ty+dy<H&&fb[(ty+dy)*W+(tx+dx)]==C_ROUTE)hit_tail++;
  if(rx+dx>=0&&rx+dx<W&&ry+dy>=0&&ry+dy<H&&fb[(ry+dy)*W+(rx+dx)]==C_ROUTE)hit_rem++;
 }
 assert(hit_tail==0&&hit_rem>0);

 /* Approaching Stop One shrinks the remaining leg and zooms in smoothly. */
 now+=600u;hud_capture_ms=now;menu_presented_at=now;
 set_pos(5498000,-159500,350);
 rp_service(now);
 assert(cam_lon>-159000&&cam_lon<-158500&&freecam_zoom>init_z);

 /* Off-route movement (>250 m south) keeps both live car and remaining route centred. */
 s32 before_off_lat=cam_lat;
 now+=600u;hud_capture_ms=now;menu_presented_at=now;
 set_pos(5497000,-159500,350);
 rp_service(now);
 assert(!rp_alt_on_route[0]&&cam_lat<before_off_lat);

 /* Soft keys do not zoom in RP_MODE_ROUTE; car-follow continues framing the remaining route. */
 int z_before_man=freecam_zoom;
 assert(rp_key(K_ESC,now)&&rp_key(K_SR,now)&&freecam_zoom==z_before_man&&rp_manual_zoom==0);
 now+=600u;hud_capture_ms=now;menu_presented_at=now;
 set_pos(5498000,-159000,350);
 rp_service(now);
 assert(rp_alt_on_route[0]);

 /* Switching to future Leg 1 (stop -> stop) must keep static framing untouched
  * even when the car moves dramatically. */
 rp_fill_future_primary(&rp_future[1],1);
 assert(rp_key(K_DOWN,now)&&rp_leg==1);
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 now+=FREECAM_ORIENT_ANIM_MS;hud_capture_ms=now;menu_presented_at=now;
 s32 stop_lat=cam_lat,stop_lon=cam_lon;int stop_z=freecam_zoom;
 set_pos(5495000,-172000,500);
 now+=600u;hud_capture_ms=now;menu_presented_at=now;
 rp_service(now);
 assert(cam_lat==stop_lat&&cam_lon==stop_lon&&freecam_zoom==stop_z);

 /* Cancelling trip drops back to Idle Hub and smoothly glides onto the car. */
 rp_close();recenter_map();clear_trip();hud_capture_clock=0;
}

static int count_fb_colour_around(s32 lat,s32 lon,int z,u16 col){
 int xq,yq;map_project_q8(lat,lon,z,&xq,&yq);
 int cx=(xq+128)>>8,cy=(yq+128)>>8,hits=0;
 for(int dy=-4;dy<=4;dy++)for(int dx=-4;dx<=4;dx++){
  int x=cx+dx,y=cy+dy;
  if(x>=0&&x<W&&y>=0&&y<H&&fb[y*W+x]==col)hits++;
 }
 return hits;
}

static void test_suggest_preview_parking_and_stop(void){
 u32 now=120000u;
 hud_capture_clock=1;hud_capture_ms=now;
 apply_palette(0);
 mapok=1;mh.minlvl=0;mh.maxlvl=6;
 mh.minlat=5400000;mh.maxlat=5600000;mh.minlon=-300000;mh.maxlon=-100000;
 hud_status_reset();hud_reset_animations();
 pref.gps_hud=0;pref.top_swap=0;
 clear_trip();rp_close();recenter_map();
 set_pos(5498000,-168000,300);

 /* Build an eastbound current route (-168000 -> -160000 at lat 5498000) and a
  * distinct northbound Usual Parking target (lat 5500500, lon -164000) so the
  * two corridors are visually well separated on screen. */
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5498000,-160000,"Work",0};
 route_status=R_READY;route_head=0;route_n=3;
 route_lat[0]=5498000;route_lon[0]=-168000;route_seg_cost[0]=0;route_seg_m[0]=0;route_seg_arc[0]=ROUTE_NOARC;
 route_lat[1]=5498000;route_lon[1]=-164000;route_seg_cost[1]=1200;route_seg_m[1]=2600;route_seg_arc[1]=ROUTE_NOARC;
 route_lat[2]=5498000;route_lon[2]=-160000;route_seg_cost[2]=1200;route_seg_m[2]=2600;route_seg_arc[2]=ROUTE_NOARC;
 route_result_cost=2400;route_result_m=5200;
 atlas_future_cost=0;atlas_future_m=0;

 /* 1. Usual Parking preview: pre-focuses Parking (selected = C_ROUTE, current = C_ROUTE_FUTURE). */
 ml_park_valid=1;ml_park_serial=11;ml_park_point=(struct MobPoint){5500500,-164000};
 rp_open_parking(now);
 assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_PARKING&&rp_sug_focus==1&&freecam);
 copystr(rp_sug_name,sizeof(rp_sug_name),"Q-Park");
 rp_sug_leg[0].valid=1;rp_sug_leg[0].pt_n=3;
 rp_sug_leg[0].pt_lat[0]=5498000;rp_sug_leg[0].pt_lon[0]=-168000;
 rp_sug_leg[0].pt_lat[1]=5499800;rp_sug_leg[0].pt_lon[1]=-166000;
 rp_sug_leg[0].pt_lat[2]=5500500;rp_sug_leg[0].pt_lon[2]=-164000;
 rp_sug_cost_ds=3000;rp_sug_dist_m=5900;
 rp_frame_suggest();
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 now+=FREECAM_ORIENT_ANIM_MS;hud_capture_ms=now;menu_presented_at=now;
 rp_prepare(now);

 char lb[48],rb[48];
 rp_suggest_labels(lb,sizeof(lb),rb,sizeof(rb));
 assert(strstr(lb,"Current")!=0&&strstr(rb,"Parking")!=0&&strstr(rb,"min")!=0);

 /* Render with Parking selected (rp_sug_focus == 1): proposed corridor must be
  * active route colour (C_ROUTE), while current route must be purple (C_ROUTE_FUTURE). */
 fill(0,0,W,H,C_MAP_BG);
 int z=active_zoom();
 draw_route_overlay(z);
 assert(count_fb_colour_around(5499800,-166000,z,C_ROUTE)>0);
 assert(count_fb_colour_around(5498000,-162000,z,C_ROUTE_FUTURE)>0);
 assert(count_fb_colour_around(5498000,-162000,z,C_ROUTE)==0);

 /* Toggle Left -> Current selected (rp_sug_focus == 0): colours MUST swap! */
 assert(rp_key(K_LEFT,now)&&rp_sug_focus==0);
 fill(0,0,W,H,C_MAP_BG);
 draw_route_overlay(z);
 assert(count_fb_colour_around(5498000,-162000,z,C_ROUTE)>0);
 assert(count_fb_colour_around(5499800,-166000,z,C_ROUTE_FUTURE)>0);
 assert(count_fb_colour_around(5499800,-166000,z,C_ROUTE)==0);

 /* Live car movement while open updates camera framing smoothly. */
 s32 cam_before=cam_lat;
 set_pos(5496500,-168000,350);
 now+=600u;hud_capture_ms=now;menu_presented_at=now;
 rp_service(now);
 assert(cam_lat<cam_before);

 /* Accept Parking -> transitions smoothly to driving with new destination & notice. */
 set_pos(5498000,-168000,300);
 assert(rp_key(K_RIGHT,now)&&rp_sug_focus==1);
 assert(rp_key(K_ENTER,now)&&!rp_active&&!freecam&&!ml_park_valid);
 assert(trip.target[0].lat==5500500&&trip.target[0].lon==-164000);
 hud_prepare(active_zoom(),now,1);
 assert(streq(notice_text,"Usual parking selected"));
 int queued=0;
 for(int i=HUD_EVENT_ACTION;i<HUD_EVENT_COUNT;i++)
  queued|=hud_events[i].left&&streq(hud_events[i].text,"Usual parking selected");
 assert(queued||streq(hud_tween[HC_STATUS].target.title,"Usual parking selected")||
        streq(hud_tween[HC_STATUS].target.feedback,"Usual parking selected"));

 /* 2. Usual Stop preview: 2-leg detour (car -> stop -> destination) vs direct route. */
 clear_trip();
 trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5498000,-160000,"Work",0};
 route_status=R_READY;route_head=0;route_n=3;
 route_lat[0]=5498000;route_lon[0]=-168000;
 route_lat[1]=5498000;route_lon[1]=-164000;
 route_lat[2]=5498000;route_lon[2]=-160000;
 route_result_cost=2400;route_result_m=5200;
 ml_stop_valid=1;ml_stop_serial=12;
 ml_stop_habit.stop=(struct MobPoint){5495800,-164000};
 copystr(ml_stop_habit.name,sizeof(ml_stop_habit.name),"Coffee Stop");
 rp_open_stop(now+200u);
 assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_STOP&&rp_sug_focus==1&&freecam);
 rp_sug_leg[0].valid=1;rp_sug_leg[0].pt_n=2;
 rp_sug_leg[0].pt_lat[0]=5498000;rp_sug_leg[0].pt_lon[0]=-168000;
 rp_sug_leg[0].pt_lat[1]=5495800;rp_sug_leg[0].pt_lon[1]=-164000;
 rp_sug_leg[1].valid=1;rp_sug_leg[1].pt_n=2;
 rp_sug_leg[1].pt_lat[0]=5495800;rp_sug_leg[1].pt_lon[0]=-164000;
 rp_sug_leg[1].pt_lat[1]=5498000;rp_sug_leg[1].pt_lon[1]=-160000;
 rp_sug_cost_ds=3600;rp_sug_dist_m=7100;
 rp_frame_suggest();
 freecam_set_pose(freecam_sample_pose(FREECAM_ORIENT_ANIM_MS,map_course()));
 now+=FREECAM_ORIENT_ANIM_MS+200u;hud_capture_ms=now;menu_presented_at=now;
 rp_prepare(now);

 rp_suggest_labels(lb,sizeof(lb),rb,sizeof(rb));
 assert(strstr(lb,"Current")!=0&&strstr(rb,"Add stop")!=0&&strstr(rb,"min")!=0);

 /* Stop selected (rp_sug_focus == 1): ONLY leg 0 (car -> stop) draws in C_ROUTE,
  * while the current original route draws in purple (C_ROUTE_FUTURE) and leg 1
  * (stop -> destination) is not stroked on the map. */
 fill(0,0,W,H,C_MAP_BG);
 z=active_zoom();
 draw_route_overlay(z);
 assert(count_fb_colour_around(5496900,-166000,z,C_ROUTE)>0);
 assert(count_fb_colour_around(5496900,-162000,z,C_ROUTE)==0);
 assert(count_fb_colour_around(5496900,-162000,z,C_ROUTE_FUTURE)==0);
 assert(count_fb_colour_around(5498000,-164000,z,C_ROUTE_FUTURE)>0);
 assert(count_fb_colour_around(5498000,-164000,z,C_ROUTE)==0);

 /* Current selected (rp_sug_focus == 0): original route draws in C_ROUTE,
  * ONLY leg 0 (car -> stop) draws in purple (C_ROUTE_FUTURE). */
 assert(rp_key(K_LEFT,now)&&rp_sug_focus==0);
 fill(0,0,W,H,C_MAP_BG);
 draw_route_overlay(z);
 assert(count_fb_colour_around(5498000,-164000,z,C_ROUTE)>0);
 assert(count_fb_colour_around(5496900,-166000,z,C_ROUTE_FUTURE)>0);
 assert(count_fb_colour_around(5496900,-166000,z,C_ROUTE)==0);
 assert(count_fb_colour_around(5496900,-162000,z,C_ROUTE)==0);
 assert(count_fb_colour_around(5496900,-162000,z,C_ROUTE_FUTURE)==0);

 /* Back dismisses without declining; accepting inserts the stop cleanly. */
 assert(rp_key(K_BACK,now)&&!rp_active&&ml_stop_valid&&trip.count==1);
 rp_open_stop(now+200u);
 assert(rp_active&&rp_sug_focus==1);
 assert(rp_key(K_ENTER,now+300u)&&!rp_active&&!freecam&&trip.count==2);
 assert(streq(trip.target[0].name,"Coffee Stop")&&streq(trip.target[1].name,"Work"));

 ml_stop_valid=0;ml_park_valid=0;
 rp_close();recenter_map();clear_trip();hud_capture_clock=0;
}

int main(int argc,char**argv){
 test_unified_hub_and_smooth_transitions();
 test_preview_ui_and_flows();
 test_preview_camera_follows_car();
 test_suggest_preview_parking_and_stop();
 if(argc>=2)test_real_flag_preserving_ch(argv[1],argc>=3?argv[2]:0,argc>=4?argv[3]:0);
 puts("Route alternatives, Flag-Preserving CH avoids, soft fallback, Add-Stop preview & hands-free countdown passed.");
 return 0;
}
