/* N03 development comparators. Ratios Q12, bounded memory, no heap. All
 * residuals use pre-update A6 predictions; no inferred motion/delay labels.
 * Current-journey state is RAM-only; weather moments are durable in A7 slots. */
#ifndef CLIO_PREDICTIVE_RESIDUAL_H
#define CLIO_PREDICTIVE_RESIDUAL_H
#include "a6_estimator.h"
#define PR_ONE 4096u
#define PR_MIN 2048u
#define PR_MAX 8192u
#define PR_WINDOW 32u
#define PR_AGE_MS 300000u
#define PR_WEATHER_BINS 3u
#define PR_NO_WEATHER 3u
#define PR_INF UINT32_MAX
struct PrRecent {uint32_t at,ratio,weight,cls;};
struct PrMoment {uint32_t ratio,count;};
struct PrStage {uint64_t actual,pred;uint32_t count;};
struct PrState {
 struct PrRecent recent[PR_WINDOW];uint32_t recent_head,recent_n;
 struct PrStage weather_stage[8][4];
 struct PrMoment weather[8][4]; /* bins 0..2 plus matched pooled context */
};
struct PrFactors {uint32_t q[8],n[8];};
static inline uint32_t pr_clip(uint64_t q){return q<PR_MIN?PR_MIN:q>PR_MAX?PR_MAX:(uint32_t)q;}
static inline uint32_t pr_ratio(uint64_t actual,uint64_t pred){return pred?pr_clip(a6_round(actual*PR_ONE,pred)):PR_ONE;}
static inline uint32_t pr_scale(uint32_t t,uint32_t q){uint64_t v=a6_round((uint64_t)t*q,PR_ONE);return v>=PR_INF?PR_INF:(uint32_t)v;}
static inline void pr_abort(struct PrState*s){s->recent_head=s->recent_n=0;for(unsigned c=0;c<8;c++)for(unsigned b=0;b<4;b++)s->weather_stage[c][b]=(struct PrStage){0};}
static inline void pr_weather_clear(struct PrState*s){for(unsigned c=0;c<8;c++)for(unsigned b=0;b<4;b++){s->weather_stage[c][b]=(struct PrStage){0};s->weather[c][b]=(struct PrMoment){0};}}
/* Conservative forecast categories, not observations of road surface.
 * Both rain and visibility must be fresh, supported and not contradictory. */
static inline unsigned pr_weather_bin(int32_t rain,int32_t vis){if(rain<0||vis<0)return PR_NO_WEATHER;return rain>=400||vis<1000?2u:rain>0||vis<5000?1u:0u;}
static inline void pr_stage(struct PrStage*s,uint32_t actual,uint32_t pred){if(s->count>=200)return;s->actual+=actual;s->pred+=pred;s->count++;}
/* Do not transfer stationary/localised delay or recovered GPS time into
 * live pace. Weather can include stationary delay but not unknown time.
 * At most 200 observations per weather context per journey. */
static inline void pr_observe(struct PrState*s,uint32_t now,uint32_t cls,uint32_t actual,uint32_t pred,uint32_t moving,uint32_t slow,uint32_t stop,uint32_t unknown,unsigned weather){
 if(cls>=8||actual<10||actual>36000||pred<10||pred>72000||unknown)return;
 uint64_t duration=(uint64_t)moving+slow+stop;
 if(!duration||duration>3600000u)return;
 if(weather<PR_WEATHER_BINS){pr_stage(&s->weather_stage[cls][weather],actual,pred);pr_stage(&s->weather_stage[cls][3],actual,pred);}
 if((uint64_t)stop*4>duration)return;
 s->recent[s->recent_head]=(struct PrRecent){now,pr_ratio(actual,pred),a6_min(pred,1200),cls};s->recent_head=(s->recent_head+1u)%PR_WINDOW;if(s->recent_n<PR_WINDOW)s->recent_n++;
}
/* Exact same-class only; no global live factor across unrelated roads.
 * Linear five-minute decay, cap each observation at 120s predicted time;
 * 120s neutral prior, at least 3 observations and 30s effective exposure.
 * This is a heuristic estimator, not independent sample evidence. */
static inline void pr_factors(const struct PrState*s,uint32_t now,struct PrFactors*out){
 uint64_t sum[8]={0};uint32_t mass[8]={0};*out=(struct PrFactors){0};
 for(unsigned i=0;i<s->recent_n;i++){const struct PrRecent*r=&s->recent[i];uint32_t age=now-r->at;if(age>=PR_AGE_MS||r->cls>=8)continue;uint32_t w=(uint32_t)((uint64_t)r->weight*(PR_AGE_MS-age)/PR_AGE_MS);if(!w)continue;mass[r->cls]+=w;sum[r->cls]+=(uint64_t)w*r->ratio;out->n[r->cls]++;}
 for(unsigned c=0;c<8;c++){out->q[c]=PR_ONE;if(out->n[c]<3||mass[c]<300){out->n[c]=0;continue;}uint32_t q=(uint32_t)a6_round(sum[c]+(uint64_t)1200*PR_ONE,mass[c]+1200u);out->q[c]=q<3072u?3072u:q>6144u?6144u:q;}
}
static inline void pr_moment_commit(struct PrMoment*m,const struct PrStage*s){if(!s->count||!s->pred)return;uint32_t w=a6_min(m->count,32);m->ratio=(uint32_t)a6_round((uint64_t)w*m->ratio+pr_ratio(s->actual,s->pred),w+1);if(m->count<UINT32_MAX)m->count++;}
/* Build candidate moments without altering committed state. */
static inline int pr_weather_candidate(const struct PrState*s,struct PrMoment w[8][4]){
 int changed=0;for(unsigned c=0;c<8;c++)for(unsigned b=0;b<4;b++){w[c][b]=s->weather[c][b];if(s->weather_stage[c][b].count){pr_moment_commit(&w[c][b],&s->weather_stage[c][b]);changed=1;}}return changed;
}
static inline void pr_commit(struct PrState*s){for(unsigned c=0;c<8;c++)for(unsigned b=0;b<4;b++)pr_moment_commit(&s->weather[c][b],&s->weather_stage[c][b]);pr_abort(s);}
/* Centred residual contrast in ratio space; compare only matched forecast
 * evidence from this road class. At least 3 journeys in target bin and a
 * different bin, shrunk toward neutral (8-journey prior), capped +/-25%.
 * Observational association, not a causal or calibrated weather effect. */
static inline int pr_weather_supported(const struct PrState*s,unsigned cls,unsigned bin){
 if(cls>=8||bin>=PR_WEATHER_BINS||s->weather[cls][bin].count<3||!s->weather[cls][3].ratio)return 0;
 for(unsigned b=0;b<3;b++)if(b!=bin&&s->weather[cls][b].count>=3)return 1;
 return 0;
}
static inline int pr_weather_class(const struct PrState*s,unsigned cls){for(unsigned b=0;b<3;b++)if(pr_weather_supported(s,cls,b))return 1;
 return 0;}
static inline uint32_t pr_weather_factor(const struct PrState*s,unsigned cls,unsigned bin){
 if(!pr_weather_supported(s,cls,bin))return PR_ONE;
 const struct PrMoment*m=s->weather[cls],*local=&m[bin],*pool=&m[3];
 uint32_t n=a6_min(local->count,32);int64_t d=(int64_t)local->ratio-pool->ratio;
 /* Additive contrast of actual/A6 ratios (not ratio of ratios); shrink. */
 int64_t corr=d*n/(n+8);if(corr>1024)corr=1024;if(corr< -1024)corr=-1024;return (uint32_t)(PR_ONE+corr);
}
#endif
