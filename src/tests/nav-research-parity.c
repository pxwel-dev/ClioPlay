/* Public synthetic test only: no user data. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <stdio.h>
int main(void){
 pref.learn_history=1;ni_notice_pending=0;mob_recording=mob_started=1;ml_reset();
 for(unsigned j=0;j<40;j++){
  unsigned c=1+j%2;u32 base=100u,actual=80u+j*9u;
  printf("%u,%u,%u,%u\n",j,c,ml_class_factor_q8(c,0,0),mob_ml.road_cls[c].count);
  ml_stage_class(c,0,base,actual,0);ml_stage_class(c,0,base,actual+20u,0);
  ml_commit_classes();ml_session_reset();
 }
 return 0;
}
