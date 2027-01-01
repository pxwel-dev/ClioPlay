/* Limits belong to directional map features. Never infer a limit from
 * routing costs. Cache the continuation until the matched feature changes.
 * One bounded topology step per model tick, no map I/O during painting. */
static struct {
 struct RoadGeomRef path[6];
 int count,side,forward,done,value,flags,source;
 u32 added,first,metres;
 s32 lat,lon;
} speed_look;

static int speed_fixed(int v,int flags){return v>0&&!(flags&(1|4|8|16));}
static int speed_first_span(const struct RoadGeomRef*r,int*forward,u32*metres){
 struct Tile*t=get_tile(6,r->tx,r->ty);
 int n=0,i=r->seg;
 const u8*p=road_feature_points(t,r->gi,0,0,&n);
 if(!p||i<0||i+1>=n)return 0;
 s32 a,b,c,d;road_raw_point(t,p+4*i,&a,&b);road_raw_point(t,p+4*(i+1),&c,&d);
 int k=((shown_course()+5)/10)%36;
 if(k<0)return 0;
 int x=lon_scale(d-b,coslat_q15(a)),y=c-a;
 int dot=x*SIN36[k]+y*COS36[k],cross=x*COS36[k]-y*SIN36[k];
 if(!dot||iabs32(cross)>iabs32(dot)*2/3)return 0;
 *forward=dot>0;
 int dir=*forward?1:-1;
 if(*forward){i++;a=c;b=d;}
 /* Measure from the fix, not the midpoint of the matched segment. */
 u32 dist=road_seg_m(a,b,gps.lat,gps.lon);
 for(i+=dir;i>=0&&i<n;i+=dir){
  road_raw_point(t,p+i*4,&c,&d);
  dist+=road_seg_m(a,b,c,d);a=c;b=d;
 }
 *metres=dist;return 1;
}
static void speed_look_service(int refreshed){
 speed_look.metres=0;
 if(!gps.fix||gps.mph10<50||!speed_match.valid||!display_course_valid||
    !hud_confirmed_limit()||!speed_fixed(roadctx.speed,roadctx.speed_flags)||
    freecam||rp_active||route_status==R_CALC){
  speed_look.count=0;return;
 }
 int forward=speed_look.forward;
 u32 first=speed_look.first;
 if((refreshed||!speed_look.count)&&!speed_first_span(&speed_match,&forward,&first)){speed_look.count=0;return;}
 if(!speed_look.count||!road_ref_same(&speed_match,speed_look.path)||
    speed_look.forward!=forward||speed_look.source!=roadctx.speed||speed_look.flags!=roadctx.speed_flags){
  memzero(&speed_look,sizeof(speed_look));
  speed_look.forward=speed_look.side=forward;
  speed_look.source=roadctx.speed;speed_look.flags=roadctx.speed_flags;
  speed_look.path[speed_look.count++]=speed_match;
 }
 speed_look.first=first;
 u32 distance=first+speed_look.added;
 if(distance>320u)return;
 if(!speed_look.done){
  struct RoadGeomRef nx,*cur=&speed_look.path[speed_look.count-1];
  int enter=0;
  speed_look.done=1;
  if(!road_trace_pick(cur,speed_look.side,speed_look.path,speed_look.count,&nx,&enter,1))return;
  struct RoadCtx meta={0};
  if(!read_road_meta(get_tile(6,nx.tx,nx.ty),nx.mi,&meta))return;
  int v=enter?meta.reverse_speed:meta.speed,flags=enter?meta.reverse_flags:meta.speed_flags;
  if(!speed_fixed(v,flags)||flags!=speed_look.flags||v>speed_look.source)return;
  if(v==speed_look.source){
   if(speed_look.count>=6)return;
   u32 len=road_feature_length_m(&nx);if(!len||len>320u)return;
   speed_look.added+=len;speed_look.side=!enter;
   speed_look.path[speed_look.count++]=nx;speed_look.done=0;return;
  }
  /* Check a point just inside the new feature, even on long straights. */
  s32 a=enter?nx.elat:nx.slat,b=enter?nx.elon:nx.slon;
  s32 c=enter?nx.e2lat:nx.s2lat,d=enter?nx.e2lon:nx.s2lon;
  int len=(int)road_seg_m(a,b,c,d);
  if(len<7)return;
  speed_look.lat=len>25?a+(c-a)*25/len:c;
  speed_look.lon=len>25?b+(d-b)*25/len:d;
  speed_look.value=v;
 }
 if(speed_look.value)speed_look.metres=distance;
}
static int speed_on_route(s32 lat,s32 lon,u32 distance){
 int cq=coslat_q15(lat);
 u32 along=0;
 for(int i=route_head+1;i<route_n&&i<=route_head+96&&along<distance+60;i++){
  s32 ax=lon_scale(route_lon[i-1]-lon,cq),ay=route_lat[i-1]-lat;
  s32 bx=lon_scale(route_lon[i]-lon,cq),by=route_lat[i]-lat;
  u32 len=nav_seg_m(route_lat[i-1],route_lon[i-1],route_lat[i],route_lon[i]);
  if(along+len+45>=distance&&seg_dist2(ax,ay,bx,by)<=36)return 1;
  along+=len;
 }
 return 0;
}
static int speed_drop(void){
 u32 m=speed_look.metres;
 if(!m||!gps.fix||!speed_look.value||!hud_confirmed_limit()||roadctx.speed!=speed_look.source||
    roadctx.speed_flags!=speed_look.flags||speed_look.value>=roadctx.speed)return 0;
 u32 horizon=90u+camera_speed_mps()*7u;
 if(m>horizon||m<6u)return 0;
 if(trip.active){
  if(trip.paused||route_offroute_checks||route_status!=R_READY||!speed_look.count)return 0;
  const struct RoadGeomRef*r=&speed_look.path[speed_look.count-1];
  s32 a=speed_look.side?r->elat:r->slat,b=speed_look.side?r->elon:r->slon;
  if(!speed_on_route(a,b,m)||!speed_on_route(speed_look.lat,speed_look.lon,m+road_seg_m(a,b,speed_look.lat,speed_look.lon)))return 0;
 }
 return display_limit(speed_look.value,speed_look.flags);
}

/* Value tweens are HUD-only. The numeric reading and overspeed decision
 * always use the latest fix, even while the pointer is catching up. */
static struct {
 int valid,imperial,from,to,step,previous,limit,flags,drop,hide;
 int trend_from,trend_to;
 u32 at,range_at,sign_at,fix_at,drop_at,trend_at,metres;
} dial;
static int speed_pointer(u32 now){return hud_lerp(dial.from,dial.to,hud_ease(now-dial.at,260));}
static int speed_trend(u32 now){return hud_lerp(dial.trend_from,dial.trend_to,hud_ease(now-dial.trend_at,260));}
static int speed_scale_sub(int step){
 if(step==10)return 2;
 if(step==15||step==30||step==60)return 3;
 if(step==20||step==40||step==80)return 4;
 return 5;
}
static int speed_camera_avg_q8(void){
 if(!camera_visible||!camera_average||camera_average_speed<0)return -1;
 return display_imperial()
  ?(int)(((long long)camera_average_speed*25600000LL+80467LL)/160934LL)
  :camera_average_speed*256;
}
static int speed_step(int peak,int last){
 /* Four major intervals. Leave headroom above the posted speed and
  * use a lower downshift threshold to prevent hunting at boundaries. */
 static const int steps[]={10,15,20,25,30,40,50,60,80,100,125};
 int i=0;
 while(i<10&&peak*10>steps[i]*36)i++;
 if(last>steps[i]&&peak*10>steps[i]*30&&i<10)return steps[i+1];
 return steps[i];
}
static void speed_sample(u32 now){
 if(!gps.fix){dial.valid=0;dial.drop=0;dial.trend_from=dial.trend_to=0;return;}
 int imperial=display_imperial(),fresh=!dial.valid||dial.imperial!=imperial;
 int value=display_speed(),limit=roadctx.valid?display_limit(roadctx.speed,roadctx.speed_flags):0;
 int flags=roadctx.valid?roadctx.speed_flags:0;
 int top=hud_confirmed_limit()&&limit>value?limit:value;
 int avg_q8=speed_camera_avg_q8();
 if(avg_q8>=0){
  int avg=(avg_q8+128)>>8;
  if(avg>top)top=avg;
  if(camera_has_limit()){
   int clim=display_limit(camera_current.speed,camera_current.flags);
   if(clim>top)top=clim;
  }
 }
 int step=speed_step(top,fresh?0:dial.step);
 if(fresh){
  dial.valid=1;dial.imperial=imperial;dial.fix_at=now;
  dial.from=dial.to=value*256;dial.at=now-640;
  dial.step=dial.previous=step;dial.range_at=now-320;dial.drop=0;
  dial.trend_from=dial.trend_to=0;dial.trend_at=now-260;
 }else if(dial.to!=value*256){
  dial.from=speed_pointer(now);dial.to=value*256;dial.at=now;
 }
 if(dial.step!=step){dial.previous=dial.step;dial.step=step;dial.range_at=now;}
 if(fresh||dial.limit!=limit||dial.flags!=flags){
  dial.drop=dial.hide=0;
  dial.limit=limit;dial.flags=flags;dial.sign_at=now;
 }
 /* Two-second longitudinal speed trend from 1 Hz GPS acceleration. */
 int trend=0;
 if(dynamics_fresh(now)&&iabs32(dynamics.value)>=6){
  trend=dynamics.value*(imperial?112:181);
  int lim=step*1024;
  if(value*256+trend<0)trend=-value*256;
  else if(value*256+trend>lim)trend=lim-value*256;
 }
 if(!fresh&&dial.trend_to!=trend){
  dial.trend_from=speed_trend(now);dial.trend_to=trend;dial.trend_at=now;
 }
 int drop=speed_drop();
 if(drop){
  if(drop!=dial.drop||dial.hide)dial.drop_at=now;
  dial.drop=drop;dial.hide=0;dial.metres=speed_look.metres;
 }else if(dial.drop){
  if(!dial.hide){dial.hide=1;dial.drop_at=now;}
  if(now-dial.drop_at>=180u)dial.drop=dial.hide=0;
 }
}
static int speed_drop_alpha(u32 now){
 return dial.hide?256-hud_ease(now-dial.drop_at,180):hud_ease(now-dial.drop_at,220);
}
static int speed_animating(u32 now){
 return dial.valid&&(now-dial.at<560u||now-dial.fix_at<480u||now-dial.range_at<320u||
        now-dial.sign_at<240u||now-dial.drop_at<220u||now-dial.trend_at<260u);
}
