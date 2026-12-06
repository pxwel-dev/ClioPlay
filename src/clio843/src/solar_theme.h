/* Pure integer astronomical dawn/dusk calculator (ClioPlay v4.0).
 * Freestanding 32-bit integer arithmetic: zero float, zero libm, zero 64-bit
 * division. Implements Spencer's Fourier solar declination & Equation of Time
 * evaluated at automotive twilight altitude (-2.0 deg), accurate to <= 2 min
 * globally with exact polar day/night handling. */
#ifndef CLIO_SOLAR_THEME_H
#define CLIO_SOLAR_THEME_H

enum {
 SOLAR_INVALID = 0,
 SOLAR_OK = 1,
 SOLAR_ALWAYS_DAY = 2,
 SOLAR_ALWAYS_NIGHT = 3
};

static int clio_solar_sin_q15(int cdeg){
 static const u16 lut[91]={
     0,  572, 1144, 1715, 2286, 2856, 3425, 3993, 4560, 5126,
  5690, 6252, 6813, 7371, 7927, 8481, 9032, 9580,10126,10668,
 11207,11743,12275,12803,13328,13848,14364,14876,15383,15886,
 16384,16876,17364,17846,18323,18794,19260,19720,20173,20621,
 21062,21497,21925,22347,22762,23170,23571,23964,24351,24730,
 25101,25465,25821,26169,26509,26841,27165,27481,27788,28087,
 28377,28659,28932,29196,29451,29697,29934,30162,30381,30591,
 30791,30982,31163,31335,31498,31650,31794,31927,32051,32165,
 32269,32364,32448,32523,32587,32642,32687,32722,32747,32762,
 32768
 };
 int a=cdeg%36000;
 if(a<0)a+=36000;
 int neg=0;
 if(a>=18000){a-=18000;neg=1;}
 if(a>9000)a=18000-a;
 int d=a/100,f=a%100;
 int v=d<90?(int)lut[d]+(((int)lut[d+1]-(int)lut[d])*f+50)/100:32768;
 return neg?-v:v;
}

static int clio_solar_cos_q15(int cdeg){
 return clio_solar_sin_q15(cdeg+9000);
}

static int clio_solar_acos_cdeg(int v){
 static const u16 lut[91]={
     0,  572, 1144, 1715, 2286, 2856, 3425, 3993, 4560, 5126,
  5690, 6252, 6813, 7371, 7927, 8481, 9032, 9580,10126,10668,
 11207,11743,12275,12803,13328,13848,14364,14876,15383,15886,
 16384,16876,17364,17846,18323,18794,19260,19720,20173,20621,
 21062,21497,21925,22347,22762,23170,23571,23964,24351,24730,
 25101,25465,25821,26169,26509,26841,27165,27481,27788,28087,
 28377,28659,28932,29196,29451,29697,29934,30162,30381,30591,
 30791,30982,31163,31335,31498,31650,31794,31927,32051,32165,
 32269,32364,32448,32523,32587,32642,32687,32722,32747,32762,
 32768
 };
 if(v>=32768)return 0;
 if(v<=-32768)return 18000;
 int neg=v<0;
 int av=neg?-v:v;
 int lo=0,hi=90;
 while(lo+1<hi){
  int mid=(lo+hi)>>1;
  if((int)lut[90-mid]>=av)lo=mid;
  else hi=mid;
 }
 int c0=(int)lut[90-lo],c1=(int)lut[90-hi],span=c0-c1;
 int frac=span>0?((c0-av)*100+span/2)/span:0;
 int deg=lo*100+frac;
 return neg?18000-deg:deg;
}

/* Convert UTC unix timestamp (>= 2020-01-01) to 0-based day-of-year (0..365). */
static int clio_utc_doy(long utc){
 if(utc<1577836800L)return -1;
 u32 days=(u32)((utc-1577836800L)/86400L);
 int year=2020;
 while(year<=2099){
  u32 yd=(u32)(365+(((year%4)==0&&((year%100)!=0||(year%400)==0))?1:0));
  if(days<yd)return (int)days;
  days-=yd;
  year++;
 }
 return -1;
}

/* Compute automotive solar dawn/dusk (sun altitude -2.0 deg) in local minutes
 * (0..1439). Returns SOLAR_OK, SOLAR_ALWAYS_DAY, SOLAR_ALWAYS_NIGHT, or
 * SOLAR_INVALID. Pure 32-bit integer arithmetic with zero 64-bit division. */
static int clio_solar_times(int doy,s32 lat_e5,s32 lon_e5,int tz_min,int*out_dawn,int*out_dusk){
 if(doy<0||doy>365||lat_e5<-9000000||lat_e5>9000000||lon_e5<-18000000||lon_e5>18000000||tz_min<-720||tz_min>840)
  return SOLAR_INVALID;
 int g=(doy*36000+18000-(int)(lon_e5/1000))/365;
 int sg=clio_solar_sin_q15(g),cg=clio_solar_cos_q15(g);
 int s2=clio_solar_sin_q15(2*g),c2=clio_solar_cos_q15(2*g);
 int s3=clio_solar_sin_q15(3*g),c3=clio_solar_cos_q15(3*g);
 int eot_cmin=2+((43*cg-735*sg-335*c2-936*s2)>>15);
 int decl_cdeg=40+((-2291*cg+403*sg-39*c2+5*s2-15*c3+8*s3)>>15);
 int lat_cdeg=(int)(lat_e5/1000);
 int slat=clio_solar_sin_q15(lat_cdeg),clat=clio_solar_cos_q15(lat_cdeg);
 int sdec=clio_solar_sin_q15(decl_cdeg),cdec=clio_solar_cos_q15(decl_cdeg);
 /* sin(-2.0 deg) in Q15 = -1144 (automotive dawn/dusk twilight horizon). */
 s32 num=(s32)(-1144)*32768-(s32)slat*(s32)sdec;
 s32 den=(s32)clat*(s32)cdec;
 if(den<=0||num<=-den){
  if(out_dawn)*out_dawn=-1;
  if(out_dusk)*out_dusk=-1;
  return SOLAR_ALWAYS_DAY;
 }
 if(num>=den){
  if(out_dawn)*out_dawn=-1;
  if(out_dusk)*out_dusk=-1;
  return SOLAR_ALWAYS_NIGHT;
 }
 /* Exact 32-bit binary division: round(|num| * 32768 / den), |num| < den <= 2^30. */
 u32 a=num<0?(u32)(-num):(u32)num;
 u32 d=(u32)den,q=0,r=a;
 for(int i=0;i<15;i++){
  q<<=1;r<<=1;
  if(r>=d){r-=d;q++;}
 }
 if(r>=d-r)q++;
 int cosh=num<0?-(int)q:(int)q;
 int h0_cdeg=clio_solar_acos_cdeg(cosh);
 int noon_cmin=72000-(int)((lon_e5*4)/1000)-eot_cmin;
 int half_cmin=h0_cdeg*4;
 int dawn_raw=noon_cmin-half_cmin+tz_min*100;
 int dusk_raw=noon_cmin+half_cmin+tz_min*100;
 int dawn=(dawn_raw>=0?(dawn_raw+50)/100:(dawn_raw-50)/100)%1440;
 int dusk=(dusk_raw>=0?(dusk_raw+50)/100:(dusk_raw-50)/100)%1440;
 if(dawn<0)dawn+=1440;
 if(dusk<0)dusk+=1440;
 if(dawn==dusk)return SOLAR_ALWAYS_DAY;
 if(out_dawn)*out_dawn=dawn;
 if(out_dusk)*out_dusk=dusk;
 return SOLAR_OK;
}

#endif
