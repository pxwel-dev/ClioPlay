/* Host-only interactive harness. Production sources are compiled directly. */
#define HOST_TEST 1
#include <time.h>
#include <stdint.h>
/* Advance only between cooperative calls. Native deadlines still progress in
 * real time inside every call; no frozen-clock routing loops. */
static uint64_t em_clock_offset;
static int em_clock_gettime(clockid_t id,struct timespec*t){
 int rc=clock_gettime(id,t);if(!rc&&id==CLOCK_MONOTONIC){t->tv_sec+=em_clock_offset/1000;t->tv_nsec+=(em_clock_offset%1000)*1000000L;if(t->tv_nsec>=1000000000L){t->tv_sec++;t->tv_nsec-=1000000000L;}}return rc;
}
#define clock_gettime em_clock_gettime
#define CLIO_HOST_ROOT "state/"
#define main unused_device_entry
#include "clio040.c"
#undef main
#undef clock_gettime
#include <math.h>
#include <sys/resource.h>
static s32 em_lat=5348050,em_lon=-224250;
static int em_speed=0,em_course=90,em_fix=1,em_follow=0;
static u32 em_last_sample,em_last_move,em_next_model;
static unsigned em_tick;
static u32 sample_camera_at;
static int sample_camera,em_weather;
/* The desktop demo has no Link peer. Supply full simulated six-hour panel
 * forecasts only in the host, with no changes to device forecast storage. */
static void em_outlook(u32 now){
 if(em_weather==1||pref.weather_off||!lw_valid(now))return;
 (void)forecast_panel_snapshot(now);
 if(forecast_panel.slot[0].valid)return;
 static const u8 cond0[]={LW_COND_CLOUD,LW_COND_CLOUD,LW_COND_RAIN,LW_COND_RAIN,LW_COND_CLOUD,LW_COND_CLEAR};
 static const u8 cond2[]={LW_COND_RAIN,LW_COND_RAIN,LW_COND_STORM,LW_COND_RAIN,LW_COND_CLOUD,LW_COND_CLOUD};
 static const u8 cond3[]={LW_COND_CLOUD,LW_COND_RAIN,LW_COND_RAIN,LW_COND_CLOUD,LW_COND_CLEAR,LW_COND_CLEAR};
 static const s16 temp0[]={130,125,115,110,105,100};
 static const s16 temp2[]={120,115,105,100,100,105};
 static const s16 temp3[]={140,130,120,110,100,90};
 const u8*cond=em_weather==2?cond2:em_weather==3?cond3:cond0;
 const s16*temp=em_weather==2?temp2:em_weather==3?temp3:temp0;
 for(int i=0;i<6;i++){
  struct ForecastPanelSlot*s=&forecast_panel.slot[i];
  s->valid=s->has_temp=1;s->temp_dc=temp[i];s->cond=cond[i];
  s->moon=lw_current_glyph(cond[i])==LW_ICON_MOON;
 }
 forecast_panel.has_pop=forecast_panel.has_wind=forecast_panel.has_vis=1;
 if(em_weather==2){
  forecast_panel.pop_pct=80;forecast_panel.wind_kmh=32;forecast_panel.vis_10m=600;
 }else if(em_weather==3){
  forecast_panel.pop_pct=65;forecast_panel.wind_kmh=23;forecast_panel.vis_10m=900;
 }else{
  forecast_panel.pop_pct=35;forecast_panel.wind_kmh=18;forecast_panel.vis_10m=1200;
 }
 if(forecast_panel.has_route&&!forecast_panel.has_dest){
  forecast_panel.has_dest=forecast_panel.dest_has_temp=1;
  forecast_panel.dest_cond=em_weather==2?LW_COND_CLOUD:em_weather==3?LW_COND_CLEAR:LW_COND_RAIN;
  forecast_panel.dest_temp_dc=em_weather==2?110:em_weather==3?140:120;
 }
 forecast_panel.serial++;
}
/* Host-only Drive Intel / ETA+ simulation. Supplies synthetic learned driving
 * history and qualified ETA+ snapshots inside the desktop simulator only,
 * leaving production prediction gates and on-device storage untouched. */
static void em_intel(u32 now){
 if(!mob.n){
  mob.n=24;mob.serial=24;
  for(int i=0;i<18&&i<MOB_TRAFFIC;i++){
   mob.road[i].key=(u32)(i+1);mob.road[i].count=4;
  }
  mob_ml.hazards[0]=(struct MobHazard){.key=101u,.lat=5347400,.lon=-225800,.count=3};
  mob_ml.hazards[1]=(struct MobHazard){.key=102u,.lat=5346600,.lon=-227900,.count=3};
 }
 if(!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL){pe_invalidate();return;}
 a6_runtime.ready=1;
 a6_runtime.generation=route_data_generation;
 a6_runtime.region=atlas_route_region;
 if(!a6_runtime.model.nodes[0].count)a6_runtime.model.nodes[0].count=24;
 if(route_prediction_trip_ready()&&routeok&&!atlas_probe&&route_status==R_READY&&
    !atlas_future_cost&&!route_repair_active&&!route_query_avoid_soft&&
    route_n>0&&route_head>=0&&route_head<route_n&&route_result_cost>0u&&
    gps.fix&&mob_rmc_fix&&now-mob_rmc_ms<=2500u&&
    (!atlas_ready||atlas_owner(mob_rmc_point.lat,mob_rmc_point.lon)==atlas_route_region)){
  u32 nom=route_result_cost;
  u32 extra=em_weather==2?(nom*6u/25u+240u):em_weather==3?(nom*4u/25u+180u):(nom*3u/20u+180u);
  u32 expected=sat_add32(nom,extra);
  pe_runtime.result=(struct PeResult){.nominal=nom,.expected=expected,.learned=nom,.context=nom,.unknown=0};
  pe_runtime.point=(struct PePoint){.ds=expected,.j2_support=nom,.a7_support=0};
  pe_runtime.robust=expected;pe_runtime.robust_support=nom;pe_runtime.robust_abstain=0;
  pe_runtime.weather=expected;pe_runtime.weather_support=0;pe_runtime.weather_abstain=1;
  pe_runtime.weather_generation=pr_wx_generation;
  pe_runtime.residual_revision=pr_session_revision;
  pe_runtime.graph=route_data_generation;pe_runtime.revision=traffic_route_revision;
  pe_runtime.session=mob_session_generation;pe_runtime.model_count=a6_runtime.model.nodes[0].count;
  pe_runtime.head=route_head;pe_runtime.count=route_n;pe_runtime.nominal=nom;
  pe_runtime.attempt_ms=now;pe_runtime.valid=1;pe_runtime.running=0;pe_runtime.attempted=1;
  ml_route_var_ds=nom/7u+300u;
 }
}
#include "driving.h"

/* A demonstration camera is a fixed point on the same polyline used by
 * drive_follow. Walk from the fractional car position, including bends. */
static struct Camera em_camera;
enum {EM_CAMERA_AHEAD_M=42};
static int em_camera_leg,em_camera_span;
static u32 em_camera_revision;
static int em_camera_next(void){
 return em_follow&&drive_index>0&&drive_index<route_n?drive_index:route_head+1;
}
static void em_camera_place(u32 now,int metres){
 sample_camera_at=now;sample_camera=1;em_camera_span=metres;
 em_camera=(struct Camera){.kind=1,.speed=20,.flags=2,.id=98765,.iso={'G','B'}};
 em_camera_leg=-1;em_camera_revision=traffic_route_revision;
 double lat=em_lat,lon=em_lon,left=metres;
 if(route_status==R_READY)for(int i=em_camera_next();i<route_n;i++){
  double d=drive_distance(lat,lon,route_lat[i],route_lon[i]);
  if(d>=left||i==route_n-1){
   double t=d>left?left/d:1.;
   em_camera.lat=(s32)lround(lat+t*(route_lat[i]-lat));
   em_camera.lon=(s32)lround(lon+t*(route_lon[i]-lon));
   em_camera_leg=i;return;
  }
  lat=route_lat[i];lon=route_lon[i];left-=d;
 }
 double heading=em_course*3.141592653589793/180.;
 em_camera.lat=(s32)lround(lat+cos(heading)*metres/1.11195);
 em_camera.lon=(s32)lround(lon+sin(heading)*metres/(1.11195*cos(lat*.00001*3.141592653589793/180.)));
}
static u32 em_camera_remaining(void){
 double lat=em_lat,lon=em_lon,metres=0;
 if(em_camera_leg>=0){
  if(route_status!=R_READY||em_camera_revision!=traffic_route_revision||
     em_camera_leg>=route_n||em_camera_next()>em_camera_leg)return 0;
  for(int i=em_camera_next();i<em_camera_leg;i++){
   metres+=drive_distance(lat,lon,route_lat[i],route_lon[i]);
   lat=route_lat[i];lon=route_lon[i];
  }
 }
 return (u32)lround(metres+drive_distance(lat,lon,em_camera.lat,em_camera.lon));
}
static void em_gps(void){
 u32 now=s_now_ms();time_t utc=time(0)+(time_t)(em_clock_offset/1000);struct tm t;gmtime_r(&utc,&t);
 int fix=em_fix;gps.lat=em_lat;gps.lon=em_lon;gps.fix=fix;gps.mph10=fix?em_speed:0;gps.course=em_course;
 gps.hour=t.tm_hour;gps.min=t.tm_min;gps.sec=t.tm_sec;gps.day=t.tm_mday;gps.mon=t.tm_mon+1;gps.year=t.tm_year+1900;gps.sats=fix?9:0;gps.hdop10=fix?10:0;
 gps_fix_ms=now;ts_track_gps(now);mob_rmc(now,mob_epoch(t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min,t.tm_sec),fix,em_lat,em_lon,gps.mph10,em_course);
 dynamics.course_ok=fix;
 dynamics_sample(now,((u32)(t.tm_hour*3600+t.tm_min*60+t.tm_sec))*1000u,fix?gps.mph10:-1);
}
/* A local peer for the real UI command queue. No phone service is started. */
static struct CallStatus em_call;
static u32 em_published;
static int em_published_state;
static void em_ready(u32 now){
 em_call=(struct CallStatus){.token=now,.state=btui.connected&&pref.calls?CALL_IDLE:CALL_OFF,.signal=4,.battery=3};
}
static void em_favourites(void){
 if(contact_count)return;
 static const char*names[]={"Sam Carter","Alex Rivera","Jo Patel","Morgan Lee"};
 for(int i=0;i<4;i++){
  copystr(contacts[i].name,sizeof(contacts[i].name),names[i]);
  snprintf(contacts[i].number,sizeof(contacts[i].number),"+44163296004%d",i+2);
 }
 contact_count=4;
}
static void em_phone(u32 now){
 if(!pref.calls||!btui.connected){
  if(em_call.state)em_ready(now);
 }else if(!em_call.state)em_ready(now);
 if(em_call.state==CALL_DIAL&&now-em_call.since>=1300u){
  em_call.state=CALL_ACTIVE;em_call.since=now;
 }
 struct CallRequest r;
 if(call_read(CALL_REQUEST,&r,sizeof(r))){
  s_unlink(CALL_REQUEST);
  if(r.token==em_call.token&&now-r.stamp<1800){
   if(r.action==CALL_ANSWER&&em_call.state==CALL_RING){
    em_call.state=CALL_ACTIVE;em_call.since=now;
   }else if(r.action==CALL_START&&em_call.state==CALL_IDLE){
    em_call.state=CALL_DIAL;em_call.since=now;
    copystr(em_call.number,sizeof(em_call.number),r.number);
   }else if(r.action==CALL_END||r.action==CALL_RELEASE)em_ready(now);
  }
 }
 em_call.stamp=now;call_update(&em_call,now);
 if(em_call.state!=em_published_state||now-em_published>=900u){
  call_write(CALL_STATUS ".new",CALL_STATUS,&em_call,sizeof(em_call));
  em_published_state=em_call.state;em_published=now;
 }
}
/* Desktop-only comparison drive along the B5158. Pass the trace through
 * normal GPS and atlas matching, including the change in speed limit. */
static void em_speed_trace(void){
 static const int path[][2]={
  {5343842,-238848},{5343979,-238936},{5343993,-238945},{5344000,-238949},
  {5344014,-238958},{5344019,-238958},{5344023,-238957},{5344026,-238955},
  {5344029,-238952},{5344034,-238944},{5344059,-238905},{5344074,-238883},
  {5344086,-238862},{5344092,-238852},{5344094,-238848},{5344109,-238817},
  {5344120,-238790},{5344139,-238739},{5344159,-238689}
 };
 cruise.n=sizeof(path)/sizeof(path[0]);
 for(int i=0;i<cruise.n;i++){cruise.lat[i]=path[i][0];cruise.lon[i]=path[i][1];}
 drive_auto=drive_limit_mode=0;
 em_lat=5343870;em_lon=-238866;em_course=340;em_speed=370;
 drive_target_speed=430;em_follow=0;drive_reset();em_gps();
 update_road_context();render_background_dirty=1;
}
static int em_sample_receipt;
static void em_step(void){
 if(em_sample_receipt&&!ts_active){
  ts_last=(struct TripReceipt){0};em_sample_receipt=0;
 }
 u32 now=s_now_ms();
 int model_due=frame_due(now,em_next_model);
 if(model_due){
 em_next_model=frame_after(em_next_model,now,FRAME_MODEL_MS);
 if(cruise.n&&!drive_limit_mode&&em_lat>=5343950)drive_target_speed=280;
 if(em_fix)drive_follow(now);
 em_last_move=now;
 if(!em_last_sample||now-em_last_sample>=1000){em_gps();em_last_sample=now;}
 runtime_track_gps(now);runtime_route_context(em_tick);
 runtime_prepare_services(em_tick++);runtime_model_services(now);em_phone(now);
 /* The host returns to the drive instead of operating any power hardware. */
 if(ts_active&&ts_mode==TS_SHUTDOWN&&ts_service(now,1))ts_close();
 if(sample_camera){
  u32 age=now-sample_camera_at;
  u32 remaining=em_camera_remaining();
  if(remaining<3||age>6500||!gps.fix||!pref.cameras||!(region_flags&2)){
   sample_camera=0;camera_clear();camera_next_ms=0;
  }else{
   camera_visible=1;camera_average=0;
   camera_current=em_camera;
   camera_distance=remaining;camera_warn_span_m=em_camera_span;
  }
 }
 }
 em_outlook(s_now_ms());
 em_intel(s_now_ms());
 render_runtime_step(s_now_ms(),model_due);
 /* AppKit calls once per display tick. The device services these immediate
  * preparation deadlines between refreshes. Do the same in the host. */
 for(int n=0;n<EXPLORE_FRAME_COUNT&&(explore_preparing()||
     (overlay.batch_count&&overlay.built<overlay.batch_count));n++)
  render_runtime_step(s_now_ms(),0);
 /* Device services route work after the model/render phase. Keep host budgets
  * distinct; do not interleave route calculations inside model service. */
 if(model_due){
 if(route_status==R_CALC)route_service_until(s_now_ms()+12);
 if(route_status==R_READY){route_service_until(s_now_ms());if(trip_plan_pending())trip_plan_service_until(s_now_ms()+8);else if(model_due)nearby_detour_service(s_now_ms()+4);}
 }
}

static int song=0,em_source;
static u32 music_at;
static void sample_song(void){
 const char*title[]={"Midnight City","Sweet Disposition","An Interlude Between Two Distant Shores","Live radio"};
 const char*artist[]={"M83","The Temper Trap","Northern Signals","City FM"};
 const char*album[]={"Hurry Up, We're Dreaming","Conditions","Tidal Patterns",""};
 copystr(btui.title,sizeof(btui.title),title[song]);
 copystr(btui.artist,sizeof(btui.artist),artist[song]);
 copystr(btui.album,sizeof(btui.album),album[song]);
 btui.pos=0;btui.dur=song==3?0:243;music_at=s_now_ms();
}
void demo_init(int fresh){
 load_prefs();load_font();csw_defaults(csw.map);
#if CLIO_UNICODE
 cliou_load(CLIO_HOST_ROOT "clio843/maps/fonts.cpf");
#endif
 /* Explicitly simulated owner, not imported private history. */
 hw_bluetooth_enabled=1;btui.connected=btui.paired=1;copystr(btui.device,sizeof(btui.device),"Emulator Link");
 car.tempok=1;car.temp=14;copystr(car.volume,sizeof(car.volume),"VOL 12");
 load_last_fix();
 if(!fresh){
  load_trip();trip_resume_driving();
  if(trip.active){
   if(lastfix_valid){em_lat=lastfix_lat;em_lon=lastfix_lon;em_course=lastfix_course;}
   drive_reset();drive_limit_mode=1;em_follow=1;
  }
 }
 em_gps();track_valid=0;update_smooth_track();update_display_course();
 seed_boot_theme();load_map();load_route_data();load_regions();load_timezones();load_cameras();
 forecast_load();ts_load();mob_load();ni_learning_load();mob_fave_load();ml_load();dp_load();
 nfaves=read_places(FAVES_PATH,faves,FAVE_MAX);nrecents=read_places(RECENT_PATH,recents,RECENT_MAX);

 if(fresh){ap_preset(&appearance,AP_LAGUNA);pref.theme=THEME_NIGHT;pref.calls=1;apply_palette(1);save_prefs();}
 /* Simulate a full phone weather forecast at boot, including its normal expiry path. */
 lw_apply(LW_COND_CLOUD|(18u<<8)|(12u<<16),13,60,"Cloudy",s_now_ms());
 em_outlook(s_now_ms());
 em_intel(s_now_ms());
 em_favourites();
 /* Synthetic paired peer and call log, confined to the local simulator. */
 copystr(btui.device_addr,sizeof(btui.device_addr),"02:00:00:00:00:06");
 copystr(book_peer,sizeof(book_peer),btui.device_addr);directory_status.state=PB_READY;
 recent_count=contact_count<4?contact_count:4;
 for(int i=0;i<recent_count;i++){
  recent_calls[i]=contacts[recent_count-1-i];
  copystr(recent_calls[i].time,sizeof(recent_calls[i].time),i==0?"26010115:35":i==1?"26010113:42":i==2?"26010109:15":"26010108:04");
 }
 em_ready(s_now_ms());em_phone(s_now_ms());
 btui.playing=1;sample_song();btui.pos=92;
 refresh_theme();
 em_last_move=em_last_sample=em_next_model=s_now_ms();
 render_runtime_reset(em_last_move);em_step();
 fprintf(stderr,"Map %d, routing %d, dashboard\n",mapok,routeok);
}
void demo_key(int key){
 unsigned seq=bt_cmd_seq;
 u32 now=s_now_ms();
 switch(key){
 case 315: /* Simulator shortcut for comparing layouts without timing taps. */
  if(!sheet_page&&!rp_active&&!freecam&&!ts_active&&!qr_pill_presenting()&&
     !dash_phone_overlay()&&modal==MOD_NONE&&!dash_suggest_visible()){
   int target=!deck_view.only;
   deck_view.armed=0;deck_view.wait_split=target&&dash_expanded;
   dash_expanded=0;deck_request(target,now);
  }
  break;
 case 300: pref.theme=theme_resolved?THEME_DAY:THEME_NIGHT;refresh_theme();prefs_mark_dirty();break;
 case 317:
  if(modal!=MOD_NONE||sheet_page||rp_active||ts_active||freecam||trip.active||!em_fix)break;
  em_speed_trace();em_follow=1;
  break;
 case 316: /* Continue along the simulated road without directions. */
  if(modal!=MOD_NONE||sheet_page||rp_active||ts_active||freecam)break;
  if(cruise.n){
   cruise.n=0;em_follow=em_speed=0;drive_reset();em_gps();
  }else if(trip.active&&route_status==R_READY&&route_head+1<route_n){
   int start=route_head;
   cruise.n=route_n-start;
   if(cruise.n>CRUISE_SAMPLES)cruise.n=CRUISE_SAMPLES;
   for(int i=0;i<cruise.n;i++){cruise.lat[i]=route_lat[start+i];cruise.lon[i]=route_lon[start+i];}
   clear_trip();drive_reset();em_follow=drive_limit_mode=1;
  }
  break;
 case 301:
  if(modal!=MOD_NONE||sheet_page||rp_active||ts_active||freecam)break;
  cruise.n=0;
  if(trip.active){em_follow=0;em_speed=0;clear_trip();}
  else {set_destination("Old Trafford",5346320,-229100);drive_reset();drive_limit_mode=1;em_follow=1;}
  break;
 case 312:{
  if(ts_active){ts_close();break;}
  if(modal!=MOD_NONE||sheet_page||rp_active||freecam||qr_pill_presenting())break;
  /* Use the current drive when possible. Never save synthetic telemetry. */
  em_sample_receipt=!ts_live_meaningful()&&!ts_last.valid;
  if(em_sample_receipt){
   ts_last=(struct TripReceipt){.valid=1,.dist_m=32890,.dur_s=2440,.avg_mph10=302,.max_mph10=560};
   copystr(ts_last.dest_name,sizeof(ts_last.dest_name),"Old Trafford");
  }
  if(ts_open(TS_REVIEW,now))ts_begin_shutdown(now);
  break;
 }
 case 311:
  if(qr_pill_presenting()||(ts_active&&qr_pill_active==1)){
   if(qr_pill_idx+1<qr_pill_total)phone_qr_command('A',qr_pill_idx+1);
   else phone_qr_command('D',0);
  }else if(modal==MOD_NONE&&!ts_active)phone_qr_start(now);
  break;
 case 302:notice_success("Phone connected");break;
 case 303:em_fix=!em_fix;em_gps();break;
 case 304:if(!trip.active&&!cruise.n)break;em_follow=!em_follow;em_speed=0;drive_reset();break;
 case 305:
  if(modal==MOD_NONE&&!rp_active&&!ts_active&&!freecam&&!sheet_page){
   dash_expanded=0;menu_open(P_LAYOUT,0,now);
  }else if(sheet_page==P_LAYOUT)key_handle(K_BACK);
  break;
 case 308:
  if(em_call.state>=CALL_RING)em_ready(now);
  else em_call=(struct CallStatus){.token=now,.since=now,.state=CALL_RING,.number="+441632960042",.signal=4,.battery=3};
  em_phone(now);break;
 case 309:
  em_weather=(em_weather+1)%4;
  if(em_weather==1)lw_reset();
  else if(em_weather==2)lw_apply(LW_COND_RAIN|(24u<<8)|(8u<<16),12,60,"Rain",now);
  else lw_apply(LW_COND_CLOUD|(18u<<8)|(12u<<16),13,60,"Cloudy",now);
  forecast_panel_dirty=1;em_outlook(now);render_background_dirty=1;break;
 case 307:em_camera_place(now,EM_CAMERA_AHEAD_M);break;
 case K_ROTCW:case K_ROTCCW:{
  u8 b[28]={0};b[4]=5;b[8]=key==K_ROTCW?2:1;b[20]=1;b[24]=1;
  csw_feed(b,sizeof(b),now);int action=csw_next();if(action)console_key_handle(action);
  break;
 }
 case 313:case 314:{
  /* Inject a radio reading only inside the simulator. System audio
   * and the actual Bluetooth stream remain untouched. */
  if(!audio_source_detected()){audio_source_live=1;copystr(af.band,sizeof(af.band),"CD");}
  int level=parse_uint_tail(car.volume);if(level<0)level=12;
  set_volume(level+(key==313?-1:1));
  return;
 }
 case 310:
  /* Exercise the native Focus source selector while the phone stays paired. */
  em_source=(em_source+1)%6;
  if(em_source==1){
   set_band("FM");copystr(af.station,sizeof(af.station),"City FM");copystr(af.freq,sizeof(af.freq),"98.6");rebuild_source();
  }else if(em_source==2||em_source==3){
   process_audio_source(em_source==2?"MW":"RADIO LW");
   copystr(af.freq,sizeof(af.freq),em_source==2?"693 kHz":"198 kHz");rebuild_source();
  }else if(em_source==4){set_band("AUX");rebuild_source();}
  else if(em_source==5){
   set_band("CD");rebuild_source();btui.playing=0;bt_playback_request=-1;btui.title[0]=btui.artist[0]=btui.album[0]=0;btui.dur=btui.pos=0;
  }else{set_band("");btui.playing=1;bt_playback_request=-1;sample_song();}
  break;
 case 306:btui.connected=!btui.connected;btui.playing=0;bt_playback_request=-1;hud_bt_notice(btui.connected?"Phone connected":"Disconnected");break;
 default:if(known_remote_key(key))console_key_handle(key);
 }
 if(seq!=bt_cmd_seq){
  FILE*f=fopen(BT_CMD_PATH,"r");char cmd[32];
  if(f&&fscanf(f,"%*u %31s",cmd)==1){
   if(streq(cmd,"PLAY")||streq(cmd,"PAUSE"))btui.playing=streq(cmd,"PLAY");
   else if(streq(cmd,"NEXT")||streq(cmd,"PREV")){song=(song+(streq(cmd,"NEXT")?1:3))%4;sample_song();hud_pulse(&hud_source,HUD_TRACK,BT_TRACK_MS);}
  }
  if(f)fclose(f);
 }
 render_background_dirty=1;
}
const u16*demo_frame(void){
 u32 now=s_now_ms();
 if(now-music_at>=1000){music_at=now;if(btui.connected&&btui.playing&&btui.dur&&++btui.pos>=btui.dur){song=(song+1)%4;sample_song();hud_pulse(&hud_source,HUD_TRACK,BT_TRACK_MS);}}
 em_step();return display_fb;
}
void demo_close(void){
 if(trip.active){remember_live_fix();save_last_fix();}
 save_prefs();
}
const char*demo_status(void){
 static char status[256];
 static const char*cards[DASH_CARD_COUNT]={"GPS","Weather","Phone",0,"Navigation","Trip computer","Nearby","Drive Intel","Driving dynamics"};
 char view[48]="";
 if(modal==MOD_INTELLIGENCE_NOTICE)copystr(view,sizeof(view),"Press OK to continue");
 else if(ts_active)copystr(view,sizeof(view),"Trip summary");
 else if(qr_pill_presenting())copystr(view,sizeof(view),"Sync to phone");
 else if(sheet_page)copystr(view,sizeof(view),"Settings / menu");
 else if(rp_active)copystr(view,sizeof(view),"Map hub");
 else{
  int card=dash_active_card();
  if(dash_expanded)copystr(view,sizeof(view),"Full map");
  else if(card==DASH_CARD_PHONE)copystr(view,sizeof(view),dash_phone_overlay()?"Phone call":dash_phone_recent()?"Phone · Recents":"Phone · Favourites");
  else if(card==DASH_CARD_NEARBY)snprintf(view,sizeof(view),"Nearby · %s",nearby_cat_title(dash_nearby_cat));
  else snprintf(view,sizeof(view),deck_view.only?"Dashboard · %s":"Split · %s",cards[card]);
 }
 snprintf(status,sizeof(status),"SIM   /   %s   ·   %s   ·   %s   ·   %s   ·   %s",
  !mapok?"Atlas unavailable":!routeok?"No routing":"UK atlas",
  !em_fix?"GPS off":em_follow?"Driving":"Parked",
  !bt_source_selected()?hud_audio_tag():!btui.connected?"BT off":btui.playing?"Playing":dash_metadata()?"Paused":"BT connected",
  view,
  trip.active?"Route active":"Free driving");
 return status;
}
