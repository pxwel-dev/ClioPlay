#ifndef CLIO_BOOT_ART_H
#define CLIO_BOOT_ART_H
#include "splash_icon.h"
static u16 spl_accent,spl_base,spl_ink;
static unsigned boot_bayer(unsigned x,unsigned y);
static void spl_tile(int ix,int iy,u16 colour,int branded,int night){
 /* Composite canvas, blue tile and white mark once per pixel. The masks are
  * sampled offline, so smooth edges add no large buffer or boot-time sampling.
  * A single composite avoids a dark seam around the white arrow. */
 for(int y=0;y<SPL_ICON_SIZE;y++){
  int d=SPL_ICON_SIZE-1;
  int k=256-48*y/d;
  u16 blue=rgb(ap_chan(colour,0)*k>>8,ap_chan(colour,1)*k>>8,ap_chan(colour,2)*k>>8);
  u16 mark=branded?(night?rgb(5,14,24):0xffff):(ap_lum(colour)>3000?rgb(5,14,24):0xffff);
  for(int x=0;x<SPL_ICON_SIZE;x++){
   int i=y*SPL_ICON_SIZE+x,a=spl_icon_outer[i],white=spl_icon_arrow[i];if(!a)continue;
   /* Dither the cabin tile in RGB565 component space before compositing. */
   if(branded){
    int t=4*boot_bayer(x,y);
    blue=(u16)(((((colour>>11)*k+t)>>8)<<11)|(((((colour>>5)&63)*k+t)>>8)<<5)|(((colour&31)*k+t)>>8));
   }
   u16 bg=fb[(iy+y)*W+ix+x];int tile=a-white;
   int r=(((bg>>11)&31)*(64-a)+((blue>>11)&31)*tile+(mark>>11)*white+32)>>6;
   int g=(((bg>>5)&63)*(64-a)+((blue>>5)&63)*tile+((mark>>5)&63)*white+32)>>6;
   int b=((bg&31)*(64-a)+(blue&31)*tile+(mark&31)*white+32)>>6;
   px(ix+x,iy+y,(u16)((r<<11)|(g<<5)|b));
  }
 }
}
static void spl_icon(int ix,int iy,int night){spl_tile(ix,iy,spl_accent,0,night);}
/* Soft, procedural backdrop: no map I/O or image decoding at boot. Colour
 * remains eight-bit until the final screen-anchored ordered RGB565 write. */
struct BootColour {int r,g,b;};
static struct BootColour boot_backdrop(int x,int y,int night){
 /* A pair of curved lanes recede into a quiet centre. All work is
  * integer, and the two masks below fade out before reaching the logo. */
 int dx=x<240?239-x:x-240,dy=y-108;
 int energy=56000-dx*dx-dy*dy;
 int q=energy>0?energy>>11:0;
 int t=dx-110;
 if(t>0){
  int d=(y-113)*8-t*t/19;
  int fade=t>80?80:t;
  int band=d+96;
  if(band>0&&band<256)q+=((256-band)*fade)>>9;
  for(int i=0;i<5;i++){
   int a=d-(i-2)*(26+t/3);if(a<0)a=-a;
   if(a<10)q+=((10-a)*fade*(i==2?6:2))>>5;
  }
 }
 if(q>224)q=224;
 int base=night?224:236;
 int r=ap_chan(spl_base,0),g=ap_chan(spl_base,1),b=ap_chan(spl_base,2);
 int neutral=night?0:255;
 r=(r*base+neutral*(256-base))>>8;
 g=(g*base+neutral*(256-base))>>8;
 b=(b*base+neutral*(256-base))>>8;
 return (struct BootColour){r+(((int)ap_chan(spl_accent,0)-r)*q>>8),
  g+(((int)ap_chan(spl_accent,1)-g)*q>>8),b+(((int)ap_chan(spl_accent,2)-b)*q>>8)};
}
static unsigned boot_bayer(unsigned x,unsigned y){
 unsigned v=0;for(unsigned bit=0;bit<3;bit++)v=(v<<2)|(((x>>bit&1u)^(y>>bit&1u))<<1)|(y>>bit&1u);return v;
}
static u16 boot_colour(struct BootColour c,int x,int y){
 unsigned d=boot_bayer((unsigned)x,(unsigned)y);int r=(c.r*8+(int)d)>>6,g=(c.g*16+(int)d)>>6,b=(c.b*8+(int)d)>>6;
 if(r>31)r=31;if(g>63)g=63;if(b>31)b=31;return (u16)((r<<11)|(g<<5)|b);
}
/* The splash precedes runtime selection. Only a plain SD boot has a
 * known version at this point. Never infer trial success from a file. */
#ifdef HOST_TEST
#define SPL_CARD CLIO_HOST_ROOT "clio843/"
#else
#define SPL_CARD "./clio843/"
#endif
static int spl_sd_boot(void){
 static const char*markers[]={SPL_CARD "ota.cur",SPL_CARD "ota.nxt",SPL_CARD "ota.try"};
 for(unsigned i=0;i<3;i++){
  long fd=s_open(markers[i],0,0);
  if(fd>=0){s_close(fd);return 0;}
 }
 return 1;
}
/* Side instruments are drawn directly at panel resolution. The centre
 * stays clear for the lockup. Coordinates use Q10 unit vectors from a
 * 3-degree quarter-wave table, linearly interpolated to 0.25 degrees for
 * smooth full-length needles and ticks. */
static int spl_sine(int i){
 static const u16 q[]={0,54,107,160,213,265,316,367,417,465,512,558,602,644,685,724,761,796,828,859,887,912,935,956,974,989,1002,1011,1018,1023,1024};
 return i<0?-(int)q[-i]:q[i];
}
static int spl_sin_q4(int q4){
 int neg=q4<0,a=neg?-q4:q4;
 if(a>360)a=720-a;
 int idx=a/12,rem=a%12;
 int v=idx>=30?1024:spl_sine(idx)+((spl_sine(idx+1)-spl_sine(idx))*rem+6)/12;
 return neg?-v:v;
}
static int spl_cos_q4(int q4){
 int a=q4<0?-q4:q4;
 return spl_sin_q4(360-a);
}
static void spl_stroke(int side,int cx,int cy,int radius,int angle,int len,int width,u16 ink){
 int dx=spl_sine(30-(angle<0?-angle:angle)),dy=spl_sine(angle);
 /* Inverse sampling keeps the stroke solid even at steep angles. */
 int x0=((radius-len)*dx>>10)-width-2,x1=(radius*dx>>10)+width+2;
 int y0=(radius*dy>>10),y1=((radius-len)*dy>>10);
 if(y0>y1){int tmp=y0;y0=y1;y1=tmp;}
 for(int y=y0-width-2;y<=y1+width+2;y++)for(int x=x0;x<=x1;x++){
  int xx=side?W-1-cx-x:cx+x,yy=cy+y;
  if((unsigned)xx>=W||(unsigned)yy>=H)continue;
  int a=x*dx+y*dy,b=x*dy-y*dx;
  if(b<0)b=-b;
  int edge=(width+1)*1024-b;
  int end=(radius+1)*1024-a,start=a-(radius-len-1)*1024;
  if(end<edge)edge=end;
  if(start<edge)edge=start;
  if(edge>0)px(xx,yy,edge>=1024?ink:ap_mix(ink,fb[yy*W+xx],edge>>6));
 }
}
/* General anti-aliased radial tick or tapered needle around (cx, cy).
 * angle_q4 is clockwise from 12 o'clock in quarter-degree units (360 = 90 deg). */
static void spl_taper_a(int cx,int cy,int angle_q4,int r0,int r1,int w0_q10,int w1_q10,u16 ink,int alpha){
 int dx=spl_sin_q4(angle_q4),dy=-spl_cos_q4(angle_q4);
 int pad=(w0_q10>w1_q10?w0_q10:w1_q10)>>10;pad+=2;
 int x0=(r0*dx)>>10,x1=(r1*dx)>>10,y0=(r0*dy)>>10,y1=(r1*dy)>>10;
 if(x0>x1){int t=x0;x0=x1;x1=t;}
 if(y0>y1){int t=y0;y0=y1;y1=t;}
 int span=r1-r0;if(span<1)span=1;
 for(int y=y0-pad;y<=y1+pad;y++)for(int x=x0-pad;x<=x1+pad;x++){
  int xx=cx+x,yy=cy+y;
  if((unsigned)xx>=W||(unsigned)yy>=H)continue;
  int along=x*dx+y*dy,perp=x*dy-y*dx;
  if(perp<0)perp=-perp;
  int end=(r1<<10)+512-along,start=along-((r0<<10)-512);
  if(end<=0||start<=0)continue;
  int t=(along-(r0<<10))/span;
  if(t<0)t=0;else if(t>1024)t=1024;
  int hw=w0_q10+(((w1_q10-w0_q10)*t)>>10);
  int edge=hw+512-perp;
  if(end<edge)edge=end;
  if(start<edge)edge=start;
  if(edge>0){
   int cov=edge>=1024?16:(edge>>6);
   int a=alpha>=16?cov:((cov*alpha+8)>>4);
   if(a)px(xx,yy,a>=16?ink:ap_mix(ink,fb[yy*W+xx],a));
  }
 }
}
static void spl_taper(int cx,int cy,int angle_q4,int r0,int r1,int w0_q10,int w1_q10,u16 ink){
 spl_taper_a(cx,cy,angle_q4,r0,r1,w0_q10,w1_q10,ink,16);
}
/* Instrument faces and bezels use integer coverage.
 * Every boundary has a one-pixel transition in squared-radius space. */
static u16 spl_disc(u16 bg,u16 fg,int d,int r,int scale){
 int a=8+(((r*r-d)*scale)>>10);
 return a<=0?bg:a>=16?fg:ap_mix(fg,bg,a);
}
/* One accent per built-in theme, stable across periods. Keep the logo independent
 * of the contrast and scale of the surrounding instrument graphics. */
static u16 spl_signal(int id){
 static const u16 lamps[]={AP_RGB(59,174,255),AP_RGB(255,113,24),AP_RGB(255,205,41),AP_RGB(39,212,234),AP_RGB(255,84,100)};
 return lamps[id];
}
/* Clockwise from twelve in steps of three degrees. */
static void spl_pointer(int cy,int radius,int angle,int length,int w,u16 colour){
 int left=angle<0;
 spl_stroke(left,239,cy,radius,(left?-angle:angle)-30,length,w,colour);
}
enum {SPL_DIAL_CX=240,SPL_DIAL_CY=136,SPL_DIAL_R=114,SPL_WORD_FACE=5,SPL_LOCKUP_GAP=16};
static int spl_has_needle(int id){return id<AP_CUSTOM&&id!=AP_MEGANE&&id!=AP_SCENIC;}
static void spl_round_scale(int id,int night){
 int clio=id==AP_CLIO_ORANGE||id==AP_FACTORY;
 u16 metal=ap_mix(spl_ink,spl_base,clio?8:10);
 u16 marks=clio&&night?spl_signal(id):metal;
 for(int j=-115;j<=115;j++)for(int i=-115;i<=115;i++){
  int d=i*i+j*j;
  if(d<109*109||d>115*115)continue;
  int a=i<0?-i:i;
  if(j>0&&a<55)continue;
  u16 bg=fb[(SPL_DIAL_CY+j)*W+SPL_DIAL_CX+i];
  u16 c=spl_disc(bg,marks,d,114,72);
  c=spl_disc(c,bg,d,clio?112:113,73);
  if(!clio){
   c=spl_disc(c,metal,d,111,74);
   c=spl_disc(c,bg,d,110,74);
  }
  px(SPL_DIAL_CX+i,SPL_DIAL_CY+j,c);
 }
 int r_out=clio?108:106;
 for(int deg=-150;deg<=150;deg+=6){
  int major=deg%30==0;
  int len=major?9:4;
  int hw=major?(clio?950:760):520;
  u16 ink=major?marks:ap_mix(marks,spl_base,10);
  spl_taper(SPL_DIAL_CX,SPL_DIAL_CY,deg*4,r_out-len,r_out,hw,hw,ink);
 }
}
static void spl_hub(int clio,int night){
 u16 shadow=night?0:rgb(30,36,44);
 int sh_a=night?9:5;
 for(int j=-10;j<=10;j++)for(int i=-10;i<=10;i++){
  int d=i*i+j*j;if(d>100)continue;
  int cov=8+((81-d)*910)/1024;
  if(cov<=0)continue;if(cov>16)cov=16;
  int a=(cov*sh_a+8)>>4;
  if(a)px(SPL_DIAL_CX+1+i,SPL_DIAL_CY+2+j,ap_mix(shadow,fb[(SPL_DIAL_CY+2+j)*W+SPL_DIAL_CX+1+i],a));
 }
 u16 rim=clio?ap_mix(spl_ink,spl_base,night?7:9):(night?rgb(198,206,216):rgb(148,158,170));
 u16 cap=clio?(night?rgb(26,30,38):rgb(42,48,58)):(night?rgb(30,36,46):rgb(48,54,64));
 u16 core=clio?(night?rgb(14,18,24):rgb(28,33,42)):(night?rgb(18,22,30):rgb(32,38,48));
 int r_cap=clio?7:6,s_cap=clio?1170:1365;
 int r_core=clio?4:3,s_core=clio?2048:2731;
 for(int j=-9;j<=9;j++)for(int i=-9;i<=9;i++){
  int d=i*i+j*j;if(d>81)continue;
  u16 bg=fb[(SPL_DIAL_CY+j)*W+SPL_DIAL_CX+i];
  u16 c=spl_disc(bg,rim,d,8,1024);
  c=spl_disc(c,cap,d,r_cap,s_cap);
  c=spl_disc(c,core,d,r_core,s_core);
  px(SPL_DIAL_CX+i,SPL_DIAL_CY+j,c);
 }
}
static void spl_lockup(int id,int night,int cabin){
 /* Align the visible wordmark, excluding the font's side bearings. */
 const char*title="ClioPlay",*p=title;int pen=0,left_ink=W,right_ink=0,top_ink=H,bottom_ink=0;
 while(*p){const struct CpGlyph*g=&cp_glyphs[SPL_WORD_FACE*98+cp_slot(cp_code(&p))];
  if(g->w&&g->h){if(pen+g->left<left_ink)left_ink=pen+g->left;if(pen+g->left+g->w>right_ink)right_ink=pen+g->left+g->w;if(g->top<top_ink)top_ink=g->top;if(g->top+g->h>bottom_ink)bottom_ink=g->top+g->h;}pen+=g->advance;}
 int group_y=(H-(SPL_ICON_SIZE+SPL_LOCKUP_GAP+bottom_ink-top_ink))/2;
 int tx=(W-(right_ink-left_ink))/2-left_ink,ty=group_y+SPL_ICON_SIZE+SPL_LOCKUP_GAP-top_ink;
 if(cabin)spl_tile((W-SPL_ICON_SIZE)/2,group_y,spl_signal(id),1,night);
 else spl_icon((W-SPL_ICON_SIZE)/2,group_y,night);
 label(tx,ty,SPL_WORD_FACE,title,cabin?(night?rgb(235,239,244):rgb(20,26,34)):spl_ink,0);
}
static void spl_scenic(int night,u16 lamp){
 /* The wide TFT becomes a single half-scale and two short shoulders. */
 u16 rail=ap_mix(night?lamp:spl_accent,spl_base,night?8:6);
 for(int j=0;j<=140;j++)for(int i=-140;i<=140;i++){
  int d=i*i+j*j;
  u16 c=spl_disc(fb[(177-j)*W+240+i],rail,d,140,59);
  c=spl_disc(c,fb[(177-j)*W+240+i],d,138,59);
  px(240+i,177-j,c);
 }
 for(int i=-28;i<=28;i+=2){
  int major=i%8==0,left=i<0;
  spl_stroke(left,left?239:240,177,132,(left?-i:i)-30,major?10:4,major,major?(night?lamp:spl_accent):rail);
 }
 for(int i=0;i<100;i++){
  u16 c=ap_mix(rail,spl_base,(i*16)/100);
  fill(i,176,1,2,c);fill(W-1-i,176,1,2,c);
 }
}
static void spl_megane(int night){
 /* A segmented LCD surround and the short yellow tachometer sector. */
 u16 metal=ap_mix(spl_ink,spl_base,night?6:5);
 for(int j=-114;j<=114;j++)for(int i=-114;i<=114;i++){
  int d=i*i+j*j;
  if(d<103*103||d>106*106)continue;
  u16 bg=fb[(136+j)*W+240+i];
  u16 c=spl_disc(bg,metal,d,105,78);
  c=spl_disc(c,bg,d,104,79);
  /* Leave a soft break below the round LCD for the version. */
  int a=i<0?-i:i;
  if(j>0&&a<51)c=ap_mix(c,bg,a<35?0:a-35);
  px(240+i,136+j,c);
 }
 for(int side=0;side<2;side++)for(int i=-29;i<=19;i++){
  if((i+30)%10==0)continue;
  u16 ink=metal;
  spl_stroke(side,side?240:239,136,113,i,3,3,ink);
 }
}
enum {SPL_SWEEP_MS=600,SPL_STEP_MS=40};
static int spl_progress(u32 ms){
 if(ms>=SPL_SWEEP_MS)return 256;
 unsigned q=ms*256u/SPL_SWEEP_MS;
 return (q*q*(768u-2*q)+32768u)>>16;
}
static void spl_indicator(int id,int night,int q){
 if(id>=AP_CUSTOM)return;
 u16 colour=spl_signal(id);
 if(id==AP_MEGANE){
  /* Digital segments light in order. */
  int finish=-49+((98*q+128)>>8);
  for(int a=-49;a<=finish;a++)if(a%10)
   spl_pointer(136,113,a,3,3,colour);
 }else if(id==AP_SCENIC){
  int finish=-28+((56*q+128)>>8);
  for(int a=-28;a<=finish;a+=2)
   spl_pointer(177,134,a,12,2,night?colour:rgb(0,155,183));
 }else{
  /* Full-length tapered needle gliding over the dial-face logo and wordmark,
   * anchored by a central instrument pivot cap. */
  int clio=id==AP_CLIO_ORANGE||id==AP_FACTORY;
  int angle_q4=-600+((1200*q+128)>>8);
  u16 needle=night?rgb(240,24,34):rgb(216,24,36);
  u16 shadow=night?0:rgb(30,36,44);
  int sh_a=night?9:5;
  int tip=clio?107:105;
  int w0=clio?3200:2650,w1=clio?720:620;
  spl_taper_a(SPL_DIAL_CX+1,SPL_DIAL_CY+2,angle_q4,0,tip+1,w0+1100,w1+900,shadow,sh_a);
  spl_taper_a(SPL_DIAL_CX,SPL_DIAL_CY,angle_q4,0,tip,w0,w1,needle,16);
  spl_hub(clio,night);
 }
}
static void spl_background(int night){
 int id=ap_mode_id(&appearance,night),cabin=id<AP_CUSTOM;
 const u16*pal=appearance.color[night];
 spl_base=cabin&&!night?0xffff:id!=AP_FACTORY?pal[AP_HUD]:rgb(7,15,29);
 spl_accent=id!=AP_FACTORY?pal[AP_ACCENT]:night?rgb(59,174,255):rgb(0,102,214);
 spl_ink=id!=AP_FACTORY?pal[AP_TEXT]:night?rgb(244,249,253):rgb(18,35,55);
 if(cabin){
  if(!night)fill(0,0,W,H,0xffff);
  else for(int y=0;y<H;y++){
   int dy=y-H/2;
   for(int x=0;x<W;x++){
    int dx=x-W/2;
    int q=14-((dx*dx+dy*dy)>>11);
    if(q<0)q=0;
    struct BootColour c;
    c.r=(ap_chan(spl_base,0)*(256-q)+ap_chan(spl_accent,0)*q)>>8;
    c.g=(ap_chan(spl_base,1)*(256-q)+ap_chan(spl_accent,1)*q)>>8;
    c.b=(ap_chan(spl_base,2)*(256-q)+ap_chan(spl_accent,2)*q)>>8;
    fb[y*W+x]=boot_colour(c,x,y);
   }
  }
  u16 lamp=spl_signal(id);
  if(id==AP_SCENIC)spl_scenic(night,lamp);
  else if(id==AP_MEGANE)spl_megane(night);
  else spl_round_scale(id,night);
 }else for(int y=0;y<H;y++)for(int x=0;x<W;x++)fb[y*W+x]=boot_colour(boot_backdrop(x,y,night),x,y);
 spl_lockup(id,night,cabin);
 if(spl_sd_boot())centered(W/2,244,0,CLIOPLAY_VERSION,ap_mix(spl_ink,spl_base,10));
}
static void spl_render(int night){
 spl_background(night);
 spl_indicator(ap_mode_id(&appearance,night),night,256);
}
#endif
