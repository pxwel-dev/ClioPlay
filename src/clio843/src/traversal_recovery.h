/* Shared traversal geometry/time policy and opt-in historical recovery
 * comparison. CPR units ~1.11 m, milliseconds, tenths of mph. */
#ifndef CLIO_TRAVERSAL_RECOVERY_H
#define CLIO_TRAVERSAL_RECOVERY_H
#define TG_MAX_MS 12000u
#define TG_MAX_D2 100u
struct TgFix {u32 arc,along,total,d2,ms,speed,epoch;};
/* Shared physical coverage convention. Keep direct and gap evidence
 * separate; this helper changes neither match selection nor staging. */
static u32 traversal_margin(u32 total){u32 m=total/8u;if(m>20u)m=20u;if(m<5u)m=5u;return m;}
static int traversal_entry_eligible(const struct TgFix*f,u32 key){return key&&f->epoch!=0xffffffffu&&f->along<=traversal_margin(f->total)&&f->speed>=32u;}
static u32 traversal_scaled_ds(u32 elapsed,u32 total,u32 covered){return elapsed*total/covered;}
static int traversal_complete(u32 covered,u32 total,u32 elapsed){return covered>=total*3u/4u&&elapsed>=10u&&elapsed<=36000u;}
static u32 tg_budget(const struct TgFix*a,const struct TgFix*b){
 if(b->ms<=a->ms||b->ms-a->ms>TG_MAX_MS||a->speed<32u||b->speed<32u||a->speed>=2000u||b->speed>=2000u||a->d2>TG_MAX_D2||b->d2>TG_MAX_D2||a->along>a->total||b->along>b->total||a->total>100000u||b->total>100000u||a->epoch==0xffffffffu||b->epoch==0xffffffffu||b->epoch<a->epoch)return 0;
 u32 speed=(a->speed>b->speed?a->speed:b->speed)*45u+12000u;
 if(speed>40000u)speed=40000u;
 return 12u+speed*(b->ms-a->ms)/1110000u;
}
static int tg_same_arc(const struct TgFix*a,const struct TgFix*b){
 u32 budget=tg_budget(a,b);
 if(!budget||a->arc!=b->arc||a->total!=b->total||b->along<=a->along)return 0;
 u32 progress=b->along-a->along;
 return progress<=budget&&a->total+progress>budget;
}
/* P1.3: endpoint motion gates; diagnostic only. Bounded <=48 iterations.
 * Units deliberately identical to desktop candidate (45 mm/s per mph10).
 * Centre product uses unsigned 32 bits; other products fit signed 32 bits. */
struct TgMotion {u32 centre,tolerance,lower,upper;};
static int tg_min_i(int a,int b){return a<b?a:b;}
static int tg_max_i(int a,int b){return a>b?a:b;}
static int tg_motion(const struct TgFix*a,const struct TgFix*b,struct TgMotion*out){
 u32 budget=tg_budget(a,b);if(!budget)return 0;
 int dt=(int)(b->ms-a->ms),v0=(int)a->speed*45,v1=(int)b->speed*45;
 if(v1-v0>3*dt+4000||v0-v1>5*dt+4000)return 0;
 out->centre=(u32)(v0+v1)*(u32)dt/2220000u;
 out->tolerance=12u+out->centre/4u+(u32)(dt*dt/4440000);
 int lo=0,hi=0;
 for(int t=0;t<dt;t+=250){
  int e=tg_min_i(dt,t+250),pad=5*(e-t+1)/2;
  int l0=tg_max_i(0,tg_max_i(v0-2000-5*t,v1-2000-3*(dt-t)));
  int l1=tg_max_i(0,tg_max_i(v0-2000-5*e,v1-2000-3*(dt-e)));
  int h0=tg_min_i(40000,tg_min_i(v0+2000+3*t,v1+2000+5*(dt-t)));
  int h1=tg_min_i(40000,tg_min_i(v0+2000+3*e,v1+2000+5*(dt-e)));
  lo+=tg_max_i(0,tg_min_i(l0,l1)-pad)*(e-t);
  hi+=(tg_max_i(h0,h1)+pad)*(e-t);
 }
 out->lower=(u32)tg_max_i(0,lo/1110000-12);
 out->upper=(u32)tg_min_i((int)budget,(hi+1109999)/1110000+12);
 return 1;
}
struct TgShadow {struct TgFix last;u32 graph;int region;unsigned stable,pending;};
static struct TgShadow tg_shadow;
static void tg_reset(void){memzero(&tg_shadow,sizeof(tg_shadow));}
static int tg_context(u32 graph,int region,u32 now){return tg_shadow.stable&&tg_shadow.graph==graph&&tg_shadow.region==region&&now>tg_shadow.last.ms&&now-tg_shadow.last.ms<=TG_MAX_MS;}
static void tg_missed(u32 graph,int region,u32 now){
 if(tg_shadow.stable>=2u&&tg_context(graph,region,now)){tg_shadow.pending=1;ld_inc(LD_gap_shadow_pending);}
 else tg_reset();
}
static void tg_observe(u32 graph,int region,const struct TgFix*f,int unique){
 if(!unique||f->d2>TG_MAX_D2||f->speed<32u||f->speed>=2000u||f->along>f->total||f->total>100000u||f->epoch==0xffffffffu){tg_reset();return;}
 int same_context=tg_context(graph,region,f->ms);
 int gap=same_context&&(tg_shadow.pending||f->ms-tg_shadow.last.ms>3000u);
 if(gap&&tg_shadow.stable>=2u){
  ld_inc(LD_gap_shadow_attempt);
  if(tg_same_arc(&tg_shadow.last,f)){
   ld_inc(LD_gap_shadow_same_arc);
   struct TgMotion m;u32 d=f->along-tg_shadow.last.along;
   if(tg_motion(&tg_shadow.last,f,&m)){
    u32 err=d>m.centre?d-m.centre:m.centre-d;
    if(err<=m.tolerance)ld_inc(LD_gap_motion_g3);
    if(d>=m.lower&&d<=m.upper)ld_inc(LD_gap_motion_g4);
   }
  }
  else if(tg_shadow.last.arc!=f->arc)ld_inc(LD_gap_shadow_turn);
  else ld_inc(LD_gap_shadow_rejected);
 }
 unsigned stable=(same_context&&!gap&&tg_shadow.last.arc==f->arc&&f->along>=tg_shadow.last.along&&f->epoch>=tg_shadow.last.epoch)?2u:1u;
 tg_shadow.last=*f;tg_shadow.graph=graph;tg_shadow.region=region;tg_shadow.stable=stable;tg_shadow.pending=0;
}
#endif
