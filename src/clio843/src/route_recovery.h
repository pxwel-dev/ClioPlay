#pragma once
/* Keep a transient match failure separate from a cancelled trip. Timers
 * use the monotonic UI clock, including across the 32-bit wrap. */
static struct {
 u32 at,delay;
 s32 lat,lon;
 int attempts,waiting,lost_fix;
} trip_retry;
static void trip_retry_clear(void){memzero(&trip_retry,sizeof(trip_retry));}
static int trip_match_failed(void){
 return route_status==R_UNREACHABLE||route_status==R_NOROAD;
}
static int trip_retry_allowed(void){
 if(trip_start_calculating)return trip_draft_valid&&trip_draft.count>0;
 if(trip_manual_preview&&!trip_draft_start)return 0;
 return trip.active&&!trip.paused&&trip.active_idx>=0&&trip.active_idx<trip.count;
}
static void trip_retry_service(u32 now){
 static const u32 delays[]={3000,8000,20000,45000,90000};
 if(!trip_retry_allowed()||route_status==R_READY||
    (route_status>=R_NOFILE&&!trip_match_failed())){
  trip_retry_clear();return;
 }
 if(!trip_match_failed()||trip_need_route)return;
 if(!trip_retry.waiting){
  trip_retry.waiting=1;trip_retry.at=now;
  trip_retry.lat=car_lat();trip_retry.lon=car_lon();
  trip_retry.delay=delays[trip_retry.attempts];
  if(trip_retry.attempts<4)trip_retry.attempts++;
  trip_retry.lost_fix=!gps.fix;render_background_dirty=1;
  return;
 }
 if(!gps.fix){trip_retry.lost_fix=1;return;}
 u32 age=now-trip_retry.at;
 if(age<3000u)return;
 if(age<trip_retry.delay&&!trip_retry.lost_fix&&
    geo_seg_m(trip_retry.lat,trip_retry.lon,car_lat(),car_lon())<80u)return;
 trip_retry.waiting=0;trip_need_route=1;trip_route_defer=0;
}
static int route_transition_pending(u32 now);
static int route_exit_wait;
