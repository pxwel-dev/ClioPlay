/* H2 staged transfer and elastic arbitration.
 * Prepare/revoke only build candidates; persist before ACK. */
#ifndef CLIO_FORECAST_H2_BANKS_H
#define CLIO_FORECAST_H2_BANKS_H
#include "forecast_h2.h"
#include "forecast_banks.h"
static int h2_bank_plan(const struct Wfc3Cache*live,const struct Wfc3Cache*incoming,u32 now,int habits,int replace,struct Wfc3Cache*out){
 if(!live||!incoming||!out||live==out||incoming==out||!wfc_utc_valid(now)||!wfc3_records_valid((const u8*)live->records,live->count)||!wfc3_records_valid((const u8*)incoming->records,incoming->count))return WXB_INVALID;
 return wxb_plan_records((const u8*)live->records,live->count,(const u8*)incoming->records,incoming->count,now,habits,replace,(u8*)out->records,&out->count);
}
static int h2_bank_revoke(const struct Wfc3Cache*live,struct Wfc3Cache*out){
 if(!live||!out||live==out||!wfc3_records_valid((const u8*)live->records,live->count))return 0;
 out->count=0;for(u32 i=0;i<live->count;i++)if(live->records[i][24]==1)wfc_copy(out->records[out->count++],live->records[i],92);return 1;
}
/* Validate H2 at prepare; one shared byte-staging buffer. */
static int h2_prepare(const struct ForecastTransfer*t,u32 batch,u32 ms,const struct WfcClock*clock,int habits,int replace,const struct Wfc3Cache*live,struct Wfc3Cache*out){
 u32 now;if(!t||!clock||!live||!out||live==out||!wx_transfer_current(t,batch,ms)||t->received!=t->length||!wfc_clock_now(clock,ms,&now)||!wfc3_snapshot_valid(t->bytes,t->length)||!wfc3_records_valid((const u8*)live->records,live->count)||(replace&&!t->bytes[5]))return WXB_INVALID;
 return wxb_plan_records((const u8*)live->records,live->count,t->bytes+16,t->bytes[5],now,habits,replace,(u8*)out->records,&out->count);
}
#endif
