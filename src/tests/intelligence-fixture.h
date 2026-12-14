/* Test-only independent injection of A6 and residual observations. */
#ifndef CLIO_INTELLIGENCE_FIXTURE_H
#define CLIO_INTELLIGENCE_FIXTURE_H
static void fixture_a6_add(unsigned cls,u32 base,u32 actual,u32 covered,u32 total,u32 moving,u32 slow,u32 stop,u32 unknown){
 struct A6Observation o={cls,base,actual,covered,total,moving,slow,stop,unknown};struct A6Moment v;u32 pred;
 if(a6_runtime.active&&ni_history_enabled()&&a6_predict(&a6_runtime.model,a6_runtime.model.graph,cls,base,&v,&pred))a6_stage_predicted(&o,&v,pred);
}
static void fixture_pr_observe(u32 now,unsigned cls,u32 base,u32 actual,u32 moving,u32 slow,u32 stop,u32 unknown,unsigned weather){
 struct A6Observation o={cls,base,actual,0,0,moving,slow,stop,unknown};struct A6Moment v;u32 pred;
 if(a6_runtime.active&&ni_history_enabled()&&a6_predict(&a6_runtime.model,a6_runtime.model.graph,cls,base,&v,&pred))pr_observe_predicted(now,&o,&v,pred,weather);
}
#endif
