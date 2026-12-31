/* P4.1 bounded A6 context kernel, research/shadow only. No live learner writes.
 * Journey-balanced moments: Q20 ratio, Q16 event mass and deciseconds.
 * One immutable caller-supplied semantic identity per model. No time-of-day or inferred delays.
 */
#ifndef CLIO_A6_ESTIMATOR_H
#define CLIO_A6_ESTIMATOR_H
#include <stdint.h>
#define A6_NODES 33u
#define A6_RATIO_ONE 1048576u
#define A6_EVENT_ONE 65536u
#define A6_RATIO_MAX (1800u*A6_RATIO_ONE)
#define A6_OBS_RATIO_CAP 4u
#define A6_DELAY_MAX (36000u*A6_EVENT_ONE)
#define A6_BYTES (44u+16u*A6_NODES+4u)
/* Semantic identity, NOT map identity: own CPR2 v5 builder, 8 road classes,
 * decisecond nominal costs, A6 total estimator and r1 weather residuals.
 * Bump when those semantics change. The runtime accepts CPR2 v5 only;
 * external same-version builders must preserve these semantics. */
static const uint8_t a6_compat[32]="CPR2-v5/A6-total/ds/8cls/r1";
enum A6Kind { A6_TOTAL=0, A6_LOW=1, A6_STOP=2 };
struct A6Moment { uint32_t ratio,event,delay,count; };
struct A6Stage { uint64_t ratio,event,delay,weight; uint32_t count; };
struct A6Model { uint8_t graph[32]; uint32_t kind; struct A6Moment nodes[A6_NODES]; };
struct A6Journey { uint8_t graph[32]; uint32_t kind,active; struct A6Stage nodes[A6_NODES]; };
struct A6Observation { uint32_t cls,base,actual,covered,total,moving,slow,stop,unknown; };
static inline uint64_t a6_round(uint64_t n,uint64_t d){return (n+d/2)/d;}
static inline uint32_t a6_min(uint32_t a,uint32_t b){return a<b?a:b;}
static inline int a6_graph_valid(const uint8_t*g){unsigned v=0;for(unsigned i=0;i<32;i++)v|=g[i];return v!=0;}
static inline int a6_graph_equal(const uint8_t*a,const uint8_t*b){unsigned v=0;for(unsigned i=0;i<32;i++)v|=a[i]^b[i];return !v;}
static inline int a6_init(struct A6Model*m,const uint8_t*g,uint32_t kind){
 if(kind>A6_STOP||!a6_graph_valid(g))return 0;
 for(unsigned i=0;i<32;i++)m->graph[i]=g[i];
 m->kind=kind;
 for(unsigned i=0;i<A6_NODES;i++)m->nodes[i]=(struct A6Moment){0,0,0,0};
 return 1;
}
static inline void a6_abort(struct A6Journey*j){j->active=0;for(unsigned i=0;i<A6_NODES;i++)j->nodes[i]=(struct A6Stage){0,0,0,0,0};}
static inline void a6_begin(const struct A6Model*m,struct A6Journey*j){a6_abort(j);for(unsigned i=0;i<32;i++)j->graph[i]=m->graph[i];j->kind=m->kind;j->active=1;}
static inline int a6_session_valid(const struct A6Model*m,const struct A6Journey*j,const uint8_t*g){return j->active&&j->kind==m->kind&&a6_graph_equal(j->graph,m->graph)&&a6_graph_equal(m->graph,g);}
static inline void a6_keys(uint32_t cls,uint32_t base,unsigned*k){k[0]=0;k[1]=1+cls;k[2]=9+3*cls+(base<50?0:base<150?1:2);}
static inline int a6_stage(const struct A6Model*m,struct A6Journey*j,const uint8_t*g,const struct A6Observation*o){
 if(!a6_session_valid(m,j,g)||o->cls>=8||o->base<20||o->base>36000||o->actual<10||o->actual>36000)return 0;
 uint64_t r=0,wt=1;uint32_t e=0,d=0;
 if(m->kind==A6_TOTAL){
  /* Duration-weighted within-journey aggregation (sum(actual)/sum(base))
   * with 4x single-arc Winsorization so one short stopped segment cannot
   * hijack a class or journey ratio. */
  uint32_t cap=o->base*A6_OBS_RATIO_CAP,actual=o->actual>cap?cap:o->actual;
  r=(uint64_t)actual*A6_RATIO_ONE;wt=o->base;
 }else {
  uint64_t duration=(uint64_t)o->moving+o->slow+o->stop;
  if(o->unknown||!duration||!o->covered||o->covered>o->total)return 0;
  uint64_t low=(uint64_t)o->stop+(m->kind==A6_LOW?o->slow:0u);
  /* Bound intermediate products even for malformed uint32 durations. Accepted
   * observations are <=3600 s; reject implausible wider input, not saturate. */
  if(duration>3600000u)return 0;
  r=a6_round((uint64_t)o->actual*(duration-low)*A6_RATIO_ONE,duration*o->base);
  d=(uint32_t)a6_round((uint64_t)o->actual*low*A6_EVENT_ONE,duration);
  e=low?A6_EVENT_ONE:0;
 }
 unsigned k[3];a6_keys(o->cls,o->base,k);
 for(unsigned i=0;i<3;i++){struct A6Stage*s=&j->nodes[k[i]];if(s->count<200){s->ratio+=r;s->event+=e;s->delay+=d;s->weight+=wt;s->count++;}}
 return 1;
}
static inline uint32_t a6_merge(uint32_t old,uint64_t sum,uint64_t denom,uint32_t n){return (uint32_t)a6_round((uint64_t)old*n+a6_round(sum,denom),n+1);}
/* Call only after an eligible completed journey; abort on any invalidation. */
static inline int a6_commit(struct A6Model*m,struct A6Journey*j,const uint8_t*g){
 if(!a6_session_valid(m,j,g)){a6_abort(j);return 0;}
 for(unsigned i=0;i<A6_NODES;i++){
  struct A6Stage*s=&j->nodes[i];struct A6Moment*n=&m->nodes[i];
  if(!s->count)continue;
  uint32_t w=a6_min(n->count,32);
  uint64_t denom=m->kind==A6_TOTAL?s->weight:(uint64_t)s->count;
  n->ratio=a6_merge(n->ratio,s->ratio,denom,w);n->event=a6_merge(n->event,s->event,s->count,w);n->delay=a6_merge(n->delay,s->delay,s->count,w);
  if(n->count<UINT32_MAX)n->count++;
 }
 a6_abort(j);return 1;
}
static inline uint32_t a6_shrink(uint32_t parent,uint32_t local,uint32_t n,uint32_t prior){return (uint32_t)a6_round((uint64_t)parent*prior+(uint64_t)local*n,prior+n);}
/* Prediction takes only static context, never target motion or duration.
 * Return 0 for unsupported input; neutral prior on a valid unseen context.
 * Components expose unconditional delay rather than dividing by tiny event mass. */
static inline int a6_predict(const struct A6Model*m,const uint8_t*g,uint32_t cls,uint32_t base,struct A6Moment*out,uint32_t*ds){
 if(!a6_graph_equal(m->graph,g)||cls>=8||base<20||base>36000)return 0;
 unsigned k[3];a6_keys(cls,base,k);struct A6Moment v={A6_RATIO_ONE,0,0,0};
 for(unsigned i=0;i<3;i++){const struct A6Moment*n=&m->nodes[k[i]];
  uint32_t cap=(m->kind==A6_TOTAL&&i==0)?4u:32u;
  uint32_t w=a6_min(n->count,cap),p=(m->kind==A6_TOTAL&&i==1)?4u:(i==2?4u:8u);
  v.ratio=a6_shrink(v.ratio,n->ratio,w,p);v.event=a6_shrink(v.event,n->event,w,p);v.delay=a6_shrink(v.delay,n->delay,w,p);}
 v.count=m->nodes[k[2]].count;
 uint64_t t=(uint64_t)base*v.ratio+(uint64_t)v.delay*16u;
 uint64_t lo=(uint64_t)base*230u*(A6_RATIO_ONE/256u),hi=(uint64_t)base*2u*A6_RATIO_ONE;
 if(t<lo)t=lo;
 if(t>hi)t=hi;
 *out=v;*ds=(uint32_t)a6_round(t,A6_RATIO_ONE);return 1;
}
/* Canonical bounded serialization, not filesystem integration. Graph digest
 * provided by caller (must match the estimator input semantics before loading).
 * A6C1, version 1, kind, graph SHA-256, node count, 33x16, CRC32.
 */
static inline void a6_put(uint8_t*b,uint32_t v){for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(v>>(8*i));}
static inline uint32_t a6_get(const uint8_t*b){return (uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);}
static inline uint32_t a6_crc(const uint8_t*b,unsigned n){uint32_t c=~0u;for(unsigned i=0;i<n;i++){c^=b[i];for(unsigned k=0;k<8;k++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static inline int a6_valid_node(const struct A6Moment*n,uint32_t kind){
 if(n->ratio>A6_RATIO_MAX||n->event>A6_EVENT_ONE||n->delay>A6_DELAY_MAX)return 0;
 if(!n->count&&(n->ratio||n->event||n->delay))return 0;
 if(kind==A6_TOTAL&&(n->event||n->delay))return 0;
 return 1;
}
static inline int a6_encode(const struct A6Model*m,uint8_t*b,unsigned len){
 if(len!=A6_BYTES||m->kind>A6_STOP||!a6_graph_valid(m->graph))return 0;
 for(unsigned i=0;i<A6_NODES;i++)if(!a6_valid_node(&m->nodes[i],m->kind))return 0;
 a6_put(b,0x31433641u);a6_put(b+4,1u|(m->kind<<16));for(unsigned i=0;i<32;i++)b[8+i]=m->graph[i];a6_put(b+40,A6_NODES);
 for(unsigned i=0;i<A6_NODES;i++){const struct A6Moment*n=&m->nodes[i];uint8_t*p=b+44+i*16;a6_put(p,n->ratio);a6_put(p+4,n->event);a6_put(p+8,n->delay);a6_put(p+12,n->count);}
 a6_put(b+A6_BYTES-4,a6_crc(b,A6_BYTES-4));return 1;
}
static inline int a6_decode(struct A6Model*m,const uint8_t*g,uint32_t kind,const uint8_t*b,unsigned len){
 if(len!=A6_BYTES||kind>A6_STOP||!a6_graph_valid(g)||a6_get(b)!=0x31433641u||a6_get(b+4)!=(1u|(kind<<16))||!a6_graph_equal(g,b+8)||a6_get(b+40)!=A6_NODES||a6_get(b+A6_BYTES-4)!=a6_crc(b,A6_BYTES-4))return 0;
 /* Validate all fields before touching caller state. */
 for(unsigned i=0;i<A6_NODES;i++){const uint8_t*p=b+44+i*16;struct A6Moment n={a6_get(p),a6_get(p+4),a6_get(p+8),a6_get(p+12)};if(!a6_valid_node(&n,kind))return 0;}
 a6_init(m,g,kind);for(unsigned i=0;i<A6_NODES;i++){const uint8_t*p=b+44+i*16;m->nodes[i]=(struct A6Moment){a6_get(p),a6_get(p+4),a6_get(p+8),a6_get(p+12)};}
 return 1;
}
#endif
