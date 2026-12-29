/* Daily schedule boundaries, local clock selection and saved preferences. */
#define HOST_TEST 1
#define CLIO_THEME_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
#ifdef CLIO_CONSOLE_TEST
#include "fixtures/console-input.h"
#endif

static void preferences(const char*text){
 FILE*f=fopen(PREF_PATH,"wb");assert(f);
 assert(fwrite(text,1,strlen(text),f)==strlen(text)&&fclose(f)==0);
}
int main(void){
 for(int minute=0;minute<1440;minute++){
  assert(clio_schedule_night(minute,420,1080)==(minute<420||minute>=1080));
  assert(clio_schedule_night(minute,1200,300)==(minute>=300&&minute<1200));
 }
 assert(clio_schedule_night(556,557,1062)==1);
 assert(clio_schedule_night(557,557,1062)==0);
 assert(clio_schedule_night(1061,557,1062)==0);
 assert(clio_schedule_night(1062,557,1062)==1);
 assert(clio_schedule_night(0,0,1)==0&&clio_schedule_night(1,0,1)==1);
 assert(clio_schedule_night(-1,420,1080)==-1);
 assert(clio_schedule_night(0,420,420)==-1);
 assert(clio_theme_time("1439",0)==1439&&clio_theme_time("0",99)==0);
 const char*bad[]={"","-1","1440","99999999999999","08:30","abc","420x"};
 for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++)assert(clio_theme_time(bad[i],420)==420);
 assert(clio_day_of_year(2028,2,29)==59&&clio_day_of_year(2026,2,29)==-1);

 pref.theme=THEME_AUTO;pref.auto_solar=0;pref.day_start=557;pref.night_start=1062;pref.hoff=1;pref.moff=0;
 gps.fix=lastfix_valid=0;gps.year=gps.mon=gps.day=0;
 gps.hour=8;gps.min=16;assert(auto_is_night());
 gps.min=17;assert(!auto_is_night());
 gps.hour=16;gps.min=41;assert(!auto_is_night());
 gps.min=42;assert(auto_is_night());
 // No position or GPS date is needed in Custom mode, including a time-only RMC.
 char rmc[]="$GPRMC,081700,V,,,,,,,061126,,,N";parse_nmea(rmc);
 assert(!gps.fix&&!auto_is_night());
 gps.hour=-1;theme_test_utc=1793923200L+8*3600+17*60;
 write_theme_state_raw(1);seed_boot_theme();assert(!theme_resolved&&!auto_is_night());
 theme_test_utc=1793923200L+16*3600+42*60;refresh_theme();assert(theme_resolved);
 pref.hoff=-5;pref.moff=-30;gps.hour=0;gps.min=0;assert(auto_is_night());
 pref.theme=THEME_DAY;refresh_theme();assert(!theme_resolved);
 pref.theme=THEME_NIGHT;refresh_theme();assert(theme_resolved);
 pref.theme=THEME_AUTO;gps.hour=-1;theme_test_utc=-1;
 theme_resolved=0;assert(!auto_is_night());theme_resolved=1;assert(auto_is_night());
 assert(clio_boot_night(THEME_AUTO,-1,0,420,1080,0)==0);
 assert(clio_boot_night(THEME_AUTO,-1,0,420,1080,-1)==1);

 // Astronomical Solar Dawn/Dusk across global latitudes, seasons & polar extremes.
 {
  int dawn=-1,dusk=-1;
  // Manchester winter solstice (doy 354, UTC+0): ~08:13 - 16:01
  assert(clio_solar_times(354,5348000,-224000,0,&dawn,&dusk)==SOLAR_OK);
  assert(dawn>=490&&dawn<=496&&dusk>=958&&dusk<=964);
  // Manchester summer solstice (doy 171, BST UTC+1): ~04:28 - 21:52
  assert(clio_solar_times(171,5348000,-224000,60,&dawn,&dusk)==SOLAR_OK);
  assert(dawn>=265&&dawn<=272&&dusk>=1309&&dusk<=1316);
  // Sydney southern summer (doy 354, AEDT UTC+11): ~05:34 - 20:12
  assert(clio_solar_times(354,-3387000,15121000,660,&dawn,&dusk)==SOLAR_OK);
  assert(dawn>=331&&dawn<=337&&dusk>=1209&&dusk<=1215);
  // Reykjavik summer midnight-wrap (doy 171, UTC+0): dawn ~02:13, dusk ~00:46 (next day)
  assert(clio_solar_times(171,6415000,-2194000,0,&dawn,&dusk)==SOLAR_OK);
  assert(dawn>dusk&&dawn>=128&&dawn<=138&&dusk>=40&&dusk<=52);
  // Tromso polar day (Jun 21) & polar night (Dec 21)
  assert(clio_solar_times(171,6965000,1896000,120,&dawn,&dusk)==SOLAR_ALWAYS_DAY);
  assert(clio_solar_times(354,6965000,1896000,60,&dawn,&dusk)==SOLAR_ALWAYS_NIGHT);
  // Live runtime auto_is_night() in Solar mode using GPS/lastfix + date.
  solar_cache.valid=0;
  pref.theme=THEME_AUTO;pref.auto_solar=1;pref.hoff=0;pref.moff=0;
  gps.fix=1;gps.lat=5348000;gps.lon=-224000;gps.year=2026;gps.mon=12;gps.day=21;
  gps.hour=8;gps.min=10;assert(auto_is_night()==1);
  gps.hour=8;gps.min=18;assert(auto_is_night()==0);
  gps.hour=15;gps.min=55;assert(auto_is_night()==0);
  gps.hour=16;gps.min=6;assert(auto_is_night()==1);
  // Polar summer -> always Day even at 01:00; Polar winter -> always Night even at 12:00.
  gps.lat=6965000;gps.lon=1896000;pref.hoff=2;gps.mon=6;gps.day=21;gps.hour=23;gps.min=0;
  assert(auto_is_night()==0);
  pref.hoff=1;gps.mon=12;gps.day=21;gps.hour=11;gps.min=0;
  assert(auto_is_night()==1);
  // Missing position in Solar mode falls back cleanly to custom day_start/night_start.
  gps.fix=lastfix_valid=0;pref.hoff=0;pref.day_start=420;pref.night_start=1080;
  gps.hour=7;gps.min=0;assert(auto_is_night()==0);
  gps.hour=18;gps.min=0;assert(auto_is_night()==1);
 }

 /* GPS week rollover: real date 2026-12-09 from receiver 2007-04-25.
  * Verify display/DST/solar consumers use corrected time without touching ML. */
 parse_ddmmyy("250407");assert(gps.year==2007&&gps.mon==4&&gps.day==25);
 gps.hour=12;gps.min=34;gps.sec=56;
 u32 raw=mob_epoch(2007,4,25,12,34,56);
 pref.date_offset_days=0;assert(!clock_gps_epoch());
 date_offset_adjust(K_ENTER);assert(pref.date_offset_days==7168);
 assert(gps_calendar_epoch(12,34,56)==mob_epoch(2026,12,9,12,34,56));
 assert(clock_gps_epoch()==mob_epoch(2026,12,9,12,34,56)+CLIO_DATE_UNIX_BASE);
 assert(day_of_year0()==clio_day_of_year(2026,12,9));
 assert(mob_day(raw)==mob_day(gps_calendar_epoch(12,34,56)));
 assert(gps.year==2007&&gps.mon==4&&gps.day==25);
 save_prefs();pref.date_offset_days=0;load_prefs();assert(pref.date_offset_days==7168);
 date_offset_adjust(K_ENTER);assert(pref.date_offset_days==0);
 assert(clio_date_shift(0,-1)==CLIO_DATE_UNKNOWN);
 assert(clio_date_shift(CLIO_DATE_MAX,1)==CLIO_DATE_UNKNOWN);
 assert(clio_date_shift(CLIO_DATE_UNKNOWN,7168)==CLIO_DATE_UNKNOWN);

 // Legacy prefs.ini upgrade: untouched defaults enable Solar; custom times stay Custom.
 preferences("version=8\ntheme=2\nbright=60\n");
 load_prefs();assert(pref.day_start==420&&pref.night_start==1080&&pref.bright==60&&pref.auto_solar==1);
 assert(display_brightness[0]==60&&display_brightness[1]==60);
 preferences("version=8\ntheme=2\ndaystart=557\nnightstart=1062\n");
 load_prefs();assert(pref.day_start==557&&pref.night_start==1062&&pref.auto_solar==0);
 pref.auto_solar=1;pref.day_start=557;pref.night_start=1062;save_prefs();
 pref.auto_solar=0;pref.day_start=pref.night_start=0;load_prefs();
 assert(pref.auto_solar==1&&pref.day_start==557&&pref.night_start==1062);
 preferences("daystart=420\nnightstart=420\n");load_prefs();
 assert(pref.day_start==420&&pref.night_start==1080&&pref.auto_solar==1);
 preferences("daystart=bad\nnightstart=99999999999999\n");load_prefs();
 assert(pref.day_start==420&&pref.night_start==1080&&pref.auto_solar==1);

 pref.theme=THEME_AUTO;pref.auto_solar=0;pref.hoff=pref.moff=0;gps.hour=6;gps.min=30;
 menu_open_setting(8,hud_now_ms());theme_time_part=0;
 key_handle(K_LEFT);assert(pref.day_start==360&&!auto_is_night());
 key_handle(K_ENTER);key_handle(K_RIGHT);assert(theme_time_part==1&&pref.day_start==361);
 key_handle(K_DOWN);assert(settings_row(sheet_page,sheet_focus)==9&&theme_time_part==0);
 key_handle(K_RIGHT);assert(pref.night_start==1140);
 key_handle(K_ENTER);key_handle(K_LEFT);assert(pref.night_start==1139);
 save_prefs();load_prefs();assert(pref.auto_solar==0&&pref.day_start==361&&pref.night_start==1139);
 // Adjusting Day starts while in Solar mode seamlessly switches to Custom.
 pref.auto_solar=1;gps.fix=1;gps.lat=5348000;gps.lon=-224000;gps.year=2026;gps.mon=12;gps.day=21;
 menu_open_setting(8,hud_now_ms());theme_time_part=0;
 key_handle(K_RIGHT);assert(pref.auto_solar==0);
#ifdef CLIO_CONSOLE_TEST
 // Compare physical console records against the real remote handler.
 // Both inputs must start from identical preferences AND runtime calibration.
 // Row 0 is the retired ordinary brightness ID; exercise the four actual
 // Display rows explicitly instead of the legacy host-fixture alias.
 struct Prefs saved=pref;
 const int saved_theme=theme_resolved;
 const int saved_b[2]={display_brightness[0],display_brightness[1]};
 const int saved_c[2]={display_contrast[0],display_contrast[1]};
 const struct Appearance saved_ap=appearance,saved_custom=appearance_custom,saved_draft=appearance_draft;
 const int saved_ap_init=appearance_initialized,saved_role=appearance_edit_role,saved_mode=appearance_edit_mode;
 const int saved_speed=gps.mph10;
 const int keys[]={K_LEFT,K_RIGHT,K_ENTER,K_UP,K_DOWN};
 const int rows[]={1,2,4,5,6,7,8,9,LAYOUT_SIDE,LAYOUT_SIZE,LAYOUT_ARRIVAL,LAYOUT_MOTION,12,13,14,15,16,17,18,19,20,21,22,23,24,25,27,28,29,30,31,LG_OPEN,LG_SIGNS,LG_FREE,LG_DURATION,LG_ADVANCE,GLASS_LEVEL,
                   DISPLAY_DAY_BRIGHT,DISPLAY_NIGHT_BRIGHT,DISPLAY_DAY_CONTRAST,DISPLAY_NIGHT_CONTRAST};
 for(unsigned r=0;r<sizeof(rows)/sizeof(rows[0]);r++){
  int row=rows[r],calibration=display_calibration_row(row);
  // Exercise calibration rows with either Day or Night active. Other rows
  // retain the original Auto-theme fixture (including schedule editing).
  for(int m=0;m<(calibration?2:1);m++)for(int part=0;part<2;part++)
   for(unsigned k=0;k<sizeof(keys)/sizeof(keys[0]);k++){
    struct Prefs expected;
    struct Appearance expected_ap,expected_custom,expected_draft;
    int expected_b[2],expected_c[2],expected_theme=0,focus=0,edit=0,page=0,selection=0,role=0,mode=0;
    for(int input=0;input<2;input++){
     // Remote may have mutated any of these; never let console inherit it.
     modal=MOD_NONE;pref=saved;
     display_brightness[0]=saved_b[0];display_brightness[1]=saved_b[1];
     display_contrast[0]=saved_c[0];display_contrast[1]=saved_c[1];
     appearance=saved_ap;appearance_custom=saved_custom;appearance_draft=saved_draft;
     appearance_initialized=saved_ap_init;appearance_edit_role=saved_role;appearance_edit_mode=saved_mode;
     gps.mph10=saved_speed;
     if(calibration){
      // Different non-boundary values make accidental cross-mode edits visible.
      pref.theme=m?THEME_NIGHT:THEME_DAY;gps.mph10=0;
      display_brightness[0]=80;display_brightness[1]=40;
      display_contrast[0]=20;display_contrast[1]=60;
      pref.bright=display_brightness[m];
     }
     apply_palette(calibration?m:saved_theme);apply_brightness();
     if(row>=27&&row<=31){
      appearance_begin_edit();menu_open(P_SET_COLOURS,row-27,hud_now_ms());
     }else menu_open_setting(row,hud_now_ms());
     assert(settings_row(sheet_page,sheet_focus)==row);
     theme_time_part=part;
     if(!input){
      (key_handle)(keys[k]); // Bypass the fixture macro: real remote handler.
      expected=pref;expected_theme=theme_resolved;
      expected_b[0]=display_brightness[0];expected_b[1]=display_brightness[1];
      expected_c[0]=display_contrast[0];expected_c[1]=display_contrast[1];
      expected_ap=appearance;expected_custom=appearance_custom;expected_draft=appearance_draft;
      role=appearance_edit_role;mode=appearance_edit_mode;
      focus=settings_row(sheet_page,sheet_focus);edit=theme_time_part;page=sheet_page;selection=sheet_focus;
     }else{
      key_handle(keys[k]); // Production console decoder via fixture macro.
      int same=memcmp(&pref,&expected,sizeof(pref))==0&&theme_resolved==expected_theme&&
       memcmp(display_brightness,expected_b,sizeof(expected_b))==0&&
       memcmp(display_contrast,expected_c,sizeof(expected_c))==0&&
       ap_equal(&appearance,&expected_ap)&&appearance.revision==expected_ap.revision&&
       ap_equal(&appearance_custom,&expected_custom)&&appearance_custom.revision==expected_custom.revision&&
       ap_equal(&appearance_draft,&expected_draft)&&appearance_draft.revision==expected_draft.revision&&
       appearance_edit_role==role&&appearance_edit_mode==mode&&
       settings_row(sheet_page,sheet_focus)==focus&&theme_time_part==edit&&sheet_page==page&&sheet_focus==selection;
      if(!same)fprintf(stderr,"Console parity mismatch: row=%d start_mode=%d part=%d key=%d\n",row,calibration?m:saved_theme,part,keys[k]);
      assert(same);
     }
    }
   }
 }
 pref=saved;display_brightness[0]=saved_b[0];display_brightness[1]=saved_b[1];
 display_contrast[0]=saved_c[0];display_contrast[1]=saved_c[1];
 appearance=saved_ap;appearance_custom=saved_custom;appearance_draft=saved_draft;
 appearance_initialized=saved_ap_init;appearance_edit_role=saved_role;appearance_edit_mode=saved_mode;
 gps.mph10=saved_speed;apply_palette(saved_theme);apply_brightness();
 modal=MOD_NONE;menu_open_setting(9,hud_now_ms());theme_time_part=0;
 puts("Console Settings parity: ordinary rows, four calibration rows in both themes, colour editor, both edit parts and all navigation/value/OK actions match remote input.");
#endif
 // Draw both scrolled schedule rows through the normal page entry point.
 menu_contents(sheet_page,sheet_focus,menu_box(sheet_page),16,hud_now_ms());
 puts("AUTO schedule: every minute, midnight wrap, exact custom boundaries, local offsets, GPS-free boot/time-only input, missing/corrupt preferences, persistence, schedule controls and manual overrides passed.");
 return 0;
}
