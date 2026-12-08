/* One splash buffer shared by boot and Fast wake, released after the
 * elapsed-time transition or input. */
#include "boot_art.h"
#include "boot_handoff.h"
enum {BOOT_FADE_MS=250,BOOT_MAP_FIRST_Q8=80};
static struct {u16*image;u32 at;int started;} boot_fade;
static void boot_fade_cancel(void){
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
static void boot_fade_prepare_wake(int night){
 boot_fade_cancel();
 boot_fade.image=s_mmap2(0,FB_PIX*2u,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 if(!boot_fade.image)return;

 u16 (*previous_fb)[FB_PIX]=render_fb;
 int previous_x=clip_x,previous_y=clip_y,previous_right=clip_right,previous_bottom=clip_bottom;
 int previous_alpha=hud_ink_alpha;
 render_fb=(u16 (*)[FB_PIX])boot_fade.image;
 clip_x=clip_y=0;
 clip_right=W;
 clip_bottom=H;
 hud_ink_alpha=16;
 spl_render(night);
 render_fb=previous_fb;
 clip_x=previous_x;
 clip_y=previous_y;
 clip_right=previous_right;
 clip_bottom=previous_bottom;
 hud_ink_alpha=previous_alpha;
}
static int boot_fade_show_splash(void){
 if(!boot_fade.image)return 0;
 long fd=s_open(FB_PATH,O_WRONLY_,0);
 if(fd<0)return 0;
 int shown=boot_image_write((int)fd,boot_fade.image,FB_PIX*2u);
 s_close((int)fd);
 return shown;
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
