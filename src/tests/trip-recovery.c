/* Controlled model clock and the real preview compositor. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>

static void tick(u32 now){
 hud_capture_ms=now;render_runtime_step(now,1);
}
static void transitions(void){
 u32 now=30000;
 hud_capture_clock=1;hud_capture_ms=now;
 screen=SCR_MAP;gps.fix=track_valid=display_course_valid=1;
 gps.lat=track_lat=5498500;gps.lon=track_lon=-166900;
 gps.hour=12;gps.min=20;
 apply_palette(1);menu_reset(now);hud_reset_animations();render_runtime_reset(now);
 tick(now);tick(now+=500);
 rp_open_explore_direct(now);
 rp_live_new_trip("Metrocentre",5495680,-167400,now);
 assert(trip_need_route&&route_transition_pending(now));
 trip_service();trip_service();
 assert(trip_need_route&&route_status!=R_CALC);
 for(int i=0;i<500&&route_transition_pending(now);i++)tick(now+=10);
 assert(!route_transition_pending(now)&&!explore.frames&&!overlay.batch_count);
 /* Simulate a live CH search, then close preview. Preserve the query. */
 trip_need_route=0;route_status=R_CALC;route_expanded=123;
 tick(now+=100);
 assert(renderer.ui_period==FRAME_CALC_MAP_MS&&rp_loading());
 struct HudBox dock=rp_dock_pose(now);
 static u16 bar[W];
 memcpy(bar,display_fb+(dock.y+dock.h-6)*W,sizeof(bar));
 tick(now+=210);
 assert(memcmp(bar,display_fb+(dock.y+dock.h-6)*W,sizeof(bar)));
 rp_exit_route_preview(now,0);
 assert(!rp_active&&route_transition_pending(now));
 tick(now+=1);assert(renderer.ui_period==FRAME_UI_MS);
 for(int i=0;i<500&&route_transition_pending(now);i++)tick(now+=10);
 assert(!route_transition_pending(now)&&!freecam_transition_active());
 assert(route_status==R_CALC&&route_expanded==123&&!trip_need_route);
 tick(now+=1);assert(renderer.ui_period==FRAME_CALC_MAP_MS);
 /* The manual draft path used to cancel and restart the entire search. */
 trip_draft=trip;trip_draft_valid=trip_draft_start=1;
 trip_manual_preview=TRIP_PREVIEW_ROUTING;trip_preview_replaced_route=1;
 rp_continue_start(now);
 assert(route_status==R_CALC&&trip_start_calculating&&!trip_manual_preview&&
        route_expanded==123&&!trip_need_route&&trip_draft_valid);
 trip_start_calculating=trip_preview_replaced_route=0;trip_discard_draft();
}
static void failures(void){
 u32 now=0xfffffc00u;
 route_status=R_UNREACHABLE;trip_retry_service(now);
 assert(trip_retry.waiting&&trip_retry.delay==3000&&!trip_need_route);
 trip_retry_service(now+2999);assert(!trip_need_route);
 trip_retry_service(now+=3000);assert(trip_need_route&&!trip_retry.waiting);
 trip_need_route=0;route_status=R_NOROAD;trip_retry_service(now);
 assert(trip_retry.delay==8000);
 gps.fix=0;trip_retry_service(now+=9000);assert(!trip_need_route);
 gps.fix=1;trip_retry_service(now);assert(trip_need_route);
 trip_need_route=0;trip_retry_service(now);assert(trip_retry.delay==20000);
 gps.lat+=200;track_lat=gps.lat;
 trip_retry_service(now+=3000);assert(trip_need_route);
 for(int i=0;i<4;i++){
  trip_need_route=0;trip_retry_service(now);
  assert(trip_retry.delay==(i==0?45000:90000));
  trip_retry_service(now+trip_retry.delay-1);assert(!trip_need_route);
  now+=trip_retry.delay;trip_retry_service(now);assert(trip_need_route);
 }
 trip_need_route=0;route_status=R_READY;trip_retry_service(now);
 assert(!trip_retry.attempts&&!trip_retry.waiting);
 route_status=R_ERROR;trip_retry_service(now);assert(!trip_retry.waiting);
 route_status=R_UNREACHABLE;trip.paused=1;trip_retry_service(now);
 assert(!trip_retry.waiting);
 trip.paused=0;trip_retry_service(now);assert(trip_retry.waiting);
 clear_trip();trip_retry_service(now+100000);assert(!trip_need_route&&!trip_retry.waiting);
}
static void widths(void){
 u32 now=90000;
 hw_bluetooth_enabled=1;pref.language=0;menu_reset(now);
 menu_open(P_HOME,0,now);menu_settle(now);
 struct HudBox home=menu_pose(now);
 menu_push(P_SET_NAV,0,now);
 struct HudBox mid=menu_pose(now+160),nav=menu_pose(now+320);
 assert(home.w<280&&nav.w<372&&home.w<mid.w&&mid.w<nav.w);
 assert(home.x*2+home.w==W&&nav.x*2+nav.w==W);
 menu_back(now+400);assert(menu_pose(now+560).w<nav.w&&menu_pose(now+720).w==home.w);
}
int main(void){transitions();failures();widths();return 0;}
