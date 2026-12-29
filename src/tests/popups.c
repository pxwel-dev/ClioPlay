/* Actual popup renderer, handlers and compositor with a controlled clock. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static void setup(u32 now){
 hud_capture_clock=1;hud_capture_ms=now;screen=SCR_MAP;modal=MOD_NONE;
 kbd_picker=0;coordinates_active=0;trip.active=0;trip.count=2;trip.active_idx=0;
 pref.language=0;pref.debug=0;pref.theme=THEME_NIGHT;nbtdev=1;
 copystr(btdev[0].name,sizeof(btdev[0].name),"Saved phone");
 mapok=0;gps.fix=0;track_valid=1;gps.hour=12;gps.min=35;car.tempok=0;
 track_lat=track_lon=gps.lat=gps.lon=0;track_course=display_course=70;display_course_valid=1;
 route_status=R_IDLE;freecam=0;freecam_anim_mode=FC_ANIM_NONE;
 hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();apply_palette(1);render_runtime_reset(now);
}
static void at(u32 now,int changed){hud_capture_ms=now;render_runtime_step(now,changed);}
static void gradient(void){for(int y=0;y<H;y++)for(int x=0;x<W;x++)fb[y*W+x]=rgb((x*3+y)%256,(x+y*2)%256,(x*2+y)%256);}
int main(void){
 /* The thumb reflects the viewport fraction and reaches both exact ends. */
 for(int total=0;total<=100;total++)for(int visible=1;visible<=10;visible++){
  struct UiScroll top=ui_scroll_geometry(42,222,0,visible,total);
  if(total<=visible){assert(!top.height);continue;}
  assert(top.top==42&&top.height>=8&&top.height<=222);
  struct UiScroll bottom=ui_scroll_geometry(42,222,total-visible,visible,total);
  assert(bottom.top+bottom.height==264&&bottom.height==top.height);
  int previous=42;
  for(int first=0;first<=total-visible;first++){
   struct UiScroll b=ui_scroll_geometry(42,222,first,visible,total);
   assert(b.top>=previous&&b.top+b.height<=264);previous=b.top;
  }
  assert(ui_scroll_geometry(42,222,-5,visible,total).top==42);
  assert(ui_scroll_geometry(42,222,total+5,visible,total).top==bottom.top);
 }
 assert(ui_scroll_geometry(0,200,0,5,10).height==100);
 assert(ui_scroll_geometry(0,200,0,5,20).height==50);

 setup(10000);at(10000,1);at(10400,1);
 u32 clock_at=hud_tween[HC_CLOCK].position_at;
 modal=MOD_INTELLIGENCE_NOTICE;popup_prepare(10401);
 assert(popup_pose(10401).a==0&&popup_animating(10401));
 struct HudBox mid=popup_pose(10561);assert(mid.a>0&&mid.a<256&&mid.w<popup.to.w);
 popup_prepare(10561);assert(popup.at==10401); /* observation must not replay entry */
 popup_prepare(10721);hud_capture_ms=10721;draw_modal();assert(popup_pose(10721).a==256&&!popup_animating(10721));
 assert(hud_tween[HC_CLOCK].position_at==clock_at);
 /* Mirror the panel during presentation and reverse before it settles. */
 struct HudBox start=popup_pose(10721);pref.map_right=1;popup_prepare(10722);
 struct HudBox moving=popup_pose(10802);
 assert(moving.x<start.x&&moving.x>popup.to.x&&popup_animating(10802));
 u32 content_at=popup.content_at;
 modal=MOD_NONE;popup_prepare(10802);
 assert(hud_box_eq(moving,popup_pose(10802))&&popup.content_at==content_at);
 pref.map_right=0;modal=MOD_INTELLIGENCE_NOTICE;popup_prepare(10803);
 popup_prepare(11220);assert(popup_pose(11220).h==DASH_BODY_H&&popup.card.count==5);
 /* Exit survives the model being cleared and the underlying screen changing. */
 modal=MOD_NONE;screen=SCR_MENU;popup_prepare(11221);
 assert(popup.card.count==5&&popup_pose(11221).a==256);
 assert(popup_pose(11381).a>0&&popup_pose(11381).a<256);
 assert(popup_pose(11541).a==0&&popup_animating(11541));
 hud_capture_ms=11541;draw_modal();assert(!popup_animating(11541)); /* final clear is presented */
 screen=SCR_SHEET;popup_prepare(11550);assert(!popup_animating(11550));
 /* Closing during entry, then opening another popup, starts at the current pose. */
 modal=MOD_INTELLIGENCE_NOTICE;trip.active=1;popup_prepare(11600);popup_prepare(11700);
 mid=popup_pose(11700);modal=MOD_NONE;popup_prepare(11700);assert(hud_box_eq(mid,popup_pose(11700)));
 modal=MOD_INTELLIGENCE_NOTICE;popup_prepare(11750);assert(popup.from.a>0&&popup.at==11750);

 /* Both driving layouts, themes and trip states. */
 for(int night=0;night<2;night++)for(int active=0;active<2;active++)for(int side=0;side<2;side++){
  setup(20000);apply_palette(night);trip.active=active;pref.map_right=side;
  modal=MOD_INTELLIGENCE_NOTICE;popup_prepare(20000);popup_settle_for_capture(20000);
  assert(popup.card.count>0&&popup.card.count<=POPUP_ITEMS&&popup.card.box.h<=H);
  struct PopupView*v=&popup.card;
  assert(v->box.w>=dash_clock_box().w&&v->box.h==DASH_BODY_H);
  for(int i=0;i<v->count;i++){struct PopupItem*r=&v->item[i];assert(r->x>=v->box.x+8&&r->x+r->w<=v->box.x+v->box.w-8);assert(r->y>=v->box.y+5&&r->y+(r->button?22:14)<=v->box.y+v->box.h-5);}

  gradient();draw_modal();
  assert(clip_x==0&&clip_y==0&&clip_right==W&&clip_bottom==H&&hud_ink_alpha==16);
 }
 setup(30500);apply_palette(0);modal=MOD_INTELLIGENCE_NOTICE;popup_prepare(30500);popup_settle_for_capture(30500);
 gradient();draw_modal();{struct HudBox f=popup_focus(30500);int x=popup.card.box.x+f.x+5,y=popup.card.box.y+f.y+5;assert(fb[y*W+x]==C_ACTIVE);} /* same light-theme menu blue, position-independent */
 /* Standalone freecam and Trips share one compact point confirmation. */
 setup(40000);freecam=1;cam_lat=5497100;cam_lon=-161367;key_handle(K_ENTER);
 assert(rp_active&&rp_explore_confirm&&!modal&&cam_lat==5497100&&cam_lon==-161367);
 assert(!popup_requested_key()&&rp_dock_target_box().h==RP_DOCK_HEIGHT);
 key_handle(K_LEFT);assert(rp_explore_focus==1);
 key_handle(K_RIGHT);assert(!rp_explore_focus);
 key_handle(K_UP);assert(rp_explore_focus==1);
 key_handle(K_DOWN);assert(!rp_explore_focus);
 key_handle(K_BACK);assert(!rp_explore_confirm&&rp_active);
 key_handle(K_MAP);assert(!freecam&&!rp_active);
 /* Popup frame requests use the pill clock without waiting for a map frame. */
 setup(50000);at(50000,1);at(50500,1);renderer.map_at=60000;render_background_dirty=0;
 modal=MOD_INTELLIGENCE_NOTICE;at(50501,0);u32 presents=render_stats.presents,maps=render_stats.maps;
 for(u32 t=50502;t<50890;t++)at(t,0);
 assert(render_stats.presents>=presents+4&&render_stats.maps-maps<=render_stats.presents-presents&&!popup_animating(50889));
 modal=MOD_NONE;at(50891,0);assert(renderer.ui_period==50);
 for(u32 t=50892;t<51300;t++)at(t,0);
 assert(!popup_animating(51300)&&popup_pose(51300).a==0);
 /* Menu dismissal must request the final clear while the camera shifts back to the driving anchor. */
 setup(52000);screen=SCR_MENU;modal=MOD_INTELLIGENCE_NOTICE;
 for(u32 t=52000;t<52500;t++)at(t,t==52000);
 modal=MOD_NONE;u32 menu_maps=render_stats.maps;
 for(u32 t=52500;t<53000;t++)at(t,0);
 assert(!popup_animating(53000)&&popup_pose(53000).a==0&&popup.presented_at>=52820&&render_stats.maps-menu_maps<=7);
 /* Route calculation caps popup, HUD and map together at five presentations. */
 setup(60000);route_status=R_CALC;modal=MOD_INTELLIGENCE_NOTICE;
 for(u32 t=60000;t<61000;t++)at(t,t%100==0);
 assert(render_stats.presents==5&&render_stats.maps==1);
 /* A clipped child glass surface cannot leak outside an animated parent. */
 setup(70000);gradient();u16 original[FB_PIX];memcpy(original,fb,sizeof original);
 clip_x=100;clip_y=100;clip_right=140;clip_bottom=130;
 hud_glass_surface((struct HudBox){80,80,100,80,256},C_PANEL,C_BORDER,12,0);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++)if(x<100||x>=140||y<100||y>=130)assert(fb[y*W+x]==original[y*W+x]);
 clip_x=clip_y=0;clip_right=W;clip_bottom=H;
 /* Unsigned clock rollover retains the same entrance duration. */
 setup(0xffffff80u);modal=MOD_INTELLIGENCE_NOTICE;popup_prepare(0xffffff80u);
 assert(popup_pose(0x20u).a>0&&popup_pose(0x20u).a<256);
 hud_capture_ms=0xc0u;draw_modal();assert(popup_pose(0xc0u).a==256&&!popup_animating(0xc0u));
 puts("Popups: all families, glass, entrance/exit/resize/reversal, animated focus/text, retained close data, input, clipping, independent 20 Hz scheduling and 5 Hz routing cap passed.");
}
