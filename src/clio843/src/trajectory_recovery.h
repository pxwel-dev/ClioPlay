/* Selected fixed-lag G8e turn evidence. Bounded graph search over native
 * G2C observations, separate from live position matching.
 * A unique feasible transition may qualify a subsequently observed suffix;
 * no inferred gap duration or retained path output. */
#ifndef CLIO_TRAJECTORY_RECOVERY_H
#define CLIO_TRAJECTORY_RECOVERY_H
#include "g8e_cpr.h"
static struct G8Workspace g8_runtime_work;
static struct G8CprContext g8_runtime_io;
static struct G8Runtime {
 u32 graph,session;int region,valid,pending,have_prev,have_before;
 struct G8Fix prev,before,a,b;
 struct TgFix old_anchor;
 unsigned old_stable;
} g8_runtime;
static void g8_runtime_reset(void){
 if(g8_runtime.pending)ld_inc(LD_g8_dropped);
 if(g8_runtime.valid){memzero(&g8_runtime_work,sizeof(g8_runtime_work));memzero(&g8_runtime_io,sizeof(g8_runtime_io));}
 memzero(&g8_runtime,sizeof(g8_runtime));
}
static struct G8Fix g8_from_tg(const struct TgFix*f){return (struct G8Fix){f->arc,f->along,f->total,f->d2,f->ms,f->speed,f->epoch};}
static void g8_runtime_before(const struct TgFix*f,int unique,u32 ms){
 if(!ni_history_enabled()){g8_runtime_reset();return;}
 if(!g8_runtime.valid||g8_runtime.graph!=route_data_generation||g8_runtime.region!=atlas_route_region||g8_runtime.session!=mob_session_generation){g8_runtime_reset();g8_runtime.valid=1;g8_runtime.graph=route_data_generation;g8_runtime.region=atlas_route_region;g8_runtime.session=mob_session_generation;}
 if(g8_runtime.pending){
  if(ms<=g8_runtime.b.ms){ld_inc(LD_g8_dropped);}
  else {
   struct G8Fix following;const struct G8Fix*next=0;
   if(f&&unique){following=g8_from_tg(f);if(g8_adjacent(&g8_runtime.b,&following))next=&following;}
   const struct G8Fix*prev=g8_runtime.have_before?&g8_runtime.before:0;
   int profile=pref.debug&&ni_history_enabled();u32 started=profile?s_now_ms():0;
   enum G8Status status=g8_cpr_recover(&g8_runtime.a,&g8_runtime.b,prev,next,&g8_runtime_io,&g8_runtime_work);
   if(profile)ld_timing(LD_g8_search_ms,LD_g8_search_max_ms,started,s_now_ms());
   ld_inc(LD_g8_attempts);ld_add(LD_g8_reads,g8_runtime_io.reads);
   if(status==G8_COMPLETE){
    ld_inc(LD_g8_assigned);if(g8_runtime_work.count>1)ld_inc(LD_g8_ambiguous);ld_add(LD_g8_paths,g8_runtime_work.count);
    if(prev&&next&&g8_adjacent(prev,&g8_runtime.a)){
     ld_inc(LD_g8_contextual);
     if(g8_runtime_work.count==1&&g8_runtime_work.path[0].weight==G8_ONE){const struct G8Fix*b=&g8_runtime.b;(void)g2c_confirm_late_entry(b->arc,b->along,b->total,b->ms,b->epoch);}
    }
   }
   else if(status==G8_BUDGET)ld_inc(LD_g8_budget);
   else if(status==G8_DISCONNECTED)ld_inc(LD_g8_disconnected);
   else if(status==G8_INVALID)ld_inc(LD_g8_invalid);
   else ld_inc(LD_g8_infeasible);
   memzero(g8_runtime_work.path,sizeof(g8_runtime_work.path));g8_runtime_work.count=0;
  }
  g8_runtime.pending=0;
 }
 if(f&&unique&&g2c_eligible(f->ms)&&(g2c.pending||f->ms-g2c.last.ms>3000u)&&f->arc!=g2c.anchor.arc){
  g8_runtime.a=g8_from_tg(&g2c.anchor);g8_runtime.b=g8_from_tg(f);
  g8_runtime.have_before=g8_runtime.have_prev&&g8_adjacent(&g8_runtime.prev,&g8_runtime.a);
  if(g8_runtime.have_before)g8_runtime.before=g8_runtime.prev;
  g8_runtime.pending=1;ld_inc(LD_g8_pending);
 }
 g8_runtime.old_anchor=g2c.anchor;g8_runtime.old_stable=g2c.stable;
}
static void g8_runtime_after(const struct TgFix*f){
 if(!f){if(!g2c.valid)g8_runtime.have_prev=0;return;}
 g8_runtime.have_prev=0;
 if(g2c.stable>=2&&g8_runtime.old_stable){struct G8Fix old=g8_from_tg(&g8_runtime.old_anchor),now=g8_from_tg(f);if(g8_adjacent(&old,&now)){g8_runtime.prev=old;g8_runtime.have_prev=1;}}
}
#endif
