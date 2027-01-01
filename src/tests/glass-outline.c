/* Compare the production alert rim with an independently integrated 2px
 * rounded-rectangle ring, including its partially covered corner pixels. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <math.h>
static int inside(double x,double y,double w,double h,double r){
 if(x<0||y<0||x>=w||y>=h)return 0;
 double dx=x<r?x-r:x>w-r?x-(w-r):0,dy=y<r?y-r:y>h-r?y-(h-r):0;
 return dx*dx+dy*dy<=r*r;
}
/* Measure actual ink in the two columns, including the speed-limit
 * number inside the sign. A unit change or a warning must not shift it. */
static void speed_clearance(void){
 const int widths[]={119,134,HUD_SIDE_W},values[]={8,43,108,188};
 gps.fix=roadctx.valid=1;
 for(int units=1;units<=2;units++)for(int i=0;i<4;i++)for(int over=0;over<2;over++){
  pref.units=units;roadctx.speed_flags=units==2?2:0;
  int v=values[i];roadctx.speed=over?(v<10?5:v<100?40:v==108?100:60):v;
  gps.mph10=units==2?v*10:(v*1000000+80467)/160934;
  dial.valid=0;speed_sample(1000);assert(speed_excess()==v-roadctx.speed);
  struct HudCard card={0};card.flags=1;
  append_int(card.title,sizeof(card.title),v);
  append_int(card.detail,sizeof(card.detail),roadctx.speed);
  for(int j=0;j<3;j++){
   struct HudBox b=hud_box(12,180,widths[j],DASH_PILL_H);
   fill(0,0,W,H,0);dash_speed(b,&card,2000);
   int first=b.h,last=-1,caption=b.h,rail=0,sign=b.h,end=-1;
   for(int y=0;y<b.h;y++)for(int x=0;x<b.w;x++){
    u16 pixel=fb[(b.y+y)*W+b.x+x];if(!pixel)continue;
    if(x<b.w-52){
     assert(y>=6&&y<b.h-4);
     if(y<39){if(y<first)first=y;last=y;}
     else if(y<caption)caption=y;
    }else if(y>=45)rail++;
    else if(y>=12&&y<36&&iabs32(x-(b.w-29))<=10&&((pixel>>5)&63)>44){
     if(y<sign)sign=y;
     end=y;
    }
   }
   assert(last>=20&&caption<b.h-4&&caption-last>=5&&rail>40);
   assert(end>sign&&iabs32(first+last-sign-end)<=2);
  }
 }
}
/* Measure the painted arrow and both sets of digits independently.
 * The tail of "yd" must never move the numbers above the limit. */
static void reduction_alignment(void){
 const int distances[]={10,90,137,150,310},limits[]={5,30,100};
 const int room[]={36,40,45,49,53}; /* deck, Split and Full Map */
 const int cx=120,cy=40;
 dial.hide=0;dial.drop_at=0;
 for(int units=1;units<=2;units++)for(int i=0;i<5;i++)for(int j=0;j<3;j++)for(int k=0;k<5;k++){
  pref.units=units;dial.drop=limits[j];dial.metres=distances[i];
  int right=cx+room[k];
  char limit[8]="";append_int(limit,sizeof(limit),limits[j]);
  int number=21+width(limit,1);
  int digits=i==0||(units==1&&distances[i]==90)?2:3;
  int suffix=number+digits*width("0",1);
  fill(0,0,W,H,0);speed_reduction(cx,cy,right,500);
  int start=-1,top[]={H,H,H},bottom[]={-1,-1,-1};
  for(int x=0;x<W;x++)for(int y=cy-12;y<=cy+12;y++)if(fb[y*W+x]){
   assert(x<right);
   if(start<0)start=x;
   int dx=x-start;
   /* The last digit is followed by a space and a unit suffix. */
   if(dx>=suffix)continue;
   int part=dx<10?0:dx<number?1:2;
   if(y<top[part])top[part]=y;
   if(y>bottom[part])bottom[part]=y;
  }
  assert(top[1]==top[2]&&bottom[1]==bottom[2]);
  for(int p=0;p<3;p++)assert(top[p]<bottom[p]&&top[p]+bottom[p]==2*cy);
 }
}
/* All graduations meet the rail and both end ticks stay inside it,
 * including double-width graduations and the red overspeed region. */
static void scale_endpoints(void){
 const int styles[]={AP_LAGUNA,AP_SCENIC,AP_CLIO_ORANGE};
 const int widths[]={51,60,66,208,238};
 gps.fix=roadctx.valid=1;roadctx.speed_flags=pref.units=2;
 roadctx.speed=40;gps.mph10=213;dial.valid=0;speed_sample(1000);
 for(int j=0;j<3;j++)for(int k=0;k<5;k++)for(int large=0;large<=1;large++){
  ap_preset(&appearance,styles[j]);apply_palette(1);
  int x=40,y=80,w=widths[k],ticks=4*((large||w>=100)?speed_scale_sub(dial.step):2);
  fill(0,0,W,H,0);speed_scale(x,y,w,large,2000);
  for(int i=0;i<=ticks;i++){
   int col=x+((w-1)*i+ticks/2)/ticks;
   assert(fb[(y-1)*W+col]&&fb[y*W+col]);
  }
  for(int row=y-(large?10:(w>=100?4:3));row<y+(large?4:2);row++){
   assert(!fb[row*W+x-1]&&!fb[row*W+x+w]);
   assert(fb[row*W+x]&&fb[row*W+x+w-1]);
  }
 }
}
int main(void){
 const int x0=30,y0=40,w=128,h=43;
 fill(0,0,W,H,0);hud_glass_background_changed();
 hud_glass_surface_rim((struct HudBox){x0,y0,w,h,256},0,0xffff,16,256,1);
 double worst=0,error=0;int count=0;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  unsigned covered=0;
  for(int sy=0;sy<16;sy++)for(int sx=0;sx<16;sx++){
   double px=x+(sx+.5)/16,py=y+(sy+.5)/16;
   covered+=inside(px,py,w,h,10)&&!inside(px-2,py-2,w-4,h-4,8);
  }
  double expected=covered/256.0,actual=(fb[(y0+y)*W+x0+x]>>11)/31.0/(15.0/16.0);
  double d=fabs(expected-actual);if(d>worst)worst=d;error+=d*d;count++;
  assert(fb[(y0+y)*W+x0+x]==fb[(y0+y)*W+x0+w-1-x]||fabs(actual-(fb[(y0+y)*W+x0+w-1-x]>>11)/31.0/(15.0/16.0))<.04);
 }
 assert(worst<.18&&sqrt(error/count)<.025);
 /* Straight parts occupy exactly two pixels, with a clear glass interior. */
 assert(fb[(y0+20)*W+x0]&&fb[(y0+20)*W+x0+1]&&!fb[(y0+20)*W+x0+2]);
 assert(fb[y0*W+x0+60]&&fb[(y0+1)*W+x0+60]&&!fb[(y0+2)*W+x0+60]);
 /* The inset keeps the same occupied bounds, irrespective of rim thickness. */
 struct HudBox outer={8,DASH_PILL_Y,128,DASH_PILL_H,256};
 struct HudCard speed={0};copystr(speed.title,sizeof(speed.title),"8");copystr(speed.detail,sizeof(speed.detail),"30");
 for(int night=0;night<2;night++){
  apply_palette(night);fill(0,0,W,H,0);hud_glass(outer,0);
  u16 border[W];for(int x=0;x<outer.w;x++)border[x]=fb[outer.y*W+outer.x+x];
  speed.box=outer;dash_speed(outer,&speed,0);
  for(int x=0;x<outer.w;x++)assert(border[x]==fb[outer.y*W+outer.x+x]);
 }
 /* Same geometry and unchanged backdrop exercise the cache across settings. */
 for(int night=0;night<2;night++)for(int preset=AP_FACTORY;preset<=AP_CUSTOM;preset++){
  ap_preset(&appearance,preset==AP_CUSTOM?AP_CLIO_ORANGE:preset);
  if(preset==AP_CUSTOM)appearance.color[night][AP_HUD]^=1;
  apply_palette(night);
  unsigned weights[]={night?12u:11u,night?11u:10u,16u,14u};
  for(int role=AP_HUD;role<=AP_MENU;role++){
   hud_glass_background_changed();
   for(int level=0;level<4;level++){
    pref.glass=level;fill(0,0,W,H,0);hud_glass_frame_begin();
    hud_glass_role(outer,0,role);
    assert(hud_glass_cache[0].frost==weights[level]);
    u16 pixel=fb[(outer.y+20)*W+outer.x+60];
    if(level==2)assert(pixel==hud_glass_cache[0].tint);
    fill(0,0,W,H,0);hud_glass_frame_begin();
    hud_glass_role_accent(outer,role,0x1234);
    assert(pixel==fb[(outer.y+20)*W+outer.x+60]);
   }
  }
 }
 speed_clearance();scale_endpoints();reduction_alignment();
 printf("Glass outline: independent 2px ring integration (max error %.4f), even corners/sides, AA and inset clearance in both themes passed.\n",worst);
}
