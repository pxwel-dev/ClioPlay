/* Selected H2/WFC3 codec and query: 28 metadata bytes, 505 LSB-first
 * stream bits and seven zero padding bits. */
#ifndef CLIO_FORECAST_H2_H
#define CLIO_FORECAST_H2_H
#include "forecast_query.h"
#include "forecast_transfer.h"
#define WFC3_RECORD WX_RECORD
#define WFC3_MAX WX_SNAPSHOT_MAX
struct Wfc3Cache {u32 count;u8 records[16][WFC3_RECORD];};
static const u8 h2_width[8]={8,8,8,5,5,5,4,7};
static const u8 h2_count[8]={6,6,8,12,12,6,5,25};
static const u16 h2_bit[8]={0,48,96,160,220,280,310,330};
static const u8 h2_hours[7][12]={
 {0,3,6,12,18,24},{0,3,6,12,18,24},{0,1,2,3,6,12,18,24},
 {0,1,2,3,4,5,6,9,12,15,18,24},{0,1,2,3,4,5,6,9,12,15,18,24},
 {0,3,6,12,18,24},{0,3,6,12,24}};
/* Visibility in units of 10m, rain in .01 mm/h; values are lower bounds. */
static const u16 h2_vis[31]={0,5,10,15,20,30,40,50,60,75,90,100,125,150,200,250,300,400,500,600,750,900,1000,1250,1500,2000,2500,3000,5000,7500,10000};
static const u16 h2_rain[31]={0,1,5,10,20,30,50,75,100,125,150,200,250,300,400,500,600,750,900,1000,1250,1500,1750,2000,2500,3000,4000,5000,10000,20000,50000};
static u8 h2_get(const u8*r,u32 field,u32 knot){
 u32 w=h2_width[field],b=h2_bit[field]+w*knot,i=28+b/8,shift=b%8;
 u32 v=r[i];if(shift+w>8)v|=(u32)r[i+1]<<8;
 return (u8)((v>>shift)&((1u<<w)-1u));
}
static int h2_code_valid(u32 f,u8 v){
 static const u8 max[7]={230,200,200,30,30,20,7};
 return f==7||v==(1u<<h2_width[f])-1u||v<=max[f]||(f==0&&v==253);
}
static int wfc3_record_valid(const u8*p){
 long long lat=wfc_signed32(wfc_get32(p+4)),lon=wfc_signed32(wfc_get32(p+8));u32 f=wfc_get32(p+12),issue=wfc_get32(p+16),start=wfc_get32(p+20);
 if(!wfc_get32(p)||lat< -900000||lat>900000||lon< -1800000||lon>=1800000||!wfc_utc_valid(f)||!wfc_utc_valid(start)||start%3600u||start>f||f-start>=3600u||start>WFC_UTC_MAX-86400u||(issue&&(!wfc_utc_valid(issue)||issue>f)))return 0;
 if((p[24]!=1&&p[24]!=2)||p[25]!=1||p[26]||p[27]||(p[91]&254u)||h2_get(p,4,0)!=31)return 0;
 int any=0;for(u32 j=0;j<8;j++)for(u32 k=0;k<h2_count[j];k++){
  u8 v=h2_get(p,j,k);if(!h2_code_valid(j,v))return 0;
  if(j==7?(v&63u)!=0:v!=(1u<<h2_width[j])-1u)any=1;
 }return any;
}
/* Flattened streams in field order; codes use each field's all-ones
 * missing sentinel. No allocation; failed pack does not yield valid output. */
static int h2_pack(u8*out,const u8*meta,const u8*codes,u32 count){
 if(!out||!meta||!codes||count!=80u)return 0;
 wfc_copy(out,meta,28);for(u32 i=28;i<92;i++)out[i]=0;
 u32 pos=0,k=0;for(u32 f=0;f<8;f++)for(u32 j=0;j<h2_count[f];j++){
  u8 v=codes[k++];if(!h2_code_valid(f,v))return 0;
  for(u32 b=0;b<h2_width[f];b++,pos++)out[28+pos/8]|=(u8)(((v>>b)&1u)<<(pos%8));
 }return wfc3_record_valid(out);
}
static int wfc3_records_valid(const u8*p,u32 count){if(count>16)return 0;for(u32 i=0;i<count;i++){const u8*a=p+i*92;if(!wfc3_record_valid(a))return 0;for(u32 j=0;j<i;j++){const u8*b=p+j*92;if(wfc_get32(a)==wfc_get32(b)||wfc_same_location(a,b))return 0;}}return 1;}
static int wfc3_snapshot_valid(const u8*p,u32 n){return p&&n>=16&&n<=WFC3_MAX&&p[0]=='W'&&p[1]=='F'&&p[2]=='C'&&p[3]=='3'&&p[4]==3&&p[5]<=16&&!p[6]&&!p[7]&&n==16+p[5]*92u&&wfc_get32(p+8)==n-16&&wfc_get32(p+12)==wfc_crc(p,n)&&wfc3_records_valid(p+16,p[5]);}
static u32 wfc3_encode(const struct Wfc3Cache*c,u8*p,u32 cap){if(!c||!p||!wfc3_records_valid((const u8*)c->records,c->count))return 0;u32 n=16+c->count*92;if(cap<n)return 0;p[0]='W';p[1]='F';p[2]='C';p[3]='3';p[4]=3;p[5]=(u8)c->count;p[6]=p[7]=0;wfc_put32(p+8,n-16);wfc_copy(p+16,(const u8*)c->records,n-16);wfc_put32(p+12,wfc_crc(p,n));return n;}
static int wfc3_load(const u8*p,u32 n,struct Wfc3Cache*c){if(!c||!wfc3_snapshot_valid(p,n))return 0;c->count=p[5];wfc_copy((u8*)c->records,p+16,c->count*92);return 1;}
static int h2_decode(u8 v,u32 f,s32*out){if(v==(1u<<h2_width[f])-1u)return 0;if(f==3){*out=(s32)h2_vis[v]*10;return 1;}if(f==4){*out=h2_rain[v];return 1;}return wxq_decode(v,f,out);}
static int h2_anchor(const u8*r,u32 now,u32 query,s32 lat,s32 lon,int habits,struct WxqAnchor*a){
 if(!wfc3_record_valid(r)||(r[24]==2&&!habits))return 0;
 u32 f=wfc_get32(r+12),issue=wfc_get32(r+16),start=wfc_get32(r+20),origin=issue?issue:f;
 if(f>now||now-origin>WFC_MAX_AGE_S||query<start||query-start>86400u)return 0;
 u32 d=wxq_distance_dm(lat,lon,(s32)wfc_signed32(wfc_get32(r+4))*10,(s32)wfc_signed32(wfc_get32(r+8))*10);
 if(d>10000u)return 0;
 u32 offset=query-start;
 a->fetched_utc=f;a->id=wfc_get32(r);a->d=(u16)d;a->lead=wxq_lead_q8(query-origin);a->stale=now-origin>WFC_FRESH_S;a->valid=a->below=0;
 /* Preceding-hour semantics: exactly at a knot use that hour; between
  * knots use the next hourly interval. Hour zero is instantaneous. */
 a->hazard=h2_get(r,7,udiv32(offset+3599u,3600u));
 for(u32 j=0;j<7;j++){
  u32 k=0;while(k+1<h2_count[j]&&offset>(u32)h2_hours[j][k]*3600u)k++;
  u32 hi=(u32)h2_hours[j][k]*3600u,lo=k?(u32)h2_hours[j][k-1]*3600u:0;
  s32 y=0,x=0;int kind=h2_decode(h2_get(r,j,k),j,&y);
  if(k&&offset!=hi&&j!=4){int before=h2_decode(h2_get(r,j,k-1),j,&x);
   if(j==6){if(offset-lo<=hi-offset){kind=before;y=x;}}
   else if(kind==1&&before==1)y=wxq_interp(x,y,offset-lo,hi-lo);
   else if(kind!=2||before!=2)kind=0;
  }
  a->value[j]=y;if(kind==1)a->valid|=(u8)(1u<<j);else if(kind==2)a->below|=(u8)(1u<<j);
 }return 1;
}
static int h2_query(const struct Wfc3Cache*c,u32 now,u32 query,s32 lat,s32 lon,int habits,int mode,struct WxqResult*out){
 if(!out)return 0;for(u32 i=0;i<sizeof(*out);i++)((u8*)out)[i]=0;
 if(!c||c->count>16||!wfc_utc_valid(now)||!wfc_utc_valid(query)||query<now||wxq_abs(lat)>9000000u||wxq_abs(lon)>18000000u||mode<0||mode>2)return 0;
 struct WxqAnchor a[16];u32 n=0;for(u32 i=0;i<c->count;i++)if(h2_anchor(c->records[i],now,query,lat,lon,habits,&a[n]))n++;
 return wxq_aggregate(a,n,mode,out);
}
#endif
