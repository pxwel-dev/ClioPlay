/* H2 shared spatial aggregation and non-band field decoding. UTC, e5
 * coordinates; support is heuristic, not calibrated probability. */
#ifndef CLIO_FORECAST_QUERY_H
#define CLIO_FORECAST_QUERY_H
#include "forecast_wire.h"
enum {WXQ_NEAREST=0,WXQ_IDW3=1,WXQ_GATED=2};
#define WXQ_FAR 20001u
/* Internal units: dC, km/h, km/h, m, 0.01 mm/h, percent, categorical group. */
static const u8 wxq_support_km[7]={100,75,60,25,35,50,50};
static const u8 wxq_hazard_km[6]={35,50,50,35,25,60};
static const u16 wxq_gate[7]={15,6,10,0,0,20,0};
struct WxqResult {
 s32 value[7];u32 spread[7];u16 support_q8[7],distance_dm[7];u8 samples[7];
 u8 valid,below,stale,hazard_known,hazard_present,hazard_possible,hazard_disagree,hazard_stale;
 u32 fetched_utc;
};
/* Chord distance on a sphere; chord/arc difference negligible at our <=100 km
 * support limits. 1 degree Q24 sin table, linear interpolation, wrap longitude.
 * Full precision cosine product avoids the near-pole Q15 underflow. */
static const u32 wxq_sin_table[91]={0,292803,585516,878052,1170319,1462231,1753697,2044628,2334937,2624535,2913333,3201244,3488179,3774052,4058776,4342263,4624427,4905183,5184445,5462127,5738146,6012416,6284856,6555381,6823909,7090358,7354647,7616697,7876426,8133756,8388608,8640905,8890570,9137527,9381700,9623016,9861400,10096781,10329086,10558244,10784187,11006844,11226149,11442034,11654434,11863283,12068519,12270079,12467901,12661926,12852093,13038346,13220627,13398880,13573053,13743091,13908942,14070557,14227886,14380881,14529495,14673684,14813402,14948609,15079262,15205322,15326749,15443509,15555564,15662880,15765426,15863169,15956081,16044131,16127295,16205546,16278861,16347217,16410594,16468971,16522332,16570661,16613941,16652161,16685309,16713374,16736348,16754223,16766996,16774661,16777216};
static u32 wxq_sin(u32 a){if(a>=900000u)return 16777216u;u32 i=udiv32(a,10000u),f=a-i*10000u;return wxq_sin_table[i]+udiv32((wxq_sin_table[i+1]-wxq_sin_table[i])*f+5000u,10000u);}
static u32 wxq_abs(s32 x){return x<0?0u-(u32)x:(u32)x;}
static u32 wxq_sqrt64(unsigned long long x){unsigned long long r=0,b=1ULL<<62;while(b>x)b>>=2;while(b){if(x>=r+b){x-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}return (u32)r;}
static u32 wxq_distance_dm(s32 lat,s32 lon,s32 alat,s32 alon){
 if(wxq_abs(lat)>9000000u||wxq_abs(alat)>9000000u||wxq_abs(lon)>18000000u||wxq_abs(alon)>18000000u)return WXQ_FAR;
 u32 dy=wxq_abs(lat-alat);if(dy>180000u)return WXQ_FAR;
 u32 dx=wxq_abs(lon-alon);if(dx>18000000u)dx=36000000u-dx;
 u32 sy=wxq_sin((dy+10u)/20u),sx=wxq_sin((dx+10u)/20u);
 u32 cy=wxq_sin(900000u-wxq_abs(lat)/10u),ca=wxq_sin(900000u-wxq_abs(alat)/10u);
 u32 c=wxq_sqrt64((unsigned long long)cy*ca);
 u32 y=(u32)(((unsigned long long)sy*1274200u+(1u<<23))>>24),x=(u32)(((unsigned long long)sx*1274200u+(1u<<23))>>24);
 x=(u32)(((unsigned long long)x*c+(1u<<23))>>24);
 if(x>=WXQ_FAR||y>=WXQ_FAR)return WXQ_FAR;
 u32 d=isqrt32(x*x+y*y);return d>WXQ_FAR?WXQ_FAR:d;
}
static const u16 wxq_lead_table[49]={256,242,228,215,203,192,181,171,161,152,144,136,128,121,114,108,102,96,91,85,81,76,72,68,64,60,57,54,51,48,45,43,40,38,36,34,32,30,29,27,25,24,23,21,20,19,18,17,16};
static u16 wxq_lead_q8(u32 lead){u32 h=udiv32(lead,3600u);if(h>=48)return wxq_lead_table[48];u32 f=lead-h*3600u;return (u16)(wxq_lead_table[h]-udiv32((wxq_lead_table[h]-wxq_lead_table[h+1])*f+1800u,3600u));}
static s32 wxq_interp(s32 a,s32 b,u32 elapsed,u32 duration){s32 diff=b-a;u32 d=udiv32(wxq_abs(diff)*elapsed+duration/2u,duration);return diff<0?a-(s32)d:a+(s32)d;}
/* 0 missing; 1 numeric; 2 below representable temperature range. */
static int wxq_decode(u8 v,u32 f,s32*out){if(v==255)return 0;switch(f){case 0:if(v==253)return 2;if(v>230)return 0;*out=(s32)v*5-500;break;case 1:case 2:if(v>200)return 0;*out=v*2;break;case 5:if(v>20)return 0;*out=v*5;break;case 6:if(v>7)return 0;*out=v;break;default:return 0;}return 1;}
struct WxqAnchor {s32 value[7];u32 id;u16 d,lead;u8 valid,below,stale,hazard;u32 fetched_utc;};
static int wxq_nearer(const struct WxqAnchor*a,const struct WxqAnchor*b){return a->d<b->d||(a->d==b->d&&(a->lead>b->lead||(a->lead==b->lead&&a->id<b->id)));}
static u16 wxq_support(const struct WxqAnchor*a,u32 radius){u32 spatial=256u-udiv32((u32)a->d*192u,radius);return (u16)((spatial*a->lead+128u)>>8);}
/* Nearest-valid and two local blend comparators. Gated blends only continuous
 * fields when all local valid anchors agree within the existing encoded
 * tolerance. Strong disagreement -> nearest, not front smoothing. Visibility,
 * interval rain and condition categories never blended spatially. */
/* Shared spatial aggregation; temporal decoding stays format-specific. */
/* Report the oldest retrieval that actually contributed to the reading.
 * Do not refresh a timestamp merely because the car polled the cache. */
static void wxq_contributor(struct WxqResult*out,const struct WxqAnchor*a){
 if(a->fetched_utc&&(!out->fetched_utc||a->fetched_utc<out->fetched_utc))out->fetched_utc=a->fetched_utc;
}
static int wxq_aggregate(const struct WxqAnchor*a,u32 n,int mode,struct WxqResult*out){
 for(u32 j=0;j<7;j++){
  u32 bit=1u<<j,radius=(u32)wxq_support_km[j]*100u,top[3]={16,16,16},count=0; s32 low=0,high=0;int have=0,below=0;
  for(u32 i=0;i<n;i++)if(a[i].d<=radius&&((a[i].valid|a[i].below)&bit)){
   count++;if(a[i].below&bit)below=1;else{if(!have||a[i].value[j]<low)low=a[i].value[j];if(!have||a[i].value[j]>high)high=a[i].value[j];have=1;}
   for(u32 k=0;k<3;k++)if(top[k]==16||wxq_nearer(&a[i],&a[top[k]])){for(u32 z=2;z>k;z--)top[z]=top[z-1];top[k]=i;break;}
  }
  if(!count)continue;const struct WxqAnchor*b=&a[top[0]];
  out->samples[j]=(u8)count;out->distance_dm[j]=b->d;out->support_q8[j]=wxq_support(b,radius);if(b->stale)out->stale|=(u8)bit;
  if(b->below&bit){out->below|=(u8)bit;continue;}
  wxq_contributor(out,b);
  out->valid|=(u8)bit;out->value[j]=b->value[j];out->spread[j]=have?(u32)(high-low):0;
  if(!mode||!wxq_gate[j]||count<2||b->d<=10u||below||(mode==WXQ_GATED&&out->spread[j]>wxq_gate[j]))continue;
  s32 weighted=0;u32 weights=0;for(u32 k=0;k<3&&top[k]!=16;k++){const struct WxqAnchor*p=&a[top[k]];u32 w=udiv32((u32)p->lead*1000u,p->d+1000u);if(!w)w=1;weighted+=p->value[j]*(s32)w;weights+=w;wxq_contributor(out,p);if(p->stale)out->stale|=(u8)bit;}
  if(weights){u32 z=udiv32(wxq_abs(weighted)+weights/2u,weights);out->value[j]=weighted<0?-(s32)z:(s32)z;}
 }
 for(u32 bit=0;bit<6;bit++){
  u32 mask=1u<<bit,nearest=16;int positive=0,negative=0;
  for(u32 i=0;i<n;i++)if(a[i].d<=(u32)wxq_hazard_km[bit]*100u){if(nearest==16||wxq_nearer(&a[i],&a[nearest]))nearest=i;if(a[i].hazard&mask)positive=1;else if(!(a[i].hazard&64u))negative=1;}
  if(nearest==16)continue;const struct WxqAnchor*b=&a[nearest];
  if(positive)out->hazard_possible|=(u8)mask;if(positive&&negative)out->hazard_disagree|=(u8)mask;
  if(b->hazard&mask){out->hazard_present|=(u8)mask;out->hazard_known|=(u8)mask;}
  else if(!(b->hazard&64u))out->hazard_known|=(u8)mask;
  if(b->stale&&(out->hazard_known&mask))out->hazard_stale|=(u8)mask;
 }
 return out->valid||out->below||out->hazard_known||out->hazard_possible;
}

#endif
