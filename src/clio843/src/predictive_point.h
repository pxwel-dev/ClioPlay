/* Operational candidate policy: J2 already observes total A6 residuals,
 * including possible weather effects. Prefer supported J2 on that group;
 * otherwise A7 may replace A6. Never compound the corrections. */
#ifndef CLIO_PREDICTIVE_POINT_H
#define CLIO_PREDICTIVE_POINT_H
#include "predictive_eta.h"
#include "predictive_residual.h"
struct PePoint {uint32_t ds,j2_support,a7_support;};
static inline int pe_point_group(struct PeResult*r,const struct A6Model*m,const uint8_t*g,uint32_t cls,uint32_t full,uint32_t part,const struct PrFactors*j2,uint32_t*base,uint32_t*robust,int*has_j2,int*exact){
 uint32_t before=r->expected,context=r->context;
 if(!pe_segment(r,m,g,cls,full,part))return 0;
 *base=r->expected-before;*exact=r->context>context;
 *has_j2=*exact&&cls<8&&j2&&j2->n[cls];
 *robust=*has_j2?pr_scale(*base,j2->q[cls]):*base;
 return 1;
}
static inline int pe_point_add(struct PePoint*p,uint32_t part,uint32_t ds,int j2){
 p->ds=pe_add(p->ds,ds);if(j2)p->j2_support=pe_add(p->j2_support,part);
 return p->ds!=PE_INF&&p->j2_support!=PE_INF;
}
static inline int pe_point_weather(struct PePoint*p,uint32_t part,uint32_t base,uint32_t corrected,int has_j2){
 if(has_j2)return 1;
 if(p->ds<base||corrected==PE_INF)return 0;
 p->ds=pe_add(p->ds-base,corrected);p->a7_support=pe_add(p->a7_support,part);
 return p->ds!=PE_INF&&p->a7_support!=PE_INF;
}
static inline int pe_point_valid(const struct PePoint*p,const struct PeResult*r){
 return p->ds!=PE_INF&&p->j2_support<=r->context&&p->a7_support<=r->context-p->j2_support&&((p->j2_support||p->a7_support)||p->ds==r->expected);
}
#endif
