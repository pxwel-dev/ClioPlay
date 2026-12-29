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
 if(movie&&fwrite(pixels,2,FB_PIX,movie)!=FB_PIX)abort();
}
static void wait_ticks(int n){
 for(int i=0;i<n;i++){em_clock_offset+=40;write_tick(demo_frame());}
}
static void press(int code,int ticks){demo_key(code);wait_ticks(ticks);}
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
 for(int n=0;n<5;n++)press(K_SR,39);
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
 begin("prompt",21);press(K_ENTER,29);press(K_LEFT,22);press(K_ENTER,38);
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
 assert(dash_presented_road.a);hud_road_at=hud_now_ms()-HUD_ROAD_NAME_MS;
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
 ts_live.started=ts_live.history_committed=ts_live.cur.valid=1;
 ts_live.cur.dist_m=32890;ts_live.cur.dur_s=2440;
 ts_live.cur.avg_mph10=302;ts_live.cur.max_mph10=560;
 copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Old Trafford");
 begin("shutdown",19);assert(ts_open(TS_SHUTDOWN,hud_now_ms()));wait_ticks(51);
 assert(phone_qr_command('A',1));wait_ticks(20);assert(phone_qr_command('D',0));wait_ticks(36);
 ts_close();wait_ticks(24);finish();
}
static void drive(void){
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 song=0;sample_song();press(301,213);assert(trip.active&&route_status==R_READY&&em_speed>0);
 begin("motion",47);press(K_BACK,47);assert(dash_expanded);
 press(K_MAP,82);assert(rp_active&&rp_choice_tabs()>1);
 press(K_MAP,34);press(K_BACK,29);finish();
 begin("guidance",22);press(307,71);assert(camera_visible);
 sample_camera=0;camera_clear();wait_ticks(30);finish();
 em_follow=0;em_speed=0;em_gps();wait_ticks(50);
 begin("alternatives",16);press(K_MAP,48);assert(rp_active&&rp_choice_tabs()>1);
 int choices=rp_choice_tabs();
 for(int i=1;i<choices;i++)press(K_RIGHT,42);
 for(int i=0;i<6&&!(rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);i++)press(K_RIGHT,14);
 press(K_ENTER,41);assert(rp_drawer_open);press(K_BACK,23);press(K_MAP,24);finish();
 begin("journey",19);press(K_SR,37);press(K_SR,44);press(K_SR,49);
 assert(dash_active_card()==DASH_CARD_INTEL&&route_prediction(hud_now_ms()).personal);
 press(K_DOWN,45);assert(dash_pages[DASH_CARD_INTEL]);press(K_UP,15);press(K_SR,39);finish();
 press(K_SR,25);assert(dash_active_card()==DASH_CARD_NEARBY&&dash_nearby_row_count()>0);
 begin("nearby",28);press(K_DOWN,24);press(K_ENTER,36);assert(dash_nearby_pick);
 press(K_DOWN,30);press(K_BACK,25);finish();
 widget(DASH_CARD_GPS);
 struct LgRecord record={.flags=LG_FLAG_LANES|LG_FLAG_SIGN,.tier=LG_TIER_MWAY,.lane_count=4,
  .lanes={LG_LANE_THRU,LG_LANE_THRU,LG_LANE_THRU|LG_LANE_SRIGHT,LG_LANE_SRIGHT}};
 copystr(record.shield_ref,sizeof(record.shield_ref),"M60");copystr(record.exit_ref,sizeof(record.exit_ref),"J12");
 copystr(record.dest,sizeof(record.dest),"Manchester / Salford");
 int old_lg=lg_ok;lg_set_test_record(&record,LG_LANE_SRIGHT);wait_ticks(23);
 assert(lg_hud_cache.valid);
 begin("motorway",35);press(307,43);assert(camera_visible);
 sample_camera=0;camera_clear();wait_ticks(45);press(K_BACK,42);press(K_BACK,24);finish();
 lg_set_test_record(0,0);lg_ok=old_lg;wait_ticks(22);
 press(K_MAP,41);begin("route-call",32);press(308,42);assert(!rp_active&&dash_phone_overlay());
 press(K_ENTER,45);assert(handset.state==CALL_ACTIVE&&trip.active);
 press(K_BACK,42);press(308,28);press(K_BACK,26);finish();
 pref.map_right=pref.wide_map=1;wait_ticks(29);
 begin("mirrored",27);press(K_MAP,54);press(K_MAP,37);finish();
 cabin(AP_LAGUNA,0);
 begin("sides",24);press(307,36);press(K_BACK,34);press(K_RIGHT,40);press(K_BACK,31);finish();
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
static int intel_find_detour(int kind,s32 saving_ds){
 /* Find a real legal street detour ahead of the car on the active Manchester
  * route using the production turn-state A* search. */
 u32 now=s_now_ms();
 u32 ahead=0;
 int from=-1;
 for(int i=route_head+1;i<route_n-10;i++){
  ahead=sat_add32(ahead,route_seg_m[i]);
  if(ahead>=70u&&route_node[i]!=ROUTE_NOARC&&route_seg_arc[i+1]!=ROUTE_NOARC){from=i;break;}
 }
 if(from<0)return 0;
 for(int try_off=0;try_off<=80&&!traffic_offer_valid();try_off+=2){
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
     if(intel_accept_reached(b,kind,saving_ds)){traffic_search_cancel();return 1;}
    }
    traffic_search_step(now);
   }
  }
 }
 return traffic_offer_valid();
}
static void intel(void){
 /* 1. Familiar destinations: Full Map BACK-to-review handoff -> Dashboard
  * Suggestion Card (Start / Preview / Dismiss, Now Playing stays below!) ->
  * immediate Start, plus Intelligent auto-start with BACK to cancel. */
 em_follow=0;em_speed=0;clear_trip();
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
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
  * predicted congestion fork -> passive adoption without pressing a button. */
 pref.nav_autonomy=NI_ASSISTED;
 cabin(AP_CLIO_ORANGE,1);widget(DASH_CARD_INTEL);
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 set_destination("Old Trafford",5346320,-229100);
 drive_reset();drive_limit_mode=1;em_follow=1;
 wait_ticks(135);assert(trip.active&&route_status==R_READY);
 assert(intel_find_detour(0,2400)); /* ~4 min saving right ahead of the car */
 begin("intel-traffic",52);
 /* Drive toward the fork and adopt the alternative passively. */
 for(int w=0;w<21;w++){traffic_scan_ms=s_now_ms();wait_ticks(2);}
 if(traffic_offer_valid()){
  int a=traffic_begin_idx,b=traffic_join_idx,n=traffic_offer_n;
  u32 sav=traffic_saving;s32 dm=ni_offer_display_minutes();
  if(traffic_splice_path(a,b,n,1)){
   traffic_reset_offer();
   ni_passive_notice.valid=1;ni_passive_notice.at=s_now_ms();
   ni_passive_notice.kind=0;ni_passive_notice.saving=sav;ni_passive_notice.display_minutes=dm;
   ni_passive_notice.revision=traffic_route_revision;ni_passive_notice.session=mob_session_generation;
   render_background_dirty=1;
  }
 }
 wait_ticks(68);
 finish();

 /* 3. Usual route: live Manchester route in Dashboard + familiar fork ->
  * passive adoption ("Usual route selected") with zero button presses. */
 memzero(mob.road,sizeof(mob.road));
 cabin(AP_SCENIC,1);widget(DASH_CARD_INTEL);
 em_follow=0;em_speed=0;clear_trip();
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 set_destination("Old Trafford",5346320,-229100);
 drive_reset();drive_limit_mode=1;em_follow=1;
 wait_ticks(95);assert(trip.active&&route_status==R_READY);
 assert(intel_find_detour(1,600)); /* ~1 min faster usual route right ahead */
 begin("intel-usual-route",52);
 for(int w=0;w<21;w++){traffic_scan_ms=s_now_ms();wait_ticks(2);}
 if(traffic_offer_valid()){
  int a=traffic_begin_idx,b=traffic_join_idx,n=traffic_offer_n;
  if(traffic_splice_path(a,b,n,1)){
   traffic_reset_offer();
   ni_passive_notice.valid=1;ni_passive_notice.at=s_now_ms();
   ni_passive_notice.kind=1;ni_passive_notice.saving=0;ni_passive_notice.display_minutes=0;
   ni_passive_notice.revision=traffic_route_revision;ni_passive_notice.session=mob_session_generation;
   render_background_dirty=1;
  }
 }
 wait_ticks(68);
 finish();

 /* 4. Usual stop & usual parking: Dashboard Suggestion Card (Start / Preview /
  * Dismiss) with Now Playing preserved below -> live Trips Preview -> accept! */
 cabin(AP_LAGUNA,1);widget(DASH_CARD_GPS);
 em_follow=0;em_speed=0;clear_trip();
 em_lat=5348050;em_lon=-224250;em_course=90;em_gps();
 set_destination("Old Trafford",5346320,-229100);
 drive_reset();drive_limit_mode=1;em_follow=0;
 wait_ticks(80);assert(trip.active&&route_status==R_READY);
 ml_stop_habit.stop=(struct MobPoint){5347710,-225550};
 ml_stop_habit.dest=(struct MobPoint){5346320,-229100};
 copystr(ml_stop_habit.name,sizeof(ml_stop_habit.name),"Science Museum");
 ml_stop_valid=1;if(!++ml_stop_serial)ml_stop_serial++;
 ni_inv_reset(&hud_inv_book,mob_session_generation);
 begin("intel-stops-parking",32);
 assert(dash_suggest_visible()&&dash_sug.kind==HUD_INV_STOP&&dash_stack.media==DASH_MEDIA_H);
 press(K_DOWN,22);assert(dash_sug.focus==1);
 press(K_ENTER,44);assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_STOP);
 press(K_ENTER,38);assert(!rp_active&&trip.count==2);
 /* Now present usual parking in the Dashboard Suggestion Card! */
 ml_park_point=(struct MobPoint){5346480,-228850};
 ml_park_for_target=(struct MobPoint){5346320,-229100};
 ml_park_valid=1;if(!++ml_park_serial)ml_park_serial++;
 ni_inv_reset(&hud_inv_book,mob_session_generation);
 wait_ticks(30);
 assert(dash_suggest_visible()&&dash_sug.kind==HUD_INV_PARKING&&dash_stack.media==DASH_MEDIA_H);
 press(K_DOWN,20);assert(dash_sug.focus==1);
 press(K_ENTER,42);assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_PARKING);
 press(K_ENTER,36);assert(!rp_active&&!ml_park_valid);
 finish();
 em_follow=0;em_speed=0;clear_trip();
}
int main(void){
 demo_init(1);assert(mapok&&routeok);wait_ticks(110);
 if(modal==MOD_INTELLIGENCE_NOTICE)press(K_ENTER,23);
 copystr(btui.device,sizeof(btui.device),"Alex’s phone");
 add_fave_place("Science Museum",5347710,-225550);
 add_fave_place("Old Trafford",5346320,-229100);
 add_fave_place("Manchester Piccadilly",5347700,-223000);
 wait_ticks(175);
 startup();parked();audio();phone();drive();intel();
 return 0;
}
