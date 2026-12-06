/* Manually marked road closures over CLP3:I. Coordinates snap to the
 * routing graph and the matching stretches stay blocked until cleared or
 * expired. The driving map draws a red closure sign and a gap in guidance. */
#ifndef CLIO_ROAD_CLOSURES_H
#define CLIO_ROAD_CLOSURES_H

#define LIVE_INC_MAX 8
#define LT_INC_ARCS 8
#define LT_INC_PTS 48

enum { LT_SEV_CLEAR=0, LT_SEV_CLOSED=3 };

struct LiveIncident {
 u8 active,alerted,arc_valid,arc_count,poly_count;
 u16 rad_m;
 s32 lat,lon;
 u32 arc_id,arc_phys,expires_ms;
 int arc_region;
 u32 arc_ids[LT_INC_ARCS],arc_phys_ids[LT_INC_ARCS];
 s32 poly_lat[LT_INC_PTS],poly_lon[LT_INC_PTS];
 char name[64];
};

static struct LiveIncident lt_inc[LIVE_INC_MAX];
static int lt_active_count=0;
static u32 lt_serial=0;
#define LT_BAD_ARC_CAP 64
static u32 lt_bad_ch_arcs[LT_BAD_ARC_CAP];
static int lt_bad_ch_n=0,lt_retry_count=0;

static void lt_bad_clear(void){lt_bad_ch_n=0;lt_retry_count=0;}
static void lt_bad_add(u32 aid){
 for(int i=0;i<lt_bad_ch_n;i++)if(lt_bad_ch_arcs[i]==aid)return;
 if(lt_bad_ch_n<LT_BAD_ARC_CAP)lt_bad_ch_arcs[lt_bad_ch_n++]=aid;
}
static int lt_is_bad_ch_arc(u32 aid){
 for(int i=0;i<lt_bad_ch_n;i++)if(lt_bad_ch_arcs[i]==aid)return 1;
 return 0;
}

static void lt_recount(u32 now){
 int n=0;
 for(int i=0;i<LIVE_INC_MAX;i++){
  if(lt_inc[i].active&&!time_before_u32(now,lt_inc[i].expires_ms))lt_inc[i].active=0;
  if(lt_inc[i].active)n++;
 }
 lt_active_count=n;
 if(!n)lt_bad_clear();
}

static void lt_clear_all(void){
 memzero(lt_inc,sizeof(lt_inc));
 lt_active_count=0;
 lt_bad_clear();
 lt_serial++;
 render_background_dirty=1;
}

static void lt_inc_add_arc(struct LiveIncident*inc,u32 aid,u32 phys){
 if(aid==ROUTE_NOARC)return;
 for(u8 i=0;i<inc->arc_count;i++){
  if(inc->arc_ids[i]==aid||(phys!=ROUTE_NOARC&&inc->arc_phys_ids[i]==phys&&inc->arc_ids[i]==aid))return;
 }
 if(inc->arc_count<LT_INC_ARCS){
  inc->arc_ids[inc->arc_count]=aid;
  inc->arc_phys_ids[inc->arc_count]=phys;
  inc->arc_count++;
 }
 if(!inc->arc_valid){inc->arc_valid=1;inc->arc_id=aid;inc->arc_phys=phys;}
}

static int lt_inc_has_phys(const struct LiveIncident*inc,u32 phys){
 if(phys==ROUTE_NOARC)return 0;
 for(u8 i=0;i<inc->arc_count;i++)if(inc->arc_phys_ids[i]==phys)return 1;
 return 0;
}

static void lt_poly_push_back(struct LiveIncident*inc,s32 la,s32 lo){
 if(inc->poly_count>=LT_INC_PTS)return;
 if(inc->poly_count>0&&inc->poly_lat[inc->poly_count-1]==la&&inc->poly_lon[inc->poly_count-1]==lo)return;
 inc->poly_lat[inc->poly_count]=la;inc->poly_lon[inc->poly_count]=lo;inc->poly_count++;
}

static void lt_poly_push_front(struct LiveIncident*inc,s32 la,s32 lo){
 if(inc->poly_count>=LT_INC_PTS)return;
 if(inc->poly_count>0&&inc->poly_lat[0]==la&&inc->poly_lon[0]==lo)return;
 for(int i=(int)inc->poly_count;i>0;i--){
  inc->poly_lat[i]=inc->poly_lat[i-1];inc->poly_lon[i]=inc->poly_lon[i-1];
 }
 inc->poly_lat[0]=la;inc->poly_lon[0]=lo;inc->poly_count++;
}

/* Extend snapped affected road polyline by one well-aligned connected CPR2 base
 * arc at either the front (at_front=1) or back (at_front=0) within inc->rad_m. */
static int lt_extend_corridor(struct LiveIncident*inc,int at_front){
 if(inc->poly_count<2||inc->poly_count+2>=LT_INC_PTS||inc->arc_count>=LT_INC_ARCS)return 0;
 s32 end_la=at_front?inc->poly_lat[0]:inc->poly_lat[inc->poly_count-1];
 s32 end_lo=at_front?inc->poly_lon[0]:inc->poly_lon[inc->poly_count-1];
 s32 adj_la=at_front?inc->poly_lat[1]:inc->poly_lat[inc->poly_count-2];
 s32 adj_lo=at_front?inc->poly_lon[1]:inc->poly_lon[inc->poly_count-2];
 if(geo_seg_m(end_la,end_lo,inc->lat,inc->lon)>inc->rad_m)return 0;
 int want_dir=nav_heading10(adj_la,adj_lo,end_la,end_lo);
 struct CprTile tile;
 if(!route_find_tile(tile_div(end_lo,6),tile_div(end_la,6),&tile))return 0;
 u32 best_aid=ROUTE_NOARC;struct CprBase best_b;int best_rev=0,best_diff=55;
 u32 lim=tile.count>128u?128u:tile.count;
 for(u32 i=0;i<lim;i++){
  u32 aid;struct CprBase b;struct CprPoint p0,p1,q;
  if(!route_read_ref(2,tile.first+i,&aid)||!route_read_base(aid,&b)||b.geom_count<2)continue;
  if(lt_inc_has_phys(inc,b.geom_first))continue;
  if(!route_base_point(&b,0,&p0)||!route_base_point(&b,b.geom_count-1u,&p1))continue;
  int match_start=(p0.lat==end_la&&p0.lon==end_lo);
  int match_end=(p1.lat==end_la&&p1.lon==end_lo);
  if(!match_start&&!match_end)continue;
  int rev=match_end?1:0;
  if(!route_base_point(&b,rev?(b.geom_count-2u):1u,&q))continue;
  int h=nav_heading10(end_la,end_lo,q.lat,q.lon);
  if(want_dir>=0&&h>=0){
   int diff=traffic_heading_delta(want_dir,h);
   if(diff<best_diff){best_diff=diff;best_aid=aid;best_b=b;best_rev=rev;}
  }
 }
 if(best_aid==ROUTE_NOARC)return 0;
 lt_inc_add_arc(inc,best_aid,best_b.geom_first);
 /* Also register reverse twin sharing geom_first so both travel directions are covered. */
 for(u32 i=0;i<lim;i++){
  u32 aid;struct CprBase b;
  if(!route_read_ref(2,tile.first+i,&aid)||aid==best_aid||!route_read_base(aid,&b))continue;
  if(b.geom_first==best_b.geom_first){lt_inc_add_arc(inc,aid,b.geom_first);break;}
 }
 for(u32 k=1;k<best_b.geom_count;k++){
  u32 gi=best_rev?(best_b.geom_count-1u-k):k;
  struct CprPoint p;
  if(!route_base_point(&best_b,gi,&p))break;
  if(at_front)lt_poly_push_front(inc,p.lat,p.lon);else lt_poly_push_back(inc,p.lat,p.lon);
  if(geo_seg_m(p.lat,p.lon,inc->lat,inc->lon)>inc->rad_m)break;
 }
 return 1;
}

static void lt_snap_incident(struct LiveIncident*inc){
 inc->arc_valid=0;inc->arc_count=0;inc->poly_count=0;inc->arc_region=atlas_route_region;
 inc->arc_id=ROUTE_NOARC;inc->arc_phys=ROUTE_NOARC;
 if(!routeok)return;
 struct RouteSnapCandidate c[4];
 int n=route_snap_candidates(inc->lat,inc->lon,ROUTE_SNAP_D2,1,0,c,4);
 if(n<=0||c[0].arc==ROUTE_NOARC)return;
 struct CprBase b0;
 if(!route_read_base(c[0].arc,&b0)||b0.geom_count<2)return;
 lt_inc_add_arc(inc,c[0].arc,b0.geom_first);
 /* Include reverse twin on two-way roads so the closure covers both directions. */
 for(int i=1;i<n;i++){
  struct CprBase bi;
  if(c[i].arc!=ROUTE_NOARC&&route_read_base(c[i].arc,&bi)&&bi.geom_first==b0.geom_first){
   lt_inc_add_arc(inc,c[i].arc,bi.geom_first);
  }
 }
 /* Extract the exact snapped road portion around c[0].geom_seg within inc->rad_m. */
 u32 seg=c[0].geom_seg;
 if(seg+1u>=b0.geom_count)seg=b0.geom_count-2u;
 u32 lo=seg,hi=seg+1u;
 while(lo>0){
  struct CprPoint p;
  if(!route_base_point(&b0,lo-1u,&p)||geo_seg_m(p.lat,p.lon,inc->lat,inc->lon)>inc->rad_m)break;
  lo--;
 }
 while(hi+1u<b0.geom_count){
  struct CprPoint p;
  if(!route_base_point(&b0,hi+1u,&p)||geo_seg_m(p.lat,p.lon,inc->lat,inc->lon)>inc->rad_m)break;
  hi++;
 }
 for(u32 k=lo;k<=hi&&inc->poly_count<LT_INC_PTS;k++){
  struct CprPoint p;
  if(route_base_point(&b0,k,&p))lt_poly_push_back(inc,p.lat,p.lon);
 }
 /* Extend along up to 2 connected corridor arcs each way when the street block is short. */
 for(int pass=0;pass<2;pass++){
  int m=0;
  if(lo==0)m|=lt_extend_corridor(inc,1);
  if(hi+1u==b0.geom_count)m|=lt_extend_corridor(inc,0);
  if(!m)break;
 }
}

static void lt_route_region_changed(void){
 lt_bad_clear();
 for(int i=0;i<LIVE_INC_MAX;i++){
  struct LiveIncident*inc=&lt_inc[i];
  if(!inc->active||inc->arc_region==atlas_route_region)continue;
  struct LiveIncident snapped=*inc;
  lt_snap_incident(&snapped);
  if(snapped.arc_valid)*inc=snapped;
 }
}

static int lt_apply(u32 packed_a,s32 ttl_min,s32 lat,s32 lon,const char*name,u32 now){
 u32 slot=packed_a&0xffu;
 u8 sev=(u8)((packed_a>>8)&0xffu);
 u16 rad=(u16)((packed_a>>16)&0xffffu);
 if(slot==LIVE_INC_MAX&&sev==LT_SEV_CLEAR){lt_clear_all();return 1;}
 if(slot>=LIVE_INC_MAX)return 0;
 if(sev==LT_SEV_CLEAR){
  lt_inc[slot].active=0;
  lt_bad_clear();
  lt_recount(now);lt_serial++;render_background_dirty=1;
  return 1;
 }
 if(sev!=LT_SEV_CLOSED)return 0;
 if(rad<50u)rad=250u;if(rad>5000u)rad=5000u;
 if(ttl_min<5)ttl_min=15;if(ttl_min>360)ttl_min=360;
 struct LiveIncident*inc=&lt_inc[slot];
 memzero(inc,sizeof(*inc));
 inc->active=1;inc->rad_m=rad;
 inc->lat=lat;inc->lon=lon;
 inc->expires_ms=now+(u32)ttl_min*60000u;
 copystr(inc->name,sizeof(inc->name),name&&name[0]?name:"Road closed");
 lt_bad_clear();
 lt_snap_incident(inc);
 lt_recount(now);
 lt_serial++;
 render_background_dirty=1;
 return 1;
}

/* Match a CPR2 base arc or its physical polyline to a blocked road. */
static int lt_inc_matches_arc(const struct LiveIncident*inc,u32 aid,u32 phys){
 if(inc->arc_region!=atlas_route_region)return 0;
 for(u8 k=0;k<inc->arc_count;k++){
  if(inc->arc_ids[k]==aid||(phys!=ROUTE_NOARC&&inc->arc_phys_ids[k]==phys))return 1;
 }
 return 0;
}

static int lt_base_arc_closed(u32 base_aid,u32 phys_geom){
 if(!lt_active_count)return 0;
 for(int i=0;i<LIVE_INC_MAX;i++){
  const struct LiveIncident*inc=&lt_inc[i];
  if(inc->active&&lt_inc_matches_arc(inc,base_aid,phys_geom))return 1;
 }
 return 0;
}

/* A closure is impassable even in the soft avoid fallback. */
static int lt_ch_arc_closed(u32 aid,int is_shortcut,u32 base_id,u32 phys_geom){
 return lt_active_count&&(lt_is_bad_ch_arc(aid)||(!is_shortcut&&lt_base_arc_closed(base_id,phys_geom)));
}

/* Inspect the base arcs inside a contracted shortcut for closures. */
static int lt_ch_arc_contains_closure(u32 root_aid){
 static u32 stk[256];
 int sp=0,steps=0;
 stk[sp++]=root_aid;
 int use_q7=ch_use_qadj7();
 while(sp>0&&++steps<1024){
  u32 x=stk[--sp];
  if(use_q7){
   struct QRec7 q;if(!qadj7_read_qrec(x,&q))continue;
   if(qrec7_flags(&q)&CPR_ARC_SHORTCUT){
    if(sp+2<=256){stk[sp++]=q.right_geom;stk[sp++]=q.left;}
    continue;
   }
   if(lt_base_arc_closed(q.left,q.geom_first))return 1;
  }else{
   struct CprArc a;if(!route_read_arc(x,&a))continue;
   if(a.flags&CPR_ARC_SHORTCUT){
    if(sp+2<=256){stk[sp++]=a.right;stk[sp++]=a.left;}
    continue;
   }
   struct CprBase b;u32 phys=route_read_base(a.left,&b)?b.geom_first:ROUTE_NOARC;
   if(lt_base_arc_closed(a.left,phys))return 1;
  }
 }
 return 0;
}

static int lt_blacklist_closed_shortcuts(void){
 if(!lt_active_count||lt_retry_count>=12)return 0;
 int added=0;
 for(int i=0;i<route_build_nb;i++){
  u32 aid=ch_arc_path[i];
  if(lt_is_bad_ch_arc(aid))continue;
  if(lt_ch_arc_contains_closure(aid)){lt_bad_add(aid);added=1;}
 }
 if(added)lt_retry_count++;
 return added;
}

static int lt_route_has_closure(void){
 if(!lt_active_count)return 0;
 for(int i=route_head+1;i<route_n;i++){
  if(lt_base_arc_closed(route_seg_arc[i],route_seg_phys[i]))return 1;
 }
 return 0;
}

/* Offer a bypass or reroute when a closure affects guidance. During free
 * driving, warn when approaching the closed stretch. */
static void lt_service(u32 now){
 if(!lt_active_count)return;
 int before=lt_active_count;
 lt_recount(now);
 if(lt_active_count!=before){lt_serial++;render_background_dirty=1;}
 if(!lt_active_count||rp_active||trip_preview_replaced_route)return;

 /* Out-of-route free driving: notify in HC_STATUS when approaching an active incident. */
 if(!trip.active||route_status!=R_READY||route_n-route_head<3){
  if(!gps.fix)return;
  for(int i=0;i<LIVE_INC_MAX;i++){
   struct LiveIncident*inc=&lt_inc[i];
   if(!inc->active||inc->alerted)continue;
   u32 d=geo_seg_m(car_lat(),car_lon(),inc->lat,inc->lon);
   if(d<=sat_add32((u32)inc->rad_m,500u)){
    inc->alerted=1;
    hud_event_set(HUD_EVENT_TRAFFIC,ui_tr("Road closed ahead"),HUD_ERROR);
    break;
   }
  }
  return;
 }

 /* In-route: find affected span ahead and integrate into ClioPlay's diversion workflow. */
 for(int i=0;i<LIVE_INC_MAX;i++){
  struct LiveIncident*inc=&lt_inc[i];
  if(!inc->active||inc->alerted)continue;
  int hit_first=-1,hit_last=-1;u32 ahead_m=0u;
  for(int k=route_head+1;k<route_n;k++){
   ahead_m=sat_add32(ahead_m,route_seg_m[k]);
   if(ahead_m<45u)continue;
   int match=inc->arc_count&&inc->arc_region==atlas_route_region?lt_inc_matches_arc(inc,route_seg_arc[k],route_seg_phys[k]):
    geo_seg_m(route_lat[k],route_lon[k],inc->lat,inc->lon)<=inc->rad_m;
   if(match){
    if(hit_first<0)hit_first=k;
    hit_last=k;
   }else if(hit_first>=0&&ahead_m>sat_add32((u32)inc->rad_m,600u)){
    break;
   }
  }
  if(hit_first<0)continue;
  inc->alerted=1;
  hud_event_set(HUD_EVENT_TRAFFIC,ui_tr("Road closed ahead"),HUD_ERROR);
  /* Locate legal divergence & rejoin turn-state nodes straddling the incident. */
  int begin=-1,join=-1;
  u32 back_m=0u;
  for(int a=hit_first-1;a>route_head;a--){
   back_m=sat_add32(back_m,route_seg_m[a+1]);
   if(route_node[a]!=ROUTE_NOARC){begin=a;if(back_m>=180u)break;}
  }
  u32 fwd_m=0u;
  for(int b=hit_last;b<route_n;b++){
   if(b>hit_last)fwd_m=sat_add32(fwd_m,route_seg_m[b]);
   if(route_node[b]!=ROUTE_NOARC&&b>begin){join=b;if(fwd_m>=220u)break;}
  }
  if(begin>route_head&&join>begin&&join<route_n&&!traffic_searching){
   u32 raw=0u;
   for(int k=begin+1;k<=join;k++)raw=sat_add32(raw,route_seg_cost[k]);
   if(raw>0u&&raw<=TRAFFIC_LOOKAHEAD_DS){
    struct CprNode bn;
    if(route_read_node(route_node[begin],&bn))route_dest_comp=bn.comp;
    traffic_invalidate();
    traffic_search_kind=TRAFFIC_SEARCH_CLOSURE;
    if(traffic_search_start(begin,join,route_seg_arc[hit_first],raw,0,now))break;
   }
  }
  /* If a road closure cannot be bypassed locally, immediately full-reroute around it. */
  trip_schedule_route();
  break;
 }
}

static int lt_en_route(void){
 return rp_active||(trip.active&&!trip.paused&&(route_status==R_READY||route_status==R_CALC));
}

static int lt_inc_on_route(const struct LiveIncident*inc){
 if(!trip.active||trip.paused||route_status!=R_READY||(rp_active&&rp_mode!=RP_MODE_DIVERSION)||!inc->arc_count)return 0;
 for(int i=route_head+1;i<route_n;i++){
  if(lt_inc_matches_arc(inc,route_seg_arc[i],route_seg_phys[i]))return 1;
 }
 return 0;
}

/* Draw affected road stretches only when driving without an active route.
 * En-route incidents affecting the active route are styled directly by
 * draw_route_overlay() (closure gap); once a diversion is
 * selected or an incident lies off-route, its road highlight disappears. */
static void lt_draw_road_overlays(int z){
 if(!lt_active_count||lt_en_route())return;
 int rw4=route_width_q4(z),rcas4=z>=6?16:10;
 int passes=z>=5?2:1;
 for(int i=0;i<LIVE_INC_MAX;i++){
  const struct LiveIncident*inc=&lt_inc[i];
  if(!inc->active||inc->poly_count<2)continue;
  int x[LT_INC_PTS],y[LT_INC_PTS],n=(int)inc->poly_count;
  for(int k=0;k<n;k++)map_project_q8(inc->poly_lat[k],inc->poly_lon[k],z,&x[k],&y[k]);
  for(int pass=0;pass<passes;pass++){
   int is_cas=(passes==2&&pass==0);
   map_mask_begin(is_cas?MAP_MASK_ROUTE_CASING:2);map_mask_select(1);
   u16 col=is_cas?C_ROUTE_CASING:C_ROAD_CLOSED;
#if MAP_ANTIALIAS
   map_coverage_cols[1]=col;
#endif
   route_stroke_w4(x,y,n,col,is_cas?rw4+rcas4*2:rw4,z);
   map_mask_end();
  }
 }
}

struct LtMarkerSegment {s32 ax,ay,bx,by;};
static int lt_marker_segment(const struct LiveIncident*inc,int on_route,int i,int z,struct LtMarkerSegment*p){
 if(on_route){
  if(!lt_inc_matches_arc(inc,route_seg_arc[i],route_seg_phys[i]))return 0;
  route_project_vertex(i-1,z,&p->ax,&p->ay);
  route_project_vertex(i,z,&p->bx,&p->by);
 }else{
  map_project_q8(inc->poly_lat[i-1],inc->poly_lon[i-1],z,&p->ax,&p->ay);
  map_project_q8(inc->poly_lat[i],inc->poly_lon[i],z,&p->bx,&p->by);
 }
 return road_clip_q8(&p->ax,&p->ay,&p->bx,&p->by,10*256,(MAP_TOP+10)*256,(W-10)*256,(MAP_BOTTOM-10)*256);
}

/* Centre on the screen-space length of the longest visible connected stretch.
 * Uneven vertices, route clipping and viewport edges all use the drawn path. */
static int lt_inc_marker(const struct LiveIncident*inc,int z,int*xq,int*yq){
 int on_route=lt_inc_on_route(inc),first=1,last=inc->poly_count-1;
 if(on_route)route_draw_window(&first,&last);
 else if(last<1){
  map_project_q8(inc->lat,inc->lon,z,xq,yq);
  return 1;
 }
 int run_first=first,best_first=first,best_last=first,visible=0;
 s32 last_x=0,last_y=0;
 u32 run=0,best=0;
 for(int i=first;i<=last;i++){
  struct LtMarkerSegment p;
  if(!lt_marker_segment(inc,on_route,i,z,&p)){run=0;continue;}
  if(!visible){*xq=p.ax;*yq=p.ay;visible=1;}
  if(!run||p.ax!=last_x||p.ay!=last_y){run=0;run_first=i;}
  last_x=p.bx;last_y=p.by;
  run+=route_screen_len_q8(p.ax,p.ay,p.bx,p.by);
  if(run>best){best=run;best_first=run_first;best_last=i;}
 }
 if(!best)return visible;
 u32 left=best/2u;
 for(int i=best_first;i<=best_last;i++){
  struct LtMarkerSegment p;
  if(!lt_marker_segment(inc,on_route,i,z,&p))return 0;
  u32 len=route_screen_len_q8(p.ax,p.ay,p.bx,p.by);
  if(len&&left<=len){
   u32 q=(u32)map_ratio_q16(left,len);
   *xq=route_lerp_q16(p.ax,p.bx,q);
   *yq=route_lerp_q16(p.ay,p.by,q);
   return 1;
  }
  left-=len;
 }
 return 0;
}

/* Draw a red no-entry sign centred on the affected road segment.
 * While en-route, only incidents affecting the active route draw markers (once a
 * diversion is selected, off-route signage disappears); free driving shows all. */
static void lt_draw_markers(int z){
 if(!lt_active_count||(rp_active&&rp_mode!=RP_MODE_DIVERSION))return;
 int en_route=lt_en_route();
 for(int i=0;i<LIVE_INC_MAX;i++){
  const struct LiveIncident*inc=&lt_inc[i];
  if(!inc->active)continue;
  if(en_route&&!lt_inc_on_route(inc))continue;
  int xq,yq;
  if(!lt_inc_marker(inc,z,&xq,&yq))continue;
  int x=(xq+128)>>8,y=(yq+128)>>8;
  if(x<10||x>W-10||y<MAP_TOP+10||y>MAP_BOTTOM-10)continue;
  round_rect(x-9,y-9,18,18,9,0xffff,15);
  round_rect(x-7,y-7,14,14,7,C_ROAD_CLOSED,15);
  round_rect(x-5,y-2,10,4,1,0xffff,15);
 }
}

#endif
