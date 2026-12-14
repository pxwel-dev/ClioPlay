/* E04 diagnostics: no coordinates, route keys or external writes. */
#ifndef CLIO_DIAGNOSTIC_STATE_H
#define CLIO_DIAGNOSTIC_STATE_H
struct DiagState { unsigned eta,route,gps,learning,model_fault,weather,clock,dynamic,habitual,usable_dynamic,usable_habitual,offer,ui_idle,autonomy,wx_reason,nav_action,nav_decision,nav_reason; };
static struct DiagState diagnostic_state(u32 now){
 u8 w[12];forecast_inventory_summary_mode(w,now,0);
 return (struct DiagState){route_prediction_reason(now),route_status,pe_fix_fresh(now)!=0,ni_history_enabled()!=0,(a6_store_fault?1u:0u)|(a7_store_fault?2u:0u),!pref.weather_off,(w[2]&2)!=0,w[3],w[4],w[5],w[6],traffic_offer_valid()!=0,ni_ui_idle()!=0,pref.nav_autonomy,forecast_route_outlook_reason(now),ni_diagnostic_current(now)?ni_diagnostic.action:255u,ni_diagnostic_current(now)?ni_diagnostic.decision:255u,ni_diagnostic_current(now)?ni_diagnostic.reason:0u};
}
static int diag_state_equal(const struct DiagState*a,const struct DiagState*b){return a->eta==b->eta&&a->route==b->route&&a->gps==b->gps&&a->learning==b->learning&&a->model_fault==b->model_fault&&a->weather==b->weather&&a->clock==b->clock&&a->dynamic==b->dynamic&&a->habitual==b->habitual&&a->usable_dynamic==b->usable_dynamic&&a->usable_habitual==b->usable_habitual&&a->offer==b->offer&&a->ui_idle==b->ui_idle&&a->autonomy==b->autonomy&&a->wx_reason==b->wx_reason&&a->nav_action==b->nav_action&&a->nav_decision==b->nav_decision&&a->nav_reason==b->nav_reason;}
static void diagnostic_state_service(u32 now){
 static struct DiagState last;static u32 at;static unsigned written,seen;
 if(!pref.debug){seen=0;return;} /* per-boot cap; do not renew by toggling */
 if(written>=128u||(seen&&now-at<10000u))return;
 struct DiagState s=diagnostic_state(now);at=now;
 if(seen&&diag_state_equal(&s,&last))return;
 last=s;seen=1;written++;
 char b[320];copystr(b,sizeof(b),"CLIO DIAG v1");
 const unsigned v[]={s.eta,s.route,s.gps,s.learning,s.model_fault,s.weather,s.clock,s.dynamic,s.habitual,s.usable_dynamic,s.usable_habitual,s.offer,s.ui_idle,s.autonomy,s.wx_reason,s.nav_action,s.nav_decision,s.nav_reason};
 static const char*const k[]={" eta="," route="," gps="," learning="," model_fault="," weather="," clock="," dynamic="," habitual="," usable_dynamic="," usable_habitual="," offer="," ui_idle="," autonomy="," wx_reason="," nav_action="," nav_decision="," nav_reason="};
 for(unsigned i=0;i<sizeof(v)/sizeof(v[0]);i++){appendstr(b,sizeof(b),k[i]);append_int(b,sizeof(b),(int)v[i]);}
 debug_log(STATE_LOG,b);
}
#endif
