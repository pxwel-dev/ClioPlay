/* P4.2 point-prediction contract. Neutral weather effect until validated
 * issued-forecast residuals exist. No legacy penalty, no route preference. */
#ifndef CLIO_PREDICTIVE_ETA_H
#define CLIO_PREDICTIVE_ETA_H
#include "a6_estimator.h"
#define PE_INF UINT32_MAX
struct PeResult {uint32_t nominal,expected,learned,context,unknown;};
static inline uint32_t pe_add(uint32_t a,uint32_t b){return a>=PE_INF-b?PE_INF:a+b;}
/* Use full directed arc to choose A6 context, not arbitrary geometry chunks.
 * A partial traversal gets its proportional share of the learned full cost.
 * Missing/invalid base or penalty-laden chunks retain nominal cost. */
static inline int pe_segment(struct PeResult*r,const struct A6Model*m,const uint8_t*g,uint32_t cls,uint32_t full,uint32_t part){
 if(part==PE_INF)return 0;
 if(!part)return 1;
 struct A6Moment v;uint32_t pred=part;
 r->nominal=pe_add(r->nominal,part);
 if(m&&m->kind==A6_TOTAL&&part<=full&&a6_predict(m,g,cls,full,&v,&pred)&&m->nodes[0].count){
  pred=(uint32_t)a6_round((uint64_t)pred*part,full);r->learned=pe_add(r->learned,part);if(v.count)r->context=pe_add(r->context,part);
 }else{pred=part;r->unknown=pe_add(r->unknown,part);}
 r->expected=pe_add(r->expected,pred);return r->nominal!=PE_INF&&r->expected!=PE_INF;
}
/* Reconcile exact route cost, refusing a partially inconsistent geometry.
 * E.g. avoid penalties or route repairs may not agree with base segments. */
static inline int pe_finish(const struct PeResult*r,uint32_t nominal){return nominal!=PE_INF&&r->nominal==nominal&&r->expected!=PE_INF&&r->learned<=nominal&&r->context<=r->learned&&r->unknown==nominal-r->learned;}
static inline int pe_supported_route(const struct PeResult*r,uint32_t nominal){return nominal&&r->expected&&pe_finish(r,nominal)&&(uint64_t)r->context*5u>=(uint64_t)nominal*4u;}
#endif
