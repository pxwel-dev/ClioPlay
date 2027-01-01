/* Foreground receiver; habitual H2 requires an explicit Link transfer grant.
 * File and parent fsync before ACK. */
#ifndef CLIO_FORECAST_RUNTIME_H
#define CLIO_FORECAST_RUNTIME_H
#include "forecast_route.h"
#include "forecast_h2_banks.h"
#include "forecast_retired_cache.h"
#include "state_io.h"
#define WX_CACHE_DIR STATE_DIR
#define WX_CACHE_PATH WX_CACHE_DIR "/wx2.dat"
#define WX_CACHE_TMP WX_CACHE_DIR "/wx2.tmp"
#define WXH_REVOKE WX_CACHE_DIR "/wxh.rev"
/* H2 is the sole live forecast representation. The bounded byte-staging
 * protocol remains shared; only the unpublished WFC2 disk decoder survives
 * to recognize and safely discard old derived weather caches. */
static struct Wfc3Cache forecast_live,forecast_candidate;
static struct ForecastTransfer forecast_rx;
static struct WfcClock forecast_clock;
static int forecast_store_ready,forecast_replace;
/* Ephemeral verified commit receipt. Invalidated by any cache mutation,
 * load, or habitual revocation; never a location/history export. */
static u32 forecast_habit_commit_batch,forecast_habit_commit_crc,forecast_habit_commit_epoch;
static void forecast_habit_receipt_clear(void){forecast_habit_commit_batch=forecast_habit_commit_crc=forecast_habit_commit_epoch=0;}
static int habitual_blocked,habitual_purge_pending;
static u32 habitual_grant,habitual_grant_ms;
static int forecast_weather_disabled(void){return pref.weather_off||!hw_bluetooth_enabled;}
static int forecast_habitual_allowed(void){return hw_bluetooth_enabled&&forecast_store_ready&&pref.habitual_weather&&pref.habitual_epoch>0&&!habitual_blocked&&!pref.weather_off&&ni_history_enabled();}
static int forecast_habitual_revoke(void);
static u32 forecast_reset_generation;
/* The independent Link time reference expires after 24 hours, including
 * time spent off. Each live clock lease still needs frequent GPS renewal. */
#define WX_TRUST_MAX_MS 86400000u
#define WX_RENEW_MS 300000u
static u32 forecast_trust_utc,forecast_trust_ms;
static struct WxqResult forecast_local;
static int forecast_local_valid,forecast_local_sampled,forecast_local_live;
static u32 forecast_local_ms;
/* Bounded route-wide outlook sampling. Invalidation is
 * immediate; retain the last attempt timestamp to prevent reroute storms. */
#define WX_ROUTE_SAMPLE_MIN_MS 15000u
#define WX_ROUTE_SAMPLE_PERIOD_MS 60000u
static struct {
 struct WxrSummary summary;
 u32 attempt_ms,revision,graph,budget,nominal;
 int head,count,valid,attempted;
} forecast_route_state;
static void forecast_invalidate_route(void);
static void forecast_invalidate_local(void);
/* Cached local + 6-slot (+1h..+6h) lookahead + route/dest weather snapshot for
 * the top-right Weather Panel (sampled on the 15s forecast tick, never in draw). */
enum {WX_PANEL_OFF=0,WX_PANEL_EMPTY=1,WX_PANEL_EXPIRED=2,WX_PANEL_OK=3,WX_PANEL_GPS=4};
struct ForecastPanelSlot {u8 valid,cond,has_temp,moon;s16 temp_dc;};
struct ForecastPanelSnapshot {
 u16 age_min;u8 has_age,aged;
 u8 state,cond,has_temp,temp_from_sensor,has_wind,wind_is_gust,has_vis,has_pop,pop_pct;
 s16 temp_dc;
 u16 wind_kmh,vis_10m;
 struct ForecastPanelSlot slot[6]; /* +1h, +2h, +3h, +4h, +5h, +6h */
 u8 has_route,has_route_support,has_dest,dest_cond,dest_has_temp;
 u32 outlook_kind,outlook_ds;
 s16 dest_temp_dc;
 u32 serial;
};
static struct ForecastPanelSnapshot forecast_panel;
static int forecast_panel_dirty=1;
static u32 forecast_panel_ms,forecast_panel_key;
struct ForecastArrivalCache {
 u8 valid,cond,has_temp;
 s16 temp_dc;
 s32 lat,lon;
 u32 eta_bucket,utc_bucket,gen;
};
static struct ForecastArrivalCache forecast_arr_cache[6];
static u32 forecast_arr_cursor;
static u32 forecast_panel_serial(void){return forecast_panel.serial;}
static u8 wxr_kind_to_cond(u32 kind){
 switch(kind){
 case WXR_ICE:return 7;
 case WXR_SNOW:return 5;
 case WXR_STORM:return 6;
 case WXR_FOG:return 2;
 case WXR_HEAVY_RAIN:return 4;
 case WXR_RAIN:return 3;
 case WXR_WIND:return 1;
 default:return 0;
 }
}
static void forecast_invalidate_route(void){forecast_route_state.valid=0;forecast_panel_dirty=1;}
static void forecast_invalidate_local(void){forecast_local_valid=forecast_local_sampled=forecast_local_live=0;forecast_panel_dirty=1;}
static void forecast_reset_clock(void){
 pr_wx_generation++;pr_wx_entry.valid=0;
 wfc_clock_reset(&forecast_clock);forecast_trust_utc=0;forecast_invalidate_local();forecast_invalidate_route();}
/* Pending ordinary Link C:T reference, independent of weather permission.
 * Expire after ten minutes; consume only after fresh raw RMC corroboration. */
static u32 forecast_date_ref,forecast_date_ms,forecast_date_generation;
static int forecast_monotonic_ms(u32*out){
#ifdef HOST_TEST
 struct timespec ts;if(clock_gettime(CLOCK_MONOTONIC,&ts)!=0)return 0;
#else
 struct kts ts;if(sc2(263,1,(long)&ts)<0)return 0;
#endif
#ifdef HOST_TEST
 *out=(u32)ts.tv_sec*1000u+(u32)(ts.tv_nsec/1000000L);
#else
 *out=(u32)ts.sec*1000u+(u32)(ts.nsec/1000000L);
#endif
 return 1;
}
#include "forecast_resume.h"
static void forecast_reset_session(void){forecast_resume.origin=0;forecast_resume.rtc_provisional=0;forecast_readonly=0;habitual_grant=0;forecast_reset_clock();wx_transfer_reset(&forecast_rx);forecast_reset_generation=mob_rmc_generation;forecast_date_ref=0;}
static int forecast_publish(void);
static int forecast_load(void){
 forecast_habit_receipt_clear();forecast_reset_session();habitual_grant=0;habitual_blocked=state_marker(WXH_REVOKE);habitual_purge_pending=habitual_blocked;forecast_store_ready=0;forecast_live.count=0;
 long fd=s_open(WX_CACHE_PATH,O_RDONLY_,0);
 if(fd<0){
  forecast_store_ready=state_missing(fd);
  return forecast_store_ready;
 }
 long n=s_read((int)fd,forecast_rx.bytes,WX_SNAPSHOT_MAX);u8 extra;long tail=s_read((int)fd,&extra,1),closed=s_close((int)fd);
 if(n<16||tail!=0||closed!=0)return 0;
 if(retired_wfc2_snapshot_valid(forecast_rx.bytes,(u32)n)){
  /* Development-only cache: never reinterpret packed records as H2.
   * Discard only this derived cache, with the normal durable write path. */
  forecast_candidate.count=0;int ok=forecast_publish();wx_transfer_reset(&forecast_rx);return ok;
 }
 if(!wfc3_load(forecast_rx.bytes,(u32)n,&forecast_live))return 0;
 forecast_cache_crc=wfc_get32(forecast_rx.bytes+12);
 wx_transfer_reset(&forecast_rx);forecast_store_ready=1;forecast_resume_load();
 if(!pref.habitual_weather||!pref.habitual_epoch||pref.weather_off||!pref.learn_history||habitual_blocked){for(u32 i=0;i<forecast_live.count;i++)if(forecast_live.records[i][24]==2){habitual_purge_pending=habitual_blocked=1;break;}}
 return 1;
}
/* Use the existing transfer buffer after successful prepare. A failed rename
 * preserves old disk data. If parent sync fails after rename, neither old nor
 * new state is confirmed; reject inventory/merge until explicit clear/reboot. */
static int forecast_publish(void){
 forecast_habit_receipt_clear();
 u32 n=wfc3_encode(&forecast_candidate,forecast_rx.bytes,WX_SNAPSHOT_MAX);if(!n)return 0;
 int written=state_write_file(WX_CACHE_TMP,forecast_rx.bytes,n);if(written<0)return 0;
 if(!written||s_rename(WX_CACHE_TMP,WX_CACHE_PATH)!=0){s_unlink(WX_CACHE_TMP);return 0;}
 if(!state_sync_dir()){
 pr_wx_generation++;
 forecast_store_ready=0;forecast_live.count=0;forecast_invalidate_local();forecast_invalidate_route();return 0;}
 pr_wx_generation++;
 forecast_cache_crc=wfc_get32(forecast_rx.bytes+12);
 if(!forecast_candidate.count){forecast_resume.origin=0;s_unlink(WX_CLOCK_PATH);s_unlink(WX_CLOCK_TMP);}
 forecast_live=forecast_candidate;forecast_store_ready=1;forecast_invalidate_local();forecast_invalidate_route();forecast_route_state.attempted=0;memzero(forecast_arr_cache,sizeof(forecast_arr_cache));return 1;
}
/* Independent opt-out; no clock or GPS required. Marker precedes deletion,
 * remains until the off preference AND filtered cache are durable. */
static int forecast_habitual_has_records(void){for(u32 i=0;i<forecast_live.count;i++)if(forecast_live.records[i][24]==2)return 1;return 0;}
static int forecast_habitual_revoke(void){
 if(!pref.habitual_weather&&!habitual_purge_pending&&!habitual_blocked&&!forecast_habitual_has_records())return 1;
 forecast_habit_receipt_clear();habitual_blocked=habitual_purge_pending=1;habitual_grant=0;pref.habitual_weather=0;
 qr_privacy_invalidate();wx_transfer_reset(&forecast_rx);forecast_invalidate_local();forecast_invalidate_route();
 pr_wx_generation++;pr_wx_entry.valid=0;
 int marked=state_mark(WXH_REVOKE);prefs_mark_dirty();save_prefs();
 if(!marked||!prefs_last_write_ok)return 0;
 if(!forecast_store_ready){/* Unreadable cache cannot be safely filtered. */
  if(!state_unlink_ok(WX_CACHE_PATH)||!state_unlink_ok(WX_CACHE_TMP)||!state_sync_dir())return 0;
  forecast_live.count=0;forecast_store_ready=1;
 }else if(forecast_habitual_has_records()){
  if(!h2_bank_revoke(&forecast_live,&forecast_candidate)||!forecast_publish())return 0;
 }
 if(!state_unlink_ok(WX_CACHE_TMP)||!state_sync_dir()||!state_unlink_ok(WXH_REVOKE)||!state_sync_dir())return 0;
 habitual_blocked=habitual_purge_pending=0;return 1;
}
static int forecast_habitual_set(int enabled){
 if(!enabled)return forecast_habitual_revoke();
 if(forecast_habitual_allowed())return 1;
 if(pref.weather_off||!ni_history_enabled()||pref.habitual_epoch>=2147483647||habitual_purge_pending||habitual_blocked||state_marker(WXH_REVOKE)||!forecast_store_ready)return 0;
 pref.habitual_epoch++;pref.habitual_weather=1;habitual_grant=0;qr_privacy_invalidate();prefs_mark_dirty();save_prefs();
 if(!prefs_last_write_ok){(void)forecast_habitual_revoke();return 0;}return 1;
}
static void forecast_habitual_service(u32 now){
 static u32 last;static int attempted;
 if(pref.habitual_weather&&(!pref.learn_history||pref.weather_off||!pref.habitual_epoch))habitual_purge_pending=habitual_blocked=1;
 if(!habitual_purge_pending){attempted=0;return;}if(attempted&&now-last<5000u)return;attempted=1;last=now;(void)forecast_habitual_revoke();
}

/* Match a raw receiver calendar to phone UTC using only exact GPS week
 * rollover multiples. Honour an existing matching custom offset; never
 * infer arbitrary day offsets or accumulate corrections. */
static int forecast_clock_bind(u32 phone_utc,u32 ms){
 int valid=mob_rmc_generation!=forecast_reset_generation&&mob_rmc_fix&&gps.fix&&ms-mob_rmc_ms<=2500u&&mob_rmc_epoch<=CLIO_DATE_MAX;
 u32 raw=mob_rmc_epoch;
 if(!valid||!wfc_utc_valid(phone_utc)||raw>CLIO_DATE_MAX-(ms-mob_rmc_ms)/1000u)return 0;
 raw+=(ms-mob_rmc_ms)/1000u;
 int days=pref.date_offset_days;
 struct WfcClock check;wfc_clock_reset(&check);
 if(!wfc_clock_bind(&check,raw,days,phone_utc,ms,1,1)){
  int found=0;
  for(int k=-2;k<=2;k++){
   wfc_clock_reset(&check);
   if(wfc_clock_bind(&check,raw,k*CLIO_DATE_ROLLOVER_DAYS,phone_utc,ms,1,1)){days=k*CLIO_DATE_ROLLOVER_DAYS;found++;}
  }
  if(found!=1)return 0;
 }
 /* Do not override a live, previously corroborated clock with a jump.
  * Allow re-selection after expiry or explicit session reset. */
 u32 previous=0;
 if(!forecast_resume.rtc_provisional&&wfc_clock_now(&forecast_clock,ms,&previous)){
  if(days!=forecast_clock.offset_days||(long long)raw+CLIO_DATE_UNIX_BASE+(long long)days*86400LL>(long long)previous+WFC_CLOCK_TOLERANCE_S)return 0;
  if(!wfc_clock_bind(&forecast_clock,raw,days,phone_utc,ms,1,1))return 0;
 }else{
  wfc_clock_reset(&forecast_clock);
  if(!wfc_clock_bind(&forecast_clock,raw,days,phone_utc,ms,1,1))return 0;
 }
 pr_wx_generation++;pr_wx_entry.valid=0;
 forecast_resume.origin=0;forecast_resume.rtc_provisional=0;forecast_readonly=0;
 forecast_trust_utc=forecast_clock.utc;forecast_trust_ms=ms;forecast_invalidate_local();forecast_invalidate_route();
 if(days!=pref.date_offset_days){
  pref.date_offset_days=days;wx_transfer_reset(&forecast_rx);
  clock_next_ms=0;clock_valid=0;solar_cache.valid=0;
  clock_service();refresh_theme();prefs_mark_dirty();render_background_dirty=1;
 }
 if(forecast_live.count)forecast_checkpoint(ms);
 return 1;
}
static void forecast_date_service_at(u32 ms){
 if(!forecast_date_ref)return;
 u32 age=ms-forecast_date_ms;
 if(age>WFC_CLOCK_MAX_MS||forecast_date_ref>WFC_UTC_MAX-age/1000u){forecast_date_ref=0;return;}
 if(forecast_date_generation==mob_rmc_generation)return;
 forecast_date_generation=mob_rmc_generation;
 if(forecast_clock_bind(forecast_date_ref+age/1000u,ms))forecast_date_ref=0;
}
static void forecast_date_service(void){u32 ms;if(forecast_date_ref&&forecast_monotonic_ms(&ms))forecast_date_service_at(ms);}
static void forecast_date_offer(u32 utc){
 u32 ms;if(!wfc_utc_valid(utc)||!forecast_monotonic_ms(&ms))return;
 forecast_date_ref=utc;forecast_date_ms=ms;forecast_date_generation=mob_rmc_generation-1u;forecast_date_service_at(ms);
}
static int forecast_clock_check(u32 ms,int update){
 u32 utc,age=ms-forecast_trust_ms;
 if(!forecast_trust_utc||age>WX_TRUST_MAX_MS||forecast_clock.offset_days!=pref.date_offset_days||!wfc_clock_now(&forecast_clock,ms,&utc)){if(update)forecast_reset_clock();return 0;}
 if(!forecast_resume.rtc_provisional&&mob_rmc_fix&&gps.fix&&ms-mob_rmc_ms<=2500u&&mob_rmc_generation!=forecast_reset_generation){
  long long gps_utc=(long long)mob_rmc_epoch+946684800LL+(long long)pref.date_offset_days*86400LL+(ms-mob_rmc_ms)/1000u;
  long long projected=(long long)forecast_trust_utc+age/1000u;
  if(mob_rmc_epoch==MOB_UNKNOWN||gps_utc<(long long)utc-WFC_CLOCK_TOLERANCE_S||gps_utc>(long long)utc+WFC_CLOCK_TOLERANCE_S||gps_utc<projected-WFC_CLOCK_TOLERANCE_S||gps_utc>projected+WFC_CLOCK_TOLERANCE_S){if(update)forecast_reset_clock();return 0;}
  /* Keep the initial monotonic projection, not a chain of raw GPS jumps.
   * Only renew close agreement; preserve the independent-reference age. */
  if(update&&ms-forecast_clock.ms>=WX_RENEW_MS&&gps_utc>=(long long)utc-3&&gps_utc<=(long long)utc+3&&projected>=WFC_UTC_MIN&&projected<=WFC_UTC_MAX){forecast_clock.utc=(u32)projected;forecast_clock.ms=ms;}
 }
 return 1;
}
static int forecast_clock_current(u32 ms){return forecast_clock_check(ms,1);}

/* Bounded query for current or prospective position. Unsupported variables
 * remain explicitly missing. */
static int forecast_query_at(u32 ms,u32 lookahead_s,s32 lat,s32 lon,struct WxqResult*out){
 u32 utc;*out=(struct WxqResult){0};
 if(forecast_weather_disabled()||!forecast_store_ready||!forecast_live.count||lookahead_s>86400u||!forecast_clock_current(ms)||!wfc_clock_now(&forecast_clock,ms,&utc)||utc>WFC_UTC_MAX-lookahead_s)return 0;
 return h2_query(&forecast_live,utc,utc+lookahead_s,lat,lon,forecast_habitual_allowed(),WXQ_GATED,out);
}
/* Only WFC3, fresh supported rain and visibility, and no contradictory
 * neighbouring categories. Query at entry time, never retrospectively. */
static unsigned pr_forecast_bin(u32 now,u32 ahead,s32 lat,s32 lon){
 struct WxqResult q;u32 mono;
 if(!forecast_monotonic_ms(&mono)||mono-now>2500u||!forecast_query_at(mono,ahead,lat,lon,&q)||(q.valid&24u)!=24u||(q.stale&24u)||q.support_q8[3]<64||q.support_q8[4]<64||q.spread[3]||q.spread[4])return PR_NO_WEATHER;
 return pr_weather_bin(q.value[4],q.value[3]);
}
/* Conservative box bound in the same 100m units as wxq_distance_dm.
 * The chord formula's longitude cosine multiplier is <=1; the sum of
 * unscaled axis chords bounds its Euclidean result, including rounding.
 * Refuse wide/wrapped boxes; no interpolation across the antimeridian. */
static u32 pr_wx_box_bound(s32 lat,s32 lon,const struct PeWxStratum*s){
 if(s->minlat>s->maxlat||s->minlon>s->maxlon||wxq_abs(s->minlat)>9000000u||wxq_abs(s->maxlat)>9000000u||wxq_abs(s->minlon)>18000000u||wxq_abs(s->maxlon)>18000000u)return WXQ_FAR;
 u32 dy0=wxq_abs(lat-s->minlat),dy1=wxq_abs(lat-s->maxlat),dx0=wxq_abs(lon-s->minlon),dx1=wxq_abs(lon-s->maxlon);
 u32 dy=dy0>dy1?dy0:dy1,dx=dx0>dx1?dx0:dx1;
 if(dy>180000u||dx>18000000u)return WXQ_FAR;
 u32 y=(u32)(((uint64_t)wxq_sin((dy+10u)/20u)*1274200u+(1u<<23))>>24);
 u32 x=(u32)(((uint64_t)wxq_sin((dx+10u)/20u)*1274200u+(1u<<23))>>24);
 return x+y;
}
/* Prove constant decoded rain/visibility throughout a single encoded hour
 * and sufficient spatial support for EVERY actual entry location. All
 * dynamic records must agree, including records not near the representative.
 * Within one UTC hour H2 rain is constant, visibility is monotone linear;
 * equal valid endpoint values therefore prove no intermediate change.
 * This is conservative codec evidence, not a claim of uniform real weather.
 * Hazard exposure is still calculated independently, never interpolated here. */
static unsigned pr_forecast_stratum_bin(u32 now,u32 first,u32 last,const struct PeWxStratum*s){
 u32 mono,utc;if(first>last||last>86400u||forecast_weather_disabled()||!forecast_store_ready||!forecast_live.count||forecast_live.count>16||!forecast_monotonic_ms(&mono)||mono-now>2500u||!forecast_clock_current(mono)||!wfc_clock_now(&forecast_clock,mono,&utc)||utc>WFC_UTC_MAX-last)return PR_NO_WEATHER;
 u32 lo=utc+first,hi=utc+last;if((lo-1u)/3600u!=(hi-1u)/3600u)return PR_NO_WEATHER;
 s32 rain=0,vis=0;u32 best=WXQ_FAR,minlead=256,n=0;
 for(u32 i=0;i<forecast_live.count;i++){
  const u8*r=forecast_live.records[i];if(r[24]==2&&!forecast_habitual_allowed())continue;
  s32 lat=(s32)wfc_signed32(wfc_get32(r+4))*10,lon=(s32)wfc_signed32(wfc_get32(r+8))*10;
  struct WxqAnchor a,b;
  if(!h2_anchor(r,utc,lo,lat,lon,forecast_habitual_allowed(),&a)||!h2_anchor(r,utc,hi,lat,lon,forecast_habitual_allowed(),&b)||a.stale||b.stale||(a.valid&24u)!=24u||(b.valid&24u)!=24u||a.value[3]!=b.value[3]||a.value[4]!=b.value[4])return PR_NO_WEATHER;
  if(n&&(rain!=a.value[4]||vis!=a.value[3]))return PR_NO_WEATHER;
  rain=a.value[4];vis=a.value[3];n++;if(b.lead<minlead)minlead=b.lead;
  u32 bound=pr_wx_box_bound(lat,lon,s);if(bound<best)best=bound;
 }
 /* Both fields have identical valid-anchor sets in the proof. The nearest
  * valid anchor is no farther than best, and its lead >= minlead. Visibility
  * has the tighter radius. Therefore both support_q8 values are >=64. */
 struct WxqAnchor worst={0};worst.d=(u16)best;worst.lead=(u16)minlead;
 if(!n||best>2500u||wxq_support(&worst,2500u)<64u)return PR_NO_WEATHER;
 return pr_weather_bin(rain,vis);
}
/* Display-only position: live GPS when available, falling back to the last
 * saved GPS fix on boot/wake so forecasts appear immediately and switch to
 * live GPS as soon as a fix locks. Never used for alerts or learning. */
static int forecast_display_pos(u32 ms,s32*lat,s32*lon,int*is_live){
 if(gps.fix&&mob_rmc_fix&&ms-mob_rmc_ms<=2500u&&mob_rmc_generation!=forecast_reset_generation){
  *lat=gps.lat;*lon=gps.lon;*is_live=1;return 1;
 }
 if(lastfix_valid){*lat=lastfix_lat;*lon=lastfix_lon;*is_live=0;return 1;}
 return 0;
}
static void forecast_query_service_at(u32 ms){
 forecast_resume_at(ms);
 s32 qlat=0,qlon=0;int qlive=0;
 if(forecast_weather_disabled()||!forecast_clock_current(ms)||!forecast_store_ready||!forecast_live.count||!forecast_display_pos(ms,&qlat,&qlon,&qlive)){forecast_invalidate_local();return;}
 if(forecast_local_sampled&&forecast_local_live==qlive&&ms-forecast_local_ms<15000u)return;
 forecast_local_ms=ms;forecast_local_sampled=1;forecast_local_live=qlive;forecast_local_valid=forecast_query_at(ms,0,qlat,qlon,&forecast_local);forecast_panel_dirty=1;
}
/* Use actual precipitation, not poor visibility as a proxy for rain. */
static int dp_weather(u32 now){
 if(!forecast_local_live||!forecast_local_valid||!forecast_local_sampled||
    now-forecast_local_ms>=15000u||forecast_weather_disabled()||!forecast_clock_current(now)||
    !(forecast_local.valid&16u)||(forecast_local.stale&16u)||forecast_local.support_q8[4]<64||
    forecast_local.spread[4]||forecast_local.value[4]<0)return -1;
 return forecast_local.value[4]>0;
}
/* Read the already sampled local result, not a new query in the renderer. */
static int forecast_local_current(u32 ms){
 if(forecast_weather_disabled()||!forecast_store_ready||!forecast_live.count||!forecast_local_valid||!forecast_local_sampled||ms-forecast_local_ms>=15000u||!forecast_clock_current(ms))return 0;
 if(forecast_local_live)return gps.fix&&mob_rmc_fix&&ms-mob_rmc_ms<=2500u&&mob_rmc_generation!=forecast_reset_generation;
 return lastfix_valid;
}
static int forecast_local_condition_at(u32 ms){
 if(!forecast_local_current(ms)||!wxq_ui_field(&forecast_local,6)||forecast_local.spread[6]||forecast_local.value[6]<0||forecast_local.value[6]>7)return -1;
 return (int)forecast_local.value[6];
}
/* Older H2 samples remain displayable inside their original 24-hour
 * horizon. Keep the six-hour freshness gate for alerts and learning. */
static int forecast_display_field(const struct WxqResult*q,unsigned j){
 return j<7&&(q->valid&(1u<<j))&&q->support_q8[j]>=64u;
}
/* Display condition uses the exact nearest valid H2 anchor even across a weather
 * front (wxq_aggregate never blends categorical field 6), keeping Clock Header,
 * Weather Panel hero, and rim tint 100% consistent without falling back to
 * destination-anchored legacy CLP3:W. */
static int forecast_local_display_condition_at(u32 ms){
 if(!forecast_local_current(ms)||!forecast_display_field(&forecast_local,6)||forecast_local.value[6]<0||forecast_local.value[6]>7)return -1;
 return (int)forecast_local.value[6];
}
/* Source-tagged ambient readout for native/Link presentation. A forecast
 * is never injected into car.temp or the legacy cold-driving learner.
 * The existing focus/CAN selector remains authoritative for measured data. */
static int forecast_ambient_temperature_at(u32 ms,int*out_dc){
 if(!out_dc)return WX_TEMP_NONE;
 if(car.tempok&&car_temp_valid(car.temp)){*out_dc=car.temp*10;return WX_TEMP_SENSOR;}
 if(!forecast_local_current(ms)||!forecast_display_field(&forecast_local,0))return WX_TEMP_NONE;
 if(forecast_local.value[0]< -600||forecast_local.value[0]>850)return WX_TEMP_NONE;
 *out_dc=forecast_local.value[0];return WX_TEMP_FORECAST;
}
/* Nominal-route exposure for advisory presentation, no routing effects. */
static int forecast_route_summary_at(u32 ms,u32 budget,struct WxrSummary*out){
 u32 now;struct WxrPlan plan;*out=(struct WxrSummary){0};
 if(forecast_weather_disabled()||!forecast_store_ready||!forecast_live.count||!forecast_clock_current(ms)||!wfc_clock_now(&forecast_clock,ms,&now)||route_status!=R_READY||route_head<0||route_n<=route_head)return 0;
 if(!wxr_plan(route_lat,route_lon,route_seg_cost,(u32)route_n,(u32)route_head,budget,&plan))return 0;
 return wxr_exposure(&forecast_live,now,&plan,forecast_habitual_allowed(),out);
}
/* Bounded scheduler; advisory only, never an ETA or safety guarantee.
 * Head/revision/graph/nominal changes invalidate the previous result;
 * never recompute more than once per 15 s, even on rapid route changes.
 * A stable route refreshes once per minute. Stale GPS invalidates, not zeros. */
static int forecast_route_state_service_at(u32 ms,u32 budget){
 if(forecast_weather_disabled()||!forecast_store_ready||!forecast_live.count||!gps.fix||!mob_rmc_fix||ms-mob_rmc_ms>2500u||mob_rmc_generation==forecast_reset_generation||route_status!=R_READY||route_head<0||route_n<=route_head+1||!budget||budget>WXR_MAX_SAMPLES||!forecast_clock_current(ms)){forecast_invalidate_route();return 0;}
 if(forecast_route_state.revision!=traffic_route_revision||forecast_route_state.graph!=route_data_generation||forecast_route_state.head!=route_head||forecast_route_state.count!=route_n||forecast_route_state.nominal!=route_result_cost||forecast_route_state.budget!=budget)forecast_invalidate_route();
 if(forecast_route_state.attempted){u32 age=ms-forecast_route_state.attempt_ms;if(age<WX_ROUTE_SAMPLE_MIN_MS)return forecast_route_state.valid;if(forecast_route_state.valid&&age<WX_ROUTE_SAMPLE_PERIOD_MS)return 1;}
 forecast_route_state.valid=0;forecast_route_state.attempted=1;forecast_route_state.attempt_ms=ms;
 forecast_route_state.revision=traffic_route_revision;forecast_route_state.graph=route_data_generation;forecast_route_state.head=route_head;forecast_route_state.count=route_n;forecast_route_state.nominal=route_result_cost;forecast_route_state.budget=budget;
 int profile=pref.debug&&ni_history_enabled();u32 started=profile?s_now_ms():0;
 forecast_route_state.valid=forecast_route_summary_at(ms,budget,&forecast_route_state.summary);
 forecast_panel_dirty=1;
 if(profile){ld_inc(LD_wx_route_runs);ld_timing(LD_wx_route_ms,LD_wx_route_max_ms,started,s_now_ms());}
 return forecast_route_state.valid;
}
/* Snapshot accessor for the UI. Check again at consumption, including
 * route replacement between service and draw. No cached outlook is reused
 * for a new trip, paused route or draft itinerary. */
enum WxOutlookGate {WX_GATE_OK,WX_GATE_DISABLED,WX_GATE_CACHE,WX_GATE_TRIP,WX_GATE_ROUTE,WX_GATE_FIX,WX_GATE_RESET,WX_GATE_LEASE,WX_GATE_IDENTITY,WX_GATE_CLOCK,WX_GATE_SUPPORT};
static enum WxOutlookGate forecast_route_outlook_gate(u32 ms,int update){
 if(forecast_weather_disabled())return WX_GATE_DISABLED;
 if(!forecast_store_ready||!forecast_live.count)return WX_GATE_CACHE;
 if(!trip.active||trip.paused||trip_draft_valid||trip_preview_replaced_route)return WX_GATE_TRIP;
 if(route_status!=R_READY)return WX_GATE_ROUTE;
 if(!gps.fix||!mob_rmc_fix||ms-mob_rmc_ms>2500u)return WX_GATE_FIX;
 if(mob_rmc_generation==forecast_reset_generation)return WX_GATE_RESET;
 if(!forecast_route_state.valid||ms-forecast_route_state.attempt_ms>=WX_ROUTE_SAMPLE_PERIOD_MS)return WX_GATE_LEASE;
 if(forecast_route_state.revision!=traffic_route_revision||forecast_route_state.graph!=route_data_generation||forecast_route_state.head!=route_head||forecast_route_state.count!=route_n||forecast_route_state.nominal!=route_result_cost)return WX_GATE_IDENTITY;
 if(!forecast_clock_check(ms,update))return WX_GATE_CLOCK;
 if(!forecast_route_state.summary.total_ds||!forecast_route_state.summary.samples)return WX_GATE_SUPPORT;
 return WX_GATE_OK;
}
static enum WxOutlookGate forecast_route_outlook_reason(u32 ms){return forecast_route_outlook_gate(ms,0);}
static int forecast_route_outlook_at(u32 ms,struct WxrSummary*out){
 *out=(struct WxrSummary){0};enum WxOutlookGate reason=forecast_route_outlook_gate(ms,1);
 if(reason!=WX_GATE_OK&&reason!=WX_GATE_SUPPORT)return 0;
 *out=forecast_route_state.summary;return reason==WX_GATE_OK;
}
/* 12 bytes: version, format (0 if unavailable), flags, counts by bank,
 * usable counts, rain coverage (255 unknown), oldest/newest age minutes.
 * No coordinates or fingerprints; caller sends only with weather enabled. */
static void forecast_inventory_summary_mode(u8 out[12],u32 ms,int update){
 for(unsigned i=0;i<12;i++)out[i]=0;out[0]=1;out[7]=255;out[8]=out[9]=out[10]=out[11]=255;
 if(forecast_weather_disabled())return;
 u32 utc=0,oldest=0,newest=65535;int trusted=forecast_clock_check(ms,update)&&wfc_clock_now(&forecast_clock,ms,&utc);
 int ready=forecast_store_ready,habit=forecast_habitual_allowed();
 out[1]=ready?3:0;out[2]=(ready?1:0)|(trusted?2:0)|((trip.active&&!trip.paused&&!trip_draft_valid&&route_status==R_READY)?4:0)|(habit?8:0);
 if(ready)for(u32 i=0;i<forecast_live.count;i++){
  const u8*r=forecast_live.records[i];int h=r[24]==2;if(h&&!habit)continue;out[3+h]++;
  if(trusted&&wxb_usable(r,utc)){out[5+h]++;u32 age=udiv32(utc-wfc_get32(r+12),60);if(age>65534)age=65534;if(age>oldest)oldest=age;if(age<newest)newest=age;}
 }
 if(newest!=65535){out[8]=(u8)newest;out[9]=(u8)(newest>>8);out[10]=(u8)oldest;out[11]=(u8)(oldest>>8);}
 struct WxrSummary w;if(update?forecast_route_outlook_at(ms,&w):forecast_route_outlook_reason(ms)==WX_GATE_OK){if(!update)w=forecast_route_state.summary;out[7]=(u8)udiv32(w.rain_support_ds*100u,w.total_ds);}
}
static void forecast_inventory_summary(u8 out[12],u32 ms){forecast_inventory_summary_mode(out,ms,1);}
/* Lightweight cached destination/stop arrival weather lookup for MAP bar,
 * Trip drawer, and Weather Panel. Bounded to 6 slots and invalidated whenever
 * the forecast bank, clock, or 5-minute horizon bucket moves. */
/* Compare in UTC at the forecast location, independent of the car's
 * time zone. The forecast clock includes the GPS date correction. */
static u8 forecast_glyph(u8 cond,u32 ms,u32 ahead,s32 lat,s32 lon){
 if(cond!=0)return cond;
 u32 utc;
 if(!wfc_clock_now(&forecast_clock,ms,&utc)||ahead>WFC_UTC_MAX-utc)return cond;
 utc+=ahead;
 int dawn=-1,dusk=-1;
 int status=clio_solar_times(clio_date_doy(utc-946684800u),lat,lon,0,&dawn,&dusk);
 if(status==SOLAR_ALWAYS_NIGHT||
    (status==SOLAR_OK&&clio_schedule_night((int)(utc%86400u/60u),dawn,dusk)==1))return LW_ICON_MOON;
 return cond;
}
static int forecast_arrival_at(u32 ms,s32 lat,s32 lon,u32 eta_s,u8*out_cond,int*out_temp_dc){
 if(out_cond)*out_cond=255;if(out_temp_dc)*out_temp_dc=0;
 u32 utc=0;
 if(forecast_weather_disabled()||!forecast_store_ready||!forecast_live.count||eta_s>86400u||!forecast_clock_check(ms,0)||!wfc_clock_now(&forecast_clock,ms,&utc)||utc>WFC_UTC_MAX-eta_s)return 0;
 u32 eta_b=eta_s/300u,utc_b=utc/300u;
 for(int i=0;i<6;i++){
  const struct ForecastArrivalCache*e=&forecast_arr_cache[i];
  if(e->valid&&e->gen==pr_wx_generation&&e->lat==lat&&e->lon==lon&&e->eta_bucket==eta_b&&e->utc_bucket==utc_b){
   if(!e->has_temp&&e->cond>7)return 0;
   if(out_cond)*out_cond=e->cond;
   if(out_temp_dc)*out_temp_dc=(int)e->temp_dc;
   return e->has_temp?2:1;
  }
 }
 struct WxqResult q={0};
 int ok=h2_query(&forecast_live,utc,utc+eta_s,lat,lon,forecast_habitual_allowed(),WXQ_GATED,&q);
 struct ForecastArrivalCache entry={0};
 entry.valid=1;entry.cond=255;entry.lat=lat;entry.lon=lon;entry.eta_bucket=eta_b;entry.utc_bucket=utc_b;entry.gen=pr_wx_generation;
 if(ok){
  if((q.valid&(1u<<6))&&!(q.stale&(1u<<6))&&q.support_q8[6]>=32u&&q.value[6]>=0&&q.value[6]<=7)entry.cond=(u8)q.value[6];
  if((q.valid&(1u<<0))&&!(q.stale&(1u<<0))&&q.support_q8[0]>=32u&&q.value[0]>=-600&&q.value[0]<=850){entry.has_temp=1;entry.temp_dc=(s16)q.value[0];}
 }
 forecast_arr_cache[forecast_arr_cursor++%6u]=entry;
 if(!entry.has_temp&&entry.cond>7)return 0;
 if(out_cond)*out_cond=entry.cond;
 if(out_temp_dc)*out_temp_dc=(int)entry.temp_dc;
 return entry.has_temp?2:1;
}
static void forecast_format_eta_short(char*b,unsigned cap,u32 ds){
 if(ds<600u){appendstr(b,cap,ui_tr("Now"));return;}
 u32 m=udiv32(ds+300u,600u);
 appendstr(b,cap,"~");
 if(m>=60u){append_int(b,cap,(int)(m/60u));appendstr(b,cap,"h");if(m%60u){appendstr(b,cap," ");append_int(b,cap,(int)(m%60u));appendstr(b,cap,"m");}}
 else{append_int(b,cap,(int)m);appendstr(b,cap,"m");}
}
static u32 forecast_panel_state_key(u32 ms){
 u32 k=(u32)(forecast_weather_disabled()?1:0)|((u32)(pref.units&3u)<<1)|((u32)(trip.active?1:0)<<3)|
       ((u32)(trip.paused?1:0)<<4)|((u32)(route_status==R_READY?1:0)<<5)|
       ((u32)(forecast_local_valid?1:0)<<6)|((u32)(forecast_route_state.valid?1:0)<<7)|
       ((u32)(lw_valid(ms)?1:0)<<8)|((u32)(car.tempok?1:0)<<9)|
       ((u32)(trip.count&15u)<<10)|((u32)(trip.active_idx&15u)<<14);
 if(trip.active&&trip.count>0&&trip.count<=TRIP_MAX_TARGETS){
  int last=trip.count-1;
  if(last>trip.active_idx)k|=((u32)(trip_legs[last].status&3u)<<18);
  k^=((u32)trip.target[last].lat*31u+(u32)trip.target[last].lon)<<20;
 }
 if(lw_valid(ms))k^=((u32)lw_cond()<<22)^((u32)(lw_temp_c()&255)<<24);
 if(car.tempok)k^=(u32)(car.temp&255)<<24;
 k^=(u32)route_result_cost^(pr_wx_generation<<16);
 return k;
}
static void forecast_panel_refresh_at(u32 ms){
 struct ForecastPanelSnapshot next={0};
 next.cond=255;next.dest_cond=255;
 if(forecast_weather_disabled()){
  next.state=WX_PANEL_OFF;
 }else{
  int have_local=0;
  if(forecast_local_current(ms)){
   int cond=forecast_local_display_condition_at(ms);
   int dc=0,tsrc=forecast_ambient_temperature_at(ms,&dc);
   if(cond>=0||tsrc!=WX_TEMP_NONE){
    have_local=1;
    u32 utc;
    if(forecast_local.fetched_utc&&wfc_clock_now(&forecast_clock,ms,&utc)&&utc>=forecast_local.fetched_utc){
     next.age_min=(u16)udiv32(utc-forecast_local.fetched_utc,60u);next.has_age=1;
     next.aged=forecast_local.stale!=0||utc-forecast_local.fetched_utc>WFC_FRESH_S;
    }
    next.state=WX_PANEL_OK;
    if(cond>=0)next.cond=(u8)cond;
    if(tsrc!=WX_TEMP_NONE){next.has_temp=1;next.temp_dc=(s16)dc;next.temp_from_sensor=(tsrc==WX_TEMP_SENSOR);}
    int wind=-1,gust=-1;
    if(forecast_display_field(&forecast_local,1)&&forecast_local.value[1]>=0&&forecast_local.value[1]<=400)wind=forecast_local.value[1];
    if(forecast_display_field(&forecast_local,2)&&forecast_local.value[2]>=0&&forecast_local.value[2]<=400)gust=forecast_local.value[2];
    if(gust>=40&&(wind<0||gust>=wind+12)){next.has_wind=1;next.wind_kmh=(u16)gust;next.wind_is_gust=1;}
    else if(wind>=0){next.has_wind=1;next.wind_kmh=(u16)wind;next.wind_is_gust=0;}
    if(forecast_display_field(&forecast_local,3)&&forecast_local.value[3]>=0&&forecast_local.value[3]<=655350){next.has_vis=1;next.vis_10m=(u16)(forecast_local.value[3]/10);}
    if(forecast_display_field(&forecast_local,5)&&forecast_local.value[5]>=0&&forecast_local.value[5]<=100){next.has_pop=1;next.pop_pct=(u8)forecast_local.value[5];}
    static const u32 ahead_s[6]={3600u,7200u,10800u,14400u,18000u,21600u};
    s32 qlat=0,qlon=0;int qlive=0;
    if(forecast_display_pos(ms,&qlat,&qlon,&qlive))for(int i=0;i<6;i++){
     struct WxqResult q={0};
     if(!forecast_query_at(ms,ahead_s[i],qlat,qlon,&q))continue;
     int sc=(forecast_display_field(&q,6)&&q.value[6]>=0&&q.value[6]<=7)?(int)q.value[6]:-1;
     /* Refine coarse 3-hour condition knots with exact hourly rain/fog/hazard knots. */
     u32 ak=wxr_adverse_sample(&q);
     if(ak!=WXR_NONE&&ak!=WXR_WIND){
      u8 hc=wxr_kind_to_cond(ak);
      if(sc<0||sc<=1)sc=(int)hc;
     }
     int st=(forecast_display_field(&q,0)&&q.value[0]>=-600&&q.value[0]<=850);
     if(sc>=0||st){
      next.slot[i].valid=1;
      next.slot[i].cond=sc>=0?(u8)sc:255;
      next.slot[i].moon=forecast_glyph(next.slot[i].cond,ms,ahead_s[i],qlat,qlon)==LW_ICON_MOON;
      if(st){next.slot[i].has_temp=1;next.slot[i].temp_dc=(s16)q.value[0];}
     }
    }
   }
  }
  /* Always populate route outlook & destination arrival weather when navigating
   * with fresh H2 data, even if local origin H2 is unavailable or future legs are
   * still calculating (fall back cleanly to the active leg target). */
  if(trip.active&&!trip.paused&&route_status==R_READY&&trip.count>trip.active_idx){
   next.has_route=1;
   struct WxrSummary w={0};
   if(forecast_route_outlook_at(ms,&w)){
    next.has_route_support=w.rain_support_ds>0||w.outlook_kind!=WXR_NONE;
    next.outlook_kind=w.outlook_kind;next.outlook_ds=w.outlook_ds;
   }
   int d_idx=trip.count-1;
   int personal=0;u32 tot_ds=route_prediction_stop_cost(d_idx,ms,&personal);
   if(tot_ds==ROUTE_INF&&d_idx!=trip.active_idx){
    d_idx=trip.active_idx;
    tot_ds=route_prediction_stop_cost(d_idx,ms,&personal);
   }
   if(tot_ds!=ROUTE_INF){
    u8 dcond=255;int dtemp=0;
    int dr=forecast_arrival_at(ms,trip.target[d_idx].lat,trip.target[d_idx].lon,udiv32(tot_ds,10u),&dcond,&dtemp);
    if(dr){next.has_dest=1;next.dest_cond=dcond;next.dest_has_temp=(dr==2);next.dest_temp_dc=(s16)dtemp;}
   }
  }
  if(!have_local){
   if(lw_valid(ms)){
    next.state=WX_PANEL_OK;
    next.has_age=1;next.age_min=(u16)lw_age_minutes(ms);
    next.cond=lw_cond();
    next.has_temp=1;next.temp_dc=(s16)(lw_temp_c()*10);
   }else if(next.has_dest||next.has_route_support){
    next.state=WX_PANEL_OK;
    if(next.has_dest&&next.dest_cond<=7)next.cond=next.dest_cond;
    else if(next.outlook_kind)next.cond=wxr_kind_to_cond(next.outlook_kind);
    if(next.has_dest&&next.dest_has_temp){next.has_temp=1;next.temp_dc=next.dest_temp_dc;}
   }else if(forecast_live.count>0){
    next.state=(forecast_resume.origin&&!forecast_resume.rtc_provisional)||(forecast_clock_check(ms,0)&&!forecast_local_sampled)?WX_PANEL_GPS:WX_PANEL_EXPIRED;
   }else{
    next.state=WX_PANEL_EMPTY;
   }
  }
 }
 next.serial=forecast_panel.serial;
 int slot_changed=0;
 for(int i=0;i<6;i++){
  if(next.slot[i].moon!=forecast_panel.slot[i].moon||next.slot[i].valid!=forecast_panel.slot[i].valid||next.slot[i].cond!=forecast_panel.slot[i].cond||
     next.slot[i].temp_dc!=forecast_panel.slot[i].temp_dc){slot_changed=1;break;}
 }
 if(slot_changed||next.has_age!=forecast_panel.has_age||next.age_min!=forecast_panel.age_min||next.aged!=forecast_panel.aged||next.state!=forecast_panel.state||next.cond!=forecast_panel.cond||next.has_temp!=forecast_panel.has_temp||
    next.temp_dc!=forecast_panel.temp_dc||next.wind_kmh!=forecast_panel.wind_kmh||next.vis_10m!=forecast_panel.vis_10m||
    next.pop_pct!=forecast_panel.pop_pct||next.has_route!=forecast_panel.has_route||next.outlook_kind!=forecast_panel.outlook_kind||
    next.outlook_ds/600u!=forecast_panel.outlook_ds/600u||next.has_dest!=forecast_panel.has_dest||
    next.dest_cond!=forecast_panel.dest_cond||next.dest_temp_dc!=forecast_panel.dest_temp_dc){
  next.serial++;
 }
 forecast_panel=next;
 forecast_panel_dirty=0;
 forecast_panel_ms=ms;
 forecast_panel_key=forecast_panel_state_key(ms);
}
static const struct ForecastPanelSnapshot* forecast_panel_snapshot(u32 ms){
 if(forecast_panel_dirty||ms-forecast_panel_ms>=15000u||forecast_panel_state_key(ms)!=forecast_panel_key)forecast_panel_refresh_at(ms);
 return &forecast_panel;
}
static void forecast_format_alert(char*out,unsigned cap,u32 kind,u32 ahead_ds,u16 vis_10m,u16 gust_kmh,int expected_style){
 out[0]=0;
 const char*base="";
 switch(kind){
 case WXR_ICE:base=ui_tr("Ice risk ahead");break;
 case WXR_SNOW:base=ui_tr("Snow on road");break;
 case WXR_STORM:base=ui_tr("Severe storm");break;
 case WXR_FOG:base=ui_tr("Dense fog");break;
 case WXR_HEAVY_RAIN:base=ui_tr("Heavy rain");break;
 case WXR_WIND:base=ui_tr("High crosswinds");break;
 case WXR_RAIN:base=ui_tr(expected_style?"Rain expected":"Rain ahead");break;
 default:return;
 }
 copystr(out,cap,base);
 if(kind==WXR_FOG&&vis_10m>0&&vis_10m<100u){
  appendstr(out,cap," - ");
  u32 m=(u32)vis_10m*10u;
  if(display_imperial()){u32 yd=udiv32(m*1094u+500u,1000u);yd=((yd+25u)/50u)*50u;if(yd<50u)yd=50u;append_int(out,cap,(int)yd);appendstr(out,cap," yd");}
  else{u32 rm=((m+25u)/50u)*50u;if(rm<50u)rm=50u;append_int(out,cap,(int)rm);appendstr(out,cap," m");}
 }else if(kind==WXR_WIND&&gust_kmh>=35u){
  appendstr(out,cap," - ");
  if(display_imperial()){append_int(out,cap,(int)udiv32((u32)gust_kmh*621u+500u,1000u));appendstr(out,cap," mph");}
  else{append_int(out,cap,(int)gust_kmh);appendstr(out,cap," km/h");}
 }else if(ahead_ds>=600u){
  appendstr(out,cap," ");
  forecast_format_eta_short(out,cap,ahead_ds);
 }
}
/* Proactive H2 on-road weather alerts (20-min cooldown per hazard via lw_trigger_h2_banner). */
static void forecast_alert_service_at(u32 ms){
 if(forecast_weather_disabled()||!gps.fix||screen!=SCR_MAP||freecam||rp_active||modal!=MOD_NONE||ts_active)return;
 u32 now=hud_now_ms();
 if(trip.active&&!trip.paused&&route_status==R_READY){
  struct WxrSummary w={0};
  if(forecast_route_outlook_at(ms,&w)&&w.outlook_kind!=WXR_NONE&&w.outlook_ds<=12000u){
   char line[96];
   forecast_format_alert(line,sizeof(line),w.outlook_kind,w.outlook_ds,w.outlook_vis_10m,w.outlook_gust_kmh,0);
   if(line[0])(void)lw_trigger_h2_banner(wxr_kind_to_cond(w.outlook_kind),(u8)w.outlook_kind,line,now);
  }
  return;
 }
 if(!forecast_local_current(ms))return;
 /* Unguided: alert on severe current hazard or imminent deterioration within 60 min. */
 u32 local_kind=wxr_adverse_sample(&forecast_local);
 if(local_kind==WXR_ICE||local_kind==WXR_SNOW||local_kind==WXR_STORM||local_kind==WXR_FOG||local_kind==WXR_WIND){
  u16 vis=(wxq_ui_field(&forecast_local,3)&&forecast_local.value[3]>=0&&forecast_local.value[3]<=655350)?(u16)(forecast_local.value[3]/10):0;
  u16 gust=(wxq_ui_field(&forecast_local,2)&&forecast_local.value[2]>=0&&forecast_local.value[2]<=65535)?(u16)forecast_local.value[2]:0;
  char line[96];
  forecast_format_alert(line,sizeof(line),local_kind,0,vis,gust,0);
  if(line[0])(void)lw_trigger_h2_banner(wxr_kind_to_cond(local_kind),(u8)local_kind,line,now);
  return;
 }
 int cur_cond=forecast_local_condition_at(ms);
 if(cur_cond==0||cur_cond==1){
  static const u32 look[2]={1800u,3600u};
  for(int i=0;i<2;i++){
   struct WxqResult q={0};
   if(!forecast_query_at(ms,look[i],gps.lat,gps.lon,&q))continue;
   u32 kind=wxr_adverse_sample(&q);
   if(!kind)continue;
   u16 vis=(wxq_ui_field(&q,3)&&q.value[3]>=0&&q.value[3]<=655350)?(u16)(q.value[3]/10):0;
   u16 gust=(wxq_ui_field(&q,2)&&q.value[2]>=0&&q.value[2]<=65535)?(u16)q.value[2]:0;
   char line[96];
   forecast_format_alert(line,sizeof(line),kind,look[i]*10u,vis,gust,1);
   if(line[0])(void)lw_trigger_h2_banner(wxr_kind_to_cond(kind),(u8)kind,line,now);
   break;
  }
 }
}
static void forecast_query_service(void){u32 ms;if(forecast_monotonic_ms(&ms)){
 forecast_query_service_at(ms);
 forecast_route_state_service_at(ms,32);
 forecast_panel_refresh_at(ms);
 forecast_alert_service_at(ms);
 }else forecast_reset_clock();}
/* Preference changes are independent of GPS, cache format and history.
 * A failed disable stays disabled in RAM; a failed enable stays fail-closed.
 * The existing prefs writer retries dirty state. Never ACK a failed save. */
static int forecast_set_enabled(int enabled){
 int old=pref.weather_off,off=!enabled,ok=1;
 int habit_ok=!off||forecast_habitual_revoke();
 if(habit_ok&&old==off&&!prefs_dirty&&!a7_purge_pending&&!state_marker(A7_REVOKE))return 1;
 if(old!=off||a7_purge_pending||state_marker(A7_REVOKE)){
  qr_privacy_invalidate();
  ok=pr_weather_revoke();if(!dp_forget_weather())ok=0;predictive_receipt_clear();
  forecast_reset_session();lw_reset();lw_dismiss_banner();render_background_dirty=1;
 }
 /* Do not re-enable against an outstanding weather deletion. */
 pref.weather_off=off||!ok;
 prefs_mark_dirty();save_prefs();
 if(!prefs_last_write_ok&&enabled&&old){pref.weather_off=1;prefs_mark_dirty();return 0;}
 return habit_ok&&ok&&prefs_last_write_ok;
}
static int forecast_dispatch(char sub,u32 a,u32 c,const char*text,u32 ms){
 if(sub=='L'){
  habitual_grant=0;
  if(!forecast_habitual_set(1))return 0;
  habitual_grant=(u32)pref.habitual_epoch;habitual_grant_ms=ms;return 1;
 }
 /* Explicit tracked Link preference. No location data rides this command. */
 if(sub=='Y')return gps.mph10<50&&forecast_habitual_set(1);
 if(sub=='H'){habitual_grant=0;if(!forecast_habitual_allowed()||a!=(u32)pref.habitual_epoch)return 0;habitual_grant=a;habitual_grant_ms=ms;return 1;}
 if(sub=='Z'){if(!forecast_store_ready)habitual_purge_pending=habitual_blocked=1;return forecast_habitual_revoke();}
 if(sub=='Q')return a<=1u&&a==(u32)!pref.weather_off;
 if(sub=='S'){
  if(a>3u)return 0;
  int expected=(int)(a>>1),desired=(int)(a&1u),current=!pref.weather_off;
  if(current!=expected&&current!=desired)return 0;
  return forecast_set_enabled(desired);
 }
 if(sub=='P')return a==3; /* Only H2 is supported. */
 if(sub=='T'){wx_transfer_reset(&forecast_rx);forecast_date_ref=0;int ok=forecast_clock_bind(a,ms);if(!ok)forecast_reset_clock();return ok;}
 if(sub=='x'){ /* Explicit local clear request, even when stored data invalid. */
  forecast_reset_session();forecast_candidate.count=0;int ok=forecast_publish();wx_transfer_reset(&forecast_rx);return ok;
 }
 if(pref.weather_off)return 0;
 if(!forecast_store_ready)return 0;
 if(sub=='k')return 1;
 if(sub=='j')return forecast_habitual_allowed()&&forecast_habit_commit_batch&&a==forecast_habit_commit_batch&&c==forecast_habit_commit_crc&&forecast_habit_commit_epoch==(u32)pref.habitual_epoch;
 if(sub=='i'){
  /* Confirm dynamic inventory only; habitual data never enters phone memo. */
  wx_transfer_reset(&forecast_rx);
  if(!h2_bank_revoke(&forecast_live,&forecast_candidate))return 0;
  u32 n=wfc3_encode(&forecast_candidate,forecast_rx.bytes,WX_SNAPSHOT_MAX);
  return n==c&&n&&wfc_get32(forecast_rx.bytes+12)==a;
 }
 if(sub!='b'&&sub!='r'&&sub!='u'&&sub!='d'&&sub!='e')return 0;
 if(forecast_readonly||forecast_resume.origin)return 0;
 if(!forecast_clock_current(ms)){forecast_reset_session();return 0;}
 if(sub=='b'||sub=='r'||sub=='u'){
  int replace=sub=='u'?2:sub=='r';
  if(wx_transfer_current(&forecast_rx,a,ms)&&replace!=forecast_replace)return 0;
  if(!wx_transfer_begin(&forecast_rx,a,c,ms))return 0;
  forecast_replace=replace;return 1;
 }
 if(sub=='d')return wx_transfer_data_text(&forecast_rx,a,c,text,slen(text),ms);
 if(sub=='e'){
   if(!wx_transfer_current(&forecast_rx,a,ms))return 0;
   int habits=forecast_habitual_allowed(),has_h=0,has_d=0;
   if(!wfc3_snapshot_valid(forecast_rx.bytes,forecast_rx.length)){wx_transfer_reset(&forecast_rx);return 0;}
   for(u32 i=0;i<forecast_rx.bytes[5];i++){if(forecast_rx.bytes[16+i*92+24]==2)has_h=1;else has_d=1;}
   if(has_h&&(!habits||has_d||forecast_replace||habitual_grant!=(u32)pref.habitual_epoch||ms-habitual_grant_ms>180000u)){wx_transfer_reset(&forecast_rx);return 0;}
   u32 submitted_crc=wfc_get32(forecast_rx.bytes+12);
   if(has_h){habitual_grant=0;forecast_habit_receipt_clear();} /* one committed transfer per positive grant */
   int ok=h2_prepare(&forecast_rx,a,ms,&forecast_clock,habits,forecast_replace,&forecast_live,&forecast_candidate)==WXB_OK;
   if(ok&&(forecast_live.count!=forecast_candidate.count||!wfc_equal((const u8*)forecast_live.records,(const u8*)forecast_candidate.records,forecast_live.count*WX_RECORD)))ok=forecast_publish();
   if(ok&&forecast_live.count)ok=forecast_checkpoint(ms);
   if(ok&&has_h){forecast_habit_commit_batch=a;forecast_habit_commit_crc=submitted_crc;forecast_habit_commit_epoch=(u32)pref.habitual_epoch;}
   wx_transfer_reset(&forecast_rx);return ok;
 }
 return 0;
}
#endif
