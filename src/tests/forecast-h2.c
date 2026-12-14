#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int32_t s32;typedef int16_t s16;
static u32 udiv32(u32 n,u32 d){return d?n/d:0;}
static u32 isqrt32(u32 v){u32 r=0,bit=1u<<30;while(bit>v)bit>>=2;while(bit){if(v>=r+bit){v-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}return r;}
#include "../clio843/src/forecast_h2_banks.h"
#include "../clio843/src/forecast_retired_cache.h"
/* Shared library entry points for independent replay. */
int h2_test_pack(u8*out,const u8*meta,const u8*codes,u32 count){return h2_pack(out,meta,codes,count);}
int h2_test_load(const u8*p,u32 n,struct Wfc3Cache*out){return wfc3_load(p,n,out);}
void h2_test_batch(const struct Wfc3Cache*c,u32 now,u32 query,const s32*lat,const s32*lon,u32 points,struct WxqResult*out){for(u32 i=0;i<points;i++)h2_query(c,now,query,lat[i],lon[i],0,WXQ_GATED,out+i);}
int h2_test_banks(const struct Wfc3Cache*a,const struct Wfc3Cache*b,u32 now,int habits,int replace,struct Wfc3Cache*out){return h2_bank_plan(a,b,now,habits,replace,out);}
int h2_test_revoke(const struct Wfc3Cache*a,struct Wfc3Cache*out){return h2_bank_revoke(a,out);}
#ifndef H2_SHARED
static const u32 NOW=1800000000u;
static void record(u8*r,u32 id,u32 f,u8 bank){u8 meta[28]={0},codes[80];wfc_put32(meta,id);wfc_put32(meta+4,id);wfc_put32(meta+12,f);wfc_put32(meta+20,f-f%3600u);meta[24]=bank;meta[25]=1;u32 p=0;const u8 v[]={120,10,20,11,9,5,2,0};for(u32 j=0;j<8;j++)for(u32 i=0;i<h2_count[j];i++)codes[p++]=(j==4&&!i)?31:v[j];codes[55+4]=16;assert(p==80);assert(h2_pack(r,meta,codes,p));}
int main(void){struct Wfc3Cache a={0},b={0},out={0};struct WxqResult q;u8 wire[1488],saved[1488];u32 n;
 a.count=1;record(a.records[0],1,NOW,1);assert(h2_query(&a,NOW,NOW,10,0,0,WXQ_GATED,&q));assert(q.value[0]==100&&q.value[3]==1000&&!(q.valid&16)&&q.hazard_known==63);assert(h2_query(&a,NOW,NOW+4*3600,10,0,0,WXQ_GATED,&q));assert(q.hazard_present==16&&q.value[4]==125);assert(h2_query(&a,NOW,NOW+4*3600+1,10,0,0,WXQ_GATED,&q));assert(!q.hazard_present);assert(!h2_query(&a,NOW,NOW+86401,10,0,0,WXQ_GATED,&q));
 n=wfc3_encode(&a,wire,sizeof(wire));assert(n==108&&wfc3_load(wire,n,&out)&&!retired_wfc2_snapshot_valid(wire,n));assert(wfc3_encode(&out,saved,sizeof(saved))==n&&!memcmp(wire,saved,n));wire[107]|=128;wfc_put32(wire+12,wfc_crc(wire,n));assert(!wfc3_snapshot_valid(wire,n));memcpy(wire,saved,n);wire[30]^=1;assert(!wfc3_snapshot_valid(wire,n));memcpy(wire,saved,n);assert(!wfc3_snapshot_valid(wire,n-1));
 struct ForecastTransfer rx={0};struct WfcClock clock={NOW,100,0,1};assert(wx_transfer_begin(&rx,5,n,100));assert(wx_transfer_data(&rx,5,0,wire,60,100));assert(!h2_prepare(&rx,5,100,&clock,0,0,&b,&out));assert(wx_transfer_data(&rx,5,0,wire,60,100));assert(wx_transfer_data(&rx,5,1,wire+60,n-60,100));assert(h2_prepare(&rx,5,100,&clock,0,0,&b,&out)==WXB_OK&&out.count==1);assert(!h2_prepare(&rx,5,100+WX_TRANSFER_TIMEOUT,&clock,0,0,&b,&out));clock.valid=0;assert(!h2_prepare(&rx,5,100,&clock,0,0,&b,&out));
 a.count=16;for(u32 i=0;i<16;i++)record(a.records[i],i+1,NOW,i<8?1:2);b.count=8;for(u32 i=0;i<8;i++)record(b.records[i],i+17,NOW,1);assert(h2_bank_plan(&a,&b,NOW,0,0,&out)==WXB_INVALID);assert(h2_bank_revoke(&a,&out)&&out.count==8);assert(h2_bank_plan(&a,&b,NOW,1,0,&out)==WXB_OK&&out.count==16);for(u32 i=0;i<16;i++)assert(out.records[i][24]==1);a=out;b.count=1;record(b.records[0],99,NOW,1);assert(h2_bank_plan(&a,&b,NOW,1,0,&out)==WXB_DYNAMIC_CAPACITY);assert(h2_bank_plan(&a,&b,NOW,1,1,&out)==WXB_OK&&out.count==1);
 puts("H2 native canonical codec, hourly queries, staging, clock, bank capacity/revocation PASS");return 0;
}
#endif
