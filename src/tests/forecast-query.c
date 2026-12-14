#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int32_t s32;typedef int16_t s16;
static u32 udiv32(u32 n,u32 d){return d?n/d:0;}
static u32 isqrt32(u32 v){u32 r=0,bit=1u<<30;while(bit>v)bit>>=2;while(bit){if(v>=r+bit){v-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}return r;}
#include "../clio843/src/forecast_h2.h"
/* Export the exact C kernel to the independent desktop replay. */
int query_wire(const u8*wire,u32 len,u32 now,u32 query,s32 lat,s32 lon,int habits,int mode,struct WxqResult*out){struct Wfc3Cache c;if(!wfc3_load(wire,len,&c))return 0;return h2_query(&c,now,query,lat,lon,habits,mode,out);}
u32 query_distance(s32 a,s32 b,s32 c,s32 d){return wxq_distance_dm(a,b,c,d);}
int query_load(const u8*wire,u32 len,struct Wfc3Cache*c){return wfc3_load(wire,len,c);}
int query_cache(const struct Wfc3Cache*c,u32 now,u32 query,s32 lat,s32 lon,int habits,int mode,struct WxqResult*out){return h2_query(c,now,query,lat,lon,habits,mode,out);}
#ifndef WXQ_SHARED
static const u32 NOW=1800000000u;
static void record(u8*r,u32 id,s32 lat,s32 lon,u32 f,u8 bank,u8 temp){u8 m[28]={0},codes[80];wfc_put32(m,id);wfc_put32(m+4,(u32)lat);wfc_put32(m+8,(u32)lon);wfc_put32(m+12,f);wfc_put32(m+20,f-f%3600u);m[24]=bank;m[25]=1;u32 p=0;const u8 v[]={temp,10,20,20,8,5,2,0};for(u32 j=0;j<8;j++)for(u32 k=0;k<h2_count[j];k++)codes[p++]=j==4&&!k?31:v[j];assert(h2_pack(r,m,codes,p));}
static void set_code(u8*r,u32 f,u32 k,u8 code){u8 m[28],codes[80];memcpy(m,r,28);u32 p=0;for(u32 j=0;j<8;j++)for(u32 i=0;i<h2_count[j];i++)codes[p++]=j==f&&i==k?code:h2_get(r,j,i);assert(h2_pack(r,m,codes,p));}
int main(void){
 struct Wfc3Cache c={0};struct WxqResult q;assert(wxq_distance_dm(0,17990000,0,-17990000)>2200u&&wxq_distance_dm(0,17990000,0,-17990000)<2250u);assert(wxq_distance_dm(9000000,18000000,9000000,-18000000)==0);assert(wxq_distance_dm(0,0,9000000,0)==WXQ_FAR);
 c.count=1;record(c.records[0],1,0,0,NOW,1,120);assert(h2_query(&c,NOW,NOW,0,0,0,WXQ_GATED,&q));assert(q.valid==111&&q.value[0]==100&&q.value[3]==7500&&q.hazard_known==63&&q.hazard_present==0);assert(q.samples[0]==1&&q.support_q8[0]==256);
 set_code(c.records[0],0,1,124);set_code(c.records[0],6,1,5);set_code(c.records[0],7,2,64|16);
 assert(h2_query(&c,NOW,NOW+5400,0,0,0,WXQ_GATED,&q));assert(q.value[0]==110&&q.value[4]==100&&q.value[6]==2&&q.hazard_known==16&&q.hazard_present==16);assert(q.support_q8[0]<256);
 assert(h2_query(&c,NOW,NOW+10800,0,0,0,WXQ_NEAREST,&q));assert(q.value[6]==5);
 set_code(c.records[0],0,1,255);assert(h2_query(&c,NOW,NOW+5400,0,0,0,WXQ_NEAREST,&q));assert(!(q.valid&1));set_code(c.records[0],0,0,253);assert(h2_query(&c,NOW,NOW,0,0,0,WXQ_NEAREST,&q));assert((q.below&1)&&!(q.valid&1));set_code(c.records[0],0,0,120);
 assert(!h2_query(&c,NOW,NOW-1,0,0,0,WXQ_NEAREST,&q));assert(!h2_query(&c,NOW,NOW+86401,0,0,0,WXQ_NEAREST,&q));assert(!h2_query(&c,NOW,NOW,0,1000000,0,WXQ_NEAREST,&q));
 assert(h2_query(&c,NOW,NOW,0,40000,0,WXQ_NEAREST,&q));assert((q.valid&1)&&!(q.valid&8)&&!(q.hazard_known&16));
 c.records[0][24]=2;assert(!h2_query(&c,NOW,NOW,0,0,0,WXQ_NEAREST,&q));assert(h2_query(&c,NOW,NOW,0,0,1,WXQ_NEAREST,&q));c.records[0][24]=1;
 c.count=2;record(c.records[1],2,0,2000,NOW,1,122);assert(h2_query(&c,NOW,NOW,0,8000,0,WXQ_GATED,&q));assert(q.value[0]>100&&q.value[0]<110&&q.spread[0]==10&&q.samples[0]==2);
 set_code(c.records[1],0,0,160);set_code(c.records[1],7,0,16);assert(h2_query(&c,NOW,NOW,0,8000,0,WXQ_GATED,&q));assert(q.value[0]==100&&q.spread[0]==200&&q.hazard_present==0&&(q.hazard_possible&16)&&(q.hazard_disagree&16));
 assert(h2_query(&c,NOW+7*3600,NOW+7*3600,0,0,0,WXQ_GATED,&q));assert(q.stale&1);assert(!h2_query(&c,NOW+86401,NOW+86401,0,0,0,WXQ_GATED,&q));
 printf("H2 native query: distance, temporal knots, interval rain, categorical, missing, stale, bounds, guarded blends and hazard disagreements PASS (%zu-byte output)\n",sizeof(q));return 0;
}
#endif
