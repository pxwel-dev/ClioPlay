/* Committed-route presentation contract. Candidate routes and navigation
 * safety calibration keep their distinct cost domains. No routing or mutation. */
#ifndef CLIO_ROUTE_PREDICTION_H
#define CLIO_ROUTE_PREDICTION_H
struct RoutePrediction {
 u32 regional_ds,total_ds,variance_ds,nominal_ds,contextual_ds,context_support_ds,j2_support_ds,a7_support_ds;
 int personal;
};
static int route_prediction_trip_ready(void){return !trip_draft_valid&&trip.active&&!trip.paused&&trip.count==1&&trip.active_idx==0&&!trip_preview_replaced_route;}
static enum PeGate route_prediction_reason(u32 now){return route_prediction_trip_ready()?pe_snapshot_reason(now):PE_GATE_TRIP;}
static struct RoutePrediction route_prediction(u32 now){
 struct RoutePrediction p={0};
 struct PePoint detail;
 if(route_prediction_trip_ready()&&pe_active_snapshot_detail(now,&p.regional_ds,&detail)){
  p.personal=1;p.nominal_ds=pe_runtime.result.nominal;p.contextual_ds=pe_runtime.result.expected;p.context_support_ds=pe_runtime.result.context;
  /* Report the same historical layer to both CS1 and the dashboard.
   * Keep A6's estimator and diagnostic snapshots unmodified. */
  if(pe_runtime.residual_revision==pr_session_revision&&pe_runtime.dp_delay<=p.contextual_ds/8u){
   p.contextual_ds=pe_add(p.contextual_ds,pe_runtime.dp_delay);
   p.regional_ds=pe_add(p.regional_ds,pe_runtime.dp_delay);
  }
  p.j2_support_ds=detail.j2_support;p.a7_support_ds=detail.a7_support;
 }
 if(!p.personal){p.regional_ds=traffic_remaining_cost_at(now);p.variance_ds=ni_history_enabled()?ml_route_var_ds:0u;}
 p.total_ds=sat_add32(p.regional_ds,atlas_future_cost);
 return p;
}
static u32 route_prediction_stop_cost(int leg,u32 now,int*personal){
 if(personal)*personal=0;
 if(!trip.active||route_status!=R_READY||leg<trip.active_idx||leg>=trip.count)return ROUTE_INF;
 struct RoutePrediction p=route_prediction(now);
 if(personal)*personal=p.personal;
 u32 sum=p.total_ds;
 for(int k=trip.active_idx+1;k<=leg;k++){
  if(trip_legs[k].status!=TLEG_READY)return ROUTE_INF;
  sum=sat_add32(sum,trip_legs[k].cost_ds);
 }
 return sum;
}
#endif
