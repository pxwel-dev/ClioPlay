/* Fresh-install and migration policy, durable notice, stationary gating,
 * physical/remote input and privacy regression against the real runtime. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
static void raw_prefs(const char *s){FILE*f=fopen(PREF_PATH,"wb");assert(f);assert(fputs(s,f)>=0);assert(!fclose(f));}
static int has_file(const char*p){return access(p,F_OK)==0;}
static void assert_enabled_defaults(void){assert(pref.learn_history&&pref.destination_predictions&&pref.diversions&&pref.nav_autonomy==NI_INTELLIGENT&&pref.nav_auto_dest&&pref.nav_auto_traffic&&pref.nav_auto_usual);}
static void sample(u32 now,int speed){hud_capture_ms=now;gps.fix=1;gps.lat=5497000;gps.lon=-161000;gps.mph10=speed;mob_rmc(now,mob_epoch(2026,12,9,12,0,0)+now/1000u,1,gps.lat,gps.lon,speed,0);ni_notice_service(now);}
static void idle(void){screen=SCR_MAP;modal=MOD_NONE;menu_reset(hud_now_ms());popup_reset();rp_active=freecam=0;memzero(&trip,sizeof(trip));ni_notice_still=ni_notice_deferred=0;ni_notice_seen=0;}
static void show_notice(u32 start){for(unsigned i=0;i<4;i++)sample(start+1000u*i,0);assert(modal==MOD_INTELLIGENCE_NOTICE&&modal_choice==0);
 /* Key presses before the actual popup frame cannot acknowledge it. */
 key_handle(K_RIGHT);key_handle(K_ENTER);assert(ni_notice_pending&&modal==MOD_INTELLIGENCE_NOTICE);key_handle(K_LEFT);
 popup_prepare(hud_now_ms());popup_settle_for_capture(hud_now_ms());draw();assert(ni_notice_presented);
}
int main(void){
 hud_capture_clock=1;hud_capture_ms=100000;load_font();apply_palette(1);idle();
 s_unlink(PREF_PATH);s_unlink(MOB_HISTORY);s_unlink(MOB_PREV);s_unlink(NI_MODEL);
 load_prefs();assert_enabled_defaults();assert(ni_pref_schema==NI_PREF_SCHEMA&&ni_notice_pending&&!ni_history_enabled()&&prefs_last_write_ok);
 load_prefs();assert(ni_notice_pending&&!ni_history_enabled());
 /* Upgrade old disabled/explicit settings once, retain unrelated settings. */
 raw_prefs("version=10\nlearnhistory=0\ndestpredictions=0\ndiversions=0\nnavautonomy=0\nnavautodest=0\nnavautotraffic=0\nnavautousual=0\nunits=2\nlaneguidance=0\nbtctrl=1\n");
 load_prefs();assert_enabled_defaults();assert(pref.units==2&&!pref.lane_guidance&&pref.bt_ctrl&&ni_notice_pending);
 assert(pref.signs_off&&pref.passive_off);
 pref.signs_off=0;pref.brief_signs=1;pref.advance=2;save_prefs();load_prefs();
 assert(!pref.signs_off&&pref.passive_off&&pref.brief_signs&&pref.advance==2&&!pref.lane_guidance);
 /* An opt-out while the notice is pending survives reboot without migration. */
 pref.learn_history=0;pref.nav_auto_dest=0;save_prefs();assert(prefs_last_write_ok);load_prefs();assert(!pref.learn_history&&!pref.nav_auto_dest&&ni_notice_pending);
 /* Legacy learning on also migrates without clearing any historical bytes. */
 raw_prefs("version=10\nlearnhistory=1\nnavautonomy=1\n");
 FILE*f=fopen(NI_MODEL,"wb");assert(f);assert(fputs("existing",f)>=0);fclose(f);
 load_prefs();assert_enabled_defaults();assert(ni_notice_pending);f=fopen(NI_MODEL,"rb");assert(f&&fgetc(f)=='e');fclose(f);s_unlink(NI_MODEL);
 /* No collection, no model-based offers, no notice on a stale or moving fix. */
 mob_stop_recording();mobility_service(100000);assert(!mob_recording&&!has_file(MOB_HISTORY));
 gps.fix=0;ni_notice_service(100000);assert(modal==MOD_NONE);
 sample(101000,300);assert(modal==MOD_NONE);sample(102000,0);ni_notice_service(105000);assert(modal==MOD_NONE);
 sample(106000,0);ni_notice_service(108000);assert(modal==MOD_NONE); /* duplicate fix */
 sample(109000,0);sample(110000,0);sample(111000,0);sample(112000,0);assert(modal==MOD_INTELLIGENCE_NOTICE);
 /* Motion dismisses without acknowledgement; restart may show pending notice. */
 sample(113000,100);assert(modal==MOD_NONE&&ni_notice_pending&&!ni_history_enabled());
 load_prefs();idle();show_notice(150000);
 /* All languages share the real personalised single-button popup. */
 for(int lang=0;lang<UI_LANGUAGE_COUNT;lang++){pref.language=lang;struct PopupView v;popup_build(&v,MOD_INTELLIGENCE_NOTICE);assert(v.count==5&&v.selected==4&&v.box.w>=224&&v.box.w<=432&&v.item[4].button);assert(streq(v.item[0].text,ui_tr("Intelligent Navigation")));assert(!streq(ui_tr("Intelligent Navigation"),"Intelligent Navigation")||lang==0);}
 pref.language=0;
 /* Users can defer with BACK and disable learning in Settings before acknowledging. */
 console_key_handle(K_BACK);assert(modal==MOD_NONE&&ni_notice_pending);
 menu_open(P_SET_HISTORY,0,hud_now_ms());assert(sheet_page==P_SET_HISTORY&&sheet_focus==0&&ni_notice_pending&&!ni_history_enabled());
 console_key_handle(K_ENTER);assert(!pref.learn_history&&!ni_history_enabled());
 console_key_handle(K_BACK);console_key_handle(K_BACK);assert(sheet_page==P_CLOSED&&screen==SCR_MAP);
 popup_reset();menu_reset(hud_now_ms());ni_notice_deferred=0;show_notice(155000);key_handle(K_RIGHT);assert(modal_choice==0);
 /* An interrupted/failed atomic write cannot unlock recording. */
 assert(!mkdir(PREF_TMP_PATH,0700));key_handle(K_ENTER);assert(ni_notice_pending&&modal==MOD_INTELLIGENCE_NOTICE&&!ni_history_enabled());assert(!rmdir(PREF_TMP_PATH));
 key_handle(K_ENTER);assert(!ni_notice_pending&&modal==MOD_NONE&&!pref.learn_history);load_prefs();assert(!ni_notice_pending&&!pref.learn_history&&!ni_history_enabled());
 /* Opt in later; subsequent loads respect preferences, not the software version. */
 pref.learn_history=1;pref.nav_autonomy=NI_MANUAL;pref.nav_auto_traffic=0;save_prefs();load_prefs();assert(ni_history_enabled()&&pref.nav_autonomy==NI_MANUAL&&!pref.nav_auto_traffic);
 idle();sample(190000,0);sample(191000,0);sample(192000,0);sample(193000,0);assert(modal==MOD_NONE);
 mobility_service(193000);assert(mob_recording&&has_file(MOB_HISTORY));mob_stop_recording();
 /* Reset via absent prefs, not by erasing history. */
 s_unlink(PREF_PATH);load_prefs();assert_enabled_defaults();assert(ni_notice_pending&&!ni_history_enabled()&&has_file(MOB_HISTORY));
 puts("Intelligent Navigation defaults, migration, stationary onboarding, durable acknowledgement and opt-out passed.");return 0;
}
