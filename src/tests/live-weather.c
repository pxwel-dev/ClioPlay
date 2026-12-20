/* Native verification of Bluetooth weather, the clock, hazard alerts and ETA scaling. */
#define HOST_TEST 1
#define main clio040_host_main
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void write_nav(const char*body){
 FILE*f=fopen(BT_NAV_PATH,"wb");assert(f);
 fputs(body,f);fclose(f);
}

static void test_collapsed_clock(u32 now){
 int old_freecam=freecam,old_swap=pref.top_swap,old_theme=theme_resolved;
 freecam=1;
 for(int night=0;night<=1;night++)for(int left=0;left<=1;left++){
  apply_palette(night);pref.top_swap=left;pref.gps_hud=0;
  hud_clock_prepare(now);
  struct HudCard standard=hud_tween[HC_CLOCK].target;
  pref.gps_hud=1;
  hud_clock_prepare(now);
  struct HudCard collapsed=hud_tween[HC_CLOCK].target;
  assert(collapsed.value==GPS_HUD_MIN&&standard.value==GPS_HUD_OFF);
  assert(collapsed.kind==standard.kind&&streq(collapsed.detail,standard.detail));
  assert(collapsed.title[5]==':'&&slen(collapsed.title)==8&&!memcmp(collapsed.title,standard.title,5));
  assert(collapsed.box.y==standard.box.y&&collapsed.box.h==standard.box.h);
  assert(collapsed.box.w==standard.box.w+HUD_CLOCK_SECONDS_W);
  assert((left?collapsed.box.x:collapsed.box.x+collapsed.box.w)==
         (left?standard.box.x:standard.box.x+standard.box.w));
  hud_settle_for_capture(now+400u);
  fill(0,0,W,H,C_MAP_BG);hud_draw_card(HC_CLOCK,now+400u);
 }
 pref.gps_hud=0;freecam=old_freecam;pref.top_swap=old_swap;apply_palette(old_theme);
 hud_clock_prepare(now);
}

static void test_weather_and_banners(void){
 u32 t=hud_now_ms();
 lw_reset();
 memzero(&car,sizeof(car));car.tempok=0;
 gps.fix=1;gps.hour=14;gps.min=30;gps.sec=0;gps.year=2026;gps.mon=1;gps.day=15;
 pref.units=1;pref.top_swap=0;pref.gps_hud=0;

 /* Baseline without weather -> ETA scale 1.00x (256), no temp shown when CAN absent. */
 assert(!lw_valid(t)&&lw_eta_scale_q8(t)==256u);
 hud_prepare(7,t,1);
 assert(hud_tween[HC_CLOCK].target.kind==0&&hud_tween[HC_CLOCK].target.detail[0]==0);
 test_collapsed_clock(t);

 /* Inject CLP3:W: Snow + Ice risk, -1 C, 42 km/h wind, 2 km vis, haz=ICE|SNOW, TTL=60 min. */
 u32 a=(LW_COND_ICE)|(42u<<8)|(2u<<16)|((LW_HAZ_ICE|LW_HAZ_SNOW)<<24);
 char pkt[256];
 snprintf(pkt,sizeof(pkt),"VER=3\nSEQ=50\nACTION=W\nLAT=0\nLON=0\nA=%u\nB=-1\nC=60\nNAME=Ice risk\n",a);
 write_nav(pkt);
 poll_phone_destination();phone_destination_apply();
 assert(lw_valid(t)&&lw_temp_c()==-1&&lw_cond()==LW_COND_ICE);
 assert(lw_eta_scale_q8(t)==294u); /* +15% */
 assert(lw_adjust_eta_ds(1000u,t)==1148u);

 /* HC_CLOCK uses live weather temp fallback (-1°C) and widens for 12x12 weather glyph. */
 hud_prepare(7,t,1);
 assert(hud_tween[HC_CLOCK].target.kind==LW_COND_ICE+1);
 assert(strstr(hud_tween[HC_CLOCK].target.detail,"-1"));
 test_collapsed_clock(t);

 /* CAN outside temp takes priority over phone weather temp when available! */
 car.tempok=1;car.temp=2;
 hud_prepare(7,t,1);
 assert(strstr(hud_tween[HC_CLOCK].target.detail,"2"));
 test_collapsed_clock(t);

 /* Non-spammy hazard banner: first ICE triggers banner for 6s. */
 assert(lw_banner_active(hud_now_ms())&&(lw_state.banner_haz&LW_HAZ_ICE));
 lw_dismiss_banner();
 assert(!lw_banner_active(hud_now_ms()));

 /* Same ICE hazard re-sent 3 min later MUST NOT re-pop banner (20 min cooldown). */
 u32 t2=hud_now_ms()+180000u;
 lw_apply(a,-1,60,"Ice risk",t2);
 assert(!lw_banner_active(t2));

 /* Fresh FOG hazard DOES pop banner! */
 u32 a_fog=(LW_COND_FOG)|(10u<<8)|(0u<<16)|(LW_HAZ_FOG<<24);
 lw_apply(a_fog,4,60,"Dense fog",t2+1000u);
 assert(lw_banner_active(t2+1000u)&&(lw_state.banner_haz&LW_HAZ_FOG));
 assert(lw_eta_scale_q8(t2+1000u)==276u); /* +8% */

 /* Verify exact symmetry of CLEAR and ICE 15x15 supersampled icons, and render
  * all 8 weather icons cleanly in Day & Night. */
 for(int y=0;y<LW_ICON_SIZE;y++){
  for(int x=0;x<LW_ICON_SIZE;x++){
   int i=y*LW_ICON_SIZE+x,ix=y*LW_ICON_SIZE+(LW_ICON_SIZE-1-x),iy=(LW_ICON_SIZE-1-y)*LW_ICON_SIZE+x;
   assert(lw_icon_primary[LW_COND_ICE][i]==lw_icon_primary[LW_COND_ICE][ix]);
   assert(lw_icon_primary[LW_COND_ICE][i]==lw_icon_primary[LW_COND_ICE][iy]);
   assert(lw_icon_accent[LW_COND_ICE][i]==lw_icon_accent[LW_COND_ICE][ix]);
   assert(lw_icon_accent[LW_COND_ICE][i]==lw_icon_accent[LW_COND_ICE][iy]);
   assert(lw_icon_primary[LW_COND_CLEAR][i]==lw_icon_primary[LW_COND_CLEAR][ix]);
   assert(lw_icon_primary[LW_COND_CLEAR][i]==lw_icon_primary[LW_COND_CLEAR][iy]);
  }
 }
 for(int night=0;night<=1;night++){
  apply_palette(night);fill(0,0,W,H,C_MAP_BG);
  for(u8 c=0;c<=LW_COND_ICE;c++)lw_draw_icon(16+c*24,16,c,15);
  /* Selected Trip-drawer monochrome icon matches C_ACTIVE_TEXT in both Day and Night themes. */
  fill(0,40,40,30,C_ACTIVE);
  lw_draw_icon_mono(10,44,LW_COND_RAIN,C_ACTIVE_TEXT,16);
  int matched=0;
  for(int y=44;y<58;y++)for(int x=10;x<24;x++)if(fb[y*W+x]==C_ACTIVE_TEXT)matched++;
  assert(matched>10);
 }

 /* Render HC_CLOCK + Integrated HC_STATUS Weather Hazard in Day & Night (verify zero OOB/UBSan). */
 screen=SCR_MAP;modal=MOD_NONE;ts_active=0;rp_active=0;
 apply_palette(0);fill(0,0,W,H,C_MAP_BG);
 hud_prepare(7,t2+1000u,1);hud_draw_card(HC_CLOCK,t2+1000u);hud_draw_card(HC_STATUS,t2+1000u);
 assert((hud_tween[HC_STATUS].target.flags&HUD_WEATHER_ICON)!=0);
 apply_palette(1);fill(0,0,W,H,C_MAP_BG);
 hud_prepare(7,t2+1000u,1);hud_draw_card(HC_CLOCK,t2+1000u);hud_draw_card(HC_STATUS,t2+1000u);
 lw_reset();
}

static void test_shutdown_clears_stale_weather(void){
 u32 now=hud_now_ms();
 lw_reset();hud_status_reset();
 u32 wa=(LW_COND_ICE)|(48u<<8)|(2u<<16)|(LW_HAZ_ICE<<24);
 lw_apply(wa,-1,60u,"Ice risk",now);
 assert(lw_valid(now)&&hud_events[HUD_EVENT_WEATHER].left>0);
 write_nav("VER=3\nSEQ=77\nACTION=W\nLAT=0\nLON=0\nA=1\nB=5\nC=60\nNAME=Rain\n");
 assert(path_exists(BT_NAV_PATH));

 /* Shutdown clears the weather notice and pending phone weather. */
 shutdown_flush_all(now);
 assert(!lw_valid(now)&&!lw_state.valid);
 assert(hud_events[HUD_EVENT_WEATHER].left==0);
 assert(!path_exists(BT_NAV_PATH));

 /* Reloading preferences and the trip leaves the weather expired. */
 load_prefs();load_trip();
 assert(!lw_valid(now));
}

static void test_clear_sky(void){
 gps.fix=1;gps.lat=5348000;gps.lon=-224000;gps.year=2026;gps.mon=6;gps.day=21;
 pref.hoff=1;pref.moff=0;pref.auto_solar=0;
 int dawn,dusk;solar_cache.valid=0;
 assert(solar_theme_resolve(&dawn,&dusk)==SOLAR_OK);
 int times[]={dawn-1,dawn,dusk-1,dusk};
 for(int i=0;i<4;i++){
  int utc=(times[i]+1440-60)%1440;gps.hour=utc/60;gps.min=utc%60;
  int night=i==0||i==3;
  vehicle_can.lights_valid=1;vehicle_can.lights_on=!night;
  apply_palette(!night);
  assert(lw_current_glyph(LW_COND_CLEAR)==(night?LW_ICON_MOON:LW_COND_CLEAR));
  for(u8 c=1;c<=LW_COND_ICE;c++)assert(lw_current_glyph(c)==c);
  assert(lw_current_glyph(255)==LW_COND_CLOUD);
  fill(0,0,15,15,0);lw_draw_icon(0,0,LW_COND_CLEAR,15);
  assert((fb[7*W+7]==0)==night);
 }
 gps.lat=6965000;gps.lon=1896000;gps.hour=0;gps.min=0;
 assert(lw_current_glyph(0)==LW_COND_CLEAR);
 gps.mon=12;gps.day=21;gps.hour=12;assert(lw_current_glyph(0)==LW_ICON_MOON);
 gps.fix=lastfix_valid=0;assert(lw_current_glyph(0)==LW_COND_CLEAR);
 /* Noon UTC at Greenwich, midnight on the opposite meridian. */
 forecast_clock.valid=1;forecast_clock.utc=1735732800u;forecast_clock.ms=100;
 assert(forecast_glyph(0,100,0,0,0)==LW_COND_CLEAR);
 assert(forecast_glyph(0,100,0,0,18000000)==LW_ICON_MOON);
 assert(forecast_glyph(0,100,43200,0,0)==LW_ICON_MOON);
 assert(forecast_glyph(LW_COND_RAIN,100,43200,0,0)==LW_COND_RAIN);
}
int main(void){
 mkdir(CLIO_HOST_ROOT "clio843",0777);
 test_weather_and_banners();
 test_shutdown_clears_stale_weather();
 test_clear_sky();
 puts("Live weather (CLP3:W), hazard alerts, ETA scaling and shutdown passed.");
 return 0;
}
