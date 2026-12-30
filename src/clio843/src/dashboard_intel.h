/* Intelligent Navigation Dashboard Widget ("Drive Intel" / "Route Intel").
 * Surfaces real on-device ML predictions: qualitative delay risk,
 * ETA+ pace delta and spread, route weather/hazard outlook, and learned profile.
 * Pure freestanding 32-bit integer C, zero heap allocation, 18-language Unicode. */
#pragma once

static struct {
 int valid,journey,route_head,route_n;
 u32 mob_serial,mob_n,rev;
 int known_roads,total_hazards,route_hazards;
 u32 nearest_hazard_m;
} dash_intel_cache;

static void dash_intel_refresh(void){
 int journey=dash_journey();
 if(dash_intel_cache.valid&&dash_intel_cache.journey==journey&&
    dash_intel_cache.mob_serial==mob.serial&&dash_intel_cache.mob_n==mob.n&&
    (!journey||(dash_intel_cache.route_head==route_head&&dash_intel_cache.route_n==route_n&&
     dash_intel_cache.rev==traffic_route_revision)))return;
 if(!dash_intel_cache.valid||dash_intel_cache.mob_serial!=mob.serial||dash_intel_cache.mob_n!=mob.n){
  int roads=0,haz=0;
  for(int i=0;i<MOB_TRAFFIC;i++)if(mob.road[i].key&&mob.road[i].count)roads++;
  for(int i=0;i<MOB_ML_HAZARDS;i++)if(mob_ml.hazards[i].key&&mob_ml.hazards[i].count>=2u)haz++;
  dash_intel_cache.known_roads=roads;
  dash_intel_cache.total_hazards=haz;
 }
 dash_intel_cache.route_hazards=0;
 dash_intel_cache.nearest_hazard_m=0xffffffffu;
 if(journey&&dash_intel_cache.total_hazards>0&&route_n-route_head>=2){
  int step=route_n-route_head>240?4:2;
  for(int h=0;h<MOB_ML_HAZARDS;h++){
   const struct MobHazard*hz=&mob_ml.hazards[h];
   if(!hz->key||hz->count<2u)continue;
   u32 cum=0;
   for(int i=route_head;i<route_n;i+=step){
    if(i>route_head)cum=sat_add32(cum,route_seg_m[i-1]*(u32)step);
    if(iabs32(route_lat[i]-hz->lat)<=220&&iabs32(route_lon[i]-hz->lon)<=320){
     dash_intel_cache.route_hazards++;
     if(cum<dash_intel_cache.nearest_hazard_m)dash_intel_cache.nearest_hazard_m=cum;
     break;
    }
   }
  }
 }
 dash_intel_cache.valid=1;
 dash_intel_cache.journey=journey;
 dash_intel_cache.mob_serial=mob.serial;
 dash_intel_cache.mob_n=mob.n;
 dash_intel_cache.route_head=route_head;
 dash_intel_cache.route_n=route_n;
 dash_intel_cache.rev=traffic_route_revision;
}

/* A qualitative indication of delay, never a calibrated probability.
 * Nearby hazards and weather have their own rows. */
static int dash_delay_level(const struct RoutePrediction*pr,int*pace){
 *pace=0;
 int level=-1;
 if(pr->personal&&pr->nominal_ds){
  s32 diff=(s32)pr->contextual_ds-(s32)pr->nominal_ds;
  *pace=diff>=0?(diff+300)/600:-((-diff+300)/600);
  level=0;
  if(diff>=600){
   if((u32)diff>=pr->nominal_ds/5u)level=2;
   else if((u32)diff>=pr->nominal_ds/10u)level=1;
  }
 }
 if(traffic_warn)return 2;
 if(traffic_offer_valid()&&ml_offer_kind==0&&level<1)return 1;
 return level;
}
static void dash_intel_risk_bar(int x,int y,int w,int h,int level){
 const char*val=ui_tr(level<0?"Learning":level==0?"Low":level==1?"Moderate":"High");
 u16 col=level<0?C_MUTED:level==0?dash_green():level==1?C_WARN:dash_red();
 int vw=width(val,1)+4,row_h=h>=30?15:13;
 dash_line(x+2,y+1,w-vw-4,row_h,0,ui_tr("Traffic risk"),C_MUTED);
 dash_line(x+w-vw,y+1,vw,row_h,1,val,col);
 int by=y+row_h+4,bw=(w-10)/3;
 if(by+5<=y+h)for(int i=0;i<3;i++)
  round_rect(x+2+i*(bw+3),by,bw,5,2,i<=level?col:C_BORDER,i<=level?15:9);
}
static const char*dash_intel_conditions(u32 now){
 if(ml_session_saw_cold)return ui_tr("Cold roads");
 if(forecast_local_current(now)){
  int cond=forecast_local_display_condition_at(now);
  if(cond>=0&&cond<=7)return wx_cond_label(cond);
 }
 return lw_valid(now)?wx_cond_label(lw_cond()):"—";
}
static void dash_intel_eta_text(char*out,unsigned cap,u32 ds){
 out[0]=0;
 if(pref.dash_arrival&&local_clock_minutes()>=0){
  append_arrival_clock(out,cap,ds);
  return;
 }
 struct RoutePrediction stub={.total_ds=ds};
 hud_journey_duration(out,cap,stub);
}

static void dash_card_intel(struct HudBox b,int page,int pages,u32 now){
 dash_intel_refresh();
 int right_pad=pages>1?8:0;
 int x=b.x+8,y=b.y,w=b.w-16-right_pad;
 int header=b.h>=136?28:b.h>=96?22:18;
 if(dash_journey()){
  struct RoutePrediction pr=route_prediction(now);
  struct WxrSummary wx={0};
  int wx_ok=forecast_route_outlook_at(now,&wx);
  if(page){
   /* Page 2: Baseline Map ETA vs ETA+, Weather/Road factor & Learned hazards */
   dash_line(x+2,y,w-4,header,dash_fit(ui_tr("Route breakdown"),w-4,header>=22?3:1),ui_tr("Route breakdown"),dash_accent());
   dash_rule(b,y+header);
   int rem_h=b.h-header;
   int top_h=rem_h>=84?42:rem_h/2;
   int half=w/2;
   char map_s[32]="",etap_s[32]="--";
   u32 nom_ds=pr.personal?sat_add32(pr.nominal_ds,atlas_future_cost):sat_add32(route_result_cost,atlas_future_cost);
   dash_intel_eta_text(map_s,sizeof(map_s),nom_ds);
   if(pr.personal)dash_intel_eta_text(etap_s,sizeof(etap_s),pr.total_ds);
   dash_divider(x+half,y+header+6,top_h-12);
   dash_metric(x,y+header,half,top_h,ui_tr("Map ETA"),map_s,C_WHITE);
   dash_metric(x+half,y+header,w-half,top_h,"ETA+",etap_s,pr.personal?dash_accent():C_MUTED);
   int ry=y+header+top_h,left_h=b.y+b.h-ry;
   int r1=left_h/2,r2=left_h-r1;
   /* Row 2: Weather / road surface factor */
   dash_rule(b,ry);
   char wx_line[64]="";
   u16 wx_col=C_WHITE;
   if(wx_ok&&wx.outlook_kind!=WXR_NONE){
    forecast_format_alert(wx_line,sizeof(wx_line),wx.outlook_kind,wx.outlook_ds,wx.outlook_vis_10m,wx.outlook_gust_kmh,0);
    wx_col=C_WARN;
   }else if(ml_slowdown_cold||ml_session_saw_cold){
    copystr(wx_line,sizeof(wx_line),ui_tr("Cold roads"));
    wx_col=C_WARN;
   }else if(lw_valid(now)&&lw_cond()>=LW_COND_RAIN){
    copystr(wx_line,sizeof(wx_line),wx_cond_label(lw_cond()));
    wx_col=dash_accent();
   }else{
    copystr(wx_line,sizeof(wx_line),dash_intel_conditions(now));
    wx_col=C_MUTED;
   }
   dash_line(x+2,ry,w-4,r1,1,wx_line,wx_col);
   /* Row 3: Learned caution spots / habits */
   int r2y=ry+r1;
   dash_rule(b,r2y);
   char hz_line[64]="";
   u16 hz_col=C_MUTED;
   if(dash_intel_cache.route_hazards>0){
    append_int(hz_line,sizeof(hz_line),dash_intel_cache.route_hazards);
    appendstr(hz_line,sizeof(hz_line)," ");
    appendstr(hz_line,sizeof(hz_line),ui_tr(dash_intel_cache.route_hazards==1?"Caution spot":"Caution spots"));
    hz_col=C_WARN;
   }else{
    copystr(hz_line,sizeof(hz_line),ui_tr("Caution spots"));appendstr(hz_line,sizeof(hz_line)," · 0");
   }
   dash_line(x+2,r2y,w-4,r2,1,hz_line,hz_col);
   return;
  }
  /* Page 1: Delay indication, ETA+ pace and spread & Route Outlook */
  const char*badge="ETA+";
  int bw=pr.personal?width(badge,0)+10:0;
  dash_line(x+2,y,w-bw-6,header,dash_fit(ui_tr("Route Intel"),w-bw-6,header>=22?3:1),ui_tr("Route Intel"),dash_accent());
  if(pr.personal){
   int bh=15,by=y+(header-bh)/2;
   u16 bg=dash_accent(),fg=ap_lum(bg)>3000?rgb(5,14,24):0xffff;
   round_rect(x+w-bw,by,bw,bh,5,bg,14);
   call_text(x+w-bw,by,bw,bh,0,badge,fg);
  }
  dash_rule(b,y+header);
  int pace_min=0;
  int level=dash_delay_level(&pr,&pace_min);
  int rem_h=b.h-header;
  int has_foot=rem_h>=84;
  int foot_h=has_foot?(rem_h>=120?24:19):0;
  int bar_h=rem_h-foot_h>=72?32:27;
  int mid_h=rem_h-foot_h-bar_h;
  dash_intel_risk_bar(x,y+header+1,w,bar_h-1,level);
  int my=y+header+bar_h,half=w/2;
  dash_rule(b,my);
  dash_divider(x+half,my+6,mid_h-12);
  char pace_s[24]="",conf_s[24]="";
  u16 pace_col=C_WHITE,conf_col=C_WHITE;
  if(!pr.personal){
   copystr(pace_s,sizeof(pace_s),"—");pace_col=C_MUTED;
  }else if(pace_min>0){
   appendstr(pace_s,sizeof(pace_s),"+");append_int(pace_s,sizeof(pace_s),pace_min);appendstr(pace_s,sizeof(pace_s),"m");
   pace_col=pace_min>=5?dash_red():C_WARN;
  }else if(pace_min<0){
   append_int(pace_s,sizeof(pace_s),pace_min);appendstr(pace_s,sizeof(pace_s),"m");
   pace_col=dash_green();
  }else{
   copystr(pace_s,sizeof(pace_s),ui_tr("On pace"));pace_col=dash_green();
  }
  u32 var_ds=pr.variance_ds?pr.variance_ds:ml_route_var_ds;
  if(!var_ds){
   copystr(conf_s,sizeof(conf_s),"—");conf_col=C_MUTED;
  }else{
   int spread=(int)((var_ds+300u)/600u);
   if(var_ds<600u)copystr(conf_s,sizeof(conf_s),"<1");
   else append_int(conf_s,sizeof(conf_s),spread);
   appendstr(conf_s,sizeof(conf_s),"m");
   conf_col=spread<=2?dash_green():spread<=5?dash_accent():C_WARN;
  }
  dash_metric(x,my,half,mid_h,ui_tr("Pace"),pace_s,pace_col);
  dash_metric(x+half,my,w-half,mid_h,ui_tr("Spread"),conf_s,conf_col);
  if(has_foot){
   int fy=my+mid_h;
   dash_rule(b,fy);
   char out[64]="";
   u16 ocol=dash_green();
   if(wx_ok&&wx.outlook_kind!=WXR_NONE&&!lw_banner_active(now)){
    forecast_format_alert(out,sizeof(out),wx.outlook_kind,wx.outlook_ds,wx.outlook_vis_10m,wx.outlook_gust_kmh,0);
    ocol=C_WARN;
   }else if(dash_intel_cache.route_hazards>0){
    copystr(out,sizeof(out),ui_tr("Caution spot"));
    if(dash_intel_cache.nearest_hazard_m<50000u){
     appendstr(out,sizeof(out)," · ");
     append_miles_hud(out,sizeof(out),dash_intel_cache.nearest_hazard_m);
    }
    ocol=C_WARN;
   }else{
    copystr(out,sizeof(out),dash_intel_conditions(now));ocol=C_MUTED;
   }
   dash_line(x+2,fy,w-4,foot_h,0,out,ocol);
  }
  return;
 }
 /* Free Drive (Idle): Page 2 = Driving Profile 2x2 Grid */
 if(page){
  dash_line(x+2,y,w-4,header,dash_fit(ui_tr("Driving profile"),w-4,header>=22?3:1),ui_tr("Driving profile"),dash_accent());
  dash_rule(b,y+header);
  int gx=b.x+4,gw=b.w-8-right_pad;
  int grid_h=b.h-header,r1=grid_h/2,r2=grid_h-r1,half=gw/2;
  int y1=y+header,y2=y1+r1;
  char trips_s[16]="",roads_s[16]="",haz_s[16]="";
  append_int(trips_s,sizeof(trips_s),(int)mob.n);
  append_int(roads_s,sizeof(roads_s),dash_intel_cache.known_roads);
  append_int(haz_s,sizeof(haz_s),dash_intel_cache.total_hazards);
  const char*aut=ui_tr(pref.nav_autonomy==2?"Auto":pref.nav_autonomy==1?"Ask":"Manual");
  dash_divider(gx+half,y1+6,r1-12);
  dash_metric(gx,y1,half,r1,ui_tr("Trips learned"),trips_s,dash_accent());
  dash_metric(gx+half,y1,gw-half,r1,ui_tr("Known roads"),roads_s,C_WHITE);
  dash_rule(b,y2);
  dash_divider(gx+half,y2+6,r2-12);
  dash_metric(gx,y2,half,r2,ui_tr("Caution spots"),haz_s,dash_intel_cache.total_hazards?C_WARN:C_WHITE);
  dash_metric(gx+half,y2,gw-half,r2,ui_tr("Autonomy"),aut,dash_green());
  return;
 }
 /* Free Drive (Idle): Page 1 = Predicted Destination + Area Flow + Road Conditions */
 int ready=a6_runtime.ready&&mob.n>0u;
 const char*st=ui_tr(ready?"ETA+ ready":"Learning");
 int sw=width(st,0)+6;
 dash_line(x+2,y,w-sw-4,header,dash_fit(ui_tr("Drive Intel"),w-sw-4,header>=22?3:1),ui_tr("Drive Intel"),dash_accent());
 dash_line(x+w-sw,y,sw,header,0,st,ready?dash_green():C_MUTED);
 dash_rule(b,y+header);
 int rem_h=b.h-header;
 int bar_h=rem_h>=86?36:30;
 int foot_h=rem_h>=112?22:0;
 int top_h=rem_h-bar_h-foot_h;
 struct SavedPlace sug;
 if(suggested_place(&sug)&&sug.name[0]){
  int py=y+header+(top_h-34)/2;
  if(py<y+header+2)py=y+header+2;
  dash_line(x+2,py,w-4,14,0,ui_tr("Predicted"),dash_accent());
  dash_line(x+2,py+14,w-4,20,dash_fit(place_display_name(sug.name),w-4,3),place_display_name(sug.name),C_WHITE);
 }else{
  char sub[32]="";
  if(mob.n>0u){append_int(sub,sizeof(sub),(int)mob.n);appendstr(sub,sizeof(sub)," ");appendstr(sub,sizeof(sub),ui_tr("Trips learned"));}
  else copystr(sub,sizeof(sub),ui_tr("Building history"));
  int py=y+header+(top_h-32)/2;
  if(py<y+header+2)py=y+header+2;
  dash_line(x+2,py,w-4,18,1,ui_tr(mob.n>0u?"Familiar area":"Building history"),C_WHITE);
  dash_line(x+2,py+17,w-4,14,0,mob.n>0u?sub:ui_tr("Learning"),C_MUTED);
 }
 int by=y+header+top_h;
 dash_rule(b,by);
 char known[16]="";append_int(known,sizeof(known),dash_intel_cache.known_roads);
 dash_line(x+2,by,w-46,bar_h,1,ui_tr("Known roads"),C_MUTED);
 dash_line(x+w-44,by,42,bar_h,1,known,C_WHITE);
 if(foot_h){
  int fy=by+bar_h;
  dash_rule(b,fy);
  const char*cond=dash_intel_conditions(now);
  u16 ccol=ml_session_saw_cold?C_WARN:C_MUTED;
  dash_line(x+2,fy,w-4,foot_h,0,cond,ccol);
 }
}
