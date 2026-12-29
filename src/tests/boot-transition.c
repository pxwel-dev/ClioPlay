/* Production splash handoff, live compositor cadence and one-shot lifetime. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static u16 original[FB_PIX];
static u16 wake_frame[FB_PIX];
static void save_splash(int night){spl_render(night);memcpy(original,fb,sizeof(original));boot_image_save(fb);}
static void target(void){fill(0,0,W,H,rgb(90,160,100));}
int main(void){
 s_unlink(BOOT_IMAGE_PATH); // Other CI fixtures share the isolated host root.
 boot_fade_load();assert(!boot_fade.image);
 for(int night=0;night<2;night++){
  save_splash(night);boot_fade_load();assert(boot_fade.image&&!boot_fade.started);
  assert(s_open(BOOT_IMAGE_PATH,0,0)<0); // Consumed once, before slow UI loaders.
  unsigned previous=0;
  unsigned target_red=rgb(90,160,100)>>11;
  unsigned splash_red=original[0]>>11;
  for(u32 elapsed=0;elapsed<BOOT_FADE_MS;elapsed+=FRAME_UI_MS){
   target();boot_fade_apply(0xfffffff0u+elapsed);
   unsigned red=fb[0]>>11;
   unsigned progress=red>splash_red?red-splash_red:splash_red-red;
   if(!elapsed){
    unsigned expected=(target_red*BOOT_MAP_FIRST_Q8+splash_red*(256-BOOT_MAP_FIRST_Q8)+128u)>>8;
    assert(red==expected&&memcmp(fb,original,sizeof(original)));
   }
   assert(progress>=previous);previous=progress;
  }
  target();boot_fade_apply(0xfffffff0u+BOOT_FADE_MS);assert(!boot_fade.image);
  for(unsigned i=0;i<FB_PIX;i++)assert(fb[i]==rgb(90,160,100));
 }
 /* Every built-in Day/Night sweep matches the cold-boot artwork. */
 for(int id=0;id<AP_CUSTOM;id++)for(int night=0;night<2;night++){
  ap_preset(&appearance,id);
  boot_fade_prepare_wake(night);assert(wake_dial.runs);
  for(unsigned i=1;i<=WAKE_COUNT;i++){
   spl_background(night);spl_indicator(id,night,spl_progress(i*SPL_STEP_MS));
   boot_wake_sample(i);assert(!memcmp(fb,boot_fade.image,sizeof(original)));
  }
  boot_fade_cancel();
 }
 ap_reset(&appearance);
 /* Fast wake paints the full splash before any SD handoff or first map frame. */
 for(int night=0;night<2;night++){
  spl_render(night);memcpy(original,fb,sizeof(original));target();
  clip_x=clip_y=8;clip_right=W-8;clip_bottom=H-8;hud_ink_alpha=5;
  boot_fade_prepare_wake(night);
  assert(boot_fade.image&&!boot_fade.started&&render_fb==&display_fb);
  assert(wake_dial.base&&memcmp(boot_fade.image,original,sizeof(original)));
  assert(clip_x==8&&clip_y==8&&clip_right==W-8&&clip_bottom==H-8&&hud_ink_alpha==5);
  clip_x=clip_y=0;clip_right=W;clip_bottom=H;hud_ink_alpha=16;
  assert(fb[0]==rgb(90,160,100)&&!path_exists(BOOT_IMAGE_PATH));
  FILE *device=fopen(FB_PATH,"wb");assert(device&&fclose(device)==0);
  assert(boot_fade_show_splash()&&!boot_fade.started);
  device=fopen(FB_PATH,"rb");
  assert(device&&fread(wake_frame,1,sizeof(wake_frame),device)==sizeof(wake_frame)&&fclose(device)==0);
  assert(!memcmp(wake_frame,boot_fade.image,sizeof(original)));
  boot_wake_frame(0,SPL_SWEEP_MS/2);
  assert(memcmp(wake_frame,boot_fade.image,sizeof(original))&&memcmp(original,boot_fade.image,sizeof(original)));
  boot_wake_play(s_now_ms(),-1);
  assert(!wake_dial.base&&!memcmp(boot_fade.image,original,sizeof(original)));
  boot_fade_apply(18000u);assert(memcmp(fb,original,sizeof(original)));
  target();boot_fade_apply(18000u+BOOT_FADE_MS);
  assert(!boot_fade.image&&fb[0]==rgb(90,160,100));
 }
 save_splash(0);FILE*f=fopen(BOOT_IMAGE_PATH,"ab");assert(f);fputc(0,f);fclose(f);
 boot_fade_load();assert(!boot_fade.image);
 save_splash(1);f=fopen(BOOT_IMAGE_PATH,"r+b");assert(f);struct BootImageHeader h;
 assert(fread(&h,sizeof(h),1,f)==1);h.stamp=s_now_ms()-120001u;rewind(f);assert(fwrite(&h,sizeof(h),1,f)==1);fclose(f);
 boot_fade_load();assert(!boot_fade.image);
 save_splash(1);f=fopen(BOOT_IMAGE_PATH,"r+b");assert(f);assert(fseek(f,sizeof(h)+100,SEEK_SET)==0);int byte=fgetc(f);assert(byte!=EOF);assert(fseek(f,-1,SEEK_CUR)==0);fputc(byte^1,f);fclose(f);
 boot_fade_load();assert(!boot_fade.image);
 f=fopen(BOOT_IMAGE_PATH,"wb");assert(f);fputs("truncated",f);fclose(f);boot_fade_load();assert(!boot_fade.image);
 save_splash(0);boot_fade_load();key_handle(K_MENU);assert(!boot_fade.image&&screen==SCR_SET&&sheet_page==P_SETTINGS);
 /* Nothing waits for the fade: normal map/model updates keep their cadence. */
 for(int calc=0;calc<2;calc++){
  save_splash(calc);boot_fade_load();hud_capture_clock=1;hud_capture_ms=10000;
  screen=SCR_MAP;modal=MOD_NONE;mapok=gps.fix=track_valid=trip.active=0;
  route_status=calc?R_CALC:R_IDLE;route_n=0;freecam=0;pref.debug=0;
  hud_reset_animations();apply_palette(calc);render_runtime_reset(10000);
  for(u32 t=10000;t<11000;t++){hud_capture_ms=t;render_runtime_step(t,t%100u==0);}
  assert(!boot_fade.image&&render_stats.maps==1);
  assert(render_stats.presents<=(calc?5u:20u)&&render_stats.presents>=(calc?5u:10u));
 }
 puts("Boot transition: splash handoff, visible first map frame, monotonic 250 ms fade, clock wrap, invalid handoff rejection, immediate input, held parked map and 20/5 Hz cadence passed.");
}
