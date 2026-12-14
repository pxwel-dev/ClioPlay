/* P3.4b nominal-time route exposure, advisory only. Geometry remains local.
 * A sample represents a time stratum, not continuous detection of a hazard.
 * No weather penalties, learned cost changes, ETA interval or routing action. */
#ifndef CLIO_FORECAST_ROUTE_H
#define CLIO_FORECAST_ROUTE_H
#include "forecast_h2.h"
#define WXR_MAX_SAMPLES 32u
#define WXR_MAX_POINTS 16384u
#define WXR_HORIZON_DS 864000u
struct WxrSample {s32 lat,lon;u32 offset_ds,weight_ds;};
struct WxrPlan {u32 total_ds,covered_ds,count;struct WxrSample sample[WXR_MAX_SAMPLES];};
/* Advisory presentation only: first supported adverse sample, not an onset
 * prediction or proof of conditions between samples. Codes are independent
 * of CLP3:W hazard bits (WFC bits have a different ordering). */
enum {WXR_NONE,WXR_RAIN,WXR_HEAVY_RAIN,WXR_SNOW,WXR_ICE,WXR_STORM,WXR_FOG,WXR_WIND};
struct WxrSummary {u32 total_ds,sampled_ds;u32 field_fresh_ds[7],field_stale_ds[7],hazard_known_ds[6],hazard_present_ds[6],hazard_stale_ds[6],hazard_possible_ds[6],hazard_disagree_ds[6];u32 samples;u32 outlook_kind,outlook_ds,rain_support_ds;s32 outlook_lat,outlook_lon;u16 outlook_vis_10m,outlook_gust_kmh;};
static int wxq_ui_field(const struct WxqResult*q,unsigned j){return j<7&&(q->valid&(1u<<j))&&!(q->stale&(1u<<j))&&q->support_q8[j]>=64u;}
static unsigned wxr_adverse_sample(const struct WxqResult*q){
 u8 h=q->hazard_present&q->hazard_known&~(q->hazard_stale|q->hazard_disagree);
 if(h&4u)return WXR_ICE;if(h&2u)return WXR_SNOW;if(h&8u)return WXR_STORM;
 if(h&16u)return WXR_FOG;if(h&1u)return WXR_HEAVY_RAIN;if(h&32u)return WXR_WIND;
 /* Positive, fresh rain/visibility evidence; conflicting anchors are not
  * converted to a certain categorical condition. Never infer dry/safe. */
 if(wxq_ui_field(q,3)&&!q->spread[3]&&q->value[3]<1000)return WXR_FOG;
 if(wxq_ui_field(q,4)&&!q->spread[4]&&q->value[4]>0)return q->value[4]>=500?WXR_HEAVY_RAIN:WXR_RAIN;
 return WXR_NONE;
}
/* Bounded fractional division avoids overflow and 64-bit division helpers.
 * n<d: calculate floor(n/d*65536) in sixteen iterations. */
static u32 wxr_fraction(u32 n,u32 d){if(!d||n>=d)return 65536u;u32 q=0;for(int k=0;k<16;k++){q<<=1;if(n>=d-n){n-=d-n;q|=1u;}else n+=n;}return q;}
static s32 wxr_coord(s32 a,s32 b,u32 f,int lon){s32 delta=b-a;if(lon){if(delta>18000000)delta-=36000000;if(delta< -18000000)delta+=36000000;}s32 step=(s32)(((unsigned long long)wxq_abs(delta)*f+32768u)>>16);s32 v=a+(delta<0?-step:step);if(lon){if(v>=18000000)v-=36000000;if(v< -18000000)v+=36000000;}return v;}
static int wxr_plan(const s32*lat,const s32*lon,const u32*ds,u32 count,u32 head,u32 budget,struct WxrPlan*out){
 if(!out)return 0;out->count=out->total_ds=out->covered_ds=0;
 if(!lat||!lon||!ds||count>WXR_MAX_POINTS||head>=count||count-head<2||!budget||budget>WXR_MAX_SAMPLES)return 0;
 u32 total=0;for(u32 i=head;i<count;i++){if(wxq_abs(lat[i])>9000000u||wxq_abs(lon[i])>18000000u)return 0;if(i==head)continue;if(ds[i]>=0xffffffffu-total)return 0;total+=ds[i];}
 if(!total)return 0;u32 horizon=total<WXR_HORIZON_DS?total:WXR_HORIZON_DS;u32 n=budget<horizon?budget:horizon;
 u32 base=udiv32(horizon,n),extra=horizon-base*n,lo=0,along=0,i=head+1;
 for(u32 k=0;k<n;k++){u32 weight=base+(k<extra),mid=lo+weight/2u;while(i<count&&(ds[i]==0||mid-along>=ds[i])){along+=ds[i];i++;}if(i>=count)return 0;
  u32 f=wxr_fraction(mid-along,ds[i]);out->sample[k]=(struct WxrSample){wxr_coord(lat[i-1],lat[i],f,0),wxr_coord(lon[i-1],lon[i],f,1),mid,weight};lo+=weight;}
 out->total_ds=total;out->covered_ds=horizon;out->count=n;return 1;
}
static int wxr_exposure(const struct Wfc3Cache*c,u32 now,const struct WxrPlan*p,int habits,struct WxrSummary*out){
 if(!out)return 0;*out=(struct WxrSummary){0};if(!p||!p->count||p->count>WXR_MAX_SAMPLES||!p->total_ds||p->covered_ds>p->total_ds||p->covered_ds>WXR_HORIZON_DS||!wfc_utc_valid(now))return 0;
 u32 elapsed=0;for(u32 k=0;k<p->count;k++){const struct WxrSample*s=&p->sample[k];if(!s->weight_ds||s->weight_ds>p->covered_ds-elapsed||s->offset_ds<elapsed||s->offset_ds-elapsed>=s->weight_ds)return 0;elapsed+=s->weight_ds;}if(elapsed!=p->covered_ds)return 0;
 out->total_ds=p->total_ds;out->sampled_ds=p->covered_ds;out->samples=p->count;
 for(u32 k=0;k<p->count;k++){const struct WxrSample*s=&p->sample[k];u32 ahead=udiv32(s->offset_ds,10u);struct WxqResult q;if(now>WFC_UTC_MAX-ahead||!h2_query(c,now,now+ahead,s->lat,s->lon,habits,WXQ_GATED,&q))continue;
  if(wxq_ui_field(&q,4)&&!q.spread[4])out->rain_support_ds+=s->weight_ds;
  if(!out->outlook_kind){unsigned kind=wxr_adverse_sample(&q);if(kind){out->outlook_kind=kind;out->outlook_ds=s->offset_ds;out->outlook_lat=s->lat;out->outlook_lon=s->lon;if(wxq_ui_field(&q,3)&&q.value[3]>=0&&q.value[3]<=655350)out->outlook_vis_10m=(u16)(q.value[3]/10);if(wxq_ui_field(&q,2)&&q.value[2]>=0&&q.value[2]<=65535)out->outlook_gust_kmh=(u16)q.value[2];else if(wxq_ui_field(&q,1)&&q.value[1]>=0&&q.value[1]<=65535)out->outlook_gust_kmh=(u16)q.value[1];}}
  for(u32 j=0;j<7;j++)if(q.valid&(1u<<j)){if(q.stale&(1u<<j))out->field_stale_ds[j]+=s->weight_ds;else out->field_fresh_ds[j]+=s->weight_ds;}
  for(u32 j=0;j<6;j++){u32 b=1u<<j;if(q.hazard_known&b){if(q.hazard_stale&b)out->hazard_stale_ds[j]+=s->weight_ds;else{out->hazard_known_ds[j]+=s->weight_ds;if(q.hazard_present&b)out->hazard_present_ds[j]+=s->weight_ds;}}if(q.hazard_possible&b)out->hazard_possible_ds[j]+=s->weight_ds;if(q.hazard_disagree&b)out->hazard_disagree_ds[j]+=s->weight_ds;}
 }
 return 1;
}
#endif
