/* Background pricing for the visible Along Route list. No geometry or
 * speculative itinerary is published. A failure leaves just the distance. */
static int nearby_detour_focus(void){
 if(!gps.fix||!routeok||trip.active_idx>=trip.count||route_head<0||route_head+1>=route_n||!nearby_count||nearby_scope!=NEARBY_SCOPE_ROUTE||
    !dash_journey()||trip_draft_valid||trip_preview_replaced_route||route_repair_active||
    route_exact_from!=ROUTE_NOARC||route_exact_to!=ROUTE_NOARC||
    screen!=SCR_MAP||modal!=MOD_NONE||ts_active)return -1;
 if(rp_active)return rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list?rp_drawer_focus:-1;
 if(sheet_page)return sheet_page==P_NEARBY_LIST?sheet_focus:-1;
 if(freecam||dash_expanded||!dash_nearby_cache.valid||dash_nearby_cache.scan!=nearby_scan_id||
    dash_nearby_cache.cat!=dash_nearby_cat||dash_active_card()!=DASH_CARD_NEARBY)return -1;
 return dash_nearby_sel;
}
static void nearby_probe_cancel(void){
 if(tp_active&&tp_leg<0)trip_plan_abort_active();
 nearby_cost.phase=0;
}
static int nearby_local_point(s32 lat,s32 lon){
 return !atlas_ready||atlas_owner(lat,lon)==atlas_route_region;
}
static int nearby_probe_start(int i){
 const struct NearbyPoi*p=&nearby_pois[i];
 int k=nearby_insert_index(p);
 struct TripLeg*l=&nearby_cost.leg;
 *l=(struct TripLeg){0};
 if(k==trip.active_idx){
  l->from_lat=car_lat();l->from_lon=car_lon();
  u32 spent=route_head>=0&&route_head+1<route_n?route_mul_q16(route_seg_cost[route_head+1],ni_offer_head_fraction()):0;
  nearby_cost.base=route_result_cost>spent?route_result_cost-spent:0;
 }else{
  if(trip_legs[k].status!=TLEG_READY)return 0;
  l->from_lat=trip.target[k-1].lat;l->from_lon=trip.target[k-1].lon;
  nearby_cost.base=trip_legs[k].cost_ds;
 }
 l->to_lat=p->lat;l->to_lon=p->lon;
 if(!nearby_local_point(l->from_lat,l->from_lon)||!nearby_local_point(p->lat,p->lon)||
    !nearby_local_point(trip.target[k].lat,trip.target[k].lon))return 0;
 nearby_cost.index=i;nearby_cost.leg_index=k;nearby_cost.phase=1;
 return 1;
}
static void nearby_detour_service(u32 deadline){
 int focus=nearby_detour_focus();
 if(focus<0||focus>=nearby_count||(tp_active&&tp_leg>=0)){
  nearby_probe_cancel();return;
 }
 if(!nearby_cost_current()){
  nearby_probe_cancel();memzero(&nearby_cost,sizeof(nearby_cost));
  nearby_cost.active=trip.active_idx;nearby_cost.scan=nearby_scan_id;
  nearby_cost.revision=traffic_route_revision;nearby_cost.avoid=pref_avoid_mask();
  nearby_cost.lat=car_lat();nearby_cost.lon=car_lon();nearby_detour_serial++;
 }
 if(!time_before_u32(s_now_ms(),deadline))return;
 if(nearby_cost.phase&&nearby_cost.index!=focus&&!nearby_cost.done[focus])nearby_probe_cancel();
 if(!nearby_cost.phase){
  int best=-1;
  for(int j=0;j<nearby_count;j++)if(!nearby_cost.done[j]&&iabs32(focus-j)<=5&&
    (best<0||iabs32(focus-j)<iabs32(focus-best)))best=j;
  if(best<0)return;
  if(!nearby_probe_start(best)){nearby_cost.done[best]=1;return;}
 }
 int i=nearby_cost.index;
 struct TripLeg*l=&nearby_cost.leg;
 int r=tp_probe(l,deadline);
 if(!r)return;
 int k=nearby_cost.leg_index;
 if(k!=nearby_insert_index(&nearby_pois[i])){nearby_probe_cancel();return;}
 if(r>0&&nearby_cost.phase==1){
  nearby_cost.outward=l->cost_ds;nearby_cost.phase=2;
  l->from_lat=l->to_lat;l->from_lon=l->to_lon;
  l->to_lat=trip.target[k].lat;l->to_lon=trip.target[k].lon;
  return;
 }
 if(r>0){
  u32 total=sat_add32(nearby_cost.outward,l->cost_ds);
  nearby_cost.extra[i]=total>nearby_cost.base?total-nearby_cost.base:0;
  nearby_cost.valid[i]=1;nearby_detour_serial++;overlay_input_serial++;
 }
 nearby_cost.done[i]=1;nearby_cost.phase=0;
}
