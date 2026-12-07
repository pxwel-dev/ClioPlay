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
 SLEEP_TIMEOUT_MAX_M = 10080, /* 7 days hard cap (7 * 24 * 60) */
 SLEEP_ROUTE_RESUME_THRESHOLD_S = 1800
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
#define CLIO_HWSTATUS_PATH "/dev/hwstatus"
#define CLIO_POWERHOLD_PATH "/proc/barcelona/powerhold"
#define CLIO_POWER_STATE_PATH "/sys/power/state"
#define CLIO_RAMRUN_PATH "/tmp/clramrun"
#define CLIO_SDROOT_PATH "/tmp/clsdroot"
#define CLIO_SLEEP_HELPER_PATH "/tmp/clioplay-bin/cliosleep.sh"

#define CLIO_RTC_RD_TIME 0x80247009u
#define CLIO_RTC_WKALM_SET 0x4028700fu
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

/* Smart threshold: stay directly on active route if asleep < 30 min; show
 * "Resume saved trip?" prompt if >= 30 min or if RTC elapsed time is unknown. */
static int sleep_should_prompt_resume_trip(int rtc_ok, u32 sleep_sec, u32 wake_sec){
 if(!rtc_ok || wake_sec < sleep_sec) return 1;
 return (wake_sec - sleep_sec) >= (u32)SLEEP_ROUTE_RESUME_THRESHOLD_S ? 1 : 0;
}

#endif /* POWER_SLEEP_CORE_H */

#if defined(POWER_SLEEP_RUNTIME) && !defined(HOST_TEST)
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

static int sleep_can_suspend(char *sd_root, unsigned cap){
 if(!pref.fast_wake) return 0;
 if(!path_exists(CLIO_RAMRUN_PATH)) return 0;
 if(!path_exists(CLIO_SLEEP_HELPER_PATH)) return 0;
 return sleep_read_sd_root(sd_root, cap);
}

static int sleep_run_cmd(const char *arg, int wdfd){
 long pid = s_fork();
 if(pid < 0) return -1;
 if(pid == 0){
  const char *argv[4] = {"/bin/sh", CLIO_SLEEP_HELPER_PATH, arg, 0};
  const char *envp[2] = {"PATH=/bin:/sbin:/usr/bin:/usr/sbin", 0};
  s_execve("/bin/sh", argv, envp);
  s_exit(127);
 }
 for(int i = 0; i < 300; i++){
  if(wdfd >= 0 && (i % 10) == 0) s_write(wdfd, "W", 1);
  int status = 0;
  long r = s_wait4((int)pid, &status, 1 /* WNOHANG */);
  if(r == pid){
   if((status & 0x7f) == 0) return (status >> 8) & 0xff;
   return -1;
  }
  if(r < 0 && r != -4) return -1;
  s_nanosleep(0, 50000000L);
 }
 return -1;
}

static int sleep_rtc_read(struct clio_rtc_time *out){
 if(!out) return 0;
 memzero(out, sizeof(*out));
 long fd = s_open(CLIO_RTC_PATH, O_RDONLY_, 0);
 if(fd < 0) fd = s_open(CLIO_RTC_PATH, O_RDWR_, 0);
 if(fd < 0) return 0;
 long rc = s_ioctl((int)fd, CLIO_RTC_RD_TIME, (long)out);
 s_close((int)fd);
 return rc >= 0 && sleep_rtc_valid(out);
}

static int sleep_arm_rtc_suicide(int hwfd, int timeout_mins, int *rtc_ok_out, u32 *sleep_sec_out){
 if(rtc_ok_out) *rtc_ok_out = 0;
 if(sleep_sec_out) *sleep_sec_out = 0;
 if(hwfd < 0) return 0;
 struct clio_rtc_time now_rtc;
 if(!sleep_rtc_read(&now_rtc)) return 0;
 u32 ep = 0;
 int ep_ok = sleep_rtc_to_epoch(&now_rtc, &ep);
 struct clio_rtc_wkalrm alrm;
 memzero(&alrm, sizeof(alrm));
 alrm.enabled = 1;
 alrm.pending = 0;
 if(!sleep_rtc_add_minutes(&now_rtc, sleep_timeout_clamp(timeout_mins), &alrm.time)) return 0;
 long rfd = s_open(CLIO_RTC_PATH, O_RDWR_, 0);
 if(rfd < 0) return 0;
 long rc1 = s_ioctl((int)rfd, CLIO_RTC_WKALM_SET, (long)&alrm);
 s_close((int)rfd);
 if(rc1 < 0) return 0;
 long rc2 = s_ioctl(hwfd, CLIO_IOW_RTCALARM_SUICIDE, 1);
 if(rc2 < 0) return 0;
 if(rtc_ok_out) *rtc_ok_out = ep_ok;
 if(sleep_sec_out) *sleep_sec_out = ep;
 return 1;
}

static int sleep_hw_switch_is_off(int hwfd){
 if(hwfd < 0) return 1;
 u16 hw[4] = {0, 0, 0, 0};
 if(s_ioctl(hwfd, CLIO_IOR_HWSTATUS, (long)hw) < 0) return 1;
 return (hw[1] & 1u) != 0;
}

static void sleep_close_sd_resources(void){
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
 if(!sleep_can_suspend(sd_root, sizeof(sd_root))) return 0;

 debug_log(STATE_LOG, "FAST WAKE SUSPEND BEGIN");
 bt_write_small(SHUTDOWN_PATH, "1\n");
 bt_write_small(BT_ACTIVE_PATH, "0\n");
 shutdown_wait_boot_locks(wdfd);
 if(wdfd >= 0) s_write(wdfd, "W", 1);

 live_info_clear_stale();
 if(prefs_dirty) save_prefs();
 save_trip();
 ts_save();
 s_sync();

 /* Blank panel & drop backlight before hardware sleep. */
 write_int_file(BL_VAL, 0);
 fill(0, 0, W, H, 0);
 if(frame_fb_fd >= 0){
  s_lseek(frame_fb_fd, 0, SEEK_SET_);
  s_write(frame_fb_fd, fb, sizeof(fb));
  s_close(frame_fb_fd);
  frame_fb_fd = -1;
 }else{
  fb_flush();
 }

 /* Close non-SD devices that reset across suspend; keep vehicle listeners &
  * CSW FIFO in tmpfs so restarted vehicledaemon reconnects immediately. */
 if(gpsfd >= 0){ s_close(gpsfd); gpsfd = -1; gpsused = 0; }
 if(audiofd >= 0){ s_close(audiofd); audiofd = -1; audioused = 0; }
 for(int i = 0; i < INPUT_MAX; i++) if(infd[i] >= 0){ s_close(infd[i]); infd[i] = -1; }
 input_lock = -1;
 for(int i = 0; i < 16; i++) if(vehicle.client[i] >= 0){ s_close(vehicle.client[i]); vehicle.client[i] = -1; }
 vehicle_disconnect();

 /* Release every SD card mapping, fd, and working directory before unmount. */
 int saved_atlas_region = atlas_route_region;
 sleep_close_sd_resources();
 s_sync();
 if(s_chdir("/") < 0) return 0;

 /* Tear down BT + vehicledaemon (stock /etc/rc.suspend) and unmount SD card. */
 if(sleep_run_cmd("suspend", wdfd) != 0) return 0;

 /* Arm RTC suicide alarm before entering S3C2443 SLEEP. Refuse to sleep if
  * the suicide alarm cannot be armed (car battery protection). */
 long hwfd = s_open(CLIO_HWSTATUS_PATH, O_RDWR_, 0);
 if(hwfd < 0) return 0;
 int rtc_ok = 0;
 u32 sleep_sec = 0;
 if(!sleep_arm_rtc_suicide((int)hwfd, pref.sleep_timeout, &rtc_ok, &sleep_sec)){
  s_close((int)hwfd);
  return 0;
 }

 /* Confirm powerhold rail is enabled and reset latched on/off state. */
 bt_write_small(CLIO_POWERHOLD_PATH, "enabled");
 (void)s_ioctl((int)hwfd, CLIO_IOW_RESET_ONOFF, 0);
 power_clear_onoff();
 if(wdfd >= 0) s_write(wdfd, "W", 1);

 /* Match PNDNavigator Model 29 check: only enter SLEEP if switch is still OFF. */
 int suspend_ok = 1;
 if(sleep_hw_switch_is_off((int)hwfd)){
  long pfd = s_open(CLIO_POWER_STATE_PATH, O_WRONLY_, 0);
  if(pfd < 0){
   suspend_ok = 0;
  }else{
   long wr = s_write((int)pfd, "mem", 3);
   s_close((int)pfd);
   if(wr < 0) suspend_ok = 0;
  }
 }

 /* Woke up from S3C2443 SLEEP (or skipped sleep because switch turned ON). */
 if(wdfd >= 0) s_write(wdfd, "W", 1);
 (void)s_ioctl((int)hwfd, CLIO_IOW_RTCALARM_SUICIDE, 0);
 (void)s_ioctl((int)hwfd, CLIO_IOW_RESET_ONOFF, 0);
 power_clear_onoff();
 s_close((int)hwfd);
 if(!suspend_ok) return 0;

 struct clio_rtc_time wake_rtc;
 u32 wake_sec = 0;
 int wake_rtc_ok = rtc_ok && sleep_rtc_read(&wake_rtc) && sleep_rtc_to_epoch(&wake_rtc, &wake_sec);

 s_unlink(SHUTDOWN_PATH);
 /* Remount SD card, verify card wasn't swapped/updated, re-init AUX codec,
  * run stock /etc/rc.resume (vehicledaemon + warm GPS), and restart BT. */
 if(sleep_run_cmd("resume", wdfd) != 0) return 0;

 if(s_chdir(sd_root) < 0) return 0;
#if CLIO_UNICODE
 cliou_load("./clio843/maps/fonts.cpf");
#endif
 load_map();
 if(atlas_ready && saved_atlas_region >= 0 && saved_atlas_region < (int)atlas_nr && saved_atlas_region != atlas_route_region){
  if(atlas_set_paths(saved_atlas_region)) load_map();
 }
 load_timezones();
 load_regions();
 load_cameras();
 load_route_data();
 if(!mapok) return 0;

 /* Fresh drive state on wake: preserve lastfix for instant map center while
  * warm GPS reacquires, clear stale weather/phone/summary state. */
 memzero(&gps, sizeof(gps));
 gps.hour = -1; gps.min = 0;
 track_valid = 0; track_q4_valid = 0; track_was_moving = 0; track_settling = 0; track_course = -1;
 visual_snap_reset();
 live_info_clear_stale();
 ts_reset_for_wake();

 u32 wnow = s_now_ms();
 if(pref.learn_history){
  mob_session_begin(wnow, lastfix_valid, lastfix_lat, lastfix_lon);
  frequent_arm_startup();
 }

 rp_close();
 leave_freecam();
 diversion_preview_clear();
 if(sheet_page) menu_close(wnow);
 coordinates_active = 0;
 dest_pick_action = trip_pick_mode = DEST_PICK_NONE;
 screen = SCR_MAP;
 driving_info_ok_armed = 0;

 int prompt_trip = 0;
 if(trip.active){
  prompt_trip = sleep_should_prompt_resume_trip(wake_rtc_ok, sleep_sec, wake_sec);
  if(prompt_trip){
   modal = MOD_RESUME_TRIP;
   modal_choice = 0;
  }else{
   modal = MOD_NONE;
   if(route_status != R_READY) trip_schedule_route();
  }
 }else{
  modal = MOD_NONE;
 }

 s_unlink(BT_CMD_PATH);
 s_unlink(BT_NAV_PATH);
 bt_write_small(BT_ACTIVE_PATH, "0\n");
 bt_active_written = 0;
 open_inputs();
 clock_next_ms = 0;
 vehicle.retry_at = wnow;
 refresh_theme();
 apply_brightness();
 render_background_dirty = 1;

 if(pref.debug){
  char msg[96];
  msg[0] = 0;
  appendstr(msg, sizeof(msg), "FAST WAKE RESUME OK SLEPT=");
  append_int(msg, sizeof(msg), wake_rtc_ok && wake_sec >= sleep_sec ? (int)(wake_sec - sleep_sec) : -1);
  appendstr(msg, sizeof(msg), " PROMPT=");
  append_int(msg, sizeof(msg), prompt_trip);
  debug_log(STATE_LOG, msg);
 }
 return 1;
}
#endif /* POWER_SLEEP_RUNTIME && !HOST_TEST */
