/* H2 bank arbitration over validated records. Dynamic provenance wins
 * overlaps; no automatic dynamic eviction. */
#ifndef CLIO_FORECAST_BANKS_H
#define CLIO_FORECAST_BANKS_H
#include "forecast_transfer.h"
#define WXB_HABIT_MAX 8u
enum {WXB_INVALID=0,WXB_OK=1,WXB_DYNAMIC_CAPACITY=2};
static int wxb_usable(const u8*r,u32 now){u32 f=wfc_get32(r+12),issue=wfc_get32(r+16);return f<=now&&now<=wfc_get32(r+20)+86400u&&now-(issue?issue:f)<=WFC_MAX_AGE_S;}
static int wxb_match(const u8*a,const u8*b){return wfc_get32(a)==wfc_get32(b)||wfc_same_location(a,b);}
static int wxb_newer(const u8*old,const u8*r){u32 f=wfc_get32(r+12),of=wfc_get32(old+12),i=wfc_get32(r+16),oi=wfc_get32(old+16);if(f<of||(oi&&(!i||i<oi)))return 0;if(f==of&&(!wfc_equal(old,r,24)||!wfc_equal(old+25,r+25,WX_RECORD-25)))return 0;return 1;}
/* Atomic plan over at most 32 record references, no extra full cache copy.
 * Compare unexpired and expired matching rows before discarding; future
 * live timestamps fail closed. Consent withdrawal is a separate operation.
 * Explicit replacement is used ONLY when the dynamic union overflows. */
/* Shared policy over already validated records with identical metadata layout.
 * Output must be a separate cache. H2 wrappers validate bytes. */
static int wxb_plan_records(const u8*live_records,u32 live_count,const u8*incoming_records,u32 incoming_count,u32 now,int habits,int replace_dynamic,u8*out_records,u32*out_count){
 *out_count=0;const u8*rows[32];u8 requested[32];u32 n=0;
 if(replace_dynamic==2){if(!incoming_count)return WXB_INVALID;for(u32 i=0;i<incoming_count;i++)if(incoming_records[i*WX_RECORD+24]!=1)return WXB_INVALID;}
 for(u32 i=0;i<live_count;i++){const u8*r=live_records+i*WX_RECORD;if(r[24]==2&&!habits)return WXB_INVALID; /* require separate durable revoke first */if(wfc_get32(r+12)>now)return WXB_INVALID;rows[n]=r;requested[n++]=0;}
 for(u32 i=0;i<incoming_count;i++){const u8*r=incoming_records+i*WX_RECORD;if((r[24]==2&&!habits)||!wxb_usable(r,now))return WXB_INVALID;u32 j=0;for(;j<n;j++)if(wxb_match(rows[j],r))break;
  if(j<n){const u8*old=rows[j];if(!wfc_equal(old,r,12))return WXB_INVALID;
   if(old[24]==1&&r[24]==2)continue; /* never turn history-derived data into a dynamic record */
   if(!wxb_newer(old,r))return WXB_INVALID;rows[j]=r;requested[j]=1;
  }else{rows[n]=r;requested[n++]=1;}
 }
 u32 dynamic=0;for(u32 i=0;i<n;i++)if(rows[i][24]==1&&wxb_usable(rows[i],now))dynamic++;
 if(dynamic>16&&!replace_dynamic)return WXB_DYNAMIC_CAPACITY;
 /* Stable canonical order within each bank: fresh dynamic first, then
  * freshest habits; incoming/old history does not affect physics. */
 for(u32 i=1;i<n;i++){const u8*r=rows[i];u8 q=requested[i];u32 j=i;while(j){const u8*p=rows[j-1];u32 rf=wfc_get32(r+12),pf=wfc_get32(p+12);int less=r[24]<p[24]||(r[24]==p[24]&&(r[24]==1?wfc_get32(r)<wfc_get32(p):(rf>pf||(rf==pf&&wfc_get32(r)<wfc_get32(p)))));if(!less)break;rows[j]=p;requested[j]=requested[j-1];j--;}rows[j]=r;requested[j]=q;}
 u32 h=0;for(u32 i=0;i<n&&*out_count<16;i++){const u8*r=rows[i];if(!wxb_usable(r,now))continue;if(r[24]==1){if((dynamic>16||replace_dynamic==2)&&!requested[i])continue;}else{if(h>=WXB_HABIT_MAX)continue;h++;}wfc_copy(out_records+(*out_count)++*WX_RECORD,r,WX_RECORD);}
 return WXB_OK;
}
#endif
