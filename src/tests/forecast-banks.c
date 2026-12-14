#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int32_t s32;typedef int16_t s16;
static u32 udiv32(u32 n,u32 d){return d?n/d:0;}
static u32 isqrt32(u32 v){u32 r=0,b=1u<<30;while(b>v)b>>=2;while(b){if(v>=r+b){v-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}return r;}
#include "../clio843/src/forecast_h2_banks.h"
int bank_plan(const u8*a,u32 an,const u8*b,u32 bn,u32 now,int habits,int replace,u8*out,u32*len){struct Wfc3Cache live,in,c;*len=0;if(!wfc3_load(a,an,&live)||!wfc3_load(b,bn,&in))return 0;int r=h2_bank_plan(&live,&in,now,habits,replace,&c);if(r==WXB_OK)*len=wfc3_encode(&c,out,1488);return r;}
int bank_revoke(const u8*a,u32 an,u8*out,u32*len){struct Wfc3Cache live,c;*len=0;if(!wfc3_load(a,an,&live)||!h2_bank_revoke(&live,&c))return 0;*len=wfc3_encode(&c,out,1488);return 1;}
#ifndef WXB_SHARED
static u32 now=1800000000u;
static void record(u8*r,u32 id,u8 bank,u32 f){u8 meta[28]={0},codes[80];wfc_put32(meta,id);wfc_put32(meta+4,id);wfc_put32(meta+12,f);wfc_put32(meta+20,f-f%3600u);meta[24]=bank;meta[25]=1;u32 p=0;for(u32 j=0;j<8;j++)for(u32 i=0;i<h2_count[j];i++)codes[p++]=j==7?64:(j==0?100:(1u<<h2_width[j])-1u);assert(h2_pack(r,meta,codes,p));}
int main(void){struct Wfc3Cache a={0},b={0},c={0};a.count=16;for(u32 i=0;i<16;i++)record(a.records[i],i+1,i<8?1:2,now);b.count=8;for(u32 i=0;i<8;i++)record(b.records[i],i+17,1,now);assert(h2_bank_plan(&a,&b,now,1,0,&c)==1&&c.count==16);for(u32 i=0;i<16;i++)assert(c.records[i][24]==1);a=c;b.count=1;record(b.records[0],99,2,now);assert(h2_bank_plan(&a,&b,now,1,0,&c)==1&&c.count==16);record(b.records[0],99,1,now);assert(h2_bank_plan(&a,&b,now,1,0,&c)==2);assert(h2_bank_plan(&a,&b,now,1,1,&c)==1&&c.count==1&&wfc_get32(c.records[0])==99);
 a.count=1;record(a.records[0],2,2,now);record(b.records[0],2,1,now);assert(h2_bank_plan(&a,&b,now,1,0,&c)==1&&c.count==1&&c.records[0][24]==1);assert(h2_bank_plan(&a,&b,now,0,0,&c)==0);assert(h2_bank_revoke(&a,&c)&&c.count==0);a=c;assert(h2_bank_plan(&a,&b,now,0,0,&c)==1);
 a.count=1;record(a.records[0],2,1,now);record(b.records[0],2,2,now);assert(h2_bank_plan(&a,&b,now,1,0,&c)==1&&c.records[0][24]==1);record(b.records[0],2,1,now-3600);assert(h2_bank_plan(&a,&b,now,1,0,&c)==0);record(b.records[0],2,1,now);b.records[0][28]=101;assert(h2_bank_plan(&a,&b,now,1,0,&c)==0);record(b.records[0],2,1,now);wfc_put32(b.records[0]+4,9);assert(h2_bank_plan(&a,&b,now,1,0,&c)==0);
 puts("H2 elastic banks: dynamic priority, cap, no implicit dynamic replacement, explicit revoke, promotion, rollback/conflict rejection PASS");return 0;}
#endif
