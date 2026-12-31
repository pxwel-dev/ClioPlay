/* Opt-in hardware Suspend-to-RAM (S3C2443 SLEEP / SDRAM self-refresh) with a
 * user-configurable RTC suicide alarm (capped at 7 days, matching Carminat
 * TomTom stock Navcore 8.843 / PNDNavigator).
 *
 * Pure timeout/RTC/wake-policy helpers compile identically on host tests and
 * freestanding ARM OABI. Hardware suspend only activates when pref.fast_wake is
 * enabled, binaries were staged into RAM by ttn (/tmp/clramrun), SD unmount
 * succeeds cleanly, and the kernel RTC suicide alarm arms without error. */

#ifndef POWER_SLEEP_CORE_H
#define POWER_SLEEP_CORE_H

enum {
 SLEEP_TIMEOUT_MIN_M = 15,
 SLEEP_TIMEOUT_DEFAULT_M = 1440,
 SLEEP_TIMEOUT_MAX_M = 10080 /* 7 days hard cap (7 * 24 * 60) */
};

/* Kernel ABI verified against Carminat TomTom Navcore 8.843 (Linux 2.6.13). */
struct clio_rtc_time {
 int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};
struct clio_rtc_wkalrm {
 u8 enabled, pending, pad0, pad1;
 struct clio_rtc_time time;
};
_Static_assert(sizeof(struct clio_rtc_time) == 36, "rtc_time ABI size");
_Static_assert(sizeof(struct clio_rtc_wkalrm) == 40, "rtc_wkalrm ABI size");

#define CLIO_RTC_PATH "/dev/rtc"
#define CLIO_RTC_PROC_PATH "/proc/driver/rtc"
#define CLIO_HWSTATUS_PATH "/dev/hwstatus"
#define CLIO_POWERHOLD_PATH "/proc/barcelona/powerhold"
#define CLIO_POWER_STATE_PATH "/sys/power/state"
#define CLIO_RAMRUN_PATH "/tmp/clramrun"
#define CLIO_SDROOT_PATH "/tmp/clsdroot"
#define CLIO_SLEEP_HELPER_PATH "/tmp/clioplay-bin/cliosleep.sh"

#define CLIO_RTC_RD_TIME 0x80247009u
#define CLIO_RTC_WKALM_SET 0x4028700fu
#define CLIO_RTC_WKALM_RD 0x80287010u
#define CLIO_IOR_HWSTATUS 0x80085500u
#define CLIO_IOW_RESET_ONOFF 0x8004550cu
#define CLIO_IOW_RTCALARM_SUICIDE 0x40045515u

static int sleep_timeout_clamp(int mins){
 if(mins < SLEEP_TIMEOUT_MIN_M) return SLEEP_TIMEOUT_MIN_M;
 if(mins > SLEEP_TIMEOUT_MAX_M) return SLEEP_TIMEOUT_MAX_M;
 return mins;
}

/* Overflow-safe parser for prefs.ini sleeptimeout=. Accepts plain minutes or
 * hand-edited d/h/m suffixes (e.g. 14d, 200h, 999999999999) and always clamps
 * strictly into [15, 10080] (max 7d), setting *needs_rewrite = 1 whenever the
 * on-disk value was out of bounds or non-canonical so prefs.ini is corrected. */
static int sleep_timeout_parse(const char *s, int *needs_rewrite){
 if(needs_rewrite) *needs_rewrite = 0;
 if(!s) { if(needs_rewrite) *needs_rewrite = 1; return SLEEP_TIMEOUT_DEFAULT_M; }
 while(*s == ' ' || *s == '\t') s++;
 if(!*s) { if(needs_rewrite) *needs_rewrite = 1; return SLEEP_TIMEOUT_DEFAULT_M; }
 if(*s == '-'){
  if(needs_rewrite) *needs_rewrite = 1;
  return SLEEP_TIMEOUT_MIN_M;
 }
 if(*s == '+'){
  s++;
  if(needs_rewrite) *needs_rewrite = 1;
 }
 if(*s < '0' || *s > '9'){
  if(needs_rewrite) *needs_rewrite = 1;
  return SLEEP_TIMEOUT_DEFAULT_M;
 }
 const u32 cap = (u32)SLEEP_TIMEOUT_MAX_M + 1u;
 u32 v = 0;
 int overflowed = 0;
 while(*s >= '0' && *s <= '9'){
  u32 d = (u32)(*s - '0');
  if(v > (cap - d) / 10u){ v = cap; overflowed = 1; }
  else v = v * 10u + d;
  s++;
 }
 u32 mult = 1u;
 int had_suffix = 0;
 if(*s == 'd' || *s == 'D'){ mult = 1440u; had_suffix = 1; s++; }
 else if(*s == 'h' || *s == 'H'){ mult = 60u; had_suffix = 1; s++; }
 else if(*s == 'm' || *s == 'M'){ mult = 1u; had_suffix = 1; s++; }
 while(*s == ' ' || *s == '\t') s++;
 if(*s != 0){
  if(needs_rewrite) *needs_rewrite = 1;
  return SLEEP_TIMEOUT_DEFAULT_M;
 }
 if(!overflowed && mult > 1u){
  if(v > cap / mult){ v = cap; overflowed = 1; }
  else v *= mult;
 }
 int clamped = overflowed ? SLEEP_TIMEOUT_MAX_M : sleep_timeout_clamp((int)v);
 if(overflowed || had_suffix || (u32)clamped != v){
  if(needs_rewrite) *needs_rewrite = 1;
 }
 return clamped;
}

/* Manual fine stepping for LEFT/RIGHT: 15m under 1h, 1h under 1d, 1d up to 7d.
 * Clamps cleanly at 15m and 7d without silently wrapping. */
static int sleep_timeout_step(int cur, int dir){
 cur = sleep_timeout_clamp(cur);
 if(dir > 0){
  if(cur < 60) cur = ((cur / 15) + 1) * 15;
  else if(cur < 1440) cur = ((cur / 60) + 1) * 60;
  else if(cur < SLEEP_TIMEOUT_MAX_M) cur = ((cur / 1440) + 1) * 1440;
  return sleep_timeout_clamp(cur);
 }
 if(dir < 0){
  if(cur > 1440) cur = ((cur - 1) / 1440) * 1440;
  else if(cur > 60) cur = ((cur - 1) / 60) * 60;
  else if(cur > SLEEP_TIMEOUT_MIN_M) cur = ((cur - 1) / 15) * 15;
  return sleep_timeout_clamp(cur);
 }
 return cur;
}

/* Quick-jump cycle for ENTER on the Sleep timeout row. */
static int sleep_timeout_cycle_preset(int cur){
 static const int presets[] = {15, 60, 360, 720, 1440, 4320, 10080};
 cur = sleep_timeout_clamp(cur);
 for(unsigned i = 0; i < sizeof(presets) / sizeof(presets[0]); i++){
  if(presets[i] > cur) return presets[i];
 }
 return presets[0];
}

static const char* sleep_timeout_format(int mins, char *b, unsigned cap){
 mins = sleep_timeout_clamp(mins);
 int d = mins / 1440;
 int rem = mins % 1440;
 int h = rem / 60;
 int m = rem % 60;
 b[0] = 0;
 if(d > 0){
  append_int(b, cap, d); appendstr(b, cap, "d");
  if(h > 0){ appendstr(b, cap, " "); append_int(b, cap, h); appendstr(b, cap, "h"); }
  if(m > 0){ appendstr(b, cap, " "); append_int(b, cap, m); appendstr(b, cap, "m"); }
 }else if(h > 0){
  append_int(b, cap, h); appendstr(b, cap, "h");
  if(m > 0){ appendstr(b, cap, " "); append_int(b, cap, m); appendstr(b, cap, "m"); }
 }else{
  append_int(b, cap, m); appendstr(b, cap, "m");
 }
 return b;
}

static int sleep_leap_year(int y){
 return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

static int sleep_rtc_days_in_month(int full_year, int mon0){
 static const u8 md[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
 if(mon0 < 0 || mon0 > 11) return 31;
 if(mon0 == 1 && sleep_leap_year(full_year)) return 29;
 return (int)md[mon0];
}

static int sleep_rtc_valid(const struct clio_rtc_time *t){
 if(!t) return 0;
 if(t->tm_year < 70 || t->tm_year > 205) return 0;
 if(t->tm_mon < 0 || t->tm_mon > 11) return 0;
 int dim = sleep_rtc_days_in_month(1900 + t->tm_year, t->tm_mon);
 if(t->tm_mday < 1 || t->tm_mday > dim) return 0;
 if(t->tm_hour < 0 || t->tm_hour > 23) return 0;
 if(t->tm_min < 0 || t->tm_min > 59) return 0;
 if(t->tm_sec < 0 || t->tm_sec > 60) return 0;
 return 1;
}

/* Compute an alarm timestamp now + clamped(add_minutes) with exact calendar
 * rollover across leap years, month ends, and year boundaries. */
static int sleep_rtc_add_minutes(const struct clio_rtc_time *now, int add_minutes, struct clio_rtc_time *out){
 if(!sleep_rtc_valid(now) || !out) return 0;
 add_minutes = sleep_timeout_clamp(add_minutes);
 *out = *now;
 if(out->tm_sec > 59) out->tm_sec = 59;
 int total_min = out->tm_min + add_minutes;
 int add_hours = total_min / 60;
 out->tm_min = total_min % 60;
 int total_hours = out->tm_hour + add_hours;
 int add_days = total_hours / 24;
 out->tm_hour = total_hours % 24;
 while(add_days > 0){
  int dim = sleep_rtc_days_in_month(1900 + out->tm_year, out->tm_mon);
  int rem_month = dim - out->tm_mday;
  if(add_days <= rem_month){
   out->tm_mday += add_days;
   add_days = 0;
  }else{
   add_days -= (rem_month + 1);
   out->tm_mday = 1;
   out->tm_mon++;
   if(out->tm_mon >= 12){
    out->tm_mon = 0;
    out->tm_year++;
   }
  }
 }
 out->tm_wday = 0;
 out->tm_yday = 0;
 out->tm_isdst = 0;
 return 1;
}

/* Pure 32-bit epoch seconds since 1970-01-01 (valid 1970..2105, no 64-bit div). */
static int sleep_rtc_to_epoch(const struct clio_rtc_time *t, u32 *out_sec){
 if(!sleep_rtc_valid(t) || !out_sec) return 0;
 int full_year = 1900 + t->tm_year;
 u32 days = 0;
 for(int y = 1970; y < full_year; y++) days += sleep_leap_year(y) ? 366u : 365u;
 for(int m = 0; m < t->tm_mon; m++) days += (u32)sleep_rtc_days_in_month(full_year, m);
 days += (u32)(t->tm_mday - 1);
 u32 sec = (u32)(t->tm_sec > 59 ? 59 : t->tm_sec);
 *out_sec = days * 86400u + (u32)t->tm_hour * 3600u + (u32)t->tm_min * 60u + sec;
 return 1;
}

/* Reset samples the physical switch on model 29. A /proc/barcelona/onoff
 * acknowledgement between reset and read would erase that sample. */
static inline int sleep_hw_switch_state(int hwfd, long (*driver_ioctl)(int, u32, long)){
 u16 hw[4] = {0, 0, 0, 0};
 long result = driver_ioctl(hwfd, CLIO_IOW_RESET_ONOFF, 0);
 if(result < 0) return (int)result;
 result = driver_ioctl(hwfd, CLIO_IOR_HWSTATUS, (long)hw);
 if(result < 0) return (int)result;
 return (hw[1] & 1u) != 0;
}

/* The RTC alarm can resume the kernel even if firmware leaves the power rail
 * on. Only a fresh ignition-on sample allows navigation to resume. */
static const char *sleep_wake_shutdown_status(int switch_state,int rtc_ok,u32 wake_sec,u32 alarm_sec){
 if(switch_state<0)return "Could not read the ignition state after waking.";
 if(switch_state==0)return 0;
 if(rtc_ok&&wake_sec>=alarm_sec)return "Sleep timeout reached with ignition off. Powering off.";
 return "Woke with ignition off. Powering off.";
}

#endif /* POWER_SLEEP_CORE_H */

#if defined(POWER_SLEEP_RUNTIME)
/* Save a Debug checkpoint independently of the per-boot log. Write it while
 * the original card is mounted, with no open SD descriptor during sleep. */
static int sleep_write_status(const char *sd_root, const char *status, int result){
 if(!pref.debug)return 0;
 char binary[160] = {0}, path[160] = {0}, temp[160] = {0}, line[128] = {0};
 appendstr(binary, sizeof(binary), sd_root);
 appendstr(binary, sizeof(binary), "/clio843/clio040");
 if(!path_exists(binary)) return -2; /* ENOENT */
 appendstr(path, sizeof(path), sd_root);
 /* The head unit rejected the longer name with ENAMETOOLONG. Both paths
  * use a single 8.3 filename component, including the atomic staging file. */
 appendstr(path, sizeof(path), "/clio843/wake.txt");
 appendstr(temp, sizeof(temp), sd_root);
 appendstr(temp, sizeof(temp), "/clio843/wake.tmp");
 appendstr(line, sizeof(line), status);
 if(result){
  appendstr(line, sizeof(line), " (code ");
  append_int(line, sizeof(line), result);
  appendstr(line, sizeof(line), ")");
 }
 appendstr(line, sizeof(line), "\n");
 unsigned bytes = slen(line);
 long fd = s_open(temp, O_WRONLY_|O_CREAT_|O_TRUNC_, 0666);
 if(fd < 0) return (int)fd;
 long written = s_write((int)fd, line, bytes);
 long closed = s_close((int)fd);
 long rc = written < 0 ? written : closed;
 if(rc == 0){
  rc = written == (long)bytes ? s_rename(temp, path) : -5; /* EIO on a short write */
 }
 if(rc != 0) s_unlink(temp);
 return (int)rc;
}
static int sleep_record_status(const char *sd_root, const char *status, int result){
 if(!pref.debug)return 0;
 int rc=sleep_write_status(sd_root,status,result);
 if(rc==0)s_sync();
 return rc;
}

static void sleep_clear_bt_state(void){
 /* Suspend tears down Bluetooth and restarts clioa2dp on wake. Clear all
  * pre-sleep media, peer, call, and toast state before the first wake frame
  * so no stale Now Playing widget flashes before services reconnect. */
 memzero(&btui, sizeof(btui));
 for(int i = 0; i < nbtdev; i++) btdev[i].connected = 0;
 dash_media_session = 0;
 dash_media_peer[0] = 0;
 bt_link_stream = 0;
 bt_playback_request = -1;
 bt_playback_requested_at = 0;
 bt_hud_link = 0;
 bt_hud_reported = 0;
 bt_hud_peer[0] = 0;
 bt_hud_link_at = 0;
 hud_connection.kind = HUD_NONE;
 hud_bt_feedback.kind = HUD_NONE;
 hud_source.kind = HUD_NONE;
 hud_audio.kind = HUD_NONE;
 dash_transport.kind = HUD_NONE;
 bt_transport_press.kind = HUD_NONE;
 memzero(&hud_playback, sizeof(hud_playback));
 memzero(&dash_track, sizeof(dash_track));
 dash_stack.media = dash_stack.from_media = dash_stack.target = dash_stack.active = 0;
 dash_stack.ms = 0;
 dash_underlay.ready = 0;
 memzero(&handset, sizeof(handset));
 call_show = call_auto = call_hidden = call_actions = 0;
 dash_call_minimized = 0;
 {
  u32 serial = dash_corner.serial + 1;
  memzero(&dash_corner, sizeof(dash_corner));
  dash_corner.serial = serial;
 }
}

static void sleep_restore_parked_view(void){
 /* Render from the saved position as on cold boot. Only a new GPS fix can
  * restore the live marker, speed and position-dependent guidance. */
 memzero(&gps, sizeof(gps));
 gps.hour = -1;
 gps_fix_ms = gps_gst_ms = 0;
 gps_received=0;
 track_valid = 0;
 track_course = -1;
 display_course = -1;
 display_course_valid = 0;
 seed_boot_map_view();
 visual_snap_reset();
}

static int sleep_rtc_alarm_enabled(const char *status){
 const char *line=status;
 while(*line){
  if(starts(line,"alarm_IRQ")){
   const char *value=line+9;
   while(*value==' '||*value=='\t')value++;
   if(*value++!=':')return 0;
   while(*value==' '||*value=='\t')value++;
   return starts(value,"yes")&&(value[3]=='\n'||value[3]==0);
  }
  while(*line&&*line!='\n')line++;
  if(*line)line++;
 }
 return 0;
}

static int sleep_rtc_program_alarm(int rfd,int minutes,u32 *sleep_sec,u32 *alarm_sec,
                                   long (*driver_ioctl)(int,u32,long)){
 struct clio_rtc_time now={0};
 struct clio_rtc_wkalrm alarm={0},readback={0};
 u32 readback_sec=0;
 if(driver_ioctl(rfd,CLIO_RTC_RD_TIME,(long)&now)<0||now.tm_year<100||now.tm_year>199||
    !sleep_rtc_to_epoch(&now,sleep_sec)||!sleep_rtc_add_minutes(&now,minutes,&alarm.time)||
    alarm.time.tm_year>199||!sleep_rtc_to_epoch(&alarm.time,alarm_sec))return 0;
 alarm.enabled=1;
 if(driver_ioctl(rfd,CLIO_RTC_WKALM_SET,(long)&alarm)<0)return 0;
 /* Navcore's WKALM_RD reports the calendar fields, but leaves enabled and
  * pending unset. Check the actual hardware enable bit in proc separately. */
 return driver_ioctl(rfd,CLIO_RTC_WKALM_RD,(long)&readback)>=0&&
        sleep_rtc_to_epoch(&readback.time,&readback_sec)&&readback_sec==*alarm_sec;
}

#ifndef HOST_TEST
#include "sleep_install.h"
static int sleep_helper_ready;
static int sleep_read_sd_root(char *out, unsigned cap){
 if(!out || cap < 2) return 0;
 out[0] = 0;
 long fd = s_open(CLIO_SDROOT_PATH, O_RDONLY_, 0);
 if(fd < 0) return 0;
 long n = s_read((int)fd, out, cap - 1);
 s_close((int)fd);
 if(n <= 0){ out[0] = 0; return 0; }
 while(n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r')) n--;
 out[n] = 0;
 return out[0] == '/';
}

static long sleep_spawn_cmd(const char *arg, int wdfd){
 long pid = s_fork();
 if(pid == 0){
  const char *argv[4] = {"/bin/sh", CLIO_SLEEP_HELPER_PATH, arg, 0};
  const char *envp[2] = {"PATH=/bin:/sbin:/usr/bin:/usr/sbin", 0};
  if(wdfd>=0)s_close(wdfd);
  if(csw.fd>=0)s_close(csw.fd);
  for(int i=0;i<9;i++)if(vehicle.listen[i]>=0)s_close(vehicle.listen[i]);
  s_execve("/bin/sh", argv, envp);
  s_exit(127);
 }
 return pid;
}

static int sleep_child_result(int status){
 return (status&0x7f)==0?(status>>8)&0xff:-1;
}

static int sleep_wait_cmd(int pid,int wdfd){
 for(int i = 0; i < 300; i++){
  if(wdfd >= 0 && (i % 10) == 0) s_write(wdfd, "W", 1);
  int status = 0;
  long r = s_wait4((int)pid, &status, 1 /* WNOHANG */);
  if(r == pid)return sleep_child_result(status);
  if(r < 0 && r != -4) return (int)r;
  s_nanosleep(0, 50000000L);
 }
 return -110; /* ETIMEDOUT */
}

static int sleep_run_cmd(const char *arg,int wdfd){
 long pid=sleep_spawn_cmd(arg,wdfd);
 return pid<0?(int)pid:sleep_wait_cmd((int)pid,wdfd);
}

static int sleep_resume_pid;
static void sleep_poll_resume_services(void){
 if(!sleep_resume_pid)return;
 int status=0;
 long result=s_wait4(sleep_resume_pid,&status,1);
 if(result==0||result==-4)return;
 sleep_resume_pid=0;
 startup_timing_mark(result>0&&sleep_child_result(status)==0?
                     "SERVICES_RESTORED":"SERVICES_FAILED",s_now_ms());
}

/* A second power-off can arrive while AUX or the stock resume script is
 * still running. Do not unmount beneath either helper. */
static int sleep_finish_resume_services(int wdfd){
 if(!sleep_resume_pid)return 0;
 int result=sleep_wait_cmd(sleep_resume_pid,wdfd);
 sleep_resume_pid=0;
 return result;
}

static void sleep_disarm_rtc_suicide(int hwfd,int rfd){
 struct clio_rtc_wkalrm disabled={0};
 (void)s_ioctl(hwfd,CLIO_IOW_RTCALARM_SUICIDE,0);
 (void)s_ioctl(rfd,CLIO_RTC_WKALM_SET,(long)&disabled);
 s_close(rfd);
}

static int sleep_arm_rtc_suicide(int hwfd,int minutes,u32 *sleep_sec,u32 *alarm_sec){
 int rfd=(int)s_open(CLIO_RTC_PATH,O_RDWR_,0);
 if(rfd<0)return -1;
 char status[512];
 long pfd=s_open(CLIO_RTC_PROC_PATH,O_RDONLY_,0);
 if(pfd<0){s_close(rfd);return -1;}
 int alarm_ok=sleep_rtc_program_alarm(rfd,minutes,sleep_sec,alarm_sec,s_ioctl);
 long n=s_read((int)pfd,status,sizeof(status)-1);
 s_close((int)pfd);
 if(n>=0)status[n]=0;
 if(!alarm_ok||n<=0||!sleep_rtc_alarm_enabled(status)||
    s_ioctl(hwfd,CLIO_IOW_RTCALARM_SUICIDE,1)<0){
  sleep_disarm_rtc_suicide(hwfd,rfd);
  return -1;
 }
 /* The RTC driver's release callback frees the alarm IRQ. Keep its owner
  * open until either ignition resumes the unit or suspend is abandoned. */
 return rfd;
}

static int sleep_shutdown_after_unmount(const char *sd_root, int wdfd, const char *status, int result){
 /* A missing or changed card keeps the last status recorded before unmount. */
 if(sleep_run_cmd("remount", wdfd) == 0) sleep_record_status(sd_root, status, result);
 return 0;
}

static void sleep_close_sd_resources(void){
 mob_stop_recording();
 atlas_cancel();
 if(route_status == R_CALC) route_status = R_IDLE;
 lg_close();
 route_geom_unmap();
 qadj_unmap();
 if(qadjfd >= 0){ s_close(qadjfd); qadjfd = -1; }
 qadjok = 0; qadjmode = 0;
 if(routefd >= 0){ s_close(routefd); routefd = -1; }
 routeok = 0;
 if(mapfd >= 0){ s_close(mapfd); mapfd = -1; }
 mapok = 0;
 if(clockfd >= 0){ s_close(clockfd); clockfd = -1; }
 if(regionfd >= 0){ s_close(regionfd); regionfd = -1; }
 if(camerafd >= 0){ s_close(camerafd); camerafd = -1; }
 atlas_unload();
#if CLIO_UNICODE
 cliou_unload();
#endif
}

/* Returns 1 if the unit suspended and cleanly resumed in-process, or 0 if we
 * must fall through to normal shutdown/reboot. */
static int sleep_enter_and_resume(int wdfd){
 char sd_root[128];
 if(!pref.fast_wake) return 0;
 s_unlink("./clio843/wkstep.txt");
 s_unlink("./clio843/wake.log");
 debug_log(STATE_LOG, "FAST WAKE SUSPEND BEGIN");
 /* The current directory is still the live card. Record the attempt before
  * waiting on services or touching the display and map resources. */
 int status_rc = sleep_record_status(".", "Preparing to suspend. No SD unmount was recorded.", 0);
 if(status_rc < 0){
  char message[80] = {0};
  appendstr(message, sizeof(message), "FAST WAKE STATUS WRITE FAILED code=");
  append_int(message, sizeof(message), status_rc);
  debug_log(STATE_LOG, message);
 }
 if(!sleep_helper_ready || !path_exists(CLIO_RAMRUN_PATH) || !path_exists(CLIO_SLEEP_HELPER_PATH)){
  sleep_record_status(".", "Fast wake unavailable. RAM runtime or sleep helper is missing.", 0);
  return 0;
 }
 if(!sleep_read_sd_root(sd_root, sizeof(sd_root))){
  sleep_record_status(".", "Fast wake unavailable. The SD card mount point is unknown.", 0);
  return 0;
 }

 bt_write_small(SHUTDOWN_PATH, "1\n");
 bt_write_small(BT_ACTIVE_PATH, "0\n");
 if(sleep_finish_resume_services(wdfd)!=0){
  sleep_record_status(".", "Previous wake services did not finish before shutdown.", 0);
  return 0;
 }
 shutdown_wait_boot_locks(wdfd);
 if(path_exists(AUX_INIT_LOCK_PATH)){
  sleep_record_status(".","Cold boot audio setup was still running at power-off.",0);
  return 0;
 }
 if(wdfd >= 0) s_write(wdfd, "W", 1);
 debug_log(STATE_LOG, "FAST WAKE BOOT LOCK WAIT FINISHED");

 live_info_clear_stale();
 if(prefs_dirty) save_prefs();
 save_trip();
 ts_save();
 debug_log(STATE_LOG, "FAST WAKE TRIP STATE SAVED");

 /* Prepare and write the wake frame with the backlight dark. A display
  * controller that retains its scanout can reveal it as soon as it wakes. */
 write_int_file(BL_VAL, 0);
 if(!frame_fb_restore_first_page()){
  sleep_record_status(".", "Could not reset the framebuffer before suspend.", 0);
  return 0;
 }
 if(frame_fb_fd >= 0){
  s_close(frame_fb_fd);
  frame_fb_fd = -1;
 }
 frame_fb_pan_support=0;
 boot_fade_prepare_wake(theme_resolved);
 if(!boot_fade_show_splash()){
  fill(0, 0, W, H, 0);
  fb_flush();
 }
 debug_log(STATE_LOG, "FAST WAKE DISPLAY BLANKED");

 /* Close non-SD devices that reset across suspend; keep vehicle listeners &
  * CSW FIFO in tmpfs so restarted vehicledaemon reconnects immediately. */
 gps_close_stream();
 if(audiofd >= 0){ s_close(audiofd); audiofd = -1; audioused = 0; }
 for(int i = 0; i < INPUT_MAX; i++) if(infd[i] >= 0){ s_close(infd[i]); infd[i] = -1; }
 input_lock = -1;
 for(int i = 0; i < 16; i++) if(vehicle.client[i] >= 0){ s_close(vehicle.client[i]); vehicle.client[i] = -1; }
 vehicle_disconnect();

 /* Release every SD card mapping, fd, and working directory before unmount. */
 int saved_atlas_region = atlas_route_region;
 sleep_close_sd_resources();
 debug_log(STATE_LOG, "FAST WAKE SD RESOURCES CLOSED");
 /* Persist this checkpoint while the current card path still works. The
  * helper also flushes pending writes before actually unmounting. */
 sleep_record_status(".", "Ready to unmount the SD card. No resume was recorded.", 0);
 long rc = s_chdir("/");
 if(rc < 0){
  sleep_record_status(sd_root, "Could not leave the SD card before unmount.", (int)rc);
  return 0;
 }

 /* Tear down BT + vehicledaemon (stock /etc/rc.suspend) and unmount SD card. */
 rc = sleep_run_cmd("suspend", wdfd);
 if(rc != 0){
  const char *status = "The suspend helper failed.";
  if(rc == 1) status = "The SD card stayed mounted. See wake.log for details.";
  else if(rc == 3) status = "Could not save the SD card signature before unmount.";
  else if(rc == 4) status = "The vehicle daemon did not stop before SD unmount.";
  else if(rc == 5) status = "TomTom's vehicle suspend tasks failed.";
  else if(rc == 6) status = "Focus did not stop before SD unmount.";
  sleep_record_status(sd_root, status, (int)rc);
  return 0;
 }

 /* Arm RTC suicide alarm before entering S3C2443 SLEEP. Refuse to sleep if
  * the suicide alarm cannot be armed (car battery protection). */
 long hwfd = s_open(CLIO_HWSTATUS_PATH, O_RDWR_, 0);
 if(hwfd < 0) return sleep_shutdown_after_unmount(sd_root, wdfd, "Could not open the hardware status device.", (int)hwfd);
 u32 sleep_sec=0,alarm_sec=0;
 int rfd=sleep_arm_rtc_suicide((int)hwfd,pref.sleep_timeout,&sleep_sec,&alarm_sec);
 if(rfd<0){
  s_close((int)hwfd);
  return sleep_shutdown_after_unmount(sd_root, wdfd, "Could not arm the RTC power-off alarm.", 0);
 }

 /* Keep the power rail enabled and sample the ignition as PNDNavigator does. */
 bt_write_small(CLIO_POWERHOLD_PATH, "enabled");
 if(wdfd >= 0) s_write(wdfd, "W", 1);

 int switch_state = sleep_hw_switch_state((int)hwfd, s_ioctl);
 long suspend_result = 0;
 if(switch_state > 0){
  long pfd = s_open(CLIO_POWER_STATE_PATH, O_WRONLY_, 0);
  suspend_result = pfd;
  if(pfd >= 0){
   suspend_result = s_write((int)pfd, "mem", 3);
   s_close((int)pfd);
  }
 }

 /* Woke up from S3C2443 SLEEP (or skipped sleep because switch turned ON). */
 u32 woke_at=s_now_ms();
 startup_timing_begin(woke_at,1);
 if(wdfd >= 0) s_write(wdfd, "W", 1);
 int suspended=switch_state>0&&suspend_result==3;
 int wake_switch_state=suspended?sleep_hw_switch_state((int)hwfd,s_ioctl):0;
 if(!suspended)(void)s_ioctl((int)hwfd, CLIO_IOW_RESET_ONOFF, 0);
 struct clio_rtc_time wake_rtc={0};
 u32 wake_sec=0;
 int wake_rtc_ok=s_ioctl(rfd,CLIO_RTC_RD_TIME,(long)&wake_rtc)>=0&&sleep_rtc_to_epoch(&wake_rtc,&wake_sec);
 sleep_disarm_rtc_suicide((int)hwfd,rfd);
 power_clear_onoff();
 s_close((int)hwfd);
 if(switch_state < 0) return sleep_shutdown_after_unmount(sd_root, wdfd, "Could not read the ignition state.", switch_state);
 if(switch_state > 0 && !suspended){
  return sleep_shutdown_after_unmount(sd_root, wdfd, "The kernel did not accept the suspend request.", (int)suspend_result);
 }
 const char *shutdown_status=sleep_wake_shutdown_status(wake_switch_state,wake_rtc_ok,wake_sec,alarm_sec);
 if(shutdown_status){
  return sleep_shutdown_after_unmount(sd_root,wdfd,shutdown_status,wake_switch_state<0?wake_switch_state:0);
 }

 /* The kernel may have reset the display. Enable the backlight only after
  * the splash is in the framebuffer, ahead of any card or service I/O. */
 int splash_shown=0;
 if(boot_fade.image){
  write_int_file(BL_VAL, 0);
  splash_shown=boot_fade_show_splash();
  if(splash_shown)apply_brightness();
  else boot_fade_cancel();
 }

 u32 splash_at=s_now_ms();
 if(suspended){
  /* Uptime can stop advancing in sleep, so the old Bluetooth time sample
   * cannot be extrapolated across the parked interval. */
  phone_clock_valid=0;
  wake_clock_utc=wake_rtc_ok&&wake_sec>=1577836800u?wake_sec:0;
  wake_clock_ms=s_now_ms();
 }

 s_unlink(SHUTDOWN_PATH);
 /* Verify the original card before either navigation or the stock services
  * can touch it. Restore the services from RAM while the map is opened. */
 long card_pid=sleep_spawn_cmd("resume-card",wdfd);
 if(card_pid<0)return 0;
 /* The SD check runs concurrently with the cached instrument sweep. */
 if(splash_shown)boot_wake_play(splash_at,wdfd);
 if(sleep_wait_cmd((int)card_pid,wdfd)!=0)return 0;
 u32 card_at=s_now_ms();
 s_unlink(BT_CMD_PATH);
 s_unlink(BT_NAV_PATH);
 s_unlink(BT_STATUS_PATH);
 s_unlink(BT_META_PATH);
 s_unlink(BT_DEVLIST_PATH);
 bt_write_small(BT_ACTIVE_PATH,"0\n");
 bt_active_written=0;
 long services=sleep_spawn_cmd("resume-services",wdfd);
 if(services<0){
  sleep_record_status(sd_root,"Could not start vehicle services after resume.",(int)services);
  return 0;
 }
 sleep_resume_pid=(int)services;

 rc = s_chdir(sd_root);
 if(rc < 0){
  sleep_record_status(sd_root, "Could not reopen the SD card after resume.", (int)rc);
  return 0;
 }
 startup_timing_mark("KERNEL_RETURN",woke_at);
 startup_timing_mark(splash_shown?"SPLASH_VISIBLE":"SPLASH_UNAVAILABLE",splash_at);
 startup_timing_mark("CARD_VERIFIED",card_at);
 if(pref.debug){
  char info[112]="FAST WAKE RTC timeout_min=";
  append_int(info,sizeof(info),(int)((alarm_sec-sleep_sec)/60u));
  appendstr(info,sizeof(info)," elapsed_sec=");
  append_int(info,sizeof(info),wake_rtc_ok&&wake_sec>=sleep_sec?(int)(wake_sec-sleep_sec):-1);
  debug_log(STATE_LOG,info);
 }
 sleep_clear_bt_state();
 sleep_restore_parked_view();
 gps_arm_startup_hold(s_now_ms());
 live_info_clear_stale();
 forecast_query_service();
 ts_reset_for_wake();

 u32 wnow = s_now_ms();
 rp_close();
 leave_freecam();

 if(sheet_page) menu_close(wnow);
 coordinates_active = 0;
 screen = SCR_MAP;

 trip_resume_driving();
 startup_timing.route_pending=trip.active;

 clock_next_ms = 0;
 vehicle.retry_at = wnow;
 refresh_theme();
 apply_brightness();
#if CLIO_UNICODE
 cliou_load("./clio843/maps/fonts.cpf");
#endif
 if(!startup_present_map(saved_atlas_region,1)){
  sleep_record_status(sd_root,"Could not reload the map after resume.",0);
  return 0;
 }
 startup_load_navigation();
 if(ni_history_enabled()){
  mob_session_begin(wnow,lastfix_valid,lastfix_lat,lastfix_lon);
  frequent_arm_startup();
 }
 open_inputs();
 startup_timing_mark("INPUT_LOOP_READY",s_now_ms());

 char msg[96] = {0};
 if(switch_state == 0){
  appendstr(msg, sizeof(msg), "Ignition came back on before suspend. Navigation restored.");
 }else{
  appendstr(msg, sizeof(msg), "FAST WAKE RESUME OK SLEPT=");
  append_int(msg, sizeof(msg), wake_rtc_ok && wake_sec >= sleep_sec ? (int)(wake_sec - sleep_sec) : -1);
  appendstr(msg, sizeof(msg), " ACTIVE_TRIP=");
  append_int(msg, sizeof(msg), trip.active);
 }
 debug_log(STATE_LOG, msg);
 /* The next normal flush or suspend persists this diagnostic. Avoid a
  * whole-system sync while the user is waiting for the input loop. */
 sleep_write_status(sd_root,msg,0);
 return 1;
}
#endif /* !HOST_TEST */
#endif /* POWER_SLEEP_RUNTIME */
