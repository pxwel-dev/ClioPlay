#include "install.h"

static u32 update_last,update_count,update_size,update_draw_at;
#include "request.h"
static void update_end(enum UpdateState state){
 if(state==UPD_FAILED&&pref.debug){
  char line[48]="UPDATE FAILED state=";
  append_int(line,sizeof(line),(int)update_state);
  appendstr(line,sizeof(line)," step=");
  append_int(line,sizeof(line),update_fail_step);
  debug_log(STATE_LOG,line);
 }
 s_unlink(UPDATE_REQUEST);s_unlink(UPDATE_ARM);s_unlink(UPDATE_INPUT);
 update_state=state;
 update_draw_at=0;
 if(!state)render_runtime_reset(s_now_ms());
}
static void update_draw(void){
 const char *message=(update_state==UPD_WAIT||update_state==UPD_READY)?"Waiting for Bluetooth":
  update_state==UPD_RECEIVING?"Receiving software":
  update_state==UPD_VERIFY?"Verifying software":
  update_state==UPD_CONFIRM?update_label:
  update_state==UPD_INSTALL?"Saving software":
  update_state==UPD_SAVED?"Saved. Restart the car":
  "Update stopped";
 char detail[64]="";
 int percent=update_size?100*update_count/update_size:0;
 if(update_state==UPD_SAVED)copystr(detail,sizeof(detail),update_label);
 else if(update_size){
  append_int(detail,sizeof(detail),percent);
  appendstr(detail,sizeof(detail),"%    ");
  append_int(detail,sizeof(detail),update_count);
  appendstr(detail,sizeof(detail)," / ");
  append_int(detail,sizeof(detail),update_size);

 }
 render_fb=&display_fb;hud_ink_alpha=16;
 fill(0,0,W,H,0);
 box_text(32,30,W-64,26,1,ui_tr("Software update"),C_CYAN);
 box_text(32,84,W-64,28,1,ui_tr(message),0xffff);
 fill(32,130,W-64,6,0x2945);
 fill(32,130,(W-64)*percent/100,6,C_CYAN);
 box_text(32,146,W-64,22,0,detail,0xffff);
 box_text(32,H-48,W-64,22,0,ui_tr(update_state==UPD_CONFIRM?"OK to install / Back to cancel":
    update_state==UPD_SAVED||update_state==UPD_FAILED?"Back":"Stay parked. Keep ignition on"),0xffff);
 frame_fb_present(1,0,0);
}
static void update_step(u32 now,int wd){
 update_watchdog=wd;update_feed();
 if(update_state==UPD_ARM){
  if(!gps_stationary_now(s_now_ms())){update_end(UPD_OFF);return;}
  update_last=now;update_count=update_size=0;update_draw_at=0;
  s_unlink(UPDATE_PROGRESS);s_unlink(UPDATE_INPUT);
  if(update_marker(UPDATE_PENDING)||update_marker(UPDATE_TRIAL)||!update_arm())update_end(UPD_FAILED);
  else update_state=UPD_WAIT;
 }
 if(update_draw_at&&!frame_due(now,update_draw_at))return;
 update_draw_at=now+250;
 if(update_state<UPD_VERIFY||update_state==UPD_WAIT){
  u32 p[2];
  int fd=s_open(UPDATE_PROGRESS,O_RDONLY_,0);
  if(fd>=0){
   if(s_read(fd,p,sizeof(p))==sizeof(p)&&p[0]<=p[1]&&p[1]<=3072){
    if(p[0]!=update_count)update_last=now;
    update_count=p[0];update_size=p[1];
    update_state=!update_count?UPD_READY:update_count==update_size?UPD_VERIFY:UPD_RECEIVING;
   }
   s_close(fd);
  }
  if(now-update_last>120000u||(gps.fix&&gps.mph10>15))update_end(UPD_FAILED);
 }
 if((update_state==UPD_CONFIRM||update_state==UPD_INSTALL)&&(gps.fix&&gps.mph10>15))update_end(UPD_FAILED);
 if(update_state==UPD_CONFIRM&&now-update_last>120000u)update_end(UPD_FAILED);
 update_draw();
 if(update_state==UPD_VERIFY){
  if(update_apply(-1)){update_state=UPD_CONFIRM;update_last=s_now_ms();}
  else update_end(UPD_FAILED);
 }else if(update_state==UPD_INSTALL)update_end(update_apply(0)?UPD_SAVED:UPD_FAILED);
}
