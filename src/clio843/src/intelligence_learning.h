/* Unified A6 observation consumer. Graph generation protects in-flight
 * acquisition, never partitions committed general driving knowledge. */
#ifndef CLIO_INTELLIGENCE_LEARNING_H
#define CLIO_INTELLIGENCE_LEARNING_H
#include "a6_revoke.h"
enum { A6_CONTEXT_INVALID=0,A6_CONTEXT_READY=1,A6_CONTEXT_PAUSED=2 };
#include "a6_estimator.h"
#include "a6_store.h"
static struct PrState pr_state;
static struct {u32 at,arc;unsigned bin;int valid;} pr_wx_entry;
static unsigned pr_forecast_bin(u32 now,u32 ahead,s32 lat,s32 lon);
static u32 pr_wx_generation,pr_session_revision;
static int a6_store_fault,a7_store_fault;
static struct A6Slot a6_slot,a7_slot;
static int pr_weather_revoke(void){if(history_locked)return 0;qr_privacy_invalidate();pr_weather_clear(&pr_state);pr_wx_entry.valid=0;pr_wx_generation++;a7_slot=(struct A6Slot){0,-1};a7_store_fault=!a7_request_purge();return !a7_store_fault;}
static struct A6Runtime {struct A6Model model;struct A6Journey journey;u32 generation,session;int region,ready,active,blocked;} a6_runtime;
static void a6_runtime_abort(void){a6_abort(&a6_runtime.journey);a6_runtime.active=0;
 pr_abort(&pr_state);pr_wx_entry.valid=0;pr_session_revision++;
}
static void a6_runtime_clear(void){memzero(&a6_runtime,sizeof(a6_runtime));
 a6_slot=a7_slot=(struct A6Slot){0,-1};memzero(&pr_state,sizeof(pr_state));pr_wx_entry.valid=0;pr_session_revision++;
}
static void a6_runtime_revoke(void){if(history_locked)return;qr_privacy_invalidate();a6_runtime_clear();int ok=a6_request_purge();
 if(ok)a6_store_fault=a7_store_fault=0;
}
/* The durable model is available for a parked route preview or QR sync.
 * Starting a new acquisition still requires an eligible recorder sample. */
static int a6_runtime_load(void){
 if(!ni_history_enabled()||a6_purge_pending||a6_store_fault)return 0;
 if(a6_runtime.ready)return 1;
 if(a6_revoked()){a6_purge_pending=1;return 0;}
 a6_init(&a6_runtime.model,a6_compat,A6_TOTAL);
 int loaded=a6_store_load(&a6_runtime.model,&a6_slot);
 if(loaded<0){a6_store_fault=1;return 0;}
 if(loaded>0)ld_inc(LD_a6_loaded);
 if(a6_runtime.model.nodes[0].count){
  if(!a7_store_fault){
   int weather=a7_store_load(pr_state.weather,&a7_slot);
   if(weather<0)a7_store_fault=1;
   else if(weather>0)ld_inc(LD_a7_loaded);
  }
 }else if(!pref.weather_off){
  /* Do not resurrect A7 against an empty A6. */
  (void)pr_weather_revoke();
 }
 a6_runtime.ready=1;
 return 1;
}
static void a6_runtime_prepare(u32 generation,int region){
 if(!a6_runtime.active&&a6_runtime_load()){
  a6_runtime.generation=generation;
  a6_runtime.region=region;
 }
}
/* A route calculation on the same available graph is a pause in acquisition,
 * not an invalidation of already completed observations. A graph identity
 * change, missing graph or out-of-region fix remains a hard abort. */
static void a6_runtime_context(u32 generation,int region,u32 session,int context){
 if(!ni_history_enabled()){a6_runtime_clear();return;}
 if(session!=a6_runtime.session){a6_runtime_abort();a6_runtime.session=session;a6_runtime.blocked=0;}
 if(context==A6_CONTEXT_INVALID){if(a6_runtime.active){a6_runtime_abort();a6_runtime.blocked=1;ld_inc(LD_a6_aborted);}return;}
 if(a6_runtime.ready&&(generation!=a6_runtime.generation||region!=a6_runtime.region)){
  /* Never merge observations across an in-flight graph switch; retain the
   * committed model and start a fresh acquisition on the next journey. */
  if(a6_runtime.active){a6_runtime_abort();a6_runtime.blocked=1;ld_inc(LD_a6_aborted);}
 }
 if(context==A6_CONTEXT_PAUSED){if(a6_runtime.active)ld_inc(LD_a6_paused);return;}
 if(!a6_runtime_load())return;
 a6_runtime.generation=generation;a6_runtime.region=region;
 if(!a6_runtime.active&&!a6_runtime.blocked){a6_begin(&a6_runtime.model,&a6_runtime.journey);a6_runtime.active=1;}
}
/* One prediction of the pre-commit model feeds both observation consumers.
 * A6 staging and residual admission remain independent: neither changes the
 * committed A6 model, and rejected A6 staging must not silently suppress a
 * residual that passes its own existing gates. */
static void a6_stage_predicted(const struct A6Observation*o,const struct A6Moment*v,u32 pred){
 if(!a6_stage(&a6_runtime.model,&a6_runtime.journey,a6_runtime.model.graph,o))return;
 ld_inc(LD_a6_observations);if(o->unknown)ld_inc(LD_a6_recovered);if(v->count)ld_inc(LD_a6_supported);
 ld_add(LD_a6_predicted_ds,pred);ld_add(LD_a6_actual_ds,o->actual);ld_add(LD_a6_base_ds,o->base);
 ld_add(LD_a6_abs_error_ds,pred>o->actual?pred-o->actual:o->actual-pred);
 ld_add(LD_a6_static_error_ds,o->base>o->actual?o->base-o->actual:o->actual-o->base);
}
static void pr_observe_predicted(u32 now,const struct A6Observation*o,const struct A6Moment*v,u32 pred,unsigned weather){
 if(!a6_runtime.model.nodes[0].count||!v->count)return;
 pr_observe(&pr_state,now,o->cls,o->actual,pred,o->moving,o->slow,o->stop,o->unknown,(!pref.weather_off&&!a7_purge_pending&&!a7_store_fault)?weather:PR_NO_WEATHER);
}
static void intelligence_observe(u32 now,const struct A6Observation*o,unsigned weather){
 if(!a6_runtime.active||!ni_history_enabled())return;
 struct A6Moment v;u32 pred;
 if(!a6_predict(&a6_runtime.model,a6_runtime.model.graph,o->cls,o->base,&v,&pred))return;
 a6_stage_predicted(o,&v,pred);pr_observe_predicted(now,o,&v,pred,weather);
}
static void a6_runtime_finish(int success,u32 graph,int region,u32 session){
 if(!ni_history_enabled()){a6_runtime_clear();return;}
 if(success&&a6_runtime.ready&&a6_runtime.active&&!a6_runtime.blocked&&a6_runtime.generation==graph&&a6_runtime.region==region&&a6_runtime.session==session&&a6_runtime.journey.nodes[0].count){
  struct A6Model candidate=a6_runtime.model;
  struct A6Slot next=a6_slot;
  a6_count_groups(&next.progress,&a6_runtime.journey);
  if(a6_commit(&candidate,&a6_runtime.journey,candidate.graph)){
   if(!a6_store_fault&&a6_store_save(&candidate,&next)){
    a6_slot=next;a6_runtime.model=candidate;ld_inc(LD_a6_committed);
    struct PrMoment w[8][4];
    if(!pref.weather_off&&!a7_purge_pending&&!a7_store_fault&&pr_weather_candidate(&pr_state,w)){
     if(a7_store_save(w,&a7_slot)){for(unsigned c=0;c<8;c++)for(unsigned b=0;b<4;b++)pr_state.weather[c][b]=w[c][b];ld_inc(LD_a7_committed);}
     else{a7_store_fault=1;ld_inc(LD_a7_save_failed);}
    }
   }else{a6_runtime.ready=0;a6_runtime.blocked=1;a6_store_fault=1;ld_inc(LD_a6_save_failed);}
  }
 }else{
  if(a6_runtime.active)ld_inc(LD_a6_aborted);
  /* A saved journey with no usable timings still belongs in coverage.
   * Preserve every estimator node, including its confidence count. */
  if(success&&a6_runtime_load()){
   struct A6Slot next=a6_slot;next.progress.complete++;
   if(a6_store_save(&a6_runtime.model,&next))a6_slot=next;
   else{a6_runtime.ready=0;a6_store_fault=1;ld_inc(LD_a6_save_failed);}
  }
 }
 a6_runtime_abort();
}
#endif
