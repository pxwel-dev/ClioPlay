/* Trip receipts, optical sync and shutdown / standby timing.
 *
 * Hardware safety (Carminat TomTom Model 29, verified via Ghidra decompilation):
 * - PAC03700 item 1 (UserPerceivedState: 1 -> 0) indicates radio On/Off standby
 *   while 12 V / screen stay alive -> soft 30 s auto-dismiss summary.
 * - /proc/barcelona/onoff bit 0 is the separate kernel switch-off latch whose
 *   hardware input stays asserted and re-latches on ~200 ms kernel polls even
 *   after writing "0". Therefore we NEVER treat re-assertion as a second press,
 *   ALWAYS flush & s_sync() all SD files BEFORE displaying the summary card,
 *   feed /dev/watchdog during the 30 s grace window (pausing automatically once
 *   optical QR scanning starts until sync finishes, then powering off 1 s after
 *   "Synced"), and immediately cancel shutdown if onoff stays 0 for >= 600 ms
 *   or UserPerceivedState returns to 1.
 * - Pure 32-bit freestanding C, zero heap allocation, 18-language Unicode. */
#ifndef CLIO_TRIP_SUMMARY_H
#define CLIO_TRIP_SUMMARY_H

#define TRIP_SUMMARY_MIN_M 300u
#define TRIP_SUMMARY_MIN_S 60u
#define TS_SHUTDOWN_MS 30000u
#define TS_STANDBY_MS 30000u
#define TS_SCAN_IDLE_MAX_MS 120000u
#define TS_CANCEL_CLEAR_MS 600u
#define TS_SYNCED_HOLD_MS 1000u


struct TripReceipt {
 u8 valid,completed,has_coords,has_time;
 u32 dist_m,dur_s,moving_s,end_epoch;
 u16 avg_mph10,max_mph10;
 s32 start_lat,start_lon,end_lat,end_lon;
 char dest_name[64];
 u32 journey_serial; /* 0 = receipt-only or legacy */
};

struct TripReceiptDisk {
 char magic[4]; /* "CTL1" */
 u8 ver,completed,has_coords,has_time;
 u32 dist_m,dur_s,moving_s,end_epoch;
 u16 avg_mph10,max_mph10;
 s32 start_lat,start_lon,end_lat,end_lon;
 char dest_name[64];
 u32 crc;
};

/* Optional trailer, backward compatible with the original CTL1 reader. */
#define TS_ID_MAGIC 0x31444954u
struct TripReceiptIdDisk {u32 magic,serial,check;};

static struct {
 int started,history_committed,session_counted;
 u32 start_ms,last_gps_ms,moving_ms;
 u32 last_move_ms,last_move_epoch;
 s32 prev_lat,prev_lon,last_move_lat,last_move_lon;
 int prev_valid,last_move_valid;
 struct TripReceipt cur;
} ts_live;

static struct {
 u32 trips,last_serial;
 struct TripReceipt receipt;
} ts_session;

static struct TripReceipt ts_last;
static int ts_active=0,ts_mode=TS_NONE,ts_focus=0,ts_exit_now=0;
static int ts_scan_paused=0,ts_scan_last_idx=-1,ts_standby_shown=0,ts_saw_user_off=0;
static u32 ts_opened_ms=0,ts_deadline_ms=0,ts_scan_paused_rem=0,ts_scan_last_ms=0;
static u32 ts_clear_since=0,ts_synced_at=0,ts_serial=0;

static u32 ts_crc32(const void*data,unsigned len){
 const u8*p=(const u8*)data;u32 h=2166136261u;
 for(unsigned i=0;i<len;i++){h^=p[i];h*=16777619u;}
 return h;
}

static void ts_reset_live(void){
 dynamics_reset();
 memzero(&ts_live,sizeof(ts_live));
}

static void ts_load(void){
 memzero(&ts_last,sizeof(ts_last));
 struct TripReceiptDisk d;
 long fd=s_open(LASTTRIP_PATH,O_RDONLY_,0);
 if(fd<0)return;
 long n=s_read((int)fd,&d,sizeof(d));
 struct TripReceiptIdDisk id;
 long id_n=n==(long)sizeof(d)?s_read((int)fd,&id,sizeof(id)):0;
 s_close((int)fd);
 if(n!=(long)sizeof(d))return;
 if(d.magic[0]!='C'||d.magic[1]!='T'||d.magic[2]!='L'||d.magic[3]!='1'||d.ver!=1)return;
 if(d.crc!=ts_crc32(&d,(unsigned)(sizeof(d)-sizeof(d.crc))))return;
 if(d.dist_m<50u&&d.dur_s<10u)return;
 ts_last.valid=1;
 ts_last.completed=d.completed?1u:0u;
 ts_last.has_coords=d.has_coords?1u:0u;
 ts_last.has_time=d.has_time?1u:0u;
 ts_last.dist_m=d.dist_m;
 ts_last.dur_s=d.dur_s;
 ts_last.moving_s=d.moving_s;
 ts_last.end_epoch=d.end_epoch;
 if(id_n==(long)sizeof(id)&&id.magic==TS_ID_MAGIC&&id.check==(ts_crc32(&id,sizeof(id)-sizeof(id.check))^d.crc))
  ts_last.journey_serial=id.serial;
 ts_last.avg_mph10=d.avg_mph10;
 ts_last.max_mph10=d.max_mph10;
 ts_last.start_lat=d.start_lat;ts_last.start_lon=d.start_lon;
 ts_last.end_lat=d.end_lat;ts_last.end_lon=d.end_lon;
 d.dest_name[sizeof(d.dest_name)-1]=0;
 copystr(ts_last.dest_name,sizeof(ts_last.dest_name),d.dest_name);
}

static void ts_save(void){
 if(history_locked||!ts_last.valid)return;
 struct TripReceiptDisk d;
 memzero(&d,sizeof(d));
 d.magic[0]='C';d.magic[1]='T';d.magic[2]='L';d.magic[3]='1';d.ver=1;
 d.completed=ts_last.completed;d.has_coords=ts_last.has_coords;d.has_time=ts_last.has_time;
 d.dist_m=ts_last.dist_m;d.dur_s=ts_last.dur_s;d.moving_s=ts_last.moving_s;d.end_epoch=ts_last.end_epoch;
 d.avg_mph10=ts_last.avg_mph10;d.max_mph10=ts_last.max_mph10;
 d.start_lat=ts_last.start_lat;d.start_lon=ts_last.start_lon;
 d.end_lat=ts_last.end_lat;d.end_lon=ts_last.end_lon;
 copystr(d.dest_name,sizeof(d.dest_name),ts_last.dest_name);
 d.crc=ts_crc32(&d,(unsigned)(sizeof(d)-sizeof(d.crc)));
 long fd=s_open(LASTTRIP_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0644);
 if(fd<0)return;
 if(mob_write_all((int)fd,&d,sizeof(d))&&ts_last.journey_serial){
  struct TripReceiptIdDisk id={TS_ID_MAGIC,ts_last.journey_serial,0};
  id.check=ts_crc32(&id,sizeof(id)-sizeof(id.check))^d.crc;
  (void)mob_write_all((int)fd,&id,sizeof(id));
 }
 s_close((int)fd);
}

static u16 ts_compute_avg_mph10(u32 dist_m,u32 dur_s){
 if(!dur_s||!dist_m)return 0u;
 /* mph10 = dist_m * 22.3694 / dur_s = (dist_m * 2237) / (dur_s * 100), pure 32-bit safe */
 u32 m=dist_m>1500000u?1500000u:dist_m;
 u32 num=m*2237u;
 u32 den=dur_s*100u;
 if(!den)return 0u;
 u32 v=udiv32(num+den/2u,den);
 if(v>2000u)v=2000u;
 return (u16)v;
}

static void ts_track_gps(u32 now){
 if(!gps.fix)return;
 if(ts_live.history_committed){
  if(ts_active||gps.mph10<32)return;
  ts_reset_live();
 }

 if(trip.active&&trip.count>0){
  const char*dn=trip.target[trip.count-1].name;
  if(dn&&dn[0])copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),dn);
 }
 if(!ts_live.prev_valid){
  ts_live.prev_lat=gps.lat;ts_live.prev_lon=gps.lon;
  ts_live.prev_valid=1;ts_live.last_gps_ms=now;
  return;
 }
 u32 dt=now-ts_live.last_gps_ms;
 ts_live.last_gps_ms=now;
 if(dt>15000u){ts_live.prev_lat=gps.lat;ts_live.prev_lon=gps.lon;return;}
 u32 step=geo_seg_m(ts_live.prev_lat,ts_live.prev_lon,gps.lat,gps.lon);
 int moving=(gps.mph10>=15||(step>=8u&&step<=250u));
 if(moving){
  if(!ts_live.started){
   ts_live.started=1;
   ts_live.start_ms=now;
   ts_live.cur.start_lat=ts_live.prev_lat;
   ts_live.cur.start_lon=ts_live.prev_lon;
   ts_live.cur.has_coords=1;
   ts_standby_shown=0;
  }
  if(step>=4u&&step<=250u){
   ts_live.cur.dist_m=sat_add32(ts_live.cur.dist_m,step);
   ts_live.prev_lat=gps.lat;ts_live.prev_lon=gps.lon;
  }
  ts_live.moving_ms=sat_add32(ts_live.moving_ms,dt);
  ts_live.cur.moving_s=udiv32(ts_live.moving_ms,1000u);
  if(gps.mph10>0&&(u16)gps.mph10>ts_live.cur.max_mph10){
   u16 s=(u16)(gps.mph10>2000?2000:gps.mph10);
   ts_live.cur.max_mph10=s;
  }
  ts_live.cur.end_lat=gps.lat;ts_live.cur.end_lon=gps.lon;
  ts_live.last_move_ms=now;ts_live.last_move_lat=gps.lat;ts_live.last_move_lon=gps.lon;ts_live.last_move_valid=1;
  {
   u32 ep=mob_time(now);
   if(ep==MOB_UNKNOWN&&gps.year>=2000&&gps.mon>=1&&gps.day>=1&&gps.hour>=0)
    ep=mob_epoch(gps.year,gps.mon,gps.day,gps.hour,gps.min,gps.sec);
   ts_live.last_move_epoch=ep;
  }
 }
 if(ts_live.started){
  ts_live.cur.dur_s=udiv32(now-ts_live.start_ms,1000u);
  if(ts_live.cur.dur_s<ts_live.cur.moving_s)ts_live.cur.dur_s=ts_live.cur.moving_s;
  ts_live.cur.avg_mph10=ts_compute_avg_mph10(ts_live.cur.dist_m,ts_live.cur.dur_s?ts_live.cur.dur_s:1u);
  ts_live.cur.valid=1;
 }
}

static int ts_live_cur_meaningful(void){
 if(ts_live.history_committed)return 1;
 if(!ts_live.started)return 0;
 return ts_live.cur.dist_m>=TRIP_SUMMARY_MIN_M||(ts_live.cur.dur_s>=TRIP_SUMMARY_MIN_S&&ts_live.cur.dist_m>=50u);
}

static int ts_live_meaningful(void){
 return ts_live_cur_meaningful()||ts_session.trips>0u;
}

static void ts_session_record(const struct TripReceipt*r){
 if(!r||!r->valid)return;
 if(r->journey_serial&&r->journey_serial==ts_session.last_serial){
  ts_session.receipt.completed|=r->completed;
  if(ts_session.trips==1u)ts_session.receipt=*r;
  ts_live.session_counted=1;
  return;
 }
 if(!r->journey_serial&&ts_live.session_counted){
  if(ts_session.trips==1u)ts_session.receipt=*r;
  return;
 }
 if(!ts_session.trips){
  ts_session.receipt=*r;
  ts_session.trips=1u;
 }else{
  ts_session.trips++;
  ts_session.receipt.dist_m=sat_add32(ts_session.receipt.dist_m,r->dist_m);
  ts_session.receipt.dur_s=sat_add32(ts_session.receipt.dur_s,r->dur_s);
  ts_session.receipt.moving_s=sat_add32(ts_session.receipt.moving_s,r->moving_s);
  if(r->max_mph10>ts_session.receipt.max_mph10)ts_session.receipt.max_mph10=r->max_mph10;
  ts_session.receipt.avg_mph10=ts_compute_avg_mph10(ts_session.receipt.dist_m,ts_session.receipt.dur_s?ts_session.receipt.dur_s:1u);
  ts_session.receipt.completed|=r->completed;
  if(r->has_coords){ts_session.receipt.end_lat=r->end_lat;ts_session.receipt.end_lon=r->end_lon;ts_session.receipt.has_coords=1u;}
  if(r->has_time){ts_session.receipt.end_epoch=r->end_epoch;ts_session.receipt.has_time=1u;}
  if(r->dest_name[0])copystr(ts_session.receipt.dest_name,sizeof(ts_session.receipt.dest_name),r->dest_name);
  ts_session.receipt.journey_serial=r->journey_serial;
 }
 ts_session.last_serial=r->journey_serial;
 ts_live.session_counted=1;
}

static void ts_commit_mobility_receipt(const struct MobJourney*j){
 if(!j||!j->serial)return;
 struct TripReceipt*r=&ts_live.cur;
 ts_live.started=1;ts_live.history_committed=1;
 r->valid=1;r->has_coords=1;r->journey_serial=j->serial;
 r->dist_m=j->distance;r->dur_s=j->duration;
 if(r->moving_s>r->dur_s)r->moving_s=r->dur_s;
 r->avg_mph10=ts_compute_avg_mph10(r->dist_m,r->dur_s);
 r->start_lat=j->origin.lat;r->start_lon=j->origin.lon;
 r->end_lat=j->dest.lat;r->end_lon=j->dest.lon;
 r->has_time=j->depart!=MOB_UNKNOWN&&j->depart<=CLIO_DATE_MAX&&j->duration<=CLIO_DATE_MAX-j->depart;
 r->end_epoch=r->has_time?j->depart+j->duration:0;
 const char*name=qr_mob_place_name(r->end_lat,r->end_lon);
 if(name&&name[0])copystr(r->dest_name,sizeof(r->dest_name),name);
}

static void ts_finalize_receipt(u32 now,int completed){
 if(!ts_live_cur_meaningful())return;
 if(ts_live.history_committed){
  if(completed)ts_live.cur.completed=1u;
  ts_last=ts_live.cur;ts_session_record(&ts_last);ts_save();return;
 }
 /* Fallback receipt path (history disabled): trim any >= 45 s terminal parked tail. */
 int trimmed=ts_live.last_move_valid&&now>=ts_live.last_move_ms&&now-ts_live.last_move_ms>=MOB_STOP_SHUTDOWN_TRIM_MS;
 u32 end_ms=trimmed?ts_live.last_move_ms:now;
 ts_live.cur.dur_s=end_ms>=ts_live.start_ms?udiv32(end_ms-ts_live.start_ms,1000u):0u;
 if(ts_live.cur.dur_s<ts_live.cur.moving_s)ts_live.cur.dur_s=ts_live.cur.moving_s;
 if(!ts_live.cur.dur_s)ts_live.cur.dur_s=1u;
 if(!ts_live_cur_meaningful())return;
 ts_live.cur.avg_mph10=ts_compute_avg_mph10(ts_live.cur.dist_m,ts_live.cur.dur_s);
 if(completed)ts_live.cur.completed=1u;
 if(trimmed){ts_live.cur.end_lat=ts_live.last_move_lat;ts_live.cur.end_lon=ts_live.last_move_lon;ts_live.cur.has_coords=1;}
 else if(gps.fix){ts_live.cur.end_lat=gps.lat;ts_live.cur.end_lon=gps.lon;ts_live.cur.has_coords=1;}
 u32 ep=trimmed&&ts_live.last_move_epoch!=MOB_UNKNOWN?ts_live.last_move_epoch:mob_time(end_ms);
 if(ep==MOB_UNKNOWN&&!trimmed&&gps.year>=2000&&gps.mon>=1&&gps.day>=1&&gps.hour>=0){
  ep=mob_epoch(gps.year,gps.mon,gps.day,gps.hour,gps.min,gps.sec);
 }
 if(ep!=MOB_UNKNOWN){ts_live.cur.end_epoch=ep;ts_live.cur.has_time=1;}
 else{ts_live.cur.end_epoch=0;ts_live.cur.has_time=0;}
 if(!ts_live.cur.dest_name[0]&&ts_live.cur.has_coords){
  const char*nm=qr_mob_place_name(ts_live.cur.end_lat,ts_live.cur.end_lon);
  if(nm&&nm[0])copystr(ts_live.cur.dest_name,sizeof(ts_live.cur.dest_name),nm);
 }
 ts_live.cur.valid=1;
 ts_last=ts_live.cur;
 ts_session_record(&ts_last);
 ts_save();
}

static const struct TripReceipt* ts_current_receipt(void){
 if(ts_last.valid)return &ts_last;
 if(ts_live_cur_meaningful())return &ts_live.cur;
 return 0;
}
static const struct TripReceipt* ts_summary_receipt(void){
 if(ts_session.trips>1u&&ts_session.receipt.valid)return &ts_session.receipt;
 return ts_current_receipt();
}
static u32 ts_session_trip_count(void){return ts_session.trips;}
static int ts_has_receipt(void){return ts_current_receipt()!=0;}

/* Encode TLV 0x05 (Last-Trip Receipt) for CS1 optical QR sync. Returns byte
 * length written (0 if no receipt available). */
static int ts_encode_tlv05(u8*out,int cap){
 const struct TripReceipt*r=ts_current_receipt();
 if(!r||cap<40)return 0;
 int p=0;
 u8 fl=(u8)((r->completed?1u:0u)|(r->has_coords?2u:0u)|(r->has_time?4u:0u));
 qr_put_u8(out,&p,cap,fl);
 qr_put_u32(out,&p,cap,r->dist_m);
 qr_put_u32(out,&p,cap,r->dur_s);
 qr_put_u32(out,&p,cap,r->moving_s);
 qr_put_u16(out,&p,cap,r->avg_mph10);
 qr_put_u16(out,&p,cap,r->max_mph10);
 qr_put_u32(out,&p,cap,r->end_epoch);
 qr_put_s32(out,&p,cap,r->start_lat);
 qr_put_s32(out,&p,cap,r->start_lon);
 qr_put_s32(out,&p,cap,r->end_lat);
 qr_put_s32(out,&p,cap,r->end_lon);
 int tail=r->journey_serial&&cap>=42?4:0;
 int budget=cap-p-1-tail;if(budget>32)budget=32;if(budget<0)budget=0;
 int nlen=qr_utf8_trunc_len(r->dest_name,budget);
 qr_put_u8(out,&p,cap,(u8)nlen);
 qr_put_bytes(out,&p,cap,(const u8*)r->dest_name,nlen);
 if(tail)qr_put_u32(out,&p,cap,r->journey_serial);
 return p;
}

static void ts_close(void){
 if(!ts_active)return;
 ts_active=0;ts_mode=TS_NONE;ts_focus=0;ts_exit_now=0;
 ts_scan_paused=0;ts_scan_last_idx=-1;ts_scan_paused_rem=0;ts_scan_last_ms=0;
 ts_clear_since=0;ts_synced_at=0;ts_saw_user_off=0;
 qr_pill_dismiss();
 ts_serial++;
 render_background_dirty=1;
}

static int ts_open(int mode,u32 now){
 if(mode==TS_SHUTDOWN||mode==TS_STANDBY){
  if(!ts_live_meaningful())return 0;
  ts_finalize_receipt(now,0);
 }else{
  if(ts_live_meaningful())ts_finalize_receipt(now,ts_last.completed);
  if(!ts_last.valid)return 0;
 }
 ts_active=1;ts_mode=mode;ts_focus=0;ts_exit_now=0;
 ts_saw_user_off=(vehicle_can.user_valid&&vehicle_can.user_state!=1)?1:0;
 if(rp_active)rp_exit_to_driving(now);
 else{rp_close();leave_freecam();}
 if(mode!=TS_REVIEW)trip_discard_draft();

 if(sheet_page)menu_close(now);
 coordinates_active=0;
 modal=MOD_NONE;screen=SCR_MAP;
 /* Encode the receipt and committed trip after closing any route draft. */
 (void)phone_qr_command('S',0);
 ts_scan_paused=0;ts_scan_last_idx=-1;ts_scan_paused_rem=0;ts_scan_last_ms=0;
 ts_opened_ms=now;ts_clear_since=0;ts_synced_at=0;
 if(mode==TS_SHUTDOWN)ts_deadline_ms=now+TS_SHUTDOWN_MS;
 else if(mode==TS_STANDBY){ts_deadline_ms=now+TS_STANDBY_MS;ts_standby_shown=1;}
 else ts_deadline_ms=0;
 ts_serial++;
 render_background_dirty=1;
 return 1;
}

static int ts_begin_shutdown(u32 now){
 if(!ts_active)return ts_open(TS_SHUTDOWN,now);
 ts_mode=TS_SHUTDOWN;ts_exit_now=0;ts_clear_since=0;
 if(vehicle_can.user_valid&&vehicle_can.user_state!=1)ts_saw_user_off=1;
 ts_deadline_ms=now+TS_SHUTDOWN_MS;
 ts_scan_paused_rem=TS_SHUTDOWN_MS;
 ts_serial++;
 return 1;
}

/* The starter can briefly drop both UserPerceivedState and the kernel
 * power line. Confirm an edge before saving a receipt or closing a menu.
 * A real shutdown supersedes standby. Keep shutdown without a summary
 * on its existing immediate path. */
enum {TS_POWER_SETTLE_MS=1200};
static struct {int mode,saw_off,clearing;u32 since,clear;} ts_edge;
static int ts_power_sample(u32 now,int request,int standby){
 int off=vehicle_can.user_valid&&vehicle_can.user_state!=1;
 if(request&&ts_edge.mode!=TS_SHUTDOWN){
  ts_edge.mode=TS_SHUTDOWN;ts_edge.since=now;ts_edge.saw_off=off;
 }else if(!ts_edge.mode&&standby&&off){
  ts_edge.mode=TS_STANDBY;ts_edge.since=now;ts_edge.saw_off=1;
 }
 if(!ts_edge.mode)return TS_NONE;
 ts_edge.saw_off|=off;
 if(request)ts_edge.clearing=0;
 else if(!ts_edge.clearing){ts_edge.clearing=1;ts_edge.clear=now;}
 int mode=ts_edge.mode;
 if((ts_edge.saw_off&&vehicle_can.user_valid&&!off)||
    (mode==TS_SHUTDOWN&&ts_edge.clearing&&now-ts_edge.clear>=TS_CANCEL_CLEAR_MS)){
  mode=TS_NONE;
 }else if(now-ts_edge.since<TS_POWER_SETTLE_MS||(mode==TS_SHUTDOWN&&!request))return TS_NONE;
 memzero(&ts_edge,sizeof(ts_edge));
 return mode;
}
static void ts_reset_for_wake(void){
 memzero(&ts_edge,sizeof(ts_edge));
 ts_close();
 dynamics_reset();
 memzero(&ts_live,sizeof(ts_live));
 memzero(&ts_session,sizeof(ts_session));
 ts_standby_shown=0;
 ts_saw_user_off=0;
 ts_clear_since=0;
 ts_synced_at=0;
}

static int ts_key(int code,u32 now){
 if(!ts_active)return 0;
 if(ts_mode==TS_SHUTDOWN){
  /* Single Shut down action: OK / Back / Esc / Map / Menu shuts down immediately. */
  if(code==K_ENTER||code==K_BACK||code==K_ESC||code==K_MAP||code==K_MENU){
   ts_exit_now=1;ts_serial++;return 1;
  }
  return 1;
 }
 /* Standby or Review mode: any confirm/back/map dismisses cleanly. */
 if(code==K_ENTER||code==K_BACK||code==K_MAP||code==K_ESC){
  ts_close();return 1;
 }
 if(code==K_MENU){
  ts_close();menu_open(P_HOME,0,now);return 1;
 }
 return 1;
}

/* Returns 1 when TS_SHUTDOWN has finished and the process must power down. */
static int ts_service(u32 now,int onoff_active){
 if(!ts_active)return 0;
 if(ts_mode==TS_SHUTDOWN&&ts_exit_now)return 1;
 if(ts_mode==TS_SHUTDOWN&&vehicle_can.user_valid&&vehicle_can.user_state!=1)ts_saw_user_off=1;
 /* Key-off shutdown often asserts /proc/barcelona/onoff while PAC03700
  * UserPerceivedState is still 1 (radio/display still awake). Only cancel
  * TS_SHUTDOWN on UserPerceivedState==1 after a genuine 0->1 wakeup edge,
  * otherwise wait for onoff to stay clear >= TS_CANCEL_CLEAR_MS. */
 if(ts_mode==TS_STANDBY&&vehicle_can.user_valid&&vehicle_can.user_state==1){ts_close();return 0;}
 if(ts_mode==TS_SHUTDOWN&&ts_saw_user_off&&vehicle_can.user_valid&&vehicle_can.user_state==1){ts_close();return 0;}
 /* Wait for a continuous clear interval so brief gaps in the kernel latch
  * do not cancel shutdown during the countdown or QR confirmation. */
 if(ts_mode==TS_SHUTDOWN){
  if(onoff_active)ts_clear_since=0;
  else if(!ts_clear_since)ts_clear_since=now;
  else if((s32)(now-ts_clear_since)>=(s32)TS_CANCEL_CLEAR_MS){ts_close();return 0;}
 }
 if(qr_pill_active==2){
  if(!ts_synced_at){ts_synced_at=now;ts_serial++;}
  if((s32)(now-ts_synced_at)>=(s32)TS_SYNCED_HOLD_MS){
   if(ts_mode==TS_SHUTDOWN){ts_exit_now=1;return 1;}
   if(ts_mode==TS_STANDBY){ts_close();return 0;}
   qr_pill_dismiss();ts_synced_at=0;ts_scan_paused=0;ts_scan_last_idx=-1;
  }
  return 0;
 }
 /* Detect optical scan initiation via phone CLP3:Q ACK (or frame advance):
  * pause the auto-shutdown / standby countdown until complete sync finishes. */
 if(qr_pill_active==1&&(qr_pill_bt_ack||qr_pill_idx>0)){
  if(!ts_scan_paused){
   ts_scan_paused=1;
   ts_scan_paused_rem=time_before_u32(now,ts_deadline_ms)?(ts_deadline_ms-now):0u;
   ts_scan_last_ms=now;
   ts_scan_last_idx=qr_pill_idx;
   ts_serial++;
  }else if(qr_pill_idx!=ts_scan_last_idx){
   ts_scan_last_idx=qr_pill_idx;
   ts_scan_last_ms=now;
   ts_serial++;
  }
 }
 if(ts_mode==TS_SHUTDOWN){
  /* While scanning is in progress, hold shutdown until sync completes (with a
   * generous 120 s abandoned-scan safety ceiling). */
  if(ts_scan_paused){
   if((u32)(now-ts_scan_last_ms)>=TS_SCAN_IDLE_MAX_MS)return 1;
   return 0;
  }
  if(!time_before_u32(now,ts_deadline_ms))return 1;
  return 0;
 }
 if(ts_mode==TS_STANDBY){
  if(ts_scan_paused){
   if((u32)(now-ts_scan_last_ms)>=TS_SCAN_IDLE_MAX_MS)ts_close();
  }else if(!time_before_u32(now,ts_deadline_ms)){
   ts_close();
  }
 }
 return 0;
}

static void ts_format_speed(char*out,unsigned cap,u16 mph10){
 out[0]=0;
 if(display_imperial()){
  u32 mph=udiv32((u32)mph10+5u,10u);
  append_int(out,cap,(int)mph);appendstr(out,cap," mph");
 }else{
  u32 kmh=udiv32((u32)mph10*161u+500u,1000u);
  append_int(out,cap,(int)kmh);appendstr(out,cap," km/h");
 }
}

static void ts_format_duration(char*out,unsigned cap,u32 sec){
 out[0]=0;
 u32 mins=udiv32(sec+30u,60u);
 if(mins<1u)mins=1u;
 if(mins>=60u){
  append_int(out,cap,(int)(mins/60u));appendstr(out,cap,"h ");
  if(mins%60u<10u)appendstr(out,cap,"0");
  append_int(out,cap,(int)(mins%60u));appendstr(out,cap,"m");
 }else{
  append_int(out,cap,(int)mins);appendstr(out,cap," min");
 }
}

static u32 ts_transition_ms(void){
 return pref.dash_motion==2?0u:pref.dash_motion?150u:300u;
}
static int ts_animation_active(u32 now){
 return ts_active&&now-ts_opened_ms<ts_transition_ms();
}

static const char* ts_shutdown_action_label(void){
 return ui_tr(pref.fast_wake?"Suspend":"Shut down");
}

#endif
