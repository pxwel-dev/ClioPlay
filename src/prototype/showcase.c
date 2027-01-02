/* Native, host-only documentation drives. Keep rapid regression inputs and
 * interactive test artefacts out of the public recordings. No device I/O. */
#include <time.h>
#include <assert.h>
static time_t showcase_time(time_t *out){
 time_t epoch=1767272400; /* fixed simulated GPS time, independent of capture date */
 if(out)*out=epoch;
 return epoch;
}
#define time showcase_time
#include "runtime.c"
#undef time

static FILE *movie;
static void write_tick(const u16 *pixels){
 if(movie&&sample_camera&&camera_visible&&camera_current.id==98765){
  assert(camera_current.lat==em_camera.lat&&camera_current.lon==em_camera.lon);
  assert(camera_distance==em_camera_remaining()&&camera_distance>5&&camera_distance<=(u32)em_camera_span+2);
 }
 if(movie&&fwrite(pixels,2,FB_PIX,movie)!=FB_PIX)abort();
}
static void wait_ticks(int n){
 for(int i=0;i<n;i++){em_clock_offset+=40;write_tick(demo_frame());}
}
static void press(int code,int ticks){demo_key(code);wait_ticks(ticks);}
static void twice(void){press(K_BACK,4);press(K_BACK,19);}
static void begin(const char *name,int lead){
 char path[128];snprintf(path,sizeof(path),"%s.rgb565",name);
 assert(!movie);movie=fopen(path,"wb");assert(movie);
 fprintf(stderr,"Recording %s\n",name);
 wait_ticks(lead);
}
static void finish(void){
 assert(movie);if(fclose(movie))abort();movie=NULL;
}
static void cabin(int id,int night){
 ap_preset(&appearance,id);pref.theme=night?THEME_NIGHT:THEME_DAY;
 apply_palette(night);render_background_dirty=1;
 FILE *recording=movie;movie=NULL;wait_ticks(18);movie=recording;
}
static void widget(int id){
 pref.dash_card=id;render_background_dirty=1;wait_ticks(16);
}
static void startup(void){
 /* Play the production wake cache, then run its real 250 ms compositor
  * against the first stable map. Do not re-implement the easing in GIF code. */
 static const int ids[]={AP_SCENIC,AP_CLIO_ORANGE,AP_MEGANE,AP_LAGUNA,AP_FACTORY};
 static u16 handoff[FB_PIX];
 begin("startup",0);
 for(int i=0;i<5;i++){
  cabin(ids[i],1);
  boot_fade_prepare_wake(1);assert(boot_fade.image&&wake_dial.base);
  for(int f=0;f<=WAKE_COUNT;f++){
   if(f)boot_wake_sample(f);
   write_tick(boot_fade.image);
  }
  boot_wake_release();
  for(int f=0;f<12;f++)write_tick(boot_fade.image);
  u16 (*saved)[FB_PIX]=render_fb;render_fb=&handoff;
  for(int t=0;t<=280;t+=40){
   memcpy(handoff,display_fb,sizeof(handoff));
   boot_fade_apply(1000+t);write_tick(handoff);
  }
  render_fb=saved;assert(!boot_fade.image);
  wait_ticks(26);
 }
 finish();
 begin("themes",0);
 for(int i=0;i<2;i++)for(int night=0;night<2;night++){
  cabin(i?AP_CLIO_ORANGE:AP_LAGUNA,night);wait_ticks(45);
 }
 finish();
}
static void parked(void){
 cabin(AP_SCENIC,1);
 begin("weather",29);press(K_DOWN,39);press(K_UP,23);press(K_SR,62);
 assert(dash_active_card()==DASH_CARD_WEATHER&&forecast_panel.slot[5].valid);
 press(K_ESC,18);finish();
 begin("widgets",22);
 for(int n=0;n<6;n++)press(K_SR,39);
 assert(dash_active_card()==DASH_CARD_NEARBY);finish();
 begin("tabs",34);for(int n=0;n<4;n++)press(K_SR,34);
 assert(dash_phone_recent());press(K_ESC,28);finish();
 begin("calls",19);press(K_DOWN,21);press(K_ENTER,65);assert(handset.state==CALL_ACTIVE);
 press(308,24);press(K_SR,34);press(K_DOWN,18);press(K_ENTER,58);assert(handset.state==CALL_ACTIVE);
 press(308,23);finish();
 widget(DASH_CARD_GPS);
 begin("menu",17);press(K_MENU,36);press(K_DOWN,20);press(K_BACK,24);finish();
 begin("layout",14);press(K_MENU,28);
 for(int i=0;i<=settings_first_group();i++)press(K_DOWN,10);
 press(K_ENTER,30);assert(sheet_page==P_LAYOUT);press(K_RIGHT,28);
 press(K_DOWN,15);press(K_RIGHT,25);press(K_BACK,16);press(K_BACK,44);
 assert(pref.map_right&&pref.wide_map&&!sheet_page);finish();
 begin("confirm",14);press(305,25);for(int i=0;i<7;i++)press(K_DOWN,9);
 press(K_ENTER,38);assert(sheet_page==P_CONFIRM&&sheet_focus==1);press(K_ENTER,26);finish();
 press(K_BACK,16);press(K_BACK,18);pref.map_right=pref.wide_map=0;wait_ticks(25);
 begin("hub",22);press(K_MAP,48);assert(rp_active);press(K_MAP,24);finish();
 begin("trips-menu",15);press(K_MAP,32);press(K_MENU,39);assert(sheet_page==P_SETTINGS&&!rp_active);
 press(K_BACK,28);finish();
 press(K_MAP,35);
 for(int i=0;i<RP_IDLE_COUNT&&rp_idle_focus!=RP_IDLE_EXPLORE;i++)press(K_RIGHT,10);
 assert(rp_idle_focus==RP_IDLE_EXPLORE);
 begin("prompt",21);press(K_ENTER,29);
 if(active_zoom()==MAX_EXPLORE_ZOOM)press(K_ESC,15);
 for(int z=active_zoom();z<MAX_EXPLORE_ZOOM;z++)press(K_SR,10);
 assert(active_zoom()==MAX_EXPLORE_ZOOM);
 s32 point_lat=cam_lat,point_lon=cam_lon;
 /* Follow Chancery Lane west towards Brown Street. */
 for(int i=0;i<12;i++)press(K_LEFT,4);
 press(K_UP,8);
 assert(cam_lat==point_lat+1&&cam_lon==point_lon-12);
 wait_ticks(12);press(K_ENTER,38);
 assert(rp_explore_confirm);press(K_RIGHT,20);press(K_ENTER,22);finish();
 press(K_MAP,32);
 widget(DASH_CARD_NAV);
 begin("quick-go",28);press(K_DOWN,25);press(K_ENTER,78);
 assert(trip.active&&route_status==R_READY);finish();press(301,40);
 assert(!trip.active&&!rp_active);
}
static void audio(void){
 song=0;sample_song();cabin(AP_CLIO_ORANGE,1);widget(DASH_CARD_WEATHER);
 begin("sources",22);for(int n=0;n<6;n++)press(310,35);finish();
 begin("reconnect",18);press(K_ENTER,32);press(306,39);press(306,54);
 assert(!btui.playing&&dash_stack.media);press(K_ENTER,26);finish();
 wait_ticks(105);
 begin("marquee",24);press(K_RIGHT,34);
 copystr(btui.title,sizeof(btui.title),"Northern Lights – Live at the Riverside");
 copystr(btui.artist,sizeof(btui.artist),"Northern Signals · featuring Mira Vale");
 wait_ticks(175);assert(dash_track.scroll);press(K_LEFT,27);finish();
 pref.dash_media_status=1;wait_ticks(100);
 begin("audio-stack",18);press(310,18);set_volume(17);wait_ticks(24);
 press(310,28);press(310,33);finish();
 for(int n=0;n<3;n++)press(310,15);
 wait_ticks(110);
 begin("media-status",18);press(K_RIGHT,34);press(K_ENTER,31);press(K_ENTER,31);press(K_LEFT,38);finish();
 wait_ticks(112);pref.dash_media_status=0;widget(DASH_CARD_GPS);
 press(K_BACK,32);assert(dash_expanded);
 begin("transport",22);press(K_RIGHT,33);press(K_ENTER,32);press(K_ENTER,30);press(K_LEFT,33);finish();
 wait_ticks(115);
 begin("street",17);hud_last_road[0]=0;render_background_dirty=1;wait_ticks(45);
 assert(dash_presented_road.a&&dash_presented_road.y+dash_presented_road.h==DASH_PILL_Y+DASH_PILL_H);
 hud_road_at=hud_now_ms()-HUD_ROAD_NAME_MS;
 render_background_dirty=1;wait_ticks(22);assert(!dash_presented_road.a);finish();
 press(K_BACK,24);
 begin("notice",18);hud_queue_notice("Alex Rivera",HUD_INFO,"Meet at the station");wait_ticks(119);finish();
 press(K_MAP,38);
 begin("preview-status",16);press(310,20);set_volume(21);wait_ticks(34);press(308,42);assert(dash_phone_overlay());
 press(K_DOWN,13);press(K_ENTER,24);finish();
 for(int n=0;n<5;n++)press(310,12);
 wait_ticks(110);
}
static void phone(void){
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 press(306,122);assert(!btui.connected);
 begin("pairing",17);menu_open(P_PHONE,0,hud_now_ms());wait_ticks(32);press(K_ENTER,54);
 assert(sheet_page==P_PAIR&&!menu_pair_connected);press(306,48);assert(menu_pair_connected);
 press(K_ENTER,19);menu_close(hud_now_ms());wait_ticks(32);finish();
 if(!btui.playing)press(K_ENTER,25);
 wait_ticks(108);
 begin("sync",21);press(311,34);assert(qr_pill_active==1);
 for(int i=1;i<qr_pill_total;i++)press(311,11);
 press(311,48);assert(!qr_pill_active);finish();
 begin("call-map",22);press(308,36);press(K_ENTER,40);assert(handset.state==CALL_ACTIVE);
 press(K_BACK,46);assert(dash_expanded);press(K_BACK,31);press(308,29);finish();
 ts_reset_for_wake();
 struct MobJourney sj1={.origin={5346900,-228500},.dest={5347710,-225550},.depart=800000000u,.serial=901u,.distance=18340u,.duration=1140u};
 ts_live.cur.moving_s=1020u;ts_live.cur.max_mph10=500u;
 ts_commit_mobility_receipt(&sj1);
 copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Salford Quays");
 ts_finalize_receipt(hud_now_ms(),0);
 ts_reset_live();
 struct MobJourney sj2={.origin={5347710,-225550},.dest={5346320,-229100},.depart=800001800u,.serial=902u,.distance=14550u,.duration=1300u};
 ts_live.cur.moving_s=1160u;ts_live.cur.max_mph10=560u;
 ts_commit_mobility_receipt(&sj2);
 copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Old Trafford");
 ts_finalize_receipt(hud_now_ms(),0);
 begin("shutdown",19);assert(ts_open(TS_SHUTDOWN,hud_now_ms()));wait_ticks(51);
 assert(phone_qr_command('A',1));wait_ticks(20);assert(phone_qr_command('D',0));wait_ticks(36);
 ts_close();wait_ticks(24);finish();
 ts_reset_for_wake();
}
static void drive(void){
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 song=0;sample_song();press(301,213);assert(trip.active&&route_status==R_READY&&em_speed>0);
 begin("motion",36);press(K_BACK,38);assert(dash_expanded);
 twice();assert(deck_view.only&&!dash_expanded);wait_ticks(26);
 press(K_MAP,74);assert(rp_active&&rp_choice_tabs()>1);
 press(K_MAP,32);assert(!rp_active&&deck_view.only);
 press(K_BACK,28);assert(!deck_view.only&&!dash_expanded);finish();
 begin("guidance",22);press(307,71);assert(camera_visible);
 sample_camera=0;camera_clear();wait_ticks(30);finish();
 /* Resolve the stationary fix before the first captured frame. At low
  * speed the normal road scan can otherwise reuse the last driving limit. */
 em_follow=0;em_speed=0;em_gps();
 roadctx_pos_valid=0;update_road_context();wait_ticks(50);
 assert(streq(dash_card(HC_SPEED)->detail,"--"));
 begin("alternatives",16);press(K_MAP,48);assert(rp_active&&rp_choice_tabs()>1);
 int choices=rp_choice_tabs();
 if(rp_focus_zone==RP_ZONE_ACTIONS)press(K_DOWN,18);
 assert(rp_focus_zone==RP_ZONE_ROUTES);
 for(int i=0;i<choices;i++){
  if(i)press(K_RIGHT,42);
  assert(rp_view()->selected==i);
 }
 for(int i=0;i<6&&!(rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);i++)press(K_RIGHT,14);
 press(K_ENTER,41);assert(rp_drawer_open);press(K_BACK,23);press(K_MAP,24);
 assert(streq(dash_card(HC_SPEED)->detail,"--"));finish();
 begin("journey",19);press(K_SR,37);press(K_SR,44);press(K_SR,49);
 assert(dash_active_card()==DASH_CARD_INTEL&&route_prediction(hud_now_ms()).personal);
 press(K_DOWN,45);assert(dash_pages[DASH_CARD_INTEL]);press(K_UP,15);press(K_SR,39);finish();
 u32 live_cost=route_result_cost;int live_n=route_n,live_head=route_head;
 press(K_SR,15);assert(dash_active_card()==DASH_CARD_DYNAMICS);
 press(K_SR,25);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_row_count()>0);
 for(int t=0;t<100&&!nearby_cost.valid[0];t++)wait_ticks(1);
 assert(nearby_cost.valid[0]&&nearby_cost_current());
 /* Verify the cost-only result against the full geometry solver. */
 if(nearby_insert_index(&nearby_pois[0])==trip.active_idx){
  s32 la[128],lo[128];u16 points;u32 a,b,metres;
  struct NearbyPoi*p=&nearby_pois[0];struct TripTarget*dest=trip_current();
  nearby_probe_cancel();
  assert(tp_solve_preview_leg(car_lat(),car_lon(),p->lat,p->lon,la,lo,128,&points,&a,&metres));
  assert(tp_solve_preview_leg(p->lat,p->lon,dest->lat,dest->lon,la,lo,128,&points,&b,&metres));
  u32 spent=route_mul_q16(route_seg_cost[route_head+1],ni_offer_head_fraction());
  u32 base=live_cost>spent?live_cost-spent:0;
  assert(nearby_cost.extra[0]==(a+b>base?a+b-base:0));
 }
 assert(route_n==live_n&&route_head==live_head&&route_result_cost==live_cost);
 begin("nearby",28);press(K_DOWN,24);press(K_ENTER,36);assert(dash_nearby_pick);
 press(K_DOWN,30);press(K_BACK,25);finish();
 widget(DASH_CARD_GPS);
 struct LgRecord record={.flags=LG_FLAG_LANES|LG_FLAG_SIGN,.tier=LG_TIER_MWAY,.lane_count=4,
  .lanes={LG_LANE_THRU,LG_LANE_THRU,LG_LANE_THRU|LG_LANE_SRIGHT,LG_LANE_SRIGHT}};
 copystr(record.shield_ref,sizeof(record.shield_ref),"M60");copystr(record.exit_ref,sizeof(record.exit_ref),"J12");
 copystr(record.dest,sizeof(record.dest),"Manchester / Salford");
 int old_lg=lg_ok;lg_set_test_record(&record,LG_LANE_SRIGHT);wait_ticks(23);
 assert(lg_hud_cache.valid);
 begin("motorway",35);em_camera_place(s_now_ms(),18);wait_ticks(43);assert(camera_visible);
 sample_camera=0;camera_clear();wait_ticks(45);press(K_BACK,42);press(K_BACK,24);finish();
 lg_set_test_record(0,0);lg_ok=old_lg;wait_ticks(22);
 press(K_MAP,41);begin("route-call",32);press(308,42);assert(!rp_active&&dash_phone_overlay());
 press(K_ENTER,45);assert(handset.state==CALL_ACTIVE&&trip.active);
 press(K_BACK,42);press(308,28);press(K_BACK,26);finish();
 pref.map_right=pref.wide_map=1;wait_ticks(29);
 begin("mirrored",27);press(K_MAP,54);press(K_MAP,37);finish();
 cabin(AP_LAGUNA,0);
 begin("sides",24);em_camera_place(s_now_ms(),26);wait_ticks(36);press(K_BACK,34);press(K_RIGHT,40);press(K_BACK,31);finish();
 wait_ticks(110);cabin(AP_SCENIC,1);
 assert(trip_add_stop("Meet Alex",5347124,-226045));
 wait_ticks(190);assert(route_status==R_READY&&trip.count==2);
 begin("itinerary",22);press(K_MAP,85);
 assert(rp_active&&rp_leg==0&&rp_future&&rp_view()->count);
 press(K_DOWN,62);assert(rp_leg==1&&rp_view()->count&&!rp_loading());
 press(K_DOWN,45);assert(rp_leg==0&&rp_view()->count);press(K_MAP,27);finish();
}
static int intel_accept_reached(int idx,int kind,s32 saving_ds){
 int n=1,guard=0;
 traffic_path[0]=(struct TrafficPoint){route_lat[traffic_begin_idx],route_lon[traffic_begin_idx],route_node[traffic_begin_idx],0,ROUTE_NOARC,ROUTE_NOARC,0};
 while(traffic_states[idx].next>=0){
  if(++guard>TRAFFIC_SEARCH_MAX)return 0;
  struct CprArc a;struct CprBase b;
  if(!traffic_append_arc(idx,&a,&b,&n))return 0;
  idx=traffic_states[idx].next;
 }
 if(!traffic_path_joins(n)||traffic_path_turns_back(n)||traffic_path_revisits_route(n))return 0;
 if(route_n-(traffic_join_idx-traffic_begin_idx)+(n-1)>ROUTE_PATH_MAX)return 0;
 traffic_offer_n=n;traffic_saving=saving_ds>0?(u32)saving_ds:0u;ml_offer_kind=kind;
 traffic_warn=(kind==0);
 if(kind==0){
  /* Seed historical congestion on the bypassed section so ni_route_service
   * keeps the offer valid during the approach to the fork. */
  u32 ep=mob_time(s_now_ms());if(ep==MOB_UNKNOWN)ep=1767272400u;
  u32 bk=mob_bucket(ep);
  memzero(mob.road,sizeof(mob.road));
  for(int i=traffic_begin_idx+1;i<=traffic_join_idx;){
   u32 arc=route_seg_arc[i];while(i<=traffic_join_idx&&route_seg_arc[i]==arc)i++;
   u32 full=0,key=traffic_key_for_arc(arc,&full);
   if(!key||!full)continue;
   for(int d=0;d<2;d++){
    struct MobRoad*r=mob_road_find(key,(bk+(u32)d)%84u,1);
    if(r){r->stamp=mob.serial;r->mean_ds=sat_add32(full*5u,600u);r->count=20;}
   }
  }
 }
 if(!traffic_prepare_offer()){traffic_offer_n=0;traffic_saving=0;ml_offer_kind=0;ni_offer_view.valid=0;return 0;}
 u32 alt_cost=3000u,old_cost=(u32)((s32)alt_cost+saving_ds);
 ni_offer_set_costs(old_cost,alt_cost);
 render_background_dirty=1;
 return 1;
}
static int intel_fork_indices(int*out_main,int*out_alt){
 if(!traffic_offer_valid())return 0;
 int da=1;
 while(da<traffic_offer_n&&traffic_shared_alt[da])da++;
 if(da>=traffic_offer_n)return 0;
 s32 flat=traffic_path[da-1].lat,flon=traffic_path[da-1].lon;
 int dm=traffic_begin_idx;
 u32 best=0xffffffffu;
 for(int i=traffic_begin_idx;i<=traffic_join_idx&&i<route_n;i++){
  u32 d=route_point_d2(route_lat[i],route_lon[i],flat,flon);
  if(d<best){best=d;dm=i;}
 }
 if(out_main)*out_main=dm;
 if(out_alt)*out_alt=da;
 return dm+1<route_n&&da<traffic_offer_n;
}
static double intel_fork_angle(int dm,int da){
 double mb=drive_bearing_deg(route_lat[dm],route_lon[dm],route_lat[dm+1],route_lon[dm+1]);
 double ab=drive_bearing_deg(traffic_path[da-1].lat,traffic_path[da-1].lon,traffic_path[da].lat,traffic_path[da].lon);
 double d=fabs(ab-mb);if(d>180.)d=360.-d;
 return d;
}
static int intel_detour_clean(int dm){
 double fa=intel_fork_angle(dm,1);
 if(fa<40.||fa>100.)return 0;
 double prev_b=drive_bearing_deg(traffic_path[0].lat,traffic_path[0].lon,traffic_path[1].lat,traffic_path[1].lon);
 double run_m=0.;
 for(int i=1;i+1<traffic_offer_n&&run_m<180.;i++){
  double seg_m=drive_distance(traffic_path[i].lat,traffic_path[i].lon,traffic_path[i+1].lat,traffic_path[i+1].lon);
  run_m+=seg_m;
  if(seg_m<2.)continue;
  double nb=drive_bearing_deg(traffic_path[i].lat,traffic_path[i].lon,traffic_path[i+1].lat,traffic_path[i+1].lon);
  double diff=fabs(nb-prev_b);if(diff>180.)diff=360.-diff;
  if(diff>100.)return 0;
  prev_b=nb;
 }
 return 1;
}
static int intel_find_detour(int kind,s32 saving_ds,u32 min_ahead_m){
 /* Find a real legal street detour ahead of the car on the active Manchester
  * route whose visible branch splits cleanly right at traffic_begin_idx
  * (da == 1, no shared stem, clear turn angle 40-110 deg, no hairpins). */
 u32 now=s_now_ms();
 u32 ahead=0;
 int from=-1;
 for(int i=route_head+1;i<route_n-10;i++){
  ahead=sat_add32(ahead,route_seg_m[i]);
  if(ahead>=min_ahead_m&&route_node[i]!=ROUTE_NOARC&&route_seg_arc[i+1]!=ROUTE_NOARC){from=i;break;}
 }
 if(from<0)return 0;
 for(int try_off=0;try_off<=220;try_off+=1){
  int f2=from+try_off;
  if(f2>=route_n-15||route_node[f2]==ROUTE_NOARC||route_seg_arc[f2+1]==ROUTE_NOARC)continue;
  u32 ba2=route_seg_arc[f2+1],raw2=0,span_m=0;
  int j2=-1;
  for(int k=f2+1;k<route_n;k++){
   raw2=sat_add32(raw2,route_seg_cost[k]);
   span_m=sat_add32(span_m,route_seg_m[k]);
   if(span_m>=320u&&route_node[k]!=ROUTE_NOARC&&raw2>=240u){j2=k;break;}
  }
  if(j2<0)continue;
  traffic_reset_offer();traffic_search_kind=0;
  if(traffic_search_start(f2,j2,ba2,raw2,0,now)){
   for(int step=0;step<2000&&traffic_searching;step++){
    int b=traffic_heap_n?(int)traffic_heap[1]:-1;
    if(b>=0&&!traffic_states[b].done&&traffic_states[b].node==route_node[traffic_begin_idx]){
     if(intel_accept_reached(b,kind,saving_ds)){
      traffic_search_cancel();
      int dm=0,da=0;
      if(intel_fork_indices(&dm,&da)&&da==1&&dm==traffic_begin_idx&&
         traffic_offer_n>=4&&intel_detour_clean(dm)&&
         drive_distance(traffic_path[0].lat,traffic_path[0].lon,traffic_path[2].lat,traffic_path[2].lon)>=35.)
       return 1;
      traffic_reset_offer();
      break;
     }
    }
    traffic_search_step(now);
   }
  }
 }
 return 0;
}
static void intel_drive_fork_scene(const char*clip_name,int kind,s32 saving_ds,u32 min_ahead_m){
 assert(intel_find_detour(kind,saving_ds,min_ahead_m));
 int dm=traffic_begin_idx,da=1;
 int saved_a=traffic_begin_idx,saved_b=traffic_join_idx,saved_n=traffic_offer_n;
 u32 saved_sav=traffic_saving;s32 saved_dmin=ni_offer_display_minutes();
 /* Keep the simulated traffic/usual offer stable while the vehicle drives into
  * the fork and turns onto the alternate branch. */
 ni_route_eval_serial=traffic_offer_serial;ni_route_eval_at=s_now_ms();ni_route_eval_weather_used=0;
 /* Place the vehicle ~50 m before the fork (interpolating inside long segments)
  * so the fork and dashed alternate branch are right ahead from frame 1. */
 int start_idx=dm;u32 back=0;
 while(start_idx>route_head&&back<52u){back=sat_add32(back,route_seg_m[start_idx]);start_idx--;}
 route_trim_prefix(start_idx);
 double slat=route_lat[start_idx],slon=route_lon[start_idx];
 if(back>56u&&route_seg_m[start_idx+1]>0u){
  double excess=(double)(back-52u)/(double)route_seg_m[start_idx+1];
  if(excess>0.&&excess<0.95){
   slat+=(route_lat[start_idx+1]-route_lat[start_idx])*excess;
   slon+=(route_lon[start_idx+1]-route_lon[start_idx])*excess;
  }
 }
 em_lat=(s32)llround(slat);em_lon=(s32)llround(slon);
 em_course=(int)llround(drive_bearing_deg(route_lat[start_idx],route_lon[start_idx],route_lat[start_idx+1],route_lon[start_idx+1]));
 em_course=(em_course+360)%360;
 em_speed=170;drive_reset();drive_lat=slat;drive_lon=slon;drive_velocity=17.;drive_index=start_idx+1;
 drive_n=route_n;drive_rev=traffic_route_revision;drive_graph=route_data_generation;
 em_follow=1;em_gps();track_valid=0;track_q4_valid=0;
 update_smooth_track();display_course=em_course;display_course_valid=1;
 update_visual_snap(active_zoom(),1);update_road_context();
 ni_offer_update_distance();render_background_dirty=1;
 wait_ticks(8);
 begin(clip_name,0);
 /* 1. Approach the fork smoothly right up to the corner vertex (zero teleport!). */
 mob_recording=1;mob_started=1;ni_passive_notice.valid=0;
 ni_branch_begin(&ni_route_branch,traffic_offer_serial,traffic_route_revision);
 for(int t=0;t<160&&drive_index<=dm&&drive_distance(drive_lat,drive_lon,route_lat[dm],route_lon[dm])>0.8;t++){
  traffic_scan_ms=s_now_ms();
  ni_route_eval_serial=traffic_offer_serial;ni_route_eval_at=s_now_ms();
  ni_offer_update_distance();
  if(!(t&1))em_gps();
  wait_ticks(1);
 }
 /* 2. Physically turn onto the dashed alternate branch (traffic_path[0..])
  *    continuously from (drive_lat, drive_lon) with zero coordinate jump! */
 em_follow=0;
 route_trim_prefix(dm);
 ni_route_branch.active=1;ni_route_branch.pending=1;
 ni_route_branch.pending_at=s_now_ms();
 ni_route_branch.serial=traffic_offer_serial;ni_route_branch.revision=traffic_route_revision;
 int ai=0;
 double alat=drive_lat,alon=drive_lon;
 double vel=drive_velocity>14.?14.:(drive_velocity<11.?11.:drive_velocity);
 double alt_driven=0;
 for(int t=0;t<55&&ai<saved_n&&alt_driven<26.&&!ni_passive_notice.valid;t++){
  traffic_scan_ms=s_now_ms();
  ni_route_eval_serial=traffic_offer_serial;ni_route_eval_at=s_now_ms();
  route_offroute_checks=0;route_arc_check_tick=0;
  double step_m=vel*.44704*0.04;
  while(step_m>0&&ai<saved_n){
   double d=drive_distance(alat,alon,traffic_path[ai].lat,traffic_path[ai].lon);
   if(d<.05){ai++;continue;}
   double f=step_m/d;if(f>1.)f=1.;
   alat+=(traffic_path[ai].lat-alat)*f;
   alon+=(traffic_path[ai].lon-alon)*f;
   em_course=(int)llround(drive_bearing_deg(alat,alon,traffic_path[ai].lat,traffic_path[ai].lon));
   if(f>=1.&&ai+1<saved_n)
    em_course=(int)llround(drive_bearing_deg(traffic_path[ai].lat,traffic_path[ai].lon,traffic_path[ai+1].lat,traffic_path[ai+1].lon));
   em_course=(em_course+360)%360;
   if(ai>=da)alt_driven+=d*f;
   step_m-=d*f;
   if(f>=1.)ai++;else break;
  }
  em_lat=(s32)llround(alat);em_lon=(s32)llround(alon);
  em_speed=(int)llround(vel*10.);
  if(!(t&1))em_gps();
  wait_ticks(1);
 }
 /* 3. Adopt the alternate route passively now that the car is clearly on it
  *    (if production ni_passive_progress didn't already fire), then continue
  *    driving smoothly down the newly adopted street! */
 if(!ni_passive_notice.valid){
  assert(traffic_offer_valid());
  assert(traffic_splice_path(saved_a,saved_b,saved_n,1));
  int trim_to=saved_a+(ai>0?ai-1:0);
  if(trim_to>=route_n-1)trim_to=route_n-2;
  route_trim_prefix(trim_to);
  route_offroute_checks=route_arc_check_tick=0;nav_maneuver_find();
  traffic_reset_offer();
  ni_passive_notice.valid=1;ni_passive_notice.at=s_now_ms();
  ni_passive_notice.kind=kind;
  ni_passive_notice.saving=kind==0?saved_sav:0u;
  ni_passive_notice.display_minutes=kind==0?saved_dmin:0;
  ni_passive_notice.revision=traffic_route_revision;
  ni_passive_notice.session=mob_session_generation;
 }
 if(kind==0){memzero(mob.road,sizeof(mob.road));traffic_warn=0;}
 render_background_dirty=1;
 assert(ni_passive_notice.valid);
 em_gps();
 drive_reset();drive_lat=alat;drive_lon=alon;drive_velocity=vel;
 em_follow=1;
 wait_ticks(68);
 finish();
}
static void check_suggestion_approach(void){
 const struct RpSugLeg*leg=&rp_sug_leg[0];
 assert(leg->valid&&leg->pt_n>=2&&route_head+1<route_n);
 for(int i=0;i<2;i++){
  assert(leg->pt_lat[i]==route_lat[route_head+i]);
  assert(leg->pt_lon[i]==route_lon[route_head+i]);
 }
}
static void intel(void){
 /* 1. Familiar destinations: Full Map BACK-to-review handoff -> Dashboard
  * Suggestion Card (Start / Preview / Dismiss, Now Playing stays below!) ->
  * immediate Start, plus Intelligent auto-start with BACK to cancel. */
 em_follow=0;em_speed=0;clear_trip();
 /* The preceding itinerary demo repeatedly adds Meet Alex. Don't let
  * that synthetic habit trigger a second invitation in this scene. */
 memzero(mob_ml.stops,sizeof(mob_ml.stops));
 /* Use a routable point rather than a courtyard across the junction.
  * Flush the previous scene's filtered position before starting history. */
 em_lat=5348052;em_lon=-224666;em_course=291;em_gps();
 track_valid=track_q4_valid=0;update_smooth_track();
 display_course=em_course;display_course_valid=1;update_visual_snap(active_zoom(),1);
 mob_session_begin(s_now_ms(),1,em_lat,em_lon);
 cabin(AP_LAGUNA,1);pref.map_right=pref.wide_map=0;pref.dash_media_status=0;
 pref.nav_autonomy=NI_ASSISTED;pref.learn_history=pref.destination_predictions=pref.diversions=1;
 set_band("");btui.connected=btui.playing=1;dash_media_session=1;song=0;sample_song();widget(DASH_CARD_INTEL);
 dash_expanded=1;wait_ticks(24);
 mob_declined_n=0;mob_suggest_valid=1;mob_suggest_point=(struct MobPoint){5346320,-229100};
 mob_suggest_score=92;if(!++mob_suggest_serial)mob_suggest_serial++;
 ni_inv_reset(&hud_inv_book,mob_session_generation);
 render_background_dirty=1;wait_ticks(12);
 begin("intel-destination",34);
 assert(dash_expanded&&hud_suggestion_shortcut_ready());
 /* Press BACK in Full Map -> smooth handoff into Dashboard Suggestion Card! */
 press(K_BACK,34);
 assert(!dash_expanded&&dash_suggest_visible()&&dash_sug.kind==HUD_INV_SUGGESTION&&dash_stack.media==DASH_MEDIA_H);
 /* Glide focus Start -> Preview -> Start, then press OK to start immediately. */
 press(K_DOWN,22);assert(dash_sug.focus==1);
 press(K_UP,20);assert(dash_sug.focus==0);
 press(K_ENTER,46);
 assert(trip.active&&!dash_suggest_visible());
 assert(route_status==R_READY&&drive_distance(car_lat(),car_lon(),route_lat[route_head],route_lon[route_head])<6.);
 /* Wait for Route started toast to clear, then show Intelligent auto-start with BACK to cancel. */
 wait_ticks(40);
 pref.nav_autonomy=NI_INTELLIGENT;
 u32 now=s_now_ms();
 ni_inferred=1;ni_inferred_ready=1;ni_inferred_point=(struct MobPoint){5346320,-229100};
 ni_inferred_session=mob_session_generation;ni_inferred_notice_at=now;
 if(!++ni_action_serial)ni_action_serial++;
 render_background_dirty=1;wait_ticks(42);
 assert(ni_cancel_shortcut_ready(s_now_ms()));
 press(K_BACK,34);
 assert(!trip.active&&!ni_inferred);
 finish();

 /* 2. Traffic diversion: live Manchester route in Dashboard + Route Intel +
  * car approaches the congested fork, turns onto the dashed alternate street,
  * and ClioPlay adopts the diversion passively without a button press. */
 pref.nav_autonomy=NI_ASSISTED;
 cabin(AP_CLIO_ORANGE,1);widget(DASH_CARD_INTEL);
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 set_destination("Old Trafford",5346320,-229100);
 drive_reset();drive_limit_mode=1;em_follow=0;
 wait_ticks(120);assert(trip.active&&route_status==R_READY);
 intel_drive_fork_scene("intel-traffic",0,2400,120u);

 /* 3. Usual route: distinct Manchester city junction in Scenic Night -> car
  * approaches the familiar fork, takes the dashed usual branch, and ClioPlay
  * adopts it passively ("Usual route selected") with zero button presses. */
 memzero(mob.road,sizeof(mob.road));traffic_warn=0;
 cabin(AP_SCENIC,1);widget(DASH_CARD_INTEL);
 em_follow=0;em_speed=0;clear_trip();
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 set_destination("Didsbury",5341700,-223150);
 drive_reset();drive_limit_mode=1;em_follow=0;
 wait_ticks(120);assert(trip.active&&route_status==R_READY);
 intel_drive_fork_scene("intel-usual-route",1,600,900u);

 /* 4. Start at a shared routing node on the approach to Deansgate.
  * Both previews follow the live route out of the close-up before turning.
  * A mid-segment start near the turn gets simplified into a diagonal. */
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 em_follow=0;em_speed=0;clear_trip();
 em_lat=5348052;em_lon=-224666;em_course=291;em_gps();
 track_valid=track_q4_valid=0;
 update_smooth_track();display_course=em_course;display_course_valid=1;
 set_destination("Old Trafford",5346320,-229100);
 drive_reset();drive_limit_mode=1;em_follow=0;
 wait_ticks(120);assert(trip.active&&route_status==R_READY);
 ml_stop_habit.stop=(struct MobPoint){5347710,-225550};
 ml_stop_habit.dest=(struct MobPoint){5346320,-229100};
 copystr(ml_stop_habit.name,sizeof(ml_stop_habit.name),"Science Museum");
 ml_stop_valid=1;if(!++ml_stop_serial)ml_stop_serial++;
 ni_inv_reset(&hud_inv_book,mob_session_generation);
 begin("intel-stops-parking",32);
 assert(dash_suggest_visible()&&dash_sug.kind==HUD_INV_STOP&&dash_stack.media==DASH_MEDIA_H);
 press(K_DOWN,22);assert(dash_sug.focus==1);
 press(K_ENTER,44);assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_STOP);
 check_suggestion_approach();
 demo_key(K_ENTER);assert(!rp_active&&trip.count==2&&trip_need_route);
 /* Complete the queued leg between capture ticks so the zoom back to the
  * stationary car never shows a blank road followed by a new trail. */
 trip_request_route();
 for(int i=0;i<100&&route_status==R_CALC;i++)route_service_until(s_now_ms()+12);
 assert(route_status==R_READY);
 wait_ticks(38);
 /* Now present usual parking in the Dashboard Suggestion Card! */
 ml_park_point=(struct MobPoint){5346480,-228850};
 ml_park_for_target=(struct MobPoint){5346320,-229100};
 ml_park_valid=1;if(!++ml_park_serial)ml_park_serial++;
 ni_inv_reset(&hud_inv_book,mob_session_generation);
 wait_ticks(30);
 assert(dash_suggest_visible()&&dash_sug.kind==HUD_INV_PARKING&&dash_stack.media==DASH_MEDIA_H);
 press(K_DOWN,20);assert(dash_sug.focus==1);
 press(K_ENTER,42);assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_PARKING);
 check_suggestion_approach();
 press(K_ENTER,36);assert(!rp_active&&!ml_park_valid);
 finish();
 em_follow=0;em_speed=0;clear_trip();
}
static void v62_layouts(void){
 /* 1. Dashboard Only: live instruments, docked Settings and calls with the road column pinned. */
 cabin(AP_LAGUNA,1);pref.map_right=0;pref.wide_map=0;pref.dash_media_status=0;
 set_band("");btui.connected=1;btui.playing=1;dash_media_session=1;song=0;sample_song();
 widget(DASH_CARD_WEATHER);
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 press(301,180);assert(trip.active&&route_status==R_READY);
 begin("dashboard-only",18);
 twice();assert(deck_view.only&&!dash_expanded);wait_ticks(26);
 press(K_MENU,28);assert(sheet_page&&deck_view.only);
 press(K_BACK,22);assert(!sheet_page&&deck_view.only);
 press(K_SR,26);
 press(308,30);assert(dash_phone_overlay()&&deck_view.only);
 press(K_ENTER,36);assert(handset.state==CALL_ACTIVE);
 press(308,22);press(K_BACK,26);assert(!deck_view.only&&!dash_expanded);
 finish();

 /* 2. Road and status header in Dashboard Only: volume, connection notice and track change. */
 widget(DASH_CARD_WEATHER);press(315,24);assert(deck_view.only);wait_ticks(68);
 begin("road-status",18);
 press(314,10);press(314,50);press(302,18);press(314,66);
 pref.dash_media_status=1;press(K_RIGHT,34);press(314,34);wait_ticks(76);
 finish();
 pref.dash_media_status=0;press(315,24);assert(!deck_view.only);
 em_follow=0;em_speed=0;clear_trip();wait_ticks(20);

 /* 3. Adaptive speedometer and 40 -> 30 mph lower-limit preview on the real UK atlas B5158 trace. */
 int saved_units=pref.units;
 pref.units=2;em_speed_trace();
 cabin(AP_SCENIC,1);widget(DASH_CARD_WEATHER);wait_ticks(42);
 assert(dial.drop&&dial.drop<dial.limit&&dial.metres>0);
 em_follow=1;begin("speedometer",56);
 press(315,34);assert(deck_view.only);
 press(K_BACK,22);assert(!deck_view.only&&!dash_expanded);
 press(K_BACK,34);assert(dash_expanded);
 press(K_BACK,20);press(315,20);assert(deck_view.only);
 wait_ticks(112);finish();
 assert(!dial.drop&&dial.limit==30);
 if(deck_view.only)press(315,18);

 /* 4. Paired average speed camera section in Clio Orange across Split and Dashboard Only. */
 int saved_fd=camerafd;u32 saved_count=camera_count,saved_size=camera_recsize;
 FILE*fixture=tmpfile();assert(fixture);
 u8 record[32]={0};
 const u32 words[]={5343910,(u32)-238892,5344000,(u32)-238949,812,340|(40u<<16)};
 for(int i=0;i<6;i++)for(int j=0;j<4;j++)record[i*4+j]=(u8)(words[i]>>(8*j));
 record[24]=2;record[25]=3;record[26]='G';record[27]='B';
 u8 header[16]={'C','P','C','1',1,0,32,0,1,0,0,0,16};
 assert(fwrite(header,1,sizeof(header),fixture)==sizeof(header));
 assert(fwrite(record,1,sizeof(record),fixture)==sizeof(record));fflush(fixture);
 camera_clear();camera_count=1;camera_recsize=32;camerafd=fileno(fixture);pref.cameras=1;
 em_speed_trace();em_speed=350;drive_target_speed=370;drive_reset();em_gps();
 cabin(AP_CLIO_ORANGE,1);wait_ticks(50);assert(camera_visible&&!camera_average);
 em_follow=1;begin("average-speed",85);assert(camera_average);
 for(int i=0;i<75&&camera_average_speed<0;i++)wait_ticks(1);
 assert(camera_average_speed>=0&&camera_average_m&&camera_distance);
 press(315,31);assert(deck_view.only&&camera_average);
 wait_ticks(135);assert(!camera_average);finish();
 camerafd=saved_fd;camera_count=saved_count;camera_recsize=saved_size;
 fclose(fixture);camera_clear();
 pref.units=saved_units;
}
static void v63_trip_check(void){
 /* "Still on this trip?" auto-opens half-dash from Full Map while yielding an active
  * phone call up into the centred In call pill, then restores the call once chosen. */
 cabin(AP_SCENIC,1);pref.map_right=0;pref.wide_map=0;pref.dash_media_status=0;
 em_follow=0;em_speed=0;clear_trip();
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 wait_ticks(24);
 /* Start an active call and expand to Full Map before the clip begins. */
 press(308,24);press(K_ENTER,32);assert(handset.state==CALL_ACTIVE);
 press(K_BACK,32);assert(dash_expanded);
 begin("trip-check",24);
 mob_recording=1;mob_started=1;mob_have_sample=1;
 mob_stop_clear();
 mob_stop.active=1;mob_stop.anchor=(struct MobPoint){em_lat,em_lon};
 mob_stop_arm_prompt(s_now_ms());
 render_background_dirty=1;
 wait_ticks(48);
 assert(!dash_expanded&&dash_call_yielded()&&dash_suggest_visible()&&dash_sug.kind==HUD_INV_ARRIVAL&&dash_sug.focus==0);
 press(K_DOWN,28);assert(dash_sug.focus==1);
 press(K_DOWN,28);assert(dash_sug.focus==2);
 press(K_ENTER,48);
 assert(!mob_stop_prompt_active()&&!dash_call_yielded()&&dash_phone_overlay()&&!dash_call_minimized);
 finish();
 press(308,16);mob_stop_clear();mob_started=0;
}
static void v64_dynamics(void){
 /* Centreline samples from the simulator's Manchester atlas. Integrate the
  * scripted speed profile along the road and issue one GPS fix per second. */
 static const int path[][2]={
  {5347297,-225454},{5347292,-225472},{5347252,-225610},{5347238,-225661},
  {5347224,-225710},{5347194,-225806},{5347170,-225875},{5347154,-225927},
  {5347132,-226006},{5347111,-226089},{5347068,-226222},{5347049,-226282}
 };
 static const int preroll[]={
  18,22,27,32,36,38,39,38,35,30,24,18,13,10,11,
  16,22,28,33,36,37,35,31,26,20,14, 9, 4, 1, 0
 };
 static const int mph[]={0,10,22,32,45,55,67,77,85,87,73,54,42,46,60,72,81};
 enum { pre_n=sizeof(preroll)/sizeof(preroll[0]), seconds=sizeof(mph)/sizeof(mph[0]), fps=25 };
 clear_trip();em_follow=0;cruise.n=0;
 pref.map_right=pref.wide_map=0;pref.dash_media_status=1;pref.clock_auto=0;pref.hoff=11;pref.moff=0;
 cabin(AP_SCENIC,1);widget(DASH_CARD_DYNAMICS);
 em_lat=path[0][0];em_lon=path[0][1];em_speed=preroll[0]*10;em_course=244;
 track_valid=track_q4_valid=0;display_course=244;display_course_valid=1;
 em_gps();wait_ticks(42);ts_reset_live();
 /* Pre-fill the 30-second history before capture starts so the opening frame
  * already shows a full trace with live samples scrolling in on the right. */
 for(int p=0;p<pre_n;p++){
  em_clock_offset+=1000;
  em_speed=preroll[p]*10;
  em_gps();
 }
 em_clock_offset+=1000-1000/fps;
 double lat=em_lat,lon=em_lon;int segment=1;
 u32 first_fix=mob_rmc_generation;
 for(int sec=0;sec<seconds;sec++){
  if(sec==3)begin("dynamics",0);
  if(sec==8||sec==13)demo_key(315);
  if(sec==10)demo_key(K_DOWN);
  if(sec==14)demo_key(K_UP);
  double step=sec+1<seconds?(mph[sec+1]-mph[sec])/(double)fps:0;
  for(int frame=0;frame<fps;frame++){
   em_clock_offset+=1000/fps;
   double speed=mph[sec]+frame*step;
   em_lat=(s32)llround(lat);em_lon=(s32)llround(lon);em_speed=(int)llround(speed*10);
   /* Only whole seconds supply GPS samples to Driving dynamics.
    * Between fixes, feed the scripted position to the normal map predictor
    * at capture cadence. Its age starts at this pose to avoid double lead. */
   u32 now=s_now_ms();
   if(!frame)em_gps();
   else{
    gps.lat=em_lat;gps.lon=em_lon;gps.course=em_course;gps.mph10=em_speed;
    gps_fix_ms=now;
   }
   em_last_sample=now;
   em_next_model=renderer.map_at=renderer.ui.next=now;
   s32 prev_lat4=display_car_lat4(),prev_lon4=display_car_lon4();
   write_tick(demo_frame());
   if(movie){
    double moved=drive_distance(prev_lat4/16.,prev_lon4/16.,display_car_lat4()/16.,display_car_lon4()/16.);
    assert(moved>0&&moved<3); /* No frozen frames or one-second jumps. */
    assert(hud_confirmed_limit());
   }

   /* Integrate the linearly changing speed over this frame. */
   double metres=(speed+.5*step)*.44704/fps;
   while(metres>0){
    assert(segment<(int)(sizeof(path)/sizeof(path[0])));
    double a=path[segment][0],b=path[segment][1],d=drive_distance(lat,lon,a,b);
    em_course=(int)llround(drive_bearing_deg(lat,lon,a,b));
    if(d<=metres){lat=a;lon=b;metres-=d;segment++;}
    else{lat+=(a-lat)*metres/d;lon+=(b-lon)*metres/d;break;}
   }
  }
 }
 assert(mob_rmc_generation-first_fix==seconds);
 assert(dynamics.high>=50&&dynamics.low<=-65);
 assert(dynamics.best_run[0]>0&&dynamics.best_run[1]>0);
 finish();
}
static void v66_sport_numerals(void){
 /* Three equal 100-tick shots (4.0 s each) showcasing R.S. Sport numerals:
  * 1. Laguna Silver Night: toggle Display -> Numerals -> R.S. Sport live in Dashboard Only
  * 2. Megane Ivory Night: Dashboard Only with cyan lower-limit preview + Dynamics Page 1 -> 2
  * 3. Clio Orange Day: Split daylight view with Sport numerals & cerulean lower-limit pill */
 int saved_units=pref.units;
 pref.units=2;pref.sport_numerals=0;pref.dash_media_status=0;
 em_follow=0;clear_trip();
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 press(301,160);assert(trip.active&&route_status==R_READY);
 cabin(AP_LAGUNA,1);widget(DASH_CARD_DYNAMICS);
 dash_pages[DASH_CARD_DYNAMICS]=1;
 if(!deck_view.only)press(315,24);
 assert(deck_view.only);
 em_follow=1;wait_ticks(24);

 begin("sport-numerals",0);
 int used=0;
 wait_ticks(10);used+=10;
 press(K_MENU,10);used+=10;
 for(int i=0;i<settings_first_group();i++){press(K_DOWN,4);used+=4;}
 press(K_ENTER,10);used+=10;
 assert(sheet_page==P_SET_DISPLAY);
 press(K_DOWN,5);press(K_DOWN,5);press(K_DOWN,6);used+=16;
 assert(settings_row(sheet_page,sheet_focus)==DISPLAY_NUMERALS);
 press(K_RIGHT,16);used+=16;
 assert(pref.sport_numerals==1);
 press(K_BACK,6);used+=6;
 assert(used<100);
 press(K_BACK,100-used);

 /* Shot 2: Megane Ivory Night with live B5158 40 -> 30 mph lower-limit preview. */
 FILE *rec=movie;movie=NULL;
 em_follow=0;clear_trip();em_speed_trace();
 cabin(AP_MEGANE,1);widget(DASH_CARD_DYNAMICS);
 dash_pages[DASH_CARD_DYNAMICS]=0;
 if(!deck_view.only)press(315,24);
 wait_ticks(36);assert(dial.drop&&dial.drop<dial.limit);
 em_follow=1;movie=rec;
 wait_ticks(46);
 press(K_DOWN,54);

 /* Shot 3: Clio Orange Day in Split view with daylight R.S. Sport numerals & cerulean drop. */
 rec=movie;movie=NULL;
 em_follow=0;em_speed_trace();
 cabin(AP_CLIO_ORANGE,0);
 if(deck_view.only)press(315,24);
 widget(DASH_CARD_DYNAMICS);dash_pages[DASH_CARD_DYNAMICS]=1;
 wait_ticks(36);assert(dial.drop&&dial.drop<dial.limit);
 em_follow=1;movie=rec;
 wait_ticks(100);

 finish();
 em_follow=0;pref.sport_numerals=0;pref.units=saved_units;
}
int main(void){
 demo_init(1);assert(mapok&&routeok);wait_ticks(110);
 if(modal==MOD_INTELLIGENCE_NOTICE)press(K_ENTER,23);
 copystr(btui.device,sizeof(btui.device),"Alex’s phone");
 add_fave_place("Science Museum",5347710,-225550);
 add_fave_place("Old Trafford",5346320,-229100);
 add_fave_place("Manchester Piccadilly",5347700,-223000);
 wait_ticks(175);
 startup();parked();audio();phone();drive();intel();v62_layouts();v63_trip_check();v64_dynamics();v66_sport_numerals();
 return 0;
}
