/* Public regional summaries only. Native e5 input, e2 output; no raw history export.
 * Longitude cells have approximately constant physical width within a latitude band.
 * Not a formal anonymity guarantee. Link re-snaps public coordinates before HTTP. */
#ifndef CLIO_FORECAST_REGIONS_H
#define CLIO_FORECAST_REGIONS_H
struct WxRegion {s16 lat,lon;};
static int wx_region_equal(struct WxRegion a,struct WxRegion b){return a.lat==b.lat&&a.lon==b.lon;}
static int wx_region_less(struct WxRegion a,struct WxRegion b){return a.lat<b.lat||(a.lat==b.lat&&a.lon<b.lon);}
static s32 wx_round_div(s32 x,u32 d){return x<0?-(s32)udiv32((u32)(-x)+d/2,d):(s32)udiv32((u32)x+d/2,d);}
static struct WxRegion wx_region(s32 lat,s32 lon){
 /* 4005 odd latitude bands approximated in e5. Centre grid anchored
  * on equator, poles clamped; longitude band uses centre latitude, not raw lat. */
 const u32 step=4494u;
 s32 y=wx_round_div(lat,step)*(s32)step;if(y>9000000)y=9000000;if(y< -9000000)y=-9000000;
 u32 cq=(u32)coslat_q15(y),cols=udiv32(8007u*cq+32766u,32767u);if(!cols)cols=1;
 u32 dx=udiv32(36000000u+cols/2u,cols);if(!dx)dx=36000000u;
 s32 x=lat==9000000||lat== -9000000?0:wx_round_div(lon==18000000?-18000000:lon,dx)*(s32)dx;
 while(x>=18000000)x-=36000000;while(x< -18000000)x+=36000000;
 s32 x2=wx_round_div(x,1000);if(x2==18000)x2=-18000;
 return (struct WxRegion){(s16)wx_round_div(y,1000),(s16)x2};
}
static void wx_region_sort(struct WxRegion*r,unsigned n){for(unsigned i=1;i<n;i++){struct WxRegion x=r[i];unsigned j=i;while(j&&wx_region_less(x,r[j-1])){r[j]=r[j-1];j--;}r[j]=x;}}
static unsigned wx_region_add(struct WxRegion*r,unsigned n,unsigned cap,struct WxRegion x){for(unsigned i=0;i<n;i++)if(wx_region_equal(x,r[i]))return n;if(n<cap)r[n++]=x;return n;}
/* Sample actual remaining current-leg road geometry, not a straight chord.
 * At most 16 samples incl endpoints. Optional QR summary only; no live path
 * request, atlas future legs or guarantee of full corridor coverage. */
static unsigned wx_route_regions(struct WxRegion out[16]){
 if(pref.weather_off||!trip.active||route_status!=R_READY||route_head<0||route_n<=route_head||route_n>ROUTE_PATH_MAX)return 0;
 u32 total=0;for(int i=route_head+1;i<route_n;i++)total=sat_add32(total,route_seg_m[i]);
 unsigned n=0;int i=route_head;u32 along=0;
 for(unsigned k=0;k<16;k++){
  u32 target=udiv32(total,15u)*k+udiv32((total%15u)*k,15u);
  while(i+1<route_n&&along<target){i++;along=sat_add32(along,route_seg_m[i]);}
  int j=k==15?route_n-1:i;struct MobPoint p={route_lat[j],route_lon[j]};if(!mob_point_ok(p))return 0;
  n=wx_region_add(out,n,16,wx_region(p.lat,p.lon));
 }
 wx_region_sort(out,n);return n;
}
#endif
