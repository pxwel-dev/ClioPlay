/* Unpublished WFC2 disk migration only. Validate complete old bytes before
 * atomically replacing the derived cache with empty H2. No decoding, query,
 * transfer, bank planning, or old cache object is exposed to production. */
#ifndef CLIO_FORECAST_RETIRED_CACHE_H
#define CLIO_FORECAST_RETIRED_CACHE_H
#include "forecast_transfer.h"
static int retired_wfc2_record_valid(const u8*p){
 long long lat=wfc_signed32(wfc_get32(p+4)),lon=wfc_signed32(wfc_get32(p+8));u32 f=wfc_get32(p+12),issue=wfc_get32(p+16),start=wfc_get32(p+20);
 if(!wfc_get32(p)||lat< -900000||lat>900000||lon< -1800000||lon>=1800000||!wfc_utc_valid(f)||!wfc_utc_valid(start)||start%3600u||start>f||f-start>=3600u||start>WFC_UTC_MAX-86400u||(issue&&(!wfc_utc_valid(issue)||issue>f)))return 0;
 if((p[24]!=1&&p[24]!=2)||p[25]!=1||p[26]||p[27])return 0;
 const u8 limits[7]={230,200,200,15,12,20,7};int any=0;
 for(u32 i=0;i<8;i++){const u8*k=p+28+8*i;if(k[7]>=128||(!i&&k[4]!=255))return 0;for(u32 j=0;j<7;j++){if(k[j]==255)continue;if(k[j]>limits[j]&&!(j==0&&k[j]==253))return 0;any=1;}if(k[7]&63)any=1;}return any;
}
static int retired_wfc2_records_valid(const u8*p,u32 count){if(count>16)return 0;for(u32 i=0;i<count;i++){const u8*a=p+i*WX_RECORD;if(!retired_wfc2_record_valid(a))return 0;for(u32 j=0;j<i;j++){const u8*b=p+j*WX_RECORD;if(wfc_get32(a)==wfc_get32(b)||wfc_same_location(a,b))return 0;}}return 1;}
static int retired_wfc2_snapshot_valid(const u8*p,u32 n){return n>=16&&n<=WX_SNAPSHOT_MAX&&p[0]=='W'&&p[1]=='F'&&p[2]=='C'&&p[3]=='2'&&p[4]==2&&p[5]<=16&&!p[6]&&!p[7]&&n==16+p[5]*WX_RECORD&&wfc_get32(p+8)==n-16&&wfc_get32(p+12)==wfc_crc(p,n)&&retired_wfc2_records_valid(p+16,p[5]);}
#endif
