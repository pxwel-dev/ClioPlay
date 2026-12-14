/* P1 public synthetic test: no geographic user data or real traces. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
static void drive(u32 start){
 u32 e=mob_epoch(2026,1,1,12,0,0);
 mob_session_begin(start,1,5000000,100000);
 for(unsigned i=1;i<=70;i++){
  mob_rmc(start+i*1000u,e+i,1,5000000+(s32)i*10,100000,250,0);
  if(mob_sample(start+i*1000u)&&mob_started)traffic_learn_sample();
 }
 assert(mob_started&&mob_live.duration>=60&&mob_live.distance>=150);
}
static int logged(const char* needle){
 FILE*f=fopen(STATE_LOG,"r");if(!f)return 0;char b[512];int found=0;
 while(fgets(b,sizeof(b),f))if(strstr(b,needle))found=1;
 fclose(f);return found;
}
int main(void){
 pref.learn_history=1;ni_notice_pending=0;pref.debug=0;routeok=atlas_ready=atlas_probe=0;route_status=R_IDLE;
 mob_clear();s_unlink(STATE_LOG);drive(1000u);
 assert(ld_counts[LD_recorder_samples]==70u);
 assert(ld_counts[LD_predeparture]>0&&ld_counts[LD_learn_calls]>0);
 assert(ld_counts[LD_graph_missing]==ld_counts[LD_learn_calls]);
 assert(!ld_counts[LD_matched]);
 for(unsigned i=0;i<201;i++)ml_stage_class(3,0,100,200,0);
 assert(ld_counts[LD_class_stage]==200&&ld_counts[LD_class_stage_full]==1);
 mob_stage_road(0,MOB_UNKNOWN,1);assert(ld_counts[LD_road_stage_rejected]==1);
 ld_counts[LD_ambiguous]=0x7fffffffu;ld_inc(LD_ambiguous);assert(ld_counts[LD_ambiguous]==0x7fffffffu);
 assert(mob_finish(72000u));assert(mob_ml.road_cls[3].count==1);
 for(unsigned i=0;i<LD_COUNT;i++)assert(!ld_counts[i]);
 assert(!logged("LEARN DIAG"));
 pref.debug=1;drive(100000u);mob_stage_road(5,mob_epoch(2026,1,1,12,0,0),200);
 ml_stage_class(3,0,100,200,0);assert(mob_finish(171000u));
 assert(logged("LEARN DIAG BEGIN v1")&&logged("LEARN DIAG END v1")&&logged("LEARN DIAG v1")&&logged("mob_saved=1")&&logged("class_commit=1")&&logged("road_commit=1"));
 assert(!logged("5000000")&&!logged("100000"));
 s_unlink(STATE_LOG);drive(200000u);assert(mkdir(MOB_TEMP,0700)==0);
 assert(!mob_finish(271000u));assert(logged("mob_save_failed=1")&&logged("mob_saved=0"));assert(rmdir(MOB_TEMP)==0);
 s_unlink(STATE_LOG);drive(300000u);assert(ld_counts[LD_recorder_samples]);
 mob_stop_recording();for(unsigned i=0;i<LD_COUNT;i++)assert(!ld_counts[i]);assert(!logged("LEARN DIAG"));
 pref.debug=0;diagnostic_state_service(1000u);assert(!logged("CLIO DIAG"));
 pref.debug=1;diagnostic_state_service(1000u);assert(logged("CLIO DIAG v1"));
 FILE*diag=fopen(STATE_LOG,"r");assert(diag);char line[512];unsigned count=0;while(fgets(line,sizeof(line),diag))if(strstr(line,"CLIO DIAG v1"))count++;fclose(diag);assert(count==1);
 diagnostic_state_service(2000u);diag=fopen(STATE_LOG,"r");assert(diag);count=0;while(fgets(line,sizeof(line),diag))if(strstr(line,"CLIO DIAG v1"))count++;fclose(diag);assert(count==1);
 pref.weather_off=0;forecast_clock.valid=1;forecast_trust_utc=0;u32 before_gen=pr_wx_generation;struct WfcClock before_clock=forecast_clock;
 struct DiagState state=diagnostic_state(5000u);assert(!state.clock&&pr_wx_generation==before_gen&&forecast_clock.valid==before_clock.valid&&forecast_clock.utc==before_clock.utc&&forecast_clock.ms==before_clock.ms);
 puts("Learning diagnostics: bounded counts, no-graph, staging, commit/failure, debug gate and reset passed.");return 0;
}
