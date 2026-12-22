#ifndef CLIO_BOOT_ART_H
#define CLIO_BOOT_ART_H
#include "splash_icon.h"
static u16 spl_accent,spl_base,spl_ink;
static void spl_icon(int ix,int iy){
 /* Composite canvas, blue tile and white mark once per pixel. The masks are
  * sampled offline, so smooth edges add no large buffer or boot-time sampling.
  * A single composite avoids a dark seam around the white arrow. */
 for(int y=0;y<SPL_ICON_SIZE;y++){
  int d=SPL_ICON_SIZE-1;
  int k=256-48*y/d;
  u16 blue=rgb(ap_chan(spl_accent,0)*k>>8,ap_chan(spl_accent,1)*k>>8,ap_chan(spl_accent,2)*k>>8);
  u16 mark=ap_lum(spl_accent)>4200?rgb(5,14,24):0xffff;
  for(int x=0;x<SPL_ICON_SIZE;x++){
   int i=y*SPL_ICON_SIZE+x,a=spl_icon_outer[i],white=spl_icon_arrow[i];if(!a)continue;
   u16 bg=fb[(iy+y)*W+ix+x];int tile=a-white;
   int r=(((bg>>11)&31)*(64-a)+((blue>>11)&31)*tile+(mark>>11)*white+32)>>6;
   int g=(((bg>>5)&63)*(64-a)+((blue>>5)&63)*tile+((mark>>5)&63)*white+32)>>6;
   int b=((bg&31)*(64-a)+(blue&31)*tile+(mark&31)*white+32)>>6;
   px(ix+x,iy+y,(u16)((r<<11)|(g<<5)|b));
  }
 }
}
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
static void spl_render(int night){
 const u16*pal=appearance.color[night];
 spl_base=appearance.enabled?pal[AP_HUD]:night?rgb(7,15,29):rgb(235,243,251);
 spl_accent=appearance.enabled?pal[AP_ACCENT]:night?rgb(59,174,255):rgb(0,102,214);
 spl_ink=appearance.enabled?pal[AP_TEXT]:night?rgb(244,249,253):rgb(18,35,55);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++)fb[y*W+x]=boot_colour(boot_backdrop(x,y,night),x,y);
 /* Align the visible wordmark, excluding the font's side bearings. */
 const char*title="ClioPlay",*p=title;int pen=0,left_ink=W,right_ink=0,top_ink=H,bottom_ink=0;
 while(*p){const struct CpGlyph*g=&cp_glyphs[6*98+cp_slot(cp_code(&p))];
  if(g->w&&g->h){if(pen+g->left<left_ink)left_ink=pen+g->left;if(pen+g->left+g->w>right_ink)right_ink=pen+g->left+g->w;if(g->top<top_ink)top_ink=g->top;if(g->top+g->h>bottom_ink)bottom_ink=g->top+g->h;}pen+=g->advance;}
 int group_y=(H-(SPL_ICON_SIZE+22+bottom_ink-top_ink))/2;
 spl_icon((W-SPL_ICON_SIZE)/2,group_y);
 label((W-(right_ink-left_ink))/2-left_ink,group_y+SPL_ICON_SIZE+22-top_ink,6,title,spl_ink,0);
 if(spl_sd_boot())centered(W/2,244,0,CLIOPLAY_VERSION,ap_mix(spl_ink,spl_base,10));
}
#endif
