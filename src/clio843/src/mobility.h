/* Navigation-independent GPS history and contextual destination learner.
 * Fixed-capacity, integer-only; no dependency on map files, routes or UI time.
 * The caller is responsible for calling mob_finish only on Barcelona power-off.
 */
#ifndef CLIO_MOBILITY_H
#define CLIO_MOBILITY_H
#include "learning_diag.h"
#include "intelligence_learning.h"
static void predictive_receipt_clear(void);
static void g8_runtime_reset(void);
static void traffic_learning_reset(void);
static void ts_reset_live(void);
static void dp_reset(void),dp_clear(void),dp_commit(void),dp_sample(int),dp_break(void);
#define MOB_JOURNEYS 512
#define MOB_TRACE 32
#define MOB_TRAFFIC 8192
#define MOB_STAGE 1024
#define MOB_RAW_LIMIT (64u*1024u*1024u)
#define MOB_UNKNOWN 0xffffffffu
#ifdef HOST_TEST
#define MOB_HISTORY CLIO_HOST_ROOT "history.dat"
#define MOB_PREV CLIO_HOST_ROOT "histprev.dat"
#define MOB_MODEL CLIO_HOST_ROOT "mobility.dat"
#define MOB_TEMP CLIO_HOST_ROOT "mobility.tmp"
#define MOB_FAVE_FILE_OLD CLIO_HOST_ROOT "mobility-places.dat"
#define MOB_FAVE_FILE CLIO_HOST_ROOT "mobfav.dat"
#define MOB_FAVE_TEMP CLIO_HOST_ROOT "mobfav.tmp"
#else
#define MOB_HISTORY "./clio843/history.dat"
#define MOB_PREV "./clio843/histprev.dat"
#define MOB_MODEL "./clio843/mobility.dat"
#define MOB_TEMP "./clio843/mobility.tmp"
#define MOB_FAVE_FILE_OLD "./clio843/mobility-places.dat"
#define MOB_FAVE_FILE "./clio843/mobfav.dat"
#define MOB_FAVE_TEMP "./clio843/mobfav.tmp"
#endif
struct MobPoint {s32 lat,lon;};
static u32 ml_chain_factor(struct MobPoint origin,struct MobPoint dest,u32 epoch);
static void ml_commit_road_variance(u32 key,unsigned bucket,u32 prev_mean,u32 obs_ds,int had_prev);
static void ml_commit_session(void);
static void ml_session_reset(void);
static void ml_clear(void);
struct MobJourney {
 struct MobPoint origin,dest;
 u32 depart,serial,distance,duration;
 u32 trace_n;
 struct MobPoint trace[MOB_TRACE];
};
static void mob_arrival_policy(struct MobPoint p,u32*out_need_ms,int*out_prompt);
static void ts_commit_mobility_receipt(const struct MobJourney*j);
static void ts_finalize_receipt(u32 now,int completed);
struct MobRoad {
 /* Direction-specific fingerprint of exact ordered geometry, independent of
  * pack-local state/arc numbers. Zero is not a valid fingerprint. */
 u32 key,stamp,mean_ds;
 u16 bucket,count;
};
struct MobModel {
 u32 magic,serial,n,head;
 struct MobJourney journey[MOB_JOURNEYS];
 struct MobRoad road[MOB_TRAFFIC];
};
struct MobRecord {
 u32 kind,epoch,elapsed;
 s32 lat,lon;
 u16 mph10,heading;
 u32 check;
};
enum {MOB_BEGIN=0x3142474du,MOB_SAMPLE=0x3153474du,MOB_END=0x3145474du};
static struct MobModel mob;
static struct MobJourney mob_live;
static struct MobRoad mob_stage[MOB_STAGE];
static unsigned mob_stage_n;
static struct MobRecord mob_raw[30];
static unsigned mob_raw_n,mob_raw_bytes;
static int mob_raw_fd=-1,mob_raw_ok,mob_recording,mob_origin_valid,mob_origin_confirmed,mob_started,mob_have_sample;
static u32 mob_begin_ms,mob_depart_ms,mob_motion_ms,mob_motion_epoch,mob_last_ms,mob_last_epoch;
static struct MobPoint mob_last,mob_motion_origin;
static unsigned mob_motion_n;
static int mob_arrived_committed;
#define MOB_STOP_SPEED_LOW 15u
#define MOB_STOP_SPEED_CREEP 32u
#define MOB_STOP_RADIUS_M 25u
#define MOB_STOP_BREAK_M 35u
#define MOB_STOP_CONFIRM_FAMILIAR_MS 180000u
#define MOB_STOP_CONFIRM_MS 300000u
#define MOB_STOP_CONFIRM_HIGHWAY_MS 480000u
#define MOB_STOP_PROMPT_MS 60000u
#define MOB_STOP_SNOOZE_MS 600000u
#define MOB_STOP_SHUTDOWN_TRIM_MS 45000u
#define MOB_STOP_GAP_RESET_MS 15000u
struct MobStopState {
 int active,creep_active;
 int policy_valid,want_prompt;
 u32 need_ms;
 int prompt_active,snooze_active;
 u32 prompt_at,snooze_until_ms;
 unsigned resume_n,low_samples;
 u32 low_since_ms,fresh_ms;
 u32 anchor_ms,anchor_epoch,anchor_dist,anchor_dur,anchor_trace_n;
 struct MobPoint anchor;
};
static struct MobStopState mob_stop;
static u32 mob_stop_prompt_serial;
static void mob_stop_clear(void){memzero(&mob_stop,sizeof(mob_stop));}
static int mob_stop_prompt_active(void){return mob_recording&&mob_started&&mob_stop.active&&mob_stop.prompt_active;}
static u32 mob_stop_prompt_remaining(u32 now){
 if(!mob_stop_prompt_active())return 0u;
 u32 elapsed=now-mob_stop.prompt_at;
 return elapsed>=MOB_STOP_PROMPT_MS?0u:MOB_STOP_PROMPT_MS-elapsed;
}
static void mob_stop_prompt_extend(u32 now,u32 min_remaining_ms){
 if(!mob_stop_prompt_active())return;
 if(min_remaining_ms>MOB_STOP_PROMPT_MS)min_remaining_ms=MOB_STOP_PROMPT_MS;
 u32 rem=mob_stop_prompt_remaining(now);
 if(rem&&rem<min_remaining_ms)mob_stop.prompt_at=now-(MOB_STOP_PROMPT_MS-min_remaining_ms);
}
static int mob_commit_locked(u32 end_ms,u32 end_epoch,int live_split);
static void mob_stop_arm_prompt(u32 now){
 mob_stop.prompt_active=1;mob_stop.prompt_at=now;mob_stop.snooze_active=0;
 if(!++mob_stop_prompt_serial)mob_stop_prompt_serial++;
 ld_inc(LD_stop_prompted);
}
static int mob_stop_commit_now(void){
 if(!mob_recording||!mob_started||!mob_stop.active)return 0;
 struct MobPoint parked=mob_stop.anchor;
 u32 end_ms=mob_stop.anchor_ms;
 u32 end_epoch=mob_stop.anchor_epoch!=MOB_UNKNOWN?mob_stop.anchor_epoch:(mob_live.depart!=MOB_UNKNOWN?sat_add32(mob_live.depart,mob_stop.anchor_dur):MOB_UNKNOWN);
 mob_live.dest=parked;mob_live.distance=mob_stop.anchor_dist;mob_live.duration=mob_stop.anchor_dur;mob_live.trace_n=mob_stop.anchor_trace_n;
 traffic_learning_reset();
 int committed=mob_commit_locked(end_ms,end_epoch,1);dp_reset();
 if(committed){ld_inc(LD_stop_confirmed);ts_commit_mobility_receipt(&mob_live);ts_finalize_receipt(end_ms,0);}
 mob_started=0;mob_stage_n=0;mob_motion_n=0;mob_stop_clear();
 memzero(&mob_live,sizeof(mob_live));mob_live.depart=MOB_UNKNOWN;mob_live.origin=parked;
 mob_origin_valid=1;mob_origin_confirmed=1;mob_arrived_committed=committed?1:0;
 return committed;
}
static int mob_stop_choose_finished(u32 now){
 (void)now;
 if(!mob_stop_prompt_active())return 0;
 (void)mob_stop_commit_now();
 return 1;
}
static int mob_stop_choose_temp_stop(u32 now){
 if(!mob_stop_prompt_active())return 0;
 mob_stop.prompt_active=0;
 mob_stop.snooze_active=1;mob_stop.snooze_until_ms=now+MOB_STOP_SNOOZE_MS;
 traffic_learning_reset();
 ld_inc(LD_stop_temp);
 return 1;
}
static int mob_stop_choose_traffic(u32 now){
 if(!mob_stop_prompt_active())return 0;
 mob_stop.prompt_active=0;
 mob_stop.snooze_active=1;mob_stop.snooze_until_ms=now+MOB_STOP_SNOOZE_MS;
 ld_inc(LD_stop_traffic);
 return 1;
}
static int mob_stop_prompt_service(u32 now){
 if(!mob_stop_prompt_active())return 0;
 if((u32)(now-mob_stop.prompt_at)>=MOB_STOP_PROMPT_MS){
  ld_inc(LD_stop_prompt_timeout);
  (void)mob_stop_commit_now();
  return 1;
 }
 return 0;
}
static u32 mob_current_epoch=MOB_UNKNOWN,mob_clock_ms,mob_rmc_generation,mob_seen_generation;
static struct MobPoint mob_rmc_point;
static int mob_rmc_fix,mob_rmc_speed,mob_rmc_heading;
static u32 mob_rmc_ms,mob_rmc_epoch;
static int mob_suggest_valid;
static struct MobPoint mob_suggest_point;
static u32 mob_suggest_score,mob_predict_ms,mob_suggest_serial;
#define MOB_DEST_RADIUS 100u
/* Session-only decisions. Keep the entire bounded history capacity: a declined
 * destination cannot reappear just because a later prediction replaced it. */
static struct MobPoint mob_declined[MOB_JOURNEYS];
static unsigned mob_declined_n;
static u32 mob_session_generation;
static int mob_declined_destination(struct MobPoint p);
static u32 geo_seg_m(s32,s32,s32,s32);
static int mob_point_ok(struct MobPoint p){return p.lat>=-9000000&&p.lat<=9000000&&p.lon>=-18000000&&p.lon<=18000000;}
static u32 mob_dist(struct MobPoint a,struct MobPoint b){
 /* Reject remote points before using the local distance approximation. */
 if(iabs32(a.lat-b.lat)>1000000||iabs32(lon_delta(a.lon-b.lon))>1000000)return 1000000u;
 return geo_seg_m(a.lat,a.lon,b.lat,b.lon);
}
static u32 mob_hash(u32 h,const void*p,unsigned n){
 const u8*b=(const u8*)p;while(n--)h=(h^*b++)*16777619u;return h;
}
static int mob_write_all(int fd,const void*p,unsigned n){
 const u8*b=(const u8*)p;while(n){long k=s_write(fd,b,n);if(k<=0||(unsigned long)k>n)return 0;b+=k;n-=(unsigned)k;}return 1;
}
static int mob_read_all(int fd,void*p,unsigned n){
 u8*b=(u8*)p;while(n){long k=s_read(fd,b,n);if(k<=0||(unsigned long)k>n)return 0;b+=k;n-=(unsigned)k;}return 1;
}
/* An arbitrary but consistent date is sufficient. Use an epoch starting at
 * 2000, not clock_gps_epoch(), whose timezone-table range is intentionally
 * narrower. The weekly index is an unlabelled category, never weekday/weekend. */
static u32 mob_epoch(int y,int m,int d,int h,int min,int sec){
 if(y<2000||y>2099||m<1||m>12||d<1||h<0||h>23||min<0||min>59||sec<0||sec>60)return MOB_UNKNOWN;
 static const u8 md[]={31,28,31,30,31,30,31,31,30,31,30,31};
 unsigned days=0;for(int yy=2000;yy<y;yy++)days+=365u+(yy%4==0);
 int lim=md[m-1]+(m==2&&y%4==0);if(d>lim)return MOB_UNKNOWN;
 for(int mm=1;mm<m;mm++)days+=md[mm-1]+(mm==2&&y%4==0);
 return (days+(unsigned)(d-1))*86400u+(u32)h*3600u+(u32)min*60u+(u32)(sec==60?59:sec);
}
/* Epoch 0 is 2000-01-01 (Saturday): 0=Sat, 1=Sun, 2..6=Mon..Fri. */
static unsigned mob_day(u32 t){return (t/86400u)%7u;}
static int mob_is_weekend(u32 t){return mob_day(t)<2u;}
static unsigned mob_bucket(u32 t){return mob_day(t)*12u+(t%86400u)/7200u;}
static unsigned mob_hour_diff(u32 a,u32 b){
 unsigned x=(a%86400u)/60u,y=(b%86400u)/60u,d=x>y?x-y:y-x;return d>720u?1440u-d:d;
}
static void mob_model_reset(void){memzero(&mob,sizeof(mob));mob.magic=0x31424f4du;}
static void mob_read_model(const char*path){
 mob_model_reset();long fd=s_open(path,O_RDONLY_,0);if(fd<0)return;
 u32 check=0;int ok=mob_read_all((int)fd,&mob,sizeof(mob))&&mob_read_all((int)fd,&check,4);
 u8 extra;ok=ok&&s_read((int)fd,&extra,1)==0;s_close((int)fd);
 if(!ok||mob.magic!=0x31424f4du||mob.n>MOB_JOURNEYS||mob.head>=MOB_JOURNEYS||(mob.n<MOB_JOURNEYS&&mob.head!=mob.n)||check!=mob_hash(2166136261u,&mob,sizeof(mob))){mob_model_reset();return;}
 for(unsigned i=0;i<mob.n;i++){
  struct MobJourney*j=&mob.journey[i];
  if(!mob_point_ok(j->origin)||!mob_point_ok(j->dest)||j->trace_n>MOB_TRACE||!j->serial||j->serial>mob.serial){mob_model_reset();return;}
  for(unsigned k=0;k<j->trace_n;k++)if(!mob_point_ok(j->trace[k])){mob_model_reset();return;}
 }
 for(unsigned i=0;i<MOB_TRAFFIC;i++){struct MobRoad*r=&mob.road[i];if(r->key&&(!r->count||r->bucket>=84||!r->mean_ds||r->mean_ds>36000u||r->stamp>mob.serial)){mob_model_reset();return;}}
}
/* A power cut can leave a complete, synced temporary model just before
 * rename. Verify the entire candidate and compare serials before adoption. */
static void mob_load(void){
 mob_read_model(MOB_MODEL);
 if(!state_marker(MOB_TEMP))return;
 u32 serial=mob.serial;
 mob_read_model(MOB_TEMP);
 if(mob.serial>serial){
  if(s_rename(MOB_TEMP,MOB_MODEL)==0)s_sync();
 }else mob_read_model(MOB_MODEL);
}
static int mob_save(void){
 u32 check=mob_hash(2166136261u,&mob,sizeof(mob));
 long fd=s_open(MOB_TEMP,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);
 if(fd<0)return 0;
 int ok=mob_write_all((int)fd,&mob,sizeof(mob))&&mob_write_all((int)fd,&check,4)&&state_fsync((int)fd)==0;
 if(s_close((int)fd))ok=0;
 if(!ok){s_unlink(MOB_TEMP);return 0;}
 if(s_rename(MOB_TEMP,MOB_MODEL)<0)return 0;
 s_sync();return 1;
}
/* Separate checksummed prompt dispositions: no change to the learned model
 * format. Mark only when a stationary startup review is actually opened. */
struct MobFavePrompts {u32 magic,count;struct MobPoint point[MOB_JOURNEYS];};
static struct MobFavePrompts mob_fave_prompts;
static void mob_fave_reset(void){memzero(&mob_fave_prompts,sizeof(mob_fave_prompts));mob_fave_prompts.magic=0x3150464du;}
static void mob_fave_load(void){
 mob_fave_reset();long fd=s_open(MOB_FAVE_FILE,O_RDONLY_,0);if(fd<0)return;
 u32 check=0;u8 extra;int ok=mob_read_all((int)fd,&mob_fave_prompts,sizeof(mob_fave_prompts))&&mob_read_all((int)fd,&check,4)&&s_read((int)fd,&extra,1)==0;s_close((int)fd);
 if(!ok||mob_fave_prompts.magic!=0x3150464du||mob_fave_prompts.count>MOB_JOURNEYS||check!=mob_hash(2166136261u,&mob_fave_prompts,sizeof(mob_fave_prompts))){mob_fave_reset();return;}
 for(unsigned i=0;i<mob_fave_prompts.count;i++)if(!mob_point_ok(mob_fave_prompts.point[i])){mob_fave_reset();return;}
}
static int mob_fave_prompted(struct MobPoint p){
 for(unsigned i=0;i<mob_fave_prompts.count;i++)if(mob_dist(p,mob_fave_prompts.point[i])<=MOB_DEST_RADIUS)return 1;
 return 0;
}
static int mob_fave_mark(struct MobPoint p){
 if(mob_fave_prompted(p)||mob_fave_prompts.count>=MOB_JOURNEYS)return 0;
 if(mob_fave_prompts.magic!=0x3150464du)mob_fave_reset();
 unsigned n=mob_fave_prompts.count;mob_fave_prompts.point[n]=p;mob_fave_prompts.count=n+1;
 u32 check=mob_hash(2166136261u,&mob_fave_prompts,sizeof(mob_fave_prompts));long fd=s_open(MOB_FAVE_TEMP,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);int ok=0;
 if(fd>=0){ok=mob_write_all((int)fd,&mob_fave_prompts,sizeof(mob_fave_prompts))&&mob_write_all((int)fd,&check,4);s_close((int)fd);if(ok){s_sync();ok=s_rename(MOB_FAVE_TEMP,MOB_FAVE_FILE)>=0;}}
 if(!ok){mob_fave_prompts.count=n;memzero(&mob_fave_prompts.point[n],sizeof(p));s_unlink(MOB_FAVE_TEMP);}return ok;
}
/* Only the most recent completed shutdown destination is eligible. Count
 * independent sessions with known arrival dates, never raw GPS samples. */
static int mob_frequent_destination(u32 epoch,struct MobPoint here,struct MobPoint*out){
 if(epoch==MOB_UNKNOWN||mob.n<5||mob_fave_prompts.count>=MOB_JOURNEYS)return 0;
 const struct MobJourney*last=&mob.journey[(mob.head+MOB_JOURNEYS-1u)%MOB_JOURNEYS];
 if(last->depart==MOB_UNKNOWN||last->depart>epoch||last->duration>epoch-last->depart||epoch-last->depart-last->duration>90u*86400u||mob_dist(last->dest,here)>MOB_DEST_RADIUS||mob_fave_prompted(last->dest))return 0;
 unsigned visits=0,nd=0;u32 days[3];
 for(unsigned i=0;i<mob.n;i++){
  const struct MobJourney*j=&mob.journey[i];
  if(j->depart==MOB_UNKNOWN||j->depart>epoch||j->duration>epoch-j->depart||epoch-j->depart-j->duration>90u*86400u||mob_dist(j->dest,last->dest)>MOB_DEST_RADIUS)continue;
  visits++;u32 day=(j->depart+j->duration)/86400u;int seen=0;for(unsigned k=0;k<nd;k++)if(days[k]==day)seen=1;
  if(!seen&&nd<3)days[nd++]=day;
 }
 if(visits<5||nd<3)return 0;*out=last->dest;return 1;
}
static void mob_raw_close(void){if(mob_raw_fd>=0)s_close(mob_raw_fd);mob_raw_fd=-1;mob_raw_n=0;mob_raw_ok=0;}
static int mob_raw_flush(void){
 if(!mob_raw_n)return mob_raw_ok;
 unsigned bytes=mob_raw_n*(unsigned)sizeof(struct MobRecord);
 if(mob_raw_fd<0||mob_raw_bytes+bytes>MOB_RAW_LIMIT||!mob_write_all(mob_raw_fd,mob_raw,bytes)){mob_raw_close();return 0;}
 mob_raw_bytes+=bytes;mob_raw_n=0;return 1;
}
static void mob_raw_record(u32 kind,u32 epoch,u32 now,struct MobPoint p,int speed,int heading){
 if(!mob_raw_ok)return;
 struct MobRecord*r=&mob_raw[mob_raw_n++];r->kind=kind;r->epoch=epoch;r->elapsed=now-mob_begin_ms;r->lat=p.lat;r->lon=p.lon;r->mph10=(u16)speed;r->heading=(u16)heading;r->check=mob_hash(2166136261u,r,sizeof(*r)-4);
 if(mob_raw_n==30)mob_raw_flush();
}
#ifdef HOST_TEST
#define MOB_OLD_PREV CLIO_HOST_ROOT "history.prev.dat"
#else
#define MOB_OLD_PREV "./clio843/history.prev.dat"
#endif
static void mob_raw_open(void){
 mob_raw_close();long fd=s_open(MOB_HISTORY,O_RDWR_|O_CREAT_,0666);if(fd<0)return;
 long n=s_lseek((int)fd,0,SEEK_END_);
 /* Rotate only at a session boundary. An interrupted partial tail cannot
  * shift record boundaries: overwrite it at the last complete position. */
 if(n<0){s_close((int)fd);return;}
 if((unsigned long)n>=MOB_RAW_LIMIT/2u){
  s_close((int)fd);if(s_rename(MOB_HISTORY,MOB_PREV)<0)return;
  fd=s_open(MOB_HISTORY,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd<0)return;n=0;
 }
 n-=n%(long)sizeof(struct MobRecord);
 if(s_lseek((int)fd,n,SEEK_SET_)<0){s_close((int)fd);return;}
 mob_raw_fd=(int)fd;mob_raw_bytes=(unsigned)n;mob_raw_ok=1;
}
#include "nav_learning.h"
static void mob_session_begin(u32 now,int have,s32 lat,s32 lon){
 if(history_locked)return;
 dp_reset();
 if(a6_store_fault){a6_runtime_clear();a6_store_fault=0;}
 g8_runtime_reset();a6_runtime_abort();ld_reset();ni_learning_session();
 mob_raw_close();memzero(&mob_live,sizeof(mob_live));mob_live.depart=MOB_UNKNOWN;
 mob_stage_n=0;mob_begin_ms=now;mob_depart_ms=mob_motion_ms=mob_last_ms=0;
 mob_motion_epoch=mob_last_epoch=MOB_UNKNOWN;mob_motion_n=0;mob_arrived_committed=0;mob_stop_clear();
 mob_started=mob_have_sample=mob_suggest_valid=0;mob_origin_valid=have&&mob_point_ok((struct MobPoint){lat,lon});mob_origin_confirmed=0;mob_declined_n=0;mob_session_generation++;
 mob_live.origin=(struct MobPoint){lat,lon};mob_recording=1;mob_predict_ms=0;
 mob_seen_generation=mob_rmc_generation;
 mob_raw_open();
 mob_raw_record(MOB_BEGIN,MOB_UNKNOWN,now,mob_live.origin,0,0);
 ml_session_reset();
}
static void mob_stop_recording(void){dp_reset();if(!history_locked&&!pref.learn_history)dp_clear();g8_runtime_reset();a6_runtime_abort();if(!history_locked&&!pref.learn_history){predictive_receipt_clear();a6_runtime_revoke();}else if(!ni_history_enabled())a6_runtime_clear();ld_reset();mob_raw_close();mob_recording=mob_started=mob_origin_valid=mob_suggest_valid=0;mob_stage_n=0;mob_arrived_committed=0;mob_stop_clear();}
static void mob_clear(void){if(history_locked)return;dp_clear();s_unlink(STATE_DIR "/histimp.dat");(void)forecast_habitual_revoke();predictive_receipt_clear();a6_runtime_revoke();ni_learning_clear();mob_stop_recording();mob_declined_n=0;mob_model_reset();s_unlink(MOB_HISTORY);s_unlink(MOB_PREV);s_unlink(MOB_OLD_PREV);s_unlink(MOB_MODEL);s_unlink(MOB_TEMP);mob_fave_reset();s_unlink(MOB_FAVE_FILE);s_unlink(MOB_FAVE_FILE_OLD);s_unlink(MOB_FAVE_TEMP);ml_clear();}
/* Called exactly once per RMC sentence, even if its position is invalid.
 * A valid RMC time may arrive before satellite position lock. */
static void mob_rmc(u32 now,u32 epoch,int fix,s32 lat,s32 lon,int speed,int heading){
 mob_rmc_generation++;mob_rmc_ms=now;mob_rmc_epoch=epoch;
 if(epoch!=MOB_UNKNOWN){mob_current_epoch=epoch;mob_clock_ms=now;}
 mob_rmc_point=(struct MobPoint){lat,lon};mob_rmc_fix=fix&&mob_point_ok(mob_rmc_point);
 mob_rmc_speed=speed>=0&&speed<2000?speed:0;mob_rmc_heading=heading>=0&&heading<360?heading:0;
}
static u32 mob_time(u32 now){
 if(mob_current_epoch==MOB_UNKNOWN||now-mob_clock_ms>120000u)return MOB_UNKNOWN;
 return mob_current_epoch+(now-mob_clock_ms)/1000u;
}
static void mob_trace_add(struct MobPoint p){
 unsigned n=mob_live.trace_n;if(n>=MOB_TRACE)return;
 if(!n||mob_dist(mob_live.trace[n-1],p)>=75u)mob_live.trace[mob_live.trace_n++]=p;
}
/* Returns 1 only for a new, fresh 1 Hz sample, suitable for traffic matching. */
static int mob_sample(u32 now){
 if(!mob_recording)return 0;
 if(!mob_started)mob_live.depart=mob_time(now);
 if(mob_seen_generation==mob_rmc_generation)return 0;
 mob_seen_generation=mob_rmc_generation;
 if(!mob_rmc_fix||now-mob_rmc_ms>2500u){ld_inc(LD_invalid_fix);dp_break();mob_motion_n=0;return 0;}
 if(mob_have_sample&&mob_rmc_ms-mob_last_ms<850u){ld_inc(LD_sample_too_soon);return 0;}
 struct MobPoint p=mob_rmc_point;
 /* The stored last fix is only provisional. On the first trustworthy
  * position replace it if the vehicle was moved while the unit was off. */
 if(!mob_origin_valid||(!mob_origin_confirmed&&mob_dist(mob_live.origin,p)>100u)){
  mob_live.origin=p;mob_origin_valid=1;mob_suggest_valid=0;mob_predict_ms=0;
 }
 if(!mob_origin_confirmed){mob_origin_confirmed=1;mob_predict_ms=0;}
 u32 gap=mob_have_sample?mob_rmc_ms-mob_last_ms:0,dist=mob_have_sample?mob_dist(mob_last,p):0;
 /* Missing fixes may not contribute to travelled distance or road time. */
 int continuous=mob_have_sample&&gap<=3000u&&dist<=200u;
 dp_sample(continuous);
 if(!mob_started){
  if(mob_rmc_speed>=32){
   if(!mob_motion_n||!continuous){mob_motion_ms=mob_rmc_ms;mob_motion_epoch=mob_rmc_epoch;mob_motion_origin=mob_have_sample?mob_last:p;mob_motion_n=1;}
   else if(mob_motion_n<100)mob_motion_n++;
  }else mob_motion_n=0;
  if(mob_motion_n>=5&&mob_rmc_ms-mob_motion_ms>=5000u&&mob_dist(mob_live.origin,p)>=50u){
   if(mob_arrived_committed){
    /* Departure after a completed stay under continuous power: open a fresh
     * logical journey without re-committing the earlier stay. */
    struct MobPoint dep_origin=mob_live.origin;
    mob_session_generation++;
    mob_stage_n=0;mob_declined_n=0;mob_suggest_valid=0;mob_predict_ms=0;
    mob_arrived_committed=0;mob_stop_clear();
    mob_begin_ms=mob_motion_ms;
    ml_session_reset();traffic_learning_reset();ni_learning_session();
    g8_runtime_reset();a6_runtime_abort();ts_reset_live();
    mob_live.origin=dep_origin;
    mob_raw_record(MOB_BEGIN,mob_motion_epoch,mob_motion_ms,dep_origin,0,0);
   }
   mob_started=1;mob_depart_ms=mob_motion_ms;mob_live.depart=mob_motion_epoch;
   if(mob_live.depart==MOB_UNKNOWN&&mob_rmc_epoch!=MOB_UNKNOWN&&mob_rmc_epoch>=(mob_rmc_ms-mob_depart_ms)/1000u)mob_live.depart=mob_rmc_epoch-(mob_rmc_ms-mob_depart_ms)/1000u;
   mob_live.distance=mob_dist(mob_live.origin,p);mob_trace_add(mob_live.origin);mob_trace_add(mob_motion_origin);
  }
 }else{
  if(continuous&&mob_rmc_speed>=10)mob_live.distance=sat_add32(mob_live.distance,dist);
 }
 if(mob_started){
  if(mob_live.depart==MOB_UNKNOWN&&mob_rmc_epoch!=MOB_UNKNOWN&&mob_rmc_epoch>=(mob_rmc_ms-mob_depart_ms)/1000u)mob_live.depart=mob_rmc_epoch-(mob_rmc_ms-mob_depart_ms)/1000u;
  mob_trace_add(p);mob_live.dest=p;mob_live.duration=(mob_rmc_ms-mob_depart_ms)/1000u;
 }
 mob_last=p;mob_last_ms=mob_rmc_ms;mob_last_epoch=mob_rmc_epoch;mob_have_sample=1;
 ld_inc(LD_recorder_samples);if(!mob_started)ld_inc(LD_predeparture);
 if(!mob_arrived_committed)mob_raw_record(MOB_SAMPLE,mob_rmc_epoch,mob_rmc_ms,p,mob_rmc_speed,mob_rmc_heading);
 if(mob_started){
  if(gap>MOB_STOP_GAP_RESET_MS){
   if(mob_stop.active){mob_stop_clear();ld_inc(LD_stop_ambiguous);}
  }else if(!mob_stop.active){
   if(mob_rmc_speed<MOB_STOP_SPEED_LOW){
    mob_stop_clear();
    mob_stop.active=1;mob_stop.low_samples=1;
    mob_stop.low_since_ms=mob_rmc_ms;
    mob_stop.anchor=p;mob_stop.anchor_ms=mob_rmc_ms;mob_stop.anchor_epoch=mob_rmc_epoch;
    mob_stop.anchor_dist=mob_live.distance;mob_stop.anchor_dur=mob_live.duration;mob_stop.anchor_trace_n=mob_live.trace_n;
   }
  }else{
   u32 drift=mob_dist(mob_stop.anchor,p);
   if(mob_rmc_speed>=MOB_STOP_SPEED_CREEP)mob_stop.resume_n++;else mob_stop.resume_n=0;
   if(drift>MOB_STOP_BREAK_M||(mob_stop.resume_n>=3u&&drift>=15u)||mob_stop.resume_n>=5u){
    mob_stop_clear();ld_inc(LD_stop_cancelled);
   }else if(mob_rmc_speed>=MOB_STOP_SPEED_LOW){
    /* Slow parking manoeuvre inside radius before settling: move arrival anchor forward. */
    if(!mob_stop.prompt_active&&!mob_stop.snooze_active&&mob_stop.fresh_ms<60000u){
     mob_stop.creep_active=1;mob_stop.policy_valid=0;mob_stop.low_samples=1;mob_stop.low_since_ms=mob_rmc_ms;mob_stop.fresh_ms=0;
     mob_stop.anchor=p;mob_stop.anchor_ms=mob_rmc_ms;mob_stop.anchor_epoch=mob_rmc_epoch;
     mob_stop.anchor_dist=mob_live.distance;mob_stop.anchor_dur=mob_live.duration;mob_stop.anchor_trace_n=mob_live.trace_n;
    }
   }else if(drift<=MOB_STOP_RADIUS_M){
    if(gap<=5000u)mob_stop.fresh_ms=sat_add32(mob_stop.fresh_ms,gap);
    mob_stop.low_samples++;
    if(mob_stop.prompt_active){
     if(mob_stop_prompt_service(now))return 0;
    }else if(mob_stop.snooze_active){
     if((s32)(now-mob_stop.snooze_until_ms)>=0)mob_stop_arm_prompt(now);
    }else{
     if(!mob_stop.policy_valid){
      mob_arrival_policy(mob_stop.anchor,&mob_stop.need_ms,&mob_stop.want_prompt);
      mob_stop.policy_valid=1;
     }
     if(mob_stop.fresh_ms>=mob_stop.need_ms&&mob_stop.low_samples>=mob_stop.need_ms/1500u){
      if(mob_stop.want_prompt){
       mob_stop_arm_prompt(now);
      }else{
       (void)mob_stop_commit_now();
       return 0;
      }
     }
    }
   }
  }
 }
 return 1;
}
/* Sparse bounded hash table. A single session contributes at most one
 * independent observation per directed road/time bucket (repeated passes
 * in that session are averaged before commit). */
static unsigned mob_road_slot(u32 key,unsigned bucket){return (key^(bucket*2654435761u))&(MOB_TRAFFIC-1u);}
static struct MobRoad*mob_road_find(u32 key,unsigned bucket,int create){
 unsigned at=mob_road_slot(key,bucket);struct MobRoad*old=0;
 for(unsigned n=0;n<32;n++){struct MobRoad*r=&mob.road[(at+n)&(MOB_TRAFFIC-1u)];
  if(r->key==key&&r->bucket==bucket)return r;
  if(!r->key){if(!create)return 0;old=r;break;}
  if(!old||r->stamp<old->stamp)old=r;
 }
 if(!create||!old)return 0;
 if(old->key)ld_inc(LD_road_evicted);
 memzero(old,sizeof(*old));old->key=key;old->bucket=(u16)bucket;return old;
}
static void mob_stage_road(u32 key,u32 epoch,u32 ds){
 if(!mob_recording||!mob_started||!key||epoch==MOB_UNKNOWN||ds<10||ds>36000u){ld_inc(LD_road_stage_rejected);return;}
 unsigned b=mob_bucket(epoch);for(unsigned i=0;i<mob_stage_n;i++){struct MobRoad*r=&mob_stage[i];if(r->key==key&&r->bucket==b){if(r->count<100){r->mean_ds=(r->mean_ds*r->count+ds)/(r->count+1u);r->count++;ld_inc(LD_road_stage);}else ld_inc(LD_road_stage_full);return;}}
 if(mob_stage_n>=MOB_STAGE){ld_inc(LD_road_stage_full);return;}
 ld_inc(LD_road_stage);mob_stage[mob_stage_n++]=(struct MobRoad){key,0,ds,(u16)b,1};
}
static void mob_road_commit(void){
 for(unsigned i=0;i<mob_stage_n;i++){struct MobRoad*s=&mob_stage[i],*r=mob_road_find(s->key,s->bucket,1);if(!r){ld_inc(LD_road_commit_failed);continue;}
  ld_inc(LD_road_commit);
  int had=r->count>0;u32 prev=r->mean_ds;
  unsigned n=r->count;if(n>20)n=20;
  /* Bounded exponential-like recency; an obsolete observation cannot own
   * the profile forever. */
  if(r->stamp&&mob.serial-r->stamp>128u)n=n>4?4:n;
  r->mean_ds=(r->mean_ds*n+s->mean_ds)/(n+1u);r->count=(u16)(n+1u);r->stamp=mob.serial;
  ml_commit_road_variance(s->key,s->bucket,prev,s->mean_ds,had);
 }
}
/* Pooled same-hour fallback with no hardcoded weekday/weekend assumption.
 * Exact-day statistics take precedence when enough independent journeys exist. */
static u32 mob_road_cost(u32 key,u32 epoch,u32 base,int*known){
 if(known)*known=0;
 if(!key||epoch==MOB_UNKNOWN||!base||base>36000u)return base;
 unsigned b=mob_bucket(epoch),n=0;u32 mean=0;
 struct MobRoad*r=mob_road_find(key,b,0);
 if(r&&r->count>=5&&mob.serial-r->stamp<=512u){n=r->count;mean=r->mean_ds;}
 else{
  for(unsigned day=0;day<7;day++){r=mob_road_find(key,day*12u+b%12u,0);if(r&&mob.serial-r->stamp<=512u){mean+=r->mean_ds*r->count;n+=r->count;}}
  if(n<5)return base;
  mean/=n;
 }
 if(n>20)n=20;
 if(mean>base*5u)mean=base*5u;
 /* Do not use learned speeds to encourage illegal speeds: only add delay
  * relative to the legal static routing estimate. */
 if(mean<base)mean=base;
 if(known)*known=1;
 return (base*5u+mean*n)/(5u+n);
}
static int mob_commit_locked(u32 end_ms,u32 end_epoch,int live_split){
 int ok=mob_started&&mob_have_sample&&mob_live.distance>=150u&&mob_live.duration>=60u;
 if(!ok)ld_inc(LD_session_ineligible);
 if(ok){
  mob_raw_record(MOB_END,end_epoch,end_ms,mob_live.dest,0,0);
  if(!mob_raw_flush()||state_fsync(mob_raw_fd)!=0){ld_inc(LD_raw_flush_failed);ok=0;}
 }
 if(ok){
  mob.serial++;mob_live.serial=mob.serial;mob.journey[mob.head]=mob_live;
  mob.head=(mob.head+1u)%MOB_JOURNEYS;if(mob.n<MOB_JOURNEYS)mob.n++;
  mob_road_commit();ok=mob_save();
  if(ok){ld_inc(LD_mob_saved);dp_commit();ml_commit_session();ni_learning_finish();}
  else ld_inc(LD_mob_save_failed);
 }
 g8_runtime_reset();a6_runtime_finish(ok,route_data_generation,atlas_route_region,mob_session_generation);
 if(!live_split)ld_emit();
 return ok;
}
static int mob_finish(u32 now){
 if(!mob_recording)return 0;
 if(!mob_started){
  if(a6_runtime.active)a6_runtime_finish(0,route_data_generation,atlas_route_region,mob_session_generation);
  ld_emit();mob_stop_recording();return 0;
 }
 u32 end_ms=mob_last_ms,end_epoch=mob_last_epoch;
 if(mob_stop.active&&(mob_stop.prompt_active||mob_stop.fresh_ms>=MOB_STOP_SHUTDOWN_TRIM_MS)){
  mob_live.dest=mob_stop.anchor;mob_live.distance=mob_stop.anchor_dist;
  mob_live.duration=mob_stop.anchor_dur;mob_live.trace_n=mob_stop.anchor_trace_n;
  end_ms=mob_stop.anchor_ms;
  end_epoch=mob_stop.anchor_epoch!=MOB_UNKNOWN?mob_stop.anchor_epoch:(mob_live.depart!=MOB_UNKNOWN?sat_add32(mob_live.depart,mob_live.duration):MOB_UNKNOWN);
  ld_inc(LD_stop_trimmed);
 }
 int ok=mob_have_sample&&now-mob_last_ms<=120000u;
 if(!ok){
  ld_inc(LD_session_ineligible);
  g8_runtime_reset();a6_runtime_finish(0,route_data_generation,atlas_route_region,mob_session_generation);
  ld_emit();mob_stop_recording();return 0;
 }
 ok=mob_commit_locked(end_ms,end_epoch,0);
 mob_stop_recording();return ok;
}
/* Destination prediction is deliberately independent of route calculation:
 * no private record is trained by accepting or rejecting an invitation.
 * Scores are heuristic evidence, not calibrated probabilities. */
#include "nav_confidence.h"
struct MobCandidate {struct MobPoint p;u32 weight,visits;unsigned long long weight_sq;};
/* Shadow evidence only; legacy suggestion decisions remain unchanged. */
static struct NiEvidence ni_mob_evidence;
static u16 ni_mob_assignment[MOB_JOURNEYS];
static u32 ni_mob_days[MOB_JOURNEYS];
static struct MobCandidate mob_candidates[MOB_JOURNEYS];
static int mob_declined_destination(struct MobPoint p){
 for(unsigned i=0;i<mob_declined_n;i++)if(mob_dist(mob_declined[i],p)<=MOB_DEST_RADIUS)return 1;
 return 0;
}
static void mob_reject_destination(struct MobPoint p){
 if(!mob_declined_destination(p)&&mob_declined_n<MOB_JOURNEYS)mob_declined[mob_declined_n++]=p;
}
static void mob_reject_suggestion(void){
 if(mob_suggest_valid)mob_reject_destination(mob_suggest_point);
 mob_suggest_valid=0;mob_suggest_score=0;mob_predict_ms=0;
}
/* Match the ordered early trajectory against the stored early trajectory.
 * A point must progress monotonically through the historical samples, with
 * a tolerance for GPS jitter and differing sample spacing. Once beyond the
 * recorded prefix, do not pretend to know the remainder of the old route. */
static u32 mob_trace_weight(const struct MobJourney*j){
 unsigned n=mob_live.trace_n;if(n<2)return 100;if(j->trace_n<2)return 65;
 unsigned cursor=0,matched=0,shown=0,miss=0;
 /* A bounded, forward-only segment match is less sensitive to the exact
  * sample positions than nearest-point matching. Never match a nearby road
  * later in a loop by skipping across the whole historical prefix. */
 for(unsigned i=1;i<n;i++){
  struct MobPoint p=mob_live.trace[i];int cq=coslat_q15(p.lat);
  u32 tolerance=i<4?18225u:10000u,best=tolerance;unsigned at=cursor;
  unsigned end=cursor+7u;if(end>=j->trace_n-1u)end=j->trace_n-2u;
  for(unsigned k=cursor;k<=end;k++){
   struct MobPoint a=j->trace[k],b=j->trace[k+1];
   if(iabs32(a.lat-p.lat)>1000||iabs32(lon_delta(a.lon-p.lon))>2000)continue;
   u32 d=seg_dist2(lon_scale(a.lon-p.lon,cq),a.lat-p.lat,lon_scale(b.lon-p.lon,cq),b.lat-p.lat);
   if(d<best){best=d;at=k;}
  }
  if(best<tolerance){matched++;shown++;cursor=at;miss=0;}
  else{
   /* Only a genuinely matched terminal sample permits us to stop judging
    * the unknown remainder of a historical route. */
   if(cursor+2u==j->trace_n&&i>1&&mob_dist(mob_live.trace[i-1],j->trace[j->trace_n-1u])<=100u)break;
   shown++;miss++;
   if(miss>=2&&matched*2u<shown)return 0;
  }
 }
 if(!shown)return 100;
 if(miss>=2||matched*2u<shown)return 0;
 return 15u+85u*matched/shown;
}
/* A confirmed live position cannot be trusted indefinitely through a loss
 * of GPS. Startup may use the saved position, but only with a fresh clock. */
static int mob_prediction_context_valid(u32 now){
 if(!mob_origin_valid)return 0;
 if(mob_origin_confirmed)return mob_have_sample&&now-mob_last_ms<=15000u;
 return mob_time(now)!=MOB_UNKNOWN;
}
static u32 mob_journey_weight(const struct MobJourney*j,u32 epoch,unsigned day_support){
 u32 d=mob_dist(mob_live.origin,j->origin);
 if(d>300u||mob_dist(mob_live.origin,j->dest)<100u)return 0;
 /* Don't propose an arrival we have already reached, or a completed-length
  * trip which has taken us substantially farther away from its endpoint. */
 if(mob_started){
  u32 remaining=mob_dist(mob_last,j->dest);
  if(remaining<100u)return 0;
  if(j->distance&&remaining>300u){
   u32 baseline=mob_dist(j->origin,j->dest);if(baseline<j->distance)baseline=j->distance;
   u32 lower_bound=sat_add32(mob_live.distance,remaining);
   if(lower_bound>sat_add32(baseline,baseline/2u+500u))return 0;
  }
 }
 u32 w=(301u-d)*10u;
 if(epoch!=MOB_UNKNOWN&&j->depart!=MOB_UNKNOWN){
  unsigned delta=mob_hour_diff(epoch,j->depart);if(delta>240u)return 0;
  /* Narrow peak at the habitual departure time; a soft tail tolerates
   * irregular schedules. Pool all day indices, favour matching days. */
  unsigned t=241u-delta;w=w*t/241u;w=w*t/241u;
  /* Exact-day routines lead when well observed; otherwise pool strongly within
   * the same weekday/weekend regime (Mon-Fri vs Sat-Sun) while damping cross
   * weekday<->weekend leakage so weekday commutes don't drown out weekends. */
  if(mob_day(epoch)!=mob_day(j->depart)){
   int same_group=mob_is_weekend(epoch)==mob_is_weekend(j->depart);
   unsigned pct=same_group?(day_support>=3u?35u:75u):(day_support>=3u?20u:25u);
   w=w*pct/100u;
  }
  if(epoch>=j->depart){u32 days=(epoch-j->depart)/86400u;if(days>730u)days=730u;w=w*180u/(180u+days);}
 }else if(epoch!=MOB_UNKNOWN)w/=3u;
 unsigned age=mob.serial-j->serial;w=w*128u/(128u+(age>1024u?1024u:age));
 if(mob_started)w=w*mob_trace_weight(j)/100u;
 w=w*ml_chain_factor(mob_live.origin,j->dest,epoch)/100u;
 return w;
}
static int mob_predict(u32 now){
 int previous=mob_suggest_valid;struct MobPoint previous_point=mob_suggest_point;
 mob_suggest_valid=0;mob_suggest_score=0;
 memzero(&ni_mob_evidence,sizeof(ni_mob_evidence));
 memzero(ni_mob_assignment,sizeof(ni_mob_assignment));
 if(!mob_prediction_context_valid(now)||mob.n<3)return 0;
 u32 epoch=mob_started?mob_live.depart:mob_time(now);
 /* Before the first live fix a fresh RMC date/time is necessary to use
  * the saved position. A stale or missing clock alone must not guess. */
 unsigned nc=0,day_support=0;u32 total=0;
 if(epoch!=MOB_UNKNOWN)for(unsigned i=0;i<mob.n;i++){
  const struct MobJourney*j=&mob.journey[i];
  if(j->depart!=MOB_UNKNOWN&&mob_day(epoch)==mob_day(j->depart)&&mob_hour_diff(epoch,j->depart)<=120u&&mob_dist(mob_live.origin,j->origin)<=300u)day_support++;
 }
 /* Process newest first, independent of the ring's physical wrap. A
  * cluster representative is a real, recently visited endpoint. */
 for(unsigned k=0;k<mob.n;k++){
  unsigned i=(mob.head+MOB_JOURNEYS-1u-k)%MOB_JOURNEYS;
  const struct MobJourney*j=&mob.journey[i];u32 w=mob_journey_weight(j,epoch,day_support);if(!w)continue;
  unsigned at=nc;u32 best=MOB_DEST_RADIUS+1u;
  for(unsigned c=0;c<nc;c++){u32 d=mob_dist(mob_candidates[c].p,j->dest);if(d<best){at=c;best=d;}}
  if(at==nc)mob_candidates[nc++]=(struct MobCandidate){j->dest,0,0,0};
  struct MobCandidate*c=&mob_candidates[at];c->weight+=w;c->weight_sq+=(unsigned long long)w*w;
  if(w>=200u){c->visits++;ni_mob_assignment[k]=(u16)(at+1u);}total+=w;
 }
 if(!nc||!total)return 0;
 unsigned best=0;for(unsigned i=1;i<nc;i++)if(mob_candidates[i].weight>mob_candidates[best].weight)best=i;
 unsigned minimum=epoch==MOB_UNKNOWN?5u:3u,enter=epoch==MOB_UNKNOWN?80u:70u;
 /* Require stronger evidence before admitting a new candidate than retaining
  * an existing one. A new winner must cross the higher threshold; a
  * trajectory mismatch can withdraw the old offer immediately.
  * Rejection is applied AFTER ranking, never artificially inflating another
  * destination's confidence by removing the rejected destination's votes. */
 struct MobCandidate*c=&mob_candidates[best];u32 score=c->weight*100u/total;
 ni_mob_evidence.weight=c->weight;ni_mob_evidence.total_weight=total;
 ni_mob_evidence.weight_sq=c->weight_sq;ni_mob_evidence.visits=c->visits;
 for(unsigned i=0;i<nc;i++)if(i!=best&&mob_candidates[i].weight>ni_mob_evidence.runner_up)ni_mob_evidence.runner_up=mob_candidates[i].weight;
 for(unsigned k=0;k<mob.n;k++){
  if(ni_mob_assignment[k]!=best+1u)continue;
  const struct MobJourney*j=&mob.journey[(mob.head+MOB_JOURNEYS-1u-k)%MOB_JOURNEYS];
  if(j->depart==MOB_UNKNOWN)continue;
  u32 day=j->depart/86400u;unsigned i=0;
  while(i<ni_mob_evidence.days&&ni_mob_days[i]!=day)i++;
  if(i==ni_mob_evidence.days)ni_mob_days[ni_mob_evidence.days++]=day;
 }
 /* Reserve probability mass for unfamiliar endpoints, including when only
  * one historical candidate survives contextual weighting. */
 ni_mob_evidence.unknown_weight=ni_unknown_weight(total,score);
 int same=previous&&mob_dist(c->p,previous_point)<=MOB_DEST_RADIUS;
 if(c->visits<minimum||c->weight<1800u||score<(same?(epoch==MOB_UNKNOWN?70u:55u):enter)||mob_declined_destination(c->p)||(same&&mob_declined_destination(previous_point)))return 0;
 mob_suggest_point=same?previous_point:c->p;mob_suggest_score=score;mob_suggest_valid=1;
 if(!same){if(!++mob_suggest_serial)mob_suggest_serial++;}
 return 1;
}
#endif
