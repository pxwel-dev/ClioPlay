/* CS1 optional TLV 0x0b v1. Aggregate, read-only intelligence snapshot.
 * Context examples use the exact kernel at 30/100/300 ds; not a class-wide
 * applied multiplier. Route numbers are the actual active selection at sync.
 * Never export raw traces, locations, forecast anchors or residual history. */
#ifndef CLIO_INTELLIGENCE_SYNC_H
#define CLIO_INTELLIGENCE_SYNC_H
#define IQ_BYTES 252
static int intelligence_sync_encode(u8*b,u32 now){
 if(!ni_history_enabled()||a6_purge_pending||a6_store_fault||!a6_runtime.ready)return 0;
 const struct A6Model*m=&a6_runtime.model;
 memzero(b,IQ_BYTES);b[0]=1;b[1]=1;a6_put(b+2,m->nodes[0].count);
 int wx=!pref.weather_off&&!a7_purge_pending&&!a7_store_fault;
 if(wx)b[1]|=2;
 struct RoutePrediction prediction=route_prediction(now);
 if(prediction.personal){
  b[1]|=4;a6_put(b+6,prediction.nominal_ds);a6_put(b+10,prediction.regional_ds);a6_put(b+14,prediction.contextual_ds);a6_put(b+18,prediction.context_support_ds);a6_put(b+22,prediction.j2_support_ds);a6_put(b+26,prediction.a7_support_ds);
 }
 struct WxrSummary w;
 if(wx&&forecast_route_outlook_at(now,&w)){
  b[1]|=8;a6_put(b+30,w.total_ds);a6_put(b+34,w.rain_support_ds);a6_put(b+38,w.outlook_ds);b[42]=(u8)w.outlook_kind;
 }
 static const u16 bases[3]={30,100,300};
 for(unsigned c=0;c<8;c++){
  u8*p=b+44+c*26;const struct A6Moment*v=&m->nodes[1+c];a6_put(p,v->ratio);a6_put(p+4,v->count);
  for(unsigned k=0;k<3;k++){
   struct A6Moment pred;u32 t;unsigned off=8+3*k;
   if(!a6_predict(m,a6_compat,c,bases[k],&pred,&t)||t>65535u)return 0;
   p[off]=(u8)a6_min(pred.count,32);p[off+1]=(u8)t;p[off+2]=(u8)(t>>8);
  }
  if(wx)for(unsigned k=0;k<3;k++){
   unsigned off=17+3*k;u32 q=pr_weather_supported(&pr_state,c,k)?pr_weather_factor(&pr_state,c,k):0;
   p[off]=(u8)a6_min(pr_state.weather[c][k].count,32);p[off+1]=(u8)q;p[off+2]=(u8)(q>>8);
  }
 }
 return IQ_BYTES;
}
#endif
