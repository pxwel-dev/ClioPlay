/* Native verification of ClioPlay v4.0 Live Weather (CLP3:W) & Live Road
 * Closures / Traffic Injection (CLP3:I): HC_CLOCK glyph + temp fallback,
 * non-spammy 20-min hazard banner cooldown, weather ETA scale, CH road-closure
 * avoidance (including shortcut blacklisting), mid-trip detour alert, and map
 * closure/delay marker rendering. */
#define HOST_TEST 1
#define main clio040_host_main
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void write_nav(const char*body){
 FILE*f=fopen(BT_NAV_PATH,"wb");assert(f);
 fputs(body,f);fclose(f);
}

static void test_collapsed_clock(u32 now){
 int old_freecam=freecam,old_swap=pref.top_swap,old_theme=theme_resolved;
 freecam=1;
 for(int night=0;night<=1;night++)for(int left=0;left<=1;left++){
  apply_palette(night);pref.top_swap=left;pref.gps_hud=0;
  hud_clock_prepare(now);
  struct HudCard standard=hud_tween[HC_CLOCK].target;
  pref.gps_hud=1;
  hud_clock_prepare(now);
  struct HudCard collapsed=hud_tween[HC_CLOCK].target;
  assert(collapsed.value==GPS_HUD_MIN&&standard.value==GPS_HUD_OFF);
  assert(collapsed.kind==standard.kind&&streq(collapsed.detail,standard.detail));
  assert(collapsed.title[5]==':'&&slen(collapsed.title)==8&&!memcmp(collapsed.title,standard.title,5));
  assert(collapsed.box.y==standard.box.y&&collapsed.box.h==standard.box.h);
  assert(collapsed.box.w==standard.box.w+HUD_CLOCK_SECONDS_W);
  assert((left?collapsed.box.x:collapsed.box.x+collapsed.box.w)==
         (left?standard.box.x:standard.box.x+standard.box.w));
  hud_settle_for_capture(now+400u);
  fill(0,0,W,H,C_MAP_BG);hud_draw_card(HC_CLOCK,now+400u);
 }
 pref.gps_hud=0;freecam=old_freecam;pref.top_swap=old_swap;apply_palette(old_theme);
 hud_clock_prepare(now);
}

static void test_weather_and_banners(void){
 u32 t=hud_now_ms();
 lw_reset();lt_clear_all();
 memzero(&car,sizeof(car));car.tempok=0;
 gps.fix=1;gps.hour=14;gps.min=30;gps.sec=0;gps.year=2026;gps.mon=1;gps.day=15;
 pref.units=1;pref.top_swap=0;pref.gps_hud=0;

 /* Baseline without weather -> ETA scale 1.00x (256), no temp shown when CAN absent. */
 assert(!lw_valid(t)&&lw_eta_scale_q8(t)==256u);
 hud_prepare(7,t,1);
 assert(hud_tween[HC_CLOCK].target.kind==0&&hud_tween[HC_CLOCK].target.detail[0]==0);
 test_collapsed_clock(t);

 /* Inject CLP3:W: Snow + Ice risk, -1 C, 42 km/h wind, 2 km vis, haz=ICE|SNOW, TTL=60 min. */
 u32 a=(LW_COND_ICE)|(42u<<8)|(2u<<16)|((LW_HAZ_ICE|LW_HAZ_SNOW)<<24);
 char pkt[256];
 snprintf(pkt,sizeof(pkt),"VER=3\nSEQ=50\nACTION=W\nLAT=0\nLON=0\nA=%u\nB=-1\nC=60\nNAME=Ice risk\n",a);
 write_nav(pkt);
 poll_phone_destination();phone_destination_apply();
 assert(lw_valid(t)&&lw_temp_c()==-1&&lw_cond()==LW_COND_ICE);
 assert(lw_eta_scale_q8(t)==294u); /* +15% */
 assert(lw_adjust_eta_ds(1000u,t)==1148u);

 /* HC_CLOCK uses live weather temp fallback (-1°C) and widens for 12x12 weather glyph. */
 hud_prepare(7,t,1);
 assert(hud_tween[HC_CLOCK].target.kind==LW_COND_ICE+1);
 assert(strstr(hud_tween[HC_CLOCK].target.detail,"-1"));
 test_collapsed_clock(t);

 /* CAN outside temp takes priority over phone weather temp when available! */
 car.tempok=1;car.temp=2;
 hud_prepare(7,t,1);
 assert(strstr(hud_tween[HC_CLOCK].target.detail,"2"));
 test_collapsed_clock(t);

 /* Non-spammy hazard banner: first ICE triggers banner for 6s. */
 assert(lw_banner_active(hud_now_ms())&&(lw_state.banner_haz&LW_HAZ_ICE));
 lw_dismiss_banner();
 assert(!lw_banner_active(hud_now_ms()));

 /* Same ICE hazard re-sent 3 min later MUST NOT re-pop banner (20 min cooldown). */
 u32 t2=hud_now_ms()+180000u;
 lw_apply(a,-1,60,"Ice risk",t2);
 assert(!lw_banner_active(t2));

 /* Fresh FOG hazard DOES pop banner! */
 u32 a_fog=(LW_COND_FOG)|(10u<<8)|(0u<<16)|(LW_HAZ_FOG<<24);
 lw_apply(a_fog,4,60,"Dense fog",t2+1000u);
 assert(lw_banner_active(t2+1000u)&&(lw_state.banner_haz&LW_HAZ_FOG));
 assert(lw_eta_scale_q8(t2+1000u)==276u); /* +8% */

 /* Verify exact symmetry of CLEAR and ICE 15x15 supersampled icons, and render
  * all 8 weather icons cleanly in Day & Night. */
 for(int y=0;y<LW_ICON_SIZE;y++){
  for(int x=0;x<LW_ICON_SIZE;x++){
   int i=y*LW_ICON_SIZE+x,ix=y*LW_ICON_SIZE+(LW_ICON_SIZE-1-x),iy=(LW_ICON_SIZE-1-y)*LW_ICON_SIZE+x;
   assert(lw_icon_primary[LW_COND_ICE][i]==lw_icon_primary[LW_COND_ICE][ix]);
   assert(lw_icon_primary[LW_COND_ICE][i]==lw_icon_primary[LW_COND_ICE][iy]);
   assert(lw_icon_accent[LW_COND_ICE][i]==lw_icon_accent[LW_COND_ICE][ix]);
   assert(lw_icon_accent[LW_COND_ICE][i]==lw_icon_accent[LW_COND_ICE][iy]);
   assert(lw_icon_primary[LW_COND_CLEAR][i]==lw_icon_primary[LW_COND_CLEAR][ix]);
   assert(lw_icon_primary[LW_COND_CLEAR][i]==lw_icon_primary[LW_COND_CLEAR][iy]);
  }
 }
 for(int night=0;night<=1;night++){
  apply_palette(night);fill(0,0,W,H,C_MAP_BG);
  for(u8 c=0;c<=LW_COND_ICE;c++)lw_draw_icon(16+c*24,16,c,15);
 }

 /* Render HC_CLOCK + Integrated HC_STATUS Weather Hazard in Day & Night (verify zero OOB/UBSan). */
 screen=SCR_MAP;modal=MOD_NONE;ts_active=0;rp_active=0;
 apply_palette(0);fill(0,0,W,H,C_MAP_BG);
 hud_prepare(7,t2+1000u,1);hud_draw_card(HC_CLOCK,t2+1000u);hud_draw_card(HC_STATUS,t2+1000u);
 assert((hud_tween[HC_STATUS].target.flags&HUD_WEATHER_ICON)!=0);
 apply_palette(1);fill(0,0,W,H,C_MAP_BG);
 hud_prepare(7,t2+1000u,1);hud_draw_card(HC_CLOCK,t2+1000u);hud_draw_card(HC_STATUS,t2+1000u);
 lw_reset();
}

static void test_road_closures_and_reroute(void){
 u32 t=hud_now_ms();
 lt_clear_all();
 assert(lt_active_count==0);

 /* Build an active route along lat=54.9800, lon=-1.7000 -> -1.6200. */
 gps.fix=1;gps.lat=track_lat=5498000;gps.lon=track_lon=-170000;track_valid=1;
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5498000,-162000,"East City",0};
 route_status=R_READY;route_head=0;route_n=5;
 for(int i=0;i<5;i++){
  route_lat[i]=5498000;route_lon[i]=-170000+i*2000;
  route_node[i]=ROUTE_NOARC;
  route_seg_m[i]=i?1200u:0u;route_seg_phys[i]=ROUTE_NOARC;
 }
 trip_need_route=0;

 /* Inject CLP3:I slot 0: Road Closed (sev=3) right on the active route ahead at lon=-1.6600! */
 u32 a0=(0u)|(LT_SEV_CLOSED<<8)|(300u<<16);
 char pkt[256];
 snprintf(pkt,sizeof(pkt),"VER=3\nSEQ=60\nACTION=I\nLAT=5498000\nLON=-166000\nA=%u\nB=45\nC=0\nNAME=A1 Closed\n",a0);
 write_nav(pkt);
 poll_phone_destination();phone_destination_apply();
 assert(lt_active_count==1&&lt_inc[0].active&&lt_inc[0].alerted==1);
 assert(trip_need_route==1); /* Automatically triggered reroute around closed road! */
 assert(hud_events[HUD_EVENT_TRAFFIC].left>0&&strcmp(hud_events[HUD_EVENT_TRAFFIC].text,ui_tr("Road closed ahead"))==0);

 /* Unsupported incident types from old clients cannot add or overwrite a closure. */
 assert(!lt_apply((2u<<8)|(250u<<16),30,5498200,-164000,"Old packet",t));
 assert(lt_active_count==1&&lt_inc[0].lon==-166000);
 assert(lt_apply(1u|(LT_SEV_CLOSED<<8)|(250u<<16),30,5498200,-164000,"Road closed",t));
 assert(lt_active_count==2);
 freecam=1;cam_lat=5498000;cam_lon=-165000;freecam_zoom=5;
 apply_palette(0);fill(0,0,W,H,C_MAP_BG);lt_draw_road_overlays(5);lt_draw_markers(5);
 apply_palette(1);fill(0,0,W,H,C_MAP_BG);lt_draw_road_overlays(5);lt_draw_markers(5);
 freecam=0;

 /* Clear slot 0 -> count becomes 1; clear-all (slot=8, sev=0) -> count becomes 0. */
 assert(lt_apply((0u)|(LT_SEV_CLEAR<<8),0,0,0,"",t));
 assert(lt_active_count==1&&!lt_inc[0].active&&lt_inc[1].active);
 assert(lt_apply((LIVE_INC_MAX)|(LT_SEV_CLEAR<<8),0,0,0,"",t));
 assert(lt_active_count==0);
 clear_trip();
}

static void test_incident_route_clipping(void){
 lt_clear_all();rp_active=0;trip.active=1;trip.count=1;
 route_status=R_READY;route_head=0;route_n=5;
 recenter_map();freecam=1;cam_lat=5498000;cam_lon=-165000;freecam_zoom=6;map_tilt_q8=0;
 freecam_course=0;freecam_course_valid=1;
 gps.fix=track_valid=1;track_q4_valid=0;track_lat=cam_lat;track_lon=cam_lon-180;
 visual_snap_reset();
 const int route_offsets[]={-180,-80,-70,80,170};
 for(int i=0;i<route_n;i++){
  route_lat[i]=cam_lat;route_lon[i]=cam_lon+route_offsets[i];
  route_seg_arc[i]=(i==2||i==3)?10u:ROUTE_NOARC;
  route_seg_phys[i]=(i==2||i==3)?20u:ROUTE_NOARC;
 }
 struct LiveIncident*inc=&lt_inc[0];
 inc->active=1;inc->arc_region=atlas_route_region;inc->lat=cam_lat;inc->lon=cam_lon-209;
 lt_active_count=1;lt_inc_add_arc(inc,10,20);
 const int poly_offsets[]={-240,-224,-210,180};
 for(int i=0;i<4;i++)lt_poly_push_back(inc,cam_lat,cam_lon+poly_offsets[i]);
 int centre_x,centre_y,left_x,left_y,right_x,right_y,full_x,full_y;
 world_to_screen(cam_lat,cam_lon,6,&centre_x,&centre_y);
 world_to_screen(cam_lat,cam_lon-130,6,&left_x,&left_y);
 world_to_screen(cam_lat,cam_lon+130,6,&right_x,&right_y);
 world_to_screen(cam_lat,cam_lon-30,6,&full_x,&full_y);
 for(int night=0;night<=1;night++){
  apply_palette(night);
  int xq,yq;
  assert(lt_inc_marker(inc,6,&xq,&yq));
  assert(iabs32((xq+128)/256-centre_x)<=1&&iabs32((yq+128)/256-centre_y)<=1);
  fill(0,0,W,H,C_MAP_BG);lt_draw_road_overlays(6);draw_route_overlay(6);
  assert(fb[centre_y*W+centre_x]==C_MAP_BG);
  assert(fb[left_y*W+left_x]==C_ROUTE&&fb[right_y*W+right_x]==C_ROUTE);
  lt_draw_markers(6);
  assert(fb[(centre_y-4)*W+centre_x+2]==C_ROAD_CLOSED);

  /* Once a diversion switches the active route off this incident's arcs, both
   * the road highlight AND signage disappear while the incident stays active
   * in memory for routing avoidance. */
  route_seg_arc[2]=route_seg_arc[3]=99u;
  route_seg_phys[2]=route_seg_phys[3]=99u;
  assert(!lt_inc_on_route(inc)&&lt_active_count==1);
  fill(0,0,W,H,C_MAP_BG);lt_draw_road_overlays(6);lt_draw_markers(6);
  assert(fb[centre_y*W+centre_x]==C_MAP_BG);
  assert(fb[left_y*W+left_x]==C_MAP_BG);
  assert(fb[(centre_y-4)*W+centre_x+2]==C_MAP_BG);
  assert(fb[(full_y-4)*W+full_x+2]==C_MAP_BG);
  route_seg_arc[2]=route_seg_arc[3]=10u;
  route_seg_phys[2]=route_seg_phys[3]=20u;

  /* Driving without a route retains both affected road draw and marker. */
  trip.active=0;
  assert(lt_inc_marker(inc,6,&xq,&yq));
  assert(iabs32((xq+128)/256-full_x)<=1&&iabs32((yq+128)/256-full_y)<=1);
  fill(0,0,W,H,C_MAP_BG);lt_draw_road_overlays(6);
  assert(fb[left_y*W+left_x]==C_ROAD_CLOSED);
  lt_draw_markers(6);
  assert(fb[(full_y-4)*W+full_x+2]==C_ROAD_CLOSED);
  trip.active=1;
 }
 lt_clear_all();clear_trip();recenter_map();
}

static void test_shutdown_clears_stale_live_info(void){
 u32 now=hud_now_ms();
 lw_reset();lt_clear_all();hud_status_reset();
 u32 wa=(LW_COND_ICE)|(48u<<8)|(2u<<16)|(LW_HAZ_ICE<<24);
 lw_apply(wa,-1,60u,"Ice risk",now);
 assert(lw_valid(now)&&hud_events[HUD_EVENT_WEATHER].left>0);
 assert(lt_apply((0u)|(LT_SEV_CLOSED<<8)|(250u<<16),60,5498000,-166000,"A1 Closed",now));
 hud_event_set(HUD_EVENT_TRAFFIC,ui_tr("Road closed ahead"),HUD_ERROR);
 ml_offer_kind=3;traffic_offer_n=2;
 write_nav("VER=3\nSEQ=77\nACTION=W\nLAT=0\nLON=0\nA=1\nB=5\nC=60\nNAME=Rain\n");
 assert(path_exists(BT_NAV_PATH));

 /* Shutdown clears weather and road closures. */
 shutdown_flush_all(now);
 assert(!lw_valid(now)&&!lw_state.valid);
 assert(lt_active_count==0&&!lt_inc[0].active);
 assert(hud_events[HUD_EVENT_WEATHER].left==0&&hud_events[HUD_EVENT_TRAFFIC].left==0);
 assert(traffic_offer_n==0&&ml_offer_kind==0);
 assert(!path_exists(BT_NAV_PATH));

 /* Reloading persisted prefs/trip does not resurrect live weather or incidents. */
 load_prefs();load_trip();
 assert(!lw_valid(now)&&lt_active_count==0);
}

static void test_real_ch_closure_detour(const char*cpr,const char*qad){
 route_cancel();trip_plan_reset();rp_close();lt_clear_all();
 mkdir(CLIO_HOST_ROOT "clio843",0777);mkdir(CLIO_HOST_ROOT "clio843/maps",0777);
 unlink(ROUTE_PATH);unlink(QADJ_PATH);
 assert(symlink(cpr,ROUTE_PATH)==0);
 if(qad&&qad[0])assert(symlink(qad,QADJ_PATH)==0);
 atlas_ready=0;assert(load_route_data());

 gps.fix=1;gps.mph10=0;gps.lat=track_lat=5498000;gps.lon=track_lon=-169500;track_valid=1;
 pref.avoid_motorways=pref.avoid_tolls=pref.avoid_ferries=0;
 /* Baseline takes Corridor 1 (North Motorway at lat=54.990, lon=-1.650). */
 assert(route_start(5498000,-160500));
 for(int i=0;i<20000&&route_status==R_CALC;i++)route_service_until(s_now_ms()+20u);
 assert(route_status==R_READY);
 u32 base_cost=route_result_cost;

 /* Inject Road Closed right on Corridor 1 Motorway midpoint (54.990, -1.650)! */
 assert(lt_apply((0u)|(LT_SEV_CLOSED<<8)|(300u<<16),60,5499000,-165000,"M1 Closed",s_now_ms()));
 assert(lt_inc[0].arc_valid);

 /* Re-route: CH MUST avoid closed Corridor 1 (even through shortcuts!) and detour onto Corridor 2! */
 assert(route_start(5498000,-160500));
 for(int i=0;i<20000&&route_status==R_CALC;i++)route_service_until(s_now_ms()+20u);
 assert(route_status==R_READY&&!route_query_avoid_soft);
 assert(route_result_cost>base_cost);
 for(int i=route_head+1;i<route_n;i++){
  assert(route_seg_phys[i]!=lt_inc[0].arc_phys);
 }
 printf("  Real CH live road-closure detour verified: baseline=%u ds -> detour=%u ds (bad_shortcuts=%d)\n",base_cost,route_result_cost,lt_bad_ch_n);
 lt_clear_all();route_cancel();
}

int main(int argc,char**argv){
 mkdir(CLIO_HOST_ROOT "clio843",0777);
 test_weather_and_banners();
 test_road_closures_and_reroute();
 test_incident_route_clipping();
 test_shutdown_clears_stale_live_info();
 if(argc>=2)test_real_ch_closure_detour(argv[1],argc>=3?argv[2]:0);
 puts("Live weather (CLP3:W), hazard banners, ETA scaling & live road closures (CLP3:I) passed.");
 return 0;
}
