#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static void iso(const char*s){copystr(region_iso,sizeof(region_iso),s);}
int main(void){
 struct SpeedNeighbour v[8];memzero(v,sizeof(v));int flags=0;
 for(int i=0;i<5;i++){v[i].name=i+1;v[i].local=1;}
 /* Same decision code as the live matcher. Country baselines require a
  * demonstrably urban network; sparse/rural geometry remains unknown. */
 assert(speed_estimate_choice(v,4,"FR",&flags)==0);
 assert(speed_estimate_choice(v,5,"FR",&flags)==50&&flags==1);
 assert(!speed_estimate_choice(v,5,"ES",&flags));
 assert(!speed_estimate_choice(v,5,"GB",&flags));
 assert(!speed_estimate_choice(v,5,"US",&flags));
 assert(!speed_estimate_choice(v,5,"ZZ",&flags));
 for(int i=0;i<3;i++){v[i].value=30;v[i].flags=2;}
 assert(speed_estimate_choice(v,5,"GB",&flags)==30&&flags==3);
 v[3].value=20;v[3].flags=2;
 assert(speed_estimate_choice(v,5,"GB",&flags)==30);
 v[4].value=20;v[4].flags=2;
 assert(!speed_estimate_choice(v,5,"GB",&flags));
 for(int i=0;i<5;i++){v[i].value=30;v[i].flags=0;}
 assert(speed_estimate_choice(v,5,"ES",&flags)==30&&flags==1);
 v[0].value=20;v[1].value=20;
 assert(!speed_estimate_choice(v,5,"FR",&flags));
 for(int i=0;i<5;i++)v[i].value=100;
 assert(!speed_estimate_choice(v,5,"FR",&flags));
 struct RoadCtx r={0};r.valid=1;r.speed=r.reverse_speed=30;r.speed_flags=r.reverse_flags=2;
 assert(speed_local_vote(&r,1,&flags)==30&&flags==2);
 assert(!speed_local_vote(&r,0,&flags));
 r.speed_flags=3;assert(!speed_local_vote(&r,1,&flags)); // no chained estimates
 r.speed_flags=2;r.reverse_speed=20;assert(!speed_local_vote(&r,1,&flags));
 r.reverse_speed=0;r.reverse_flags=16;assert(speed_local_vote(&r,1,&flags)==30);
 r.reverse_flags=8;assert(!speed_local_vote(&r,1,&flags));
 struct RoadGeomRef ref={0};ref.valid=1;ref.cls=5;mapfmt=5;
 roadctx=r;roadctx.speed=30;roadctx.speed_flags=2;road_estimate_missing(&ref);
 assert(roadctx.speed==30&&roadctx.speed_flags==2);
 roadctx.speed=0;roadctx.speed_flags=8;road_estimate_missing(&ref);assert(roadctx.speed_flags==8);
 roadctx.speed_flags=4;road_estimate_missing(&ref);assert(roadctx.speed_flags==4);
 roadctx.speed_flags=roadctx.reverse_flags=16;road_estimate_missing(&ref);assert(!roadctx.speed);
 char b[32]="";iso("GB");region_flags=1;pref.units=0;r.speed=30;r.speed_flags=3;
 append_road_limit(b,sizeof(b),&r);assert(!strcmp(b,"30?"));
 pref.units=1;b[0]=0;append_road_limit(b,sizeof(b),&r);assert(!strcmp(b,"48?"));
 /* Speed dial hysteresis, monotonic interpolation across clock wrap,
  * transient GPS loss, unit switching and independent warning threshold. */
 gps.fix=1;gps.mph10=300;roadctx=r;roadctx.speed_flags=2;pref.units=2;
 speed_sample(0xffffff80u);
 assert(dial.step==10&&dial.limit==30&&!speed_excess()&&!hud_is_overspeed());
 gps.mph10=340;speed_sample(0xffffff90u);
 assert(speed_excess()==4&&hud_is_overspeed()&&speed_pointer(0xffffff90u)==30*256);
 assert(speed_pointer(0x12u)==32*256&&speed_pointer(0x94u)==34*256);
 assert(!speed_animating(0x500u));
 gps.mph10=370;speed_sample(2000);assert(dial.step==15);
 gps.mph10=350;speed_sample(3000);assert(dial.step==15);
 gps.mph10=300;speed_sample(4000);assert(dial.step==10);
 gps.mph10=301;speed_sample(5000);assert(!speed_excess()&&hud_is_overspeed());
 gps.fix=0;speed_sample(6000);assert(!dial.valid&&!speed_animating(6010));
 gps.fix=1;pref.units=1;speed_sample(7000);
 assert(dial.limit==48&&speed_pointer(7000)==display_speed()*256);
 assert(!speed_fixed(0,0)&&!speed_fixed(30,1)&&!speed_fixed(30,8)&&!speed_fixed(30,4));
 /* A lower limit on a different branch must never be offered. */
 pref.units=2;gps.mph10=270;
 speed_look.count=1;speed_look.value=20;speed_look.source=30;speed_look.flags=2;
 speed_look.metres=111;speed_look.side=1;
 speed_look.path[0].elat=100;speed_look.lat=120;
 trip.active=0;assert(speed_drop()==20);
 trip.active=1;route_status=R_READY;route_head=0;route_n=3;
 route_lat[0]=0;route_lat[1]=100;route_lat[2]=140;
 route_lon[0]=route_lon[1]=route_lon[2]=0;
 assert(speed_drop()==20);
 route_lat[2]=100;route_lon[2]=50;assert(!speed_drop());
 route_status=R_CALC;assert(!speed_drop());
 trip.active=0;roadctx.speed_flags=3;assert(!speed_drop());
 roadctx.speed_flags=2;speed_look.metres=310;assert(!speed_drop());
 speed_look.metres=50;speed_look.value=40;assert(!speed_drop());
 /* Clean 5/10/20 subdivisions, predictive 2s trend threshold/clamp, and average-camera range. */
 assert(speed_scale_sub(10)==2&&speed_scale_sub(15)==3&&speed_scale_sub(20)==4&&speed_scale_sub(25)==5);
 assert(speed_scale_sub(30)==3&&speed_scale_sub(40)==4&&speed_scale_sub(50)==5);
 dynamics_reset();pref.units=2;gps.fix=1;gps.mph10=350;roadctx.speed=40;roadctx.speed_flags=2;
 dial.valid=0;speed_sample(10000);assert(dial.trend_to==0);
 dynamics_sample(11000,11000,350);dynamics_sample(12000,12000,400); /* +0.23 g -> +10 mph over 2s */
 gps.mph10=400;speed_sample(12000);assert(dial.trend_to>0&&speed_animating(12100));
 dynamics_sample(13000,13000,405); /* +0.02 g < threshold -> clears trend */
 gps.mph10=405;speed_sample(13000);assert(dial.trend_to==0);
 camera_visible=1;camera_average=1;camera_average_speed=80; /* 80 kph ~= 50 mph */
 camera_current.kind=3;camera_current.speed=50;camera_current.flags=2;
 assert(speed_camera_avg_q8()>49*256&&speed_camera_avg_q8()<51*256);
 gps.mph10=200;speed_sample(14000);assert(dial.step*4>=50);
 camera_visible=camera_average=0;
 puts("Speed estimates passed: urban evidence threshold, metric/imperial, regional exclusions, local consensus/conflicts, explicit/variable/unrestricted priority and visible ?.");
 return 0;
}
