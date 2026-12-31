#include <assert.h>
#include <stdio.h>
#include <string.h>

#define HOST_TEST 1
#define CLIO_THEME_TEST 1
#define main clio_ui_main
#include "../clio843/src/clio040.c"
#undef main

static void write_prefs_raw(const char *txt){
 FILE *f = fopen(PREF_PATH, "wb");
 assert(f != NULL);
 assert(fwrite(txt, 1, strlen(txt), f) == strlen(txt));
 fclose(f);
}

static void read_prefs_raw(char *buf, size_t cap){
 FILE *f = fopen(PREF_PATH, "rb");
 assert(f != NULL);
 size_t n = fread(buf, 1, cap - 1, f);
 buf[n] = 0;
 fclose(f);
}

static int hw_switch_off, hw_reset_error, hw_read_error, hw_calls;

static long test_hw_ioctl(int fd, u32 request, long arg){
 assert(fd == 3);
 if(hw_calls++ == 0){
  assert(request == CLIO_IOW_RESET_ONOFF && arg == 0);
  return hw_reset_error;
 }
 assert(hw_calls == 2 && request == CLIO_IOR_HWSTATUS && arg != 0);
 ((u16 *)arg)[1] = (u16)hw_switch_off;
 return hw_read_error;
}

static int rtc_calls,rtc_mismatch;
static struct clio_rtc_wkalrm rtc_written;
static long test_rtc_ioctl(int fd,u32 request,long arg){
 assert(fd==3);
 switch(rtc_calls++){
 case 0:
  assert(request==CLIO_RTC_RD_TIME);
  *(struct clio_rtc_time*)arg=(struct clio_rtc_time){.tm_year=126,.tm_mon=11,.tm_mday=31,
     .tm_hour=23,.tm_min=45,.tm_sec=25};
  break;
 case 1:
  assert(request==CLIO_RTC_WKALM_SET);
  rtc_written=*(const struct clio_rtc_wkalrm*)arg;
  assert(rtc_written.enabled&&rtc_written.time.tm_year==127&&rtc_written.time.tm_mon==0);
  assert(rtc_written.time.tm_mday==1&&rtc_written.time.tm_hour==0&&rtc_written.time.tm_min==45);
  break;
 case 2:
  assert(request==CLIO_RTC_WKALM_RD);
  ((struct clio_rtc_wkalrm*)arg)->time=rtc_written.time;
  if(rtc_mismatch)((struct clio_rtc_wkalrm*)arg)->time.tm_min++;
  break;
 default:
  assert(0);
 }
 return 0;
}

static void test_alarm_verification(void){
 u32 sleep_sec=0,alarm_sec=0;
 assert(sleep_rtc_program_alarm(3,60,&sleep_sec,&alarm_sec,test_rtc_ioctl));
 assert(rtc_calls==3&&alarm_sec-sleep_sec==3600u);
 rtc_mismatch=1;rtc_calls=0;
 assert(!sleep_rtc_program_alarm(3,60,&sleep_sec,&alarm_sec,test_rtc_ioctl));
 assert(sleep_rtc_alarm_enabled("rtc_time\t: 22:05:04\nalarm_IRQ\t: yes\nperiodic_IRQ\t: no\n"));
 assert(!sleep_rtc_alarm_enabled("alarm_IRQ\t: no\nperiodic_IRQ\t: yes\n"));
 assert(!sleep_rtc_alarm_enabled("periodic_IRQ\t: yes\n"));
}

static void test_wake_shutdown_policy(void){
 const u32 alarm_sec=100900u;
 /* The RTC fires at 15 minutes and returns control while ignition is off. */
 assert(streq(sleep_wake_shutdown_status(1,1,alarm_sec,alarm_sec),
              "Sleep timeout reached with ignition off. Powering off."));
 assert(streq(sleep_wake_shutdown_status(1,1,alarm_sec+4,alarm_sec),
              "Sleep timeout reached with ignition off. Powering off."));
 /* An early wake or unreadable RTC still powers off while parked. */
 assert(sleep_wake_shutdown_status(1,1,alarm_sec-1,alarm_sec));
 assert(sleep_wake_shutdown_status(1,0,0,alarm_sec));
 assert(sleep_wake_shutdown_status(-5,1,alarm_sec,alarm_sec));
 /* Ignition-on wake can continue even if it arrived at the deadline. */
 assert(!sleep_wake_shutdown_status(0,1,alarm_sec-1,alarm_sec));
 assert(!sleep_wake_shutdown_status(0,1,alarm_sec,alarm_sec));
 assert(!sleep_wake_shutdown_status(0,0,0,alarm_sec));
}

static void test_gps_reconnect(void){
 static const char first[]="$GPGGA,230459,5459.000,N,00123.000,W,1,07,1.2,48.0,M,0.0,M,,\r\n";
 static const char second[]="$GPGGA,230504,5458.000,N,00124.000,W,1,09,1.2,50.0,M,0.0,M,,\r\n";
 char time[16];
 theme_test_utc=1577836800L+23*3600+4*60+58;
 pref.hoff=1;
 gps.hour=-1;
 gps_time_text(time,sizeof(time));assert(streq(time,"00:04:58"));
 s_unlink(GPS_PATH);
 s_unlink(GPS_PATH ".new");
 assert(mkfifo(GPS_PATH,0600)==0);
 int old=open(GPS_PATH,O_RDWR|O_NONBLOCK);
 assert(old>=0&&write(old,first,sizeof(first)-1)==sizeof(first)-1);
 poll_gps(1000);
 assert(gps.fix&&gps.sats==7);
 gps_time_text(time,sizeof(time));assert(streq(time,"00:04:59"));

 /* The producer switches to a new FIFO while the old writer remains open. */
 assert(mkfifo(GPS_PATH ".new",0600)==0&&rename(GPS_PATH ".new",GPS_PATH)==0);
 int replacement=open(GPS_PATH,O_RDWR|O_NONBLOCK);
 assert(replacement>=0&&write(replacement,second,sizeof(second)-1)==sizeof(second)-1);
 poll_gps(5999);assert(gps.fix&&gps.sats==7);
 poll_gps(6000);assert(!gps.fix&&gpsfd<0);
 poll_gps(6250);assert(gps.fix&&gps.sats==9);
 close(old);
 close(replacement);
 poll_gps(6500);assert(gpsfd<0&&gps.fix); /* EOF retains the last fresh sample. */
 poll_gps(11250);assert(!gps.fix);
 gps_time_text(time,sizeof(time));assert(streq(time,"00:04:58"));
 gps_close_stream();
 s_unlink(GPS_PATH);
 theme_test_utc=-1;
 pref.hoff=0;
}

static void test_suspend_closes_atlas_maps(void){
 int created_root=mkdir(ATLAS_ROOT,0777)==0;
 assert(created_root||errno==EEXIST);
 atlas_nr=2;
 atlas_ready=1;
 int descriptors[2];
 for(int region=0;region<2;region++){
  struct AtlasRegion *entry=&atlas_regions[region];
  copystr(entry->path,sizeof(entry->path),region==0?"tstwake0":"tstwake1");
  entry->west=region*16384;
  entry->east=entry->west+16384;
  entry->south=0;
  entry->north=16384;
  char path[256];
  atlas_path(path,sizeof(path),(unsigned)region,"");
  assert(mkdir(path,0777)==0);
  atlas_path(path,sizeof(path),(unsigned)region,"map.cpm");
  FILE *file=fopen(path,"wb");
  assert(file);
  struct CpmHeader header={.magic={'C','P','M','5'},.ver=5,.maxlvl=6,.count=1,
                           .index_off=sizeof(header),.data_off=sizeof(header)+sizeof(struct CpmIndex)};
  struct CpmIndex index={.tx=region,.len=8};
  u8 data[8]={(u8)(region+1)};
  assert(fwrite(&header,sizeof(header),1,file)==1);
  assert(fwrite(&index,sizeof(index),1,file)==1);
  assert(fwrite(data,sizeof(data),1,file)==1 && fclose(file)==0);
  struct Tile *tile=get_tile(0,region,0);
  assert(tile && tile->data[0]==region+1);
  descriptors[region]=atlas_map_fd[region];
  assert(fcntl(descriptors[region],F_GETFD)>=0);
 }

 atlas_unload();
 for(int region=0;region<2;region++){
  assert(fcntl(descriptors[region],F_GETFD)==-1 && errno==EBADF);
  assert(atlas_map_fd[region]==-1 && atlas_map_id[region]==-1);
 }

 /* A wake reload must open the map again even when the tile was cached. */
 atlas_nr=2;
 atlas_ready=1;
 assert(get_tile(0,0,0) && atlas_map_fd[0]>=0 && atlas_map_id[0]==0);
 for(int region=0;region<2;region++){
  char path[256];
  atlas_path(path,sizeof(path),(unsigned)region,"map.cpm");
  assert(s_unlink(path)==0);
  atlas_path(path,sizeof(path),(unsigned)region,"");
  assert(rmdir(path)==0);
 }
 atlas_unload();
 if(created_root)assert(rmdir(ATLAS_ROOT)==0);
}

static void test_wake_restores_the_map_before_gps(void){
 mapok=1;
 mh.minlat=5000000; mh.maxlat=6000000;
 mh.minlon=-300000; mh.maxlon=-100000;
 lastfix_valid=1;
 lastfix_lat=5497548; lastfix_lon=-164050; lastfix_course=70;
 gps.fix=1; gps.mph10=380; gps.hour=13;
 gps_fix_ms=100; gps_gst_ms=100;
 track_q4_valid=track_was_moving=track_settling=1;
 visual_snap.dlat4=32;

 sleep_restore_parked_view();
 update_smooth_track(); /* The runtime updates the model before its first frame. */
 assert(!gps.fix && gps.mph10==0 && gps.hour==-1 && gps_fix_ms==0 && gps_gst_ms==0);
 assert(track_valid && view_lat()==lastfix_lat && view_lon()==lastfix_lon);
 assert(display_course_valid && map_course()==lastfix_course);
 assert(!track_q4_valid && !track_was_moving && !track_settling && visual_snap.dlat4==0);

 /* With no saved fix, use the installed map's midpoint and keep GPS invalid. */
 lastfix_valid=0;
 sleep_restore_parked_view();
 assert(track_valid && !gps.fix && view_lat()==5500000 && view_lon()==-200000);
 assert(!display_course_valid);

 mapok=0;
 sleep_restore_parked_view();
 assert(!track_valid && !gps.fix);
}

static void test_wake_clears_bt_and_holds_startup_gps(void){
 /* Fast wake must clear stale Bluetooth playback/media state immediately. */
 copystr(af.band,sizeof(af.band),"CD");
 btui.connected=1; btui.playing=1;
 copystr(btui.device_addr,sizeof(btui.device_addr),"AA:BB:CC:DD:EE:FF");
 copystr(btui.title,sizeof(btui.title),"Midnight City");
 dash_media_session=1;
 dash_stack.media=dash_stack.target=DASH_MEDIA_H;
 handset.state=CALL_ACTIVE;
 assert(dash_player_visible()==0); /* Hidden during active call */
 handset.state=CALL_IDLE;
 assert(dash_player_visible()==1);

 sleep_clear_bt_state();
 assert(!btui.connected && !btui.playing && !btui.title[0]);
 assert(!dash_media_session && !dash_media_peer[0] && !dash_stack.media && !dash_stack.target);
 assert(!dash_player_visible() && handset.state==CALL_OFF);

 /* Startup/wake GPS hold retains parked display fix without faking live gps.fix. */
 lastfix_valid=1; lastfix_lat=5497548; lastfix_lon=-164050; lastfix_course=70;
 sleep_restore_parked_view();
 hud_capture_clock=1; hud_capture_ms=50000u;
 gps_arm_startup_hold(50000u);
 assert(!gps.fix && gps_display_fix() && gps_panel_heading()==70);
 hud_capture_ms=50000u+GPS_STARTUP_HOLD_MS-1u;
 assert(gps_display_fix());
 hud_capture_ms=50000u+GPS_STARTUP_HOLD_MS;
 assert(!gps_display_fix() && gps_panel_heading()==-1);
 hud_capture_clock=0;
 gps_startup_active=0;
}

int main(void){
 char b[96], raw[1024];
 mkdir(CLIO_HOST_ROOT "clio843", 0777);
 test_suspend_closes_atlas_maps();
 test_wake_restores_the_map_before_gps();
 test_wake_clears_bt_and_holds_startup_gps();
 test_alarm_verification();
 test_wake_shutdown_policy();
 test_gps_reconnect();

 /* Model 29 samples the ignition via reset, then reads that sample. */
 hw_switch_off = 1;
 assert(sleep_hw_switch_state(3, test_hw_ioctl) == 1 && hw_calls == 2);
 hw_calls = 0;
 hw_switch_off = 0;
 assert(sleep_hw_switch_state(3, test_hw_ioctl) == 0 && hw_calls == 2);
 hw_calls = 0;
 hw_reset_error = -5;
 assert(sleep_hw_switch_state(3, test_hw_ioctl) == -5 && hw_calls == 1);
 hw_calls = 0;
 hw_reset_error = 0;
 hw_read_error = -5;
 assert(sleep_hw_switch_state(3, test_hw_ioctl) == -5 && hw_calls == 2);

 /* 1. Defaults: Fast wake is opt-in (Off), timeout defaults to 1d (1440m). */
 s_unlink(PREF_PATH);
 load_prefs();
 assert(pref.fast_wake == 0);
 assert(pref.sleep_timeout == 1440);
 assert(strcmp(setting_value(24, b), "Off") == 0);
 assert(strcmp(setting_value(25, b), "1d") == 0);

 /* Wake checkpoints only exist in Debug, and replace the previous record. */
 const char *card_binary = CLIO_HOST_ROOT "clio843/clio040";
 const char *status_path = CLIO_HOST_ROOT "clio843/wake.txt";
 assert(!pref.debug);
 FILE *stub = fopen(card_binary, "wb");
 assert(stub && fclose(stub) == 0);
 assert(sleep_record_status(CLIO_HOST_ROOT, "Preparing to suspend.", 0) == 0);
 assert(!path_exists(status_path));
 pref.debug=1;
 assert(sleep_record_status(CLIO_HOST_ROOT, "Preparing to suspend.", 0) == 0);
 assert(sleep_record_status(CLIO_HOST_ROOT, "Suspend failed.", -5) == 0);
 FILE *status = fopen(status_path, "rb");
 assert(status && fgets(b, sizeof(b), status) && fclose(status) == 0);
 assert(strcmp(b, "Suspend failed. (code -5)\n") == 0);
 assert(!path_exists(CLIO_HOST_ROOT "clio843/wake.tmp"));
 assert(s_unlink(card_binary) == 0 && s_unlink(status_path) == 0);
 pref.debug=0;

 /* 2. Clamping & overflow-safe prefs.ini parser (hard cap 7d = 10080m). */
 assert(sleep_timeout_clamp(-100) == 15);
 assert(sleep_timeout_clamp(0) == 15);
 assert(sleep_timeout_clamp(14) == 15);
 assert(sleep_timeout_clamp(15) == 15);
 assert(sleep_timeout_clamp(1440) == 1440);
 assert(sleep_timeout_clamp(10080) == 10080);
 assert(sleep_timeout_clamp(10081) == 10080);
 assert(sleep_timeout_clamp(999999) == 10080);

 int rw = 0;
 assert(sleep_timeout_parse("1440", &rw) == 1440 && rw == 0);
 assert(sleep_timeout_parse("90", &rw) == 90 && rw == 0);
 assert(sleep_timeout_parse("10080", &rw) == 10080 && rw == 0);
 assert(sleep_timeout_parse("10081", &rw) == 10080 && rw == 1);
 assert(sleep_timeout_parse("99999999999999999999", &rw) == 10080 && rw == 1);
 assert(sleep_timeout_parse("14d", &rw) == 10080 && rw == 1);
 assert(sleep_timeout_parse("200h", &rw) == 10080 && rw == 1);
 assert(sleep_timeout_parse("30m", &rw) == 30 && rw == 1);
 assert(sleep_timeout_parse("0", &rw) == 15 && rw == 1);
 assert(sleep_timeout_parse("-50", &rw) == 15 && rw == 1);
 assert(sleep_timeout_parse("bogus", &rw) == 1440 && rw == 1);

 /* 3. Manual prefs.ini edits exceeding 7d are immediately reduced back to 7d on disk. */
 write_prefs_raw("version=10\nfastwake=1\nsleeptimeout=20160\n");
 load_prefs();
 assert(pref.fast_wake == 1);
 assert(pref.sleep_timeout == 10080);
 read_prefs_raw(raw, sizeof(raw));
 assert(strstr(raw, "sleeptimeout=10080\n") != NULL);
 assert(strstr(raw, "fastwake=1\n") != NULL);

 /* Huge overflow string in prefs.ini also reduces back to 10080 on disk. */
 write_prefs_raw("version=10\nfastwake=1\nsleeptimeout=9999999999999\n");
 load_prefs();
 assert(pref.sleep_timeout == 10080);
 read_prefs_raw(raw, sizeof(raw));
 assert(strstr(raw, "sleeptimeout=10080\n") != NULL);

 /* Suffix > 7d (e.g. 14d) also clamps and normalizes to 10080 on disk. */
 write_prefs_raw("version=10\nfastwake=1\nsleeptimeout=14d\n");
 load_prefs();
 assert(pref.sleep_timeout == 10080);
 read_prefs_raw(raw, sizeof(raw));
 assert(strstr(raw, "sleeptimeout=10080\n") != NULL);

 /* Sub-minimum manual edit clamps to 15m and corrects on disk. */
 write_prefs_raw("version=10\nfastwake=1\nsleeptimeout=0\n");
 load_prefs();
 assert(pref.sleep_timeout == 15);
 read_prefs_raw(raw, sizeof(raw));
 assert(strstr(raw, "sleeptimeout=15\n") != NULL);

 /* Valid custom manual value (90m = 1h 30m) is preserved cleanly. */
 write_prefs_raw("version=10\nfastwake=1\nsleeptimeout=90\n");
 load_prefs();
 assert(pref.sleep_timeout == 90);
 assert(strcmp(setting_value(25, b), "1h 30m") == 0);
 assert(strcmp(sleep_timeout_format(2160, b, sizeof(b)), "1d 12h") == 0);
 assert(strcmp(sleep_timeout_format(15, b, sizeof(b)), "15m") == 0);
 assert(strcmp(sleep_timeout_format(10080, b, sizeof(b)), "7d") == 0);

 /* 4. Manual fine stepping via LEFT/RIGHT and ENTER quick-jump in System Settings. */
 pref.fast_wake = 0;
 pref.sleep_timeout = 1440;
 settings_key(24,K_RIGHT);
 assert(pref.fast_wake == 1);
 assert(strcmp(setting_value(24, b), "On") == 0);
 settings_key(24,K_LEFT);
 assert(pref.fast_wake == 0);

 settings_key(25,K_RIGHT); assert(pref.sleep_timeout == 2880); /* 2d */
 settings_key(25,K_RIGHT); assert(pref.sleep_timeout == 4320); /* 3d */
 for(int i = 0; i < 10; i++) settings_key(25,K_RIGHT);
 assert(pref.sleep_timeout == 10080); /* Hard stop at 7d */
 settings_key(25,K_LEFT); assert(pref.sleep_timeout == 8640);  /* 6d */
 pref.sleep_timeout = 1440;
 settings_key(25,K_LEFT); assert(pref.sleep_timeout == 1380);  /* 23h */
 pref.sleep_timeout = 60;
 settings_key(25,K_LEFT); assert(pref.sleep_timeout == 45);    /* 45m */
 settings_key(25,K_LEFT); assert(pref.sleep_timeout == 30);    /* 30m */
 settings_key(25,K_LEFT); assert(pref.sleep_timeout == 15);    /* 15m */
 settings_key(25,K_LEFT); assert(pref.sleep_timeout == 15);    /* Hard stop at 15m */
 /* Arbitrary manual value steps cleanly to grid boundaries. */
 assert(sleep_timeout_step(90, 1) == 120);
 assert(sleep_timeout_step(90, -1) == 60);
 assert(sleep_timeout_step(2160, 1) == 2880);
 assert(sleep_timeout_step(2160, -1) == 1440);
 /* ENTER cycles quick presets 15m -> 1h -> 6h -> 12h -> 1d -> 3d -> 7d -> 15m. */
 pref.sleep_timeout = 15;
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 60);
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 360);
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 720);
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 1440);
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 4320);
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 10080);
 settings_key(25,K_ENTER); assert(pref.sleep_timeout == 15);

 /* 5. RTC calendar arithmetic across leap years, month ends, and year rollover. */
 struct clio_rtc_time t0 = {30, 50, 23, 28, 1, 126, 0, 0, 0}; /* 2026-02-28 23:50:30 (non-leap) */
 struct clio_rtc_time t1;
 assert(sleep_rtc_add_minutes(&t0, 15, &t1));
 assert(t1.tm_year == 126 && t1.tm_mon == 2 && t1.tm_mday == 1 && t1.tm_hour == 0 && t1.tm_min == 5 && t1.tm_sec == 30);

 struct clio_rtc_time leap0 = {0, 0, 12, 28, 1, 124, 0, 0, 0}; /* 2024-02-28 12:00:00 (leap) */
 assert(sleep_rtc_add_minutes(&leap0, 1440, &t1));
 assert(t1.tm_year == 124 && t1.tm_mon == 1 && t1.tm_mday == 29 && t1.tm_hour == 12 && t1.tm_min == 0);
 assert(sleep_rtc_add_minutes(&leap0, 2880, &t1));
 assert(t1.tm_year == 124 && t1.tm_mon == 2 && t1.tm_mday == 1 && t1.tm_hour == 12 && t1.tm_min == 0);

 /* Dec 28 + 7d -> Jan 4 next year, and over-7d input is still hard-capped to 7d. */
 struct clio_rtc_time dec = {15, 30, 18, 28, 11, 126, 0, 0, 0}; /* 2026-12-28 18:30:15 */
 assert(sleep_rtc_add_minutes(&dec, 50000, &t1));
 assert(t1.tm_year == 127 && t1.tm_mon == 0 && t1.tm_mday == 4 && t1.tm_hour == 18 && t1.tm_min == 30 && t1.tm_sec == 15);
 u32 e0 = 0, e1 = 0;
 assert(sleep_rtc_to_epoch(&dec, &e0) && sleep_rtc_to_epoch(&t1, &e1));
 assert(e1 - e0 == 7u * 86400u);

 /* Elapsed time and the RTC are deliberately absent from trip restore.
  * Verify a cold reload, no-fix wait and the resident Fast Wake path. */
 memzero(&trip,sizeof(trip));trip.active=1;trip.count=3;trip.active_idx=1;
 trip.target[1].lat=5320000;trip.target[2].lat=5330000;
 trip_leg_choices[1].path=17;save_trip();
 memzero(&trip,sizeof(trip));load_trip();gps.fix=0;route_status=R_IDLE;
 trip_resume_driving();
 assert(!modal&&trip.active&&trip.active_idx==1&&trip_need_route&&trip_leg_choices[1].path==17);
 trip_service();assert(trip_need_route&&trip.active_idx==1);
 trip_need_route=0;route_status=R_READY;trip_resume_driving();
 assert(!modal&&route_status==R_READY&&trip.active_idx==1&&!trip_need_route);
 trip.paused=1;save_trip();load_trip();trip_resume_driving();
 assert(!modal&&trip.active_idx==2&&!trip.paused&&trip_need_route);
 trip.paused=1;trip_resume_driving();
 assert(!trip.active&&!trip_need_route);
 load_trip();trip_resume_driving();assert(!trip.active&&!modal&&!trip_need_route);

 /* 7. System Settings group layout, Trip Summary Suspend label & persistence round-trip. */
 assert(settings_groups[4].count == 7);
 assert(settings_row(P_SET_SYSTEM, 5) == DATE_OFFSET_ROW);
 assert(settings_row(P_SET_SYSTEM, 2) == 24);
 assert(settings_row(P_SET_SYSTEM, 3) == 25);
 pref.language = 0;
 pref.fast_wake = 0;
 assert(strcmp(ts_shutdown_action_label(), "Shut down") == 0);
 pref.fast_wake = 1;
 assert(strcmp(ts_shutdown_action_label(), "Suspend") == 0);
 pref.language = 1;
 assert(strcmp(ts_shutdown_action_label(), "Mettre en veille") == 0);
 pref.language = 0;
 pref.sleep_timeout = 4320;
 save_prefs();
 pref.fast_wake = 0;
 pref.sleep_timeout = 15;
 load_prefs();
 assert(pref.fast_wake == 1 && pref.sleep_timeout == 4320);
 assert(strcmp(ts_shutdown_action_label(), "Suspend") == 0);

 puts("Power sleep: opt-in settings, 7d cap, RTC rollover, parked wake shutdown and route resume passed.");
 return 0;
}
