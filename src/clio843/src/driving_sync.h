/* Optional CS1 section 0x12. Existing scanners skip unknown sections.
 * Times remain uncorrected GPS epochs. The phone applies its date offset
 * once, when displaying a period or receipt. */
static u8 dp_mean(struct DpMean m){
 return m.n?(u8)((m.sum+m.n/2u)/m.n):0;
}
static u8 dp_pct(u32 n,u32 total){
 return total?(u8)(((unsigned long long)n*100u+total/2u)/total):0;
}
static void dp_put_stats(u8*out,int*p,int cap,const struct DpStats*s){
 qr_put_u8(out,p,cap,s->up);qr_put_u8(out,p,cap,s->down);
 qr_put_u8(out,p,cap,dp_mean(s->force.up));qr_put_u8(out,p,cap,dp_mean(s->force.down));
 qr_put_u8(out,p,cap,dp_pct(s->steady,s->intervals));
 qr_put_u8(out,p,cap,dp_pct(s->queue,s->intervals));
 qr_put_u32(out,p,cap,s->sharp);qr_put_u32(out,p,cap,s->unusual);
 qr_put_u32(out,p,cap,s->stops);qr_put_u32(out,p,cap,s->bursts);qr_put_u32(out,p,cap,s->recoveries);
 qr_put_u8(out,p,cap,s->corner);
 for(int i=0;i<DP_RUNS;i++)qr_put_u16(out,p,cap,s->best[i]);
}
enum {DP_CORE=155,DP_DETAIL=59};
static int dp_encode(u8*out,int cap,u32 serial){
 if(!ni_history_enabled()||!dp.drives||dp.serial!=mob.serial||cap<DP_CORE)return 0;
 const struct DpTrip*t=&dp.recent[serial%MOB_JOURNEYS];
 int last=serial&&t->serial==serial&&cap>=DP_CORE+DP_DETAIL;
 int p=0;
 qr_put_u8(out,&p,cap,1);qr_put_u8(out,&p,cap,last);
 qr_put_u32(out,&p,cap,dp.drives);qr_put_u32(out,&p,cap,dp.metres);
 dp_put_stats(out,&p,cap,&dp.total);
 for(int i=0;i<DP_BINS;i++)qr_put_u8(out,&p,cap,dp_pct(dp.total.bins[i],dp.total.intervals));
 for(int i=0;i<DP_GROUPS;i++){
  struct DpPair g=dp.groups[i];
  if(pref.weather_off&&i>=9)g=(struct DpPair){0};
  u32 count=g.up.n+g.down.n;
  qr_put_u8(out,&p,cap,count>255?255:count);
  qr_put_u8(out,&p,cap,g.up.n>=5?dp_mean(g.up):0);
  qr_put_u8(out,&p,cap,g.down.n>=5?dp_mean(g.down):0);
 }
 /* Four 7-day and four 30-day windows ending on the latest dated drive.
  * Missing periods are explicitly empty. Never infer dates from scan time. */
 u32 anchor=MOB_UNKNOWN;
 for(unsigned k=0;k<MOB_JOURNEYS&&k<mob.serial;k++){
  const struct DpTrip*d=&dp.recent[(mob.serial-k)%MOB_JOURNEYS];
  if(d->serial==mob.serial-k&&d->depart!=MOB_UNKNOWN){anchor=d->depart;break;}
 }
 qr_put_u32(out,&p,cap,anchor);
 for(int i=0;i<8;i++){
  u32 span=i<4?7:30,start=(i%4)*span,n=0,steady=0,intervals=0,sharp=0,metres=0;
  for(int k=0;k<MOB_JOURNEYS;k++){
   const struct DpTrip*d=dp.recent+k;
   if(!d->serial||anchor==MOB_UNKNOWN||d->depart>anchor)continue;
   u32 days=anchor/86400u-d->depart/86400u;
   if(days<start||days>=start+span)continue;
   n++;steady+=d->stats.steady;intervals+=d->stats.intervals;
   sharp+=d->stats.sharp;metres=sat_add32(metres,d->metres);
  }
  qr_put_u16(out,&p,cap,n);qr_put_u8(out,&p,cap,dp_pct(steady,intervals));
  qr_put_u16(out,&p,cap,sharp>65535?65535:sharp);
  u32 km=metres/100u;
  qr_put_u16(out,&p,cap,km>65535?65535:km);
 }
 if(last){
  qr_put_u32(out,&p,cap,t->serial);qr_put_u32(out,&p,cap,t->depart);
  qr_put_u32(out,&p,cap,t->metres);qr_put_u32(out,&p,cap,t->duration);
  dp_put_stats(out,&p,cap,&t->stats);
 }
 return p==DP_CORE+(last?DP_DETAIL:0)?p:0;
}
