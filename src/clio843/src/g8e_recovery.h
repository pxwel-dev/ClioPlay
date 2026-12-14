/* P4.1 RPTR/G8e bounded native kernel. Not attached to the live matcher.
 * Caller supplies restriction-state graph, physical geometry-derived lengths,
 * endpoint latitude and turn categories; no road time observations emitted.
 * One workspace per call; all non-complete results have zero candidates.
 */
#ifndef CLIO_G8E_RECOVERY_H
#define CLIO_G8E_RECOVERY_H
#include <stdint.h>
#define G8_STATES 96u
#define G8_EDGES 256u
#define G8_DEPTH 4u
#define G8_PATHS 64u
#define G8_QUEUE (G8_STATES+G8_EDGES)
#define G8_ONE (1u<<24)
enum G8Status {G8_COMPLETE=0,G8_INFEASIBLE=1,G8_DISCONNECTED=2,G8_BUDGET=3,G8_INVALID=4,G8_NO_ASSIGNMENT=5};
struct G8Fix {uint32_t arc,along,total,d2,ms,speed,epoch;};
struct G8Motion {uint32_t centre,tolerance;};
struct G8Graph {
 void *ctx;
 /* Callback success is 1; invalid read is 0. Sources and incoming counts
  * must enforce legal base-state edges and validate graph IDs. */
 int (*sources)(void*,uint32_t,uint32_t*,uint32_t*); /* <=96 */
 int (*latitude)(void*,uint32_t,int32_t*);
 int (*incoming_count)(void*,uint32_t,uint32_t*);
 int (*incoming)(void*,uint32_t,uint32_t,uint32_t*,uint32_t*);
 int (*length)(void*,uint32_t,uint32_t*);
 int (*end_latitude)(void*,uint32_t,int32_t*);
 int (*cost)(void*,uint32_t,uint32_t*); /* deciseconds */
 int (*turn)(void*,uint32_t,uint32_t,uint32_t*); /* 0,1,2: <35,>=35,>=135 degrees */
};
struct G8Pending {uint32_t state,dist,priority,serial,rev[G8_DEPTH],depth;};
struct G8Path {uint32_t arc[G8_DEPTH+2],count,distance,weight;};
struct G8Workspace {struct G8Pending queue[G8_QUEUE];struct G8Path path[G8_PATHS];uint32_t count,queued,serial,states,edges,pruned;};
static inline uint32_t g8_budget(const struct G8Fix*a,const struct G8Fix*b){
 if(b->ms<=a->ms||b->ms-a->ms>12000u||a->speed<32u||b->speed<32u||a->speed>=2000u||b->speed>=2000u||a->d2>100u||b->d2>100u||a->along>a->total||b->along>b->total||a->total>100000u||b->total>100000u||a->epoch==UINT32_MAX||b->epoch==UINT32_MAX||b->epoch<a->epoch)return 0;
 uint32_t speed=(a->speed>b->speed?a->speed:b->speed)*45u+12000u;if(speed>40000u)speed=40000u;
 return 12u+speed*(b->ms-a->ms)/1110000u;
}
static inline int g8_adjacent(const struct G8Fix*a,const struct G8Fix*b){return a->arc==b->arc&&a->total==b->total&&a->along<=b->along&&b->ms>a->ms&&b->ms-a->ms<=3000u&&a->epoch!=UINT32_MAX&&b->epoch!=UINT32_MAX&&a->epoch<=b->epoch&&a->d2<=100u&&b->d2<=100u&&a->speed>=32u&&b->speed>=32u&&a->speed<2000u&&b->speed<2000u;}
/* Exact rational clipped slopes. Python rounds Hermite correction ties-to-even;
 * use rational ties-to-even, rather than floating representation artifacts. */
static inline int64_t g8_even(int64_t n,int64_t d){int neg=n<0;uint64_t x=neg?(uint64_t)(-n):(uint64_t)n,q=x/(uint64_t)d,r=x%(uint64_t)d;if(r*2u>(uint64_t)d||(r*2u==(uint64_t)d&&(q&1u)))q++;return neg?-(int64_t)q:(int64_t)q;}
static inline int32_t g8_slope(const struct G8Fix*a,const struct G8Fix*b){int32_t dt=(int32_t)(b->ms-a->ms),v=((int32_t)b->speed-(int32_t)a->speed)*45;return v<-5*dt?-5*dt:v>3*dt?3*dt:v;}
static inline int g8_motion(const struct G8Fix*a,const struct G8Fix*b,const struct G8Fix*prev,const struct G8Fix*next,struct G8Motion*m){
 if(!g8_budget(a,b))return 0;
 int32_t dt=(int32_t)(b->ms-a->ms),v0=(int32_t)a->speed*45,v1=(int32_t)b->speed*45;
 if(v1-v0>3*dt+4000||v0-v1>5*dt+4000)return 0;
 uint32_t c=(uint32_t)(v0+v1)*(uint32_t)dt/2220000u;m->tolerance=12u+c/4u+(uint32_t)(dt*dt/4440000);
 if(prev&&next&&g8_adjacent(prev,a)&&g8_adjacent(b,next)){
  int64_t d0=a->ms-prev->ms,d1=next->ms-b->ms;
  int64_t correction=g8_even(((int64_t)g8_slope(prev,a)*d1-(int64_t)g8_slope(b,next)*d0)*dt*dt,13320000ll*d0*d1);
  int64_t lo=-(int64_t)((c+1u)/2u),hi=c/2u;if(correction<lo)correction=lo;if(correction>hi)correction=hi;c=(uint32_t)((int64_t)c+correction);
 }
 m->centre=c;return 1;
}
static inline int g8_less(const struct G8Pending*a,const struct G8Pending*b){return a->priority<b->priority||(a->priority==b->priority&&a->serial<b->serial);}
static inline int g8_push(struct G8Workspace*w,struct G8Pending p){
 if(w->queued>=G8_QUEUE)return 0;
 p.serial=++w->serial;uint32_t i=w->queued++;
 while(i){uint32_t parent=(i-1u)/2u;if(!g8_less(&p,&w->queue[parent]))break;w->queue[i]=w->queue[parent];i=parent;}
 w->queue[i]=p;return 1;
}
static inline struct G8Pending g8_pop(struct G8Workspace*w){
 struct G8Pending out=w->queue[0],last=w->queue[--w->queued];uint32_t i=0;
 while(i*2u+1u<w->queued){uint32_t j=i*2u+1u;if(j+1u<w->queued&&g8_less(&w->queue[j+1u],&w->queue[j]))j++;if(!g8_less(&w->queue[j],&last))break;w->queue[i]=w->queue[j];i=j;}if(w->queued)w->queue[i]=last;return out;
}
static inline uint64_t g8_latdiff(int32_t a,int32_t b){int64_t d=(int64_t)a-b;return d<0?(uint64_t)-d:(uint64_t)d;}
static inline enum G8Status g8_fail(struct G8Workspace*w,enum G8Status s){w->count=0;w->queued=0;return s;}
static inline int g8_addpath(struct G8Workspace*w,const struct G8Pending*p,uint32_t a,uint32_t b,uint32_t fixed){
 struct G8Path candidate={{0},p->depth+2u,fixed+p->dist,0};candidate.arc[0]=a;candidate.arc[p->depth+1u]=b;
 for(uint32_t i=0;i<p->depth;i++)candidate.arc[i+1u]=p->rev[p->depth-1u-i];
 for(uint32_t i=0;i<w->count;i++){struct G8Path*q=&w->path[i];if(q->count!=candidate.count)continue;uint32_t j=0;while(j<q->count&&q->arc[j]==candidate.arc[j])j++;if(j==q->count){q->distance=candidate.distance;return 1;}}
 if(w->count>=G8_PATHS)return 0;
 w->path[w->count++]=candidate;return 1;
}
static inline enum G8Status g8_enumerate(const struct G8Graph*g,const struct G8Fix*a,const struct G8Fix*b,struct G8Workspace*w){
 w->count=w->queued=w->serial=w->states=w->edges=w->pruned=0;
 uint32_t budget=g8_budget(a,b);if(!budget||!a->total||!b->total||a->arc==b->arc)return G8_INFEASIBLE;
 uint32_t fixed=a->total-a->along+b->along;if(fixed>budget)return G8_INFEASIBLE;
 uint32_t sources[G8_STATES],n=G8_STATES;int32_t lat;
 if(!g->end_latitude(g->ctx,a->arc,&lat)||!g->sources(g->ctx,b->arc,sources,&n)||!n||n>G8_STATES)return G8_INVALID;
 for(uint32_t i=0;i<n;i++){int32_t node;if(!g->latitude(g->ctx,sources[i],&node))return g8_fail(w,G8_INVALID);uint64_t lb=g8_latdiff(node,lat);if(fixed+lb>budget){w->pruned++;continue;}struct G8Pending p={sources[i],0,(uint32_t)lb,0,{0},0};if(!g8_push(w,p))return g8_fail(w,G8_BUDGET);}
 int depth_exhausted=0;
 while(w->queued){
  if(w->states>=G8_STATES)return g8_fail(w,G8_BUDGET);
  struct G8Pending p=g8_pop(w);w->states++;uint32_t count;
  if(!g->incoming_count(g->ctx,p.state,&count)||count>G8_EDGES)return g8_fail(w,G8_INVALID);
  for(uint32_t i=0;i<count;i++){
   if(w->edges>=G8_EDGES)return g8_fail(w,G8_BUDGET);
   w->edges++;uint32_t fr,arc,len;int32_t node;
   if(!g->incoming(g->ctx,p.state,i,&fr,&arc))return g8_fail(w,G8_INVALID);
   if(arc==a->arc&&!g8_addpath(w,&p,a->arc,b->arc,fixed))return g8_fail(w,G8_BUDGET);
   if(!g->length(g->ctx,arc,&len)||!len)return g8_fail(w,G8_INVALID);
   if((uint64_t)fixed+p.dist+len>budget)continue;
   if(!g->latitude(g->ctx,fr,&node))return g8_fail(w,G8_INVALID);
   uint64_t lb=g8_latdiff(node,lat);if(fixed+p.dist+(uint64_t)len+lb>budget){w->pruned++;continue;}
   if(p.depth>=G8_DEPTH){depth_exhausted=1;continue;}
   struct G8Pending q=p;q.state=fr;q.dist+=len;q.priority=q.dist+(uint32_t)lb;q.rev[q.depth++]=arc;
   if(!g8_push(w,q))return g8_fail(w,G8_BUDGET);
  }
 }
 if(depth_exhausted)return g8_fail(w,G8_BUDGET);
 return w->count?G8_COMPLETE:G8_DISCONNECTED;
}
/* Nonnegative negative-log-score, Q16. Full endpoint and intermediate costs
 * are derived from static graph costs; no learned timing or turn prior. */
static inline uint64_t g8_rnd(uint64_t n,uint64_t d){return (n+d/2u)/d;}
static inline uint64_t g8_partial(uint32_t cost,uint32_t along,uint32_t total){uint64_t n=(uint64_t)cost*along;return (n/total)*65536u+g8_rnd((n%total)*65536u,total);}
static inline int g8_score(const struct G8Graph*g,const struct G8Path*p,const struct G8Fix*a,const struct G8Fix*b,const struct G8Motion*m,uint64_t*out){
 if(p->count<2||p->count>G8_DEPTH+2u||!m->tolerance)return 0;
 uint64_t cost=0;uint32_t turns=0;
 for(uint32_t i=0;i<p->count;i++){
  uint32_t c;if(!g->cost(g->ctx,p->arc[i],&c)||!c)return 0;
  if(!i)cost+=g8_partial(c,a->total-a->along,a->total);
  else if(i+1u==p->count)cost+=g8_partial(c,b->along,b->total);
  else cost+=(uint64_t)c*65536u;
  if(i){uint32_t t;if(!g->turn(g->ctx,p->arc[i-1u],p->arc[i],&t)||t>2)return 0;turns+=t;}
 }
 uint64_t d=p->distance>m->centre?p->distance-m->centre:m->centre-p->distance;
 *out=g8_rnd(d*d*65536u,2ull*m->tolerance*m->tolerance)+g8_rnd(cost,100u)+g8_rnd((uint64_t)turns*3u*65536u,10u);return 1;
}
/* exp(-x) in Q30: cubic Taylor at x/256 then 8 squarings. Cut tail
 * at 16 (true exp(-16) < 1.13e-7). No libm, no dynamic allocation. */
static inline uint32_t g8_exp(uint64_t x){
 if(x>=16u*65536u)return 0;
 const uint64_t one=1ull<<30;uint64_t y=x*64u,y2=g8_rnd(y*y,one),y3=g8_rnd(y2*y,one);
 uint64_t v=one-y+g8_rnd(y2,2)-g8_rnd(y3,6);
 for(unsigned i=0;i<8;i++)v=g8_rnd(v*v,one);
 return (uint32_t)v;
}
static inline enum G8Status g8_assign(const struct G8Graph*g,const struct G8Fix*a,const struct G8Fix*b,const struct G8Fix*prev,const struct G8Fix*next,struct G8Workspace*w){
 struct G8Motion m;if(!w->count||w->count>G8_PATHS||!g8_motion(a,b,prev,next,&m))return g8_fail(w,G8_NO_ASSIGNMENT);
 uint64_t score[G8_PATHS],best=UINT64_MAX,sum=0,remainders[G8_PATHS];uint32_t mass[G8_PATHS];
 for(uint32_t i=0;i<w->count;i++){if(!g8_score(g,&w->path[i],a,b,&m,&score[i]))return g8_fail(w,G8_INVALID);if(score[i]<best)best=score[i];}
 for(uint32_t i=0;i<w->count;i++){mass[i]=g8_exp(score[i]-best);sum+=mass[i];}
 if(!sum)return g8_fail(w,G8_NO_ASSIGNMENT);
 uint32_t allocated=0;for(uint32_t i=0;i<w->count;i++){uint64_t n=(uint64_t)mass[i]*G8_ONE;w->path[i].weight=(uint32_t)(n/sum);remainders[i]=n%sum;allocated+=w->path[i].weight;}
 /* Deterministic largest remainder: exact Q24 simplex, tie by enumeration order. */
 while(allocated<G8_ONE){uint32_t k=0;for(uint32_t i=1;i<w->count;i++)if(remainders[i]>remainders[k])k=i;w->path[k].weight++;remainders[k]=0;allocated++;}
 return G8_COMPLETE;
}
static inline enum G8Status g8_recover(const struct G8Graph*g,const struct G8Fix*a,const struct G8Fix*b,const struct G8Fix*prev,const struct G8Fix*next,struct G8Workspace*w){enum G8Status s=g8_enumerate(g,a,b,w);return s==G8_COMPLETE?g8_assign(g,a,b,prev,next,w):s;}
/* Marginal visit mass (not count of visits); repeated arcs counted once. */
static inline uint32_t g8_occupancy(const struct G8Workspace*w,uint32_t arc){uint32_t mass=0;for(uint32_t i=0;i<w->count;i++)for(uint32_t j=0;j<w->path[i].count;j++)if(w->path[i].arc[j]==arc){mass+=w->path[i].weight;break;}return mass;}
#endif
