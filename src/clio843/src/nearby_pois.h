/* Offline Nearby & Along-Route POI discovery from existing CPM5 Z3/Z5 tiles.
 * - Nearby scope: Z5 3x3 around origin + Z3 ring-by-ring up to 12 km.
 * - On-route scope (v4.0): samples active route + cached multi-stop future legs
 *   up to 60 km ahead, scans corridor Z5/Z3 tiles, projects each POI onto the
 *   corridor to compute exact ahead distance (along_m) & detour offset (off_m),
 *   strictly rejects POIs behind the car or off-corridor, and ranks in forward
 *   journey order. Pure freestanding integer C, zero heap, zero map rebuild. */
#ifndef CLIO_NEARBY_POIS_H
#define CLIO_NEARBY_POIS_H

#define NEARBY_MAX 20
#define NEARBY_MAX_DIST_M 12000u
#define NEARBY_ROUTE_MAX_DIST_M 60000u
#define NEARBY_ROUTE_MAX_OFF_M 850u
#define NEARBY_ROUTE_SAMPLES 128
#define NEARBY_ROUTE_TILES 64
enum {NEARBY_CAT_FUEL=0,NEARBY_CAT_PARKING=1,NEARBY_CAT_HOSPITAL=2,NEARBY_CAT_COUNT=3};
enum {NEARBY_SCOPE_NEARBY=0,NEARBY_SCOPE_ROUTE=1};
struct NearbyPoi {s32 lat,lon;u32 dist_m,off_m;u8 kind,preferred;char name[113];};
static struct NearbyPoi nearby_pois[NEARBY_MAX];
static int nearby_count=0,nearby_category=0,nearby_status=0,nearby_scope=NEARBY_SCOPE_NEARBY;

static u32 nearby_scan_id,nearby_detour_serial;
static int nearby_insert_index(const struct NearbyPoi*p){
 int k=trip.active_idx;
 if(nearby_scope!=NEARBY_SCOPE_ROUTE)return k;
 u32 cum=route_result_m;
 while(k<trip.count-1&&p->dist_m>cum+150u){
  if(trip_legs[++k].status!=TLEG_READY)return trip.count-1;
  cum=sat_add32(cum,trip_legs[k].dist_m);
 }
 return k;
}
static int nearby_kind_for_cat(int cat){
 return cat==NEARBY_CAT_FUEL?6:(cat==NEARBY_CAT_PARKING?7:8);
}
static const char*nearby_cat_title(int cat){
 return cat==NEARBY_CAT_FUEL?"Fuel":(cat==NEARBY_CAT_PARKING?"Parking":"Hospital");
}
static int nearby_route_available(void){
 return route_status==R_READY&&route_n-route_head>=2;
}
static int nearby_origin(s32*lat,s32*lon){
 if(gps.fix||track_valid){*lat=car_lat();*lon=car_lon();return 1;}
 if(lastfix_valid){*lat=lastfix_lat;*lon=lastfix_lon;return 1;}
 return 0;
}
static int nearby_is_generic(const char*s){
 return !s||!s[0]||streq(s,"FUEL")||streq(s,"PARKING")||streq(s,"HOSPITAL");
}
static int nearby_before(const struct NearbyPoi*a,const struct NearbyPoi*b){
 u32 ea=a->preferred?(a->dist_m>600u?a->dist_m-600u:0u):a->dist_m;
 u32 eb=b->preferred?(b->dist_m>600u?b->dist_m-600u:0u):b->dist_m;
 if(ea!=eb)return ea<eb;
 if(a->dist_m!=b->dist_m)return a->dist_m<b->dist_m;
 if(a->lat!=b->lat)return a->lat<b->lat;
 return a->lon<b->lon;
}
/* Chronological forward order along the route; within a 250 m junction cluster,
 * prefer preferred stations and then smaller detour offset. */
static int nearby_before_route(const struct NearbyPoi*a,const struct NearbyPoi*b){
 u32 diff=a->dist_m>b->dist_m?a->dist_m-b->dist_m:b->dist_m-a->dist_m;
 if(diff<=250u){
  if(a->preferred!=b->preferred)return a->preferred>b->preferred;
  if(a->off_m!=b->off_m)return a->off_m<b->off_m;
 }
 if(a->dist_m!=b->dist_m)return a->dist_m<b->dist_m;
 if(a->off_m!=b->off_m)return a->off_m<b->off_m;
 if(a->lat!=b->lat)return a->lat<b->lat;
 return a->lon<b->lon;
}
static void nearby_offer_ex(s32 lat,s32 lon,u32 dist_m,u32 off_m,u8 kind,const char*name,int route_mode){
 u32 lim=route_mode?NEARBY_ROUTE_MAX_DIST_M:NEARBY_MAX_DIST_M;
 u32 dedup_m=route_mode?160u:65u;
 s32 dedup_lat=route_mode?160:65,dedup_lon=route_mode?260:110;
 if(dist_m>lim)return;
 for(int i=0;i<nearby_count;i++){
  struct NearbyPoi*e=&nearby_pois[i];
  if(e->kind==kind&&iabs32(lat-e->lat)<=dedup_lat&&iabs32(lon-e->lon)<=dedup_lon&&geo_seg_m(lat,lon,e->lat,e->lon)<=dedup_m){
   int changed=0;
   if(nearby_is_generic(e->name)&&!nearby_is_generic(name)){copystr(e->name,sizeof(e->name),name);changed=1;}
   if(route_mode?(off_m<e->off_m||(off_m==e->off_m&&dist_m<e->dist_m)):(dist_m<e->dist_m)){
    e->lat=lat;e->lon=lon;e->dist_m=dist_m;e->off_m=off_m;changed=1;
   }
   u8 np=ml_poi_affinity(kind,e->lat,e->lon,e->name)>=2u?1u:0u;
   if(np!=e->preferred){e->preferred=np;changed=1;}
   if(changed){
    while(i>0&&(route_mode?nearby_before_route(&nearby_pois[i],&nearby_pois[i-1]):nearby_before(&nearby_pois[i],&nearby_pois[i-1]))){
     struct NearbyPoi tmp=nearby_pois[i-1];nearby_pois[i-1]=nearby_pois[i];nearby_pois[i]=tmp;i--;
    }
   }
   return;
  }
 }
 struct NearbyPoi p;p.lat=lat;p.lon=lon;p.dist_m=dist_m;p.off_m=off_m;p.kind=kind;
 copystr(p.name,sizeof(p.name),name&&name[0]?name:(kind==6?"FUEL":kind==7?"PARKING":"HOSPITAL"));
 p.preferred=ml_poi_affinity(kind,lat,lon,p.name)>=2u?1u:0u;
 int at=0;
 while(at<nearby_count&&!(route_mode?nearby_before_route(&p,&nearby_pois[at]):nearby_before(&p,&nearby_pois[at])))at++;
 if(at>=NEARBY_MAX)return;
 if(nearby_count<NEARBY_MAX)nearby_count++;
 for(int i=nearby_count-1;i>at;i--)nearby_pois[i]=nearby_pois[i-1];
 nearby_pois[at]=p;
}
static void nearby_offer(s32 lat,s32 lon,u32 dist_m,u8 kind,const char*name){
 nearby_offer_ex(lat,lon,dist_m,0u,kind,name,0);
}
static void nearby_scan_tile(struct Tile*t,int want_kind,s32 olat,s32 olon){
 if(!t||t->len<8u)return;
 const u8*p=t->data,*end=t->data+t->len;
 u16 ng=rd16(p),nl=rd16(p+2);p+=8;
 for(u16 f=0;f<ng&&p+4<=end;f++){int np=p[2];p+=4+(unsigned)np*4u;if(p>end)return;}
 int span=span_for_level((int)t->lvl);
 for(u16 i=0;i<nl&&p+8<=end;i++){
  int kind=p[0];u16 lx=rd16(p+2),ly=rd16(p+4);int tl=p[6];p+=8;
  if(p+tl>end)return;
  if(kind==want_kind&&tl>0&&tl<113){
   char b[113];for(int j=0;j<tl;j++)b[j]=(char)p[j];b[tl]=0;
   s32 lon=(s32)t->tx*span+map_tile_offset(lx,(u32)span);
   s32 lat=(s32)t->ty*span+map_tile_offset(ly,(u32)span);
   nearby_offer(lat,lon,geo_seg_m(olat,olon,lat,lon),(u8)kind,b);
  }
  p+=tl;
 }
}

/* Sampled forward corridor for "On my route" POI search (active leg + ready
 * future legs, capped cleanly at NEARBY_ROUTE_MAX_DIST_M & 128 vertices). */
static s32 nr_lat[NEARBY_ROUTE_SAMPLES],nr_lon[NEARBY_ROUTE_SAMPLES];
static u32 nr_along[NEARBY_ROUTE_SAMPLES];
static int nr_count=0;
static s32 nr_min_lat,nr_max_lat,nr_min_lon,nr_max_lon;

static void nr_push_point(s32 lat,s32 lon,u32 along_m,int force){
 if(!nr_count){
  nr_lat[0]=lat;nr_lon[0]=lon;nr_along[0]=0u;nr_count=1;
  nr_min_lat=nr_max_lat=lat;nr_min_lon=nr_max_lon=lon;
  return;
 }
 if(nr_count>=NEARBY_ROUTE_SAMPLES)return;
 u32 d=along_m>nr_along[nr_count-1]?along_m-nr_along[nr_count-1]:0u;
 if(!force&&d<450u)return;
 if(lat==nr_lat[nr_count-1]&&lon==nr_lon[nr_count-1])return;
 nr_lat[nr_count]=lat;nr_lon[nr_count]=lon;nr_along[nr_count]=along_m;nr_count++;
 if(lat<nr_min_lat)nr_min_lat=lat;if(lat>nr_max_lat)nr_max_lat=lat;
 if(lon<nr_min_lon)nr_min_lon=lon;if(lon>nr_max_lon)nr_max_lon=lon;
}
static void nr_push_segment(s32 plat,s32 plon,s32 la,s32 lo,u32 prev_cum,u32 seg,int force_end){
 if(prev_cum>=NEARBY_ROUTE_MAX_DIST_M||nr_count>=NEARBY_ROUTE_SAMPLES)return;
 if(seg>0u&&sat_add32(prev_cum,seg)>NEARBY_ROUTE_MAX_DIST_M){
  u32 rem=NEARBY_ROUTE_MAX_DIST_M-prev_cum;
  u32 q=udiv32(rem<<16,seg);
  la=route_lerp_q16(plat,la,q);lo=route_lerp_q16(plon,lo,q);
  seg=rem;force_end=1;
 }
 /* Subdivide long straight motorway/rural segments so Z5 (<=5 km) and Z3
  * (<=60 km) tile sweeps never skip intermediate tiles. */
 u32 pos=0u;
 while(pos<seg&&nr_count<NEARBY_ROUTE_SAMPLES-1){
  u32 step=sat_add32(prev_cum,pos)<5000u?450u:1000u;
  if(seg-pos<=step)break;
  pos+=step;
  u32 q=udiv32(pos<<16,seg);
  nr_push_point(route_lerp_q16(plat,la,q),route_lerp_q16(plon,lo,q),sat_add32(prev_cum,pos),1);
 }
 nr_push_point(la,lo,sat_add32(prev_cum,seg),force_end);
}
static int nearby_build_corridor(void){
 nr_count=0;
 if(!nearby_route_available())return 0;
 s32 plat=route_lat[route_head],plon=route_lon[route_head];
 u32 cum=0u;
 nr_push_point(plat,plon,0u,1);
 for(int i=route_head+1;i<route_n&&cum<NEARBY_ROUTE_MAX_DIST_M&&nr_count<NEARBY_ROUTE_SAMPLES;i++){
  s32 la=route_lat[i],lo=route_lon[i];
  u32 seg=route_seg_m[i]?route_seg_m[i]:geo_seg_m(plat,plon,la,lo);
  u32 next_cum=sat_add32(cum,seg);
  int is_last=(i==route_n-1)||(next_cum>=NEARBY_ROUTE_MAX_DIST_M);
  nr_push_segment(plat,plon,la,lo,cum,seg,is_last);
  cum=next_cum;plat=la;plon=lo;
 }
 if(trip.active&&trip.count>1&&cum<NEARBY_ROUTE_MAX_DIST_M){
  for(int leg=trip.active_idx+1;leg<trip.count&&cum<NEARBY_ROUTE_MAX_DIST_M&&nr_count<NEARBY_ROUTE_SAMPLES;leg++){
   const struct TripLeg*L=&trip_legs[leg];
   if(L->status!=TLEG_READY||L->pt_n<2)break;
   for(u16 k=0;k<L->pt_n&&cum<NEARBY_ROUTE_MAX_DIST_M&&nr_count<NEARBY_ROUTE_SAMPLES;k++){
    s32 la=trip_future_lat[L->pt_off+k],lo=trip_future_lon[L->pt_off+k];
    u32 seg=geo_seg_m(plat,plon,la,lo);
    u32 next_cum=sat_add32(cum,seg);
    int is_edge=(k==0||k+1==L->pt_n||next_cum>=NEARBY_ROUTE_MAX_DIST_M);
    nr_push_segment(plat,plon,la,lo,cum,seg,is_edge);
    cum=next_cum;plat=la;plon=lo;
   }
  }
 }
 return nr_count>=2;
}
/* Project candidate POI onto sampled forward corridor; returns 1 when within
 * NEARBY_ROUTE_MAX_OFF_M and ahead of the car. Pure integer math. */
static int nearby_project_corridor(s32 plat,s32 plon,u32*out_along,u32*out_off){
 /* Fast overall corridor bbox reject (~1.2 km margin). */
 if(plat<nr_min_lat-1100||plat>nr_max_lat+1100||plon<nr_min_lon-2200||plon>nr_max_lon+2200)return 0;
 int cq=coslat_q15(plat);
 u32 best_off=NEARBY_ROUTE_MAX_OFF_M+1u;
 u32 best_along=0u;
 int found=0;
 for(int i=0;i+1<nr_count;i++){
  s32 ala=nr_lat[i],alo=nr_lon[i],bla=nr_lat[i+1],blo=nr_lon[i+1];
  s32 lo_la=ala<bla?ala:bla,hi_la=ala>bla?ala:bla;
  if(plat<lo_la-1000||plat>hi_la+1000)continue;
  s32 lo_lo=alo<blo?alo:blo,hi_lo=alo>blo?alo:blo;
  if(plon<lo_lo-2000||plon>hi_lo+2000)continue;
  s32 ax=lon_scale(alo-plon,cq),ay=ala-plat;
  s32 bx=lon_scale(blo-plon,cq),by=bla-plat;
  long long vx=(long long)bx-ax,vy=(long long)by-ay;
  long long len2=vx*vx+vy*vy;
  u32 q=0u;
  if(len2>0){
   long long dot=-((long long)ax*vx+(long long)ay*vy);
   if(dot<=0)q=0u;
   else if(dot>=len2)q=65536u;
   else{
    unsigned long long num=(unsigned long long)dot,den=(unsigned long long)len2;
    while(den>65535ULL){den=(den+1ULL)>>1;num=(num+1ULL)>>1;}
    q=num>=den?65536u:udiv32((u32)(num<<16),(u32)den);
   }
  }
  s32 qlat=route_lerp_q16(ala,bla,q),qlon=route_lerp_q16(alo,blo,q);
  u32 off_m=geo_seg_m(plat,plon,qlat,qlon);
  if(off_m<best_off){
   u32 seg_m=nr_along[i+1]>nr_along[i]?nr_along[i+1]-nr_along[i]:0u;
   u32 along=sat_add32(nr_along[i],route_mul_q16(seg_m,q));
   best_off=off_m;best_along=along;found=1;
  }
 }
 if(!found||best_off>NEARBY_ROUTE_MAX_OFF_M)return 0;
 /* Strictly exclude POIs behind or already right behind the car. */
 if(best_along<100u&&!(best_off<=120u&&best_along>=30u))return 0;
 *out_along=best_along;*out_off=best_off;
 return 1;
}
static void nearby_scan_tile_route(struct Tile*t,int want_kind){
 if(!t||t->len<8u)return;
 const u8*p=t->data,*end=t->data+t->len;
 u16 ng=rd16(p),nl=rd16(p+2);p+=8;
 for(u16 f=0;f<ng&&p+4<=end;f++){int np=p[2];p+=4+(unsigned)np*4u;if(p>end)return;}
 int span=span_for_level((int)t->lvl);
 for(u16 i=0;i<nl&&p+8<=end;i++){
  int kind=p[0];u16 lx=rd16(p+2),ly=rd16(p+4);int tl=p[6];p+=8;
  if(p+tl>end)return;
  if(kind==want_kind&&tl>0&&tl<113){
   s32 lon=(s32)t->tx*span+map_tile_offset(lx,(u32)span);
   s32 lat=(s32)t->ty*span+map_tile_offset(ly,(u32)span);
   u32 along_m=0u,off_m=0u;
   if(nearby_project_corridor(lat,lon,&along_m,&off_m)){
    char b[113];for(int j=0;j<tl;j++)b[j]=(char)p[j];b[tl]=0;
    nearby_offer_ex(lat,lon,along_m,off_m,(u8)kind,b,1);
   }
  }
  p+=tl;
 }
}
static void nearby_route_tile_add(int tx,int ty,int*txs,int*tys,int*nt){
 if(*nt>=NEARBY_ROUTE_TILES)return;
 for(int i=0;i<*nt;i++)if(txs[i]==tx&&tys[i]==ty)return;
 txs[*nt]=tx;tys[*nt]=ty;(*nt)++;
}
static void nearby_scan_route_level(int lvl,int want,u32 max_along_m,int max_tiles){
 if(lvl<(int)mh.minlvl||lvl>(int)mh.maxlvl)return;
 int span=span_for_level(lvl);
 int txs[NEARBY_ROUTE_TILES],tys[NEARBY_ROUTE_TILES],nt=0;
 if(max_tiles>NEARBY_ROUTE_TILES)max_tiles=NEARBY_ROUTE_TILES;
 /* ~1.0 km edge margin in world units for service stations near tile boundaries. */
 int margin=110;
 for(int i=0;i<nr_count&&nt<max_tiles;i++){
  if(nr_along[i]>max_along_m)break;
  s32 la=nr_lat[i],lo=nr_lon[i];
  int tx=tile_div(lo,lvl),ty=tile_div(la,lvl);
  nearby_route_tile_add(tx,ty,txs,tys,&nt);
  int lx=lo-tx*span,ly=la-ty*span;
  int dx=lx<margin?-1:(lx>span-margin?1:0);
  int dy=ly<margin?-1:(ly>span-margin?1:0);
  if(dx&&nt<max_tiles)nearby_route_tile_add(tx+dx,ty,txs,tys,&nt);
  if(dy&&nt<max_tiles)nearby_route_tile_add(tx,ty+dy,txs,tys,&nt);
  if(dx&&dy&&nt<max_tiles)nearby_route_tile_add(tx+dx,ty+dy,txs,tys,&nt);
 }
 for(int i=0;i<nt;i++){
  if(map_tile_in_pack(lvl,txs[i],tys[i]))nearby_scan_tile_route(get_tile((u8)lvl,txs[i],tys[i]),want);
 }
}
static void nearby_scan_route(int cat){
 nearby_category=cat;nearby_scope=NEARBY_SCOPE_ROUTE;nearby_count=0;nearby_status=0;
 if(!mapok){nearby_status=1;return;}
 if(!nearby_build_corridor()){nearby_status=2;return;}
 int want=nearby_kind_for_cat(cat);
 /* Pass 1: Z5 (~570 m tiles) for the first 5 km captures dense city-centre POIs. */
 nearby_scan_route_level(5,want,5000u,24);
 /* Pass 2: Z3 (~2.3 km tiles) sweeps the full 60 km corridor in <= 64 tile reads. */
 int blvl=(mh.minlvl<=3&&mh.maxlvl>=3)?3:(int)mh.maxlvl;
 if(blvl!=5)nearby_scan_route_level(blvl,want,NEARBY_ROUTE_MAX_DIST_M,NEARBY_ROUTE_TILES);
}
static void nearby_scan_ex(int cat,int scope){
 nearby_scan_id++;
 if(cat<0||cat>=NEARBY_CAT_COUNT)cat=0;
 if(scope==NEARBY_SCOPE_ROUTE&&nearby_route_available()){
  nearby_scan_route(cat);
  return;
 }
 nearby_category=cat;nearby_scope=NEARBY_SCOPE_NEARBY;nearby_count=0;nearby_status=0;
 if(!mapok){nearby_status=1;return;}
 s32 olat=0,olon=0;
 if(!nearby_origin(&olat,&olon)){nearby_status=2;return;}
 int want=nearby_kind_for_cat(cat);
 /* Pass 1: Z5 3x3 captures dense city-centre POIs that may overflow Z3 tiles. */
 if(mh.minlvl<=5&&mh.maxlvl>=5){
  int cx5=tile_div(olon,5),cy5=tile_div(olat,5);
  for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
   if(map_tile_in_pack(5,cx5+dx,cy5+dy))nearby_scan_tile(get_tile(5,cx5+dx,cy5+dy),want,olat,olon);
  }
 }
 /* Pass 2: Z3 ring-by-ring reaches ~10-12 km with early stop once full. */
 int blvl=(mh.minlvl<=3&&mh.maxlvl>=3)?3:(int)mh.maxlvl;
 int cx=tile_div(olon,blvl),cy=tile_div(olat,blvl),bspan=span_for_level(blvl);
 int cq=coslat_q15(olat);
 for(int r=0;r<=4;r++){
  if(r>=2&&nearby_count>=NEARBY_MAX){
   u32 gap=(u32)(r-1)*(u32)bspan;
   u32 ns_m=udiv32(gap*111u,100u);
   u32 ew_u=(u32)lon_scale((s32)gap,cq);
   u32 ew_m=udiv32(ew_u*111u,100u);
   u32 min_ring_m=ns_m<ew_m?ns_m:ew_m;
   if(min_ring_m>nearby_pois[NEARBY_MAX-1].dist_m+600u)break;
  }
  for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++){
   if(r>0&&dy>-r&&dy<r&&dx>-r&&dx<r)continue;
   if(map_tile_in_pack(blvl,cx+dx,cy+dy))nearby_scan_tile(get_tile((u8)blvl,cx+dx,cy+dy),want,olat,olon);
  }
 }
}
static void nearby_scan(int cat){
 if(nearby_route_available()){
  nearby_scan_ex(cat,NEARBY_SCOPE_ROUTE);
  if(nearby_count==0&&nearby_status==0)nearby_scan_ex(cat,NEARBY_SCOPE_NEARBY);
 }else{
  nearby_scan_ex(cat,NEARBY_SCOPE_NEARBY);
 }
}
static void append_nearby_distance(char*b,unsigned cap,u32 m){
 if(!display_imperial()){
  if(m<1000u){
   u32 r=udiv32(m+5u,10u)*10u;if(m>0u&&r<10u)r=10u;
   append_int(b,cap,(int)r);appendstr(b,cap," m");return;
  }
  append_metric_distance(b,cap,m,0);return;
 }
 if(m<161u){
  u32 yd=udiv32(m*1094u+500u,1000u);yd=udiv32(yd+5u,10u)*10u;if(m>0u&&yd<10u)yd=10u;
  append_int(b,cap,(int)yd);appendstr(b,cap," yd");return;
 }
 append_miles(b,cap,m);
}
/* One time estimate per POI for this corridor and itinerary only. */
static struct {
 u32 scan,revision,avoid,base,outward,extra[NEARBY_MAX];
 int active,index,phase,leg_index;
 s32 lat,lon;
 u8 done[NEARBY_MAX],valid[NEARBY_MAX];
 struct TripLeg leg;
} nearby_cost;
static int nearby_cost_current(void){
 return nearby_cost.scan==nearby_scan_id&&nearby_cost.revision==traffic_route_revision&&
  nearby_cost.active==trip.active_idx&&nearby_cost.avoid==pref_avoid_mask()&&
  iabs32(nearby_cost.lat-car_lat())<110&&iabs32(nearby_cost.lon-car_lon())<160;
}
static void append_nearby_route_label(char*b,unsigned cap,const struct NearbyPoi*p){
 append_nearby_distance(b,cap,p->dist_m);
 if(nearby_scope!=NEARBY_SCOPE_ROUTE||!gps.fix||!nearby_cost_current())return;
 for(int i=0;i<nearby_count;i++)if(nearby_cost.valid[i]&&nearby_pois[i].lat==p->lat&&nearby_pois[i].lon==p->lon){
  u32 ds=nearby_cost.extra[i];
  appendstr(b,cap," +");
  if(ds<600u)appendstr(b,cap,"<1");
  else append_int(b,cap,(int)udiv32(ds+300u,600u));
  appendstr(b,cap," min");return;
 }
}

#endif
