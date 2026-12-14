/* MNI1 companion. Only completed, uninfluenced journeys calibrate the
 * destination predictor. One forecast per journey, before any action. */
#ifndef CLIO_NAV_LEARNING_H
#define CLIO_NAV_LEARNING_H
#include "nav_confidence.h"
#ifdef HOST_TEST
#define NI_MODEL_OLD CLIO_HOST_ROOT "mobility-intel.dat"
#define NI_MODEL CLIO_HOST_ROOT "mobni.dat"
#define NI_TEMP CLIO_HOST_ROOT "mobni.tmp"
#else
#define NI_MODEL_OLD "./clio843/mobility-intel.dat"
#define NI_MODEL "./clio843/mobni.dat"
#define NI_TEMP "./clio843/mobni.tmp"
#endif
#define NI_BINS 4u
#define NI_MAGIC 0x31494e4du
struct NiCalBin {u32 correct,evaluated,stamp;};
#define NI_ROADS 1024u
#define NI_ROAD_STAGE 256u
#define NI_BRANCHES 512u
#define NI_BRANCH_STAGE 128u
struct NiRoadCal {u32 key,stamp,last_day;u16 bucket,visits,days,evaluated,within,pad;};
struct NiChoice {u32 in,out,stamp,last_day;struct MobPoint origin,dest;u16 slot,count,days,pad;};
struct NiModel {u32 magic,serial;struct NiCalBin dest[NI_BINS],usual[NI_BINS];u32 guided_auto_correct,guided_auto_evaluated,route_undo;
 struct NiRoadCal road[NI_ROADS];struct NiChoice choice[NI_BRANCHES];};
static struct NiModel ni_model;
static struct {int have,influenced,automatic;unsigned bin;struct MobPoint point;} ni_observation;
static struct {u32 key,epoch;u8 evaluated,within;} ni_road_stage[NI_ROAD_STAGE];
static unsigned ni_road_stage_n;
static struct {u32 in,out;int conflict;} ni_choice_stage[NI_BRANCH_STAGE];
static unsigned ni_choice_stage_n;
static unsigned ni_route_undo_stage;
static int ni_learning_dirty;
static void ni_learning_reset(void){memzero(&ni_model,sizeof(ni_model));ni_model.magic=NI_MAGIC;}
static void ni_learning_session(void){memzero(&ni_observation,sizeof(ni_observation));ni_road_stage_n=ni_choice_stage_n=ni_route_undo_stage=0;}
static void ni_learning_clear(void){ni_learning_reset();ni_learning_session();s_unlink(NI_MODEL);s_unlink(NI_MODEL_OLD);s_unlink(NI_TEMP);}
static void ni_learning_load(void){
 ni_learning_reset();ni_learning_session();long fd=s_open(NI_MODEL,O_RDONLY_,0);if(fd<0)return;
 u32 checksum=0;u8 extra;int ok=mob_read_all((int)fd,&ni_model,sizeof(ni_model))&&mob_read_all((int)fd,&checksum,4)&&s_read((int)fd,&extra,1)==0;s_close((int)fd);
 if(!ok||ni_model.magic!=NI_MAGIC||ni_model.serial>mob.serial||checksum!=mob_hash(2166136261u,&ni_model,sizeof(ni_model))||ni_model.guided_auto_correct>ni_model.guided_auto_evaluated){ni_learning_reset();return;}
 for(unsigned i=0;i<NI_BINS;i++){
  const struct NiCalBin*a=&ni_model.dest[i],*b=&ni_model.usual[i];
  if(a->correct>a->evaluated||a->evaluated>256u||a->stamp>ni_model.serial||b->correct>b->evaluated||b->evaluated>256u||b->stamp>ni_model.serial){ni_learning_reset();return;}
 }
 for(unsigned i=0;i<NI_ROADS;i++){const struct NiRoadCal*r=&ni_model.road[i];if(r->key&&(r->bucket>=24u||r->within>r->evaluated||r->evaluated>r->visits||r->visits>256u||r->days>r->visits||r->stamp>ni_model.serial)){ni_learning_reset();return;}}
 for(unsigned i=0;i<NI_BRANCHES;i++){const struct NiChoice*c=&ni_model.choice[i];if(c->in&&(!c->out||!c->count||c->count>256u||c->days>c->count||c->slot>=24u||c->stamp>ni_model.serial||!mob_point_ok(c->origin)||!mob_point_ok(c->dest))){ni_learning_reset();return;}}
}
static int ni_learning_save(void){
 u32 checksum=mob_hash(2166136261u,&ni_model,sizeof(ni_model));long fd=s_open(NI_TEMP,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);if(fd<0)return 0;
 int ok=mob_write_all((int)fd,&ni_model,sizeof(ni_model))&&mob_write_all((int)fd,&checksum,4)&&state_fsync((int)fd)==0;
 if(s_close((int)fd))ok=0;
 if(ok){ok=s_rename(NI_TEMP,NI_MODEL)>=0;if(ok)s_sync();}if(!ok)s_unlink(NI_TEMP);return ok;
}
static unsigned ni_bin(unsigned score){return score>=95u?3u:score>=90u?2u:score>=80u?1u:0u;}
static struct NiReliability ni_destination_reliability(unsigned score){
 struct NiCalBin*b=&ni_model.dest[ni_bin(score)];
 if(ni_model.magic!=NI_MAGIC||mob.serial<b->stamp||mob.serial-b->stamp>128u)return (struct NiReliability){0,0};
 return (struct NiReliability){b->correct,b->evaluated};
}
static u32 ni_unknown_weight(u32 total,unsigned score){
 struct NiReliability r=ni_destination_reliability(score);
 /* 2% minimum novelty reserve, augmented by observed misses. Bounded
  * arithmetic: total <= 512 * contextual maximum weight. */
 unsigned pct=2u;
 if(r.evaluated){unsigned miss=(r.evaluated-r.correct)*100u/r.evaluated;if(miss>pct)pct=miss;}
 if(pct>50u)pct=50u;
 return (total/100u)*pct+(total%100u)*pct/100u+1u;
}
static void ni_learning_influenced(void){ni_observation.influenced=1;}
static void ni_learning_forecast(struct MobPoint p,unsigned score){
 if(ni_observation.have||ni_observation.influenced)return;
 ni_observation.have=1;ni_observation.point=p;ni_observation.bin=ni_bin(score);
}
static void ni_learning_automatic(struct MobPoint p){ni_observation.automatic=1;ni_observation.influenced=1;ni_observation.point=p;}
/* Road evidence is independent of route preference: an actual full arc
 * traversal provides one out-of-sample timing outcome per session/bucket.
 * Tolerance is declared BEFORE observing the traversal. */
static unsigned ni_road_slot(u32 epoch){return (mob_is_weekend(epoch)?12u:0u)+(epoch%86400u)/7200u;}
static u32 ni_road_tolerance(u32 prediction){return prediction/4u+300u;}
static void ni_stage_road_cal(u32 key,u32 epoch,u32 prediction,u32 actual,int known){
 if(!key||epoch==MOB_UNKNOWN||!mob_recording||!mob_started)return;
 unsigned bucket=ni_road_slot(epoch);int within=known&&(prediction>actual?prediction-actual:actual-prediction)<=ni_road_tolerance(prediction);
 for(unsigned i=0;i<ni_road_stage_n;i++)if(ni_road_stage[i].key==key&&ni_road_slot(ni_road_stage[i].epoch)==bucket){
  if(!within)ni_road_stage[i].within=0;return; /* worst repeat, not extra votes */
 }
 if(ni_road_stage_n>=NI_ROAD_STAGE)return;
 unsigned i=ni_road_stage_n++;ni_road_stage[i].key=key;ni_road_stage[i].epoch=epoch;ni_road_stage[i].evaluated=!!known;ni_road_stage[i].within=!!within;
}
static struct NiRoadCal*ni_road_find(u32 key,unsigned bucket,int create){
 unsigned at=(key^(bucket*2654435761u))&(NI_ROADS-1u);struct NiRoadCal*old=0;
 for(unsigned i=0;i<32u;i++){struct NiRoadCal*r=&ni_model.road[(at+i)&(NI_ROADS-1u)];
  if(r->key==key&&r->bucket==bucket)return r;
  if(!r->key){old=r;break;}if(!old||r->stamp<old->stamp)old=r;
 }
 if(!create||!old)return 0;memzero(old,sizeof(*old));old->key=key;old->bucket=(u16)bucket;return old;
}
static void ni_cal_add(struct NiCalBin*b,int correct){
 if(mob.serial-b->stamp>128u)memzero(b,sizeof(*b));
 if(b->evaluated>=256u){b->evaluated/=2;b->correct/=2;}
 b->evaluated++;b->correct+=!!correct;b->stamp=mob.serial;
}
static void ni_stage_choice(u32 in,u32 out){
 if(!in||!out||in==out||ni_observation.influenced||!mob_started||!mob_recording)return;
 for(unsigned i=0;i<ni_choice_stage_n;i++)if(ni_choice_stage[i].in==in){if(ni_choice_stage[i].out!=out)ni_choice_stage[i].conflict=1;return;}
 if(ni_choice_stage_n<NI_BRANCH_STAGE){unsigned i=ni_choice_stage_n++;ni_choice_stage[i].in=in;ni_choice_stage[i].out=out;ni_choice_stage[i].conflict=0;}
}
static unsigned ni_choice_slot(u32 epoch){return (mob_is_weekend(epoch)?12u:0u)+(epoch%86400u)/7200u;}
static int ni_choice_context(const struct NiChoice*c,u32 in,struct MobPoint origin,struct MobPoint dest,u32 epoch){
 return c->in==in&&epoch!=MOB_UNKNOWN&&c->slot==ni_choice_slot(epoch)&&mob.serial>=c->stamp&&mob.serial-c->stamp<=128u&&mob_dist(c->origin,origin)<=300u&&mob_dist(c->dest,dest)<=300u;
}
static struct NiEvidence ni_choice_evidence(u32 in,u32 out,struct MobPoint origin,struct MobPoint dest,u32 epoch){
 struct NiEvidence e={0};
 if(!in||!out||epoch==MOB_UNKNOWN)return e;
 for(unsigned i=0;i<NI_BRANCHES;i++){
  const struct NiChoice*c=&ni_model.choice[i];if(!ni_choice_context(c,in,origin,dest,epoch))continue;
  e.total_weight+=c->count;
  if(c->out==out){e.weight+=c->count;e.visits+=c->count;if(c->days>e.days)e.days=c->days;}
  else if(c->count>e.runner_up)e.runner_up=c->count;
 }
 e.weight_sq=e.weight;e.unknown_weight=1u;return e;
}
static struct NiReliability ni_usual_reliability(unsigned score){
 struct NiCalBin*b=&ni_model.usual[ni_bin(score)];
 if(ni_model.magic!=NI_MAGIC||mob.serial<b->stamp||mob.serial-b->stamp>128u)return (struct NiReliability){0,0};
 return (struct NiReliability){b->correct,b->evaluated};
}
static void ni_commit_choices(void){
 if(ni_observation.influenced||mob_live.depart==MOB_UNKNOWN)return;
 int calibrated=0;u32 day=mob_live.depart/86400u;
 for(unsigned k=0;k<ni_choice_stage_n;k++){
  if(ni_choice_stage[k].conflict)continue;
  u32 in=ni_choice_stage[k].in,out=ni_choice_stage[k].out;
  /* Score one independent prior forecast per completed drive, before
   * adding its own outcome. Context uses the actual final destination. */
  if(!calibrated){u32 bestout=0;unsigned best=0;
   for(unsigned i=0;i<NI_BRANCHES;i++){const struct NiChoice*c=&ni_model.choice[i];if(ni_choice_context(c,in,mob_live.origin,mob_live.dest,mob_live.depart)&&c->count>best){best=c->count;bestout=c->out;}}
   if(bestout){struct NiEvidence e=ni_choice_evidence(in,bestout,mob_live.origin,mob_live.dest,mob_live.depart);unsigned score=ni_raw_confidence(&e)/100u;
    if(score>=70u&&e.visits>=5u&&e.days>=3u){ni_cal_add(&ni_model.usual[ni_bin(score)],bestout==out);calibrated=1;}}
  }
  struct NiChoice*slot=0,*old=&ni_model.choice[0];
  for(unsigned i=0;i<NI_BRANCHES;i++){struct NiChoice*c=&ni_model.choice[i];if(c->out==out&&ni_choice_context(c,in,mob_live.origin,mob_live.dest,mob_live.depart)){slot=c;break;}if(!c->in||c->stamp<old->stamp)old=c;}
  if(!slot){slot=old;memzero(slot,sizeof(*slot));slot->in=in;slot->out=out;slot->origin=mob_live.origin;slot->dest=mob_live.dest;slot->slot=(u16)ni_choice_slot(mob_live.depart);}
  if(slot->count>=256u){slot->count/=2;slot->days/=2;}
  if(!slot->count||day>slot->last_day){slot->last_day=day;slot->days++;}
  slot->count++;slot->stamp=mob.serial;ni_learning_dirty=1;
 }
}
static void ni_commit_road_cal(void){
 for(unsigned i=0;i<ni_road_stage_n;i++){
  u32 epoch=ni_road_stage[i].epoch,day=epoch/86400u,key=ni_road_stage[i].key;unsigned bucket=ni_road_slot(epoch);
  struct NiRoadCal*r=ni_road_find(key,bucket,1);if(!r)continue;
  if(r->stamp&&mob.serial-r->stamp>128u){memzero(r,sizeof(*r));r->key=key;r->bucket=(u16)bucket;}
  if(r->visits>=256u){r->visits/=2;r->days/=2;r->evaluated/=2;r->within/=2;}
  if(!r->visits||day>r->last_day){r->last_day=day;r->days++;}
  r->visits++;r->evaluated+=ni_road_stage[i].evaluated;r->within+=ni_road_stage[i].within;r->stamp=mob.serial;ni_learning_dirty=1;
 }
}
static void ni_learning_finish(void){
 if(ni_model.magic!=NI_MAGIC)ni_learning_reset();
 ni_learning_dirty=0;ni_commit_road_cal();ni_commit_choices();
 if(ni_route_undo_stage){ni_model.route_undo=sat_add32(ni_model.route_undo,ni_route_undo_stage);ni_learning_dirty=1;}
 if(!ni_observation.have&&!ni_observation.automatic){if(ni_learning_dirty){ni_model.serial=mob.serial;if(!ni_learning_save())ld_inc(LD_ni_save_failed);}return;}
 int correct=mob_dist(ni_observation.point,mob_live.dest)<=MOB_DEST_RADIUS;
 if(ni_observation.automatic){
  if(ni_model.guided_auto_evaluated>=256u){ni_model.guided_auto_evaluated/=2;ni_model.guided_auto_correct/=2;}
  ni_model.guided_auto_evaluated++;ni_model.guided_auto_correct+=correct;
 }else if(!ni_observation.influenced){
  struct NiCalBin*b=&ni_model.dest[ni_observation.bin];
  if(mob.serial-b->stamp>128u)memzero(b,sizeof(*b));
  if(b->evaluated>=256u){b->evaluated/=2;b->correct/=2;}
  b->evaluated++;b->correct+=correct;b->stamp=mob.serial;
 }else if(!ni_learning_dirty)return;
 ni_model.serial=mob.serial;if(!ni_learning_save())ld_inc(LD_ni_save_failed);
}
#endif
