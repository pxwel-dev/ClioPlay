/* Automatic Diversion-Style Route Preview, CH Plateau Route Alternatives,
 * and Avoid Preferences (Avoid Motorways / Tolls / Ferries).
 * - Stores the selected candidates as compact CH arc lists so the search
 *   arena is free for subsequent trip legs while the preview is open.
 * - Works on 100% of existing CPR2 v5 / QAD7 maps (CH Plateau alternatives +
 *   zero-rebuild Avoid Motorways via CprArc.cls==1 + soft fallback), and uses
 *   exact Flag-Preserving CH (CPR_HDR_AVOID_FLAGS) on newly built maps for
 *   unlimited-distance Avoid Motorways, Tolls, and Ferries. */
#ifndef CLIO_ROUTE_PREVIEW_H
#define CLIO_ROUTE_PREVIEW_H

#define ROUTE_ALT_MAX 3
#define ROUTE_ALT_PTS 224
#define RP_ARC_SET_CAP 2048u
#define RP_ARC_SET_MASK (RP_ARC_SET_CAP-1u)
#define RP_PLATEAU_MAX_EXP 1200u
#define RP_AUTO_START_MS 8000u
#define RP_PATH_ARCS 512

enum {
 RP_MODE_NONE=0, RP_MODE_IDLE=1, RP_MODE_ROUTE=2, RP_MODE_EXPLORE=4, RP_MODE_SUGGEST=5
};
enum { RP_SUG_NONE=0, RP_SUG_PARKING=1, RP_SUG_STOP=2 };
#define RP_SUG_PTS 224
struct RpSugLeg {
 u8 valid;
 u16 pt_n;
 u32 cost_ds,dist_m;
 s32 pt_lat[RP_SUG_PTS],pt_lon[RP_SUG_PTS];
};
enum {
 RP_REASON_NONE=0, RP_REASON_START=1, RP_REASON_ADD_STOP=2, RP_REASON_UPDATE=3, RP_REASON_BROWSE=4
};
enum { RP_ZONE_ROUTES=0, RP_ZONE_ACTIONS=1 };
enum { RP_ACT_TRIP=0, RP_ACT_OPTIONS=1, RP_ACT_START=2 };
enum { RP_IDLE_RECENTS=0, RP_IDLE_FAVES=1, RP_IDLE_NEARBY=2, RP_IDLE_EXPLORE=3, RP_IDLE_MORE=4, RP_IDLE_COUNT=5 };
enum {
 RP_DRAWER_NONE=0, RP_DRAWER_OPTIONS=1, RP_DRAWER_TRIP=2,
 RP_DRAWER_RECENTS=3, RP_DRAWER_FAVES=4, RP_DRAWER_NEARBY=5, RP_DRAWER_MORE=6
};
enum { RP_SUB_NONE=0, RP_SUB_STOP=1, RP_SUB_CANCEL=2, RP_SUB_PLACE=3 };
enum { RP_PICK_NONE=0, RP_PICK_ADD_STOP=1, RP_PICK_CHANGE_DEST=2, RP_PICK_NEW=3 };

struct RouteAlt {
 u32 meet_node,ch_cost,cost_ds,rank_ds,dist_m,path_key;
 u32 flow_known,flow_cost,dp_delay;
 u8 flags_used,avoid_soft,start_twin,dest_twin;
 u16 pt_n,arc_n;
 /* Extraction-time point diagnostics, not cached live recommendations. */
 u32 point_a6,point_j2,point_nominal,point_support,point_j2_support;
 u32 point_integrated,point_a7_support;
 int point_valid,point_weather_valid;
 u32 arcs[RP_PATH_ARCS];
 s32 pt_lat[ROUTE_ALT_PTS],pt_lon[ROUTE_ALT_PTS];
};

struct RouteOptions {
 struct RouteAlt alt[ROUTE_ALT_MAX];
 /* selected is the preview/focus; applied is the confirmed route. */
 int count,selected,applied;
};
static struct RouteOptions rp_main;

#define rp_alt (rp_main.alt)
#define rp_count (rp_main.count)
#define rp_selected (rp_main.selected)
#define rp_applied (rp_main.applied)
#include "candidate_prediction.h"
/* Allocate the per-leg comparison data only while editing a multi-stop trip. */
static struct RouteOptions *rp_future;
static int rp_leg=-1,rp_update_pending,rp_frame_pending;
static u32 rp_draft_paths[TRIP_MAX_TARGETS];
static struct RouteOptions*rp_view(void){
 return rp_future&&rp_leg>trip.active_idx?&rp_future[rp_leg]:&rp_main;
}
static struct RouteAlt rp_cached[ROUTE_ALT_MAX];
static int rp_cached_count,rp_cached_head;
static s32 rp_cached_lat,rp_cached_lon;
static u32 rp_cached_revision;
static u8 rp_cached_avoid;
static int rp_active=0,rp_armed=0,rp_mode=RP_MODE_NONE,rp_reason=RP_REASON_NONE;
static u32 rp_countdown_end=0,rp_serial=0;
static int rp_drawer=RP_DRAWER_NONE,rp_drawer_last=RP_DRAWER_NONE;
static int rp_drawer_open=0,rp_drawer_focus=0,rp_drawer_from=0;
static int rp_trip_footer_focus=0;
/* rp_itinerary_edit: draft/recovery uses the same Trip drawer, without treating the draft as a routed leg. */
static int rp_idle_focus=0,rp_nearby_in_list=0;
static int rp_pick_mode=RP_PICK_NONE,rp_pick_return_route=0;
static int rp_sub=RP_SUB_NONE,rp_sub_last=RP_SUB_NONE,rp_sub_open=0,rp_sub_focus=0,rp_sub_from=0;
static int rp_confirm_remove=-1;
static int rp_sub_anchor_y=120,rp_sub_leg=0,rp_sub_place_idx=0,rp_sub_place_src=0;
static int rp_pin_valid=0;
static s32 rp_pin_lat=0,rp_pin_lon=0;
static u16 rp_alt_head[ROUTE_ALT_MAX];
static u8 rp_alt_on_route[ROUTE_ALT_MAX];
static s32 rp_alt_proj_lat[ROUTE_ALT_MAX],rp_alt_proj_lon[ROUTE_ALT_MAX];
static int rp_idle_zoom=-1,rp_manual_zoom=0;
static u32 rp_follow_at=0;
static int rp_sug_kind=RP_SUG_NONE,rp_sug_focus=1;
static u32 rp_sug_serial=0,rp_sug_cost_ds=0,rp_sug_dist_m=0;
static struct MobPoint rp_sug_point;
static char rp_sug_name[113];
static struct RpSugLeg rp_sug_leg[2];
static int rp_explore_from_hub=0,rp_explore_confirm=0,rp_explore_focus=0;
static char rp_explore_name[113];
static int rp_crosshair_from=0,rp_crosshair_to=0;
static u32 rp_entered_at,rp_drawer_at,rp_drawer_x_at,rp_sub_at,rp_crosshair_at;
static u32 rp_focus_at=0,rp_interaction_at=0;
static int rp_focus_from,rp_focus_group=0,rp_focus_old=0,rp_focus_cur=0;
static struct HudBox rp_drawer_rect_from,rp_drawer_rect_to;
static int rp_drawer_rect_seen=0;
static struct HudBox rp_dock_from,rp_dock_to;
static int rp_dock_seen=0;
static u32 rp_dock_at=0;
enum {
 RP_ENTER_MS=320, RP_DOCK_MS=240, RP_FOCUS_MS=100,
 RP_DRAWER_MS=280,
 RP_DRAWER_GLIDE_MS=220, RP_SUB_MS=200, RP_CROSSHAIR_MS=240,
 RP_PILL_H=27, RP_PILL_GAP=8, RP_PILL_PAD=10, RP_PILL_DIV=12,
 RP_PILL_POS_MS=320, RP_PILL_TEXT_MS=220, RP_PILL_SEGS=5
};
enum { RP_COL_WHITE=0, RP_COL_MUTED=1, RP_COL_CYAN=2, RP_COL_WARN=3, RP_COL_SUCCESS=4 };
struct RpPillSeg {
 char text[64];
 u8 face,col,flex,icon;
};
struct RpPillContent {
 int count;
 struct RpPillSeg seg[RP_PILL_SEGS];
};
struct RpPillAnim {
 int seen;
 struct HudBox from,target;
 struct RpPillContent cur,prev;
 u32 pos_at,text_at;
};
static struct RpPillAnim rp_pill;

static int rp_pill_content_eq(const struct RpPillContent*a,const struct RpPillContent*b){
 if(a->count!=b->count)return 0;
 for(int i=0;i<a->count;i++){
  if(a->seg[i].face!=b->seg[i].face||a->seg[i].col!=b->seg[i].col||
     a->seg[i].flex!=b->seg[i].flex||a->seg[i].icon!=b->seg[i].icon||!streq(a->seg[i].text,b->seg[i].text))return 0;
 }
 return 1;
}
static struct HudBox rp_pill_raw_pose(u32 now){
 struct HudBox a=rp_pill.from,b=rp_pill.target;
 int q=hud_ease(now-rp_pill.pos_at,RP_PILL_POS_MS);
 if(q==256)return b;
 return (struct HudBox){hud_lerp(a.x,b.x,q),hud_lerp(a.y,b.y,q),hud_lerp(a.w,b.w,q),hud_lerp(a.h,b.h,q),hud_lerp(a.a,b.a,q)};
}
static void rp_prepare(u32 now);

static int rp_drawer_progress(u32 now){
 return hud_lerp(rp_drawer_from,rp_drawer_open?256:0,hud_ease(now-rp_drawer_at,RP_DRAWER_MS));
}
static int rp_sub_progress(u32 now){
 return hud_lerp(rp_sub_from,rp_sub_open?256:0,hud_ease(now-rp_sub_at,RP_SUB_MS));
}
static int rp_crosshair_alpha(u32 now){
 int q=hud_ease(now-rp_crosshair_at,RP_CROSSHAIR_MS);
 return q==256?rp_crosshair_to:hud_lerp(rp_crosshair_from,rp_crosshair_to,q);
}
static void rp_set_crosshair(int visible,u32 now){
 int to=visible?256:0;
 if(to==rp_crosshair_to)return;
 rp_crosshair_from=rp_crosshair_alpha(now);
 rp_crosshair_to=to;
 rp_crosshair_at=now;
}
static void rp_set_sub(int kind,int open,u32 now){
 if(open){rp_sub=rp_sub_last=kind;rp_sub_focus=kind==RP_SUB_CANCEL?1:0;}
 else if(!rp_sub_open)return;
 rp_sub_from=rp_sub_progress(now);
 rp_sub_open=open?1:0;
 if(!open)rp_sub=RP_SUB_NONE;
 rp_sub_at=now;
 rp_serial++;
}
static void rp_set_drawer_kind(int kind,int open,u32 now){
 if(!open){
  rp_set_sub(RP_SUB_NONE,0,now);
  if(!rp_drawer_open)return;
  rp_drawer_from=rp_drawer_progress(now);
  rp_drawer_open=0;
  rp_drawer=RP_DRAWER_NONE;
  rp_drawer_at=now;
  rp_pin_valid=0;
  rp_prepare(now);
  rp_serial++;
  return;
 }
 int was_open=rp_drawer_open;
 rp_set_sub(RP_SUB_NONE,0,now);
 rp_drawer=rp_drawer_last=kind;
 if(!was_open){
  rp_drawer_from=rp_drawer_progress(now);
  rp_drawer_open=1;
  rp_drawer_at=now;
  rp_drawer_rect_seen=0;
 }
 rp_drawer_focus=0;
 rp_prepare(now);
 rp_serial++;
}

/* Selection highlights are immediate; transition animations follow separately. */
static int rp_focus_animating(u32 now){
 (void)now;
 return 0;
}
static int rp_overlay_animating(u32 now){
 if(!rp_active)return 0;
 if(rp_focus_animating(now))return 1;
 if(now-rp_entered_at<RP_ENTER_MS||(s32)(menu_presented_at-rp_entered_at)<RP_ENTER_MS)return 1;
 if(rp_dock_seen&&!hud_box_eq(rp_dock_from,rp_dock_to)){
  u32 ddur=RP_DOCK_MS;
  if(now-rp_dock_at<ddur||(s32)(menu_presented_at-rp_dock_at)<(s32)ddur)return 1;
 }
 if(rp_drawer_from!=(rp_drawer_open?256:0)&&
    (now-rp_drawer_at<RP_DRAWER_MS||(s32)(menu_presented_at-rp_drawer_at)<RP_DRAWER_MS))return 1;
 if(rp_drawer_rect_seen&&!hud_box_eq(rp_drawer_rect_from,rp_drawer_rect_to)&&
    (now-rp_drawer_x_at<RP_DRAWER_GLIDE_MS||(s32)(menu_presented_at-rp_drawer_x_at)<RP_DRAWER_GLIDE_MS))return 1;
 if(rp_sub_from!=(rp_sub_open?256:0)&&
    (now-rp_sub_at<RP_SUB_MS||(s32)(menu_presented_at-rp_sub_at)<RP_SUB_MS))return 1;
 if(rp_crosshair_from!=rp_crosshair_to&&
    (now-rp_crosshair_at<RP_CROSSHAIR_MS||(s32)(menu_presented_at-rp_crosshair_at)<RP_CROSSHAIR_MS))return 1;
 if(rp_pill.seen){
  if(!hud_box_eq(rp_pill.from,rp_pill.target)&&
     (now-rp_pill.pos_at<RP_PILL_POS_MS||(s32)(menu_presented_at-rp_pill.pos_at)<RP_PILL_POS_MS))return 1;
  if(!rp_pill_content_eq(&rp_pill.prev,&rp_pill.cur)&&
     (now-rp_pill.text_at<RP_PILL_TEXT_MS||(s32)(menu_presented_at-rp_pill.text_at)<RP_PILL_TEXT_MS))return 1;
 }
 return 0;
}
static int rp_focus_zone=RP_ZONE_ROUTES,rp_action_focus=RP_ACT_START;
static int rp_recalc=0;
/* Slot zero already holds the just-sampled driving line. Keep only its
 * stroke alive while refreshing alternatives for this same destination. */
static int rp_refresh_trace;
static int rp_countdown_active=0;
static int rp_armed_from_phone=0;
static struct TripState rp_prev_trip;


static u32 rp_arc_set[RP_ARC_SET_CAP];

static void rp_arc_set_clear(void){
 for(u32 i=0;i<RP_ARC_SET_CAP;i++)rp_arc_set[i]=ROUTE_NOARC;
}
static void rp_arc_set_add(u32 arc){
 if(arc==ROUTE_NOARC)return;
 u32 slot=(arc*2654435761u)&RP_ARC_SET_MASK;
 for(u32 i=0;i<32u;i++){
  u32 idx=(slot+i)&RP_ARC_SET_MASK;
  if(rp_arc_set[idx]==arc)return;
  if(rp_arc_set[idx]==ROUTE_NOARC){rp_arc_set[idx]=arc;return;}
 }
}
static int rp_arc_set_has(u32 arc){
 if(arc==ROUTE_NOARC)return 0;
 u32 slot=(arc*2654435761u)&RP_ARC_SET_MASK;
 for(u32 i=0;i<32u;i++){
  u32 idx=(slot+i)&RP_ARC_SET_MASK;
  if(rp_arc_set[idx]==arc)return 1;
  if(rp_arc_set[idx]==ROUTE_NOARC)return 0;
 }
 return 0;
}

static void rp_clear_state(void){
 rp_point_preview.valid=0;
 rp_refresh_trace=0;
 rp_active=0;rp_armed=0;rp_mode=RP_MODE_NONE;rp_recalc=0;
 rp_drawer=rp_drawer_last=RP_DRAWER_NONE;rp_drawer_open=0;rp_drawer_focus=0;rp_drawer_from=0;
 rp_drawer_rect_seen=0;rp_dock_seen=0;
 rp_sub=rp_sub_last=RP_SUB_NONE;rp_sub_open=0;rp_sub_focus=0;rp_sub_from=0;rp_confirm_remove=-1;
 rp_trip_footer_focus=0;rp_itinerary_edit=0;rp_idle_focus=0;rp_nearby_in_list=0;
 rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;
 rp_pin_valid=0;rp_pin_lat=0;rp_pin_lon=0;
 memzero(rp_alt_head,sizeof(rp_alt_head));
 memzero(rp_alt_on_route,sizeof(rp_alt_on_route));
 memzero(rp_alt_proj_lat,sizeof(rp_alt_proj_lat));
 memzero(rp_alt_proj_lon,sizeof(rp_alt_proj_lon));
 rp_idle_zoom=-1;rp_manual_zoom=0;rp_follow_at=0;
 rp_sug_kind=RP_SUG_NONE;rp_sug_focus=1;rp_sug_serial=0;rp_sug_cost_ds=0;rp_sug_dist_m=0;
 memzero(&rp_sug_point,sizeof(rp_sug_point));rp_sug_name[0]=0;
 memzero(rp_sug_leg,sizeof(rp_sug_leg));
 rp_explore_from_hub=0;rp_explore_confirm=0;rp_explore_focus=0;rp_explore_name[0]=0;
 rp_crosshair_from=rp_crosshair_to=0;
 rp_focus_zone=RP_ZONE_ROUTES;rp_action_focus=RP_ACT_START;
 rp_focus_at=rp_interaction_at=0;rp_focus_group=rp_focus_old=rp_focus_cur=0;
 rp_countdown_active=0;rp_count=0;rp_selected=0;rp_applied=0;rp_reason=RP_REASON_NONE;
 rp_armed_from_phone=0;rp_leg=-1;rp_update_pending=rp_frame_pending=0;
 if(rp_future)s_munmap(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 rp_future=0;
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 memzero(&rp_pill,sizeof(rp_pill));
 rp_serial++;
}
static void rp_arm(int reason,int from_phone){
 if(!reason){rp_armed=0;return;}
 rp_armed=1;rp_reason=reason;rp_armed_from_phone=from_phone?1:0;
}
static void rp_restore_manual(void){
 trip_retry_clear();
 if(trip_preview_replaced_route){
  trip=rp_prev_trip;
  if(trip.active&&!trip.paused)trip_schedule_route();
  else route_cancel();
 }
 trip_manual_preview=TRIP_PREVIEW_NONE;
 trip_preview_replaced_route=0;
}
static void rp_close(void){
 if(trip_manual_preview||trip_start_calculating){
  rp_restore_manual();
  trip_start_calculating=0;
  trip_discard_draft();
 }
 rp_clear_state();
 render_background_dirty=1;
}

/* Downsample active route_lat/lon[route_head..route_n-1] into rp_alt[0]. */
static void rp_fill_primary(u32 now){
 struct RouteAlt*a=&rp_alt[0];
 int n=route_n-route_head;
 if(n<2)return;
 a->meet_node=route_meet;
 a->ch_cost=route_best;
 a->dist_m=route_result_m;
 a->avoid_soft=(u8)(route_query_avoid_soft?1u:0u);
 rp_arc_set_clear();
 u8 fl=0u;
 struct RoutePathKey path={0,ROUTE_NOARC};
 u32 prev_arc=ROUTE_NOARC;
 for(int i=route_head+1;i<route_n;i++){
  u32 aid=route_seg_arc[i];
  if(aid!=ROUTE_NOARC&&aid!=prev_arc&&(route_seg_m[i]>0u||route_seg_cost[i]>0u)){
   prev_arc=aid;
   rp_arc_set_add(aid);
   route_path_key_add(&path,aid);
   struct CprBase b;
   if(route_read_base(aid,&b)){
    fl|=(u8)(b.flags&CPR_ARC_AVOID_MASK);
    if(b.cls==1)fl|=CPR_ARC_HAS_MWAY;
   }
  }
 }
 a->flags_used=fl;a->path_key=path.hash;
 struct RpEstimate e={mob_time(now),0,0};
 rp_point_begin(&e,now,route_result_cost);
 for(int i=route_head+1;i<route_n;){
  int start=i-1;u32 arc=route_seg_arc[i],phys=route_seg_phys[i],base=0;
  do{base=sat_add32(base,route_seg_cost[i++]);}while(i<route_n&&route_seg_arc[i]==arc&&route_seg_phys[i]==phys);
  rp_estimate_arc_at(&e,arc,base,1,route_lat[start],route_lon[start]);
 }
 if(!e.eta)e.eta=route_result_cost;
 rp_estimate_finish(a,&e,now);
 rp_point_finish(a,&e,route_result_cost);
 int out_n=0;
 if(n<=ROUTE_ALT_PTS){
  for(int i=route_head;i<route_n;i++){a->pt_lat[out_n]=route_lat[i];a->pt_lon[out_n]=route_lon[i];out_n++;}
 }else{
  u32 total=route_result_m?route_result_m:(u32)n;
  u32 step=udiv32(total,(u32)(ROUTE_ALT_PTS-1));
  if(step<1u)step=1u;
  u32 acc=0u,next=0u;
  for(int i=route_head;i<route_n&&out_n<ROUTE_ALT_PTS-1;i++){
   if(i>route_head)acc=sat_add32(acc,route_seg_m[i]?route_seg_m[i]:1u);
   if(i==route_head||acc>=next){
    a->pt_lat[out_n]=route_lat[i];a->pt_lon[out_n]=route_lon[i];out_n++;
    next=sat_add32(acc,step);
   }
  }
  a->pt_lat[out_n]=route_lat[route_n-1];a->pt_lon[out_n]=route_lon[route_n-1];out_n++;
 }
 a->pt_n=(u16)out_n;
 rp_count=1;rp_selected=0;
}

/* Lightweight CH plateau expansion continuing past optimal route_best up to
 * limit_cost (at most RP_PLATEAU_MAX_EXP pops) to populate valid via-nodes. */
static int ch_expand_one_plateau(u32 limit_cost){
 u32 mf=ch_heap_min(0),mb=ch_heap_min(1);
 if(mf>=limit_cost&&mb>=limit_cost)return 2;
 if(mf==ROUTE_INF&&mb==ROUTE_INF)return 2;
 int dir=(mf>mb);
 struct ChState*s=ch_heap_pop(dir);if(!s)return 2;
 if(dir?s->sb:s->sf)return 1;
 if(dir)s->sb=1;else s->sf=1;
 u32 du=dir?s->db:s->df;
 if(du>=limit_cost)return 1;
 int legacy_mway=route_query_avoid_mask&&!(rh.flags&CPR_HDR_AVOID_FLAGS)&&(route_query_avoid_mask&CPR_ARC_HAS_MWAY);
 if(qadjmode==7&&!legacy_mway){
  if(!ch_qad7_ensure_off(s))return 0;
  u16 fc=0,rc=0;struct QAdj7Entry*f=0,*r=0;
  if(!qadj7_read_block_off(s->qoff,&fc,&rc,&f,&r))return 0;
  if(!route_query_avoid_mask&&ch_qad7_stall(dir,du,f,fc,r,rc))return 1;
  u32 cnt=dir?rc:fc;if(!cnt)return 1;
  struct QAdj7Entry*qe=dir?r:f;
  for(u32 j=0;j<cnt;j++){
   u32 v=qe[j].other,aid=qe[j].arc,off=qe[j].next_off;
   if(v>=rh.nodes||aid>=rh.ch_arcs||off>=qh7_query.data_bytes)return 0;
   u32 ecost=qe[j].cost;
   if(route_query_avoid_mask){
    int hit=ch_arc_avoid_hit_q7(aid);
    if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}
   }
   struct ChState*t=ch_state(v,1);if(!t)return 0;
   if(t->qoff==ROUTE_NOARC)t->qoff=off;
   u32 nd=sat_add32(du,ecost);
   if(nd>=limit_cost)continue;
   u32*dist=dir?&t->db:&t->df;
   if(nd<*dist){*dist=nd;if(dir)t->pb=aid;else t->pf=aid;if(!ch_heap_insert(dir,t))return 0;}
  }
  return 1;
 }
 struct CprNode n;if(!route_read_node(s->node,&n))return 0;
 u32 first=dir?n.upr_first:n.upf_first,cnt=dir?n.upr_count:n.upf_count;
 for(u32 i=0;i<cnt;i++){
  u32 aid;if(!route_read_upref(dir,first+i,&aid))return 0;
  struct CprArc a;if(!route_read_arc(aid,&a))return 0;
  u32 ecost=a.cost;
  if(route_query_avoid_mask){
   int hit=ch_arc_avoid_hit_cpr(&a);
   if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}
  }
  u32 v=dir?a.from:a.to;
  struct ChState*t=ch_state(v,1);if(!t)return 0;
  u32 nd=sat_add32(du,ecost);
  if(nd>=limit_cost)continue;
  u32*dist=dir?&t->db:&t->df;
  if(nd<*dist){*dist=nd;if(dir)t->pb=aid;else t->pf=aid;if(!ch_heap_insert(dir,t))return 0;}
 }
 return 1;
}

/* Trace & evaluate one plateau candidate (vertex meet if mid_arc==ROUTE_NOARC,
 * or edge meet meet_f --mid_arc--> meet_b) into out; returns 1 if valid,
 * loop-free, and >= 25% distinct from already-accepted routes in rp_arc_set[]. */
static void rp_sample_point(struct RouteAlt*a,int*count,u32*step,s32 lat,s32 lon){
 if(*count>=ROUTE_ALT_PTS-1){
  int n=1;
  for(int i=2;i<*count;i+=2){
   a->pt_lat[n]=a->pt_lat[i];a->pt_lon[n]=a->pt_lon[i];n++;
  }
  *count=n;*step=sat_add32(*step,*step);
 }
 a->pt_lat[*count]=lat;a->pt_lon[*count]=lon;(*count)++;
}

static int rp_eval_candidate_ex(u32 meet_f,u32 mid_arc,u32 meet_b,u32 total_cost,struct RouteAlt*out,u32 now,u32 primary_m,int draw_geometry,int relaxed){
 static u32 fw_arcs[256],bw_arcs[256],seen_nodes[512];
 int nf=0,nb=0,ns=0;
 int use_q7=ch_use_qadj7();
 u32 u=meet_f;
 seen_nodes[ns++]=u;
 while(nf<256){
  struct ChState*s=ch_state(u,0);if(!s)return 0;
  if(s->pf==ROUTE_NOARC)break;
  u32 fr=0;
  if(use_q7){
   struct QRec7 q;if(!qadj7_read_qrec(s->pf,&q))return 0;fr=q.from;
  }else{
   struct CprArc a;if(!route_read_arc(s->pf,&a))return 0;fr=a.from;
  }
  for(int k=0;k<ns;k++)if(seen_nodes[k]==fr)return 0; /* reject cycle */
  if(ns<512)seen_nodes[ns++]=fr;
  fw_arcs[nf++]=s->pf;u=fr;
 }
 if(nf>=256)return 0;
 const struct ChState*start_state=ch_state(u,0);
 const struct RouteSnapCandidate*start=(start_state->seed_flags&1u)?&route_start_twin:&route_start_snap;
 if(mid_arc!=ROUTE_NOARC){
  for(int k=0;k<ns;k++)if(seen_nodes[k]==meet_b)return 0;
  if(ns<512)seen_nodes[ns++]=meet_b;
  bw_arcs[nb++]=mid_arc;
  u=meet_b;
 }else{
  u=meet_f;
 }
 while(nb<256){
  struct ChState*s=ch_state(u,0);if(!s)return 0;
  if(s->pb==ROUTE_NOARC)break;
  u32 to=0;
  if(use_q7){
   struct QRec7 q;if(!qadj7_read_qrec(s->pb,&q))return 0;to=qrec7_to(&q);
  }else{
   struct CprArc a;if(!route_read_arc(s->pb,&a))return 0;to=a.to;
  }
  for(int k=0;k<ns;k++)if(seen_nodes[k]==to)return 0; /* reject cycle */
  if(ns<512)seen_nodes[ns++]=to;
  bw_arcs[nb++]=s->pb;u=to;
 }
 if(nb>=256||nf+nb<1)return 0;
 const struct ChState*dest_state=ch_state(u,0);
 const struct RouteSnapCandidate*dest=(dest_state->seed_flags&2u)?&route_dest_twin:&route_dest_cand[route_dest_idx];
 struct RpEstimate e={mob_time(now),0,0};
 if(draw_geometry)rp_point_begin(&e,now,total_cost);
 struct RoutePathKey path={0,ROUTE_NOARC};
 route_path_key_add(&path,start->arc);
 rp_estimate_arc_at(&e,start->arc,start->extra,1,start->snap_lat,start->snap_lon);

 /* Iteratively unpack CH arcs to measure shared cost, total metres, avoid
  * flags, and collect up to ROUTE_ALT_PTS preview vertices. */
 static u32 stk[512],base_ids[2048];
 int nb_ids=0,sp=0;
 u32 shared_cost=0u,all_cost=0u,total_m=0u;
 u8 fl=0u;
 s32 prev_la=start->snap_lat,prev_lo=start->snap_lon;
 memzero(out,sizeof(*out));
 out->pt_lat[0]=prev_la;out->pt_lon[0]=prev_lo;int pn=1;

 /* Push CH arcs in forward order (reverse of fw_arcs, then bw_arcs). */
 u32 step_m=primary_m>2000u?udiv32(primary_m,(u32)(ROUTE_ALT_PTS-8)):10u;
 if(step_m<10u)step_m=10u;
 u32 since_pt=0u;
 for(int pass=0;pass<2;pass++){
  int count=pass==0?nf:nb;
  for(int idx=0;idx<count;idx++){
   u32 root=pass==0?fw_arcs[nf-1-idx]:bw_arcs[idx];
   stk[sp++]=root;
   while(sp>0){
    u32 x=stk[--sp];
    if(use_q7){
     struct QRec7 q;if(!qadj7_read_qrec(x,&q))return 0;
     if(qrec7_flags(&q)&CPR_ARC_SHORTCUT){
      if(sp+2>512)return 0;
      stk[sp++]=q.right_geom;stk[sp++]=q.left;continue;
     }
     u32 bid=q.left;if(bid>=rh.base_edges)return 0;
     u32 c=q.cost;rp_estimate_arc(&e,bid,c);all_cost=sat_add32(all_cost,c);
     if(rp_arc_set_has(bid))shared_cost=sat_add32(shared_cost,c);
     if(nb_ids<2048)base_ids[nb_ids++]=bid;
     route_path_key_add(&path,bid);
     fl|=(u8)(qrec7_base_flags(&q)&CPR_ARC_AVOID_MASK);
     if(qrec7_base_cls(&q)==1)fl|=CPR_ARC_HAS_MWAY;
     u16 gc=qrec7_geom_count(&q);
     if(draw_geometry&&gc>=2){
      u32 rev=(qrec7_base_flags(&q)&CPR_ARC_GEOM_REVERSED)?1u:0u;
      for(u16 gi=1;gi<gc;gi++){
       u32 raw=rev?(u32)(gc-1u-gi):(u32)gi;
       struct CprPoint p;u32 qf,qr;u16 mf,mr;
       if(qadj7_packet_point(&q,raw,&p,&qf,&qr,&mf,&mr)){
        u32 dm=geo_seg_m(prev_la,prev_lo,p.lat,p.lon);
        total_m=sat_add32(total_m,dm);since_pt=sat_add32(since_pt,dm);
        if(since_pt>=step_m){rp_sample_point(out,&pn,&step_m,p.lat,p.lon);since_pt=0u;}
        prev_la=p.lat;prev_lo=p.lon;
       }
      }
     }
    }else{
     struct CprArc a;if(!route_read_arc(x,&a))return 0;
     if(a.flags&CPR_ARC_SHORTCUT){
      if(sp+2>512)return 0;
      stk[sp++]=a.right;stk[sp++]=a.left;continue;
     }
     u32 bid=a.left;if(bid>=rh.base_edges)return 0;
     struct CprBase b;if(!route_read_base(bid,&b))return 0;
     u32 c=a.cost;rp_estimate_arc(&e,bid,c);all_cost=sat_add32(all_cost,c);
     if(rp_arc_set_has(bid))shared_cost=sat_add32(shared_cost,c);
     if(nb_ids<2048)base_ids[nb_ids++]=bid;
     route_path_key_add(&path,bid);
     fl|=(u8)(b.flags&CPR_ARC_AVOID_MASK);
     if(b.cls==1)fl|=CPR_ARC_HAS_MWAY;
     if(draw_geometry&&b.geom_count>=2){
      for(u16 gi=1;gi<b.geom_count;gi++){
       struct CprPoint p;
       if(route_base_point(&b,gi,&p)){
        u32 dm=geo_seg_m(prev_la,prev_lo,p.lat,p.lon);
        total_m=sat_add32(total_m,dm);since_pt=sat_add32(since_pt,dm);
        if(since_pt>=step_m){rp_sample_point(out,&pn,&step_m,p.lat,p.lon);since_pt=0u;}
        prev_la=p.lat;prev_lo=p.lon;
       }
      }
     }
    }
   }
  }
 }
 if(!all_cost)return 0;
 /* Require >= 25% distinct road time normally, or >= 12.5% on fallback pass to fill 3 options. */
 u32 min_diff=relaxed?(all_cost>>3):(all_cost>>2);
 if(min_diff<1u)min_diff=1u;
 if(shared_cost>all_cost-min_diff)return 0;
 /* Reject absurdly circuitous routes (> 1.5x normal, > 1.75x on fallback pass). */
 u32 max_m=relaxed?sat_add32(primary_m,(primary_m*3u)>>2):sat_add32(primary_m,primary_m>>1);
 if(draw_geometry&&primary_m>500u&&total_m>max_m)return 0;
 rp_estimate_arc(&e,dest->arc,dest->extra);
 rp_estimate_finish(out,&e,now);
 rp_point_finish(out,&e,total_cost);
 if(!draw_geometry)return 1;
 s32 dla=dest->snap_lat,dlo=dest->snap_lon;
 total_m=sat_add32(total_m,geo_seg_m(prev_la,prev_lo,dla,dlo));
 if(pn<ROUTE_ALT_PTS){out->pt_lat[pn]=dla;out->pt_lon[pn]=dlo;pn++;}
 else{out->pt_lat[ROUTE_ALT_PTS-1]=dla;out->pt_lon[ROUTE_ALT_PTS-1]=dlo;pn=ROUTE_ALT_PTS;}
 out->pt_n=(u16)pn;
 out->meet_node=meet_f;
 out->ch_cost=total_cost;
 out->dist_m=total_m?total_m:primary_m;
 route_path_key_add(&path,dest->arc);out->path_key=path.hash;
 out->flags_used=fl;
 out->avoid_soft=(u8)(route_query_avoid_soft?1u:0u);
 out->start_twin=(u8)(start==&route_start_twin);
 out->dest_twin=(u8)(dest==&route_dest_twin);
 for(int i=nf-1;i>=0;i--)out->arcs[out->arc_n++]=fw_arcs[i];
 for(int i=0;i<nb;i++)out->arcs[out->arc_n++]=bw_arcs[i];
 for(int i=0;i<nb_ids;i++)rp_arc_set_add(base_ids[i]);
 return 1;
}

struct RpCand { u32 mf,ma,mb,cost,rank; };
static void rp_cand_push(struct RpCand*cands,int*nc,int cap,u32 mf,u32 ma,u32 mb,u32 cost){
 for(int i=0;i<*nc;i++)if(cands[i].mf==mf&&cands[i].ma==ma&&cands[i].mb==mb)return;
 int at=*nc;
 while(at>0&&cost<cands[at-1].cost)at--;
 if(at>=cap)return;
 if(*nc<cap)(*nc)++;
 for(int j=*nc-1;j>at;j--)cands[j]=cands[j-1];
 cands[at]=(struct RpCand){mf,ma,mb,cost};
}

static int rp_path_exists(const struct RouteOptions*options,u32 key){
 if(!key)return 0;
 for(int i=0;i<options->count;i++)if(options->alt[i].path_key==key)return 1;
 return 0;
}

static void rp_collect_candidates(struct RpCand*cands,int*nc,int cap,u32 limit,u32 max_edge_scan){
 int use_q7=ch_use_qadj7();
 u32 edge_scan=0u;
 for(u32 i=0;i<chst_n;i++){
  struct ChState*s=&chst[i];
  if(s->df!=ROUTE_INF&&s->db!=ROUTE_INF&&s->node!=route_meet){
   u32 tot=sat_add32(s->df,s->db);
   if(tot<=limit&&tot>=route_best)rp_cand_push(cands,nc,cap,s->node,ROUTE_NOARC,s->node,tot);
  }
  if(edge_scan>=max_edge_scan)continue;
  if(s->df>=limit&&s->db>=limit)continue;
  edge_scan++;
  if(use_q7){
   if(!ch_qad7_ensure_off(s))continue;
   u16 fc=0,rc=0;struct QAdj7Entry*f=0,*r=0;
   if(!qadj7_read_block_off(s->qoff,&fc,&rc,&f,&r))continue;
   if(s->df<limit){
    for(u32 j=0;j<fc;j++){
     u32 v=f[j].other,aid=f[j].arc,ecost=f[j].cost;
     if(route_query_avoid_mask){int hit=ch_arc_avoid_hit_q7(aid);if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}}
     struct ChState*t=ch_state(v,0);
     if(!t||t->db==ROUTE_INF)continue;
     u32 tot=sat_add32(sat_add32(s->df,ecost),t->db);
     if(tot<=limit&&tot>=route_best)rp_cand_push(cands,nc,cap,s->node,aid,v,tot);
    }
   }
   if(s->db<limit){
    for(u32 j=0;j<rc;j++){
     u32 u=r[j].other,aid=r[j].arc,ecost=r[j].cost;
     if(route_query_avoid_mask){int hit=ch_arc_avoid_hit_q7(aid);if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}}
     struct ChState*t=ch_state(u,0);
     if(!t||t->df==ROUTE_INF)continue;
     u32 tot=sat_add32(sat_add32(t->df,ecost),s->db);
     if(tot<=limit&&tot>=route_best)rp_cand_push(cands,nc,cap,u,aid,s->node,tot);
    }
   }
  }else{
   struct CprNode n;if(!route_read_node(s->node,&n))continue;
   if(s->df<limit){
    for(u32 j=0;j<n.upf_count;j++){
     u32 aid;struct CprArc a;
     if(!route_read_upref(0,n.upf_first+j,&aid)||!route_read_arc(aid,&a))continue;
     u32 ecost=a.cost;
     if(route_query_avoid_mask){int hit=ch_arc_avoid_hit_cpr(&a);if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}}
     struct ChState*t=ch_state(a.to,0);
     if(!t||t->db==ROUTE_INF)continue;
     u32 tot=sat_add32(sat_add32(s->df,ecost),t->db);
     if(tot<=limit&&tot>=route_best)rp_cand_push(cands,nc,cap,s->node,aid,a.to,tot);
    }
   }
   if(s->db<limit){
    for(u32 j=0;j<n.upr_count;j++){
     u32 aid;struct CprArc a;
     if(!route_read_upref(1,n.upr_first+j,&aid)||!route_read_arc(aid,&a))continue;
     u32 ecost=a.cost;
     if(route_query_avoid_mask){int hit=ch_arc_avoid_hit_cpr(&a);if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}}
     struct ChState*t=ch_state(a.from,0);
     if(!t||t->df==ROUTE_INF)continue;
     u32 tot=sat_add32(sat_add32(t->df,ecost),s->db);
     if(tot<=limit&&tot>=route_best)rp_cand_push(cands,nc,cap,a.from,aid,s->node,tot);
    }
   }
  }
 }
}

static void rp_extract_candidates(struct RouteOptions*options,u32 now){
 if(!chst||!chst_n||route_best==ROUTE_INF||options->alt[0].pt_n<2)return;
 u32 primary_m=options->alt[0].dist_m;
 static struct RpCand cands[96];
 static struct RouteAlt cand;
 for(int pass=0;pass<2&&options->count<ROUTE_ALT_MAX;pass++){
  u32 extra=pass==0?((route_best*35u)/100u):((route_best*60u)/100u);
  u32 min_extra=pass==0?1800u:3600u,max_extra=pass==0?24000u:36000u;
  if(extra<min_extra)extra=min_extra;
  if(extra>max_extra)extra=max_extra;
  u32 limit=sat_add32(route_best,extra);
  u32 max_exp=pass==0?RP_PLATEAU_MAX_EXP:600u;
  for(u32 i=0;i<max_exp;i++){
   int r=ch_expand_one_plateau(limit);
   if(r!=1)break;
  }
  int nc=0;
  rp_collect_candidates(cands,&nc,96,limit,1024u);
  if(ni_history_enabled()){
   /* Rank viable paths before spending SD I/O on their preview geometry. */
   int ranked=0;
   for(int i=0;i<nc;i++){
    struct RpCand c=cands[i];
    if(!rp_eval_candidate_ex(c.mf,c.ma,c.mb,c.cost,&cand,now,primary_m,0,pass))continue;
    c.rank=cand.rank_ds;
    int at=ranked++;
    while(at>0&&c.rank<cands[at-1].rank){cands[at]=cands[at-1];at--;}
    cands[at]=c;
   }
   nc=ranked;
  }
  for(int i=0;i<nc&&options->count<ROUTE_ALT_MAX;i++){
   if(rp_eval_candidate_ex(cands[i].mf,cands[i].ma,cands[i].mb,cands[i].cost,&cand,now,primary_m,1,pass)){
    if(rp_path_exists(options,cand.path_key))continue;
    options->alt[options->count]=cand;
    if(cand.rank_ds<options->alt[options->selected].rank_ds)options->selected=options->count;
    options->count++;
   }
  }
 }
}

static void rp_extract_alternatives(u32 now){
 rp_wx_running=1;rp_wx_budget=PW_CAP;rp_wx_generation=pr_wx_generation;rp_wx_now=now;
 rp_count=rp_selected=0;
 memzero(&rp_alt[0],sizeof(rp_alt[0]));
 rp_fill_primary(now);
 if(rp_count&&chst&&route_build_nb<=RP_PATH_ARCS){
  struct RouteAlt*a=&rp_alt[0];
  a->arc_n=(u16)route_build_nb;
  a->start_twin=(u8)route_start_used_twin;a->dest_twin=(u8)route_dest_used_twin;
  for(int i=0;i<route_build_nb;i++)a->arcs[i]=ch_arc_path[i];
 }
 if(rp_count)rp_extract_candidates(&rp_main,now);
 (void)rp_preview_capture(hud_now_ms());
 if(pref.debug&&ni_history_enabled()){
  int choice=rp_point_choice(&rp_main);if(choice>=0){
   int weather=rp_point_use_weather(&rp_main);
   char b[220];copystr(b,sizeof(b),"PE ROUTE POINT v1 primary_ds=");append_int(b,sizeof(b),(int)rp_point_cost(&rp_alt[0],weather));appendstr(b,sizeof(b)," candidate_ds=");append_int(b,sizeof(b),(int)rp_point_cost(&rp_alt[choice],weather));appendstr(b,sizeof(b)," alternative=");append_int(b,sizeof(b),choice!=0);appendstr(b,sizeof(b)," weather=");append_int(b,sizeof(b),weather);appendstr(b,sizeof(b)," wx_work=");append_int(b,sizeof(b),PW_CAP-rp_wx_budget);debug_log(STATE_LOG,b);
  }
 }
 rp_wx_running=0;
}

static int rp_find_path(const struct RouteOptions*options,u32 path){
 if(path)for(int i=0;i<options->count;i++)if(options->alt[i].path_key==path)return i;
 return -1;
}

static int rp_requested_leg(void){
 if(!rp_active||rp_recalc||!rp_future)return -1;
 if(rp_leg>trip.active_idx&&!rp_future[rp_leg].count&&tp_local_leg(rp_leg)&&
    trip_legs[rp_leg].status<TLEG_UNREACHABLE)return rp_leg;
 for(int i=trip.active_idx+1;i<trip.count;i++){
  if(rp_draft_paths[i]&&!rp_future[i].count&&tp_local_leg(i)&&trip_legs[i].status<TLEG_UNREACHABLE)return i;
 }
 return -1;
}

static struct RpEstimate rp_future_eta;
static struct RoutePathKey rp_future_path;
static u8 rp_future_flags;

static void rp_future_scan_begin(u32 now){
 rp_future_eta=(struct RpEstimate){mob_time(now),0,0};
 rp_future_path=(struct RoutePathKey){0,ROUTE_NOARC};
 rp_future_flags=0;
 rp_arc_set_clear();
}
static void rp_future_scan_road(u32 arc,u32 phys,u32 cost){
 (void)phys;
 rp_arc_set_add(arc);route_path_key_add(&rp_future_path,arc);
 rp_estimate_arc(&rp_future_eta,arc,cost);
 if(arc!=ROUTE_NOARC){
  struct CprBase b;
  if(route_read_base(arc,&b)){
   rp_future_flags|=(u8)(b.flags&CPR_ARC_AVOID_MASK);
   if(b.cls==1)rp_future_flags|=CPR_ARC_HAS_MWAY;
  }
 }
}

static void rp_fill_future_primary(struct RouteOptions*options,int leg){
 const struct TripLeg*l=&trip_legs[leg];
 options->count=1;options->selected=options->applied=0;
 struct RouteAlt*a=&options->alt[0];
 memzero(a,sizeof(*a));
 a->cost_ds=a->rank_ds=l->cost_ds;a->dist_m=l->dist_m;
 if(l->pt_n<2){
  a->pt_n=2;
  a->pt_lat[0]=l->from_lat;a->pt_lon[0]=l->from_lon;
  a->pt_lat[1]=l->to_lat;a->pt_lon[1]=l->to_lon;
  return;
 }
 a->pt_n=l->pt_n<ROUTE_ALT_PTS?l->pt_n:ROUTE_ALT_PTS;
 for(int i=0;i<a->pt_n;i++){
  u32 off=l->pt_off+udiv32((u32)i*(l->pt_n-1u),a->pt_n-1u);
  a->pt_lat[i]=trip_future_lat[off];a->pt_lon[i]=trip_future_lon[off];
 }
}

static void rp_publish_future(int leg,const struct RouteAlt*a){
 struct TripLeg*l=&trip_legs[leg];
 if(!a->pt_n)return;
 l->pt_n=0;trip_plan_compact();
 if((u32)trip_future_used+a->pt_n>TRIP_FUTURE_MAX_PTS)return;
 l->pt_off=trip_future_used;l->pt_n=a->pt_n;
 l->cost_ds=a->cost_ds;l->dist_m=a->dist_m;
 for(int i=0;i<a->pt_n;i++){
  trip_future_lat[trip_future_used]=a->pt_lat[i];
  trip_future_lon[trip_future_used++]=a->pt_lon[i];
 }
}

static void rp_future_options(int leg,int start_twin,int dest_twin,u32 now){
 static struct RouteOptions scratch;
 struct RouteOptions*options=rp_active&&rp_future?&rp_future[leg]:&scratch;
 rp_fill_future_primary(options,leg);
 struct RouteAlt*a=&options->alt[0];
 a->flags_used=rp_future_flags;a->path_key=rp_future_path.hash;
 a->avoid_soft=route_query_avoid_soft;a->start_twin=(u8)start_twin;a->dest_twin=(u8)dest_twin;
 rp_estimate_finish(a,&rp_future_eta,now);
 rp_extract_candidates(options,now);
 int saved=rp_find_path(options,trip_leg_choice(leg));
 int best=saved>=0?saved:options->selected;
 if(best>0)rp_publish_future(leg,&options->alt[best]);
 options->applied=best;
 int draft=rp_find_path(options,rp_draft_paths[leg]);
 if(draft>=0)options->selected=draft;
 else options->selected=best;
 if(rp_future&&leg==rp_leg){
  rp_frame_pending=1;
  if(!rp_drawer_open&&options->count>1)rp_focus_zone=RP_ZONE_ROUTES;
 }
 rp_serial++;
}

enum {
 RP_MARGIN=8, RP_DOCK_HEIGHT=43, RP_DOCK_Y=H-RP_MARGIN-RP_DOCK_HEIGHT,
 RP_DRAWER_GAP=4, RP_DRAWER_MAX_H=168, RP_DRAWER_HEADER=22, RP_DRAWER_ROW=22,
 RP_TRIP_W=256, RP_TRIP_FOOTER_H=26, RP_TRIP_EDIT_STATUS_H=22, RP_PLACE_DRAWER_W=226,
 RP_OPTIONS_MIN_WIDTH=204, RP_OPTIONS_MAX_WIDTH=216,
 RP_OPTIONS_HEADER=21, RP_OPTIONS_ROW=20, RP_OPTIONS_INSET=14,
 RP_SUB_ROW=21, RP_SUB_MIN_W=142, RP_SUB_MAX_W=172
};

static const char*const rp_option_labels[]={"Avoid motorways","Avoid tolls","Avoid ferries","Smoothest"};
static int rp_option_count(void){return ni_history_enabled()?4:3;}


static u16 rp_pill_colour(u8 c){
 switch(c){
 case RP_COL_MUTED:return C_MUTED;
 case RP_COL_CYAN:return C_CYAN;
 case RP_COL_WARN:return C_WARN;
 case RP_COL_SUCCESS:return hud_status_colour(HUD_SUCCESS,C_WHITE);
 default:return C_WHITE;
 }
}

static void rp_pill_push_icon(struct RpPillContent*p,const char*text,u8 face,u8 col,u8 flex,u8 icon){
 if((!text||!text[0])&&!icon)return;
 if(p->count>=RP_PILL_SEGS)return;
 struct RpPillSeg*s=&p->seg[p->count++];
 copystr(s->text,sizeof(s->text),text?text:"");
 s->face=face;s->col=col;s->flex=flex;s->icon=icon;
}
static void rp_pill_push(struct RpPillContent*p,const char*text,u8 face,u8 col,u8 flex){
 rp_pill_push_icon(p,text,face,col,flex,0);
}

/* Compute active dock button geometry for Mode 1 and Mode 2 so drawers align
 * seamlessly above their owning button and horizontal glides hit exact edges. */
struct RpMode2Layout {
 struct HudBox trip_btn,opt_btn,start_btn;
 int div_x,info_x,info_w;
 char start_lbl[32];
};
static int rp_choice_tabs(void){
 return !rp_recalc&&!rp_update_pending&&rp_view()->count>1?rp_view()->count:0;
}
static int rp_show_confirm_button(void){
 /* Only the separate hands-free phone countdown needs a Start control. */
 return rp_countdown_active;
}
static void rp_fix_dock_focus(void){
 int tabs=rp_choice_tabs(),confirm=rp_show_confirm_button();
 if(!confirm&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_START){
  rp_focus_zone=tabs?RP_ZONE_ROUTES:RP_ZONE_ACTIONS;
  rp_action_focus=RP_ACT_TRIP;
 }else if(!tabs&&rp_focus_zone==RP_ZONE_ROUTES){
  rp_focus_zone=RP_ZONE_ACTIONS;
  rp_action_focus=confirm?RP_ACT_START:RP_ACT_TRIP;
 }
}
static void rp_mode2_layout(struct HudBox dock,u32 now,struct RpMode2Layout*L){
 memzero(L,sizeof(*L));
 const char*base_lbl=(rp_reason==RP_REASON_START)?"Start":(rp_reason==RP_REASON_BROWSE?"Done":"Update");
 /* Keep Update when choices/edits are pending even if entered via MAP. */
 if(rp_reason==RP_REASON_BROWSE){
  int edited=trip_draft_valid||rp_selected>0;
  for(int i=trip.active_idx;i<trip.count;i++)if(rp_draft_paths[i])edited=1;
  base_lbl=edited?"Update":"Start";
 }
 copystr(L->start_lbl,sizeof(L->start_lbl),ui_tr(base_lbl));
 if(rp_countdown_active&&time_before_u32(now,rp_countdown_end)){
  u32 rem_s=udiv32(rp_countdown_end-now+999u,1000u);
  appendstr(L->start_lbl,sizeof(L->start_lbl)," (");append_int(L->start_lbl,sizeof(L->start_lbl),(int)rem_s);appendstr(L->start_lbl,sizeof(L->start_lbl),"s)");
 }
 int sw=width(L->start_lbl,1)+18;if(sw<62)sw=62;if(sw>104)sw=104;
 if(!rp_show_confirm_button())sw=0;
 const char*opt_lbl=ui_tr("Options");
 int ow=width(opt_lbl,0)+14;if(ow<56)ow=56;if(ow>80)ow=80;
 const char*trip_lbl=ui_tr("Trip");
 int tw=width(trip_lbl,0)+14;if(tw<48)tw=48;if(tw>74)tw=74;
 int by=dock.y+6,bh=31;
 int sx=dock.x+dock.w-8-sw;
 int ox=sx-(sw?5:0)-ow;
 int tx=ox-5-tw;
 L->trip_btn=(struct HudBox){tx,by,tw,bh,dock.a};
 L->opt_btn=(struct HudBox){ox,by,ow,bh,dock.a};
 L->start_btn=(struct HudBox){sx,by,sw,bh,dock.a};
 L->div_x=tx-(11);
 L->info_x=dock.x+8;
 L->info_w=L->div_x-(11)-L->info_x;
 if(L->info_w<76)L->info_w=76;
}

struct RpMode1Layout {
 struct HudBox btn[RP_IDLE_COUNT];
 int div_x;
};
static void rp_mode1_layout(struct HudBox dock,struct RpMode1Layout*L){
 memzero(L,sizeof(*L));
 const char*more_lbl=ui_tr("More");
 int mw=width(more_lbl,0)+18;if(mw<58)mw=58;if(mw>84)mw=84;
 int by=dock.y+6,bh=31;
 int mx=dock.x+dock.w-8-mw;
 L->btn[RP_IDLE_MORE]=(struct HudBox){mx,by,mw,bh,dock.a};
 /* Each glass module has the same inset on its outer and inner edges.
  * div_x denotes the centre of the six-pixel inter-module gap. */
 int inset=8+3;
 L->div_x=mx-inset;
 int lx=dock.x+8,lw=L->div_x-(inset)-lx,gap=5;
 int bw=(lw-3*gap)/4;
 if(bw<44)bw=44;
 for(int i=0;i<4;i++){
  int w=(i==3)?(lw-3*(bw+gap)):bw;
  L->btn[i]=(struct HudBox){lx+i*(bw+gap),by,w,bh,dock.a};
 }
}


static void rp_suggest_labels(char*left_b,unsigned lcap,char*right_b,unsigned rcap){
 u32 cur_ds=sat_add32(traffic_remaining_cost(),atlas_future_cost);
 copystr(left_b,lcap,ui_tr("Current"));
 if(cur_ds>0u){appendstr(left_b,lcap," · ");append_eta(left_b,lcap,cur_ds<600u?600u:cur_ds);}
 copystr(right_b,rcap,ui_tr(rp_sug_kind==RP_SUG_PARKING?"Parking":"Add stop"));
 if(rp_sug_cost_ds>0u){appendstr(right_b,rcap," · ");append_eta(right_b,rcap,rp_sug_cost_ds<600u?600u:rp_sug_cost_ds);}
}

static void rp_explore_capsule_labels(char*left_b,unsigned lcap,char*right_b,unsigned rcap){
 if(rp_pick_mode==RP_PICK_CHANGE_DEST){
  copystr(left_b,lcap,ui_tr("Change destination"));
  copystr(right_b,rcap,ui_tr("Cancel"));
 }else if(rp_pick_mode==RP_PICK_ADD_STOP||(rp_pick_mode==RP_PICK_NONE&&trip.active)){
  copystr(left_b,lcap,ui_tr("Add as stop"));
  copystr(right_b,rcap,ui_tr("Route as new"));
 }else{
  copystr(left_b,lcap,ui_tr("Route here"));
  copystr(right_b,rcap,ui_tr("Cancel"));
 }
}

static struct HudBox rp_capsule_box(const char*l,const char*r){
 int lw=width(l,1)+22,rw=width(r,1)+22;
 int bw=lw>rw?lw:rw;
 if(bw<108)bw=108;
 if(bw>174)bw=174;
 int w=bw*2+6+16;
 if(w>W-2*RP_MARGIN)w=W-2*RP_MARGIN;
 return (struct HudBox){(W-w)/2,RP_DOCK_Y,w,RP_DOCK_HEIGHT,256};
}

static struct HudBox rp_dock_target_box(void){
 if(rp_mode==RP_MODE_IDLE||rp_mode==RP_MODE_ROUTE){
  return (struct HudBox){RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
 }
 if(rp_mode==RP_MODE_SUGGEST){
  char l[48],r[48];rp_suggest_labels(l,sizeof(l),r,sizeof(r));
  return rp_capsule_box(l,r);
 }
 if(rp_mode==RP_MODE_EXPLORE){
  char l[48],r[48];rp_explore_capsule_labels(l,sizeof(l),r,sizeof(r));
  struct HudBox b=rp_capsule_box(l,r);
  if(!rp_explore_confirm){b.y+=18;b.a=0;}
  return b;
 }
 return (struct HudBox){RP_MARGIN,RP_DOCK_Y+18,W-2*RP_MARGIN,RP_DOCK_HEIGHT,0};
}

static struct HudBox rp_dock_raw_pose(u32 now){
 if(!rp_dock_seen)return rp_dock_target_box();
 u32 age=now-rp_dock_at;
 if(!age)return rp_dock_from;
 int q=hud_ease(age,RP_DOCK_MS);
 if(q==256)return rp_dock_to;
 return (struct HudBox){
  hud_lerp(rp_dock_from.x,rp_dock_to.x,q),hud_lerp(rp_dock_from.y,rp_dock_to.y,q),
  hud_lerp(rp_dock_from.w,rp_dock_to.w,q),hud_lerp(rp_dock_from.h,rp_dock_to.h,q),
  hud_lerp(rp_dock_from.a,rp_dock_to.a,q)
 };
}

static struct HudBox rp_dock_pose(u32 now){
 struct HudBox b=rp_dock_raw_pose(now);
 int vis=bottom_pose(now);
 b.a=(b.a*vis+128)>>8;
 return b;
}

/* Compute the canonical open box for any rising drawer above its dock button. */
static struct HudBox rp_drawer_target_box(int kind,struct HudBox dock,u32 now){
 struct HudBox btn={dock.x+8,dock.y+6,70,31,256};
 int w=RP_PLACE_DRAWER_W,h=100;
 if(kind==RP_DRAWER_OPTIONS){
  struct RpMode2Layout L;rp_mode2_layout(dock,now,&L);btn=L.opt_btn;
  int state_w=width(ui_tr("Off"),1),on_w=width(ui_tr("On"),1);if(on_w>state_w)state_w=on_w;
  w=RP_OPTIONS_MIN_WIDTH;h=RP_OPTIONS_HEADER+rp_option_count()*RP_OPTIONS_ROW+5;
  for(int i=0;i<rp_option_count();i++){int rw=width(ui_tr(rp_option_labels[i]),1)+state_w+16+2*RP_OPTIONS_INSET;if(rw>w)w=rw;}
  if(w>RP_OPTIONS_MAX_WIDTH)w=RP_OPTIONS_MAX_WIDTH;
 }else if(kind==RP_DRAWER_TRIP){
  struct RpMode2Layout L;rp_mode2_layout(dock,now,&L);btn=L.trip_btn;
  w=RP_TRIP_W;

  const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
  int rem=t->count>t->active_idx?t->count-t->active_idx:0;
  int vis_rows=rem;
  if(vis_rows<1)vis_rows=1;
  if(vis_rows>5)vis_rows=5;
  h=RP_DRAWER_HEADER+(rp_itinerary_edit?RP_TRIP_EDIT_STATUS_H:0)+vis_rows*RP_DRAWER_ROW+RP_TRIP_FOOTER_H+8;
  if(h>RP_DRAWER_MAX_H)h=RP_DRAWER_MAX_H;
 }else{
  struct RpMode1Layout L;rp_mode1_layout(dock,&L);
  int idx=kind==RP_DRAWER_RECENTS?RP_IDLE_RECENTS:kind==RP_DRAWER_FAVES?RP_IDLE_FAVES:kind==RP_DRAWER_NEARBY?RP_IDLE_NEARBY:RP_IDLE_MORE;
  btn=L.btn[idx];
  if(kind==RP_DRAWER_MORE){
   int rows=1+rp_option_count()+(ts_has_receipt()?1:0);
   int state_w=width(ui_tr("Off"),1),on_w=width(ui_tr("On"),1);if(on_w>state_w)state_w=on_w;
   w=214;
   for(int i=0;i<rp_option_count();i++){int rw=width(ui_tr(rp_option_labels[i]),1)+state_w+16+2*RP_OPTIONS_INSET;if(rw>w)w=rw;}
   if(w>234)w=234;
   h=RP_DRAWER_HEADER+rows*RP_DRAWER_ROW+6;
  }else if(kind==RP_DRAWER_NEARBY&&!rp_nearby_in_list){
   w=210;h=RP_DRAWER_HEADER+NEARBY_CAT_COUNT*24+6;
  }else{
   int cnt=kind==RP_DRAWER_RECENTS?nrecents:kind==RP_DRAWER_FAVES?nfaves:nearby_count;
   int rows=cnt>0?cnt:1;if(rows>6)rows=6;
   w=kind==RP_DRAWER_NEARBY?244:RP_PLACE_DRAWER_W;
   h=RP_DRAWER_HEADER+rows*RP_DRAWER_ROW+6;
  }
  if(h>RP_DRAWER_MAX_H)h=RP_DRAWER_MAX_H;
 }
 {
  int max_h=dock.y-RP_DRAWER_GAP-DASH_MARGIN-DASH_TOP_H-DASH_GAP;
  if(h>max_h)h=max_h;
 }
 int x=btn.x+(btn.w-w)/2;
 if(x<dock.x)x=dock.x;
 if(x+w>dock.x+dock.w)x=dock.x+dock.w-w;
 return (struct HudBox){x,dock.y-RP_DRAWER_GAP-h,w,h,256};
}

static struct HudBox rp_drawer_anchor_btn(int kind,struct HudBox dock,u32 now){
 if(kind==RP_DRAWER_OPTIONS){struct RpMode2Layout L;rp_mode2_layout(dock,now,&L);return L.opt_btn;}
 if(kind==RP_DRAWER_TRIP){struct RpMode2Layout L;rp_mode2_layout(dock,now,&L);return L.trip_btn;}
 struct RpMode1Layout L;rp_mode1_layout(dock,&L);
 int idx=kind==RP_DRAWER_RECENTS?RP_IDLE_RECENTS:kind==RP_DRAWER_FAVES?RP_IDLE_FAVES:kind==RP_DRAWER_NEARBY?RP_IDLE_NEARBY:RP_IDLE_MORE;
 return L.btn[idx];
}

static struct HudBox rp_drawer_glided_box(int kind,struct HudBox dock,u32 now){
 struct HudBox to=rp_drawer_target_box(kind,dock,now);
 if(!rp_drawer_rect_seen)return to;
 int q=hud_ease(now-rp_drawer_x_at,RP_DRAWER_GLIDE_MS);
 if(q==256)return rp_drawer_rect_to;
 return (struct HudBox){
  hud_lerp(rp_drawer_rect_from.x,rp_drawer_rect_to.x,q),
  hud_lerp(rp_drawer_rect_from.y,rp_drawer_rect_to.y,q),
  hud_lerp(rp_drawer_rect_from.w,rp_drawer_rect_to.w,q),
  hud_lerp(rp_drawer_rect_from.h,rp_drawer_rect_to.h,q),256
 };
}

static struct HudBox rp_drawer_live_box(u32 now){
 int kind=rp_drawer_open?rp_drawer:rp_drawer_last;
 if(!kind)return (struct HudBox){0,0,0,0,0};
 int prog=rp_drawer_progress(now);
 if(!prog)return (struct HudBox){0,0,0,0,0};
 struct HudBox dock=rp_dock_pose(now);
 struct HudBox btn=rp_drawer_anchor_btn(kind,dock,now);
 struct HudBox full=rp_drawer_glided_box(kind,dock,now);
 struct HudBox from={btn.x,btn.y,btn.w,0,0};
 struct HudBox b=popup_lerp_box(from,full,prog);
 b.a=(b.a*dock.a+128)>>8;
 return b;
}

static int rp_car_follow_active(void){
 if(!rp_active||rp_mode!=RP_MODE_IDLE||rp_pin_valid||!freecam||
    freecam_transition_active()||freecam_buffered||!gps.fix||ts_active)return 0;
 s32 clat=q4_to_unit_round(display_car_lat4());
 s32 clon=lon_delta(q4_to_unit_round(display_car_lon4()));
 return iabs32(clat-cam_lat)<=1&&iabs32(lon_delta(clon-cam_lon))<=1;
}

static u32 rp_project_seg(s32 clat,s32 clon,s32 la0,s32 lo0,s32 la1,s32 lo1,int cq,s32*out_lat,s32*out_lon){
 s32 ax=lon_scale(lon_delta(lo0-clon),cq),ay=la0-clat;
 s32 bx=lon_scale(lon_delta(lo1-clon),cq),by=la1-clat;
 int shift=0;
 while(ax>16383||ax< -16383||ay>16383||ay< -16383||bx>16383||bx< -16383||by>16383||by< -16383){
  ax>>=1;ay>>=1;bx>>=1;by>>=1;shift++;
 }
 s32 vx=bx-ax,vy=by-ay;
 u32 len2=(u32)(vx*vx+vy*vy);
 s32 dot=-(ax*vx+ay*vy),qx=ax,qy=ay;
 u32 t256=0u;
 if(len2&&dot>0){
  if((u32)dot>=len2){qx=bx;qy=by;t256=256u;}
  else{
   u32 den=len2,num=(u32)dot;
   while(den>0xffffffu){den=(den+1)>>1;num>>=1;}
   t256=udiv32(num<<8,den);
   if(t256>256u)t256=256u;
   qx=ax+((vx*(s32)t256)>>8);
   qy=ay+((vy*(s32)t256)>>8);
  }
 }
 if(out_lat)*out_lat=la0+(s32)(((long long)(la1-la0)*(s32)t256+128)>>8);
 if(out_lon)*out_lon=lon_delta(lo0+(s32)(((long long)lon_delta(lo1-lo0)*(s32)t256+128)>>8));
 u32 d=square_distance(qx,qy);
 while(shift--){if(d>0x3fffffffu)return 0xffffffffu;d<<=2;}
 return d;
}

static void rp_alt_track_car(int alt_idx,s32 clat,s32 clon){
 if(alt_idx<0||alt_idx>=rp_main.count)return;
 const struct RouteAlt*a=&rp_main.alt[alt_idx];
 if(a->pt_n<2)return;
 int head=(int)rp_alt_head[alt_idx];
 int last_seg=(int)a->pt_n-2;
 if(head>last_seg)head=last_seg;
 int cq=coslat_q15(clat);
 u32 best_d2=0xffffffffu;
 int best_i=head;
 s32 best_la=a->pt_lat[head],best_lo=a->pt_lon[head];
 u32 scanned_m=0u;
 int limit=head;
 for(int i=head;i<=last_seg;i++){
  s32 pla,plo;
  u32 d2=rp_project_seg(clat,clon,a->pt_lat[i],a->pt_lon[i],a->pt_lat[i+1],a->pt_lon[i+1],cq,&pla,&plo);
  if(d2<=best_d2){best_d2=d2;best_i=i;best_la=pla;best_lo=plo;}
  limit=i;
  scanned_m=sat_add32(scanned_m,geo_seg_m(a->pt_lat[i],a->pt_lon[i],a->pt_lat[i+1],a->pt_lon[i+1]));
  if(i>=head+3&&scanned_m>=1800u)break;
 }
 /* Tunnel / large jump fallback: scan further only when the car moved away
  * from the forward window (never jumping across a closed loop at start). */
 if(best_d2>50625u&&limit<last_seg){
  u32 start_d2=route_point_d2(clat,clon,a->pt_lat[head],a->pt_lon[head]);
  if(start_d2>50625u){
   for(int i=limit+1;i<=last_seg;i++){
    s32 pla,plo;
    u32 d2=rp_project_seg(clat,clon,a->pt_lat[i],a->pt_lon[i],a->pt_lat[i+1],a->pt_lon[i+1],cq,&pla,&plo);
    if(d2<best_d2){best_d2=d2;best_i=i;best_la=pla;best_lo=plo;}
   }
  }
 }
 if(best_d2<=50625u){
  rp_alt_head[alt_idx]=(u16)best_i;
  rp_alt_on_route[alt_idx]=1;
  rp_alt_proj_lat[alt_idx]=best_la;
  rp_alt_proj_lon[alt_idx]=best_lo;
 }else{
  rp_alt_on_route[alt_idx]=0;
 }
}

static void rp_sync_active_progress(s32 clat,s32 clon){
 for(int i=0;i<rp_main.count;i++)rp_alt_track_car(i,clat,clon);
}

static int rp_atlas_tail_points(const s32**out_lat,const s32**out_lon,s32 start_lat,s32 start_lon){
 if(!atlas_active||atlas_last_global==ROUTE_NOARC)return 0;
 atlas_tail_ensure(start_lat,start_lon);
 if(atlas_tail_n<2)return 0;
 *out_lat=atlas_tail_lat;*out_lon=atlas_tail_lon;
 return (int)atlas_tail_n;
}

static int rp_active_leg_bounds(int alt_idx,int have_car,s32 clat,s32 clon,struct PreviewBounds*out){
 if(alt_idx<0||alt_idx>=rp_main.count)return 0;
 const struct RouteAlt*a=&rp_main.alt[alt_idx];
 if(a->pt_n<2)return 0;
 int h=(int)rp_alt_head[alt_idx];
 if(h>=(int)a->pt_n-1)h=(int)a->pt_n-2;
 struct PreviewBounds b;
 int start_i=0;
 if(have_car){
  b=(struct PreviewBounds){clon,clat,clat,0,0};
  if(rp_alt_on_route[alt_idx]){
   preview_bounds_extend(&b,rp_alt_proj_lat[alt_idx],rp_alt_proj_lon[alt_idx]);
   start_i=h+1;
  }else{
   start_i=h;
  }
 }else{
  b=(struct PreviewBounds){a->pt_lon[0],a->pt_lat[0],a->pt_lat[0],0,0};
  start_i=1;
 }
 for(int i=start_i;i<(int)a->pt_n;i++)preview_bounds_extend(&b,a->pt_lat[i],a->pt_lon[i]);
 const s32*tla=0,*tlo=0;
 int tn=rp_atlas_tail_points(&tla,&tlo,a->pt_lat[a->pt_n-1],a->pt_lon[a->pt_n-1]);
 for(int i=1;i<tn;i++)preview_bounds_extend(&b,tla[i],tlo[i]);
 *out=b;
 return 1;
}

static void rp_route_viewport(int*vw,int*vh,int*cx,int*cy,u32 now){
 if(rp_drawer_open&&(rp_drawer==RP_DRAWER_TRIP||(rp_drawer==RP_DRAWER_OPTIONS))){
  struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
  struct HudBox d=rp_drawer_target_box(rp_drawer,dock,now);
  int left_w=d.x-RP_MARGIN,right_w=(W-RP_MARGIN)-(d.x+d.w);
  *cx=(left_w>=right_w)?(RP_MARGIN+left_w/2):(d.x+d.w+right_w/2);
  *vw=(left_w>=right_w?left_w:right_w)-20;
  if(*vw<140)*vw=140;
  *vh=144;*cy=135;
 }else{
  *vw=440;*vh=144;*cx=MAP_ANCHOR_X;*cy=135;
 }
}

/* Two alternatives often have the same endpoints and bounding box.
 * Bias the camera towards the selected path's interior, using only the
 * spare pixels left after fitting the whole leg. Apply on follow as well. */
static void rp_path_focus(struct PreviewBounds b,int vw,int vh,int*cx,int*cy){
 const struct RouteOptions*o=rp_view();
 if(o->count<2||o->selected<0||o->selected>=o->count)return;
 const struct RouteAlt*a=&o->alt[o->selected];
 int first=o==&rp_main?(int)rp_alt_head[o->selected]:0;
 if(first+2>=(int)a->pt_n)return;
 s32 lat=b.min_lat+(b.max_lat-b.min_lat)/2,lon=b.min_lon+(b.max_lon-b.min_lon)/2;
 int cosine=coslat_q15(lat);
 s32 dx=lon_scale(b.max_lon-b.min_lon,cosine),dy=b.max_lat-b.min_lat;
 int sh=14-preview_fit_zoom(dy,dx,vw,vh);
 int sx=(vw-(int)(((long long)dx*256)>>sh))/2-2;
 int sy=(vh-(int)(((long long)dy*256)>>sh))/2-2;
 if(sx>32)sx=32;if(sy>20)sy=20;
 long long x=0,y=0;
 for(int i=1;i<8;i++){
  int k=first+((a->pt_n-1-first)*i+4)/8;
  x+=lon_scale(lon_delta(a->pt_lon[k]-b.base_lon)-lon,cosine);
  y+=a->pt_lat[k]-lat;
 }
 int px=(int)((x*24)>>sh),py=(int)((y*24)>>sh);
 if(sx>0)*cx-=px>sx?sx:px< -sx?-sx:px;
 if(sy>0)*cy+=py>sy?sy:py< -sy?-sy:py;
}
static void rp_place_viewport(int drawer_kind,u32 now,int*vw,int*cx){
 struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
 struct HudBox d=rp_drawer_target_box(drawer_kind,dock,now);
 int left_w=d.x-RP_MARGIN,right_w=(W-RP_MARGIN)-(d.x+d.w);
 *cx=(right_w>=left_w)?(d.x+d.w+right_w/2):(RP_MARGIN+left_w/2);
 *vw=(right_w>=left_w?right_w:left_w)-24;
 if(*vw<130)*vw=130;
}

static void rp_frame_car_idle(void){
 if(!gps.fix&&!track_valid)return;
 s32 lat=q4_to_unit_round(display_car_lat4());
 s32 lon=lon_delta(q4_to_unit_round(display_car_lon4()));
 int z=rp_idle_zoom>=0?rp_idle_zoom:active_zoom();
 rp_manual_zoom=0;rp_follow_at=0;
 enter_freecam_at(lat,lon,z);
}

/* Frame the active leg across the full unobstructed canvas, or beside an open
 * Trip drawer so the highlighted leg stays in clear view. */
static void rp_frame_camera(void){
 const struct RouteOptions*options=rp_view();
 const struct RouteAlt*a=&options->alt[options->selected];
 if(!options->count||a->pt_n<2)return;
 int cur_leg=rp_future&&rp_leg>trip.active_idx?rp_leg:trip.active_idx;
 struct PreviewBounds bounds;
 if(cur_leg==trip.active_idx&&gps.fix){
  s32 clat=q4_to_unit_round(display_car_lat4());
  s32 clon=lon_delta(q4_to_unit_round(display_car_lon4()));
  rp_sync_active_progress(clat,clon);
  if(!rp_active_leg_bounds(options->selected,1,clat,clon,&bounds))return;
 }else{
  bounds=(struct PreviewBounds){a->pt_lon[0],a->pt_lat[0],a->pt_lat[0],0,0};
  for(int i=1;i<a->pt_n;i++)preview_bounds_extend(&bounds,a->pt_lat[i],a->pt_lon[i]);
  if(cur_leg==trip.active_idx){
   const s32*tla=0,*tlo=0;
   int tn=rp_atlas_tail_points(&tla,&tlo,a->pt_lat[a->pt_n-1],a->pt_lon[a->pt_n-1]);
   for(int i=1;i<tn;i++)preview_bounds_extend(&bounds,tla[i],tlo[i]);
  }
 }
 int vw,vh,cx,cy;
 rp_route_viewport(&vw,&vh,&cx,&cy,hud_now_ms());
 rp_path_focus(bounds,vw,vh,&cx,&cy);
 rp_manual_zoom=0;rp_follow_at=0;
 preview_frame_bounds_at(bounds,vw,vh,cx,cy);
}

static int rp_suggest_matches(void){
 if(!trip.active||route_status!=R_READY)return 0;
 if(rp_sug_kind==RP_SUG_PARKING)return ml_park_valid&&rp_sug_serial&&rp_sug_serial==ml_park_serial;
 if(rp_sug_kind==RP_SUG_STOP)return trip.count==1&&ml_stop_valid&&rp_sug_serial&&rp_sug_serial==ml_stop_serial;
 return 0;
}

static int rp_suggest_bounds(int have_car,s32 clat,s32 clon,struct PreviewBounds*out){
 int init=0;
 struct PreviewBounds b={0,0,0,0,0};
 if(have_car){
  b=(struct PreviewBounds){clon,clat,clat,0,0};init=1;
 }
 if(route_status==R_READY&&route_n>route_head){
  for(int i=route_head;i<route_n;i++){
   if(!init){b=(struct PreviewBounds){route_lon[i],route_lat[i],route_lat[i],0,0};init=1;}
   else preview_bounds_extend(&b,route_lat[i],route_lon[i]);
  }
 }
 if(rp_sug_leg[0].valid){
  for(int i=0;i<(int)rp_sug_leg[0].pt_n;i++){
   if(!init){b=(struct PreviewBounds){rp_sug_leg[0].pt_lon[i],rp_sug_leg[0].pt_lat[i],rp_sug_leg[0].pt_lat[i],0,0};init=1;}
   else preview_bounds_extend(&b,rp_sug_leg[0].pt_lat[i],rp_sug_leg[0].pt_lon[i]);
  }
 }
 if(!init){b=(struct PreviewBounds){rp_sug_point.lon,rp_sug_point.lat,rp_sug_point.lat,0,0};init=1;}
 else preview_bounds_extend(&b,rp_sug_point.lat,rp_sug_point.lon);
 if(trip.count>trip.active_idx){
  s32 dla=trip.target[trip.count-1].lat,dlo=trip.target[trip.count-1].lon;
  preview_bounds_extend(&b,dla,dlo);
 }
 *out=b;
 return init;
}

static void rp_frame_suggest(void){
 struct PreviewBounds bounds;
 int have_car=gps.fix?1:0;
 s32 clat=have_car?q4_to_unit_round(display_car_lat4()):0;
 s32 clon=have_car?lon_delta(q4_to_unit_round(display_car_lon4())):0;
 if(!rp_suggest_bounds(have_car,clat,clon,&bounds))return;
 rp_manual_zoom=0;rp_follow_at=0;
 preview_frame_bounds_at(bounds,440,156,MAP_ANCHOR_X,124);
}


/* Frame a highlighted Recent / Favourite / Nearby place beside an open drawer. */
static void rp_frame_place(s32 lat,s32 lon,int drawer_kind,u32 now){
 rp_pin_valid=1;rp_pin_lat=lat;rp_pin_lon=lon;
 rp_manual_zoom=0;rp_follow_at=0;
 int vw,cx;
 rp_place_viewport(drawer_kind,now,&vw,&cx);
 struct PreviewBounds b={lon,lat,lat,0,0};
 /* Include the car when within 60 km so relative direction/distance is clear;
  * otherwise pad around the pin for a clean neighbourhood zoom. */
 if(gps.fix&&geo_seg_m(car_lat(),car_lon(),lat,lon)<=60000u){
  preview_bounds_extend(&b,car_lat(),car_lon());
 }else{
  preview_bounds_extend(&b,lat+650,lon+950);
  preview_bounds_extend(&b,lat-650,lon-950);
 }
 preview_frame_bounds_at(b,vw,152,cx,128);
 rp_serial++;render_background_dirty=1;
}

static void rp_follow_bounds_camera(struct PreviewBounds bounds,int vw,int vh,int cx,int cy,int moving,u32 now){
 s32 tlat,tlon;int tz;
 preview_bounds_camera_at(bounds,vw,vh,cx,cy,rp_manual_zoom?freecam_zoom:PREVIEW_ZOOM_AUTO,freecam_zoom,&tlat,&tlon,&tz);
 int z_changed=(tz!=freecam_zoom);
 int z_px=z_changed?tz:active_zoom();
 int sh=14-z_px;
 int px_lat=(int)(((long long)iabs32(tlat-cam_lat)*256)>>sh);
 int px_lon=(int)(((long long)lon_scale(iabs32(lon_delta(tlon-cam_lon)),coslat_q15(tlat))*256)>>sh);
 if(!z_changed&&!px_lat&&!px_lon)return;
 if(!z_changed&&!moving&&px_lat<=2&&px_lon<=2)return;
 u32 min_ms=z_px>=6?0u:(z_px==5?250u:500u);
 if(!z_changed&&min_ms&&rp_follow_at&&(u32)(now-rp_follow_at)<min_ms)return;
 cam_lat=tlat;cam_lon=tlon;freecam_zoom=tz;
 rp_follow_at=now;
}

/* Continuously keep the car centred (idle) or the remaining car->stop/dest
 * route centred (active leg) once entry and overlay animations have finished. */
static void rp_follow_car_camera(u32 now){
 if(!rp_active||!freecam||!gps.fix||ts_active)return;
 if(rp_mode==RP_MODE_EXPLORE)return;
 if(render_camera_follow_blocked(now))return;
 s32 clat=q4_to_unit_round(display_car_lat4());
 s32 clon=lon_delta(q4_to_unit_round(display_car_lon4()));
 int moving=(gps.mph10>=5)||track_settling;

 if(rp_mode==RP_MODE_ROUTE&&!rp_recalc&&trip.active&&rp_main.count>0){
  rp_sync_active_progress(clat,clon);
 }

 if(rp_mode==RP_MODE_IDLE){
  if(rp_pin_valid){
   if(rp_drawer_open&&geo_seg_m(clat,clon,rp_pin_lat,rp_pin_lon)<=60000u){
    int vw,cx;
    rp_place_viewport(rp_drawer,now,&vw,&cx);
    struct PreviewBounds b={rp_pin_lon,rp_pin_lat,rp_pin_lat,0,0};
    preview_bounds_extend(&b,clat,clon);
    rp_follow_bounds_camera(b,vw,152,cx,128,moving,now);
   }
   return;
  }
  s32 dlat=iabs32(clat-cam_lat),dlon=iabs32(lon_delta(clon-cam_lon));
  if(!dlat&&!dlon)return;
  if(!moving&&dlat<=8&&dlon<=8)return;
  int z=active_zoom();
  u32 min_ms=z>=6?0u:(z==5?250u:500u);
  if(min_ms&&rp_follow_at&&(u32)(now-rp_follow_at)<min_ms&&dlat<=8&&dlon<=8)return;
  cam_lat=clat;cam_lon=clon;
  rp_follow_at=now;
  return;
 }

 if(rp_mode==RP_MODE_SUGGEST){
  struct PreviewBounds bounds;
  if(rp_suggest_bounds(1,clat,clon,&bounds)){
   rp_follow_bounds_camera(bounds,440,156,MAP_ANCHOR_X,124,moving,now);
  }
  return;
 }

 if(rp_mode!=RP_MODE_ROUTE||rp_recalc||!trip.active||trip.count<=trip.active_idx)return;
 /* Future stop -> stop legs retain their static leg framing as-is. */
 int cur_leg=rp_future&&rp_leg>trip.active_idx?rp_leg:trip.active_idx;
 if(cur_leg!=trip.active_idx)return;
 struct PreviewBounds bounds;
 if(!rp_active_leg_bounds(rp_main.selected,1,clat,clon,&bounds))return;
 int vw,vh,cx,cy;
 rp_route_viewport(&vw,&vh,&cx,&cy,now);
 rp_path_focus(bounds,vw,vh,&cx,&cy);
 rp_follow_bounds_camera(bounds,vw,vh,cx,cy,moving,now);
}

static void rp_focus_mode1_place(u32 now){
 if(rp_mode!=RP_MODE_IDLE||!rp_drawer_open)return;
 int had_pin=rp_pin_valid;
 if(rp_drawer==RP_DRAWER_RECENTS&&nrecents>0){
  if(rp_drawer_focus>=nrecents)rp_drawer_focus=0;
  rp_frame_place(recents[rp_drawer_focus].lat,recents[rp_drawer_focus].lon,rp_drawer,now);
 }else if(rp_drawer==RP_DRAWER_FAVES&&nfaves>0){
  if(rp_drawer_focus>=nfaves)rp_drawer_focus=0;
  rp_frame_place(faves[rp_drawer_focus].lat,faves[rp_drawer_focus].lon,rp_drawer,now);
 }else if(rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list&&nearby_count>0){
  if(rp_drawer_focus>=nearby_count)rp_drawer_focus=0;
  rp_frame_place(nearby_pois[rp_drawer_focus].lat,nearby_pois[rp_drawer_focus].lon,rp_drawer,now);
 }else{
  rp_pin_valid=0;
  if(had_pin)rp_frame_car_idle();
 }
}

static void rp_begin_session(int mode,u32 now){
 if(!rp_active){
  memzero(&rp_pill,sizeof(rp_pill));
  rp_entered_at=now;
  rp_dock_seen=0;
  rp_drawer=rp_drawer_last=RP_DRAWER_NONE;rp_drawer_open=0;rp_drawer_from=0;rp_drawer_at=now;
  rp_sub=rp_sub_last=RP_SUB_NONE;rp_sub_open=0;rp_sub_from=0;rp_sub_at=now;
 }
 rp_active=1;
 rp_mode=mode;
 modal=MOD_NONE;
 if(sheet_page)menu_close(now);
 screen=SCR_MAP;
 rp_set_crosshair(mode==RP_MODE_EXPLORE&&!rp_explore_confirm,now);
 rp_serial++;
 render_background_dirty=1;
}

static int rp_origin_moved(void){
 if(!gps.fix)return 0;
 if(route_point_d2(route_query_lat,route_query_lon,car_lat(),car_lon())>=ROUTE_FINISH_STALE_D2)return 1;
 for(int i=1;i<=route_head&&i<route_n;i++)if(route_seg_cost[i])return 1;
 return 0;
}

static int rp_cached_valid(void){
 if(!rp_cached_count||rp_cached_revision!=traffic_route_revision||
    rp_cached_avoid!=pref_avoid_mask())return 0;
 if(gps.fix&&route_point_d2(rp_cached_lat,rp_cached_lon,car_lat(),car_lon())>=ROUTE_FINISH_STALE_D2)return 0;
 if(route_head>rp_cached_head){
  for(int i=rp_cached_head+1;i<=route_head&&i<route_n;i++)if(route_seg_cost[i])return 0;
 }
 return 1;
}

static void rp_cache_choices(int selected);
static void rp_recalculate(void);
static void rp_enter(u32 now){
 int was_recalc=rp_recalc;rp_refresh_trace=0;
 rp_armed=0;rp_recalc=0;
 if(!trip.active||route_status!=R_READY||route_n-route_head<2){
  if(trip_manual_preview)rp_leave_manual(now,1);
  return;
 }

 trip_plan_abort_active();
 int origin_stale=!was_recalc&&rp_reason==RP_REASON_BROWSE&&!rp_itinerary_edit&&
  routeok&&route_exact_from==ROUTE_NOARC&&gps.fix&&!traffic_offer_valid()&&rp_origin_moved();
 int from_cache=!origin_stale&&!chst&&rp_cached_valid();
 if(origin_stale){
  rp_point_preview.valid=0;
  rp_count=rp_selected=0;
  memzero(&rp_alt[0],sizeof(rp_alt[0]));
  rp_fill_primary(now);
 }else if(from_cache){
  rp_point_preview.valid=0;
  rp_count=rp_cached_count;rp_selected=0;
  for(int i=0;i<rp_count;i++)rp_alt[i]=rp_cached[i];
  int count=rp_count;
  rp_fill_primary(now);
  rp_count=count;
 }else{
  rp_extract_alternatives(now);
  /* Retain the alternatives before the search arena is released. */
  if(rp_count>1)rp_cache_choices(0);
 }
 rp_applied=0;
 if(!rp_count){
  if(trip_manual_preview)rp_leave_manual(now,1);
  return;
 }
 now=hud_now_ms();
 if(!rp_active)rp_idle_zoom=clamp_view_zoom(speed_auto_zoom());
 memzero(rp_alt_head,sizeof(rp_alt_head));
 memzero(rp_alt_on_route,sizeof(rp_alt_on_route));
 memzero(rp_alt_proj_lat,sizeof(rp_alt_proj_lat));
 memzero(rp_alt_proj_lon,sizeof(rp_alt_proj_lon));
 rp_manual_zoom=0;rp_follow_at=0;
 rp_begin_session(RP_MODE_ROUTE,now);
 rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
 if(!was_recalc){
  rp_focus_zone=rp_count>1?RP_ZONE_ROUTES:RP_ZONE_ACTIONS;
  rp_action_focus=RP_ACT_TRIP;
 }else if(rp_count<=1){
  rp_focus_zone=RP_ZONE_ACTIONS;
 }
 if(trip.count>trip.active_idx+1&&!rp_future)
  rp_future=s_mmap2(0,sizeof(*rp_future)*TRIP_MAX_TARGETS,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 if(rp_leg<trip.active_idx||rp_leg>=trip.count)rp_leg=trip.active_idx;
 int draft=rp_find_path(&rp_main,rp_draft_paths[trip.active_idx]);
 /* Cached slot zero is the live route even after progress shortens its path key. */
 int saved=from_cache?0:(rp_reason==RP_REASON_START?-1:rp_find_path(&rp_main,trip_leg_choice(trip.active_idx)));
 if(draft>=0)rp_selected=draft;
 else if(saved>=0)rp_selected=saved;
 else if(pref.prefer_smooth&&!from_cache&&!rp_armed_from_phone&&rp_reason==RP_REASON_START&&rp_smoothest(&rp_main)>=0)
  rp_selected=rp_smoothest(&rp_main);
 /* A freshly opened non-phone start preview can recommend a qualified
  * alternative. Back/cancel retain existing policy; fresh automatic starts are handled separately. */
 else if(!from_cache&&rp_reason==RP_REASON_START&&!rp_armed_from_phone&&pref.nav_autonomy!=NI_MANUAL&&rp_preview_current(&rp_main,now))rp_selected=rp_point_preview.choice;
 if(rp_armed_from_phone&&gps.fix&&gps.mph10>=50){
  rp_countdown_active=1;rp_countdown_end=now+RP_AUTO_START_MS;
 }else rp_countdown_active=0;
 if(rp_countdown_active&&!rp_choice_tabs())rp_action_focus=RP_ACT_START;
 rp_frame_camera();
 rp_prepare(now);
 render_background_dirty=1;
 if(origin_stale||(!from_cache&&!chst&&!was_recalc&&rp_count<=1&&routeok&&route_exact_from==ROUTE_NOARC&&gps.fix&&rp_reason==RP_REASON_BROWSE&&!rp_itinerary_edit&&!traffic_offer_valid())){
  rp_recalculate();
  rp_refresh_trace=rp_alt[0].pt_n>=2;
 }
}

static void rp_open_itinerary(int selected,u32 now){
 if(sheet_page)menu_close(now);
 const struct TripState*t=trip_itinerary();
 if(!t->count){rp_clear_state();rp_open_hub(now);return;}
 rp_clear_state();
 if(!trip_draft_valid&&trip.active&&gps.fix&&route_status==R_READY&&route_n-route_head>=2){
  rp_reason=RP_REASON_BROWSE;rp_enter(now);
 }
 if(!rp_active){
  rp_begin_session(RP_MODE_ROUTE,now);rp_itinerary_edit=1;rp_reason=RP_REASON_BROWSE;
  rp_focus_zone=RP_ZONE_ACTIONS;rp_action_focus=RP_ACT_TRIP;
  if(!freecam)enter_freecam();
 }
 rp_set_drawer_kind(RP_DRAWER_TRIP,1,now);
 int rem=t->count-t->active_idx;
 rp_drawer_focus=selected<t->active_idx?0:selected>=t->count?rem:selected-t->active_idx;
 if(selected>=t->count&&rp_itinerary_edit)rp_trip_footer_focus=1;
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}

static void rp_open_hub(u32 now){
 if(trip_itinerary()->count&&(trip_draft_valid||(trip.active&&(route_status!=R_READY||route_n-route_head<2)))){rp_open_itinerary(trip_itinerary()->active_idx,now);return;}

 if(trip.active&&route_status==R_READY&&route_n-route_head>=2){
  rp_reason=RP_REASON_BROWSE;rp_armed_from_phone=0;
  rp_enter(now);
  return;
 }
 rp_begin_session(RP_MODE_IDLE,now);
 rp_idle_focus=0;rp_nearby_in_list=0;rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
 enter_freecam();
 rp_idle_zoom=active_zoom();rp_manual_zoom=0;rp_follow_at=0;
 rp_prepare(now);
}

static void rp_enter_explore_from_hub(u32 now){
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_mode=RP_MODE_EXPLORE;
 rp_explore_from_hub=1;rp_explore_confirm=0;rp_explore_focus=0;rp_explore_name[0]=0;
 rp_pin_valid=0;
 if(!freecam)enter_freecam();
 else freecam_stop_framing();
 rp_set_crosshair(1,now);
 rp_prepare(now);
 rp_serial++;render_background_dirty=1;
}

static void rp_open_explore_direct(u32 now){
 if(!gps.fix&&!freecam&&!track_valid)return;
 if(rp_active){
  rp_enter_explore_from_hub(now);
  rp_explore_from_hub=0;
  return;
 }
 rp_begin_session(RP_MODE_EXPLORE,now);
 rp_explore_from_hub=0;rp_explore_confirm=0;rp_explore_focus=0;rp_explore_name[0]=0;
 rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
 enter_freecam();
 rp_set_crosshair(1,now);
 rp_prepare(now);
}


static void rp_open_parking(u32 now){
 if(!trip.active||route_status!=R_READY||!ml_park_valid)return;

 rp_sug_kind=RP_SUG_PARKING;
 rp_sug_focus=1; /* Pre-focus Parking so OK -> OK accepts directly. */
 rp_sug_serial=ml_park_serial;
 rp_sug_point=ml_park_point;
 ml_resolve_point_name(ml_park_point,0,rp_sug_name,sizeof(rp_sug_name));
 memzero(rp_sug_leg,sizeof(rp_sug_leg));
 rp_sug_cost_ds=0;rp_sug_dist_m=0;
 int have_from=gps.fix||(route_n>route_head);
 s32 from_la=gps.fix?car_lat():(route_n>route_head?route_lat[route_head]:0);
 s32 from_lo=gps.fix?car_lon():(route_n>route_head?route_lon[route_head]:0);
 if(have_from&&tp_solve_preview_leg(from_la,from_lo,ml_park_point.lat,ml_park_point.lon,
      rp_sug_leg[0].pt_lat,rp_sug_leg[0].pt_lon,RP_SUG_PTS,
      &rp_sug_leg[0].pt_n,&rp_sug_leg[0].cost_ds,&rp_sug_leg[0].dist_m)){
  rp_sug_leg[0].valid=1;
  rp_sug_cost_ds=lw_adjust_eta_ds(rp_sug_leg[0].cost_ds,now);
  rp_sug_dist_m=rp_sug_leg[0].dist_m;
 }
 now=hud_now_ms();
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_begin_session(RP_MODE_SUGGEST,now);
 rp_frame_suggest();
 rp_prepare(now);
}

static void rp_open_stop(u32 now){
 if(!trip.active||trip.count!=1||route_status!=R_READY||!ml_stop_valid)return;

 rp_sug_kind=RP_SUG_STOP;
 rp_sug_focus=1; /* Pre-focus Add stop so OK -> OK accepts directly. */
 rp_sug_serial=ml_stop_serial;
 rp_sug_point=ml_stop_habit.stop;
 copystr(rp_sug_name,sizeof(rp_sug_name),ml_stop_habit.name);
 if(!rp_sug_name[0])ml_resolve_point_name(rp_sug_point,0,rp_sug_name,sizeof(rp_sug_name));
 memzero(rp_sug_leg,sizeof(rp_sug_leg));
 rp_sug_cost_ds=0;rp_sug_dist_m=0;
 s32 dst_la=trip.target[0].lat,dst_lo=trip.target[0].lon;
 int have_from=gps.fix||(route_n>route_head);
 s32 from_la=gps.fix?car_lat():(route_n>route_head?route_lat[route_head]:0);
 s32 from_lo=gps.fix?car_lon():(route_n>route_head?route_lon[route_head]:0);
 if(have_from&&tp_solve_preview_leg(from_la,from_lo,rp_sug_point.lat,rp_sug_point.lon,
      rp_sug_leg[0].pt_lat,rp_sug_leg[0].pt_lon,RP_SUG_PTS,
      &rp_sug_leg[0].pt_n,&rp_sug_leg[0].cost_ds,&rp_sug_leg[0].dist_m)){
  rp_sug_leg[0].valid=1;
 }
 if(tp_solve_preview_leg(rp_sug_point.lat,rp_sug_point.lon,dst_la,dst_lo,
      rp_sug_leg[1].pt_lat,rp_sug_leg[1].pt_lon,RP_SUG_PTS,
      &rp_sug_leg[1].pt_n,&rp_sug_leg[1].cost_ds,&rp_sug_leg[1].dist_m)){
  rp_sug_leg[1].valid=1;
 }
 if(rp_sug_leg[0].valid){
  rp_sug_dist_m=rp_sug_leg[0].dist_m;
  if(rp_sug_leg[1].valid){
   rp_sug_cost_ds=lw_adjust_eta_ds(sat_add32(rp_sug_leg[0].cost_ds,rp_sug_leg[1].cost_ds),now);
  }else{
   rp_sug_cost_ds=lw_adjust_eta_ds(rp_sug_leg[0].cost_ds,now);
  }
 }
 now=hud_now_ms();
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_begin_session(RP_MODE_SUGGEST,now);
 rp_frame_suggest();
 rp_prepare(now);
}

static void rp_fold_drawers_for_menu(u32 now){
 if(!rp_active)return;
 rp_set_sub(RP_SUB_NONE,0,now);
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
}

static struct HudBox rp_pill_pose(u32 now);
static void rp_exit_to_driving(u32 now){
 if(route_status==R_CALC||trip_need_route||rp_recalc||rp_future)route_exit_wait=1;
 if(!rp_active){
  if(freecam)leave_freecam();
  return;
 }
 int was_mode=rp_mode;
 if(trip_manual_preview||trip_start_calculating){
  rp_restore_manual();
  trip_start_calculating=0;
  trip_discard_draft();
 }
 rp_clear_state();
 if(freecam)leave_freecam();
 if(hud_navigation.kind==HUD_EXPLORE)hud_navigation.kind=HUD_NONE;
 /* Morph cleanly into persistent ETA when navigating. */
 if(was_mode==RP_MODE_ROUTE&&trip.active&&route_status==R_READY){
  hud_pulse_at(&hud_navigation,HUD_JOURNEY,now,4200);
 }
 hud_prepare(active_zoom(),now,1);
 hud_driver_prepare(now);
 render_background_dirty=1;
}

/* Use the inactive repair buffers to retain the accepted route until
 * the alternate has been unpacked and validated. */
static int rp_activate_alternative(const struct RouteAlt*a){
 if(!a->arc_n||route_repair_active)return 0;
 trip_plan_abort_active();
 int n=route_n,head=route_head;
 u32 best=route_best,meet=route_meet,cost=route_result_cost,metres=route_result_m;
 int start_twin=route_start_used_twin,dest_twin=route_dest_used_twin;
 for(int i=0;i<n;i++){
  route_repair_lat[i]=route_lat[i];route_repair_lon[i]=route_lon[i];
  route_repair_node[i]=route_node[i];route_repair_seg_cost[i]=route_seg_cost[i];
  route_repair_seg_arc[i]=route_seg_arc[i];route_repair_seg_phys[i]=route_seg_phys[i];
  route_repair_seg_m[i]=route_seg_m[i];
 }
 route_meet=a->meet_node;route_best=a->ch_cost;
 if(ch_finish_begin()){
  route_start_used_twin=a->start_twin;route_dest_used_twin=a->dest_twin;
  route_build_nb=a->arc_n;
  for(int i=0;i<route_build_nb;i++)ch_arc_path[i]=a->arcs[i];
  route_build_phase=RB_START_INIT;
  for(int guard=0;guard<200000;guard++){
   int b=ch_finish_step(&route_start_snap,&route_dest_cand[route_dest_idx]);
   if(b==2){
    nav_maneuver_reset();
    traffic_invalidate();
    route_build_phase=RB_CLEANUP;
    route_cleanup_begin(s_now_ms());
    for(int cguard=0;cguard<2000;cguard++)if(route_cleanup_step(s_now_ms()))break;
    route_build_phase=RB_DONE;
    nav_maneuver_find();
    return 1;
   }
   if(!b)break;
  }
 }
 for(int i=0;i<n;i++){
  route_lat[i]=route_repair_lat[i];route_lon[i]=route_repair_lon[i];
  route_node[i]=route_repair_node[i];route_seg_cost[i]=route_repair_seg_cost[i];
  route_seg_arc[i]=route_repair_seg_arc[i];route_seg_phys[i]=route_repair_seg_phys[i];
  route_seg_m[i]=route_repair_seg_m[i];
 }
 route_n=n;route_head=head;
 route_best=best;route_meet=meet;route_result_cost=cost;route_result_m=metres;
 route_start_used_twin=start_twin;route_dest_used_twin=dest_twin;
 route_build_phase=RB_DONE;
 return 0;
}

static void rp_cache_choices(int selected){
 rp_cached_count=rp_count;
 rp_cached_revision=traffic_route_revision;
 rp_cached_head=route_head;
 rp_cached_lat=gps.fix?car_lat():route_query_lat;
 rp_cached_lon=gps.fix?car_lon():route_query_lon;
 rp_cached_avoid=pref_avoid_mask();
 for(int i=0;i<rp_count;i++){
  int idx=i==0?selected:i==selected?0:i;
  rp_cached[i]=rp_alt[idx];
  /* Point scores are tied to extraction-time model and journey evidence. */
  rp_cached[i].point_valid=rp_cached[i].point_weather_valid=0;rp_cached[i].point_integrated=rp_cached[i].point_a7_support=0;rp_cached[i].point_a6=rp_cached[i].point_j2=rp_cached[i].point_nominal=rp_cached[i].point_support=rp_cached[i].point_j2_support=0;
 }
}

static void rp_commit_itinerary(void){
 trip_retry_clear();
 int edited=trip_draft_valid;
 trip_manual_preview=TRIP_PREVIEW_NONE;
 trip_start_calculating=trip_preview_replaced_route=0;
 trip_discard_draft();
 if(edited){
  ni_promote_trip();ni_learning_influenced();
  save_trip();
  struct TripTarget*f=&trip.target[trip.count-1];
  add_recent(f->name,f->lat,f->lon);
  ml_park_valid=ml_stop_valid=0;
  ml_slowdown_seen_n=ml_congestion_seen_n=0;
 }
}

/* Leaving a calculating draft changes the completion destination, not
 * the query. Keep the same search frontier, origin and retry history. */
static void rp_continue_start(u32 now){
 trip_manual_preview=TRIP_PREVIEW_NONE;
 rp_exit_to_driving(now);
 rp_clear_state();
 trip_start_calculating=trip_preview_replaced_route=1;
 route_exit_wait=1;
}
static void rp_begin_start(void){
 route_exit_wait=1;
 rp_clear_state();
 if(freecam)leave_freecam();
 rp_prev_trip=trip;
 trip_start_calculating=trip_preview_replaced_route=1;
 trip_schedule_route();
}

static void rp_abort_start(u32 now,int failed){
 rp_restore_manual();
 trip_start_pending=trip_start_calculating=0;
 if(!failed)trip_discard_draft();
 trip_preview_failed=failed;
 rp_clear_state();
 const struct TripState*itinerary=trip_itinerary();
 if(failed)rp_open_itinerary(itinerary->count,now);
}

static int rp_auto_start_choice(const struct TripState*t,int armed,int saved,u32 now){
 if(!armed||saved||!t->active||t->paused||t->count!=1||t->active_idx||pref.nav_autonomy!=NI_INTELLIGENT||route_head<0||route_head>=route_n||route_exact_from!=ROUTE_NOARC||route_exact_to!=ROUTE_NOARC||!chst||route_target_lat!=t->target[0].lat||route_target_lon!=t->target[0].lon||route_point_d2(route_query_lat,route_query_lon,car_lat(),car_lon())>=ROUTE_FINISH_STALE_D2||!rp_preview_current(&rp_main,now))return -1;
 /* A trimmed zero-cost snap prefix is safe to rebuild; any elapsed
  * traversal means we are no longer choosing from the original start. */
 for(int i=1;i<=route_head;i++)if(route_seg_cost[i])return -1;
 int smooth=pref.prefer_smooth?rp_smoothest(&rp_main):-1;
 return smooth>=0?smooth:rp_point_preview.choice;
}
static void rp_route_ready(u32 now){
 int new_start=trip_point_start_pending;trip_point_start_pending=0;
 (void)new_start;
 if(!trip_start_calculating){
  if(rp_armed){rp_enter(now);return;}
  if(!trip.active||rp_active)return;
  int moved=route_point_d2(route_query_lat,route_query_lon,car_lat(),car_lon())>=ROUTE_FINISH_STALE_D2;
  rp_extract_alternatives(now);
  if(!rp_count){rp_clear_state();return;}
  u32 path=trip_leg_choice(trip.active_idx);
  int saved=path?rp_find_path(&rp_main,path):-1;
  int selected=saved>=0?saved:rp_selected;
  int point=rp_auto_start_choice(&trip,new_start,path!=0,hud_now_ms());if(point>=0)selected=point;
  if(moved||!selected||!rp_activate_alternative(&rp_alt[selected]))selected=0;
  if(rp_count>1)rp_cache_choices(selected);
  else if(moved)rp_cached_count=0;
  rp_clear_state();
  return;
 }
 int moved=route_point_d2(route_query_lat,route_query_lon,car_lat(),car_lon())>=ROUTE_FINISH_STALE_D2;
 rp_extract_alternatives(now);
 int selected=rp_selected;
 int point=rp_auto_start_choice(&trip_draft,trip_draft_valid&&trip_draft_start,0,hud_now_ms());if(point>=0)selected=point;
 if(moved||!selected||!rp_activate_alternative(&rp_alt[selected]))selected=0;
 if(rp_count>1)rp_cache_choices(selected);
 else if(moved)rp_cached_count=0;
 trip=trip_draft;
 trip.paused=0;
 if(trip_draft_start)memzero(trip_leg_choices,sizeof(trip_leg_choices));
 rp_commit_itinerary();
 rp_clear_state();
 if(sheet_page&&modal==MOD_NONE)menu_close(now);
 render_background_dirty=1;
}

static void rp_leave_manual(u32 now,int failed){
 if(!trip_manual_preview)return;
 rp_restore_manual();
 if(!failed)trip_discard_draft();
 trip_preview_failed=failed;
 rp_exit_to_driving(now);
 if(failed&&trip_itinerary()->count)rp_open_itinerary(trip_itinerary()->count,now);
}

static void rp_begin_manual(u32 now){
 if(!gps.fix)return;
 int reason=trip_draft_start?RP_REASON_START:RP_REASON_UPDATE;
 rp_prev_trip=trip;
 rp_arm(reason,0);
 trip_manual_preview=TRIP_PREVIEW_ROUTING;
 if(!trip_draft_valid&&route_status==R_READY&&!trip.paused&&rp_cached_valid()){
  rp_enter(now);
 }else if(trip_draft_valid||trip.paused||(!trip_need_route&&route_status!=R_CALC)){
  trip_preview_replaced_route=1;
  if(trip_draft_valid)trip=trip_draft;
  trip.paused=0;
  trip_schedule_route();
 }
}

static void rp_request_manual(u32 now){
 if(trip_manual_preview||trip_start_calculating||(rp_active&&!rp_itinerary_edit)||!trip_itinerary()->count)return;
 trip_start_pending=0;
 rp_close();
 trip_preview_failed=0;
 trip_manual_preview=TRIP_PREVIEW_WAITING;
 rp_begin_manual(now);
}

static void rp_recalculate(void);
static void rp_accept_choices(u32 now,int exit_after){
 if(!rp_active||rp_mode!=RP_MODE_ROUTE||rp_recalc||route_status!=R_READY||!rp_count)return;
 if(rp_requested_leg()>=0){
  for(int i=trip.active_idx+1;i<trip.count;i++){
   if(rp_draft_paths[i]&&!rp_future[i].count&&tp_local_leg(i)&&trip_legs[i].status<TLEG_UNREACHABLE){
    rp_update_pending=exit_after?2:1;rp_serial++;return;
   }
  }
 }
 int active_changed=rp_selected!=rp_applied;
 if(active_changed&&!rp_activate_alternative(&rp_alt[rp_selected])){rp_recalculate();return;}
 rp_applied=rp_selected;
 /* Cache every accepted route. Preserve the tab order in the open preview. */
 rp_cache_choices(rp_applied);
 int choices_changed=0;
 if(trip_draft_start||(!trip_manual_preview&&rp_reason==RP_REASON_START)){
  memzero(trip_leg_choices,sizeof(trip_leg_choices));
  choices_changed=1;
 }
 if(active_changed||rp_draft_paths[trip.active_idx]){
  trip_set_leg_choice(trip.active_idx,rp_alt[rp_selected].path_key);
  choices_changed=1;
 }
 if(rp_future){
  for(int leg=trip.active_idx+1;leg<trip.count;leg++){
   struct RouteOptions*options=&rp_future[leg];
   int selected=rp_find_path(options,rp_draft_paths[leg]);
   if(selected<0)continue;
   const struct RouteAlt*a=&options->alt[selected];
   rp_publish_future(leg,a);
   trip_set_leg_choice(leg,a->path_key);
   options->applied=selected;
   choices_changed=1;
  }
 }
 if(trip_manual_preview)rp_commit_itinerary();
 if(choices_changed)save_trip();
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 rp_update_pending=rp_countdown_active=0;
 /* Accepted changes are live; BACK/MAP must not roll them back. */
 rp_reason=RP_REASON_BROWSE;rp_armed_from_phone=0;
 if(exit_after){rp_exit_to_driving(now);return;}
 if(rp_view()->count>1&&!rp_drawer_open)rp_focus_zone=RP_ZONE_ROUTES;
 rp_fix_dock_focus();
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}
static void rp_confirm(u32 now){rp_accept_choices(now,1);}

static void rp_exit_route_preview(u32 now,int back){
 if(rp_itinerary_edit){if(back&&!(trip_start_pending&&trip_draft_start))trip_discard_draft();rp_exit_to_driving(now);return;}
 if(rp_mode!=RP_MODE_ROUTE){rp_exit_to_driving(now);return;}
 if(rp_update_pending){rp_update_pending=2;return;}
 if(back&&rp_reason==RP_REASON_START&&rp_count){
  /* BACK keeps the default recommendation when the user only compared
   * alternatives. An OK-confirmed choice already uses RP_REASON_BROWSE. */
  rp_selected=0;
  for(int i=1;i<rp_count;i++){
   if(rp_alt[i].rank_ds<rp_alt[rp_selected].rank_ds)rp_selected=i;
  }
  memzero(rp_draft_paths,sizeof(rp_draft_paths));
 }
 if(trip_manual_preview){
  if(trip_draft_valid&&(!back||trip_draft_start)&&!rp_recalc&&route_status==R_READY&&rp_count){rp_confirm(now);return;}
  if(trip_draft_start){
   /* Give the pending itinerary back to normal trip start when the preview
    * is closed during a search. It can finish with the default route. */
   rp_continue_start(now);
   return;
  }
  rp_leave_manual(now,0);
  return;
 }
 if(back&&(rp_reason==RP_REASON_ADD_STOP||rp_reason==RP_REASON_UPDATE)){
  trip=rp_prev_trip;
  save_trip();trip_schedule_route();
  notice_success(ui_tr(rp_reason==RP_REASON_ADD_STOP?"Stop cancelled":"Previous route restored"));
  rp_exit_to_driving(now);
  return;
 }
 if(rp_reason==RP_REASON_BROWSE||rp_recalc||route_status!=R_READY||!rp_count)rp_exit_to_driving(now);
 else rp_confirm(now);
}

static void rp_recalculate(void){
 rp_refresh_trace=0;rp_recalc=1;rp_countdown_active=0;rp_serial++;
 rp_count=0;rp_selected=0;
 if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 rp_frame_pending=1;
 trip_plan_reset();
 rp_armed=1;rp_armed_from_phone=0;
 if(trip_manual_preview)trip_preview_replaced_route=1;
 trip_schedule_route();
 rp_prepare(hud_now_ms());
 render_background_dirty=1;
}

/* Direct live-map trip mutations from Mode 1 / Mode 2 / Explore / Coordinates. */
static void rp_live_new_trip(const char*name,s32 lat,s32 lon,u32 now){
 trip_discard_draft();
 rp_set_sub(RP_SUB_NONE,0,now);
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
 rp_explore_confirm=0;rp_set_crosshair(0,now);
 set_destination(name,lat,lon);
 rp_arm(RP_REASON_START,0);
 rp_mode=RP_MODE_ROUTE;rp_leg=0;rp_recalc=1;rp_count=0;rp_selected=0;
 if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 rp_prepare(now);
 rp_serial++;render_background_dirty=1;
}

static void rp_live_add_stop(const char*name,s32 lat,s32 lon,int ins_index,u32 now){
 if(!trip.active||trip.count>=TRIP_MAX_TARGETS){
  notice_fail(ui_tr(trip.active?"Trip full - stop not added":"No active route"));
  return;
 }
 struct TripState prev=trip;
 trip_discard_draft();
 rp_set_sub(RP_SUB_NONE,0,now);
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
 rp_explore_confirm=0;rp_set_crosshair(0,now);
 int ins=ins_index>=trip.active_idx&&ins_index<=trip.count-1?ins_index:trip.count-1;
 if(!trip_add_stop_at(ins,name,lat,lon)){notice_fail(ui_tr("Stop not added"));return;}
 add_recent(name,lat,lon);
 rp_mode=RP_MODE_ROUTE;
 if(!rp_future)rp_future=s_mmap2(0,sizeof(*rp_future)*TRIP_MAX_TARGETS,PROT_READ_|PROT_WRITE_,MAP_PRIVATE_|MAP_ANONYMOUS_,-1,0);
 else memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 rp_leg=ins;
 if(ins==trip.active_idx){
  rp_prev_trip=prev;
  rp_arm(RP_REASON_ADD_STOP,0);
  rp_recalc=1;rp_count=0;rp_selected=0;
 }else{
  rp_frame_pending=1;
 }
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}

static void rp_live_change_dest(const char*name,s32 lat,s32 lon,u32 now){
 if(!trip.active||!trip.count){rp_live_new_trip(name,lat,lon,now);return;}
 struct TripState prev=trip;
 trip_discard_draft();
 rp_set_sub(RP_SUB_NONE,0,now);
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
 rp_explore_confirm=0;rp_set_crosshair(0,now);
 int last=trip.count-1;
 trip_change_destination(name,lat,lon);
 rp_mode=RP_MODE_ROUTE;
 if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 rp_leg=last;
 if(last==trip.active_idx){
  rp_prev_trip=prev;
  rp_arm(RP_REASON_UPDATE,0);
  rp_recalc=1;rp_count=0;rp_selected=0;
 }else{
  rp_frame_pending=1;
 }
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}

static void rp_live_move_stop(int idx,int dir,u32 now){
 int next=idx+dir;
 if(!trip.active||idx<trip.active_idx||idx>=trip.count||next<trip.active_idx||next>=trip.count)return;
 struct TripTarget tmp=trip.target[idx];
 trip.target[idx]=trip.target[next];
 trip.target[next]=tmp;
 trip.target[trip.count-1].flags&=~TRIP_TGT_VIA;
 struct TripLegChoice ctmp=trip_leg_choices[idx];
 trip_leg_choices[idx]=trip_leg_choices[next];
 trip_leg_choices[next]=ctmp;
 save_trip();
 if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 rp_leg=next;
 if(idx==trip.active_idx||next==trip.active_idx){
  rp_recalculate();
 }else{
  trip_plan_sync();
  rp_frame_pending=1;
  rp_prepare(now);
 }
 rp_serial++;render_background_dirty=1;
}

static void rp_live_set_destination(int idx,u32 now){
 if(!trip.active||idx<trip.active_idx||idx>=trip.count-1)return;
 struct TripTarget tmp=trip.target[idx];
 struct TripLegChoice ctmp=trip_leg_choices[idx];
 for(int i=idx+1;i<trip.count;i++){
  trip.target[i-1]=trip.target[i];
  trip_leg_choices[i-1]=trip_leg_choices[i];
 }
 tmp.flags&=~TRIP_TGT_VIA;
 trip.target[trip.count-1]=tmp;
 trip_leg_choices[trip.count-1]=ctmp;
 save_trip();
 if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 rp_leg=trip.count-1;
 if(idx==trip.active_idx){
  rp_recalculate();
 }else{
  trip_plan_sync();
  rp_frame_pending=1;
  rp_prepare(now);
 }
 rp_serial++;render_background_dirty=1;
}

static void rp_live_remove_stop(int idx,u32 now){
 if(!trip.active||idx<trip.active_idx||idx>=trip.count-1)return;
 for(int i=idx+1;i<trip.count;i++){
  trip.target[i-1]=trip.target[i];
  trip_leg_choices[i-1]=trip_leg_choices[i];
 }
 trip.count--;
 save_trip();
 notice_success(ui_tr("Stop removed"));
 if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
 memzero(rp_draft_paths,sizeof(rp_draft_paths));
 if(rp_leg>=trip.count)rp_leg=trip.count-1;
 if(idx==trip.active_idx){
  rp_recalculate();
 }else{
  trip_plan_sync();
  rp_frame_pending=1;
  rp_prepare(now);
 }
 rp_serial++;render_background_dirty=1;
}

static void rp_on_sheet_closed(int submitted,int action,int focus_leg,u32 now){
 if(!rp_active)return;
 if(rp_itinerary_edit){rp_open_itinerary(submitted?focus_leg:trip_itinerary()->active_idx,now);return;}
 if(!submitted){
  rp_prepare(now);rp_serial++;return;
 }
 /* Coordinates submission may have staged a trip_draft; promote live into Mode 2. */
 if(trip_draft_valid){
  rp_prev_trip=trip;
  int is_new=trip_draft_start;
  trip=trip_draft;trip.paused=0;
  trip_discard_draft();
  if(is_new)memzero(trip_leg_choices,sizeof(trip_leg_choices));
  ni_promote_trip();ni_learning_influenced();
  save_trip();
  add_recent(trip.target[trip.count-1].name,trip.target[trip.count-1].lat,trip.target[trip.count-1].lon);
  rp_mode=RP_MODE_ROUTE;rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
  rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
  rp_leg=(focus_leg>=trip.active_idx&&focus_leg<trip.count)?focus_leg:trip.active_idx;
  rp_arm(is_new?RP_REASON_START:(action==DEST_PICK_ADD_STOP?RP_REASON_ADD_STOP:RP_REASON_UPDATE),0);
  rp_recalculate();
  return;
 }
 if(trip.active&&(action==DEST_PICK_ADD_STOP||action==DEST_PICK_CHANGE_DEST)){
  rp_mode=RP_MODE_ROUTE;rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
  rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
  if(rp_future)memzero(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);
  rp_leg=(focus_leg>=trip.active_idx&&focus_leg<trip.count)?focus_leg:trip.active_idx;
  rp_frame_pending=1;
 }
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}

static void rp_open_picker(int pick_mode,u32 now){
 if(rp_itinerary_edit){
  rp_set_sub(RP_SUB_NONE,0,now);rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
  source_action=flow_action=pick_mode==RP_PICK_ADD_STOP?DEST_PICK_ADD_STOP:pick_mode==RP_PICK_CHANGE_DEST?DEST_PICK_CHANGE_DEST:DEST_PICK_NONE;
  menu_open(P_SOURCE,0,now);return;
 }
 rp_set_sub(RP_SUB_NONE,0,now);
 rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
 rp_pick_mode=pick_mode;
 rp_pick_return_route=(rp_mode==RP_MODE_ROUTE&&trip.active)?1:0;
 rp_mode=RP_MODE_IDLE;
 rp_nearby_in_list=0;
 rp_idle_focus=nrecents>0?RP_IDLE_RECENTS:(nfaves>0?RP_IDLE_FAVES:RP_IDLE_NEARBY);
 rp_set_drawer_kind(rp_idle_focus==RP_IDLE_RECENTS?RP_DRAWER_RECENTS:rp_idle_focus==RP_IDLE_FAVES?RP_DRAWER_FAVES:RP_DRAWER_NEARBY,1,now);
 rp_focus_mode1_place(now);
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}

static void rp_service(u32 now){
 if(ts_active)return;
 /* Unify incoming call handling globally: exit Trips Preview (idle or active),
  * Menu, or Full Map back to Dashboard so the Phone call card takes over. */
 if(dash_call_interrupt(now))return;
 trip_retry_service(now);
 if(trip_match_failed()&&trip_retry_allowed())return;
 if(trip_start_calculating){
  if(route_status>=R_NOFILE)rp_abort_start(now,1);
  return;
 }
 if(trip_start_pending&&gps.fix&&modal==MOD_NONE&&!sheet_page){rp_begin_start();return;}
 if(trip_manual_preview==TRIP_PREVIEW_WAITING){rp_begin_manual(now);return;}
 if(trip_manual_preview==TRIP_PREVIEW_ROUTING&&route_status>=R_NOFILE){
  rp_leave_manual(now,1);return;
 }
 if(!rp_active)return;
 if(rp_itinerary_edit){
  if(!sheet_page&&!trip_itinerary()->count){rp_exit_to_driving(now);return;}
  if(!sheet_page&&!trip_draft_valid&&gps.fix&&route_status==R_READY&&route_n-route_head>=2)rp_open_itinerary(trip.active_idx+rp_drawer_focus,now);
  return;
 }
 if(rp_mode==RP_MODE_SUGGEST){
  if(!rp_suggest_matches()){
   notice_fail(ui_tr("Suggestion unavailable"));
   rp_exit_to_driving(now);
   return;
  }
  rp_follow_car_camera(now);
  return;
 }
 if(rp_mode==RP_MODE_IDLE){rp_follow_car_camera(now);return;}
 if(rp_mode!=RP_MODE_ROUTE)return;
 if(!trip.active){rp_mode=RP_MODE_IDLE;rp_set_drawer_kind(RP_DRAWER_NONE,0,now);rp_frame_car_idle();rp_prepare(now);return;}
 if(rp_recalc){
  if(route_status==R_READY){rp_enter(now);return;}
  if(route_status>=R_NOFILE){rp_refresh_trace=0;rp_recalc=rp_armed=0;rp_serial++;render_background_dirty=1;}
  return;
 }
 if(rp_future&&rp_leg>trip.active_idx&&!rp_view()->count&&trip_legs[rp_leg].status==TLEG_READY&&
    (!tp_local_leg(rp_leg)||!trip_legs[rp_leg].dist_m)){
  rp_fill_future_primary(rp_view(),rp_leg);
  rp_frame_pending=1;
 }
 if(rp_frame_pending&&rp_view()->count){
  rp_frame_pending=0;
  rp_frame_camera();rp_prepare(now);rp_serial++;render_background_dirty=1;
 }
 if(rp_update_pending&&rp_requested_leg()<0){
  int exit_after=rp_update_pending==2;rp_update_pending=0;
  rp_accept_choices(now,exit_after);return;
 }
 if(rp_countdown_active&&!time_before_u32(now,rp_countdown_end)){
  rp_confirm(now);
  return;
 }
 if(!rp_frame_pending)rp_follow_car_camera(now);
}

/* Sub-popover action builder for stops and places. */
enum {
 RPSUB_VIEW_LEG=1, RPSUB_MOVE_UP=2, RPSUB_MOVE_DOWN=3, RPSUB_REMOVE_STOP=4,
 RPSUB_CHANGE_DEST=5, RPSUB_SAVE_FAVE=6, RPSUB_REMOVE_FAVE=7,
 RPSUB_START_ROUTE=8, RPSUB_ADD_STOP=9, RPSUB_ROUTE_NEW=10, RPSUB_RENAME_FAVE=11,
 RPSUB_SET_DEST=12
};
struct RpSubMenu {
 int count;
 u8 id[6];
 const char*label[6];
};
static void rp_build_sub_menu(int kind,struct RpSubMenu*m){
 memzero(m,sizeof(*m));
 if(kind==RP_SUB_STOP){
  const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
  int leg=rp_sub_leg;
  if(leg<t->active_idx||leg>=t->count)return;
  int is_dest=(leg==t->count-1);
  if(!rp_itinerary_edit){m->id[m->count]=RPSUB_VIEW_LEG;m->label[m->count++]=ui_tr("View leg");}
  if(leg>t->active_idx){m->id[m->count]=RPSUB_MOVE_UP;m->label[m->count++]=ui_tr("Move earlier");}
  if(leg<t->count-1){m->id[m->count]=RPSUB_MOVE_DOWN;m->label[m->count++]=ui_tr("Move later");}
  if(is_dest){
   m->id[m->count]=RPSUB_CHANGE_DEST;m->label[m->count++]=ui_tr("Change destination");
  }else{
   m->id[m->count]=RPSUB_SET_DEST;m->label[m->count++]=ui_tr("Set as destination");
   m->id[m->count]=RPSUB_REMOVE_STOP;m->label[m->count++]=ui_tr("Remove stop");
  }
  int is_fave=fave_contains(t->target[leg].lat,t->target[leg].lon)>=0;
  m->id[m->count]=is_fave?RPSUB_REMOVE_FAVE:RPSUB_SAVE_FAVE;
  m->label[m->count++]=ui_tr(is_fave?"Remove favourite":"Save favourite");
 }else if(kind==RP_SUB_PLACE){
  s32 lat=0,lon=0;
  if(rp_sub_place_src==RP_DRAWER_RECENTS&&rp_sub_place_idx<nrecents){lat=recents[rp_sub_place_idx].lat;lon=recents[rp_sub_place_idx].lon;}
  else if(rp_sub_place_src==RP_DRAWER_FAVES&&rp_sub_place_idx<nfaves){lat=faves[rp_sub_place_idx].lat;lon=faves[rp_sub_place_idx].lon;}
  else if(rp_sub_place_src==RP_DRAWER_NEARBY&&rp_sub_place_idx<nearby_count){lat=nearby_pois[rp_sub_place_idx].lat;lon=nearby_pois[rp_sub_place_idx].lon;}
  else return;
  int is_fave=fave_contains(lat,lon)>=0;
  if(rp_pick_mode==RP_PICK_ADD_STOP){
   m->id[m->count]=RPSUB_ADD_STOP;m->label[m->count++]=ui_tr("Add as stop");
   m->id[m->count]=RPSUB_ROUTE_NEW;m->label[m->count++]=ui_tr("Route as new");
  }else if(rp_pick_mode==RP_PICK_CHANGE_DEST){
   m->id[m->count]=RPSUB_CHANGE_DEST;m->label[m->count++]=ui_tr("Change destination");
   m->id[m->count]=RPSUB_ADD_STOP;m->label[m->count++]=ui_tr("Add as stop");
  }else if(rp_pick_mode==RP_PICK_NEW||trip.active){
   m->id[m->count]=RPSUB_ROUTE_NEW;m->label[m->count++]=ui_tr("Route as new");
   m->id[m->count]=RPSUB_ADD_STOP;m->label[m->count++]=ui_tr("Add as stop");
  }else{
   m->id[m->count]=RPSUB_START_ROUTE;m->label[m->count++]=ui_tr("Start route");
  }
  if(rp_sub_place_src==RP_DRAWER_FAVES){
   m->id[m->count]=RPSUB_RENAME_FAVE;m->label[m->count++]=ui_tr("Rename");
   m->id[m->count]=RPSUB_REMOVE_FAVE;m->label[m->count++]=ui_tr("Remove favourite");
  }else{
   m->id[m->count]=is_fave?RPSUB_REMOVE_FAVE:RPSUB_SAVE_FAVE;
   m->label[m->count++]=ui_tr(is_fave?"Remove favourite":"Save favourite");
  }
 }
}

static void rp_glide_mode1_drawer(int next_kind,u32 now){
 struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
 rp_drawer_rect_from=rp_drawer_glided_box(rp_drawer,dock,now);
 rp_drawer=rp_drawer_last=next_kind;
 rp_idle_focus=next_kind==RP_DRAWER_RECENTS?RP_IDLE_RECENTS:next_kind==RP_DRAWER_FAVES?RP_IDLE_FAVES:next_kind==RP_DRAWER_NEARBY?RP_IDLE_NEARBY:RP_IDLE_MORE;
 rp_nearby_in_list=0;
 rp_drawer_focus=0;
 rp_drawer_rect_to=rp_drawer_target_box(next_kind,dock,now);
 rp_drawer_rect_seen=1;
 rp_drawer_x_at=now;
 rp_focus_mode1_place(now);
 rp_prepare(now);rp_serial++;render_background_dirty=1;
}

static int rp_key_sub(int code,u32 now){
 if(code==K_MAP){rp_exit_route_preview(now,0);return 1;}
 if(rp_sub==RP_SUB_CANCEL){
  if(code==K_BACK){rp_set_sub(RP_SUB_NONE,0,now);rp_confirm_remove=-1;return 1;}
  if(code==K_LEFT||code==K_RIGHT||code==K_ROTCCW||code==K_ROTCW||code==K_UP||code==K_DOWN){
   rp_sub_focus^=1;rp_serial++;return 1;
  }
  if(code==K_ENTER){
   int yes=(rp_sub_focus==0),remove=rp_confirm_remove;
   rp_set_sub(RP_SUB_NONE,0,now);
   if(remove>=0){rp_confirm_remove=-1;if(yes){trip_remove_stop(remove);rp_open_itinerary(remove,now);}return 1;}
   if(yes){
    rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
    clear_trip();rp_itinerary_edit=0;
    notice_success(ui_tr("Route cancelled"));
    rp_mode=RP_MODE_IDLE;rp_idle_focus=0;rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;
    rp_count=0;rp_selected=0;rp_leg=-1;
    if(rp_future){s_munmap(rp_future,sizeof(*rp_future)*TRIP_MAX_TARGETS);rp_future=0;}
    if(!freecam)enter_freecam();
    else rp_frame_car_idle();
    rp_prepare(now);rp_serial++;render_background_dirty=1;
   }
   return 1;
  }
  return 1;
 }
 struct RpSubMenu m;rp_build_sub_menu(rp_sub,&m);
 if(!m.count){rp_set_sub(RP_SUB_NONE,0,now);return 1;}
 if(code==K_BACK||(rp_sub==RP_SUB_STOP&&code==K_RIGHT)||(rp_sub==RP_SUB_PLACE&&code==K_LEFT&&rp_sub_place_src!=RP_DRAWER_NEARBY)){
  rp_set_sub(RP_SUB_NONE,0,now);return 1;
 }
 if(code==K_UP||code==K_ROTCCW){rp_sub_focus=wrap_focus(rp_sub_focus,-1,m.count);rp_serial++;return 1;}
 if(code==K_DOWN||code==K_ROTCW){rp_sub_focus=wrap_focus(rp_sub_focus,1,m.count);rp_serial++;return 1;}
 if(code==K_ENTER){
  u8 act=m.id[rp_sub_focus<m.count?rp_sub_focus:0];
  if(rp_sub==RP_SUB_STOP){
   int leg=rp_sub_leg;
   rp_set_sub(RP_SUB_NONE,0,now);
   if(act==RPSUB_VIEW_LEG){
    rp_leg=leg;rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
    rp_frame_pending=1;if(rp_view()->count){rp_frame_pending=0;rp_frame_camera();}
    rp_prepare(now);rp_serial++;render_background_dirty=1;
   }else if(act==RPSUB_MOVE_UP){
    if(rp_itinerary_edit){trip_move_stop(leg,-1);rp_open_itinerary(leg-1,now);return 1;}
    rp_live_move_stop(leg,-1,now);

    rp_drawer_focus=(leg-1-trip.active_idx);
   }else if(act==RPSUB_MOVE_DOWN){
    if(rp_itinerary_edit){trip_move_stop(leg,1);rp_open_itinerary(leg+1,now);return 1;}
    rp_live_move_stop(leg,1,now);

    rp_drawer_focus=(leg+1-trip.active_idx);
   }else if(act==RPSUB_SET_DEST){
    if(rp_itinerary_edit){trip_promote_destination(leg);rp_open_itinerary(trip_itinerary()->count-1,now);return 1;}
    rp_live_set_destination(leg,now);
    rp_drawer_focus=(trip.count-1-trip.active_idx);
   }else if(act==RPSUB_REMOVE_STOP){
    if(rp_itinerary_edit){rp_confirm_remove=leg;rp_set_sub(RP_SUB_CANCEL,1,now);return 1;}
    rp_live_remove_stop(leg,now);
   }else if(act==RPSUB_CHANGE_DEST){
    rp_open_picker(RP_PICK_CHANGE_DEST,now);
   }else if(act==RPSUB_REMOVE_FAVE){
    const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
    int fi=fave_contains(t->target[leg].lat,t->target[leg].lon);
    if(fi>=0)remove_fave(fi);
    rp_prepare(now);rp_serial++;
   }else if(act==RPSUB_SAVE_FAVE){
    const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
    char draft[161];copystr(draft,sizeof(draft),fave_needs_name(t->target[leg].name)?"":t->target[leg].name);
    keyboard_open_fave_name(t->target[leg].lat,t->target[leg].lon);copystr(kbd_text,sizeof(kbd_text),draft);
    rp_fold_drawers_for_menu(now);menu_open(P_NAME,0,now);
   }
   return 1;
  }
  if(rp_sub==RP_SUB_PLACE){
   s32 lat=0,lon=0;char nm[161]="";int is_nb=(rp_sub_place_src==RP_DRAWER_NEARBY);
   int idx=rp_sub_place_idx;
   if(rp_sub_place_src==RP_DRAWER_RECENTS&&idx<nrecents){lat=recents[idx].lat;lon=recents[idx].lon;copystr(nm,sizeof(nm),recents[idx].name);}
   else if(rp_sub_place_src==RP_DRAWER_FAVES&&idx<nfaves){lat=faves[idx].lat;lon=faves[idx].lon;copystr(nm,sizeof(nm),faves[idx].name);}
   else if(is_nb&&idx<nearby_count){lat=nearby_pois[idx].lat;lon=nearby_pois[idx].lon;copystr(nm,sizeof(nm),nearby_pois[idx].name);}
   rp_set_sub(RP_SUB_NONE,0,now);
   if(act==RPSUB_START_ROUTE||act==RPSUB_ROUTE_NEW){
    if(is_nb&&idx<nearby_count)ml_record_poi_use(nearby_pois[idx].kind,lat,lon,nm);
    rp_live_new_trip(nm,lat,lon,now);
   }else if(act==RPSUB_ADD_STOP){
    int ins=trip.count-1;
    if(is_nb&&idx<nearby_count){
     ml_record_poi_use(nearby_pois[idx].kind,lat,lon,nm);
     if(nearby_scope==NEARBY_SCOPE_ROUTE&&trip.active){
      ins=nearby_insert_index(&nearby_pois[idx]);
     }
    }
    rp_live_add_stop(nm,lat,lon,ins,now);
   }else if(act==RPSUB_CHANGE_DEST){
    if(is_nb&&idx<nearby_count)ml_record_poi_use(nearby_pois[idx].kind,lat,lon,nm);
    rp_live_change_dest(nm,lat,lon,now);
   }else if(act==RPSUB_RENAME_FAVE&&rp_sub_place_src==RP_DRAWER_FAVES&&idx<nfaves){
    keyboard_open_fave_rename(idx);
    rp_fold_drawers_for_menu(now);menu_open(P_NAME,0,now);
   }else if(act==RPSUB_SAVE_FAVE){
    char draft[161];copystr(draft,sizeof(draft),fave_needs_name(nm)?"":nm);
    keyboard_open_fave_name(lat,lon);copystr(kbd_text,sizeof(kbd_text),draft);
    rp_fold_drawers_for_menu(now);menu_open(P_NAME,0,now);
   }else if(act==RPSUB_REMOVE_FAVE){
    int fi=(rp_sub_place_src==RP_DRAWER_FAVES)?idx:fave_contains(lat,lon);
    if(fi>=0)remove_fave(fi);
    if(rp_drawer==RP_DRAWER_FAVES&&rp_drawer_focus>=nfaves)rp_drawer_focus=nfaves?nfaves-1:0;
    rp_focus_mode1_place(now);rp_prepare(now);rp_serial++;
   }
   return 1;
  }
 }
 return 1;
}

static int rp_key_drawer(int code,u32 now){
 if(code==K_MAP){rp_exit_route_preview(now,0);return 1;}
 if(code==K_SR||code==K_ESC)return 1;
 if(rp_drawer==RP_DRAWER_OPTIONS){
  if(code==K_BACK){rp_set_drawer_kind(RP_DRAWER_NONE,0,now);rp_frame_camera();return 1;}
  if(code==K_UP||code==K_ROTCCW){rp_drawer_focus=wrap_focus(rp_drawer_focus,-1,rp_option_count());rp_serial++;return 1;}
  if(code==K_DOWN||code==K_ROTCW){rp_drawer_focus=wrap_focus(rp_drawer_focus,1,rp_option_count());rp_serial++;return 1;}
  if(code==K_ENTER||code==K_LEFT||code==K_RIGHT){
   if(rp_drawer_focus==0)pref.avoid_motorways=!pref.avoid_motorways;
   else if(rp_drawer_focus==1)pref.avoid_tolls=!pref.avoid_tolls;
   else if(rp_drawer_focus==2)pref.avoid_ferries=!pref.avoid_ferries;
   else{
    pref.prefer_smooth=!pref.prefer_smooth;prefs_mark_dirty();
    struct RouteOptions*options=rp_view();
    int best=rp_smoothest(options);
    if(best>=0&&!rp_recalc&&!rp_update_pending){
     options->selected=pref.prefer_smooth?best:options->applied;
     rp_frame_camera();
    }
    rp_serial++;return 1;
   }
   prefs_mark_dirty();
   rp_recalculate();
   return 1;
  }
  return 1;
 }
 if(rp_drawer==RP_DRAWER_TRIP){

  const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
  int rem=t->count>t->active_idx?t->count-t->active_idx:0;
  int footer_row=rem;
  int total_rows=footer_row+1;
  if(code==K_BACK){
   if(rp_itinerary_edit){if(!(trip_start_pending&&trip_draft_start))trip_discard_draft();rp_exit_to_driving(now);return 1;}
   rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
   rp_frame_camera();rp_prepare(now);rp_serial++;render_background_dirty=1;
   return 1;
  }
  if(code==K_UP||code==K_ROTCCW||code==K_DOWN||code==K_ROTCW){
   int delta=(code==K_UP||code==K_ROTCCW)?-1:1;
   rp_drawer_focus=wrap_focus(rp_drawer_focus,delta,total_rows);
   int leg_changed=0;
   if(!rp_itinerary_edit&&rp_drawer_focus>=0&&rp_drawer_focus<footer_row){
    int leg=t->active_idx+(rp_drawer_focus);
    if(leg!=rp_leg){
     rp_leg=leg;rp_frame_pending=1;leg_changed=1;
     if(rp_view()->count){rp_frame_pending=0;rp_frame_camera();}
    }
   }
   rp_prepare(now);rp_serial++;if(leg_changed)render_background_dirty=1;
   return 1;
  }
  if(rp_drawer_focus==footer_row){
   if(code==K_LEFT||code==K_RIGHT){
    rp_trip_footer_focus=wrap_focus(rp_trip_footer_focus,code==K_LEFT?-1:1,3);
    rp_serial++;return 1;
   }
   if(code==K_ENTER){
    if(rp_trip_footer_focus==0){
     if(t->count<TRIP_MAX_TARGETS)rp_open_picker(RP_PICK_ADD_STOP,now);
     else notice_fail(ui_tr("Trip full - stop not added"));
    }else if(rp_trip_footer_focus==1){
     if(rp_itinerary_edit)rp_request_manual(now);else rp_open_picker(RP_PICK_NEW,now);
    }else{
     rp_confirm_remove=-1;rp_set_sub(RP_SUB_CANCEL,1,now);
    }
    return 1;
   }
   return 1;
  }
  /* Stop row focused: LEFT opens the left-side options popover (RIGHT closes it). */
  if(code==K_ENTER||code==K_LEFT){
   int leg=t->active_idx+(rp_drawer_focus);
   if(leg>=t->active_idx&&leg<t->count){
    rp_sub_leg=leg;
    rp_set_sub(RP_SUB_STOP,1,now);
   }
   return 1;
  }
  return 1;
 }
 /* Mode 1 dock order: Recents, Favourites, Nearby, Explore (drawer closes), More */
 static const int tab_order[5]={RP_DRAWER_RECENTS,RP_DRAWER_FAVES,RP_DRAWER_NEARBY,RP_DRAWER_NONE,RP_DRAWER_MORE};
 if(code==K_BACK){
  if(rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list){
   int had_pin=rp_pin_valid;
   rp_nearby_in_list=0;rp_drawer_focus=nearby_category;rp_pin_valid=0;
   struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
   rp_drawer_rect_from=rp_drawer_glided_box(rp_drawer,dock,now);
   rp_drawer_rect_to=rp_drawer_target_box(rp_drawer,dock,now);
   rp_drawer_rect_seen=1;rp_drawer_x_at=now;
   if(had_pin)rp_frame_car_idle();
   rp_prepare(now);rp_serial++;render_background_dirty=1;
   return 1;
  }
  int had_pin=rp_pin_valid;
  rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
  if(had_pin)rp_frame_car_idle();
  return 1;
 }
 if(code==K_LEFT||code==K_RIGHT){
  int cur_i=0;for(int i=0;i<5;i++)if(tab_order[i]==rp_drawer)cur_i=i;
  int next_i=wrap_focus(cur_i,code==K_LEFT?-1:1,5);
  if(tab_order[next_i]==RP_DRAWER_NONE){
   int had_pin=rp_pin_valid;
   rp_set_drawer_kind(RP_DRAWER_NONE,0,now);
   rp_idle_focus=RP_IDLE_EXPLORE;
   rp_pin_valid=0;
   if(had_pin)rp_frame_car_idle();
   rp_prepare(now);rp_serial++;render_background_dirty=1;
  }else{
   rp_glide_mode1_drawer(tab_order[next_i],now);
  }
  return 1;
 }
 if(rp_drawer==RP_DRAWER_MORE){
  int has_last=ts_has_receipt()?1:0;
  int count=1+rp_option_count()+has_last;
  if(code==K_UP||code==K_ROTCCW||code==K_DOWN||code==K_ROTCW){
   rp_drawer_focus=wrap_focus(rp_drawer_focus,(code==K_UP||code==K_ROTCCW)?-1:1,count);
   rp_serial++;return 1;
  }
  if(code==K_ENTER){
   if(rp_drawer_focus==0){
    int act=rp_pick_mode==RP_PICK_ADD_STOP?DEST_PICK_ADD_STOP:(rp_pick_mode==RP_PICK_CHANGE_DEST?DEST_PICK_CHANGE_DEST:DEST_PICK_NONE);
    rp_fold_drawers_for_menu(now);
    coordinates_open(act);
    menu_open(P_COORD,0,now);
   }else if(has_last&&rp_drawer_focus==1){
    rp_fold_drawers_for_menu(now);
    ts_open(3,now);
   }else{
    int opt=rp_drawer_focus-(1+has_last);
    if(opt==0)pref.avoid_motorways=!pref.avoid_motorways;
    else if(opt==1)pref.avoid_tolls=!pref.avoid_tolls;
    else if(opt==2)pref.avoid_ferries=!pref.avoid_ferries;
    else pref.prefer_smooth=!pref.prefer_smooth;
    prefs_mark_dirty();rp_serial++;
   }
   return 1;
  }
  return 1;
 }
 if(rp_drawer==RP_DRAWER_NEARBY&&!rp_nearby_in_list){
  if(code==K_UP||code==K_ROTCCW||code==K_DOWN||code==K_ROTCW){
   rp_drawer_focus=wrap_focus(rp_drawer_focus,(code==K_UP||code==K_ROTCCW)?-1:1,NEARBY_CAT_COUNT);
   rp_prepare(now);rp_serial++;return 1;
  }
  if(code==K_ENTER){
   struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
   rp_drawer_rect_from=rp_drawer_glided_box(rp_drawer,dock,now);
   nearby_scan(rp_drawer_focus);
   now=hud_now_ms();
   rp_nearby_in_list=1;rp_drawer_focus=0;
   rp_drawer_rect_to=rp_drawer_target_box(rp_drawer,dock,now);
   rp_drawer_rect_seen=1;rp_drawer_x_at=now;
   rp_focus_mode1_place(now);
   rp_prepare(now);rp_serial++;render_background_dirty=1;
   return 1;
  }
  return 1;
 }
 /* Recents, Favourites, or Nearby POI list */
 int count=rp_drawer==RP_DRAWER_RECENTS?nrecents:rp_drawer==RP_DRAWER_FAVES?nfaves:nearby_count;
 if(count>0&&(code==K_UP||code==K_ROTCCW||code==K_DOWN||code==K_ROTCW)){
  rp_drawer_focus=wrap_focus(rp_drawer_focus,(code==K_UP||code==K_ROTCCW)?-1:1,count);
  rp_focus_mode1_place(now);
  rp_prepare(now);rp_serial++;render_background_dirty=1;
  return 1;
 }
 if(count>0&&code==K_ENTER){
  rp_sub_place_src=rp_drawer;
  rp_sub_place_idx=rp_drawer_focus;
  rp_set_sub(RP_SUB_PLACE,1,now);
  return 1;
 }
 return 1;
}

static void rp_focus_snapshot(int*group,int*index){
 if(!rp_active){*group=0;*index=0;return;}
 if(rp_sub_open){*group=100+rp_sub;*index=rp_sub_focus;return;}
 if(rp_drawer_open){
  if(rp_drawer==RP_DRAWER_TRIP){
   const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
   int rem=t->count>t->active_idx?t->count-t->active_idx:0;
   if(rp_drawer_focus==rem){*group=210;*index=rp_trip_footer_focus;return;}
  }
  *group=200+rp_drawer*2+(rp_drawer==RP_DRAWER_NEARBY?rp_nearby_in_list:0);
  *index=rp_drawer_focus;return;
 }
 if(rp_mode==RP_MODE_SUGGEST){*group=300;*index=rp_sug_focus;return;}
 if(rp_mode==RP_MODE_EXPLORE&&rp_explore_confirm){*group=310;*index=rp_explore_focus;return;}
 if(rp_mode==RP_MODE_IDLE){*group=320;*index=rp_idle_focus;return;}
 if(rp_mode==RP_MODE_ROUTE){
  *group=330;
  *index=(rp_focus_zone==RP_ZONE_ROUTES&&rp_choice_tabs())?rp_view()->selected:(10+rp_action_focus);
  return;
 }
 *group=0;*index=0;
}
static int rp_key_inner(int code,u32 now);
static int rp_key(int code,u32 now){
 if(!rp_active)return 0;
 int g0=0,i0=0;rp_focus_snapshot(&g0,&i0);
 int handled=rp_key_inner(code,now);
 if(handled&&rp_active){
  int g1=0,i1=0;rp_focus_snapshot(&g1,&i1);
  if(g1&&(g1!=g0||i1!=i0)){
   rp_interaction_at=now;
   rp_focus_from=i1*256;
   rp_focus_group=g1;rp_focus_old=rp_focus_cur=i1;rp_focus_at=0;
  }
 }
 return handled;
}
static int rp_key_inner(int code,u32 now){
 if(!rp_active)return 0;
 int countdown_ok=rp_mode==RP_MODE_ROUTE&&rp_countdown_active&&code==K_ENTER&&
  !rp_drawer_open&&!rp_sub_open&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_START;
 rp_countdown_active=0;
 /* MENU dismisses the preview without accepting a draft or changing
  * the driving view. MAP and OK retain their route selection semantics. */
 if(code==K_MENU){
  rp_exit_to_driving(now);
  menu_open(P_SETTINGS,0,now);return 1;
 }
 if(countdown_ok){rp_accept_choices(now,0);return 1;}
 if(rp_mode==RP_MODE_ROUTE)rp_fix_dock_focus();
 if(rp_sub_open)return rp_key_sub(code,now);
 if(rp_drawer_open)return rp_key_drawer(code,now);

 /* Mode 4 — Merged Explore Pan + Sleek Bottom Point Capsule */
 if(rp_mode==RP_MODE_EXPLORE){
  if(code==K_MAP){rp_exit_to_driving(now);return 1;}
  if(rp_explore_confirm){
   if(code==K_BACK){
    rp_explore_confirm=0;rp_set_crosshair(1,now);rp_prepare(now);rp_serial++;return 1;
   }
   if(code==K_LEFT||code==K_RIGHT||code==K_ROTCCW||code==K_ROTCW||code==K_UP||code==K_DOWN){
    rp_explore_focus^=1;rp_serial++;return 1;
   }
   if(code==K_ENTER){
    const char*nm=rp_explore_name[0]?rp_explore_name:"MAP POINT";
    if(rp_pick_mode==RP_PICK_CHANGE_DEST){
     if(rp_explore_focus==0)rp_live_change_dest(nm,cam_lat,cam_lon,now);
     else{rp_explore_confirm=0;rp_set_crosshair(1,now);rp_prepare(now);rp_serial++;}
    }else if(rp_pick_mode==RP_PICK_ADD_STOP||(rp_pick_mode==RP_PICK_NONE&&trip.active)){
     if(rp_explore_focus==0)rp_live_add_stop(nm,cam_lat,cam_lon,trip.count-1,now);
     else rp_live_new_trip(nm,cam_lat,cam_lon,now);
    }else{
     if(rp_explore_focus==0)rp_live_new_trip(nm,cam_lat,cam_lon,now);
     else{rp_explore_confirm=0;rp_set_crosshair(1,now);rp_prepare(now);rp_serial++;}
    }
    return 1;
   }
   return 1;
  }
  if(code==K_BACK){
   if(rp_explore_from_hub){
    rp_mode=RP_MODE_IDLE;rp_idle_focus=RP_IDLE_EXPLORE;
    rp_frame_car_idle();
    rp_set_crosshair(0,now);rp_prepare(now);rp_serial++;render_background_dirty=1;
   }else rp_exit_to_driving(now);
   return 1;
  }
  if(code==K_UP||code==K_DOWN||code==K_LEFT||code==K_RIGHT){
   pan_freecam((code==K_RIGHT)-(code==K_LEFT),(code==K_UP)-(code==K_DOWN));
   rp_serial++;render_background_dirty=1;return 1;
  }
  if(code==K_SR||code==K_ESC||code==K_ROTCW||code==K_ROTCCW){
   freecam_stop_framing();
   int up=(code==K_SR||code==K_ROTCW);
   int z=active_zoom(),lo=mapok?(int)mh.minlvl:0,next=z+(up?1:-1);
   if(next>=lo&&next<=MAX_EXPLORE_ZOOM){freecam_zoom=next;render_background_dirty=1;}
   return 1;
  }
  if(code==K_ENTER){
   rp_explore_name[0]=0;
   ml_resolve_point_name((struct MobPoint){cam_lat,cam_lon},0,rp_explore_name,sizeof(rp_explore_name));
   now=hud_now_ms();
   rp_explore_confirm=1;rp_explore_focus=0;
   rp_set_crosshair(0,now);rp_prepare(now);rp_serial++;return 1;
  }
  return 1;
 }


 /* Mode 5 — Sleek On-Map Usual Parking / Usual Stop Preview */
 if(rp_mode==RP_MODE_SUGGEST){
  if(code==K_MAP||code==K_BACK){rp_exit_to_driving(now);return 1;}
  if(code==K_LEFT||code==K_RIGHT||code==K_ROTCCW||code==K_ROTCW){
   rp_sug_focus^=1;rp_prepare(now);rp_serial++;render_background_dirty=1;return 1;
  }
  if(code==K_SR||code==K_ESC)return 1;
  if(code==K_ENTER){
   if(rp_suggest_matches()){
    if(rp_sug_focus==1){
     if(rp_sug_kind==RP_SUG_PARKING){
      const char*nm=rp_sug_name[0]?rp_sug_name:"PARKING";
      s32 la=rp_sug_point.lat,lo=rp_sug_point.lon;
      ml_guided_target_valid=0;ml_park_valid=0;
      trip_change_destination_notice(nm,la,lo,ui_tr("Usual parking selected"));
     }else{
      const char*nm=rp_sug_name[0]?rp_sug_name:"MAP POINT";
      s32 la=rp_sug_point.lat,lo=rp_sug_point.lon;
      ml_stop_valid=0;
      if(trip_add_stop(nm,la,lo))add_recent(nm,la,lo);
     }
    }else{
     if(rp_sug_kind==RP_SUG_PARKING)ml_decline_parking_offer();
     else ml_decline_stop_offer();
    }
   }
   rp_exit_to_driving(now);
   return 1;
  }
  return 1;
 }

 /* Mode 1 — Idle Trip Hub / Place Picker (drawers closed) */
 if(rp_mode==RP_MODE_IDLE){
  if(code==K_MAP){rp_exit_to_driving(now);return 1;}
  if(code==K_BACK){
   if(rp_pick_return_route&&trip.active){
    rp_pick_mode=RP_PICK_NONE;rp_pick_return_route=0;rp_pin_valid=0;
    rp_mode=RP_MODE_ROUTE;rp_frame_camera();rp_prepare(now);rp_serial++;render_background_dirty=1;
   }else rp_exit_to_driving(now);
   return 1;
  }
  if(code==K_LEFT||code==K_ROTCCW||code==K_RIGHT||code==K_ROTCW){
   rp_idle_focus=wrap_focus(rp_idle_focus,(code==K_LEFT||code==K_ROTCCW)?-1:1,RP_IDLE_COUNT);
   rp_serial++;return 1;
  }
  if(code==K_SR||code==K_ESC)return 1;
  if(code==K_ENTER||code==K_UP){
   if(rp_idle_focus==RP_IDLE_EXPLORE){
    rp_enter_explore_from_hub(now);
    return 1;
   }
   int kind=rp_idle_focus==RP_IDLE_RECENTS?RP_DRAWER_RECENTS:rp_idle_focus==RP_IDLE_FAVES?RP_DRAWER_FAVES:rp_idle_focus==RP_IDLE_NEARBY?RP_DRAWER_NEARBY:RP_DRAWER_MORE;
   rp_nearby_in_list=0;
   rp_set_drawer_kind(kind,1,now);
   rp_focus_mode1_place(now);
   return 1;
  }
  return 1;
 }

 /* Mode 2 — Active Trip & Route Preview (drawers closed) */
 if(code==K_ENTER){
  if(rp_focus_zone==RP_ZONE_ACTIONS){
   if(rp_action_focus==RP_ACT_TRIP){
    rp_set_drawer_kind(RP_DRAWER_TRIP,1,now);

    rp_drawer_focus=(rp_leg>=trip.active_idx?rp_leg-trip.active_idx:0);
    rp_frame_camera();rp_prepare(now);rp_serial++;render_background_dirty=1;
    return 1;
   }
   if(rp_action_focus==RP_ACT_OPTIONS){rp_set_drawer_kind(RP_DRAWER_OPTIONS,1,now);rp_frame_camera();return 1;}
  }
  if(!rp_recalc&&rp_focus_zone==RP_ZONE_ROUTES&&rp_choice_tabs())rp_accept_choices(now,0);
  return 1;
 }
 if(code==K_BACK||code==K_MAP){rp_exit_route_preview(now,code==K_BACK);return 1;}
 if(code==K_SR||code==K_ESC)return 1;
 struct RouteOptions*options=rp_view();
 if(code==K_LEFT||code==K_ROTCCW||code==K_RIGHT||code==K_ROTCW){
  int delta=(code==K_LEFT||code==K_ROTCCW)?-1:1;
  int nroutes=rp_choice_tabs();
  int total=nroutes+2+rp_show_confirm_button();
  int slot=(rp_focus_zone==RP_ZONE_ROUTES&&nroutes)?options->selected:(nroutes+rp_action_focus);
  slot=wrap_focus(slot,delta,total);
  int was=options->selected;
  if(slot<nroutes){
   rp_focus_zone=RP_ZONE_ROUTES;
   options->selected=slot;
  }else{
   rp_focus_zone=RP_ZONE_ACTIONS;
   rp_action_focus=slot-nroutes;
  }
  if(was!=options->selected){
   if(rp_leg>=0)rp_draft_paths[rp_leg]=options->alt[options->selected].path_key;
   rp_frame_camera();
   rp_prepare(now);
   render_background_dirty=1;
  }
  rp_serial++;return 1;
 }
 if(code==K_UP||code==K_DOWN){
  if(code==K_UP&&rp_focus_zone==RP_ZONE_ACTIONS&&
     (rp_choice_tabs()||!rp_future||trip.count-trip.active_idx<=1)){
   if(rp_action_focus==RP_ACT_TRIP){
    rp_set_drawer_kind(RP_DRAWER_TRIP,1,now);

    rp_drawer_focus=(rp_leg>=trip.active_idx?rp_leg-trip.active_idx:0);
    rp_frame_camera();rp_prepare(now);rp_serial++;render_background_dirty=1;
    return 1;
   }
   if(rp_action_focus==RP_ACT_OPTIONS){rp_set_drawer_kind(RP_DRAWER_OPTIONS,1,now);rp_frame_camera();return 1;}
  }
  int rem=trip.count-trip.active_idx;
  if(rp_future&&rem>1){
   int idx=wrap_focus(rp_leg-trip.active_idx,code==K_UP?-1:1,rem);
   rp_leg=trip.active_idx+idx;
   rp_frame_pending=1;
   if(rp_view()->count){
    rp_frame_pending=0;rp_frame_camera();
    rp_focus_zone=rp_view()->count>1?RP_ZONE_ROUTES:RP_ZONE_ACTIONS;
   }
   rp_prepare(now);rp_serial++;render_background_dirty=1;
   return 1;
  }
  if(code==K_UP){
   rp_focus_zone=RP_ZONE_ACTIONS;rp_action_focus=RP_ACT_OPTIONS;
   rp_set_drawer_kind(RP_DRAWER_OPTIONS,1,now);rp_frame_camera();
   return 1;
  }
  if(options->count>1){
   rp_focus_zone=(rp_focus_zone==RP_ZONE_ROUTES)?RP_ZONE_ACTIONS:RP_ZONE_ROUTES;
   if(rp_focus_zone==RP_ZONE_ACTIONS)rp_action_focus=RP_ACT_TRIP;
   rp_serial++;
  }
  return 1;
 }
 return 1;
}

/* --- Map Polylines, Diversion Emphasis & Place/POI Pin Rendering --- */
static int rp_leg_polyline(int leg,const s32**lat,const s32**lon,int*n){
 if(leg<trip.active_idx||leg>=trip.count)return 0;
 if(leg==trip.active_idx){
  if(!rp_main.count)return 0;
  const struct RouteAlt*a=&rp_main.alt[rp_main.selected];
  if(a->pt_n<2)return 0;
  *lat=a->pt_lat;*lon=a->pt_lon;*n=(int)a->pt_n;
  return 1;
 }
 if(rp_future&&rp_future[leg].count){
  const struct RouteAlt*a=&rp_future[leg].alt[rp_future[leg].selected];
  if(a->pt_n<2)return 0;
  *lat=a->pt_lat;*lon=a->pt_lon;*n=(int)a->pt_n;
  return 1;
 }
 if(trip_legs[leg].status==TLEG_READY&&trip_legs[leg].pt_n>=2){
  u16 off=trip_legs[leg].pt_off;
  *lat=&trip_future_lat[off];*lon=&trip_future_lon[off];*n=(int)trip_legs[leg].pt_n;
  return 1;
 }
 return 0;
}

static int rp_leg_draw_span(int leg,const s32**lat,const s32**lon,int*n,int*has_head,s32*head_lat,s32*head_lon){
 *has_head=0;
 if(leg<trip.active_idx||leg>=trip.count)return 0;
 if(leg==trip.active_idx){
  if(!rp_main.count)return 0;
  int sel=rp_main.selected;
  const struct RouteAlt*a=&rp_main.alt[sel];
  if(a->pt_n<2)return 0;
  int h=(int)rp_alt_head[sel];
  if(h>=(int)a->pt_n-1)h=(int)a->pt_n-2;
  if(rp_alt_on_route[sel]){
   *has_head=1;*head_lat=rp_alt_proj_lat[sel];*head_lon=rp_alt_proj_lon[sel];
   *lat=&a->pt_lat[h+1];*lon=&a->pt_lon[h+1];*n=(int)a->pt_n-(h+1);
  }else{
   *lat=&a->pt_lat[h];*lon=&a->pt_lon[h];*n=(int)a->pt_n-h;
  }
  return 1;
 }
 return rp_leg_polyline(leg,lat,lon,n);
}

static void rp_stroke_polyline_head(int has_head,s32 head_lat,s32 head_lon,const s32*lat,const s32*lon,int n,int z,u16 col,int wid){
 int x[255],y[255],k=0;
 if(has_head){
  map_project_q8(head_lat,head_lon,z,&x[k],&y[k]);
  k++;
 }
 for(int i=0;i<n;i++){
  if(!(i&31))render_checkpoint();
  map_project_q8(lat[i],lon[i],z,&x[k],&y[k]);
  k++;
  if(k==255){
   route_stroke_w4(x,y,k,col,wid,z);
   x[0]=x[k-1];y[0]=y[k-1];k=1;
  }
 }
 if(k>1)route_stroke_w4(x,y,k,col,wid,z);
}

static void rp_draw_endpoint_dot(s32 lat,s32 lon,int z,u16 col,int inner,int via){
 int x,y;
 map_project_q8(lat,lon,z,&x,&y);
 if(x<6*256||x>(W-6)*256||y<6*256||y>(H-6)*256)return;
 if(via){map_dot_q8(x,y,col,3);return;}
 map_dot_q8(x,y,col,5);map_dot_q8(x,y,C_MAP_BG,3);
 if(inner)map_dot_q8(x,y,col,1);
}


static void rp_stroke_current_route_coloured(int z,u16 cas_col,u16 core_col,int wid_q4,int cas_q4,int mask_slot){
 if(route_status!=R_READY||route_n-route_head<2)return;
 int s,e;route_draw_window(&s,&e);if(s>e)return;
 for(int pass=0;pass<2;pass++){
  int is_cas=(pass==0);
  u16 col=is_cas?cas_col:core_col;
  int wid=is_cas?(wid_q4+cas_q4*2):wid_q4;
  map_mask_begin(is_cas?MAP_MASK_ROUTE_CASING:2);map_mask_select(mask_slot);
  int x[255],y[255],n=1;
  route_project_vertex(s-1,z,&x[0],&y[0]);
  for(int i=s;i<=e;i++){
   if(!(i&31))render_checkpoint();
   map_project_q8(route_lat[i],route_lon[i],z,&x[n],&y[n]);
   n++;
   if(n==255){route_stroke_w4(x,y,n,col,wid,z);x[0]=x[n-1];y[0]=y[n-1];n=1;}
  }
  if(n>1)route_stroke_w4(x,y,n,col,wid,z);
  map_mask_end();
 }
}

static void rp_stroke_suggest_proposed(int z,u16 cas_col,u16 core_col,int wid_q4,int cas_q4,int mask_slot){
 /* Always draw only leg 0 (car -> proposed parking/stop) so selecting Add stop
  * highlights only the route to the new stop in active colour while the
  * original route stays purple underneath. */
 for(int pass=0;pass<2;pass++){
  int is_cas=(pass==0);
  u16 col=is_cas?cas_col:core_col;
  int wid=is_cas?(wid_q4+cas_q4*2):wid_q4;
  map_mask_begin(is_cas?MAP_MASK_ROUTE_CASING:2);map_mask_select(mask_slot);
  if(rp_sug_leg[0].valid&&rp_sug_leg[0].pt_n>=2){
   rp_stroke_polyline_head(0,0,0,rp_sug_leg[0].pt_lat,rp_sug_leg[0].pt_lon,(int)rp_sug_leg[0].pt_n,z,col,wid);
  }else{
   s32 fb_la[2],fb_lo[2];
   fb_la[0]=gps.fix?car_lat():(route_n>route_head?route_lat[route_head]:rp_sug_point.lat);
   fb_lo[0]=gps.fix?car_lon():(route_n>route_head?route_lon[route_head]:rp_sug_point.lon);
   fb_la[1]=rp_sug_point.lat;fb_lo[1]=rp_sug_point.lon;
   rp_stroke_polyline_head(0,0,0,fb_la,fb_lo,2,z,col,wid);
  }
  map_mask_end();
 }
}

static void rp_draw_parking_badge(s32 lat,s32 lon,int z,u16 ring_col,u16 cas_col){
 int xq,yq;map_project_q8(lat,lon,z,&xq,&yq);
 int x=(xq+128)>>8,y=(yq+128)>>8;
 if(x<12||x>W-12||y<12||y>H-12)return;
 round_rect(x-10,y-10,20,20,6,cas_col,15);
 round_rect(x-9,y-9,18,18,5,ring_col,15);
 poi_icon(nearby_kind_for_cat(NEARBY_CAT_PARKING),x,y);
}

static void rp_draw_suggest_routes(int z){
 if(!trip.active||trip.count<=trip.active_idx)return;
 int rw4=route_width_q4(z);if(rw4<56)rw4=56;
 int rcas4=z>=6?16:12;
 int fw4=(rw4*3)/4;if(fw4<42)fw4=42;
 int fcas4=z>=6?14:10;

 /* Selected route draws on top in active C_ROUTE colour; deselected route draws
  * underneath in the exact same purple (C_ROUTE_FUTURE) used elsewhere. */
 draw_future_trip_overlay(z,rw4,rcas4,2);
 if(rp_sug_focus==1){
  /* Proposed (Parking / Add stop) selected; Current route deselected in purple. */
  rp_stroke_current_route_coloured(z,C_ROUTE_FUTURE_CASING,C_ROUTE_FUTURE,fw4,fcas4,3);
  rp_stroke_suggest_proposed(z,C_ROUTE_CASING,C_ROUTE,rw4,rcas4,0);
 }else{
  /* Current route selected; Proposed (Parking / Add stop) deselected in purple. */
  rp_stroke_suggest_proposed(z,C_ROUTE_FUTURE_CASING,C_ROUTE_FUTURE,fw4,fcas4,3);
  rp_stroke_current_route_coloured(z,C_ROUTE_CASING,C_ROUTE,rw4,rcas4,0);
 }
}

static void rp_draw_suggest_markers(int z){
 if(!trip.active||trip.count<=trip.active_idx)return;
 s32 dst_la=route_status==R_READY&&route_n>=2?route_lat[route_n-1]:trip.target[trip.count-1].lat;
 s32 dst_lo=route_status==R_READY&&route_n>=2?route_lon[route_n-1]:trip.target[trip.count-1].lon;
 s32 park_la=rp_sug_leg[0].valid&&rp_sug_leg[0].pt_n>=2?rp_sug_leg[0].pt_lat[rp_sug_leg[0].pt_n-1]:rp_sug_point.lat;
 s32 park_lo=rp_sug_leg[0].valid&&rp_sug_leg[0].pt_n>=2?rp_sug_leg[0].pt_lon[rp_sug_leg[0].pt_n-1]:rp_sug_point.lon;
 if(rp_sug_focus==1){
  rp_draw_endpoint_dot(dst_la,dst_lo,z,C_ROUTE_FUTURE,1,0);
  if(rp_sug_kind==RP_SUG_PARKING){
   rp_draw_parking_badge(park_la,park_lo,z,C_ROUTE,C_ROUTE_CASING);
  }else{
   rp_draw_endpoint_dot(park_la,park_lo,z,C_ROUTE,0,0);
  }
 }else{
  if(rp_sug_kind==RP_SUG_PARKING){
   rp_draw_parking_badge(park_la,park_lo,z,C_ROUTE_FUTURE,C_ROUTE_FUTURE_CASING);
  }else{
   rp_draw_endpoint_dot(park_la,park_lo,z,C_ROUTE_FUTURE,0,0);
  }
  rp_draw_endpoint_dot(dst_la,dst_lo,z,C_ROUTE,1,0);
 }
}

static void rp_draw_routes(int z){
 if(!rp_active)return;
 if(rp_mode==RP_MODE_SUGGEST){rp_draw_suggest_routes(z);return;}

 if(rp_mode!=RP_MODE_ROUTE||!trip.active||trip.count<=trip.active_idx)return;
 if(rp_recalc){
  if(rp_refresh_trace&&rp_armed&&rp_reason==RP_REASON_BROWSE&&route_status<R_NOFILE){
   const struct RouteAlt*a=&rp_alt[0];
   int wid=route_width_q4(z);if(wid<56)wid=56;
   for(int pass=0;pass<2;pass++){
    map_mask_begin(pass?2:MAP_MASK_ROUTE_CASING);map_mask_select(0);
    rp_stroke_polyline_head(0,0,0,a->pt_lat,a->pt_lon,a->pt_n,z,pass?C_ROUTE:C_ROUTE_CASING,
                            pass?wid:wid+(z>=6?32:24));
    map_mask_end();
   }
  }
  return;
 }
 int cur_leg=rp_future&&rp_leg>trip.active_idx?rp_leg:trip.active_idx;
 int rw4=route_width_q4(z);
 if(rw4<56)rw4=56;
 int rcas4=z>=6?16:12;
 int fw4=(rw4*3)/4;
 if(fw4<42)fw4=42;
 int fcas4=z>=6?14:10;

 int has_other=0;
 for(int leg=trip.active_idx;leg<trip.count;leg++){
  const s32*lat,*lon;int n;
  if(leg!=cur_leg&&rp_leg_polyline(leg,&lat,&lon,&n)){has_other=1;break;}
 }
 if(has_other){
  for(int pass=0;pass<2;pass++){
   int is_cas=(pass==0);
   u16 col=is_cas?C_ROUTE_FUTURE_CASING:C_ROUTE_FUTURE;
   int wid=is_cas?(fw4+fcas4*2):fw4;
   map_mask_begin(is_cas?MAP_MASK_ROUTE_CASING:2);
   map_mask_select(3);
   for(int leg=trip.active_idx;leg<trip.count;leg++){
    if(leg==cur_leg)continue;
    const s32*lat,*lon;int n,has_head;s32 hla,hlo;
    if(!rp_leg_draw_span(leg,&lat,&lon,&n,&has_head,&hla,&hlo))continue;
    rp_stroke_polyline_head(has_head,hla,hlo,lat,lon,n,z,col,wid);
   }
   map_mask_end();
  }
  for(int leg=trip.active_idx;leg<trip.count;leg++){
   if(leg==cur_leg)continue;
   const s32*lat,*lon;int n,has_head;s32 hla,hlo;
   if(!rp_leg_draw_span(leg,&lat,&lon,&n,&has_head,&hla,&hlo))continue;
   if(leg==trip.active_idx)rp_draw_endpoint_dot(has_head?hla:lat[0],has_head?hlo:lon[0],z,C_ROUTE_FUTURE,0,0);
   int is_final=(leg==trip.count-1);
   int is_via=(trip.target[leg].flags&TRIP_TGT_VIA)&&!is_final;
   rp_draw_endpoint_dot(lat[n-1],lon[n-1],z,C_ROUTE_FUTURE,is_final,is_via);
  }
 }

 const s32*lat,*lon;int n,has_head;s32 hla,hlo;
 if(!rp_leg_draw_span(cur_leg,&lat,&lon,&n,&has_head,&hla,&hlo))return;
 const s32*atlas_la=0,*atlas_lo=0;
 int atlas_pts=(cur_leg==trip.active_idx)?rp_atlas_tail_points(&atlas_la,&atlas_lo,lat[n-1],lon[n-1]):0;
 map_mask_begin(MAP_MASK_ROUTE_CASING);map_mask_select(0);
 rp_stroke_polyline_head(has_head,hla,hlo,lat,lon,n,z,C_ROUTE_CASING,rw4+rcas4*2);
 if(atlas_pts>=2)rp_stroke_polyline_head(0,0,0,atlas_la,atlas_lo,atlas_pts,z,C_ROUTE_CASING,rw4+rcas4*2);
 map_mask_end();
 map_mask_begin(2);map_mask_select(0);
 rp_stroke_polyline_head(has_head,hla,hlo,lat,lon,n,z,C_ROUTE,rw4);
 if(atlas_pts>=2)rp_stroke_polyline_head(0,0,0,atlas_la,atlas_lo,atlas_pts,z,C_ROUTE,rw4);
 map_mask_end();
 rp_draw_endpoint_dot(has_head?hla:lat[0],has_head?hlo:lon[0],z,C_ROUTE,0,0);
 if(atlas_pts>=2)rp_draw_endpoint_dot(atlas_la[atlas_pts-1],atlas_lo[atlas_pts-1],z,C_ROUTE,1,0);
 else rp_draw_endpoint_dot(lat[n-1],lon[n-1],z,C_ROUTE,1,0);
}

static void rp_draw_map_pins(int z){
 if(!rp_active)return;
 if(rp_mode==RP_MODE_SUGGEST){rp_draw_suggest_markers(z);return;}
 if(rp_mode!=RP_MODE_IDLE)return;
 if(rp_drawer_open&&rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list&&nearby_count>0){
  for(int i=0;i<nearby_count;i++){
   if(i==rp_drawer_focus)continue;
   int xq,yq;map_project_q8(nearby_pois[i].lat,nearby_pois[i].lon,z,&xq,&yq);
   int x=(xq+128)>>8,y=(yq+128)>>8;
   if(x<10||x>W-10||y<10||y>H-10)continue;
   map_dot_q8_r(xq,yq,C_MAP_BG,9*128);
   poi_icon(nearby_pois[i].kind,x,y);
  }
  if(rp_drawer_focus>=0&&rp_drawer_focus<nearby_count){
   int xq,yq;map_project_q8(nearby_pois[rp_drawer_focus].lat,nearby_pois[rp_drawer_focus].lon,z,&xq,&yq);
   int x=(xq+128)>>8,y=(yq+128)>>8;
   if(x>=10&&x<=W-10&&y>=10&&y<=H-10){
    map_dot_q8_r(xq,yq,map_label_accent(),13*128);
    map_dot_q8_r(xq,yq,C_MAP_BG,10*128);
    poi_icon(nearby_pois[rp_drawer_focus].kind,x,y);
   }
  }
  return;
 }
 if(rp_pin_valid){
  int xq,yq;map_project_q8(rp_pin_lat,rp_pin_lon,z,&xq,&yq);
  if(xq>=10*256&&xq<=(W-10)*256&&yq>=10*256&&yq<=(H-10)*256){
   map_dot_q8_r(xq,yq,C_ROUTE_CASING,10*128);
   map_dot_q8_r(xq,yq,C_ROUTE,8*128);
   map_dot_q8_r(xq,yq,0xffffu,4*128);
  }
 }
}

/* --- Combined Top-Left Expanding Pill --- */
static void rp_pill_bounds(int*out_left,int*out_right){
 struct HudBox clk=dash_clock_box();
 *out_left=pref.map_right?clk.x+clk.w+DASH_GAP:DASH_MARGIN;
 *out_right=pref.map_right?W-DASH_MARGIN:clk.x-DASH_GAP;
}

static int rp_pill_seg_w(const struct RpPillSeg*s){
 int w=s->text[0]?width(s->text,s->face):0;
 if(s->icon)w+=15+(s->text[0]?3:0);
 return w;
}
static int rp_pill_measure_w(const struct RpPillContent*c){
 int w=2*RP_PILL_PAD;
 for(int i=0;i<c->count;i++){
  if(i)w+=RP_PILL_DIV;
  w+=rp_pill_seg_w(&c->seg[i]);
 }
 return w<56?56:w;
}

static int rp_loading(void){
 if(!rp_active||rp_mode!=RP_MODE_ROUTE||rp_itinerary_edit)return 0;
 if(rp_recalc||rp_update_pending)return 1;
 return rp_future&&rp_leg>trip.active_idx&&rp_leg<trip.count&&
        !rp_view()->count&&trip_legs[rp_leg].status<TLEG_UNREACHABLE;
}
static void rp_pill_build(struct RpPillContent*out,int avail,u32 now){
 memzero(out,sizeof(*out));
 if(rp_mode==RP_MODE_EXPLORE){
  if(rp_explore_confirm&&rp_explore_name[0]){
   rp_pill_push(out,place_display_name(rp_explore_name),1,RP_COL_WHITE,1);
   rp_pill_push(out,ui_tr("Explore"),0,RP_COL_CYAN,0);
  }else{
   rp_pill_push(out,ui_tr("Explore"),1,RP_COL_WHITE,0);
  }
 }else if(rp_mode==RP_MODE_SUGGEST){
  if(rp_sug_focus==1){
   const char*nm=rp_sug_name[0]?place_display_name(rp_sug_name):ui_tr(rp_sug_kind==RP_SUG_PARKING?"Parking":"Stop");
   rp_pill_push(out,nm,1,RP_COL_WHITE,1);
   if(rp_sug_dist_m>0u){
    char db[24]="";append_miles(db,sizeof(db),rp_sug_dist_m);
    rp_pill_push(out,db,0,RP_COL_WHITE,0);
   }
   const char*tag=(rp_sug_kind==RP_SUG_PARKING&&rp_sug_name[0])?ui_tr("Parking"):ui_tr("Driving history");
   rp_pill_push(out,tag,0,RP_COL_CYAN,0);
  }else{
   const char*dest_nm=(trip.count>trip.active_idx)?place_display_name(trip.target[trip.active_idx].name):ui_tr("Current");
   rp_pill_push(out,dest_nm,1,RP_COL_WHITE,1);
   u32 cm=sat_add32(route_path_m(),atlas_active?atlas_future_m:0u);
   if(cm>0u){
    char db[24]="";append_miles(db,sizeof(db),cm);
    rp_pill_push(out,db,0,RP_COL_WHITE,0);
   }
   rp_pill_push(out,ui_tr("Current"),0,RP_COL_MUTED,0);
  }
 }else if(rp_mode==RP_MODE_IDLE){
  if(rp_drawer_open&&rp_drawer==RP_DRAWER_RECENTS&&nrecents>0&&rp_drawer_focus<nrecents){
   const struct SavedPlace*p=&recents[rp_drawer_focus];
   rp_pill_push(out,place_display_name(p->name),1,RP_COL_WHITE,1);
   if(gps.fix){char db[24]="";append_miles(db,sizeof(db),geo_seg_m(car_lat(),car_lon(),p->lat,p->lon));rp_pill_push(out,db,0,RP_COL_MUTED,0);}
   rp_pill_push(out,ui_tr("Recent"),0,RP_COL_CYAN,0);
  }else if(rp_drawer_open&&rp_drawer==RP_DRAWER_FAVES&&nfaves>0&&rp_drawer_focus<nfaves){
   const struct SavedPlace*p=&faves[rp_drawer_focus];
   rp_pill_push(out,place_display_name(p->name),1,RP_COL_WHITE,1);
   if(gps.fix){char db[24]="";append_miles(db,sizeof(db),geo_seg_m(car_lat(),car_lon(),p->lat,p->lon));rp_pill_push(out,db,0,RP_COL_MUTED,0);}
   rp_pill_push(out,ui_tr("Favourite"),0,RP_COL_CYAN,0);
  }else if(rp_drawer_open&&rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list&&nearby_count>0&&rp_drawer_focus<nearby_count){
   const struct NearbyPoi*p=&nearby_pois[rp_drawer_focus];
   rp_pill_push(out,place_display_name(p->name),1,RP_COL_WHITE,1);
   char db[32]="";append_nearby_route_label(db,sizeof(db),p);
   if(db[0])rp_pill_push(out,db,0,RP_COL_MUTED,0);
   rp_pill_push(out,ui_tr(nearby_cat_title(nearby_category)),0,RP_COL_CYAN,0);
  }else if(rp_drawer_open&&rp_drawer==RP_DRAWER_NEARBY){
   rp_pill_push(out,ui_tr("Nearby"),1,RP_COL_WHITE,0);
   rp_pill_push(out,ui_tr(nearby_cat_title(rp_drawer_focus)),0,RP_COL_CYAN,0);
  }else if(rp_pick_mode==RP_PICK_ADD_STOP){
   rp_pill_push(out,ui_tr("Add stop"),1,RP_COL_CYAN,0);
  }else if(rp_pick_mode==RP_PICK_CHANGE_DEST){
   rp_pill_push(out,ui_tr("Change destination"),1,RP_COL_CYAN,0);
  }else if(rp_pick_mode==RP_PICK_NEW){
   rp_pill_push(out,ui_tr("New destination"),1,RP_COL_CYAN,0);
  }
 }else if(rp_mode==RP_MODE_ROUTE&&rp_itinerary_edit){
  const struct TripState*t=trip_itinerary();
  rp_pill_push(out,t->count?place_display_name(t->target[t->active_idx].name):ui_tr("Trip"),1,RP_COL_WHITE,1);
  rp_pill_push(out,ui_tr(trip_preview_status()?trip_preview_status():"Pending changes"),0,RP_COL_MUTED,0);
 }else if(rp_mode==RP_MODE_ROUTE){
  int cur_leg=(rp_future&&rp_leg>trip.active_idx&&rp_leg<trip.count)?rp_leg:trip.active_idx;
  int rem=trip.count>trip.active_idx?trip.count-trip.active_idx:0;
  const char*stop_nm=(cur_leg>=0&&cur_leg<trip.count)?place_display_name(trip.target[cur_leg].name):ui_tr("Trip");
  if(rem>1){
   char idx[16]="";append_int(idx,sizeof(idx),cur_leg-trip.active_idx+1);appendstr(idx,sizeof(idx),"/");append_int(idx,sizeof(idx),rem);
   rp_pill_push(out,idx,0,RP_COL_CYAN,0);
  }
  rp_pill_push(out,stop_nm,1,RP_COL_WHITE,1);
  const struct RouteOptions*options=rp_view();
  if(rp_recalc||rp_update_pending||!options->count){
   /* Keep the destination visible above the animated calculation dock. */
   if(!rp_loading())rp_pill_push(out,ui_tr("Route unavailable"),0,RP_COL_MUTED,0);
  }else{
   const struct RouteAlt*cur=&options->alt[options->selected];
   u32 fut_cost=!rp_future&&atlas_active?atlas_future_cost:0;
   u32 fut_dist=!rp_future&&atlas_active?atlas_future_m:0;
   /* Use the selected tile's estimate for both arrival and destination weather. */
   int personal=0;
   u32 cost=rp_preview_duration(options,options->selected,now,&personal);
   u32 tot_cost=sat_add32(cost,fut_cost),tot_dist=sat_add32(cur->dist_m,fut_dist);
   char db[24]="";append_miles(db,sizeof(db),tot_dist);
   if(options->count==1)rp_pill_push(out,db,0,RP_COL_WHITE,0);
   const char*tag=0;u8 tag_col=RP_COL_CYAN;
   int fastest=1;
   for(int k=0;k<options->count;k++)if(options->alt[k].cost_ds<cur->cost_ds)fastest=0;
   if(options->selected==rp_smoothest(options))tag=ui_tr("Smoothest");
   else if(fastest&&!pref.avoid_motorways&&!pref.avoid_tolls&&!pref.avoid_ferries)tag=ui_tr("Fastest");
   else if(options->selected>0&&(options->alt[0].flags_used&CPR_ARC_HAS_MWAY)&&!(cur->flags_used&CPR_ARC_HAS_MWAY))tag=ui_tr("No motorways");
   else if(options->selected>0&&(options->alt[0].flags_used&CPR_ARC_HAS_TOLL)&&!(cur->flags_used&CPR_ARC_HAS_TOLL))tag=ui_tr("No tolls");
   else if(cur->avoid_soft){tag=ui_tr("Avoid partial");tag_col=RP_COL_WARN;}
   else if(pref.avoid_motorways)tag=ui_tr("No motorways");
   else if(pref.avoid_tolls)tag=ui_tr("No tolls");
   else if(pref.avoid_ferries)tag=ui_tr("No ferries");
   /* Single-stop includes arrival clock when there is generous room. */
   if(rem<=1&&local_clock_minutes()>=0){
    char ab[20]="";append_arrival_clock(ab,sizeof(ab),tot_cost);
    if(ab[0]){
     int tag_w=tag&&tag[0]?(RP_PILL_DIV+width(tag,0)):0;
     int distance_width=(options->count==1)?width(db,0)+RP_PILL_DIV:0;
     int fixed_with_arr=2*RP_PILL_PAD+distance_width+width(ab,0)+tag_w+RP_PILL_DIV;
     if(avail-fixed_with_arr>=76)rp_pill_push(out,ab,0,RP_COL_MUTED,0);
    }
   }
   if(tag&&tag[0])rp_pill_push(out,tag,0,tag_col,0);
   /* Destination pill weather badge: show only when meaningfully different from the
    * clock pill's current vehicle weather (different condition or >=2 C difference,
    * or when the clock has no current weather). Trip drawer always shows every stop. */
   if(cur_leg>=0&&cur_leg<trip.count&&out->count<RP_PILL_SEGS){
    u32 wnow=hud_now_ms();
    u8 wcond=255;int wtemp=0;
    int wr=forecast_arrival_at(wnow,trip.target[cur_leg].lat,trip.target[cur_leg].lon,udiv32(tot_cost,10u),&wcond,&wtemp);
    if(wr){
     int cur_cond=forecast_local_display_condition_at(wnow);
     if(cur_cond<0&&lw_valid(wnow))cur_cond=lw_cond();
     int cur_dc=0,cur_tsrc=forecast_ambient_temperature_at(wnow,&cur_dc);
     if(cur_tsrc==WX_TEMP_NONE&&lw_valid(wnow)){cur_tsrc=WX_TEMP_FORECAST;cur_dc=lw_temp_c()*10;}
     int diff=0;
     if(cur_cond<0&&cur_tsrc==WX_TEMP_NONE)diff=1;
     if(wcond<=7&&cur_cond>=0&&(int)wcond!=cur_cond)diff=1;
     if(wr==2&&cur_tsrc!=WX_TEMP_NONE){int dt=wtemp-cur_dc;if(dt<0)dt=-dt;if(dt>=20)diff=1;}
     if(diff){
      char wb[16]="";
      if(wr==2){
       int f=pref.units==2||(pref.units==0&&region_iso[0]=='U'&&region_iso[1]=='S');
       int v=f?wtemp*9+1600:wtemp,den=f?50:10;
       int val=v<0?-((-v+den/2)/den):(v+den/2)/den;
       appendstr(wb,sizeof(wb),"~");append_int(wb,sizeof(wb),val);appendstr(wb,sizeof(wb),"°");
      }
      u8 ic=wcond<=7?(u8)(forecast_glyph(wcond,wnow,udiv32(tot_cost,10u),trip.target[cur_leg].lat,trip.target[cur_leg].lon)+1u):0;
      int need=RP_PILL_DIV+(ic?15:0)+(ic&&wb[0]?3:0)+(wb[0]?width(wb,0):0);
      int min_w=2*RP_PILL_PAD;
      for(int si=0;si<out->count;si++){
       if(si)min_w+=RP_PILL_DIV;
       int sw=rp_pill_seg_w(&out->seg[si]);
       if(out->seg[si].icon)sw+=15+(sw?3:0);
       if(out->seg[si].flex&&sw>56)sw=56;
       min_w+=sw;
      }
      if(min_w+need>avail&&tag&&tag[0]&&tag_col==RP_COL_CYAN&&out->count>1&&streq(out->seg[out->count-1].text,tag)){
       out->count--;
       min_w=2*RP_PILL_PAD;
       for(int si=0;si<out->count;si++){
        if(si)min_w+=RP_PILL_DIV;
        int sw=rp_pill_seg_w(&out->seg[si]);
        if(out->seg[si].icon)sw+=15+(sw?3:0);
        if(out->seg[si].flex&&sw>56)sw=56;
        min_w+=sw;
       }
      }
      if(min_w+need<=avail)rp_pill_push_icon(out,wb,0,RP_COL_MUTED,0,ic);
     }
    }
   }
  }
 }
 /* The idle hub owns its own status stack. Keep the route title dedicated to navigation. */
}

static struct HudBox rp_pill_target_box(const struct RpPillContent*c){
 int left=0,right=0;rp_pill_bounds(&left,&right);
 int avail=right-left;
 int y=DASH_MARGIN;
 int h=DASH_TOP_H;
 int on_right=pref.map_right;
 if(avail<56)return (struct HudBox){left,y,56,h,0};
 /* Match the guidance column while comparing routes. Keep the
  * destination flexible so arrival time and route qualifiers stay visible. */
 int w=rp_mode==RP_MODE_ROUTE&&c->count?avail:rp_pill_measure_w(c);
 if(w>avail)w=avail;
 int x=on_right?(right-w):left;
 return (struct HudBox){x,y,w,h,c->count>0?256:0};
}

static void rp_prepare(u32 now){
 if(rp_active&&rp_mode==RP_MODE_ROUTE)rp_fix_dock_focus();
 if(!rp_active)return;
 /* 1. Smoothly retarget bottom dock box across modes & Explore capsule. */
 struct HudBox dock_tgt=rp_dock_target_box();
 if(!rp_dock_seen){
  rp_dock_seen=1;
  rp_dock_from=dock_tgt;
  if(dock_tgt.a){rp_dock_from.y+=RP_DOCK_HEIGHT+RP_MARGIN;rp_dock_from.a=0;}
  rp_dock_to=dock_tgt;
  rp_dock_at=now;
  if(pref.dash_motion==2)rp_dock_from=dock_tgt;
 }else if(!hud_box_eq(rp_dock_to,dock_tgt)){
  rp_dock_from=rp_dock_raw_pose(now);
  rp_dock_to=dock_tgt;
  rp_dock_at=now;
 }
 /* 2. Smoothly retarget top-left combined expanding 27 px pill. */
 int left=0,right=0;rp_pill_bounds(&left,&right);
 int avail=right-left;
 struct RpPillContent next;rp_pill_build(&next,avail,now);
 struct HudBox target=rp_pill_target_box(&next);
 if(!rp_pill.seen){
  rp_pill.seen=1;
  rp_pill.from=target;rp_pill.from.y-=6;rp_pill.from.a=0;
  rp_pill.target=target;
  rp_pill.cur=rp_pill.prev=next;
  rp_pill.pos_at=now;
  rp_pill.text_at=now-RP_PILL_TEXT_MS;
  return;
 }
 struct HudBox here=rp_pill_raw_pose(now);
 if(!hud_box_eq(rp_pill.target,target)){
  rp_pill.from=here;
  rp_pill.target=target;
  rp_pill.pos_at=now;
 }
 if(!rp_pill_content_eq(&rp_pill.cur,&next)){
  {
   if(now-rp_pill.text_at>=95u)rp_pill.prev=rp_pill.cur;
   rp_pill.cur=next;
   rp_pill.text_at=now;
  }
 }
}

static struct HudBox rp_pill_pose(u32 now){
 if(!rp_pill.seen)return (struct HudBox){0,0,0,0,0};
 return rp_pill_raw_pose(now);
}

/* Share all routing state, measurements and actions. Only the surface
 * and selection treatment depend on the driving interface. */
static void rp_surface(struct HudBox b,int alert){
 dash_glass(b,alert);
}
static int rp_focus_light(int group,int index,int selected,u32 now){
 (void)group;(void)index;(void)now;
 return selected?16:0;
}
static int rp_list_pose(int kind,int selected,u32 now){
 (void)kind;(void)now;
 return selected*256;
}
static void rp_tile_lit(int x,int y,int w,int h,int light,int alpha){
 if(light)round_rect(x,y,w,h,8,C_ACTIVE,((15*light+8)/16*alpha+8)/16);
 else if(h>=26)round_rect(x,y,w,h,8,C_BORDER,(3*alpha+8)/16);
}
static void rp_tile(int x,int y,int w,int h,int selected,int alpha){
 rp_tile_lit(x,y,w,h,selected?16:0,alpha);
}
static void rp_draw_pill_segments(struct HudBox b,int layout_w,const struct RpPillContent*c,int ink_a,int shift){
 if(ink_a<=0||!c->count)return;
 int old_a=hud_ink_alpha;hud_ink_alpha=ink_a;
 int lw=layout_w>b.w?layout_w:b.w;
 int inner=lw-2*RP_PILL_PAD;if(inner<8){hud_ink_alpha=old_a;return;}
 int fixed_w=0,flex_idx=-1;
 for(int i=0;i<c->count;i++){
  if(i)fixed_w+=RP_PILL_DIV;
  if(c->seg[i].flex&&flex_idx<0)flex_idx=i;
  else fixed_w+=rp_pill_seg_w(&c->seg[i]);
 }
 int flex_w=flex_idx>=0?inner-fixed_w:0;
 if(flex_w<20)flex_w=20;
 int bx=(pref.map_right)?(b.x+b.w-lw):b.x;
 int tx=bx+RP_PILL_PAD,right=bx+lw-RP_PILL_PAD;
 for(int i=0;i<c->count;i++){
  if(i){
   if(tx+RP_PILL_DIV>=right)break;
   int inset=12;
   hud_rect_ink(tx+5,b.y+inset,1,b.h-2*inset,C_BORDER);
   tx+=RP_PILL_DIV;
  }
  int sw=rp_pill_seg_w(&c->seg[i]);
  if(i==flex_idx&&(sw>flex_w||(rp_mode==RP_MODE_ROUTE)))sw=flex_w;
  if(sw>right-tx)sw=right-tx;
  if(sw<=0)break;
  u16 col=rp_pill_colour(c->seg[i].col);
  int x0=tx,rem_w=sw;
  if(c->seg[i].icon&&rem_w>=15){
   lw_draw_glyph(x0,b.y+(b.h-15)/2+shift,(u8)(c->seg[i].icon-1u),ink_a);
   x0+=18;rem_w-=18;
  }
  if(c->seg[i].text[0]&&rem_w>0){
   int y_off=(b.h-27)/2+(c->seg[i].face?5:7);
   compact_fit(x0,b.y+y_off+shift,rem_w,c->seg[i].face,c->seg[i].text,col);
  }
  tx+=sw;
 }
 hud_ink_alpha=old_a;
}

static void rp_draw_pill(u32 now){
 struct HudBox b=rp_pill_pose(now);
 if(b.a<=0||b.w<10)return;
 rp_surface(b,0);
 int ox=clip_x,oy=clip_y,orr=clip_right,ob=clip_bottom,ink=hud_ink_alpha;
 if(b.x+3>clip_x)clip_x=b.x+3;if(b.y+2>clip_y)clip_y=b.y+2;
 if(b.x+b.w-3<clip_right)clip_right=b.x+b.w-3;
 if(b.y+b.h-2<clip_bottom)clip_bottom=b.y+b.h-2;

 {
  u32 age=now-rp_pill.text_at;
  const struct RpPillContent*c=&rp_pill.cur;
  int lw=rp_pill.target.w;
  int ta=16,shift=0;
  if(age<RP_PILL_TEXT_MS){
   if(age<95u){
    int q=hud_ease(age,95);
    ta=16-(q*5>>8);shift=-(q*2>>8);c=&rp_pill.prev;lw=rp_pill.from.w;
   }else{
    int q=hud_ease(age-95u,125);
    ta=11+(q*5>>8);shift=2-(q*2>>8);c=&rp_pill.cur;lw=rp_pill.target.w;
   }
  }
  rp_draw_pill_segments(b,lw,c,(ta*b.a+128)>>8,shift);
 }
 clip_x=ox;clip_y=oy;clip_right=orr;clip_bottom=ob;hud_ink_alpha=ink;
}

static void rp_draw_crosshair_overlay(int a){
 if(a<=0)return;
 int alpha=(15*a+128)>>8;if(alpha<=0)return;
 int old=hud_ink_alpha;hud_ink_alpha=alpha;
 int x=MAP_ANCHOR_X,y=FREECAM_ANCHOR_Y;
 hud_rect_ink(x-12,y,9,1,C_DIM);
 hud_rect_ink(x+4,y,9,1,C_DIM);
 hud_rect_ink(x,y-12,1,9,C_DIM);
 hud_rect_ink(x,y+4,1,9,C_DIM);
 hud_rect_ink(x-2,y-2,5,1,C_DIM);
 hud_rect_ink(x-2,y+2,5,1,C_DIM);
 hud_rect_ink(x-2,y-1,1,3,C_DIM);
 hud_rect_ink(x+2,y-1,1,3,C_DIM);
 hud_ink_alpha=old;
}

/* --- Rising Drawers & Contextual Action Sub-Popovers --- */
static void rp_draw_sub_popover(struct HudBox drawer,u32 now){
 int kind=rp_sub_open?rp_sub:rp_sub_last;
 int prog=rp_sub_progress(now);
 if(!kind||!prog||!drawer.a)return;
 int dock_a=rp_dock_pose(now).a;
 int full_a=(prog*dock_a+128)>>8;
 if(!full_a)return;

 struct HudBox target={0};
 if(kind==RP_SUB_CANCEL){
  const char*title=ui_tr(rp_confirm_remove>=0?"Remove stop?":"Cancel route?");
  int w=width(title,1)+26;if(w<156)w=156;if(w>204)w=204;
  int h=56;
  int x=drawer.x+drawer.w-w;
  if(x<RP_MARGIN)x=RP_MARGIN;
  int y=drawer.y+drawer.h-RP_TRIP_FOOTER_H-h-4;
  if(y<42)y=42;
  target=(struct HudBox){x,y,w,h,256};
 }else{
  struct RpSubMenu m;rp_build_sub_menu(kind,&m);
  if(!m.count)return;
  int w=RP_SUB_MIN_W;
  for(int i=0;i<m.count;i++){int rw=width(m.label[i],0)+24;if(rw>w)w=rw;}
  if(w>RP_SUB_MAX_W)w=RP_SUB_MAX_W;
  int h=m.count*RP_SUB_ROW+10;
  int put_left=(drawer.x+drawer.w/2>W/2);
  int x=put_left?(drawer.x-w-5):(drawer.x+drawer.w+5);
  if(x<RP_MARGIN)x=drawer.x+drawer.w+5;
  if(x+w>W-RP_MARGIN)x=drawer.x-w-5;
  if(x<RP_MARGIN)x=RP_MARGIN;
  int y=rp_sub_anchor_y-h/2;
  if(y<42)y=42;
  if(y+h>RP_DOCK_Y-4)y=RP_DOCK_Y-4-h;
  target=(struct HudBox){x,y,w,h,256};
 }
 struct HudBox from=target;from.y+=6;from.a=0;
 struct HudBox b=popup_lerp_box(from,target,prog);
 b.a=(b.a*dock_a+128)>>8;
 if(b.a<=0)return;
 rp_surface(b,0);
 int ox=clip_x,oy=clip_y,orr=clip_right,ob=clip_bottom,ink=hud_ink_alpha;
 if(b.x+2>clip_x)clip_x=b.x+2;if(b.y+2>clip_y)clip_y=b.y+2;
 if(b.x+b.w-2<clip_right)clip_right=b.x+b.w-2;
 if(b.y+b.h-2<clip_bottom)clip_bottom=b.y+b.h-2;
 int alpha=(b.a+8)>>4;hud_ink_alpha=alpha;
 if(kind==RP_SUB_CANCEL){
  box_text(b.x+8,b.y+5,b.w-16,18,1,ui_tr(rp_confirm_remove>=0?"Remove stop?":"Cancel route?"),C_WHITE);
  int bw=(b.w-22)/2,by=b.y+27,bh=22;
  const char*ch[2]={"Yes","No"};
  for(int i=0;i<2;i++){
   int bx=b.x+8+i*(bw+6),sel=(i==rp_sub_focus);
   rp_tile_lit(bx,by,bw,bh,rp_focus_light(100+kind,i,sel,now),alpha);
   hud_ink_alpha=alpha;
   box_text(bx,by,bw,bh,0,ui_tr(ch[i]),sel?C_ACTIVE_TEXT:C_WHITE);
  }
 }else{
  struct RpSubMenu m;rp_build_sub_menu(kind,&m);
  for(int i=0;i<m.count;i++){
   int ry=b.y+5+i*RP_SUB_ROW,sel=(i==rp_sub_focus);
   rp_tile_lit(b.x+6,ry,b.w-12,RP_SUB_ROW-2,rp_focus_light(100+kind,i,sel,now),alpha);
   hud_ink_alpha=alpha;
   u16 tc=sel?C_ACTIVE_TEXT:(m.id[i]==RPSUB_REMOVE_STOP||m.id[i]==RPSUB_REMOVE_FAVE?C_WARN:C_WHITE);
   box_text(b.x+10,ry,b.w-20,RP_SUB_ROW-2,0,m.label[i],tc);
  }
 }
 clip_x=ox;clip_y=oy;clip_right=orr;clip_bottom=ob;hud_ink_alpha=ink;
}

/* The Maps > Trip drawer describes the committed itinerary, not the
 * highlighted alternative. Active personalisation is single-leg only;
 * future stops keep their independent cumulative legacy costs. */

static void rp_trip_totals_text(char*out,unsigned cap,const struct TripState*t,u32 now){
 out[0]=0;
 if(rp_itinerary_edit||route_status!=R_READY)return;
 u32 future=trip_plan_future_cost_ds();
 u32 total_m=sat_add32(route_path_m(),future!=ROUTE_INF?trip_plan_future_dist_m():0u);
 append_miles(out,cap,total_m);
 int personal;
 u32 total_ds=route_prediction_stop_cost(t->active_idx,now,&personal);
 if(total_ds==ROUTE_INF)return;
 total_ds=sat_add32(total_ds,future!=ROUTE_INF?future:0u);
 if(total_ds==ROUTE_INF)return;
 appendstr(out,cap,personal?"  ETA+ ":"  ETA ");
 u32 mins=udiv32(total_ds+300u,600u);
 if(mins<1u)mins=1u;
 if(mins>=60u){
  append_int(out,cap,(int)(mins/60u));appendstr(out,cap,"h");
  if(mins%60u){appendstr(out,cap," ");append_int(out,cap,(int)(mins%60u));appendstr(out,cap,"m");}
 }else{
  append_int(out,cap,(int)mins);appendstr(out,cap," min");
 }
}

static void rp_draw_drawer(struct HudBox dock,u32 now){
 int kind=rp_drawer_open?rp_drawer:rp_drawer_last;
 struct HudBox b=rp_drawer_live_box(now);
 if(!kind||!b.a||b.h<4)return;
 rp_surface(b,0);
 int ox=clip_x,oy=clip_y,orr=clip_right,ob=clip_bottom,ink=hud_ink_alpha;
 if(b.x+2>clip_x)clip_x=b.x+2;if(b.y+2>clip_y)clip_y=b.y+2;
 if(b.x+b.w-2<clip_right)clip_right=b.x+b.w-2;
 if(b.y+b.h-2<clip_bottom)clip_bottom=b.y+b.h-2;

 struct HudBox content=rp_drawer_glided_box(kind,dock,now);
 content.y=b.y;
 int alpha=(b.a+8)>>4;hud_ink_alpha=alpha;

 if(kind==RP_DRAWER_OPTIONS){
  box_text(content.x+10,content.y+3,content.w-20,16,1,ui_tr("Route options"),C_WHITE);
  int vals[4]={pref.avoid_motorways,pref.avoid_tolls,pref.avoid_ferries,pref.prefer_smooth};
  for(int i=0;i<rp_option_count();i++){
   int ry=content.y+RP_OPTIONS_HEADER+i*RP_OPTIONS_ROW,sel=(i==rp_drawer_focus);
   int row_h=RP_OPTIONS_ROW-2;
   rp_tile_lit(content.x+8,ry,content.w-16,row_h,rp_focus_light(200+RP_DRAWER_OPTIONS*2,i,sel,now),alpha);
   struct RowPair pair=pair_layout_inset(content,1,ui_tr(rp_option_labels[i]),ui_tr(vals[i]?"On":"Off"),0,RP_OPTIONS_INSET);
   pair_draw(&pair,ry,row_h,1,sel?C_ACTIVE_TEXT:C_WHITE,sel?C_ACTIVE_TEXT:(vals[i]?C_CYAN:C_MUTED),1,1);
  }
 }else if(kind==RP_DRAWER_TRIP){
  /* Header: Trip | total remaining distance & ETA */
  const struct TripState*t=rp_itinerary_edit?trip_itinerary():&trip;
  char tot[48];
  rp_trip_totals_text(tot,sizeof(tot),t,now);
  const char*ttl=ui_tr(rp_view()->selected!=rp_view()->applied?"Current":"Trip");
  int tlw=width(ttl,0),hy=box_text_origin(content.y+2,18,0,"0");
  compact_fit(content.x+10,hy,tlw+4,0,ttl,C_WHITE);
  if(tot[0]){
   int avail=content.w-26-tlw;if(avail<40)avail=40;
   int tw=width(tot,0);if(tw>avail)tw=avail;
   compact_fit(content.x+content.w-10-tw,hy,avail,0,tot,C_MUTED);
  }
  round_rect(content.x+8,content.y+RP_DRAWER_HEADER-1,content.w-16,1,0,C_BORDER,9);

  int rem=t->count>t->active_idx?t->count-t->active_idx:0;
  int list_count=rem;
  int footer_row=list_count;
  int footer_y=content.y+content.h-RP_TRIP_FOOTER_H-3;
  int list_top=content.y+RP_DRAWER_HEADER+2;
  if(rp_itinerary_edit){
   const char*status=trip_preview_status();
   compact_fit(content.x+10,list_top+4,content.w-20,0,ui_tr(status?status:"Pending changes"),C_WHITE);
   list_top+=RP_TRIP_EDIT_STATUS_H;
  }
  int list_h=footer_y-list_top-4;
  int sel_for_scroll=rp_drawer_focus<list_count?rp_drawer_focus:(list_count?list_count-1:0);
  struct MenuRows rows=menu_rows_at(list_top,list_h,RP_DRAWER_ROW,list_count,rp_list_pose(RP_DRAWER_TRIP,sel_for_scroll,now));
  for(int i=rows.first;i<rows.end;i++){
   int ry=rows.top+i*RP_DRAWER_ROW-rows.offset;
   int ra=menu_row_opacity(rows,ry,RP_DRAWER_ROW,alpha);
   if(!ra)continue;
   int sel=(i==rp_drawer_focus);
   if(sel)rp_sub_anchor_y=ry+RP_DRAWER_ROW/2;

    int leg=t->active_idx+(i);
    int fl=rp_focus_light(200+RP_DRAWER_TRIP*2,i,sel,now);
    if(fl)rp_tile_lit(content.x+7,ry,content.w-14,RP_DRAWER_ROW-2,fl,ra);
    hud_ink_alpha=ra;
    trip_draw_stop_indicator(content.x+17,ry+(RP_DRAWER_ROW-2)/2,RP_DRAWER_ROW,leg==t->count-1,
      leg==t->active_idx,sel,i+1<rows.end&&ry+RP_DRAWER_ROW*3/2+2<rows.top+rows.height);
    char eta[32]="";u8 wcond=255;int wtemp=0,has_wx=0;
    if(!rp_itinerary_edit&&route_status==R_READY){
     int personal;u32 cum=route_prediction_stop_cost(leg,now,&personal);
     if(cum!=ROUTE_INF){
      int wr=forecast_arrival_at(now,t->target[leg].lat,t->target[leg].lon,udiv32(cum,10u),&wcond,&wtemp);
      if(wr){
       has_wx=1;
       wcond=forecast_glyph(wcond,now,udiv32(cum,10u),t->target[leg].lat,t->target[leg].lon);
       if(wr==2){
        int f=pref.units==2||(pref.units==0&&region_iso[0]=='U'&&region_iso[1]=='S');
        int v=f?wtemp*9+1600:wtemp,den=f?50:10;
        int val=v<0?-((-v+den/2)/den):(v+den/2)/den;
        appendstr(eta,sizeof(eta),"~");append_int(eta,sizeof(eta),val);appendstr(eta,sizeof(eta),"° ");
       }
      }
      if(local_clock_minutes()>=0)append_arrival_clock(eta,sizeof(eta),cum);
      else append_eta(eta,sizeof(eta),cum);
     }
    }
    int wx_ic=(has_wx&&wcond<=LW_ICON_MOON)?18:0;
    int ew=eta[0]?width(eta,0)+12:0;
    int nw=content.w-38-ew-wx_ic;if(nw<40)nw=40;
    compact_fit(content.x+27,ry+4,nw,0,place_display_name(t->target[leg].name),sel?C_ACTIVE_TEXT:C_WHITE);
    if(wx_ic){
     if(sel)lw_draw_icon_mono(content.x+content.w-10-ew-wx_ic+2,ry+2,wcond,C_ACTIVE_TEXT,ra);
     else lw_draw_glyph(content.x+content.w-10-ew-wx_ic+2,ry+2,wcond,ra);
    }
    if(eta[0])box_text(content.x+content.w-10-ew,ry,ew,RP_DRAWER_ROW-2,0,eta,sel?C_ACTIVE_TEXT:(leg==rp_leg?C_CYAN:C_MUTED));

  }
  menu_rows_end(rows,content.x+content.w-5,RP_DRAWER_ROW,list_count,alpha);
  /* Always-pinned footer bar: [ + Add stop ] [ New ] [ Cancel ] */
  round_rect(content.x+8,footer_y-2,content.w-16,1,0,C_BORDER,9);
  const char*flbl[3]={"+ Add stop",rp_itinerary_edit?"Preview trip":"New","Cancel"};
  int gap=4,fw=(content.w-16-2*gap)/3;
  int on_footer=(rp_drawer_focus==footer_row);
  for(int i=0;i<3;i++){
   int fx=content.x+8+i*(fw+gap),w_i=(i==2)?(content.w-16-2*(fw+gap)):fw;
   int fsel=on_footer&&(rp_trip_footer_focus==i);
   rp_tile_lit(fx,footer_y+1,w_i,RP_TRIP_FOOTER_H-3,on_footer?rp_focus_light(210,i,fsel,now):0,alpha);
   hud_ink_alpha=alpha;
   u16 tc=fsel?C_ACTIVE_TEXT:(i==0&&t->count>=TRIP_MAX_TARGETS?C_BORDER:(i==2?C_WARN:C_WHITE));
   box_text(fx+2,footer_y+1,w_i-4,RP_TRIP_FOOTER_H-3,0,ui_tr(flbl[i]),tc);
  }
 }else if(kind==RP_DRAWER_MORE){
  box_text(content.x+10,content.y+3,content.w-20,16,1,ui_tr("More"),C_WHITE);
  round_rect(content.x+8,content.y+RP_DRAWER_HEADER-1,content.w-16,1,0,C_BORDER,9);
  int has_last=ts_has_receipt()?1:0;
  int vals[4]={pref.avoid_motorways,pref.avoid_tolls,pref.avoid_ferries,pref.prefer_smooth};
  int row=0;
  int ry=content.y+RP_DRAWER_HEADER+2;
  /* Coordinates */
  rp_tile_lit(content.x+7,ry,content.w-14,RP_DRAWER_ROW-2,rp_focus_light(200+RP_DRAWER_MORE*2,row,rp_drawer_focus==row,now),alpha);
  hud_ink_alpha=alpha;
  box_text(content.x+12,ry,content.w-24,RP_DRAWER_ROW-2,0,ui_tr("Coordinates"),rp_drawer_focus==row?C_ACTIVE_TEXT:C_WHITE);
  row++;ry+=RP_DRAWER_ROW;
  if(has_last){
   rp_tile_lit(content.x+7,ry,content.w-14,RP_DRAWER_ROW-2,rp_focus_light(200+RP_DRAWER_MORE*2,row,rp_drawer_focus==row,now),alpha);
   hud_ink_alpha=alpha;
   box_text(content.x+12,ry,content.w-24,RP_DRAWER_ROW-2,0,ui_tr("Last trip"),rp_drawer_focus==row?C_ACTIVE_TEXT:C_WHITE);
   row++;ry+=RP_DRAWER_ROW;
  }
  for(int i=0;i<rp_option_count();i++){
   int sel=(rp_drawer_focus==row);
   rp_tile_lit(content.x+7,ry,content.w-14,RP_DRAWER_ROW-2,rp_focus_light(200+RP_DRAWER_MORE*2,row,sel,now),alpha);
   struct RowPair pair=pair_layout_inset(content,0,ui_tr(rp_option_labels[i]),ui_tr(vals[i]?"On":"Off"),0,12);
   pair_draw(&pair,ry,RP_DRAWER_ROW-2,0,sel?C_ACTIVE_TEXT:C_WHITE,sel?C_ACTIVE_TEXT:(vals[i]?C_CYAN:C_MUTED),1,1);
   row++;ry+=RP_DRAWER_ROW;
  }
 }else if(kind==RP_DRAWER_NEARBY&&!rp_nearby_in_list){
  box_text(content.x+10,content.y+3,content.w-20,16,1,ui_tr("Nearby"),C_WHITE);
  round_rect(content.x+8,content.y+RP_DRAWER_HEADER-1,content.w-16,1,0,C_BORDER,9);
  for(int i=0;i<NEARBY_CAT_COUNT;i++){
   int ry=content.y+RP_DRAWER_HEADER+3+i*24,sel=(i==rp_drawer_focus);
   rp_tile_lit(content.x+7,ry,content.w-14,22,rp_focus_light(200+RP_DRAWER_NEARBY*2,i,sel,now),alpha);
   hud_ink_alpha=alpha;
   poi_icon(nearby_kind_for_cat(i),content.x+20,ry+11);
   box_text(content.x+32,ry,content.w-48,22,1,ui_tr(nearby_cat_title(i)),sel?C_ACTIVE_TEXT:C_WHITE);
  }
 }else{
  /* Recents, Favourites, or Nearby POI list */
  const char*title=kind==RP_DRAWER_RECENTS?ui_tr("Recents"):kind==RP_DRAWER_FAVES?ui_tr("Favourites"):ui_tr(nearby_cat_title(nearby_category));
  if(kind==RP_DRAWER_NEARBY){
   poi_icon(nearby_kind_for_cat(nearby_category),content.x+18,content.y+11);
   box_text(content.x+29,content.y+3,content.w-38,16,1,title,C_WHITE);
  }else{
   box_text(content.x+10,content.y+3,content.w-20,16,1,title,C_WHITE);
  }
  round_rect(content.x+8,content.y+RP_DRAWER_HEADER-1,content.w-16,1,0,C_BORDER,9);
  int count=kind==RP_DRAWER_RECENTS?nrecents:kind==RP_DRAWER_FAVES?nfaves:nearby_count;
  if(!count){
   const char*empty=kind==RP_DRAWER_RECENTS?ui_tr("No recent places yet"):kind==RP_DRAWER_FAVES?ui_tr("No favourites"):ui_tr("No nearby places");
   box_text(content.x+10,content.y+RP_DRAWER_HEADER+2,content.w-20,RP_DRAWER_ROW,0,empty,C_MUTED);
  }else{
   int list_top=content.y+RP_DRAWER_HEADER+2,list_h=content.h-RP_DRAWER_HEADER-6;
   struct MenuRows rows=menu_rows_at(list_top,list_h,RP_DRAWER_ROW,count,rp_list_pose(kind,rp_drawer_focus,now));
   for(int i=rows.first;i<rows.end;i++){
    int ry=rows.top+i*RP_DRAWER_ROW-rows.offset;
    int ra=menu_row_opacity(rows,ry,RP_DRAWER_ROW,alpha);
    if(!ra)continue;
    int sel=(i==rp_drawer_focus);
    if(sel)rp_sub_anchor_y=ry+RP_DRAWER_ROW/2;
    int fl=rp_focus_light(200+kind*2+(kind==RP_DRAWER_NEARBY?rp_nearby_in_list:0),i,sel,now);
    if(fl)rp_tile_lit(content.x+7,ry,content.w-14,RP_DRAWER_ROW-2,fl,ra);
    hud_ink_alpha=ra;
    if(kind==RP_DRAWER_NEARBY){
     char dist[32]="";append_nearby_route_label(dist,sizeof(dist),&nearby_pois[i]);
     int dw=width(dist,0)+8;
     int tx=content.x+12;
     if(nearby_pois[i].preferred){nearby_star_icon(tx+3,ry+10,sel?C_ACTIVE_TEXT:C_CYAN);tx+=11;}
     int nw=content.x+content.w-10-dw-tx;if(nw<40)nw=40;
     compact_fit(tx,ry+4,nw,0,place_display_name(nearby_pois[i].name),sel?C_ACTIVE_TEXT:C_WHITE);
     box_text(content.x+content.w-10-dw,ry,dw,RP_DRAWER_ROW-2,0,dist,sel?C_ACTIVE_TEXT:C_MUTED);
    }else{
     const struct SavedPlace*p=(kind==RP_DRAWER_FAVES)?&faves[i]:&recents[i];
     char dist[20]="";
     if(gps.fix)append_miles(dist,sizeof(dist),geo_seg_m(car_lat(),car_lon(),p->lat,p->lon));
     int dw=dist[0]?width(dist,0)+8:0;
     int nw=content.w-22-dw;if(nw<48)nw=48;
     compact_fit(content.x+12,ry+4,nw,0,place_display_name(p->name),sel?C_ACTIVE_TEXT:C_WHITE);
     if(dist[0])box_text(content.x+content.w-10-dw,ry,dw,RP_DRAWER_ROW-2,0,dist,sel?C_ACTIVE_TEXT:C_MUTED);
    }
   }
   menu_rows_end(rows,content.x+content.w-5,RP_DRAWER_ROW,count,alpha);
  }
 }
 clip_x=ox;clip_y=oy;clip_right=orr;clip_bottom=ob;hud_ink_alpha=ink;
 rp_draw_sub_popover(b,now);
}

static void rp_draw_capsule_buttons(struct HudBox dock,const char*l,const char*r,int focus,u16 accent,int alpha,int group,u32 now){
 (void)accent;
 int bw=(dock.w-16-6)/2,by=dock.y+6,bh=31;
 int lx=dock.x+8,rx=lx+bw+6;
 rp_tile_lit(lx,by,bw,bh,rp_focus_light(group,0,focus==0,now),alpha);
 hud_ink_alpha=alpha;
 box_text(lx+3,by,bw-6,bh,1,l,focus==0?C_ACTIVE_TEXT:C_WHITE);
 rp_tile_lit(rx,by,bw,bh,rp_focus_light(group,1,focus==1,now),alpha);
 hud_ink_alpha=alpha;
 box_text(rx+3,by,bw-6,bh,1,r,focus==1?C_ACTIVE_TEXT:C_WHITE);
}

static void rp_dock_modules(struct HudBox dock,int divider){
 struct HudBox left=dock,right=dock;
 left.w=divider-3-dock.x;right.x=divider+3;right.w=dock.x+dock.w-right.x;
 rp_surface(left,0);rp_surface(right,0);
}
static int dash_preview_header_busy(void);
static void rp_draw_overlay(u32 now){
 if(!rp_active)return;
 int ca=rp_crosshair_alpha(now);
 if(ca>0)rp_draw_crosshair_overlay(ca);
 if(!dash_preview_header_busy())rp_draw_pill(now);

 struct HudBox dock=rp_dock_pose(now);
 if(freecam_transition_active()&&freecam_anim_tilt_from>0&&!rp_drawer_open){
  int q=map_tilt_q8*2;if(q>256)q=256;
  dock=rp_dock_to;dock.y+=q*(RP_DOCK_HEIGHT+RP_MARGIN)/256;
  dock.a=dock.a*(256-q)/256;
 }
 if(!dock.a)return;
 int alpha=(dock.a+8)>>4,ink=hud_ink_alpha;
 if(rp_mode==RP_MODE_SUGGEST||rp_mode==RP_MODE_EXPLORE)rp_surface(dock,0);
 hud_ink_alpha=alpha;

 if(rp_mode==RP_MODE_SUGGEST){
  char l[48],r[48];rp_suggest_labels(l,sizeof(l),r,sizeof(r));
  rp_draw_capsule_buttons(dock,l,r,rp_sug_focus,C_ROUTE,alpha,300,now);
  hud_ink_alpha=ink;return;
 }
 if(rp_mode==RP_MODE_EXPLORE){
  char l[48],r[48];rp_explore_capsule_labels(l,sizeof(l),r,sizeof(r));
  rp_draw_capsule_buttons(dock,l,r,rp_explore_focus,C_CYAN,alpha,310,now);
  hud_ink_alpha=ink;return;
 }
 if(rp_mode==RP_MODE_IDLE){
  struct RpMode1Layout L;rp_mode1_layout(dock,&L);
  rp_dock_modules(dock,L.div_x);
  const char*labels[RP_IDLE_COUNT]={"Recents","Favourites","Nearby","Explore","More"};
  for(int i=0;i<RP_IDLE_COUNT;i++){
   int open_this=(rp_drawer_open&&((i==0&&rp_drawer==RP_DRAWER_RECENTS)||(i==1&&rp_drawer==RP_DRAWER_FAVES)||(i==2&&rp_drawer==RP_DRAWER_NEARBY)||(i==4&&rp_drawer==RP_DRAWER_MORE)));
   int sel=open_this||(!rp_drawer_open&&rp_idle_focus==i);
   int lit=rp_drawer_open?(open_this?16:0):rp_focus_light(320,i,sel,now);
   rp_tile_lit(L.btn[i].x,L.btn[i].y,L.btn[i].w,L.btn[i].h,lit,alpha);
   hud_ink_alpha=alpha;
   box_text(L.btn[i].x+2,L.btn[i].y,L.btn[i].w-4,L.btn[i].h,0,ui_tr(labels[i]),sel?C_ACTIVE_TEXT:C_WHITE);
  }
  rp_draw_drawer(dock,now);
  hud_ink_alpha=ink;return;
 }

 /* Mode 2 — Active Trip & Route Preview Dock */
 struct RpMode2Layout L;rp_mode2_layout(dock,now,&L);
 int trip_f=(rp_drawer_open&&rp_drawer==RP_DRAWER_TRIP)||(!rp_drawer_open&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);
 int opt_f=(rp_drawer_open&&rp_drawer==RP_DRAWER_OPTIONS)||(!rp_drawer_open&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_OPTIONS);
 int start_f=!rp_drawer_open&&rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_START;

 rp_dock_modules(dock,L.div_x);

 rp_tile_lit(L.trip_btn.x,L.trip_btn.y,L.trip_btn.w,L.trip_btn.h,rp_drawer_open?(trip_f?16:0):rp_focus_light(330,10+RP_ACT_TRIP,trip_f,now),alpha);
 hud_ink_alpha=alpha;
 box_text(L.trip_btn.x+2,L.trip_btn.y,L.trip_btn.w-4,L.trip_btn.h,0,ui_tr("Trip"),trip_f?C_ACTIVE_TEXT:C_WHITE);

 rp_tile_lit(L.opt_btn.x,L.opt_btn.y,L.opt_btn.w,L.opt_btn.h,rp_drawer_open?(opt_f?16:0):rp_focus_light(330,10+RP_ACT_OPTIONS,opt_f,now),alpha);
 hud_ink_alpha=alpha;
 box_text(L.opt_btn.x+2,L.opt_btn.y,L.opt_btn.w-4,L.opt_btn.h,0,ui_tr("Options"),opt_f?C_ACTIVE_TEXT:C_WHITE);

 if(L.start_btn.w){
  rp_tile_lit(L.start_btn.x,L.start_btn.y,L.start_btn.w,L.start_btn.h,rp_drawer_open?0:rp_focus_light(330,10+RP_ACT_START,start_f,now),alpha);
  hud_ink_alpha=alpha;
  box_text(L.start_btn.x+3,L.start_btn.y,L.start_btn.w-6,L.start_btn.h,1,L.start_lbl,start_f?C_ACTIVE_TEXT:C_WHITE);
 }

 const struct RouteOptions*options=rp_view();
 u32 fut_cost=!rp_future&&atlas_active?atlas_future_cost:0;
 int personal=0;u32 tot_cost=sat_add32(rp_preview_duration(options,options->selected,now,&personal),fut_cost);

 if(rp_recalc||rp_update_pending||!options->count){
  int loading=rp_loading();
  box_text(L.info_x,dock.y,L.info_w,dock.h-(loading?5:0),1,
           loading?route_loading_text():ui_tr("Route unavailable"),loading?C_CYAN:C_MUTED);
  if(loading){
   int x=L.info_x+10,y=dock.y+dock.h-6,w=L.info_w-20;
   hud_rect_ink(x,y,w,2,C_BORDER);hud_loading_sweep(x,y,w,now);
  }
 }else if(options->count>1){
  int gap=4,tab_w=(L.info_w-(options->count-1)*gap)/options->count;
  int ty=dock.y+(4),th=dock.h-8;
  for(int k=0;k<options->count;k++){
   int tx=L.info_x+k*(tab_w+gap);
   int is_sel=(k==options->applied);
   int is_focused=(k==options->selected)&&rp_focus_zone==RP_ZONE_ROUTES&&!rp_drawer_open;
   rp_tile_lit(tx,ty,tab_w,th,rp_drawer_open?0:rp_focus_light(330,k,is_focused,now),alpha);
   if(is_sel)round_rect(tx+4,ty+th-2,tab_w-8,2,1,appearance_role(AP_LINE,C_ROUTE),(15*alpha+8)/16);
   hud_ink_alpha=alpha;
   char tlbl[28]="";
   int personalized=0;u32 estimate=rp_preview_duration(options,k,now,&personalized);
   if(personalized)appendstr(tlbl,sizeof(tlbl),"~");
   append_eta(tlbl,sizeof(tlbl),sat_add32(estimate,fut_cost));
   {
    char dist[28]="";
    append_miles_hud(dist,sizeof(dist),sat_add32(options->alt[k].dist_m,!rp_future&&atlas_active?atlas_future_m:0));
    u16 fg=is_focused?C_ACTIVE_TEXT:is_sel?C_CYAN:C_WHITE;
    box_text(tx+2,ty,tab_w-4,th/2,1,tlbl,fg);
    box_text(tx+2,ty+th/2-1,tab_w-4,th/2,0,dist,is_focused?C_ACTIVE_TEXT:C_MUTED);
    if(rp_show_confirm_button()&&k==options->selected&&!is_focused&&!is_sel)round_rect(tx+6,ty+th-2,tab_w-12,2,1,C_CYAN,alpha);
   }
  }
 }else{
  char line1[48]="";
  if(personal)appendstr(line1,sizeof(line1),"~");
  append_eta(line1,sizeof(line1),tot_cost);
  box_text(L.info_x,dock.y,L.info_w,dock.h,3,line1,C_WHITE);
 }
 rp_draw_drawer(dock,now);
 hud_ink_alpha=ink;
}

#ifdef HOST_TEST
static void rp_settle_for_capture(u32 now){
 rp_entered_at=now-RP_ENTER_MS;
 rp_focus_at=now-RP_FOCUS_MS;rp_interaction_at=now-RP_FOCUS_MS;
 rp_dock_at=now-RP_DOCK_MS;rp_dock_from=rp_dock_to;
 rp_drawer_at=now-RP_DRAWER_MS;rp_drawer_from=rp_drawer_open?256:0;
 rp_drawer_x_at=now-RP_DRAWER_GLIDE_MS;rp_drawer_rect_from=rp_drawer_rect_to;
 rp_sub_at=now-RP_SUB_MS;rp_sub_from=rp_sub_open?256:0;
 rp_crosshair_at=now-RP_CROSSHAIR_MS;rp_crosshair_from=rp_crosshair_to;
 if(rp_pill.seen){
  rp_pill.pos_at=now-RP_PILL_POS_MS;rp_pill.from=rp_pill.target;
  rp_pill.text_at=now-RP_PILL_TEXT_MS;rp_pill.prev=rp_pill.cur;
 }
}
#endif

#endif
