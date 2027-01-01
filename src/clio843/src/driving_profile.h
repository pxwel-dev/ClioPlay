/* GPS intervals, not rendered frames. A completed MOB1 journey is the unit
 * of learning. No sample stream, coordinates or wall-clock scan times here. */
#ifdef HOST_TEST
#define DP_ROOT CLIO_HOST_ROOT
#else
#define DP_ROOT "./clio843/"
#endif
#define DP_FILE DP_ROOT "drive65.dat"
#define DP_TMP DP_ROOT "drive65.tmp"
enum {DP_ROADS=1024,DP_STAGE=512,DP_GROUPS=11,DP_RUNS=8,DP_BINS=9};
struct DpMean {u32 sum,n;};
struct DpPair {struct DpMean up,down;};
struct DpStats {
 u32 intervals,steady,queue,stops,sharp,unusual,bursts,recoveries;
 u32 bins[DP_BINS];
 struct DpPair force;
 u16 best[DP_RUNS];
 u8 up,down,corner;
};
struct DpTrip {u32 serial,depart,metres,duration;struct DpStats stats;};
/* Four ways per set. Stop and braking incidence decays on clean passes.
 * Residuals are relative to the previous A6 model, never free-flow time. */
struct DpRoad {
 u32 key,serial;
 u16 passes,pressure,peak,queued;
 s32 residual;
 u16 trained,tested,base_error,trial_error,misses;
};
struct DpStage {
 u32 key;
 u16 peak,brakes,starts,stops,queue,seconds,changes;
 u32 predicted,actual;
};
static struct DpStore {
 u32 magic,serial,drives,metres,identity,eligible;
 struct DpStats total;
 struct DpPair groups[DP_GROUPS];
 struct DpTrip recent[MOB_JOURNEYS];
 struct DpRoad roads[DP_ROADS];
} dp;
static struct {
 struct DpStats stats;
 struct DpPair groups[DP_GROUPS];
 struct DpStage road[DP_STAGE];
 u32 prev_ms,elapsed,run[DP_RUNS],last_cycle,cycles,flow,slow_ms;
 int speed,have,braking,moving,stopped,brake_event,start_event,stop_event,queued,force,course,prior_turn,prior_g;
} dp_live;
static void dp_reset(void){memzero(&dp_live,sizeof(dp_live));}
static void dp_clear(void){
 qr_privacy_invalidate();dp_reset();memzero(&dp,sizeof(dp));s_unlink(DP_FILE);s_unlink(DP_TMP);
}
static u32 dp_identity(void){
 if(!mob.n)return 0;
 const struct MobJourney*j=&mob.journey[(mob.head+MOB_JOURNEYS-1)%MOB_JOURNEYS];
 return mob_hash(2166136261u,j,sizeof(*j));
}
static void dp_load(void){
 memzero(&dp,sizeof(dp));dp_reset();
 if(!ni_history_enabled()||!mob.n)return;
 long fd=s_open(DP_FILE,O_RDONLY_,0);if(fd<0)return;
 u32 check=0;u8 extra;
 int ok=mob_read_all(fd,&dp,sizeof(dp))&&mob_read_all(fd,&check,4)&&s_read(fd,&extra,1)==0;
 s_close(fd);
 if(!ok||dp.magic!=0x31504443u||dp.serial!=mob.serial||dp.identity!=dp_identity()||
    check!=mob_hash(2166136261u,&dp,sizeof(dp)))memzero(&dp,sizeof(dp));
 if(pref.weather_off)memzero(dp.groups+9,2*sizeof(struct DpPair));
}
static int dp_save(void){
 u32 check=mob_hash(2166136261u,&dp,sizeof(dp));
 long fd=s_open(DP_TMP,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);
 if(fd<0)return 0;
 int ok=mob_write_all(fd,&dp,sizeof(dp))&&mob_write_all(fd,&check,4)&&state_fsync(fd)==0;
 if(s_close(fd))ok=0;
 if(!ok||s_rename(DP_TMP,DP_FILE)<0){s_unlink(DP_TMP);return 0;}
 return 1;
}
static int dp_forget_weather(void){
 memzero(dp.groups+9,2*sizeof(struct DpPair));
 memzero(dp_live.groups+9,2*sizeof(struct DpPair));
 if(!dp.serial||dp_save())return 1;
 /* A failed rewrite must not leave weather groups available on reboot. */
 return s_unlink(DP_FILE)==0;
}
static void dp_add_mean(struct DpMean*m,u32 sum,u32 n){
 if(!n)return;
 if(m->n>=10000000u){m->sum/=2;m->n/=2;}
 m->sum=sat_add32(m->sum,sum);m->n=sat_add32(m->n,n);
}
static void dp_pair(struct DpPair*p,int g){
 if(g>=3)dp_add_mean(&p->up,g,1);
 if(g<=-3)dp_add_mean(&p->down,-g,1);
}
static void dp_merge_pair(struct DpPair*a,const struct DpPair*b){
 dp_add_mean(&a->up,b->up.sum,b->up.n);dp_add_mean(&a->down,b->down.sum,b->down.n);
}
static void dp_merge(struct DpStats*a,const struct DpStats*b){
#define DP_ADD(k) a->k=sat_add32(a->k,b->k)
 DP_ADD(intervals);DP_ADD(steady);DP_ADD(queue);DP_ADD(stops);DP_ADD(sharp);
 DP_ADD(unusual);DP_ADD(bursts);DP_ADD(recoveries);
#undef DP_ADD
 for(int i=0;i<DP_BINS;i++)a->bins[i]=sat_add32(a->bins[i],b->bins[i]);
 dp_merge_pair(&a->force,&b->force);
 if(b->corner>a->corner)a->corner=b->corner;
 if(b->up>a->up)a->up=b->up;if(b->down>a->down)a->down=b->down;
 for(int i=0;i<DP_RUNS;i++)if(b->best[i]&&(!a->best[i]||b->best[i]<a->best[i]))a->best[i]=b->best[i];
}
/* Start from the last stationary fix or interpolate a rolling threshold.
 * Require continuous fixes, allow small gear-change dips,
 * never interpolate a missing second. Store estimated tenths, not records
 * for a live countdown. Speed units are tenths of mph in both sets. */
static void dp_runs(int a,int b,u32 dt){
 static const u16 lo[]={0,0,300,500,0,0,311,497};
 static const u16 hi[]={300,600,500,700,311,621,497,684};
 u32 end=dp_live.elapsed+dt;
 for(int i=0;i<DP_RUNS;i++){
  u32 *start=&dp_live.run[i];
  if(*start&&(end-*start>45000u||b+15<a||b<lo[i]))*start=0;
  if(b<=a)continue;
  if(!lo[i]&&a<=5&&b>5)*start=dp_live.elapsed;
  if(lo[i]&&a<=lo[i]&&b>lo[i])*start=dp_live.elapsed+dt*(lo[i]-a)/(b-a);
  if(*start&&a<hi[i]&&b>=hi[i]){
   u32 ms=dp_live.elapsed+dt*(hi[i]-a)/(b-a)-*start;
   u16 ds=(u16)((ms+50)/100),*best=&dp_live.stats.best[i];
   if(ms>=900u&&ms<=45000u&&(!*best||ds<*best))*best=ds;
   *start=0;
  }
 }
 dp_live.elapsed=end;
}
/* Sustained turn only. Two successive heading changes must agree on
 * direction, have plausible speed and magnitude and both clear noise.
 * v * omega / g in hundredths, with speed in tenths of mph and dt in ms. */
static void dp_corner(int speed,u32 dt){
 int turn=(mob_rmc_heading-dp_live.course+540)%360-180;
 int mean=(dp_live.speed+speed)/2;
 int g=(mean*iabs32(turn)*796+(int)dt*50)/((int)dt*100);
 if(!dynamics.course_ok||dp_live.course<0||speed<150||dp_live.speed<150||
    iabs32(turn)<3||iabs32(turn)>60||g<5||g>125){dp_live.prior_turn=0;return;}
 if(turn*dp_live.prior_turn>0&&iabs32(g-dp_live.prior_g)<=25){
  int sustained=(g+dp_live.prior_g)/2;
  if(sustained>dp_live.stats.corner)dp_live.stats.corner=sustained;
 }
 dp_live.prior_turn=turn;dp_live.prior_g=g;
}
static int dp_weather(u32 now);
static void dp_interval(u32 now,int speed,int g,u32 dt){
 struct DpStats*s=&dp_live.stats;
 int prev=dp_live.speed;
 dp_live.force=g;dp_live.brake_event=dp_live.start_event=dp_live.stop_event=0;
 dp_runs(prev,speed,dt);dp_corner(speed,dt);
 if(speed>=50)dp_live.moving=1;
 if(speed<10){
  dp_live.slow_ms+=dt;
  if(dp_live.moving&&dp_live.slow_ms>=1800){
   dp_live.stopped=1;dp_live.moving=0;dp_live.stop_event=1;s->stops++;
  }
 }else dp_live.slow_ms=0;
 if(speed>=50&&dp_live.stopped){
  dp_live.stopped=0;dp_live.start_event=1;
  if(!dp_live.cycles||now-dp_live.last_cycle>60000u)dp_live.cycles=0;
  dp_live.last_cycle=now;
  if(++dp_live.cycles>=2&&!dp_live.queued){dp_live.queued=1;s->bursts++;}
 }
 if(speed>=200&&iabs32(g)<6)dp_live.flow+=dt;else dp_live.flow=0;
 if(dp_live.queued&&dp_live.flow>=10000u){
  dp_live.queued=0;dp_live.cycles=0;s->recoveries++;
 }
 if(dp_live.queued&&now-dp_live.last_cycle>90000u)dp_live.queued=dp_live.cycles=0;
 if(g>-12)dp_live.braking=0;
 if(g<=-41&&prev>=200&&!dp_live.braking){dp_live.braking=dp_live.brake_event=1;s->sharp++;}
 if(prev<10&&speed<10)return;
 int a=iabs32(g),bucket=a<3?0:a<10?1:a<20?2:a<41?3:4;
 s->bins[4+(g<0?-bucket:bucket)]++;s->intervals++;
 if(dp_live.queued)s->queue++;
 else if(!bucket&&speed>=50)s->steady++;
 if(g>s->up)s->up=g;if(-g>s->down)s->down=-g;
 dp_pair(&s->force,g);
 dp_pair(&dp_live.groups[5+(prev<200?0:prev<400?1:prev<600?2:3)],g);
 if(bucket&&!pref.weather_off){
  int wet=dp_weather(now);
  if(wet>=0)dp_pair(&dp_live.groups[9+wet],g);
 }
}
static void dp_break(void){
 dp_live.course=-1;dp_live.prior_turn=0;
 dp_live.have=dp_live.moving=dp_live.stopped=dp_live.braking=0;
 dp_live.queued=dp_live.cycles=dp_live.flow=dp_live.slow_ms=0;
 dp_live.force=dp_live.brake_event=dp_live.start_event=dp_live.stop_event=0;
 memzero(dp_live.run,sizeof(dp_live.run));
}
static void dp_sample(int continuous){
 if(!ni_history_enabled()||!mob_recording)return;
 u32 now=mob_rmc_ms;
 if(!continuous||!dynamics.seeded||dynamics.received!=now||!dynamics.valid)dp_break();
 if(!dynamics.seeded||dynamics.received!=now)return;
 if(dp_live.have&&dp_live.prev_ms==dynamics.previous_ms)
  dp_interval(now,mob_rmc_speed,dynamics.value,dynamics.interval_ms);
 else{dp_break();dp_live.elapsed=1;}
 dp_live.course=dynamics.course_ok?mob_rmc_heading:-1;
 dp_live.have=1;dp_live.speed=mob_rmc_speed;dp_live.prev_ms=now;
}
static struct DpRoad*dp_find(u32 key,int create){
 if(!key||(!create&&!ni_history_enabled()))return 0;
 struct DpRoad*row=dp.roads+((key*2654435761u)>>24)*4,*old=row;
 for(int i=0;i<4;i++){
  struct DpRoad*r=row+i;
  if(r->key==key&&mob.serial-r->serial<=128u)return r;
  if(!r->key||(old->key&&mob.serial-r->serial>mob.serial-old->serial))old=r;
 }
 if(!create)return 0;
 *old=(struct DpRoad){.key=key};return old;
}
static struct DpStage*dp_stage(u32 key){
 if(!key)return 0;
 unsigned h=(key*2654435761u)>>23;
 for(int i=0;i<8;i++){
  struct DpStage*s=&dp_live.road[(h+i)%DP_STAGE];
  if(!s->key||s->key==key){s->key=key;return s;}
 }
 return 0;
}
static void dp_match(u32 key,unsigned cls,int circle){
 if(!dp_live.have||dp_live.prev_ms!=mob_rmc_ms||!key||!ni_history_enabled())return;
 if(circle||(cls>0&&cls<8))dp_pair(&dp_live.groups[circle?0:cls==1?1:cls<=3?2:cls<=5?3:4],dp_live.force);
 struct DpStage*s=dp_stage(key);if(!s||s->seconds>=3600)return;
 s->seconds++;s->stops+=dp_live.stop_event;s->starts+=dp_live.start_event;
 s->queue+=dp_live.queued;
 if(iabs32(dp_live.force)>=10)s->changes++;
 int fall=-dp_live.force;
 if(fall>s->peak)s->peak=fall;
 if(dp_live.brake_event){
  s->brakes++;
  struct DpRoad*r=dp_find(key,0);
  if(r&&r->passes>=5&&fall>=r->peak+15)dp_live.stats.unusual++;
 }
}
/* Score only delays still unexplained by the learned contextual baseline.
 * Issue a trial BEFORE seeing the next traversal. A non-improving record
 * immediately loses its influence. No negative correction or stacked J2/A7. */
static u32 dp_extra(const struct DpRoad*r,u32 base,int trial){
 if(!r||r->trained<4||r->pressure<15||r->residual<=0||!base)return 0;
 if(!trial&&(r->tested<6||r->trial_error*10u>=r->base_error*9u))return 0;
 u32 add=(u32)r->residual/2u,cap=base/8u;
 if(cap>150u)cap=150u;
 return add<cap?add:cap;
}
static void dp_validate(struct DpRoad*r,u32 pred,u32 actual){
 if(!pred||pred>36000||!actual||actual>36000)return;
 u32 add=dp_extra(r,pred,1);
 if(add){
  unsigned n=r->tested<7?r->tested:7;
  if(iabs32((int)actual-(int)(pred+add))>=iabs32((int)actual-(int)pred)){
   if(++r->misses>=3){r->tested=r->base_error=r->trial_error=r->misses=0;n=0;}
  }else r->misses=0;
  r->base_error=(r->base_error*n+iabs32((int)actual-(int)pred))/(n+1);
  r->trial_error=(r->trial_error*n+iabs32((int)actual-(int)(pred+add)))/(n+1);
  r->tested=n+1;
 }else r->tested=r->base_error=r->trial_error=r->misses=0;
 int diff=(int)actual-(int)pred,cap=(int)pred/3;
 if(diff>cap)diff=cap;if(diff< -cap)diff=-cap;
 int n=r->trained<7?r->trained:7;
 r->residual=(r->residual*n+diff)/(n+1);r->trained=n+1;
}
static void dp_commit(void){
 if(!ni_history_enabled()||!mob.serial||dp.serial==mob.serial){dp_reset();return;}
 if(dp_live.stats.intervals>=10){
  for(int i=0;i<DP_STAGE;i++){
   struct DpStage*s=dp_live.road+i;if(!s->key||!s->seconds)continue;
   struct DpRoad*r=dp_find(s->key,1);
   dp_validate(r,s->predicted,s->actual);
   unsigned n=r->passes<15?r->passes:15;
   unsigned pressure=40u*s->stops+20u*s->starts+60u*s->brakes+30u*s->queue/s->seconds+20u*s->changes/s->seconds;
   if(pressure>100)pressure=100;
   r->pressure=(r->pressure*n+pressure)/(n+1);
   r->peak=(r->peak*n+s->peak)/(n+1);
   r->queued=(r->queued*n+100u*(s->queue!=0))/(n+1);
   r->passes=n+1;r->serial=mob.serial;
  }
  struct DpTrip*t=&dp.recent[mob.serial%MOB_JOURNEYS];
  *t=(struct DpTrip){mob.serial,mob_live.depart,mob_live.distance,mob_live.duration,dp_live.stats};
  dp_merge(&dp.total,&t->stats);dp.drives++;dp.metres=sat_add32(dp.metres,t->metres);
  for(int i=0;i<DP_GROUPS;i++)dp_merge_pair(dp.groups+i,dp_live.groups+i);
 }
 dp.magic=0x31504443u;dp.serial=mob.serial;dp.identity=dp_identity();
 dp.eligible=0;
 for(int i=0;i<DP_ROADS;i++)if(dp.roads[i].key&&mob.serial-dp.roads[i].serial<=128u&&dp_extra(dp.roads+i,36000,0))dp.eligible++;
 (void)dp_save();dp_reset();
}
