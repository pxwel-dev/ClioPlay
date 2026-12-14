/* Selected G2C timing acquisition for A6/J2/A7. Native bounded candidate
 * list, not a claim of desktop matcher parity. Published road/class staging
 * retains direct evidence. No inferred turn timing or synthetic fixes. */
#ifndef CLIO_G2C_ACQUISITION_H
#define CLIO_G2C_ACQUISITION_H
struct G2cTracker {
 struct TgFix last,anchor;
 u32 graph,session,first_ms,first_u,epoch,key,unknown_ms,moving_ms,slow_ms,stopped_ms,stop_ms;
 int region;
 unsigned valid,armed,done,stable,pending,stop_valid,recovered_entry;
};
struct G2cObservation {u32 arc,key,epoch,ds,covered,total,moving_ms,slow_ms,stopped_ms,unknown_ms;};
static struct G2cTracker g2c;
static void g2c_reset(void){memzero(&g2c,sizeof(g2c));}
/* Each call receives at most 8 native heading-compatible candidates. Low
 * speed accepts only an already tracked arc. No retention on a new arc. */
static int g2c_pick(const struct TgFix*c,int n,u32 ms,int*unique){
 int best=-1,active=-1;u32 bd=0xffffffffu,second=0xffffffffu;
 *unique=0;
 for(int i=0;i<n;i++){
  if(c[i].total<35u||c[i].total>100000u||c[i].along>c[i].total||c[i].d2>625u)continue;
  if(c[i].speed<32u&&(!g2c.valid||c[i].arc!=g2c.last.arc))continue;
  if(g2c.valid&&c[i].arc==g2c.last.arc)active=i;
  if(c[i].d2<bd){second=bd;bd=c[i].d2;best=i;}else if(c[i].d2<second)second=c[i].d2;
 }
 if(best<0)return -1;
 *unique=c[best].speed>=32u&&(second==0xffffffffu||second>bd+16u);
 if(second!=0xffffffffu&&second<=bd+16u&&(!g2c.valid||c[best].arc!=g2c.last.arc)){
  if(active>=0&&ms>g2c.last.ms&&ms-g2c.last.ms<=3000u&&c[active].d2<=bd+16u&&c[active].along+20u>=g2c.last.along){
   ld_inc(LD_g2c_retained);return active;
  }
  return -1;
 }
 return best;
}
static void g2c_context(u32 graph,int region,u32 session,u32 ms){
 if(g2c.valid&&(graph!=g2c.graph||region!=g2c.region||session!=g2c.session||ms<=g2c.last.ms||ms-g2c.last.ms>TG_MAX_MS))g2c_reset();
 g2c.graph=graph;g2c.region=region;g2c.session=session;
}
static int g2c_eligible(u32 ms){return g2c.valid&&g2c.stable>=2u&&g2c.anchor.ms==g2c.last.ms&&ms>g2c.last.ms&&ms-g2c.last.ms<=TG_MAX_MS;}
static void g2c_missing(u32 ms){
 if(g2c_eligible(ms)){g2c.pending=1;ld_inc(LD_g2c_pending);}else g2c_reset();
}
/* G8e may qualify a late first fix, never add missing time. A confirmed
 * transition with adjacent observations on both sides can arm the already
 * measured suffix of the destination arc. The existing >=75% observed
 * coverage, exit and duration gates remain mandatory. */
static int g2c_confirm_late_entry(u32 arc,u32 along,u32 total,u32 ms,u32 epoch){
 if(!g2c.valid||g2c.armed||g2c.done||g2c.pending||g2c.stable!=1||!g2c.key||epoch==MOB_UNKNOWN||g2c.epoch!=epoch||g2c.last.arc!=arc||g2c.last.total!=total||g2c.last.ms!=ms||g2c.first_ms!=ms||g2c.first_u!=along||g2c.last.along!=along||g2c.last.speed<32u||g2c.unknown_ms||g2c.moving_ms||g2c.slow_ms||g2c.stopped_ms)return 0;
 u32 margin=traversal_margin(total);
 if(along<=margin||along>total/4u)return 0;
 g2c.armed=g2c.recovered_entry=1;ld_inc(LD_g8_entry_armed);return 1;
}
/* key is required only at an entry. Durations refer to observed coverage,
 * not scaled full-arc time. Unknown intervals never get a speed category. */
static int g2c_observe(const struct TgFix*f,int unique,u32 key,struct G2cObservation*out){
 u32 dt=g2c.valid?f->ms-g2c.last.ms:0u;
 int had_gap=g2c.pending||dt>3000u;
 int bridge=had_gap&&g2c_eligible(f->ms)&&unique&&tg_same_arc(&g2c.anchor,f);
 /* The newly qualified suffix must remain entirely observed and uniquely
  * matched; a second gap or ambiguous fix cannot extend that evidence. */
 if(g2c.recovered_entry&&(had_gap||!unique||f->along<g2c.last.along))g2c.armed=0;
 if(bridge)ld_inc(LD_g2c_bridge);
 if(!g2c.valid||g2c.last.arc!=f->arc||g2c.last.total!=f->total||!dt||(!bridge&&had_gap)||f->along+20u<g2c.last.along){
  u32 graph=g2c.graph,session=g2c.session;int region=g2c.region;
  g2c_reset();g2c.graph=graph;g2c.session=session;g2c.region=region;
  g2c.valid=1;g2c.key=key;g2c.epoch=f->epoch;g2c.first_ms=f->ms;g2c.first_u=f->along;
  g2c.armed=traversal_entry_eligible(f,key);
 }else if(g2c.armed&&!g2c.done){
  if(bridge)g2c.unknown_ms=sat_add32(g2c.unknown_ms,dt);
  else {u32 speed=(g2c.last.speed+f->speed)/2u;
   u32 *duration=speed<10u?&g2c.stopped_ms:speed<32u?&g2c.slow_ms:&g2c.moving_ms;
   *duration=sat_add32(*duration,dt);
  }
 }
 if(f->speed<10u){if(!g2c.stop_valid){g2c.stop_valid=1;g2c.stop_ms=f->ms;}else if(f->ms-g2c.stop_ms>600000u)g2c.armed=0;}
 else g2c.stop_valid=0;
 if(unique&&f->d2<=TG_MAX_D2&&f->speed>=32u&&f->speed<2000u&&f->epoch!=MOB_UNKNOWN){
  g2c.stable=(g2c.stable&&g2c.anchor.arc==f->arc&&dt&&dt<=3000u&&!bridge&&f->along>=g2c.anchor.along)?2u:1u;
  g2c.anchor=*f;
 }else g2c.stable=0;
 g2c.last=*f;g2c.pending=0;
 if(!g2c.armed||g2c.done||f->along<=g2c.first_u)return 0;
 u32 margin=traversal_margin(f->total);
 if(f->along+margin<f->total)return 0;
 u32 covered=f->along-g2c.first_u,elapsed_ms=f->ms-g2c.first_ms,elapsed=elapsed_ms/100u;
 if(!traversal_complete(covered,f->total,elapsed))return 0;
 u32 ds=traversal_scaled_ds(elapsed,f->total,covered);
 if(ds<10u||ds>36000u)return 0;
 if(g2c.unknown_ms>elapsed_ms/3u){ld_inc(LD_g2c_excess_unknown);return 0;}
 g2c.done=1;
 if(g2c.recovered_entry)ld_inc(LD_g8_entry_accepted);
 ld_inc(LD_g2c_accepted);if(g2c.unknown_ms)ld_inc(LD_g2c_accepted_gap);
 *out=(struct G2cObservation){f->arc,g2c.key,g2c.epoch,ds,covered,f->total,g2c.moving_ms,g2c.slow_ms,g2c.stopped_ms,g2c.unknown_ms};
 return 1;
}
#endif
