/* Persist only the verified UTC interval, GPS correction, hardware RTC anchor
 * and cache identity. Never reuse a monotonic tick across boots. A restored
 * clock is read-only until a new Link time exchange authorises incoming
 * forecast transfers, and is corroborated as soon as live GPS fixes arrive. */
#define WX_CLOCK_PATH STATE_DIR "/wx2.clk"
#define WX_CLOCK_TMP STATE_DIR "/wxc.tmp"
static u32 forecast_cache_crc;
static int forecast_readonly;
static struct {
 u32 origin,floor,first,first_ms,generation;
 int days,rtc_provisional;
} forecast_resume;

#ifdef HOST_TEST
static int forecast_rtc_override;
static u32 forecast_rtc_override_sec;
static int forecast_rtc_unavailable;
#endif
static int forecast_rtc_leap(int y){return (y%4==0&&y%100!=0)||(y%400==0);}
static int forecast_rtc_dim(int y,int m){
 static const u8 md[12]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(m<0||m>11)return 31;
 return (m==1&&forecast_rtc_leap(y))?29:(int)md[m];
}
/* Hardware RTC epoch seconds (relative delta works even when the head unit's
 * RTC base epoch is year 2000). Falls back to gettimeofday() if /dev/rtc is busy. */
static int forecast_rtc_now(u32*out){
 if(!out)return 0;
#ifdef HOST_TEST
 if(forecast_rtc_unavailable)return 0;
 if(forecast_rtc_override){*out=forecast_rtc_override_sec;return 1;}
 time_t t=time(0);
 if(t==(time_t)-1||t<=0)return 0;
 *out=(u32)t;return 1;
#else
 struct {int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst;} rt={0};
 long fd=s_open("/dev/rtc",O_RDONLY_,0);
 if(fd>=0){
  long rc=s_ioctl((int)fd,0x80247009u,(long)&rt);
  s_close((int)fd);
  if(rc>=0&&rt.tm_year>=70&&rt.tm_year<=205&&rt.tm_mon>=0&&rt.tm_mon<=11&&
     rt.tm_mday>=1&&rt.tm_mday<=forecast_rtc_dim(1900+rt.tm_year,rt.tm_mon)&&
     rt.tm_hour>=0&&rt.tm_hour<=23&&rt.tm_min>=0&&rt.tm_min<=59&&rt.tm_sec>=0&&rt.tm_sec<=60){
   int fy=1900+rt.tm_year;u32 days=0;
   for(int y=1970;y<fy;y++)days+=forecast_rtc_leap(y)?366u:365u;
   for(int m=0;m<rt.tm_mon;m++)days+=(u32)forecast_rtc_dim(fy,m);
   days+=(u32)(rt.tm_mday-1);
   u32 sec=(u32)(rt.tm_sec>59?59:rt.tm_sec);
   *out=days*86400u+(u32)rt.tm_hour*3600u+(u32)rt.tm_min*60u+sec;
   if(*out)return 1;
  }
 }
 struct ktv v;
 if(sc2(78,(long)&v,0)>=0&&v.sec>0){*out=(u32)v.sec;return 1;}
 return 0;
#endif
}

static int forecast_checkpoint(u32 ms){
 u32 utc,rtc=0;
 if(forecast_resume.rtc_provisional||!forecast_store_ready||!forecast_live.count||
    forecast_weather_disabled()||!forecast_trust_utc||ms-forecast_trust_ms>WX_TRUST_MAX_MS||
    forecast_clock.offset_days!=pref.date_offset_days||
    !wfc_clock_now(&forecast_clock,ms,&utc)||utc<forecast_trust_utc)return 0;
 (void)forecast_rtc_now(&rtc);
 u8 b[28]={'W','X','C','2'};
 wfc_put32(b+4,forecast_trust_utc);
 wfc_put32(b+8,utc);
 wfc_put32(b+16,(u32)forecast_clock.offset_days);
 wfc_put32(b+20,forecast_cache_crc);
 wfc_put32(b+24,rtc);
 wfc_put32(b+12,wfc_crc(b,sizeof(b)));
 int ok=state_write_file(WX_CLOCK_TMP,b,sizeof(b));
 if(ok<0)return 0;
 if(!ok||s_rename(WX_CLOCK_TMP,WX_CLOCK_PATH)!=0){s_unlink(WX_CLOCK_TMP);return 0;}
 return state_sync_dir();
}

static void forecast_resume_load(void){
 forecast_resume.origin=forecast_resume.first=forecast_resume.floor=0;
 forecast_resume.rtc_provisional=0;
 if(!forecast_store_ready||!forecast_live.count||pref.weather_off)return;
 long fd=s_open(WX_CLOCK_PATH,O_RDONLY_,0);
 if(fd<0)return;
 u8 b[29];
 long n=s_read(fd,b,sizeof(b));
 if(s_close(fd)!=0)return;
 int v2=(n==28&&wfc_equal(b,(const u8*)"WXC2",4));
 int v1=(n==24&&wfc_equal(b,(const u8*)"WXC1",4));
 if((!v1&&!v2)||wfc_get32(b+12)!=wfc_crc(b,(u32)n)||wfc_get32(b+20)!=forecast_cache_crc||
    wfc_signed32(wfc_get32(b+16))!=pref.date_offset_days)return;
 u32 start=wfc_get32(b+4),floor=wfc_get32(b+8),saved_rtc=v2?wfc_get32(b+24):0;
 if(!wfc_utc_valid(start)||!wfc_utc_valid(floor)||floor<start||floor-start>WFC_MAX_AGE_S)return;
 u32 rtc_now=0,ms=0;
 if(saved_rtc&&forecast_rtc_now(&rtc_now)&&rtc_now>=saved_rtc){
  u32 elapsed=rtc_now-saved_rtc;
  if(elapsed>WFC_MAX_AGE_S||floor>WFC_UTC_MAX-elapsed||(floor+elapsed)-start>WFC_MAX_AGE_S){
   forecast_panel_dirty=1;
   return;
  }
  if(forecast_monotonic_ms(&ms)){
   u32 est=floor+elapsed;
   forecast_clock=(struct WfcClock){est,ms,pref.date_offset_days,1};
   forecast_trust_utc=start;forecast_trust_ms=ms-(est-start)*1000u;
   forecast_readonly=1;
   forecast_resume.origin=start;forecast_resume.floor=floor;
   forecast_resume.days=pref.date_offset_days;
   forecast_resume.generation=mob_rmc_generation;
   forecast_resume.rtc_provisional=1;
   pr_wx_generation++;pr_wx_entry.valid=0;
   forecast_invalidate_local();forecast_invalidate_route();
   return;
  }
 }
 forecast_resume.origin=start;forecast_resume.floor=floor;
 forecast_resume.days=pref.date_offset_days;
 forecast_resume.generation=mob_rmc_generation;
}

/* Require two distinct, advancing post-wake fixes at the saved offset.
 * Backdate the original trust window by elapsed UTC, including powered-off
 * time. Corroborates or expires any provisional RTC boot clock once GPS locks. */
static void forecast_resume_at(u32 ms){
 if(!forecast_resume.origin||forecast_weather_disabled()||!forecast_store_ready||
    !forecast_live.count||forecast_resume.generation==mob_rmc_generation)return;
 forecast_resume.generation=mob_rmc_generation;
 if(!gps.fix||!mob_rmc_fix||mob_rmc_epoch>CLIO_DATE_MAX||ms-mob_rmc_ms>2500u){
  forecast_resume.first=0;return;
 }
 long long fix=(long long)mob_rmc_epoch+CLIO_DATE_UNIX_BASE+(long long)pref.date_offset_days*86400LL;
 if(pref.date_offset_days!=forecast_resume.days||fix<WFC_UTC_MIN||fix>WFC_UTC_MAX){
  forecast_resume.origin=0;forecast_resume.rtc_provisional=0;forecast_reset_clock();return;
 }
 u32 first=forecast_resume.first,elapsed=mob_rmc_ms-forecast_resume.first_ms;
 forecast_resume.first=(u32)fix;forecast_resume.first_ms=mob_rmc_ms;
 if(!first||elapsed>3500u||fix<=first||fix-first>elapsed/1000u+1u||fix-first+1u<elapsed/1000u)return;
 u32 start=forecast_resume.origin;
 forecast_resume.origin=0;forecast_resume.rtc_provisional=0;forecast_panel_dirty=1;
 if(fix<forecast_resume.floor||fix-start>WFC_MAX_AGE_S){forecast_reset_clock();return;}
 forecast_clock=(struct WfcClock){(u32)fix,mob_rmc_ms,pref.date_offset_days,1};
 forecast_trust_utc=start;forecast_trust_ms=mob_rmc_ms-((u32)fix-start)*1000u;
 forecast_readonly=1;
 pr_wx_generation++;pr_wx_entry.valid=0;
 forecast_invalidate_local();forecast_invalidate_route();
 (void)forecast_checkpoint(ms);
}
