#include <assert.h>
#include <stdio.h>
#include <string.h>

#define HOST_TEST 1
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

int main(void){
 char b[96], raw[1024];
 mkdir(CLIO_HOST_ROOT "clio843", 0777);

 /* 1. Defaults: Fast wake is opt-in (Off), timeout defaults to 1d (1440m). */
 s_unlink(PREF_PATH);
 load_prefs();
 assert(pref.fast_wake == 0);
 assert(pref.sleep_timeout == 1440);
 assert(strcmp(setting_value(24, b), "Off") == 0);
 assert(strcmp(setting_value(25, b), "1d") == 0);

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
 set_focus = 24;
 settings_key(K_RIGHT);
 assert(pref.fast_wake == 1);
 assert(strcmp(setting_value(24, b), "On") == 0);
 settings_key(K_LEFT);
 assert(pref.fast_wake == 0);

 set_focus = 25;
 settings_key(K_RIGHT); assert(pref.sleep_timeout == 2880); /* 2d */
 settings_key(K_RIGHT); assert(pref.sleep_timeout == 4320); /* 3d */
 for(int i = 0; i < 10; i++) settings_key(K_RIGHT);
 assert(pref.sleep_timeout == 10080); /* Hard stop at 7d */
 settings_key(K_LEFT); assert(pref.sleep_timeout == 8640);  /* 6d */
 pref.sleep_timeout = 1440;
 settings_key(K_LEFT); assert(pref.sleep_timeout == 1380);  /* 23h */
 pref.sleep_timeout = 60;
 settings_key(K_LEFT); assert(pref.sleep_timeout == 45);    /* 45m */
 settings_key(K_LEFT); assert(pref.sleep_timeout == 30);    /* 30m */
 settings_key(K_LEFT); assert(pref.sleep_timeout == 15);    /* 15m */
 settings_key(K_LEFT); assert(pref.sleep_timeout == 15);    /* Hard stop at 15m */
 /* Arbitrary manual value steps cleanly to grid boundaries. */
 assert(sleep_timeout_step(90, 1) == 120);
 assert(sleep_timeout_step(90, -1) == 60);
 assert(sleep_timeout_step(2160, 1) == 2880);
 assert(sleep_timeout_step(2160, -1) == 1440);
 /* ENTER cycles quick presets 15m -> 1h -> 6h -> 12h -> 1d -> 3d -> 7d -> 15m. */
 pref.sleep_timeout = 15;
 settings_key(K_ENTER); assert(pref.sleep_timeout == 60);
 settings_key(K_ENTER); assert(pref.sleep_timeout == 360);
 settings_key(K_ENTER); assert(pref.sleep_timeout == 720);
 settings_key(K_ENTER); assert(pref.sleep_timeout == 1440);
 settings_key(K_ENTER); assert(pref.sleep_timeout == 4320);
 settings_key(K_ENTER); assert(pref.sleep_timeout == 10080);
 settings_key(K_ENTER); assert(pref.sleep_timeout == 15);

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

 /* 6. Smart active-route threshold on wake (< 30m direct, >= 30m prompt). */
 assert(sleep_should_prompt_resume_trip(1, 100000u, 100000u) == 0);
 assert(sleep_should_prompt_resume_trip(1, 100000u, 100000u + 600u) == 0);
 assert(sleep_should_prompt_resume_trip(1, 100000u, 100000u + 1799u) == 0);
 assert(sleep_should_prompt_resume_trip(1, 100000u, 100000u + 1800u) == 1);
 assert(sleep_should_prompt_resume_trip(1, 100000u, 100000u + 7200u) == 1);
 /* Clock rollback or missing RTC safely defaults to prompting. */
 assert(sleep_should_prompt_resume_trip(1, 100000u, 99900u) == 1);
 assert(sleep_should_prompt_resume_trip(0, 100000u, 100010u) == 1);

 /* 7. System Settings group layout, Trip Summary Suspend label & persistence round-trip. */
 assert(settings_groups[4].count == 6);
 assert(settings_row(P_SET_SYSTEM, 3) == 24);
 assert(settings_row(P_SET_SYSTEM, 4) == 25);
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

 puts("Power sleep: opt-in System Settings, 7d hard cap & prefs.ini enforcement, RTC rollover & smart wake route policy passed.");
 return 0;
}
