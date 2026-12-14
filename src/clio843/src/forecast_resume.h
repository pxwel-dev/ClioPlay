/* Persist only the verified UTC interval, GPS correction and cache identity.
 * Never reuse a monotonic tick across boots. A restored clock is read-only
 * until a new Link time exchange authorises incoming forecast transfers. */
#define WX_CLOCK_PATH STATE_DIR "/wx2.clk"
#define WX_CLOCK_TMP STATE_DIR "/wx2.ctmp"
static u32 forecast_cache_crc;
static int forecast_readonly;
static struct {
 u32 origin,floor,first,first_ms,generation;
 int days;
} forecast_resume;

static int forecast_checkpoint(u32 ms){
 u32 utc;
 if(!forecast_store_ready||!forecast_live.count||forecast_weather_disabled()||
    !forecast_trust_utc||ms-forecast_trust_ms>WX_TRUST_MAX_MS||
    forecast_clock.offset_days!=pref.date_offset_days||
    !wfc_clock_now(&forecast_clock,ms,&utc)||utc<forecast_trust_utc)return 0;
 u8 b[24]={'W','X','C','1'};
 wfc_put32(b+4,forecast_trust_utc);
 wfc_put32(b+8,utc);
 wfc_put32(b+16,(u32)forecast_clock.offset_days);
 wfc_put32(b+20,forecast_cache_crc);
 wfc_put32(b+12,wfc_crc(b,sizeof(b)));
 int ok=state_write_file(WX_CLOCK_TMP,b,sizeof(b));
 if(ok<0)return 0;
 if(!ok||s_rename(WX_CLOCK_TMP,WX_CLOCK_PATH)!=0){s_unlink(WX_CLOCK_TMP);return 0;}
 return state_sync_dir();
}

static void forecast_resume_load(void){
 forecast_resume.origin=forecast_resume.first=0;
 if(!forecast_store_ready||!forecast_live.count||pref.weather_off)return;
 long fd=s_open(WX_CLOCK_PATH,O_RDONLY_,0);
 if(fd<0)return;
 u8 b[25];
 long n=s_read(fd,b,sizeof(b));
 if(s_close(fd)!=0||n!=24||!wfc_equal(b,(const u8*)"WXC1",4)||
    wfc_get32(b+12)!=wfc_crc(b,24)||wfc_get32(b+20)!=forecast_cache_crc||
    wfc_signed32(wfc_get32(b+16))!=pref.date_offset_days)return;
 u32 start=wfc_get32(b+4),floor=wfc_get32(b+8);
 if(!wfc_utc_valid(start)||!wfc_utc_valid(floor)||floor-start>WFC_MAX_AGE_S)return;
 forecast_resume.origin=start;forecast_resume.floor=floor;
 forecast_resume.days=pref.date_offset_days;
 forecast_resume.generation=mob_rmc_generation;
}

/* Require two distinct, advancing post-wake fixes at the saved offset.
 * Backdate the original trust window by elapsed UTC, including powered-off
 * time. Neither the file timestamp nor the forecast issues set the clock. */
static void forecast_resume_at(u32 ms){
 if(!forecast_resume.origin||forecast_weather_disabled()||!forecast_store_ready||
    !forecast_live.count||forecast_resume.generation==mob_rmc_generation)return;
 forecast_resume.generation=mob_rmc_generation;
 if(!gps.fix||!mob_rmc_fix||mob_rmc_epoch>CLIO_DATE_MAX||ms-mob_rmc_ms>2500u){
  forecast_resume.first=0;return;
 }
 long long fix=(long long)mob_rmc_epoch+CLIO_DATE_UNIX_BASE+(long long)pref.date_offset_days*86400LL;
 if(pref.date_offset_days!=forecast_resume.days||fix<WFC_UTC_MIN||fix>WFC_UTC_MAX){
  forecast_resume.origin=0;return;
 }
 u32 first=forecast_resume.first,elapsed=mob_rmc_ms-forecast_resume.first_ms;
 forecast_resume.first=(u32)fix;forecast_resume.first_ms=mob_rmc_ms;
 if(!first||elapsed>3500u||fix<=first||fix-first>elapsed/1000u+1u||fix-first+1u<elapsed/1000u)return;
 u32 start=forecast_resume.origin;
 forecast_resume.origin=0;forecast_panel_dirty=1;
 if(fix<forecast_resume.floor||fix-start>WFC_MAX_AGE_S)return;
 forecast_clock=(struct WfcClock){(u32)fix,mob_rmc_ms,pref.date_offset_days,1};
 forecast_trust_utc=start;forecast_trust_ms=mob_rmc_ms-((u32)fix-start)*1000u;
 forecast_readonly=1;
 pr_wx_generation++;pr_wx_entry.valid=0;
 forecast_invalidate_local();forecast_invalidate_route();
}
