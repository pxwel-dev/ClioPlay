/* Deterministic RMC and chronological traversal replays. No user history. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#include "learning-road-fixture.h"

static u32 at;
static void observe(int mph10,int heading){
 at+=1000u;
 mob_rmc(at,800000000+at/1000,1,5328000,-213000,mph10,heading);
 dynamics_sample(at,at%DYN_DAY_MS,mph10);
 dynamics.course_ok=1;
 dp_sample(1);
 dp_match(0x12345,3,0);
}
static void replay(unsigned journey){
 dp_reset();dynamics_reset();mob_recording=1;
 for(int i=0;i<=8;i++)observe(i*100,350);
 assert(dp_live.stats.best[0]==30&&dp_live.stats.best[1]==60);
 assert(dp_live.stats.best[2]==20&&dp_live.stats.best[3]==20);
 assert(dp_live.stats.best[4]==31&&dp_live.stats.best[5]==62);
 observe(700,350);observe(600,350);
 assert(dp_live.stats.sharp==1); /* one event across two samples */
 for(int i=0;i<4;i++)observe(600,350);
 for(int i=0;i<3;i++){
  for(int v=550;v>=0;v-=50)observe(v,350);
  observe(0,350);observe(0,350);
  for(int v=50;v<=600;v+=50)observe(v,350);
 }
 for(int i=0;i<12;i++)observe(600,350);
 assert(dp_live.stats.stops==3&&dp_live.stats.bursts==1&&dp_live.stats.recoveries==1);
 assert(dp_live.stats.queue&&dp_live.stats.steady);
 observe(600,0);assert(!dp_live.stats.corner);
 observe(600,10);assert(dp_live.stats.corner==48); /* heading wraps north */
 observe(600,180);assert(dp_live.stats.corner==48);
 assert(dp_live.stats.up==46&&dp_live.stats.down==46);
 mob_live=(struct MobJourney){.origin={5328000,-213000},.dest={5329400,-211000},
   .distance=3200+journey*100,.duration=145,.depart=800000000+journey*86400,.serial=journey};
 mob.journey[mob.head++]=mob_live;mob.serial=mob.n=journey;
 struct DpStage*s=dp_stage(0x12345);
 s->predicted=200;s->actual=246;
 dp_commit();
 assert(dp.drives==journey);
 dp_commit();assert(dp.drives==journey);
}
static int section(int tag){
 for(int off=29;off+3<=qr_sync_len-2;){
  int n=qr_sync_buf[off+1]+256*qr_sync_buf[off+2];
  assert(off+3+n<=qr_sync_len-2);
  if(qr_sync_buf[off]==tag)return n;
  off+=3+n;
 }
 return 0;
}
/* Exercise the production ordering with one real CPR fixture, from the
 * fresh receiver observation through the route matcher and durable MOB1. */
static void recorder_replay(void){
 FILE*f=fixture();route_data_generation=1;
 route_status=R_IDLE;atlas_ready=atlas_probe=0;atlas_route_region=0;
 pref.weather_off=1;pref.learn_history=1;ni_notice_pending=0;
 mob_session_begin(1000,1,lat-700,lon);traffic_learning_reset();dynamics_reset();
 for(int i=0;i<=89;i++){
  u32 now=2000u+1000u*i;
  int speed=i==76?140:i==77?180:250;
  mob_rmc(now,epoch+i,1,lat-700+i*10,lon,speed,0);
  dynamics_sample(now,now,speed);
  assert(mob_sample(now));
  if(mob_started)traffic_learn_sample();
 }
 u32 key=traffic_key_for_arc(0,0);assert(key&&direct_traversal.key==key);
 assert(dp_live.stats.sharp==1&&dp_live.stats.intervals==89);
 assert(mob_finish(92000));assert(dp.drives==1&&dp.total.sharp==1);
 memzero(&dp,sizeof(dp));mob_model_reset();mob_load();dp_load();
 assert(dp.drives==1&&dp.total.sharp==1&&dp.groups[2].down.n==1);
 struct DpRoad*r=dp_find(key,0);
 assert(r&&r->passes==1&&r->pressure>=60);
 struct CprBase b;assert(route_read_base(0,&b));
 /* A validated correction scales with the remaining road. No overlap
  * with live adaptation, unknown contexts or unsupported routes. */
 dp.drives=10;dp.eligible=1;
 r->trained=8;r->tested=7;r->residual=20;r->base_error=20;r->trial_error=10;
 assert(dp_part_delay(0,&b,100,100,1,0)==10);
 assert(dp_part_delay(0,&b,50,50,1,0)==5);
 assert(!dp_part_delay(0,&b,100,100,1,1));
 assert(!dp_part_delay(0,&b,100,100,0,0));
 pref.learn_history=0;mob_stop_recording();assert(!dp.drives&&s_open(DP_FILE,O_RDONLY_,0)<0);
 pref.learn_history=1;fclose(f);routefd=-1;routeok=0;mob_clear();
}
int main(int argc,char**argv){
 load_prefs();pref.learn_history=1;ni_notice_pending=0;
 mob_clear();mob_recording=1;
 observe(0,0);observe(100,0);observe(200,0);
 at+=2000;observe(300,0);observe(400,0);assert(!dp_live.stats.best[0]);
 observe(1200,0);observe(400,0);assert(dp_live.stats.sharp==0);
 for(unsigned j=1;j<=12;j++){
  replay(j);
  if(j<10)assert(!dp_extra(dp_find(0x12345,0),200,0));
 }
 struct DpRoad*r=dp_find(0x12345,0);
 assert(r&&r->tested>=6&&r->trial_error<r->base_error);
 assert(dp_extra(r,200,0)==23);
 /* No gain on independent later journeys -> withdraw the correction. */
 struct DpRoad downgraded=*r;
 for(int i=0;i<12;i++)dp_validate(&downgraded,200,200);
 assert(!dp_extra(&downgraded,200,0));
 struct DpRoad neutral={0};
 for(int i=0;i<20;i++)dp_validate(&neutral,200,250);
 assert(!dp_extra(&neutral,200,0)); /* no dynamics evidence */
 static struct RouteOptions choices;
 choices.count=2;
 choices.alt[0].cost_ds=5000;choices.alt[0].flow_known=4800;choices.alt[0].flow_cost=1200;
 choices.alt[1].cost_ds=5300;choices.alt[1].flow_known=4900;choices.alt[1].flow_cost=300;
 assert(rp_smoothest(&choices)==1);
 choices.alt[0].flow_known=10;assert(rp_smoothest(&choices)==-1);
 choices.alt[0].flow_known=4800;choices.alt[1].cost_ds=6400;assert(rp_smoothest(&choices)==-1);
 pref.prefer_smooth=1;save_prefs();pref.prefer_smooth=0;load_prefs();
 assert(pref.prefer_smooth);ni_notice_pending=0;
 dp_load();assert(dp.eligible&&dp.drives==12&&dp.total.sharp==12&&dp.total.corner==48);
 ts_live.cur.moving_s=125;
 ts_commit_mobility_receipt(&mob_live);ts_finalize_receipt(at,1);
 assert(ts_last.journey_serial==12);
 int frames=qr_sync_build();
 assert(frames>0&&frames<=24&&section(0x12)==214&&section(5)>=42&&section(4));
 if(argc==2){
  FILE*f=fopen(argv[1],"wb");assert(f);
  assert(fwrite(qr_sync_buf,1,qr_sync_len,f)==(size_t)qr_sync_len);assert(!fclose(f));
 }
 nfaves=FAVE_MAX;
 for(int i=0;i<nfaves;i++)copystr(faves[i].name,sizeof(faves[i].name),"An unusually long favourite name");
 trip.active=1;trip.count=TRIP_MAX_TARGETS;
 for(int i=0;i<trip.count;i++)copystr(trip.target[i].name,sizeof(trip.target[i].name),"A very long name for a trip stop");
 frames=qr_sync_build();assert(frames<=24&&section(0x12)==214&&section(4)&&section(5)>=42);
 /* Opt-out and weather revocation cannot replay stale QR/profile data. */
 dp.groups[10].up=(struct DpMean){245,10};assert(dp_forget_weather());dp_load();
 assert(!dp.groups[10].up.n&&dp.drives==12);
 pref.learn_history=0;qr_sync_build();assert(!section(0x12)&&!dp_find(0x12345,0));
 pref.learn_history=1;
 FILE*f=fopen(DP_FILE,"ab");assert(f);fputc(1,f);fclose(f);
 dp_load();assert(!dp.drives);
 mob_clear();assert(s_open(DP_FILE,O_RDONLY_,0)<0);
 recorder_replay();
 puts("Driving profile: GPS continuity, timing, queue, cornering, prediction, storage, QR and privacy PASS");
}
