/* P2.1 portable arithmetic reference; not included in live learner. */
#ifndef CLIO_DRIVING_ESTIMATOR_H
#define CLIO_DRIVING_ESTIMATOR_H
#include <stdint.h>
#define DE_QUALITY 1u
#define DE_ROBUST 2u
#define DE_RECENCY 4u
struct DeState { uint32_t ratio, mass, count; };
struct DeStage { uint32_t weighted, mass, count; };
static inline uint32_t de_clamp(uint32_t x,uint32_t lo,uint32_t hi){return x<lo?lo:x>hi?hi:x;}
static inline void de_init(struct DeState *s){s->ratio=256;s->mass=s->count=0;}
static inline uint32_t de_quality(uint32_t covered,uint32_t total,uint32_t known,uint32_t unknown){
 if(!covered||covered>total||!known)return 0;
 uint32_t a=(uint32_t)((uint64_t)covered*256/total);
 uint32_t b=(uint32_t)((uint64_t)known*256/((uint64_t)known+unknown));
 uint32_t w=a*b/256;return b?(w?w:1):0;
}
static inline uint32_t de_factor(const struct DeState *s){
 return s->count<4?256:de_clamp((2048u*256+s->mass*s->ratio)/(2048u+s->mass),230,512);
}
static inline void de_stage(const struct DeState *s,struct DeStage *t,uint32_t flags,uint32_t base,uint32_t actual,uint32_t w){
 if(base<20||base>36000||actual<10||actual>36000||t->count>=200)return;
 if(!(flags&DE_QUALITY))w=256;
 if(!w||w>256)return;
 uint32_t r=de_clamp((actual*256+base/2)/base,180,512);
 if((flags&DE_ROBUST)&&s->count>=4&&s->mass>=1024)r=de_clamp(r,s->ratio-128,s->ratio+128);
 t->weighted+=w*r;t->mass+=w;t->count++;
}
static inline void de_commit(struct DeState *s,const struct DeStage *t,uint32_t flags){
 if(flags&DE_RECENCY)s->mass=s->mass*245/256;
 if(!t->count)return;
 uint32_t r=(t->weighted+t->mass/2)/t->mass,w=(t->mass+t->count/2)/t->count;
 s->ratio=de_clamp((s->ratio*s->mass+r*w)/(s->mass+w),218,512);
 s->mass=de_clamp(s->mass+w,0,8192);s->count=de_clamp(s->count+1,0,60000);
}
#endif
