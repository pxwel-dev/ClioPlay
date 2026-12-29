/* E03 host-only GPS sources. No writes to production source or models. */
static double drive_lat,drive_lon,drive_velocity;
static int drive_index=-1,drive_n,drive_arrived,drive_auto=0,drive_limit_mode=0;
static u32 drive_rev,drive_graph;
static int drive_target_speed=300;
static double drive_distance(double a,double b,double c,double d){return hypot(c-a,(d-b)*cos((a+c)*.000005*3.141592653589793/180))*1.11195;}
static double drive_road_limit_mph(int*known){
 if(roadctx.valid&&roadctx.speed>0&&!(roadctx.speed_flags&12)){
  double mph=(roadctx.speed_flags&2)?(double)roadctx.speed:(roadctx.speed/1.609344);
  if(mph<5.)mph=5.;if(mph>85.)mph=85.;
  if(known)*known=1;
  return mph;
 }
 if(roadctx.valid&&(roadctx.speed_flags&4)){if(known)*known=1;return 70.;}
 if(known)*known=0;
 return 30.;
}
static double drive_bearing_deg(double a_lat,double a_lon,double b_lat,double b_lon){
 double dy=b_lat-a_lat,dx=(b_lon-a_lon)*cos((a_lat+b_lat)*.000005*3.141592653589793/180);
 double deg=atan2(dx,dy)*180/3.141592653589793;
 return deg<0?deg+360.:deg;
}
static double drive_turn_cap_mph(double remaining_seg){
 double dist=remaining_seg;
 if(drive_index<1||drive_index>=route_n-1)return 100.;
 double cur_b=drive_bearing_deg(route_lat[drive_index-1],route_lon[drive_index-1],route_lat[drive_index],route_lon[drive_index]);
 double cap=100.;
 for(int i=drive_index;i<route_n-1&&dist<140.;i++){
  double seg_d=drive_distance(route_lat[i],route_lon[i],route_lat[i+1],route_lon[i+1]);
  if(seg_d<2.)continue;
  double nxt_b=drive_bearing_deg(route_lat[i],route_lon[i],route_lat[i+1],route_lon[i+1]);
  double diff=fabs(nxt_b-cur_b);if(diff>180.)diff=360.-diff;
  if(diff>25.){
   double corner_mph=diff>=75.?13.:diff>=50.?18.:25.;
   double corner_ms=corner_mph*.44704;
   double approach_mph=sqrt(corner_ms*corner_ms+2.*2.4*dist)/.44704;
   if(approach_mph<cap)cap=approach_mph;
  }
  cur_b=nxt_b;dist+=seg_d;
 }
 return cap;
}
static void drive_reset(void){drive_index=-1;drive_arrived=0;drive_velocity=em_speed/10.;drive_lat=em_lat;drive_lon=em_lon;}
static void drive_follow(u32 now){
 if(!em_follow)return;
 if(route_status!=R_READY||route_n<2){if(drive_index>=1&&!trip.active)drive_arrived=1;em_speed=0;drive_velocity=0;drive_index=-1;return;}
 double dt=(double)(u32)(now-em_last_move)/1000.;if(dt>0.25)dt=.25;
 if(drive_index<1||drive_n!=route_n||drive_rev!=traffic_route_revision||drive_graph!=route_data_generation){
  /* Project onto the actual route near the production progress head. Never skip
   * vertices on bends; keep fractional position between GPS observations. */
  double best=1e30,bl=em_lat,bo=em_lon;int bi=-1;
  int lo=route_head>2?route_head-2:1,hi=route_head+64;if(hi>=route_n)hi=route_n-1;
  double scale=cos(em_lat*.00001*3.141592653589793/180);
  for(int i=lo;i<=hi;i++){
   double a=route_lat[i-1],b=route_lon[i-1],dy=route_lat[i]-a,dx=(route_lon[i]-b)*scale;
   double den=dy*dy+dx*dx;if(den<=0)continue;
   double f=((em_lat-a)*dy+(em_lon-b)*scale*dx)/den;if(f<0)f=0;if(f>1)f=1;
   double la=a+f*dy,ln=b+f*(route_lon[i]-b),d=drive_distance(em_lat,em_lon,la,ln);
   if(d<best){best=d;bi=i;bl=la;bo=ln;}
  }
  if(bi<1||best>60){em_speed=0;drive_velocity=0;return;}
  drive_index=bi;drive_lat=bl;drive_lon=bo;drive_n=route_n;drive_rev=traffic_route_revision;drive_graph=route_data_generation;drive_arrived=0;
 }
 double remaining=drive_distance(drive_lat,drive_lon,route_lat[drive_index],route_lon[drive_index]);
 if(drive_index==route_n-1&&remaining<.5){drive_arrived=1;em_speed=0;drive_velocity=0;return;}
 double target=drive_limit_mode?drive_road_limit_mph(0):(drive_target_speed/10.);
 if(drive_auto&&route_seg_cost[drive_index]&&route_seg_m[drive_index]){
  double nominal=route_seg_m[drive_index]*10.0/route_seg_cost[drive_index]/.44704;
  if(nominal<target)target=nominal;
 }
 if(drive_limit_mode){
  double turn_cap=drive_turn_cap_mph(remaining);
  if(turn_cap<target)target=turn_cap;
 }
 /* Smooth stopping lookahead across remaining segments near destination. */
 {
  double to_end=remaining;
  for(int i=drive_index;i<route_n-1&&to_end<180.;i++)
   to_end+=drive_distance(route_lat[i],route_lon[i],route_lat[i+1],route_lon[i+1]);
  if(to_end<180.){
   double braking=sqrt(2.*2.4*to_end)/.44704;
   if(to_end>=1.5&&braking<2.0)braking=2.0;
   if(braking<target)target=braking;
  }
 }
 double old=drive_velocity,delta=target-old;
 double accel_ms2=old<30.?1.8:(old<55.?1.4:1.05);
 double decel_ms2=2.5;
 double maxdelta=(delta>=0?accel_ms2:decel_ms2)*dt/.44704;
 if(delta>maxdelta)delta=maxdelta;if(delta< -maxdelta)delta=-maxdelta;
 drive_velocity+=delta;double meters=(old+drive_velocity)*.5*.44704*dt;
 while(meters>0&&drive_index<route_n){
  double dy=route_lat[drive_index]-drive_lat,dx=route_lon[drive_index]-drive_lon;
  double dist=drive_distance(drive_lat,drive_lon,route_lat[drive_index],route_lon[drive_index]);
  if(dist<.001){drive_index++;continue;}
  double f=meters/dist;if(f>1)f=1;drive_lat+=dy*f;drive_lon+=dx*f;
  em_course=(int)llround(atan2(dx*cos(drive_lat*.00001*3.141592653589793/180),dy)*180/3.141592653589793);em_course=(em_course+360)%360;
  meters-=dist*f;if(f>=1)drive_index++;else break;
 }
 em_lat=(s32)llround(drive_lat);em_lon=(s32)llround(drive_lon);
 if(drive_index>=route_n){drive_index=route_n-1;drive_velocity=0;drive_arrived=1;}
 em_speed=(int)llround(drive_velocity*10);
}
