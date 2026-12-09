/* Optional LCD output calibration, independent of appearance profiles.
 * Positive levels lift the lower half of each RGB565 channel. Black, white
 * and channel values at/above midpoint stay fixed. No libc or per-pixel divide.
 * Never modify the logical framebuffer: dirty-row detection, glass sampling,
 * prepared overlays and boot-image blending must all remain uncalibrated. */
#ifndef CLIO_DISPLAY_CONTRAST_H
#define CLIO_DISPLAY_CONTRAST_H
enum {DISPLAY_CONTRAST_MAX=100,DISPLAY_CALIBRATION_STEP=10};
static int display_contrast[2];
/* Parse new local calibration fields without unbounded integer accumulation. */
static int display_percent_parse(const char*s){
 if(*s=='-')return 0;
 unsigned n=0;while(*s>='0'&&*s<='9'){n=n*10u+(unsigned)(*s++-'0');if(n>=100u)return 100;}
 return (int)n;
}
static int display_brightness[2]={50,50};
static int display_brightness_clamp(int v){return v<10?10:v>100?100:v;}

static int display_contrast_clamp(int n){return n<0?0:n>DISPLAY_CONTRAST_MAX?DISPLAY_CONTRAST_MAX:n;}
static int display_contrast_level(void){return display_contrast_clamp(display_contrast[theme_resolved?1:0]);}
/* y=x+k*x*(pivot-x)/pivot, k=level/120 (0..100 percent). The derivative remains positive
 * throughout the shadow region. Quantisation may merge adjacent levels but
 * cannot invert their order. The shoulder joins the unchanged upper half. */
static unsigned display_contrast_channel(unsigned x,unsigned pivot,int level){
 unsigned k=(unsigned)display_contrast_clamp(level);
 if(x>=pivot||!k)return x;
 return x+(k*x*(pivot-x)+60u*pivot)/(120u*pivot);
}
static u16 display_r[32],display_g[64],display_b[32];
static int display_contrast_cached=-1;
static void display_contrast_prepare(int level){
 level=display_contrast_clamp(level);
 if(level==display_contrast_cached)return;
 for(unsigned x=0;x<32;x++){
  unsigned y=display_contrast_channel(x,16,level);
  display_r[x]=(u16)(y<<11);display_b[x]=(u16)y;
 }
 for(unsigned x=0;x<64;x++)display_g[x]=(u16)(display_contrast_channel(x,32,level)<<5);
 display_contrast_cached=level;
}
static u16 display_output_buffer[FB_PIX] __attribute__((aligned(4)));
/* A single scratch buffer, shared by sequential framebuffer writes. Neutral
 * mode is an exact pointer passthrough, including for legacy fb_flush(). */
static const u16*display_output_pixels(const u16*source,unsigned count){
 int level=display_contrast_level();
 if(!level)return source;
 display_contrast_prepare(level);
 for(unsigned i=0;i<count;i++){
  unsigned p=source[i];
  display_output_buffer[i]=(u16)(display_r[p>>11]|display_g[(p>>5)&63u]|display_b[p&31u]);
 }
 return display_output_buffer;
}
#endif
