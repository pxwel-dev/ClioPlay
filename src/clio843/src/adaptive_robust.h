/* N04 research challenger: robust recent pace with persistence gate.
 * Reuse J1 observations, not a second acquisition or persistence path.
 * No runtime activation until independent held-out validation. */
#ifndef CLIO_ADAPTIVE_ROBUST_H
#define CLIO_ADAPTIVE_ROBUST_H
#include "predictive_residual.h"
static inline void pr_robust_factors(const struct PrState*s,uint32_t now,struct PrFactors*out){
 *out=(struct PrFactors){0};
 for(unsigned c=0;c<8;c++){
  out->q[c]=PR_ONE;
  uint32_t q[PR_WINDOW],w[PR_WINDOW],mass=0;unsigned n=0,last_n=0;int direction=0,consistent=1;
  /* Reverse insertion order, including full wrapped ring. Last three
   * eligible same-class observations must agree outside a 5% deadband. */
  for(unsigned i=0;i<s->recent_n&&i<PR_WINDOW;i++){
   const struct PrRecent*r=&s->recent[(s->recent_head+PR_WINDOW-1-i)%PR_WINDOW];
   uint32_t age=now-r->at;if(r->cls!=c||age>=PR_AGE_MS)continue;
   uint32_t weight=(uint32_t)((uint64_t)r->weight*(PR_AGE_MS-age)/PR_AGE_MS);if(!weight)continue;
   if(last_n<3){int d=r->ratio>=4301u?1:r->ratio<=3891u?-1:0;if(!last_n)direction=d;else if(d!=direction)consistent=0;last_n++;}
   unsigned j=n;while(j&&q[j-1]>r->ratio){q[j]=q[j-1];w[j]=w[j-1];j--;}
   q[j]=r->ratio;w[j]=weight;mass+=weight;n++;
  }
  if(last_n<3||!consistent||!direction||mass<300u)continue;
  uint32_t cum=0,median=PR_ONE;
  for(unsigned i=0;i<n;i++){cum+=w[i];if(2u*cum>=mass){median=q[i];break;}}
  if((direction>0&&median<4301u)||(direction<0&&median>3891u))continue;
  uint32_t v=(uint32_t)a6_round((uint64_t)mass*median+(uint64_t)1200*PR_ONE,mass+1200u);
  out->q[c]=v<3072u?3072u:v>6144u?6144u:v;out->n[c]=n;
 }
}
#endif
