/* Native verification of ClioPlay v4.0 Shutdown-Initiated Trip Summary,
 * Model 29 hardware-safe onoff/standby grace window, CS1 TLV 0x05 Last-Trip
 * Receipt encoding, persistence, and on-demand Trip menu review. */
#define HOST_TEST 1
#define main clio040_host_main
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void feed_drive_step(u32 t,s32 lat,s32 lon,int mph10){
 gps.fix=1;gps.lat=lat;gps.lon=lon;gps.mph10=mph10;
 gps.year=2026;gps.mon=6;gps.day=15;gps.hour=17;gps.min=40;gps.sec=(int)((t/1000u)%60u);
 ts_track_gps(t);
}

int main(void){
 mkdir(CLIO_HOST_ROOT "clio843",0777);
 unlink(LASTTRIP_PATH);
 ts_reset_live();ts_load();
 assert(!ts_last.valid&&!ts_has_receipt());

 /* 1. Driveway-only ignition cycle (< 300m & < 60s): MUST skip summary (0ms shutdown). */
 u32 t=10000u;
 feed_drive_step(t,5498000,-165000,0);
 feed_drive_step(t+2000u,5498030,-165000,60); /* ~33m */
 assert(!ts_live_meaningful());
 vehicle_can.user_valid=1;vehicle_can.user_state=0;
 assert(!ts_power_sample(100,0,1)&&!ts_power_sample(700,0,0));
 vehicle_can.user_state=1;assert(!ts_power_sample(800,0,0)&&!ts_edge.mode);
 assert(!ts_power_sample(900,1,0)&&!ts_power_sample(1000,0,0));
 assert(!ts_power_sample(1700,0,0)&&!ts_edge.mode);
 vehicle_can.user_state=0;assert(!ts_power_sample(2000,0,1));
 assert(ts_power_sample(3200,0,0)==TS_STANDBY);
 assert(!ts_power_sample(3300,1,0)&&ts_power_sample(4500,1,0)==TS_SHUTDOWN);
 vehicle_can.user_valid=vehicle_can.user_state=0;
 assert(!ts_open(TS_SHUTDOWN,t+5000u));
 assert(!ts_active);

 /* 2. Real drive (~2.2 km, ~2 min, peak 52 mph) to named destination. */
 memzero(&trip,sizeof(trip));
 trip.active=1;trip.count=1;trip.active_idx=0;
 trip.target[0]=(struct TripTarget){5500000,-165000,"Newcastle Quayside"};
 s32 lat=5498030;
 for(int step=1;step<=22;step++){
  t+=5000u;
  lat+=90; /* ~100 m per 5 s -> ~2.2 km total, ~45 mph */
  feed_drive_step(t,lat,-165000,step==12?520:440);
 }
 assert(ts_live_meaningful());
 assert(ts_live.cur.dist_m>=1800u&&ts_live.cur.dist_m<=2500u);
 assert(ts_live.cur.max_mph10==520u);
 assert(ts_live.cur.avg_mph10>=300u&&ts_live.cur.avg_mph10<=550u);
 assert(strcmp(ts_live.cur.dest_name,"Newcastle Quayside")==0);

 /* 3. Finalize + save + reload persistence + corrupt CRC rejection. */
 ts_finalize_receipt(t+1000u,1);
 assert(ts_last.valid&&ts_last.completed==1&&ts_last.has_coords&&ts_last.has_time);
 struct TripReceipt saved=ts_last;
 memzero(&ts_last,sizeof(ts_last));
 ts_load();
 assert(ts_last.valid&&ts_last.dist_m==saved.dist_m&&ts_last.dur_s==saved.dur_s);
 assert(ts_last.max_mph10==520u&&strcmp(ts_last.dest_name,"Newcastle Quayside")==0);

 /* Verify CS1 QR bundle contains TLV 0x05 with exact dist_m & dest_name! */
 int frames=qr_sync_build();
 assert(frames>=1&&qr_sync_len>31);
 int pos=29,payload_end=qr_sync_len-2,found_tlv5=0;
 while(pos+3<=payload_end){
  u8 tag=qr_sync_buf[pos];
  u16 blen=(u16)(qr_sync_buf[pos+1]|((u16)qr_sync_buf[pos+2]<<8));
  pos+=3;
  assert(pos+blen<=payload_end);
  if(tag==0x05){
   found_tlv5=1;
   assert(blen>=38);
   const u8*sec=qr_sync_buf+pos;
   assert((sec[0]&7u)==7u); /* completed | has_coords | has_time */
   u32 dm=(u32)sec[1]|((u32)sec[2]<<8)|((u32)sec[3]<<16)|((u32)sec[4]<<24);
   u16 maxs=(u16)(sec[15]|((u16)sec[16]<<8));
   u8 nlen=sec[37];
   assert(dm==saved.dist_m&&maxs==520u&&nlen==18u);
   assert(memcmp(sec+38,"Newcastle Quayside",18)==0);
  }
  pos+=blen;
 }
 assert(found_tlv5);

 /* The small Menu sheet is genuinely reachable via a Trip Summary review.
  * It is not the obsolete full-screen menu and must retain this entry point. */
 assert(ts_open(TS_REVIEW,t+1500u));
 key_handle(K_MENU);assert(!ts_active&&sheet_page==P_HOME&&screen==SCR_MENU);
 key_handle(K_BACK);assert(sheet_page==P_CLOSED&&screen==SCR_MAP);

 /* 4. Hard Shutdown (TS_SHUTDOWN) Model 29 hardware-safe state machine. */
 u32 sd_t=t+2000u;
 vehicle_can.user_valid=1;vehicle_can.user_state=0;
 hud_capture_clock=1;hud_capture_ms=sd_t-500u;
 rp_begin_session(RP_MODE_EXPLORE,hud_capture_ms);
 enter_freecam_at(5499800,-166000,5);
 menu_open(P_SETTINGS,0,hud_capture_ms);
 hud_capture_ms=sd_t;
 assert(rp_active&&freecam&&sheet_page==P_SETTINGS);
 trip_draft_valid=trip_start_pending=1;
 struct HudCard visible={0};
 visible.box=hud_box(8,8,105,27);
 for(int i=0;i<HC_COUNT;i++)hud_set_card(i,visible,sd_t-500u);
 assert(ts_open(TS_SHUTDOWN,sd_t));
 assert(ts_active&&ts_mode==TS_SHUTDOWN&&qr_pill_active==1);
 assert(screen==SCR_MAP&&!rp_active&&!freecam&&freecam_anim_mode==FC_ANIM_FRAME_CAR);
 assert(sheet_page==P_CLOSED&&!trip_draft_valid&&!trip_start_pending&&trip.active);
 hud_prepare(6,sd_t,1);hud_driver_prepare(sd_t);
 assert(ts_animation_active(sd_t)&&hud_pose(&hud_tween[HC_CLOCK],sd_t).a==256);
 hud_prepare(6,sd_t+160u,1);hud_driver_prepare(sd_t+160u);
 for(int i=0;i<HC_COUNT;i++)if(i!=HC_CLOCK)assert(hud_pose(&hud_tween[i],sd_t+160u).a>0&&hud_pose(&hud_tween[i],sd_t+160u).a<256);
 hud_prepare(6,sd_t+320u,1);hud_driver_prepare(sd_t+320u);
 for(int i=0;i<HC_COUNT;i++)if(i!=HC_CLOCK)assert(hud_pose(&hud_tween[i],sd_t+320u).a==0);
 assert(hud_tween[HC_CLOCK].target.box.a==256&&!ts_animation_active(sd_t+320u));
 /* Simulate kernel re-asserting onoff=1 every 200ms (with 0 in between) -> MUST NOT cancel or exit early! */
 for(u32 dt=100u;dt<=5000u;dt+=100u){
  int onoff=((dt%200u)==0)?1:0;
  assert(ts_service(sd_t+dt,onoff)==0);
  assert(ts_active&&ts_mode==TS_SHUTDOWN);
 }
 /* Render Day & Night cards (verify zero OOB/UBSan, both Shut down & Suspend labels). */
 pref.fast_wake=0;
 assert(strcmp(ts_shutdown_action_label(),"Shut down")==0);
 apply_palette(0);fill(0,0,W,H,C_MAP_BG);ts_draw(sd_t+5000u);
 apply_palette(1);fill(0,0,W,H,C_MAP_BG);ts_draw(sd_t+5000u);
 pref.fast_wake=1;
 assert(strcmp(ts_shutdown_action_label(),"Suspend")==0);
 apply_palette(0);fill(0,0,W,H,C_MAP_BG);ts_draw(sd_t+5000u);
 apply_palette(1);fill(0,0,W,H,C_MAP_BG);ts_draw(sd_t+5000u);
 pref.fast_wake=0;

 /* Default shutdown window is 30s (still active at 25s). */
 assert(ts_service(sd_t+25000u,1)==0&&ts_active&&!ts_scan_paused);

 /* Active phone QR scan (CLP3:Q:A) pauses the 30s countdown indefinitely until sync completes! */
 assert(phone_qr_command('A',1));
 assert(qr_pill_bt_ack==1);
 assert(ts_service(sd_t+25200u,1)==0&&ts_scan_paused==1);
 /* Still open well past the original 30s deadline while scanning continues! */
 assert(ts_service(sd_t+45000u,1)==0&&ts_active&&ts_scan_paused==1);
 ts_draw(sd_t+45000u);

 /* Completion (CLP3:Q:D) -> flashes Synced for exact 1s rule then returns EXIT! */
 hud_capture_ms=sd_t+46000u;
 assert(phone_qr_command('D',0));
 assert(qr_pill_active==2);
 ts_draw(sd_t+46000u);
 assert(ts_service(sd_t+46000u,1)==0);
 qr_pill_service(sd_t+46900u);
 assert(ts_service(sd_t+46900u,1)==0&&qr_pill_active==2);
 qr_pill_service(sd_t+47050u);
 assert(ts_service(sd_t+47050u,1)==1); /* 1050ms >= 1000ms -> clean 1s shutdown! */
 ts_close();

 /* Unscanned 30s auto-shutdown expires cleanly right at 30s. */
 u32 sd_auto=sd_t+50000u;
 assert(ts_open(TS_SHUTDOWN,sd_auto));
 assert(ts_service(sd_auto+29500u,1)==0&&ts_active);
 assert(ts_service(sd_auto+30050u,1)==1);
 ts_close();

 /* 5. Ignition-back-on cancellation: onoff drops to 0 for >= 600ms -> cancels shutdown! */
 u32 sd2=sd_auto+40000u;
 assert(ts_open(TS_SHUTDOWN,sd2));
 assert(ts_service(sd2+100u,0)==0&&ts_active);
 assert(ts_service(sd2+500u,0)==0&&ts_active);
 assert(ts_service(sd2+750u,0)==0&&!ts_active); /* 650ms >= 600ms -> cancelled! */

 /* 6. Deliberate OK on "Shut down" exits immediately! */
 assert(ts_open(TS_SHUTDOWN,sd2+1000u));
 assert(ts_focus==0);
 assert(ts_key(K_ENTER,sd2+1200u)&&ts_exit_now==1);
 assert(ts_service(sd2+1200u,1)==1);
 ts_close();

 /* 7. Soft Standby (PAC03700 item 1: 1 -> 0): 20s auto-dismiss, cancels if user_state->1. */
 u32 sb=sd2+5000u;
 vehicle_can.user_state=0;
 assert(ts_open(TS_STANDBY,sb)&&ts_active&&ts_mode==TS_STANDBY);
 assert(ts_service(sb+10000u,0)==0&&ts_active);
 vehicle_can.user_state=1; /* User switched radio back ON -> dismiss immediately */
 assert(ts_service(sb+10200u,0)==0&&!ts_active);

 /* A hard power request takes over an existing standby scan and its session. */
 vehicle_can.user_state=0;
 assert(ts_open(TS_STANDBY,sb+11000u));
 u32 sid=qr_pill_sid;
 assert(phone_qr_command('A',1));
 assert(!ts_service(sb+11500u,0)&&ts_scan_paused);
 assert(ts_begin_shutdown(sb+12000u));
 assert(ts_mode==TS_SHUTDOWN&&ts_scan_paused&&qr_pill_sid==sid);
 assert(ts_deadline_ms==sb+12000u+TS_SHUTDOWN_MS);
 ts_close();

 /* A restored ignition takes precedence over a completed scan. */
 assert(ts_open(TS_SHUTDOWN,sb+12500u)&&phone_qr_command('D',0));
 vehicle_can.user_state=1;
 assert(!ts_service(sb+12600u,1)&&!ts_active);

 /* 7b. Arrival + immediate key-off while UserPerceivedState is still 1 (radio awake):
  * MUST stay open cleanly (never rapid-close/reopen loop), clear completed arrived trip,
  * preserve completed=1, still cancel on onoff clear >= 600ms or genuine 0->1 wakeup edge. */
 u32 arr_t=sb+20000u;
 clear_trip();
 ts_finalize_receipt(arr_t,1);
 vehicle_can.user_valid=1;vehicle_can.user_state=1;
 assert(ts_begin_shutdown(arr_t+200u));
 assert(ts_active&&ts_mode==TS_SHUTDOWN&&modal==MOD_NONE&&!trip.active&&ts_last.completed==1);
 for(u32 dt=100u;dt<=4000u;dt+=100u){
  int onoff=((dt%200u)==0)?1:0;
  assert(ts_service(arr_t+200u+dt,onoff)==0);
  assert(ts_active&&ts_mode==TS_SHUTDOWN);
 }
 /* Turning key back on (onoff clear >= 600ms) still cancels shutdown cleanly. */
 assert(ts_service(arr_t+4300u,0)==0&&ts_active);
 assert(ts_service(arr_t+5000u,0)==0&&!ts_active);
 /* If CAN later drops user_state 1->0 and then wakes 0->1, shutdown cancels cleanly too. */
 vehicle_can.user_valid=1;vehicle_can.user_state=1;
 assert(ts_begin_shutdown(arr_t+6000u)&&ts_active);
 assert(ts_service(arr_t+6100u,1)==0&&ts_active);
 vehicle_can.user_state=0;
 assert(ts_service(arr_t+6200u,1)==0&&ts_active&&ts_saw_user_off);
 vehicle_can.user_state=1;
 assert(ts_service(arr_t+6300u,1)==0&&!ts_active);

 /* 8. Trip summary (row 22) lives in Navigation; System has 7 rows including Fast wake (24) and Sleep timeout (25). */
 assert(settings_row(P_SET_NAV,3)==22&&settings_groups[4].count==7&&settings_row(P_SET_SYSTEM,2)==24&&settings_row(P_SET_SYSTEM,3)==25);

 /* A committed learned drive owns its distance, duration, raw end epoch,
  * and serial; repeated finalisation cannot extend it during QR countdown. */
 struct TripReceipt old_receipt=ts_last;
 struct MobJourney committed={0};
 committed.origin=(struct MobPoint){5499000,-160000};
 committed.dest=(struct MobPoint){5501450,-169420};
 committed.depart=mob_epoch(2007,4,25,16,30,0);
 committed.distance=11910u;committed.duration=750u;committed.serial=42u;
 ts_live.cur.dist_m=14162u;ts_live.cur.dur_s=900u;
 ts_commit_mobility_receipt(&committed);
 ts_finalize_receipt(arr_t+6400u,0);
 assert(ts_last.dist_m==11910u&&ts_last.dur_s==750u&&ts_last.journey_serial==42u);
 assert(ts_last.end_epoch==committed.depart+750u&&ts_last.has_time);
 ts_finalize_receipt(arr_t+6450u,0);assert(ts_last.dur_s==750u);
 ts_load();assert(ts_last.journey_serial==42u&&ts_last.dist_m==11910u);
 u8 receipt_wire[96];int receipt_len=ts_encode_tlv05(receipt_wire,sizeof(receipt_wire));
 assert(receipt_len>=42&&receipt_wire[receipt_len-4]==42&&receipt_wire[receipt_len-3]==0);
 ts_live.history_committed=0;ts_live.cur=old_receipt;ts_last=old_receipt;ts_save();

 /* 9. Corrupt lasttrip.dat rejected safely. */
 FILE*f=fopen(LASTTRIP_PATH,"r+b");assert(f);fseek(f,10,SEEK_SET);fputc(0xff,f);fclose(f);
 ts_load();assert(!ts_last.valid);

 /* The shutdown flush closes history. Ticking the countdown used to open
  * history.dat again, pinning the card when Fast wake tried to unmount it. */
 u32 history_off_t=arr_t+6500u;
 pref.learn_history=1;
 mobility_service(history_off_t-100u);
 assert(mob_recording&&mob_raw_fd>=0);
 shutdown_flush_all(history_off_t);
 assert(!mob_recording&&mob_raw_fd<0);
 assert(ts_begin_shutdown(history_off_t));
 mobility_service(history_off_t+100u);
 assert(!mob_recording&&mob_raw_fd<0);
 ts_close();
 mobility_service(history_off_t+200u);
 assert(mob_recording&&mob_raw_fd>=0);
 mob_stop_recording();

 /* 10. Powered-session multi-trip aggregate summary: 2 completed trips in one powered session
  *     total cleanly on the single shutdown Trip Summary card, while TLV 0x05 stays strictly on
  *     the latest individual journey_serial for clean Link deduplication. */
 ts_reset_for_wake();
 assert(ts_session_trip_count()==0u&&!ts_live_meaningful());
 struct MobJourney mj1={.origin={5497000,-161000},.dest={5499500,-158000},.depart=mob_epoch(2026,6,15,8,0,0),.serial=201u,.distance=9656u,.duration=900u};
 ts_live.cur.moving_s=780u;ts_live.cur.max_mph10=480u;
 ts_commit_mobility_receipt(&mj1);
 copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Work");
 ts_finalize_receipt(history_off_t+1000u,0);
 ts_finalize_receipt(history_off_t+1100u,0); /* duplicate finalize must NOT double-count */
 assert(ts_session_trip_count()==1u&&ts_summary_receipt()->dist_m==9656u);
 ts_reset_live();
 struct MobJourney mj2={.origin={5499500,-158000},.dest={5497000,-161000},.depart=mob_epoch(2026,6,15,8,30,0),.serial=202u,.distance=6437u,.duration=600u};
 ts_live.cur.moving_s=540u;ts_live.cur.max_mph10=620u;
 ts_commit_mobility_receipt(&mj2);
 copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),"Home");
 ts_finalize_receipt(history_off_t+2000u,0);
 assert(ts_session_trip_count()==2u);
 const struct TripReceipt*sr=ts_summary_receipt();
 assert(sr&&sr->dist_m==16093u&&sr->dur_s==1500u&&sr->moving_s==1320u&&sr->max_mph10==620u&&streq(sr->dest_name,"Home"));
 assert(ts_current_receipt()->journey_serial==202u&&ts_current_receipt()->dist_m==6437u);
 /* Tiny 20m creep after Trip 2 before shutdown must not corrupt ts_last or double-count trips */
 ts_reset_live();
 feed_drive_step(history_off_t+3000u,5497000,-161000,0);
 feed_drive_step(history_off_t+5000u,5497018,-161000,40);
 assert(ts_live_meaningful()&&!ts_live_cur_meaningful());
 ts_finalize_receipt(history_off_t+6000u,0);
 assert(ts_session_trip_count()==2u&&ts_last.journey_serial==202u&&ts_last.dist_m==6437u);
 ts_reset_for_wake();
 assert(ts_session_trip_count()==0u);

 puts("Trip summary: telemetry, persistence/CRC, CS1 TLV 0x05, Model 29 safe shutdown/standby, multi-trip session totals & QR sync passed.");
 return 0;
}
