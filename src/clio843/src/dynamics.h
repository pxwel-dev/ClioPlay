/* Short-lived, longitudinal GPS estimates. Only actual speed observations
 * enter this window. Time on the receiver measures acceleration, local
 * monotonic time expires the display when the GPS stream stalls. */
enum { DYN_BINS=31, DYN_RUNS=8, DYN_DAY_MS=86400000, DYN_STALE_MS=1800 };
static struct {
 int seeded,speed,valid,value,low,high,course_ok;
 u32 stamp,received,previous_ms,interval_ms;
 struct {int value,valid;} bin[DYN_BINS],departing;
 int scroll;
 u32 run_elapsed,run_start[DYN_RUNS];
 u16 best_run[DYN_RUNS];
 int corner_peak,prev_course,prev_turn,prev_cg;
} dynamics;

static void dynamics_reset(void){memzero(&dynamics,sizeof(dynamics));dynamics.prev_course=-1;}
static void dynamics_gap(void){
 dynamics.seeded=dynamics.valid=dynamics.scroll=dynamics.departing.valid=0;
 dynamics.prev_turn=0;dynamics.prev_course=-1;
 memzero(dynamics.run_start,sizeof(dynamics.run_start));
 memzero(dynamics.bin,sizeof(dynamics.bin));
}
static void dynamics_update_runs(int a,int b,u32 dt){
 static const u16 lo[DYN_RUNS]={0,0,300,500,0,0,311,497};
 static const u16 hi[DYN_RUNS]={300,600,500,700,311,621,497,684};
 if(!dynamics.run_elapsed)dynamics.run_elapsed=1;
 u32 end=dynamics.run_elapsed+dt;
 for(int i=0;i<DYN_RUNS;i++){
  u32 *start=&dynamics.run_start[i];
  if(*start&&(end-*start>45000u||b+15<a||b<lo[i]))*start=0;
  if(b<=a)continue;
  if(!lo[i]&&a<=5&&b>5)*start=dynamics.run_elapsed;
  if(lo[i]&&a<=lo[i]&&b>lo[i])*start=dynamics.run_elapsed+dt*(lo[i]-a)/(b-a);
  if(*start&&a<hi[i]&&b>=hi[i]){
   u32 ms=dynamics.run_elapsed+dt*(hi[i]-a)/(b-a)-*start;
   u16 ds=(u16)((ms+50)/100),*best=&dynamics.best_run[i];
   if(ms>=900u&&ms<=45000u&&(!*best||ds<*best))*best=ds;
   *start=0;
  }
 }
 dynamics.run_elapsed=end;
}
static void dynamics_update_corner(int prev_spd,int spd,u32 dt){
 if(!dynamics.course_ok||dynamics.prev_course<0||spd<150||prev_spd<150){
  dynamics.prev_turn=0;
  dynamics.prev_course=dynamics.course_ok?gps.course:-1;
  return;
 }
 int turn=(gps.course-dynamics.prev_course+540)%360-180;
 int mean=(prev_spd+spd)/2;
 int g=(mean*(turn<0?-turn:turn)*796+(int)dt*50)/((int)dt*100);
 if((turn<0?-turn:turn)<3||(turn<0?-turn:turn)>60||g<5||g>125){
  dynamics.prev_turn=0;dynamics.prev_course=gps.course;return;
 }
 if(turn*dynamics.prev_turn>0&&(g-dynamics.prev_cg<=25&&dynamics.prev_cg-g<=25)){
  int sustained=(g+dynamics.prev_cg)/2;
  if(sustained>dynamics.corner_peak)dynamics.corner_peak=sustained;
 }
 dynamics.prev_turn=turn;dynamics.prev_cg=g;dynamics.prev_course=gps.course;
}
static int dynamics_fresh(u32 now){
 return dynamics.valid&&(s32)(now-dynamics.received)<DYN_STALE_MS;
}
static void dynamics_sample(u32 now,u32 stamp,int speed){
 if(speed<0||speed>=2000||stamp>=DYN_DAY_MS){dynamics_gap();return;}
 if(dynamics.seeded){
  u32 dt=stamp>=dynamics.stamp?stamp-dynamics.stamp:stamp+DYN_DAY_MS-dynamics.stamp;
  if(now-dynamics.received>DYN_STALE_MS||dt>1400u)dynamics_gap();
  else if(dt<900u)return; /* duplicate or subsecond fix; keep the baseline */
  else{
   /* tenths mph / ms -> hundredths of standard gravity. Round symmetrically. */
   int delta=speed-dynamics.speed;
   int mag=delta<0?-delta:delta;
   int g=(mag*45586+(int)dt*50)/((int)dt*100);
   if(g>125){dynamics_gap();return;} /* reject both sides of a GPS speed spike */
   if(g<2)g=0;
   dynamics_update_runs(dynamics.speed,speed,dt);
   dynamics_update_corner(dynamics.speed,speed,dt);
   dynamics.previous_ms=dynamics.received;dynamics.interval_ms=dt;
   dynamics.value=delta<0?-g:g;
   dynamics.valid=1;
   if(dynamics.value<dynamics.low)dynamics.low=dynamics.value;
   if(dynamics.value>dynamics.high)dynamics.high=dynamics.value;
   /* Bin by receiver second, including across midnight. Leave skipped
    * columns empty rather than stretching the time axis or inventing data. */
   int shift=(int)((dynamics.stamp%1000u+dt)/1000u);
   /* Keep one outgoing point only for a continuous one-bin handoff.
    * A replacement within the same second or a skipped bin must not slide. */
   dynamics.scroll=shift==1&&dynamics.bin[DYN_BINS-1].valid;
   dynamics.departing=dynamics.bin[0];
   if(!dynamics.scroll)dynamics.departing.valid=0;
   if(shift){
    for(int i=shift;i<DYN_BINS;i++)dynamics.bin[i-shift]=dynamics.bin[i];
    for(int i=DYN_BINS-shift;i<DYN_BINS;i++)dynamics.bin[i].valid=0;
   }
   dynamics.bin[DYN_BINS-1].valid=1;
   dynamics.bin[DYN_BINS-1].value=dynamics.value;
  }
 }else{
  dynamics.prev_course=dynamics.course_ok?gps.course:-1;
 }
 dynamics.seeded=1;dynamics.stamp=stamp;dynamics.received=now;dynamics.speed=speed;
}
static void dynamics_rmc(u32 now,int valid,const char*utc,const char*knots,int speed){
 if(!valid||!mobility_digits(utc,6)||!mobility_digits(knots,1)){
  dynamics_gap();return;
 }
 int h=(utc[0]-'0')*10+utc[1]-'0',m=(utc[2]-'0')*10+utc[3]-'0',s=(utc[4]-'0')*10+utc[5]-'0';
 if(h>23||m>59||s>59||(utc[6]&&utc[6]!='.')){dynamics_gap();return;}
 u32 t=(u32)(3600*h+60*m+s)*1000u;
 if(utc[6]=='.'){
  if(!utc[7]){dynamics_gap();return;}
  int scale=100;
  for(const char*p=utc+7;*p;p++,scale/=10){
   if(*p<'0'||*p>'9'){dynamics_gap();return;}
   t+=(u32)((*p-'0')*scale);
  }
 }
 int dot=0;
 for(const char*p=knots;*p;p++){
  if(*p=='.'&&!dot&&p[1]){dot=1;continue;}
  if(*p<'0'||*p>'9'){dynamics_gap();return;}
 }
 dynamics_sample(now,t,speed);
}
