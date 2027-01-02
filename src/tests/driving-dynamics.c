#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>

static void sample(const char*time,const char*speed,char status){
 char line[120];
 snprintf(line,sizeof(line),"$GPRMC,%s,%c,5328.00,N,00213.00,W,%s,90.0,121225,,,A",time,status,speed);
 parse_nmea(line);
}
static void trace_frame(int w,u32 now){
 memzero(display_fb,sizeof(display_fb));
 dash_g_trace(20,w,80,28,dash_g_scale(0),now);
}
static void trace_scroll_checks(void){
 static u16 before[FB_PIX];
 apply_palette(1);
 for(int mode=0;mode<3;mode++)for(int w=138;w<=188;w+=50){
  u32 t_end=(u32)DYN_BINS*1000u;
  pref.dash_motion=mode;dynamics_reset();
  for(int i=0;i<=DYN_BINS;i++)dynamics_sample((u32)i*1000u,(u32)i*1000u,100+i*10+(i%3)*4);
  trace_frame(w,t_end+999u);
  for(int i=0;i<FB_PIX;i++)before[i]=display_fb[i];
  dynamics_sample(t_end+1000u,t_end+1000u,100+(DYN_BINS+1)*10+35);
  trace_frame(w,t_end+1000u);
  if(mode!=2)for(int i=0;i<FB_PIX;i++)assert(before[i]==display_fb[i]);
  for(int t=0;t<=300;t+=10){
   trace_frame(w,t_end+1000u+(u32)t);
   for(int x=23;x<20+w-4;x++){
    int ink=0;
    for(int y=50;y<=110;y++)ink|=display_fb[y*W+x];
    assert(ink); /* no empty columns as the oldest point crosses the clip */
   }
   for(int y=50;y<=110;y++)assert(!display_fb[y*W+19]&&!display_fb[y*W+20+w]);
  }
  /* The high sample leaves a filled history as the scale shrinks. */
  dynamics_reset();
  for(int i=0;i<=DYN_BINS;i++)dynamics_sample((u32)i*1000u,(u32)i*1000u,i?250+i*10:0);
  assert(dash_g_scale(0)==125);
  trace_frame(w,t_end+999u);
  for(int i=0;i<FB_PIX;i++)before[i]=display_fb[i];
  dynamics_sample(t_end+1000u,t_end+1000u,250+(DYN_BINS+1)*10);
  assert(dash_g_scale(0)==50);
  trace_frame(w,t_end+1000u);
  if(mode!=2)for(int i=0;i<FB_PIX;i++)assert(before[i]==display_fb[i]);
  for(int t=0;t<=300;t+=25){
   trace_frame(w,t_end+1000u+(u32)t);
   for(int y=0;y<H;y++)if(y<49||y>111)
    for(int x=20;x<20+w;x++)assert(!display_fb[y*W+x]);
  }
  if(mode==2){
   for(int i=0;i<FB_PIX;i++)before[i]=display_fb[i];
   trace_frame(w,t_end+1000u);
   for(int i=0;i<FB_PIX;i++)assert(before[i]==display_fb[i]);
  }
 }
 dynamics_reset();pref.dash_motion=0;
}
int main(void){
 trace_scroll_checks();
 /* Every join must touch both observations and stay between them.
  * Exercise flat sections, reversals, small changes and full-scale jumps. */
 int levels[]={-240,-190,-3,0,3,190,240};
 for(int i=0;i<7;i++)for(int j=0;j<7;j++)for(int k=0;k<7;k++)for(int l=0;l<7;l++){
  int a=levels[j],b=levels[k],d=b-a;
  int ma=dash_g_slope(a-levels[i],d),mb=dash_g_slope(d,levels[l]-b);
  assert(dash_g_curve(a,b,ma,mb,0)==a&&dash_g_curve(a,b,ma,mb,256)==b);
  for(int t=1;t<256;t++){
   int y=dash_g_curve(a,b,ma,mb,t);
   assert(d>=0?(y>=a&&y<=b):(y<=a&&y>=b));
  }
 }
 /* These RMC sentences are received in a burst. GPS time, not host
  * scheduling, must give the right sign and magnitude over midnight. */
 sample("235959.25","0.0",'A');assert(!dynamics.valid);
 sample("235959.75","4.0",'A');assert(!dynamics.valid);
 sample("000000.25","8.7",'A'); /* 10 mph in 1 second = 0.456 g */
 assert(dynamics.value==46&&dynamics.high==46&&dynamics.low==0);
 u32 at=dynamics.received;
 assert(dynamics_fresh(at)&&!dynamics_fresh(at+DYN_STALE_MS));
 sample("000000.25","30.0",'A');assert(dynamics.value==46);
 sample("000001.25","0.0",'A');assert(dynamics.value==-46&&dynamics.low==-46);
 assert(dynamics.bin[DYN_BINS-2].value==46&&dynamics.bin[DYN_BINS-1].value==-46);
 sample("000002.25","0.1",'A');assert(!dynamics.value&&dynamics.valid);
 sample("000003.25","100.0",'A');assert(!dynamics.valid&&!dynamics.seeded);
 sample("000004.25","0.0",'A');assert(!dynamics.valid);
 sample("000005.25","2.0",'A');assert(dynamics.valid&&dynamics.high==46&&dynamics.low==-46);
 sample("000006.25","",'A');assert(!dynamics.valid);
 sample("000007.25","8.0",'A');assert(!dynamics.valid);
 sample("000008.25","8.0",'V');assert(!dynamics.seeded);
 sample("000009.25","1.0",'A');
 sample("000012.25","3.0",'A');assert(!dynamics.valid&&!dynamics.bin[DYN_BINS-1].valid);
 sample("000013.25","bad",'A');assert(!dynamics.seeded);
 sample("260014","0.0",'A');assert(!dynamics.seeded);
 ts_reset_live();assert(!dynamics.low&&!dynamics.high);
 for(int i=0;i<=DYN_BINS+2;i++)dynamics_sample((u32)i*1000u,(u32)i*1000u,10*i);
 assert(dynamics.value==5&&dynamics.bin[0].valid);
 u32 base=(u32)(DYN_BINS+2)*1000u;
 int sp=10*(DYN_BINS+2);
 dynamics_sample(base+1400u,base+1400u,sp);
 dynamics_sample(base+2800u,base+2800u,sp);
 dynamics_sample(base+4200u,base+4200u,sp);
 assert(!dynamics.bin[DYN_BINS-2].valid&&dynamics.bin[DYN_BINS-1].valid);
 dynamics_sample(base+7100u,base+5200u,sp+100);assert(!dynamics.valid);
 ts_reset_for_wake();assert(!dynamics.seeded&&!dynamics.valid&&!dynamics.high);

 /* Old orders retain relative positions. The new ID and ninth bit must
  * survive an on-car save, including when the card is hidden. */
 dash_order_load("6412350");assert(streq(dash_order,"64712350"));
 dash_order_load("6412357");assert(streq(dash_order,"64712350"));
 dash_order_load("0123456");assert(streq(dash_order,DASH_DEFAULT_ORDER));
 pref.dash_card=DASH_CARD_DYNAMICS;
 assert(dash_card_enabled(DASH_CARD_DYNAMICS));
 sheet_page=P_SET_WIDGETS;sheet_focus=5;setting_adjust(K_RIGHT,1000);
 assert(!dash_card_enabled(DASH_CARD_DYNAMICS));
 save_prefs();pref.dash_widgets_off=0;pref.dash_card=0;load_prefs();
 assert(pref.dash_card==DASH_CARD_DYNAMICS&&!dash_card_enabled(DASH_CARD_DYNAMICS));
 setting_adjust(K_LEFT,1100);assert(dash_card_enabled(DASH_CARD_DYNAMICS));
 /* Live session sprint times, sustained cornering and R.S. Sport numeral rules. */
 dynamics_reset();
 for(int i=0;i<=8;i++){
  gps.course=(200+i*10)%360;dynamics.course_ok=1;
  dynamics_sample((u32)(i+1)*1000u,(u32)(i+1)*1000u,i*100);
 }
 assert(dynamics.best_run[0]>0&&dynamics.best_run[1]>0&&dynamics.best_run[2]>0&&dynamics.best_run[3]>0);
 assert(dynamics.best_run[4]>0&&dynamics.best_run[5]>0&&dynamics.best_run[6]>0&&dynamics.best_run[7]>0);
 assert(dynamics.corner_peak>0);
 assert(sp_digit_at("ETA+ 13:42",3)==-1&&sp_digit_at("ETA+ 13:42",5)==1&&sp_digit_at("ETA+ 13:42",7)==11);
 assert(sp_digit_at("+0.46 g",0)==13&&sp_digit_at("-0.87 g",0)==12&&sp_digit_at("--",0)==-1);
 pref.sport_numerals=1;save_prefs();pref.sport_numerals=0;load_prefs();
 assert(pref.sport_numerals==1&&dash_sport_digits());
 pref.sport_numerals=0;save_prefs();load_prefs();
 assert(!pref.sport_numerals&&!dash_sport_digits());
 /* Speed scale overlays stay distinct from the legal rail and casing across all presets. */
 appearance_init();
 for(int m=0;m<2;m++)for(int id=0;id<AP_CUSTOM;id++){
  ap_preset(&appearance,id);apply_palette(m);
  u16 panel=appearance_role(AP_HUD,C_PANEL),hot=dash_red(),tone=speed_legal_tone(id,hot);
  u16 drop=speed_drop_colour(id,panel,tone,hot);
  u16 accel=speed_accel_colour(id,panel,tone,hot,drop);
  u16 dcase=panel,decel=speed_decel_colour(id,panel,tone,hot,drop,&dcase);
  camera_visible=0;
  u16 avg=speed_avg_colour(id,panel,tone,hot,drop);
  assert(ap_contrast(panel,drop,35)&&speed_rgb_dist2(drop,tone)>=100*100);
  assert(ap_contrast(panel,accel,35)&&speed_rgb_dist2(accel,tone)>=80*80);
  assert(ap_contrast(dcase,decel,45)&&speed_rgb_dist2(decel,tone)>=80*80);
  assert(ap_contrast(panel,avg,45)&&speed_rgb_dist2(avg,tone)>=80*80);
 }
 puts("Driving dynamics: GPS timing, G conversion, validity, history and settings PASS");
 return 0;
}
