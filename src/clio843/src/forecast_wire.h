/* Shared forecast wire and independently corroborated UTC primitives.
 * No forecast representation, I/O, allocation or network calls. */
#ifndef CLIO_FORECAST_WIRE_H
#define CLIO_FORECAST_WIRE_H
#define WFC_UTC_MIN 1577836800u /* 2020-01-01 */
#define WFC_UTC_MAX 4102444799u /* 2099-12-31 */
#define WFC_FRESH_S 21600u
#define WFC_MAX_AGE_S 86400u
#define WFC_CLOCK_MAX_MS 600000u
#define WFC_CLOCK_TOLERANCE_S 120u
struct WfcClock {u32 utc,ms; s32 offset_days; u8 valid;};
static u32 wfc_get16(const u8*p){return (u32)p[0]|((u32)p[1]<<8);}
static u32 wfc_get32(const u8*p){return wfc_get16(p)|(wfc_get16(p+2)<<16);}
static long long wfc_signed32(u32 v){return v<=0x7fffffffu?(long long)v:(long long)v-4294967296LL;}
static void wfc_put32(u8*p,u32 v){for(unsigned i=0;i<4;i++)p[i]=(u8)(v>>(8*i));}
static void wfc_copy(u8*d,const u8*s,u32 n){for(u32 i=0;i<n;i++)d[i]=s[i];}
static int wfc_equal(const u8*a,const u8*b,u32 n){for(u32 i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
static int wfc_utc_valid(u32 t){return t>=WFC_UTC_MIN&&t<=WFC_UTC_MAX;}
static void wfc_clock_reset(struct WfcClock*c){c->utc=0;c->ms=0;c->offset_days=0;c->valid=0;}
/* Must reset on boot, Fast wake, clock source discontinuity or offset change.
 * Raw receiver epoch is since 2000. The independent reference must be fresh,
 * trusted and sampled at the same monotonic instant by the caller. Never
 * derive reference from the corrected GPS calendar or a forecast timestamp. */
static int wfc_clock_now(const struct WfcClock*c,u32 ms,u32*out){
 u32 age=ms-c->ms;
 if(!c->valid||age>WFC_CLOCK_MAX_MS||!wfc_utc_valid(c->utc)||c->utc>WFC_UTC_MAX-age/1000u)return 0;
 *out=c->utc+age/1000u;return 1;
}
static int wfc_clock_bind(struct WfcClock*c,u32 raw,s32 offset_days,u32 ref,u32 ms,int gps_valid,int independent_ref){
 u32 previous=0;int had=wfc_clock_now(c,ms,&previous);
 long long candidate=(long long)raw+946684800LL+(long long)offset_days*86400LL;
 if(!gps_valid||!independent_ref||raw>3155759999u||offset_days< -20000||offset_days>20000||!wfc_utc_valid(ref)||candidate<WFC_UTC_MIN||candidate>WFC_UTC_MAX||candidate<(long long)ref-WFC_CLOCK_TOLERANCE_S||candidate>(long long)ref+WFC_CLOCK_TOLERANCE_S||(had&&(candidate<previous||offset_days!=c->offset_days))){wfc_clock_reset(c);return 0;}
 c->utc=(u32)candidate;c->ms=ms;c->offset_days=offset_days;c->valid=1;return 1;
}
static u32 wfc_crc_update(u32 crc,const u8*p,u32 n){
 for(u32 i=0;i<n;i++){crc^=p[i];for(unsigned j=0;j<8;j++)crc=(crc>>1)^(0xedb88320u&(0u-(crc&1u)));}return crc;
}
static u32 wfc_crc(const u8*p,u32 n){return ~wfc_crc_update(wfc_crc_update(0xffffffffu,p,12),p+16,n-16);}
static int wfc_same_location(const u8*a,const u8*b){return wfc_equal(a+4,b+4,8);}
#endif
