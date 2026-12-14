#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const u8* find_iq(void){
 for(int p=29;p+3<=qr_sync_len-2;){unsigned tag=qr_sync_buf[p],n=qr_sync_buf[p+1]|(qr_sync_buf[p+2]<<8);p+=3;assert(p+(int)n<=qr_sync_len-2);if(tag==0x0b){assert(n==IQ_BYTES);return qr_sync_buf+p;}p+=(int)n;}
 return 0;
}
int main(void){
 u32 now=100000u;hud_capture_clock=1;hud_capture_ms=now;pref.learn_history=1;ni_notice_pending=0;pref.weather_off=0;
 assert(a6_init(&a6_runtime.model,a6_compat,A6_TOTAL));a6_runtime.ready=1;a6_runtime.generation=route_data_generation;a6_runtime.region=atlas_route_region;
 a6_runtime.model.nodes[0]=(struct A6Moment){A6_RATIO_ONE*5/4,0,0,12};
 a6_runtime.model.nodes[2]=(struct A6Moment){A6_RATIO_ONE*3/2,0,0,8};
 a6_runtime.model.nodes[12]=(struct A6Moment){A6_RATIO_ONE*3/2,0,0,5};
 pr_state.weather[1][0]=(struct PrMoment){PR_ONE,4};pr_state.weather[1][1]=(struct PrMoment){PR_ONE+1024,4};pr_state.weather[1][3]=(struct PrMoment){PR_ONE+512,8};
 routeok=1;route_status=R_READY;gps.fix=mob_rmc_fix=1;mob_rmc_ms=now;route_n=2;route_head=0;route_result_cost=18000;trip.active=1;trip.count=1;trip.active_idx=0;
 pe_runtime.valid=1;pe_runtime.graph=route_data_generation;pe_runtime.revision=traffic_route_revision;pe_runtime.session=mob_session_generation;pe_runtime.model_count=12;pe_runtime.head=0;pe_runtime.count=2;pe_runtime.nominal=18000;pe_runtime.attempt_ms=now;
 pe_runtime.result=(struct PeResult){18000,21600,18000,14400,0};pe_runtime.robust=25200;pe_runtime.robust_support=14400;pe_runtime.point=(struct PePoint){27000,10000,4400};
 u8 b[IQ_BYTES];assert(intelligence_sync_encode(b,now)==IQ_BYTES);assert(b[0]==1&&b[1]==7&&a6_get(b+2)==12);assert(a6_get(b+6)==18000&&a6_get(b+10)==25200&&a6_get(b+14)==21600&&a6_get(b+22)==14400&&!a6_get(b+26));
 const u8*p=b+44+26;assert(a6_get(p)==A6_RATIO_ONE*3/2&&a6_get(p+4)==8&&p[8]==5&&p[17]==4&&p[20]==4);assert((p[21]|(p[22]<<8))==pr_weather_factor(&pr_state,1,1));
 assert(qr_sync_build()<=24);assert(find_iq()&&memcmp(find_iq(),b,IQ_BYTES)==0);
 /* Check active weather path and actual outlook snapshot through its production guards. */
 mob_rmc_generation++;mob_rmc_epoch=1800000000u-946684800u;pref.date_offset_days=0;assert(forecast_clock_bind(1800000000u,now));
 pe_runtime.weather_generation=pr_wx_generation;forecast_store_ready=1;forecast_live.count=1;
 forecast_route_state.valid=1;forecast_route_state.attempt_ms=now;forecast_route_state.revision=traffic_route_revision;forecast_route_state.graph=route_data_generation;forecast_route_state.head=route_head;forecast_route_state.count=route_n;forecast_route_state.nominal=route_result_cost;
 forecast_route_state.summary=(struct WxrSummary){.total_ds=18000,.samples=2,.outlook_kind=WXR_RAIN,.outlook_ds=6000,.rain_support_ds=9000};
 assert(intelligence_sync_encode(b,now)==IQ_BYTES&&b[1]==15&&a6_get(b+10)==27000&&a6_get(b+26)==4400&&a6_get(b+34)==9000&&b[42]==WXR_RAIN);
 assert(qr_sync_build()<=24&&find_iq()&&memcmp(find_iq(),b,IQ_BYTES)==0);
 const char*fixture=getenv("IQ_FIXTURE");if(fixture){FILE*f=fopen(fixture,"wb");assert(f);assert(fwrite(qr_sync_buf,1,qr_sync_len,f)==(size_t)qr_sync_len);fclose(f);}
 pref.weather_off=1;assert(intelligence_sync_encode(b,now)==IQ_BYTES&&b[1]==5&&a6_get(b+10)==25200);for(int c=0;c<8;c++)for(int k=17;k<26;k++)assert(!b[44+c*26+k]);
 route_head=1;assert(intelligence_sync_encode(b,now)==IQ_BYTES&&b[1]==1);route_head=0;
 pref.learn_history=0;assert(!intelligence_sync_encode(b,now));qr_sync_build();assert(!find_iq());pref.learn_history=1;
 a6_store_fault=1;assert(!intelligence_sync_encode(b,now));a6_store_fault=0;
 assert(phone_qr_command('S',0)&&qr_pill_active&&find_iq());qr_privacy_invalidate();assert(!qr_pill_active&&!qr_sync_len&&!phone_qr_command('A',0));
 /* Maximum capacity preserves original budget; all appended frames fit. */
 qr_sync_len=QR_SYNC_LEGACY_BYTES-2;assert(!qr_append_tlv(0x09,b,1));assert(qr_append_tlv(0x0b,b,IQ_BYTES));assert(qr_sync_len+2==QR_SYNC_MAX_BYTES);assert((QR_SYNC_MAX_BYTES+QR_SYNC_CHUNK_BYTES-1)/QR_SYNC_CHUNK_BYTES==QR_SYNC_MAX_FRAMES);
 /* Actual revocation entry points must abort the prebuilt QR, not only its encoder. */
 pref.weather_off=0;assert(phone_qr_command('S',0)&&qr_pill_active&&find_iq());(void)pr_weather_revoke();assert(!qr_pill_active&&!qr_sync_len&&!phone_qr_command('A',0));
 assert(phone_qr_command('S',0)&&qr_pill_active&&find_iq());a6_runtime_revoke();assert(!qr_pill_active&&!qr_sync_len&&!intelligence_sync_encode(b,now));
 puts("Intelligence sync: real kernel, selected ETA provenance, weather/history privacy and unchanged legacy frame budget PASS");return 0;
}
