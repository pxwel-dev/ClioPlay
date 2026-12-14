/* One-time legacy archiving on a simulated card. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stddef.h>
#include "learning-road-fixture.h"
static void put(const char*path,const char*s){
 FILE*f=fopen(path,"wb");assert(f);assert(fputs(s,f)>=0);assert(!fclose(f));
}
static void check(const char*path,const char*s){
 char b[80]={0};FILE*f=fopen(path,"rb");assert(f);assert(fread(b,1,sizeof b,f)==strlen(s)&&!strcmp(s,b));fclose(f);
}
int main(void){
 pref.learn_history=1;ni_notice_pending=0;
 /* A clean card gets the same permanent marker, with no archive folder.
  * Later releases may encounter years of new data on this card. */
 struct HistoryPlan p;
 assert(history_archive_start()&&history_read_plan(HA_READY,&p)&&!p.mask);
 assert(!state_marker(HA_ROOT));
 put(STATE_DIR "/history.dat","first new drive");
 assert(history_archive_start()&&!state_marker(HA_ROOT));
 check(STATE_DIR "/history.dat","first new drive");
 assert(!s_unlink(STATE_DIR "/history.dat")&&!s_unlink(HA_READY));
 /* A skipped release reaches the ordinary startup entry with old files. */
 put(STATE_DIR "/history.dat","legacy only");
 assert(history_archive_start()&&history_read_plan(HA_READY,&p)&&p.mask==1);
 check(HA_DIR "/history.dat","legacy only");
 assert(history_delete_archive()&&!s_unlink(HA_READY));
 /* A separate card loses power during its first archive. */
 put(STATE_DIR "/history.dat","trace");put(STATE_DIR "/mobility.dat","old");
 put(STATE_DIR "/mobility-ml.dat","long");put(STATE_DIR "/a6.bak","model");
 put(STATE_DIR "/lasttrip.dat","receipt");put(STATE_DIR "/faves.dat","keep");
 put(STATE_DIR "/trip.dat","trip");put(STATE_DIR "/prefs.ini","prefs");
 put(STATE_DIR "/mobili~2.dat","MNI1old");put(STATE_DIR "/mobili~3.dat","unrelated");
 assert(history_plan(&p)&&history_read_plan(HA_PLAN,&p));
 assert(history_directory(HA_ROOT)&&history_directory(HA_DIR)&&history_move(&p,0));
 /* Interruption after a rename, plus a conflicting destination. */
 put(HA_DIR "/mobility.dat","other");assert(!history_archive_start());
 check(HA_DIR "/mobility.dat","other");check(STATE_DIR "/mobility.dat","old");
 assert(!s_unlink(HA_DIR "/mobility.dat"));assert(history_archive_start());
 check(HA_DIR "/history.dat","trace");check(HA_DIR "/mobility.dat","old");
 check(HA_DIR "/oldml.dat","long");check(HA_DIR "/oldni.dat","MNI1old");
 check(HA_DIR "/lasttrip.dat","receipt");check(STATE_DIR "/faves.dat","keep");
 check(STATE_DIR "/prefs.ini","prefs");check(STATE_DIR "/trip.dat","trip");
 check(STATE_DIR "/mobili~3.dat","unrelated");assert(!state_marker(STATE_DIR "/a6.bak"));
 put(HA_RESTORED,"full");put(STATE_DIR "/mobility.dat","merged");
 put(STATE_DIR "/history.dat","new");assert(history_archive_start());
 check(STATE_DIR "/history.dat","new");check(HA_DIR "/history.dat","trace");
 put(HA_DESKTOP,"pending");assert(!history_archive_start()&&!history_delete_archive());
 assert(!s_unlink(HA_DESKTOP));assert(history_archive_start());
 assert(history_has_archive()&&history_delete_archive()&&!history_has_archive());
 assert(history_archive_start());check(STATE_DIR "/history.dat","new");
 check(STATE_DIR "/mobility.dat","merged");
 assert(!s_unlink(HA_READY));assert(!history_archive_start());
 assert(!state_marker(HA_PLAN)&&!history_has_archive());
 check(STATE_DIR "/history.dat","new");check(STATE_DIR "/mobility.dat","merged");
 assert(!s_unlink(HA_RESTORED)&&!s_unlink(STATE_DIR "/mobility.dat"));
 assert(!s_unlink(STATE_DIR "/history.dat"));assert(history_archive_start());
 /* Direct live commits are independent of previous incomplete log spans. */
 FILE*f=fixture();route_data_generation=1;mob_clear();
 start(1000);mob_stop_recording();
 start(100000);traversal(172000);assert(mob_finish(190000));assert(!mob_finish(190001));
 assert(a6_runtime.model.nodes[0].count==1&&a6_slot.progress.groups[1]==1);
 assert(history_archive_start()&&!history_has_archive());
 assert(!s_rename(MOB_MODEL,MOB_TEMP)&&!s_rename(MOB_ML_FILE,MOB_ML_TEMP));
 mob_load();ml_load();assert(mob.n==1&&mob_ml.serial==1);
 assert(state_marker(MOB_MODEL)&&state_marker(MOB_ML_FILE));
 struct A6Journey j={0};j.nodes[3].count=3;j.nodes[4].count=1;
 struct A6Progress group={0};a6_count_groups(&group,&j);assert(group.groups[1]==1&&group.complete==1);
 mob_clear();fclose(f);puts("PASS: one-time archive, interrupted rename, conflict, desktop lock, privacy and fresh learning");
}
