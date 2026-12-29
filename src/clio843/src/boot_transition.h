/* One splash buffer shared by boot and Fast wake, released after the
 * elapsed-time transition or input. */
#include "boot_art.h"
#include "boot_handoff.h"
enum {BOOT_FADE_MS=250,BOOT_MAP_FIRST_Q8=80};
static struct {u16*image;u32 at;int started;} boot_fade;
/* Preserve the painted dial during suspend. A sweep only touches the
 * centre of the image. The same final frame feeds the normal map fade. */
enum {WAKE_X=96,WAKE_Y=16,WAKE_W=288,WAKE_H=240};
/* Store only the changed spans of each indicator against the clean
 * background. The bounded cache is optional under memory pressure. */
enum {WAKE_COUNT=SPL_SWEEP_MS/SPL_STEP_MS,WAKE_WORDS=98304};
static struct {
 u16*base,*runs;int id,night;
 unsigned start[WAKE_COUNT+1];
} wake_dial;
static void boot_wake_release(void){
 if(wake_dial.base)s_munmap(wake_dial.base,WAKE_W*WAKE_H*2u);
 wake_dial.base=0;
 if(wake_dial.runs)s_munmap(wake_dial.runs,WAKE_WORDS*2u);
 wake_dial.runs=0;
}
static void boot_fade_cancel(void){
 boot_wake_release();
 if(boot_fade.image)s_munmap(boot_fade.image,FB_PIX*2u);
 boot_fade.image=0;boot_fade.started=0;
}
static int boot_image_read(int fd,void*p,unsigned bytes){
 u8*b=p;while(bytes){long n=s_read(fd,b,bytes);if(n<=0)return 0;b+=n;bytes-=(unsigned)n;}return 1;
}
static void boot_fade_load(void){
 boot_fade_cancel();long fd=s_open(BOOT_IMAGE_PATH,0,0);s_unlink(BOOT_IMAGE_PATH);if(fd<0)return;
 struct BootImageHeader h;u8 extra;
 if(!boot_image_read((int)fd,&h,sizeof(h))||h.magic!=0x31425043u||h.pixels!=FB_PIX||s_now_ms()-h.stamp>120000u){s_close((int)fd);return;}
 boot_fade.image=s_mmap2(0,FB_PIX*2u,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 int ok=boot_fade.image&&boot_image_read((int)fd,boot_fade.image,FB_PIX*2u)&&
  s_read((int)fd,&extra,1)==0&&boot_image_hash(boot_fade.image)==h.hash;
 s_close((int)fd);if(!ok)boot_fade_cancel();
}
static void boot_wake_frame(int init,u32 elapsed){
 u16 (*previous_fb)[FB_PIX]=render_fb;
 int previous_x=clip_x,previous_y=clip_y,previous_right=clip_right,previous_bottom=clip_bottom;
 int previous_alpha=hud_ink_alpha;
 render_fb=(u16 (*)[FB_PIX])boot_fade.image;
 clip_x=clip_y=0;
 clip_right=W;
 clip_bottom=H;
 hud_ink_alpha=16;
 if(init)spl_background(wake_dial.night);
 if(wake_dial.base){
  for(int y=0;y<WAKE_H;y++){
   u16*row=fb+(y+WAKE_Y)*W+WAKE_X;
   u16*clean=wake_dial.base+y*WAKE_W;
   if(init)for(int x=0;x<WAKE_W;x++)clean[x]=row[x];
   else for(int x=0;x<WAKE_W;x++)row[x]=clean[x];
  }
 }
 spl_indicator(wake_dial.id,wake_dial.night,wake_dial.base?spl_progress(elapsed):256);
 render_fb=previous_fb;
 clip_x=previous_x;
 clip_y=previous_y;
 clip_right=previous_right;
 clip_bottom=previous_bottom;
 hud_ink_alpha=previous_alpha;
}
static void boot_wake_cache(void){
 if(!wake_dial.base)return;
 u16*buf=s_mmap2(0,WAKE_WORDS*2u,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 if(!buf)return;
 unsigned used=0;
 for(unsigned frame=1;frame<=WAKE_COUNT;frame++){
  boot_wake_frame(0,frame*SPL_STEP_MS);
  wake_dial.start[frame-1]=used;
  for(int y=0;y<WAKE_H;y++){
   u16*row=boot_fade.image+(y+WAKE_Y)*W+WAKE_X;
   const u16*base=wake_dial.base+y*WAKE_W;
   int x=0;
   while(x<WAKE_W){
    while(x<WAKE_W&&row[x]==base[x])x++;
    if(x==WAKE_W)break;
    int first=x;
    while(x<WAKE_W&&row[x]!=base[x])x++;
    if(used+3u+x-first>WAKE_WORDS){
     s_munmap(buf,WAKE_WORDS*2u);boot_wake_frame(0,0);return;
    }
    buf[used++]=y;buf[used++]=first;buf[used++]=x-first;
    while(first<x)buf[used++]=row[first++];
   }
  }
 }
 wake_dial.start[WAKE_COUNT]=used;wake_dial.runs=buf;
 boot_wake_frame(0,0);
}
static void boot_wake_sample(unsigned frame){
 if(!wake_dial.runs){boot_wake_frame(0,frame*SPL_STEP_MS);return;}
 for(int y=0;y<WAKE_H;y++){
  u16*row=boot_fade.image+(y+WAKE_Y)*W+WAKE_X;
  const u16*base=wake_dial.base+y*WAKE_W;
  for(int x=0;x<WAKE_W;x++)row[x]=base[x];
 }
 const u16*p=wake_dial.runs+wake_dial.start[frame-1];
 const u16*end=wake_dial.runs+wake_dial.start[frame];
 while(p<end){
  u16*dst=boot_fade.image+(p[0]+WAKE_Y)*W+WAKE_X+p[1];
  unsigned count=p[2];p+=3;
  while(count--)*dst++=*p++;
 }
}
static void boot_fade_prepare_wake(int night){
 boot_fade_cancel();
 boot_fade.image=s_mmap2(0,FB_PIX*2u,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 if(!boot_fade.image)return;
 wake_dial.id=ap_mode_id(&appearance,night);wake_dial.night=night;
 if(wake_dial.id<AP_CUSTOM)
  wake_dial.base=s_mmap2(0,WAKE_W*WAKE_H*2u,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 boot_wake_frame(1,0);
 boot_wake_cache();
}
static int boot_fade_show_splash(void){
 if(!boot_fade.image)return 0;
 long fd=s_open(FB_PATH,O_WRONLY_,0);
 if(fd<0)return 0;
 int shown=boot_image_write((int)fd,boot_fade.image,FB_PIX*2u);
 s_close((int)fd);
 return shown;
}
static void boot_wake_play(u32 start,int wdfd){
 if(!wake_dial.base)return;
 for(unsigned next=SPL_STEP_MS;next<=SPL_SWEEP_MS;next+=SPL_STEP_MS){
  u32 elapsed=s_now_ms()-start;
  if(elapsed<next)s_nanosleep(0,(next-elapsed)*1000000L);
  elapsed=s_now_ms()-start;
  if(elapsed<next)elapsed=next;
  if(elapsed>=SPL_SWEEP_MS)elapsed=SPL_SWEEP_MS;
  boot_wake_sample(elapsed/SPL_STEP_MS);
  if(!boot_fade_show_splash()){boot_fade_cancel();return;}
  if(wdfd>=0&&next==SPL_STEP_MS*8)s_write(wdfd,"W",1);
  next=elapsed/SPL_STEP_MS*SPL_STEP_MS;
 }
 boot_wake_release();
}
static void boot_fade_apply(u32 now){
 if(!boot_fade.image)return;
 if(!boot_fade.started){boot_fade.started=1;boot_fade.at=now;}
 u32 elapsed=now-boot_fade.at;if(elapsed>=BOOT_FADE_MS){boot_fade_cancel();return;}
 unsigned q=elapsed*256u/BOOT_FADE_MS;
 /* The first composed frame already shows the map. Ease the rest in as
  * normal updates arrive, with no splash-only presentation. */
 q=(q*q*(768u-2u*q)+32768u)>>16;
 q=BOOT_MAP_FIRST_Q8+(q*(256u-BOOT_MAP_FIRST_Q8)+128u)/256u;
 unsigned inv=256u-q;
 for(unsigned i=0;i<FB_PIX;i++){
  u16 a=boot_fade.image[i],b=fb[i];
  unsigned r=(((a>>11)*inv+(b>>11)*q+128u)>>8);
  unsigned g=((((a>>5)&63u)*inv+((b>>5)&63u)*q+128u)>>8);
  unsigned blue=(((a&31u)*inv+(b&31u)*q+128u)>>8);
  fb[i]=(u16)((r<<11)|(g<<5)|blue);
 }
}
