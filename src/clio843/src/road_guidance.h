#pragma once
/* CPG1 keys are directed BASE indices. Geometry offsets can be shared
 * between directions and must never be used to look up signs. */
struct LgBranch {u32 id;struct CprBase base;struct LgRecord record;};
struct LgFork {int count;struct LgBranch branch[2];};
static u32 lg_range(int lanes,int major){
 if(!major)return lanes?350:450;
 if(pref.advance==1)return lanes?700:1200;
 if(pref.advance==2)return lanes?1500:2500;
 return lanes?1200:2000;
}
static int lg_major(const struct CprBase*a){return a->cls<=2&&!(a->flags&4);}
/* The node's edge list is INCOMING. Check source states on the local
 * routing tile so a prohibited turn or parallel carriageway cannot qualify. */
static int lg_branches(const struct CprBase*a,struct LgFork*f){
 struct CprNode n;struct CprTile tile;
 f->count=0;
 if(!route_read_node(a->to_state,&n)||!route_find_tile(tile_div(n.lon,6),tile_div(n.lat,6),&tile)||tile.count>128)return 0;
 for(u32 j=0;j<tile.count;j++){
  u32 id;struct CprBase b;
  if(!route_read_ref(2,tile.first+j,&id)||!route_read_base(id,&b))return 0;
  if(b.geom_first==a->geom_first)continue;
  if(b.src_count>32)return 0;
  for(u32 k=0;k<b.src_count;k++){
   u32 from;if(!route_read_srcref(b.src_first+k,&from))return 0;
   if(from!=a->to_state)continue;
   if(f->count==2||!lg_major(&b))return 0;
   struct LgBranch*r=&f->branch[f->count++];
   r->id=id;r->base=b;lg_fetch_arc(id,&r->record);break;
  }
 }
 return f->count;
}
/* Compare branches beyond the gore, without rounding to 10 degree bearings. */
static int lg_vector(const struct CprBase*a,int reverse,int*x,int*y){
 struct CprPoint p,q;
 if(a->geom_count<2||!route_base_point(a,reverse?a->geom_count-1:0,&p))return 0;
 for(int i=1;i<a->geom_count&&i<=24;i++){
  if(!route_base_point(a,reverse?a->geom_count-1-i:i,&q))return 0;
  if(nav_seg_m(p.lat,p.lon,q.lat,q.lon)>=90)break;
 }
 *x=lon_scale(lon_delta(q.lon-p.lon),coslat_q15(p.lat));*y=q.lat-p.lat;
 return iabs32(*x)+iabs32(*y)>=12&&iabs32(*x)+iabs32(*y)<5000;
}
static int lg_branch_side(const struct CprBase*a,const struct CprBase*b,const struct CprBase*c){
 int x,y,u,v,s,t;
 if(!lg_vector(a,1,&s,&t)||!lg_vector(b,0,&x,&y)||!lg_vector(c,0,&u,&v))return 0;
 int dot=x*u+y*v,cross=x*v-y*u;
 if(s*x+t*y>=0||s*u+t*v>=0||dot<=0||iabs32(cross)<=dot/50)return 0;
 return cross<0?MAN_SLIGHT_LEFT:MAN_SLIGHT_RIGHT;
}
static int lg_lane_side(const struct LgRecord*r){
 int mask=0;
 for(int i=0;i<r->lane_count;i++)mask|=r->lanes[i];
 if(!(mask&LG_LANE_THRU))return 0;
 int left=mask&(LG_LANE_LEFT|LG_LANE_SLEFT),right=mask&(LG_LANE_RIGHT|LG_LANE_SRIGHT);
 return !!left==!!right?0:left?MAN_SLIGHT_LEFT:MAN_SLIGHT_RIGHT;
}
static int lg_fork_turn(u32 in,u32 out,const struct CprBase*a,const struct CprBase*b,int*kind){
 if(!lg_ok||(pref.signs_off&&!pref.lane_guidance)||!lg_major(a)||!lg_major(b)||a->geom_first==b->geom_first)return 0;
 struct LgRecord approach,chosen;struct LgFork f;
 lg_fetch_arc(in,&approach);lg_fetch_arc(out,&chosen);
 int side=lg_lane_side(&approach);
 if(!side&&!chosen.exit_ref[0]&&!(b->cls<a->cls&&chosen.shield_ref[0]))return 0;
 int count=lg_branches(a,&f);
 if(count==1&&f.branch[0].id==out&&b->cls<a->cls&&chosen.shield_ref[0]){
  struct CprNode n;int x,y,u,v;
  if(route_read_node(a->to_state,&n)&&n.edge_count>1&&lg_vector(a,1,&x,&y)&&lg_vector(b,0,&u,&v)&&x*u+y*v<0&&x*v!=y*u){
   *kind=FORK_MERGE;return x*v-y*u>0?MAN_SLIGHT_LEFT:MAN_SLIGHT_RIGHT;
  }
 }
 if(count!=2)return 0;
 struct LgBranch*other=&f.branch[f.branch[0].id==out?1:0];
 if(f.branch[0].id!=out&&f.branch[1].id!=out)return 0;
 if(!chosen.exit_ref[0]&&!other->record.exit_ref[0]&&
    (!side||!chosen.dest[0]||streq(chosen.dest,other->record.dest)))return 0;
 int turn=lg_branch_side(a,b,&other->base);if(!turn)return 0;
 if(side)*kind=turn==side?FORK_EXIT:FORK_KEEP;
 else if(chosen.exit_ref[0]&&!other->record.exit_ref[0])*kind=FORK_EXIT;
 else *kind=FORK_SPLIT;
 return turn;
}

/* Passive guidance never changes navigation, emits a chime or selects a
 * lane. Follow one unambiguous graph step per model tick, up to 24 steps. */
static struct {
 u32 next,arc,walk,steps,dist,remaining;
 int valid,matched;
 struct LgRecord sign;
} lg_free;
static void lg_passive_clear(void){memzero(&lg_free,sizeof(lg_free));}
static void lg_passive_service(u32 now){
 if(!lg_ok||!routeok||pref.passive_off||pref.signs_off||trip.active||route_status==R_CALC||
    !gps.fix||!display_course_valid||gps.mph10<100||freecam||rp_active||(screen!=SCR_MAP&&!dash_menu_docked())){
  lg_passive_clear();return;
 }
 if(!lg_free.matched&&lg_free.next&&(s32)(now-lg_free.next)<0)return;
 if(!lg_free.matched||(s32)(now-lg_free.next)>=0){
  struct RouteSnapCandidate c[4];struct CprBase a;struct CprPoint p,q;
  int n=route_snap_candidates(car_lat(),car_lon(),144,0,0,c,4),match=-1;
  for(int i=0;i<n;i++){
   if(!route_read_base(c[i].arc,&a)||!lg_major(&a)||c[i].d2>c[0].d2+16||
      !route_base_point(&a,c[i].geom_seg,&p)||!route_base_point(&a,c[i].geom_seg+1,&q))continue;
   int h=nav_heading10(p.lat,p.lon,q.lat,q.lon),d=iabs32(h-map_course());
   if(h<0||(d>35&&d<325))continue;
   if(match>=0){match=-1;break;}match=i;
  }
  if(match<0){lg_passive_clear();lg_free.next=now+1000;return;}
  struct RouteSnapCandidate*r=&c[match];
  if(!lg_free.matched||lg_free.arc!=r->arc){
   lg_passive_clear();lg_free.matched=1;lg_free.walk=lg_free.arc=r->arc;
  }
  lg_free.remaining=r->total_u>r->along_u?r->total_u-r->along_u:0;
  lg_free.remaining+=(lg_free.remaining>>3)-(lg_free.remaining>>6);
  lg_free.next=now+500;
 }
 if(lg_free.valid||lg_free.steps>=24||lg_free.dist+lg_free.remaining>lg_range(0,1))return;
 struct CprBase a;struct LgFork f;
 if(!route_read_base(lg_free.walk,&a)){lg_passive_clear();return;}
 int n=lg_branches(&a,&f);lg_free.steps++;
 if(n==1){
  struct CprBase*b=&f.branch[0].base;struct CprPoint p,q;
  if(b->geom_count>256||!route_base_point(b,0,&p)){lg_free.steps=24;return;}
  for(int i=1;i<b->geom_count;i++){
   if(!route_base_point(b,i,&q)){lg_free.steps=24;return;}
   lg_free.dist+=nav_seg_m(p.lat,p.lon,q.lat,q.lon);p=q;
  }
  lg_free.walk=f.branch[0].id;return;
 }
 lg_free.steps=24;if(n!=2)return;
 struct LgRecord approach;lg_fetch_arc(lg_free.walk,&approach);
 int side=lg_lane_side(&approach);
 int first=lg_branch_side(&a,&f.branch[0].base,&f.branch[1].base);
 if(!first)return;
 int idx=side?(side==first?0:1):f.branch[0].record.exit_ref[0]?0:1;
 struct LgRecord*r=&f.branch[idx].record;
 if(!r->exit_ref[0]||!r->dest[0]||(!side&&f.branch[1-idx].record.exit_ref[0]))return;
 lg_free.sign=*r;lg_free.sign.lane_count=approach.lane_count;
 for(int i=0;i<approach.lane_count;i++)lg_free.sign.lanes[i]=approach.lanes[i];
 lg_free.sign.flags=LG_FLAG_SIGN|(approach.lane_count?LG_FLAG_LANES:0);
 lg_free.valid=1;
}
