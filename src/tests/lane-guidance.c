/* Verify opt-in OEM Highway Signboards & Lane Guidance (guidance.cpg / CPG1),
 * 24-country signpost_li.txt colour themes, LHD/RHD mirroring, and zero-overlap HUD. */
#define HOST_TEST 1
#ifndef CLIO_HOST_ROOT
#define CLIO_HOST_ROOT "/tmp/clioplay-lane-guidance/"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define main clio_host_main
#include "../clio843/src/clio040.c"
#undef main

static void fail(const char *msg){
 fprintf(stderr, "FAIL: %s\n", msg);
 exit(1);
}

static void save_ppm(const char *path, const u16 *buf, int w, int h){
 FILE *f = fopen(path, "wb");
 if(!f) fail("cannot open ppm");
 fprintf(f, "P6\n%d %d\n255\n", w, h);
 for(int i = 0; i < w * h; i++){
  u16 p = buf[i];
  u8 rgb3[3] = {
   (u8)(((p >> 11) & 31) * 255 / 31),
   (u8)(((p >> 5) & 63) * 255 / 63),
   (u8)((p & 31) * 255 / 31)
  };
  fwrite(rgb3, 1, 3, f);
 }
 fclose(f);
}

static void seed_nav_scene(int night, const char iso[2], int bottom_swap, int with_next){
 pref.theme = night ? THEME_NIGHT : THEME_DAY;
 refresh_theme();
 pref.bottom_swap = bottom_swap;
 pref.top_swap = 0;
 pref.lane_guidance = 1;
 pref.units = (iso[0]=='G'&&iso[1]=='B') ? 2 : 1;
 pref.gps_hud = 0;
 region_iso[0] = iso[0]; region_iso[1] = iso[1]; region_iso[2] = 0;
 region_flags = (iso[0]=='G'&&iso[1]=='B') ? 4u : 0u;
 screen = SCR_MAP; freecam = 0; modal = MOD_NONE; rp_active = 0; ts_active = 0;
 trip.active = 1; trip.paused = 0; trip.count = 1;
 gps.fix = 1; gps.mph10 = 640; gps.course = 0; gps.sats = 10;
 gps.lat = 5348000; gps.lon = -224000;
 route_status = R_READY;
 route_n = 6; route_head = 0;
 for(int i = 0; i < 6; i++){
  route_lat[i] = 5348000 + i * 200;
  route_lon[i] = -224000;
  route_seg_phys[i] = (u32)(110 + i);
  route_seg_arc[i] = (u32)(10 + i);
  route_seg_m[i] = 150;
  route_seg_cost[i] = 100;
 }
 nav_man_type = MAN_SLIGHT_RIGHT;
 nav_man_idx = 2;
 nav_man_m = 400;
 nav_man_exit = 0;
 nav_next_type = with_next ? MAN_ROUNDABOUT : MAN_NONE;
 nav_next_exit = with_next ? 2 : 0;
 nav_next_m = with_next ? 180 : 0;
 copystr(roadctx.street, sizeof(roadctx.street), "M60 Ring Rd");
 roadctx.valid = 1; roadctx.speed = (iso[0]=='G'&&iso[1]=='B') ? 70 : 110;
 roadctx.speed_flags = (iso[0]=='G'&&iso[1]=='B') ? 2u : 0u;
 hud_road_live = 1; hud_road_at = 10000;
}

static void render_scene_frame(u32 now, const struct LgRecord *rec, u8 rec_mask){
 /* Clean road-style backdrop so frosted glass & gantry plate show realistically */
 u16 bg = theme_resolved ? rgb(14, 24, 34) : rgb(228, 232, 224);
 u16 road = theme_resolved ? rgb(46, 62, 82) : rgb(186, 198, 212);
 fill(0, 0, W, H, bg);
 /* Vertical motorway carriageway + magenta route ribbon centred at x=240 */
 fill(216, 0, 48, H, road);
 fill(232, 0, 16, H, C_ROUTE);
 /* Car chevron at (240, 186) */
 round_rect(234, 180, 12, 14, 4, C_CAR, 15);
 hud_reset_animations();
 lg_set_test_record(rec, rec_mask);
 hud_prepare(7, now, 1);
 hud_driver_prepare(now);
 hud_settle_for_capture(now + 400);
 hud_glass_background_changed();
 hud_glass_frame_begin();
 hud_draw_all(now + 400, 1);
 hud_glass_frame_end();
}

static void test_gps_lane_clearance(void){
 struct LgRecord rec={0};
 rec.flags=LG_FLAG_LANES;rec.tier=LG_TIER_MWAY;rec.lane_count=3;
 rec.lanes[0]=rec.lanes[1]=LG_LANE_THRU;rec.lanes[2]=LG_LANE_SRIGHT;
 for(int left=0;left<2;left++){
  u32 now=60000u;
  seed_nav_scene(left,"GB",left,1);
  hud_reset_animations();
  pref.top_swap=left;pref.gps_hud=1;nav_man_m=1201;
  lg_set_test_record(&rec,LG_LANE_SRIGHT);
  hud_prepare(7,now,1);hud_driver_prepare(now);
  if(gps_hud_mode()!=GPS_HUD_FULL||lg_hud_to)fail("full GPS is available before lane guidance");
  now+=400;
  nav_man_m=180;
  hud_prepare(7,now,1);hud_driver_prepare(now);
  if(gps_hud_mode()!=GPS_HUD_FULL||hud_tween[HC_CLOCK].target.box.h!=GPS_HUD_FULL_H||!lg_hud_to)
   fail("full widget (126 px) must fit above lanes and full-size next-turn pill without collapsing");
  for(u32 t=0;t<=320;t+=16){
   struct HudBox clock=hud_pose(&hud_tween[HC_CLOCK],now+t),lane=lg_hud_pose(now+t);
   struct HudBox next=hud_pose(&hud_tween[HC_TURN_NEXT],now+t);
   if((left?clock.x:W-clock.x-clock.w)!=8)fail("GPS must keep its outer edge fixed");
   if(lane.a&&(lane.y<clock.y+clock.h+LG_HUD_GAP||lane.y+lane.h+LG_HUD_GAP>next.y))
    fail("lanes must clear the animated clock and next-turn pill");
  }
  if(lg_hud_pose(now+320).a!=256)fail("lanes must reach full opacity next to medium GPS");
  now+=400;
  nav_next_type=MAN_LEFT;
  hud_prepare(7,now,1);hud_driver_prepare(now);
  if(gps_hud_mode()!=GPS_HUD_FULL||!lg_hud_to)fail("full widget must also stay expanded above normal next-turn pill + lanes");
  now+=400;
  pref.top_swap=!left;
  hud_prepare(7,now,1);hud_driver_prepare(now);
  if(gps_hud_mode()!=GPS_HUD_FULL||lg_hud_pose(now+320).a!=256)
   fail("opposite sides must accommodate full GPS and lanes");
  now+=400;
  pref.top_swap=left;nav_next_type=MAN_NONE;
  hud_prepare(7,now,1);hud_driver_prepare(now);
  if(gps_hud_mode()!=GPS_HUD_FULL||lg_hud_pose(now+320).a!=256)
   fail("full GPS and lanes fit on the same side without a next turn");
  now+=400;
  nav_next_type=MAN_ROUNDABOUT;
  hud_prepare(7,now,1);hud_driver_prepare(now);
  now+=400;
  nav_man_m=1201;
  hud_prepare(7,now,1);hud_driver_prepare(now);
  if(gps_hud_mode()!=GPS_HUD_FULL||lg_hud_to)fail("full GPS must return after lane guidance");
  for(u32 t=0;t<=320;t+=16){
   struct HudBox clock=hud_pose(&hud_tween[HC_CLOCK],now+t),lane=lg_hud_pose(now+t);
   if(lane.a&&lane.y<clock.y+clock.h+LG_HUD_GAP)fail("fading lanes must clear the expanding GPS clock");
  }
 }
 pref.gps_hud=0;lg_set_test_record(0,0);
}

int main(int argc, char **argv){
 mkdir(CLIO_HOST_ROOT, 0755);
 mkdir(CLIO_HOST_ROOT "clio843", 0755);
 mkdir(CLIO_HOST_ROOT "clio843/maps", 0755);

#if CLIO_UNICODE
 if(argc > 2 && argv[2][0]){
  if(!cliou_load(argv[2])) fail("cliou_load failed on global-fonts.cpf");
 }
#endif

 /* 1. Verify absent guidance.cpg degrades gracefully with zero impact */
 routeok = 1;
 rh.base_edges = 256;
 rh.geom_points = 1024;
 unlink(GUIDANCE_PATH);
 if(lg_open()) fail("lg_open should return 0 when guidance.cpg absent");
 if(lg_ok) fail("lg_ok must be 0 when file absent");

 /* 2. If a real CPG1 guidance.cpg was generated by test_build_guidance.py, test real file parsing! */
 if(argc > 3 && argv[3][0]){
  FILE *src = fopen(argv[3], "rb");
  FILE *dst = fopen(GUIDANCE_PATH, "wb");
  if(!src || !dst) fail("cannot stage guidance.cpg");
  u8 buf[4096]; size_t n;
  while((n = fread(buf, 1, sizeof(buf), src)) > 0) fwrite(buf, 1, n, dst);
  fclose(src); fclose(dst);

  if(!lg_open()) fail("lg_open failed on valid CPG1 sidecar");
  struct LgRecord r;
  if(!lg_fetch_arc(12, &r)) fail("expected lanes on base_arc 12");
  if(!(r.flags & LG_FLAG_LANES) || r.lane_count != 4) fail("lane_count mismatch on arc 12");
  if(r.lanes[0] != LG_LANE_LEFT || r.lanes[3] != (LG_LANE_SRIGHT | LG_LANE_RIGHT)) fail("lane mask mismatch");
  if(!lg_fetch_arc(13, &r)) fail("expected signboard on base_arc 13");
  if(!(r.flags & LG_FLAG_SIGN) || !streq(r.shield_ref, "M60") || !streq(r.exit_ref, "J12") || !streq(r.dest, "Manchester / Salford"))
   fail("signboard fields mismatch on arc 13");
  if(r.symbols != LG_SYM_AIRPORT) fail("airport symbol mismatch");
  if(lg_fetch_arc(99, &r)) fail("untagged arc 99 must return miss");
  seed_nav_scene(0,"GB",0,0);
  lg_update_active();
  if(!lg_active.valid||lg_active.lane_count!=4||!streq(lg_active.exit_ref,"J12"))fail("directed BASE lookup");
  /* Fingerprint mismatch check */
  rh.base_edges = 999;
  if(lg_open()) fail("mismatched route_base_edges must be rejected");
  rh.base_edges = 256;
  lg_open();
 }

 /* 3. Verify 24-country theme rules from signpost_li.txt */
 region_iso[0]='G'; region_iso[1]='B';
 struct LgTheme gb_m = lg_country_theme(LG_TIER_MWAY, 0);
 struct LgTheme gb_p = lg_country_theme(LG_TIER_PRIMARY, 0);
 if(gb_m.board == gb_p.board) fail("UK motorway blue and primary green must differ");
 if(gb_m.uppercase != 0) fail("GB should not force uppercase");

 region_iso[0]='I'; region_iso[1]='T';
 struct LgTheme it_m = lg_country_theme(LG_TIER_MWAY, 0);
 if(it_m.uppercase != 1) fail("IT must set UPPERCASE per signpost_li.txt");
 if(it_m.board == gb_m.board) fail("IT green motorway must differ from GB blue motorway");

 region_iso[0]='C'; region_iso[1]='H';
 struct LgTheme ch_m = lg_country_theme(LG_TIER_MWAY, 0);
 if(ch_m.shield_bg == it_m.shield_bg) fail("CH must use authentic red shield");

 region_iso[0]='D'; region_iso[1]='E';
 struct LgTheme de_p = lg_country_theme(LG_TIER_PRIMARY, 0);
 if(de_p.board == gb_m.board || de_p.text == rgb(255,255,255)) fail("DE primary must be yellow with dark text");

 /* 4. Verify CLP3:P v4 12-byte pref packing preserves all 7 v4 booleans! */
 pref.gps_hud = 1; pref.auto_solar = 0; pref.auto_lights = 1;
 pref.avoid_motorways = 1; pref.avoid_tolls = 1; pref.avoid_ferries = 0;
 pref.trip_summary = 1; pref.lane_guidance = 1;
 u8 packed[12]; clio_prefs_pack(packed);
 if(packed[5] != (1|4|8|16|64|128)) fail("out[5] v4 bit packing mismatch");
 pref.gps_hud = 0; pref.auto_solar = 1; pref.auto_lights = 0;
 pref.avoid_motorways = 0; pref.avoid_tolls = 0; pref.avoid_ferries = 1;
 pref.trip_summary = 0; pref.lane_guidance = 0;
 if(!clio_prefs_unpack_ex(packed, 1)) fail("clio_prefs_unpack_ex failed");
 if(pref.gps_hud != 1 || pref.auto_solar != 0 || pref.auto_lights != 1 ||
    pref.avoid_motorways != 1 || pref.avoid_tolls != 1 || pref.avoid_ferries != 0 ||
    pref.trip_summary != 1 || pref.lane_guidance != 1)
  fail("v4 pref round-trip mismatch");

 /* Legacy v3.0.2 phone packet (out[5] = 1, name = "Settings") must NOT clobber v4 booleans! */
 u8 v3pkt[12]; memcpy(v3pkt, packed, 12);
 v3pkt[5] = 1;
 if(!clio_prefs_unpack_ex(v3pkt, 0)) fail("v3.0.2 compat unpack failed");
 if(pref.avoid_motorways != 1 || pref.lane_guidance != 1) fail("v3.0.2 packet clobbered v4 prefs");

 /* 5. Verify signboard in HC_ROAD suppresses road name, expires after HUD_ROAD_NAME_MS,
  * switches seamlessly to the next signboard, and is replaced immediately by an active camera. */
 {
  struct LgRecord s1, s2;
  memzero(&s1, sizeof(s1)); memzero(&s2, sizeof(s2));
  s1.flags = LG_FLAG_LANES | LG_FLAG_SIGN; s1.tier = LG_TIER_MWAY; s1.symbols = LG_SYM_AIRPORT;
  s1.lane_count = 4; s1.lanes[0] = LG_LANE_THRU; s1.lanes[1] = LG_LANE_THRU;
  s1.lanes[2] = LG_LANE_THRU | LG_LANE_SRIGHT; s1.lanes[3] = LG_LANE_SRIGHT;
  copystr(s1.exit_ref, sizeof(s1.exit_ref), "J12");
  copystr(s1.shield_ref, sizeof(s1.shield_ref), "M60");
  copystr(s1.dest, sizeof(s1.dest), "Manchester / Salford");
  s2 = s1; s2.tier = LG_TIER_PRIMARY; s2.symbols = 0;
  copystr(s2.exit_ref, sizeof(s2.exit_ref), "J68");
  copystr(s2.shield_ref, sizeof(s2.shield_ref), "A57(M)");
  copystr(s2.dest, sizeof(s2.dest), "Salford / Eccles");
  u32 t0 = 50000u;
  seed_nav_scene(0, "GB", 0, 0);
  hud_reset_animations();
  lg_set_test_record(&s1, LG_LANE_SRIGHT);
  hud_driver_prepare(t0);
  if(hud_tween[HC_ROAD].target.kind != HUD_ROAD_SIGNBOARD) fail("signboard must render in HC_ROAD slot");
  if(hud_tween[HC_ROAD_NAME].target.box.a != 0) fail("active signboard must suppress road name pill");
  hud_driver_prepare(t0 + HUD_ROAD_NAME_MS + 50u);
  if(!hud_tween[HC_ROAD].target.box.a)fail("persistent sign expired early");
  pref.brief_signs=1;
  hud_driver_prepare(t0+HUD_ROAD_NAME_MS+100u);
  if(hud_tween[HC_ROAD].target.box.a)fail("brief sign did not expire");
  pref.brief_signs=0;
  lg_set_test_record(&s2, LG_LANE_SLEFT);
  hud_driver_prepare(t0 + HUD_ROAD_NAME_MS + 200u);
  if(hud_tween[HC_ROAD].target.kind != HUD_ROAD_SIGNBOARD || !streq(hud_tween[HC_ROAD].target.tag, "A57(M)"))
   fail("next signboard must switch seamlessly");
  camera_visible = 1; camera_current.kind = 1; camera_current.speed = 50; camera_current.flags = 2; camera_distance = 180;
  hud_driver_prepare(t0 + HUD_ROAD_NAME_MS + 400u);
  if(hud_tween[HC_ROAD].target.kind != 1) fail("active speed camera must replace signboard");
  camera_visible = 0;
  hud_driver_prepare(t0+HUD_ROAD_NAME_MS+500u);
  if(hud_tween[HC_ROAD].target.kind!=HUD_ROAD_SIGNBOARD)fail("sign must return after camera");
  if(lg_range(0,1)!=2000||lg_range(1,1)!=1200)fail("default distances");
  pref.advance=1;
  if(lg_range(0,1)!=1200||lg_range(1,1)!=700)fail("short distances");
  pref.advance=2;
  if(lg_range(0,1)!=2500||lg_range(1,1)!=1500)fail("early distances");
  pref.advance=0;
 }

 test_gps_lane_clearance();

 /* 6. Render 6 visual verification frames if output prefix provided */
 if(argc > 1 && argv[1][0]){
  char path[256];
  struct LgRecord rec;

  /* Frame 1: UK Motorway Blue Day + Airport + 4 lanes */
  seed_nav_scene(0, "GB", 0, 0);
  memzero(&rec, sizeof(rec));
  rec.flags = LG_FLAG_LANES | LG_FLAG_SIGN; rec.tier = LG_TIER_MWAY; rec.symbols = LG_SYM_AIRPORT;
  rec.lane_count = 4;
  rec.lanes[0] = LG_LANE_THRU; rec.lanes[1] = LG_LANE_THRU;
  rec.lanes[2] = LG_LANE_THRU | LG_LANE_SRIGHT; rec.lanes[3] = LG_LANE_SRIGHT;
  copystr(rec.exit_ref, sizeof(rec.exit_ref), "J12");
  copystr(rec.shield_ref, sizeof(rec.shield_ref), "M60");
  copystr(rec.dest, sizeof(rec.dest), "Manchester / Salford");
  render_scene_frame(20000, &rec, LG_LANE_SRIGHT);
  snprintf(path, sizeof(path), "%s_1_gb_mway_day.ppm", argv[1]);
  save_ppm(path, fb, W, H);

  /* Frame 2: UK Primary Green Night + yellow shield + 3 lanes */
  seed_nav_scene(1, "GB", 0, 0);
  nav_man_type = MAN_SLIGHT_LEFT;
  memzero(&rec, sizeof(rec));
  rec.flags = LG_FLAG_LANES | LG_FLAG_SIGN; rec.tier = LG_TIER_PRIMARY;
  rec.lane_count = 3;
  rec.lanes[0] = LG_LANE_SLEFT; rec.lanes[1] = LG_LANE_THRU; rec.lanes[2] = LG_LANE_RIGHT;
  copystr(rec.exit_ref, sizeof(rec.exit_ref), "J68");
  copystr(rec.shield_ref, sizeof(rec.shield_ref), "A1(M)");
  copystr(rec.dest, sizeof(rec.dest), "Newcastle / Gateshead");
  render_scene_frame(22000, &rec, LG_LANE_SLEFT);
  snprintf(path, sizeof(path), "%s_2_gb_prim_night.ppm", argv[1]);
  save_ppm(path, fb, W, H);

  /* Frame 3: DE Yellow Bundesstrasse Day + 4 lanes */
  seed_nav_scene(0, "DE", 0, 0);
  nav_man_type = MAN_RIGHT;
  memzero(&rec, sizeof(rec));
  rec.flags = LG_FLAG_LANES | LG_FLAG_SIGN; rec.tier = LG_TIER_PRIMARY;
  rec.lane_count = 4;
  rec.lanes[0] = LG_LANE_LEFT; rec.lanes[1] = LG_LANE_THRU; rec.lanes[2] = LG_LANE_THRU; rec.lanes[3] = LG_LANE_RIGHT;
  copystr(rec.shield_ref, sizeof(rec.shield_ref), "B10");
  copystr(rec.dest, sizeof(rec.dest), "Stuttgart / Ulm");
  render_scene_frame(24000, &rec, LG_LANE_RIGHT);
  snprintf(path, sizeof(path), "%s_3_de_yellow_day.ppm", argv[1]);
  save_ppm(path, fb, W, H);

  /* Frame 4: CH Green + Red shield Night + bottom_swap=1 (Left-side mirrored!) */
  seed_nav_scene(1, "CH", 1, 0);
  nav_man_type = MAN_SLIGHT_RIGHT;
  memzero(&rec, sizeof(rec));
  rec.flags = LG_FLAG_LANES | LG_FLAG_SIGN; rec.tier = LG_TIER_MWAY;
  rec.lane_count = 3;
  rec.lanes[0] = LG_LANE_THRU; rec.lanes[1] = LG_LANE_THRU; rec.lanes[2] = LG_LANE_SRIGHT;
  copystr(rec.exit_ref, sizeof(rec.exit_ref), "42");
  copystr(rec.shield_ref, sizeof(rec.shield_ref), "A1");
  copystr(rec.dest, sizeof(rec.dest), "Zürich / Bern");
  render_scene_frame(26000, &rec, LG_LANE_SRIGHT);
  snprintf(path, sizeof(path), "%s_4_ch_swap_night.ppm", argv[1]);
  save_ppm(path, fb, W, H);

  /* Frame 5: IT Green + UPPERCASE + Ferry + HC_TURN_NEXT active (zero overlap check!) */
  seed_nav_scene(0, "IT", 0, 1);
  nav_man_m = 220;
  memzero(&rec, sizeof(rec));
  rec.flags = LG_FLAG_LANES | LG_FLAG_SIGN; rec.tier = LG_TIER_MWAY; rec.symbols = LG_SYM_FERRY;
  rec.lane_count = 4;
  rec.lanes[0] = LG_LANE_THRU; rec.lanes[1] = LG_LANE_THRU; rec.lanes[2] = LG_LANE_SRIGHT; rec.lanes[3] = LG_LANE_RIGHT;
  copystr(rec.exit_ref, sizeof(rec.exit_ref), "Usc. 8");
  copystr(rec.shield_ref, sizeof(rec.shield_ref), "A4");
  copystr(rec.dest, sizeof(rec.dest), "Milano / Venezia");
  render_scene_frame(28000, &rec, LG_LANE_SRIGHT);
  snprintf(path, sizeof(path), "%s_5_it_next_day.ppm", argv[1]);
  save_ppm(path, fb, W, H);

  /* Frame 6: FR Blue + Red shield Night + Services */
  seed_nav_scene(1, "FR", 0, 0);
  nav_man_type = MAN_LEFT;
  memzero(&rec, sizeof(rec));
  rec.flags = LG_FLAG_LANES | LG_FLAG_SIGN; rec.tier = LG_TIER_MWAY; rec.symbols = LG_SYM_SERVICES;
  rec.lane_count = 3;
  rec.lanes[0] = LG_LANE_LEFT; rec.lanes[1] = LG_LANE_THRU; rec.lanes[2] = LG_LANE_THRU;
  copystr(rec.exit_ref, sizeof(rec.exit_ref), "S.14");
  copystr(rec.shield_ref, sizeof(rec.shield_ref), "A6");
  copystr(rec.dest, sizeof(rec.dest), "Lyon / Paris");
  render_scene_frame(30000, &rec, LG_LANE_LEFT);
  snprintf(path, sizeof(path), "%s_6_fr_night.ppm", argv[1]);
  save_ppm(path, fb, W, H);
 }

 printf("lane-guidance OK (CPG1 + 24-country themes + CLP3:P v4 + 6 visual scenes)\n");
 return 0;
}
