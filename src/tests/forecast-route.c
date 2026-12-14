/* Shared query/route replay and standalone regression. */
#define WXQ_SHARED
#include "forecast-query.c"
#include "../clio843/src/forecast_route.h"
int route_plan(const s32*lat,const s32*lon,const u32*cost,u32 n,u32 head,u32 budget,struct WxrPlan*out){return wxr_plan(lat,lon,cost,n,head,budget,out);}
int route_exposure(const struct Wfc3Cache*c,u32 now,const struct WxrPlan*p,struct WxrSummary*out){return wxr_exposure(c,now,p,0,out);}
#ifndef WXR_SHARED
int main(void){struct WxrPlan p;struct WxrSummary r;struct Wfc3Cache c={0};u32 now=1800000000u;
 s32 lat[]={0,100000,100000,0},lon[]={17990000,-17990000,-17980000,-17970000};u32 ds[]={0,100,0,900};
 assert(wxr_plan(lat,lon,ds,4,0,10,&p)&&p.total_ds==1000&&p.count==10);assert(p.sample[0].lat==50000&&p.sample[0].lon==-18000000);assert(p.sample[1].lat<100000&&p.sample[1].lat>90000);assert(p.sample[1].lon> -17980000);u32 sum=0;for(u32 i=0;i<p.count;i++)sum+=p.sample[i].weight_ds;assert(sum==1000);
 assert(wxr_plan(lat,lon,ds,4,2,32,&p)&&p.total_ds==900&&p.count==32);assert(wxr_exposure(&c,now,&p,0,&r)&&r.total_ds==900&&!r.hazard_known_ds[0]);p.sample[0].weight_ds=0;assert(!wxr_exposure(&c,now,&p,0,&r));
 ds[3]=1000000;assert(wxr_plan(lat,lon,ds,4,0,32,&p)&&p.total_ds==1000100&&p.covered_ds==864000);ds[3]=0xffffffffu;assert(!wxr_plan(lat,lon,ds,4,0,32,&p));ds[3]=0;ds[1]=0;assert(!wxr_plan(lat,lon,ds,4,0,32,&p));ds[1]=1;assert(wxr_plan(lat,lon,ds,4,0,32,&p)&&p.count==1);
 c.count=1;u8 meta[28]={0},codes[80];wfc_put32(meta,1);wfc_put32(meta+12,now);wfc_put32(meta+20,now-now%3600u);meta[24]=meta[25]=1;u32 pos=0;for(u32 j=0;j<8;j++)for(u32 k=0;k<h2_count[j];k++)codes[pos++]=j==7?1:(j==0?100:(1u<<h2_width[j])-1u);assert(h2_pack(c.records[0],meta,codes,pos));
 s32 x[]={0,0},y[]={0,0};u32 t[]={0,36000};assert(wxr_plan(x,y,t,2,0,16,&p));assert(wxr_exposure(&c,now,&p,0,&r));assert(r.field_fresh_ds[0]==36000&&r.hazard_known_ds[0]==36000&&r.hazard_present_ds[0]==36000&&!r.field_fresh_ds[1]);assert(wxr_exposure(&c,now+7*3600,&p,0,&r)&&!r.field_fresh_ds[0]&&r.field_stale_ds[0]==36000&&!r.hazard_present_ds[0]&&r.hazard_stale_ds[0]==36000&&r.hazard_possible_ds[0]==36000);
 printf("Nominal-time route samples, bend, date line, zero-cost/partial/horizon, explicit unknown/stale exposure and bounds PASS (%zu plan, %zu summary bytes)\n",sizeof(p),sizeof(r));return 0;}
#endif
