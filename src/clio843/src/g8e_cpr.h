/* Callable experimental CPR2 adapter, no live acquisition hook. Strict raw
 * reads avoid trusting a partially populated legacy cache page. Geometry and
 * I/O have explicit bounds; target performance and real-map parity pending. */
#ifndef CLIO_G8E_CPR_H
#define CLIO_G8E_CPR_H
#include "g8e_recovery.h"
#define G8_CPR_READS 4096u
#define G8_CPR_CACHE 64u
struct G8CprVector {int32_t x,y;};
struct G8CprGeom {uint32_t id,length,cost,valid;int32_t endlat;struct G8CprVector first,last;};
struct G8CprContext {uint32_t generation,reads,exhausted;int fd;struct G8CprGeom geom[G8_CPR_CACHE];};
static int g8_cpr_read(struct G8CprContext*c,uint32_t off,uint32_t id,uint32_t size,void*out){
 if(c->reads>=G8_CPR_READS){c->exhausted=1;return 0;}
 uint64_t at=(uint64_t)off+(uint64_t)id*size;
 if(!routeok||route_data_generation!=c->generation||routefd!=c->fd||at+size>0x7fffffffu)return 0;
 c->reads++;return s_lseek(c->fd,(long)at,SEEK_SET_)==(long)at&&s_read(c->fd,out,size)==(long)size;
}
static int g8_cpr_node(struct G8CprContext*c,uint32_t id,struct CprNode*n){return id<rh.nodes&&g8_cpr_read(c,rh.node_off,id,sizeof(*n),n)&&n->lat>=-9000000&&n->lat<=9000000&&n->lon>=-18000000&&n->lon<=18000000;}
static int g8_cpr_base(struct G8CprContext*c,uint32_t id,struct CprBase*b){return id<rh.base_edges&&g8_cpr_read(c,rh.base_off,id,sizeof(*b),b);}
static int g8_cpr_point(struct G8CprContext*c,const struct CprBase*b,uint32_t i,struct CprPoint*p){
 if(i>=b->geom_count||b->geom_first>rh.geom_points||b->geom_count>rh.geom_points-b->geom_first)return 0;
 uint32_t raw=b->flags&CPR_ARC_GEOM_REVERSED?b->geom_count-1u-i:i;
 return g8_cpr_read(c,rh.geom_off,b->geom_first+raw,sizeof(*p),p)&&p->lat>=-9000000&&p->lat<=9000000&&p->lon>=-18000000&&p->lon<=18000000;
}
/* Cosine in Q30, evaluated at twice the latitude in e5. Fixed Taylor
 * recurrence through x^12, bounded to |x|<=pi/2. No floating point/libm. */
static uint32_t g8_cpr_cos(int32_t twice_lat){
 uint64_t a=twice_lat<0?(uint64_t)-(int64_t)twice_lat:(uint64_t)twice_lat;
 if(a>=18000000u)return 0;
 const uint64_t one=1ull<<30;uint64_t x=g8_rnd(a*3373259426ull,36000000u),xx=g8_rnd(x*x,one),term=one;int64_t total=(int64_t)one;
 for(unsigned k=1;k<=6;k++){term=g8_rnd(term*xx,one*(2u*k-1u)*(2u*k));if(k&1u)total-=(int64_t)term;else total+=(int64_t)term;}
 return total<0?0u:total>(int64_t)one?(uint32_t)one:(uint32_t)total;
}
static uint32_t g8_cpr_abs(int32_t v){return v<0?(uint32_t)-(int64_t)v:(uint32_t)v;}
static uint32_t g8_cpr_units(struct CprPoint a,struct CprPoint b){
 int32_t mid=a.lat+b.lat;mid=mid<0?(mid-1)/2:mid/2; /* floor to match replay */
 uint32_t cq=(g8_cpr_cos(mid*2)+16384u)>>15;int32_t dx=b.lon-a.lon;if(dx>18000000)dx-=36000000;if(dx<-18000000)dx+=36000000;
 uint32_t x=g8_cpr_abs((int32_t)((int64_t)dx*cq/32768)),y=g8_cpr_abs(b.lat-a.lat),hi=x>y?x:y,lo=x>y?y:x;return hi+((lo*3u)>>3);
}
/* Directed tangent, scaled to <=2^20 per component. The research reference
 * tangent does not wrap dateline longitude; abstain on such a segment. */
static int g8_cpr_vector(struct CprPoint a,struct CprPoint b,struct G8CprVector*v){
 int32_t dx=b.lon-a.lon,dy=b.lat-a.lat;if(g8_cpr_abs(dx)>18000000u)return 0;
 int64_t x=(int64_t)dx*g8_cpr_cos(a.lat+b.lat),y=(int64_t)dy*(1ll<<30);
 uint64_t ax=x<0?(uint64_t)-x:(uint64_t)x,ay=y<0?(uint64_t)-y:(uint64_t)y,largest=ax>ay?ax:ay;
 if(!largest)return 0;
 /* 36e6*Q30*2^20 would overflow: divide by a shared ceiling scale. */
 uint64_t scale=(largest+(1u<<20)-1u)/(1u<<20);
 v->x=(int32_t)g8_even(x,(int64_t)scale);v->y=(int32_t)g8_even(y,(int64_t)scale);return v->x||v->y;
}
static int g8_cpr_geometry(struct G8CprContext*c,uint32_t id,struct G8CprGeom**out){
 struct G8CprGeom*g=&c->geom[id%G8_CPR_CACHE];if(g->valid&&g->id==id){*out=g;return 1;}
 g->valid=0;struct CprBase b;struct CprPoint a,z;if(!g8_cpr_base(c,id,&b)||b.geom_count<2||!b.cost||!g8_cpr_point(c,&b,0,&a))return 0;
 uint64_t length=0;int first=0;struct G8CprVector start={0,0},end={0,0};
 for(uint32_t i=1;i<b.geom_count;i++){
  if(!g8_cpr_point(c,&b,i,&z))return 0;
  length+=g8_cpr_units(a,z);if(length>UINT32_MAX)return 0;
  if(a.lat!=z.lat||a.lon!=z.lon){if(!g8_cpr_vector(a,z,&end))return 0;if(!first){start=end;first=1;}}
  a=z;
 }
 if(!length||!first)return 0;
 *g=(struct G8CprGeom){id,(uint32_t)length,b.cost,1,a.lat,start,end};*out=g;return 1;
}
static int g8_cpr_sources(void*v,uint32_t arc,uint32_t*out,uint32_t*n){struct G8CprContext*c=v;struct CprBase b;if(!g8_cpr_base(c,arc,&b)||!b.src_count||b.src_count>*n||b.src_first>rh.src_refs||b.src_count>rh.src_refs-b.src_first)return 0;*n=b.src_count;for(uint32_t i=0;i<*n;i++)if(!g8_cpr_read(c,rh.src_off,b.src_first+i,4,&out[i])||out[i]>=rh.nodes)return 0;return 1;}
static int g8_cpr_latitude(void*v,uint32_t id,int32_t*out){struct CprNode n;if(!g8_cpr_node(v,id,&n))return 0;*out=n.lat;return 1;}
static int g8_cpr_count(void*v,uint32_t id,uint32_t*out){struct CprNode n;if(!g8_cpr_node(v,id,&n)||n.first_edge>rh.route_edges||n.edge_count>rh.route_edges-n.first_edge)return 0;*out=n.edge_count;return 1;}
static int g8_cpr_incoming(void*v,uint32_t id,uint32_t i,uint32_t*fr,uint32_t*base){struct G8CprContext*c=v;struct CprNode n;struct CprArc a;uint32_t edge;if(!g8_cpr_node(c,id,&n)||i>=n.edge_count||n.first_edge>rh.route_edges||n.edge_count>rh.route_edges-n.first_edge||!g8_cpr_read(c,rh.edge_off,n.first_edge+i,4,&edge)||edge>=rh.route_edges||!g8_cpr_read(c,rh.arc_off,edge,sizeof(a),&a)||a.to!=id||a.from>=rh.nodes||a.left>=rh.base_edges||(a.flags&CPR_ARC_SHORTCUT))return 0;*fr=a.from;*base=a.left;return 1;}
static int g8_cpr_length(void*v,uint32_t id,uint32_t*out){struct G8CprGeom*g;if(!g8_cpr_geometry(v,id,&g))return 0;*out=g->length;return 1;}
static int g8_cpr_end(void*v,uint32_t id,int32_t*out){struct G8CprGeom*g;if(!g8_cpr_geometry(v,id,&g))return 0;*out=g->endlat;return 1;}
static int g8_cpr_cost(void*v,uint32_t id,uint32_t*out){struct G8CprGeom*g;if(!g8_cpr_geometry(v,id,&g))return 0;*out=g->cost;return 1;}
static int g8_cpr_turn(void*v,uint32_t a,uint32_t b,uint32_t*out){
 struct G8CprGeom*g;if(!g8_cpr_geometry(v,a,&g))return 0;struct G8CprVector x=g->last; /* cache collision safe */
 if(!g8_cpr_geometry(v,b,&g))return 0;struct G8CprVector y=g->first;
 int64_t dot=(int64_t)x.x*y.x+(int64_t)x.y*y.y,cross=(int64_t)x.x*y.y-(int64_t)x.y*y.x;if(cross<0)cross=-cross;
 if(dot<0)*out=cross<=-dot?2u:1u;
 else *out=cross*1000000ll>=dot*700208ll?1u:0u;
 return 1;
}
static enum G8Status g8_cpr_recover(const struct G8Fix*a,const struct G8Fix*b,const struct G8Fix*prev,const struct G8Fix*next,struct G8CprContext*c,struct G8Workspace*w){
 memzero(c,sizeof(*c));
 if(!routeok||routefd<0||atlas_probe||route_status==R_CALC)return g8_fail(w,G8_INVALID);
 c->generation=route_data_generation;c->fd=routefd;
 struct G8Graph g={c,g8_cpr_sources,g8_cpr_latitude,g8_cpr_count,g8_cpr_incoming,g8_cpr_length,g8_cpr_end,g8_cpr_cost,g8_cpr_turn};
 enum G8Status status=g8_recover(&g,a,b,prev,next,w);
 if(c->exhausted)return g8_fail(w,G8_BUDGET);
 if(!routeok||c->generation!=route_data_generation||c->fd!=routefd)return g8_fail(w,G8_INVALID);
 return status;
}
#endif
