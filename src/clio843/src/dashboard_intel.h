/* Intelligent Navigation Dashboard Widget ("Drive Intel" / "Route Intel").
 * Surfaces real on-device ML predictions: historical traffic/slowdown risk,
 * ETA+ pace delta & confidence, route weather/hazard outlook, and learned profile.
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

static int dash_intel_traffic_pct(const struct RoutePrediction*pr,const struct WxrSummary*wx,int wx_ok,int route_hazards,int*out_pace_min){
 if(out_pace_min)*out_pace_min=0;
 if(dash_journey()){
  int has_signal=pr->personal||traffic_warn||traffic_offer_valid()||ml_route_var_ds>0u||mob.n>0u||route_hazards>0;
  if(!has_signal)return -1;
  int pct=12;
  if(pr->personal&&pr->nominal_ds>0u){
   s32 diff=(s32)pr->contextual_ds-(s32)pr->nominal_ds;
   if(out_pace_min)*out_pace_min=diff>=0?(int)((diff+300)/600):-(int)((-diff+300)/600);
   if(diff>0){
    int ratio=(int)udiv32((u32)diff*120u,pr->nominal_ds);
    if(ratio>42)ratio=42;
    pct+=ratio;
   }
  }else if(traffic_offer_valid()&&out_pace_min){
   s32 save=ni_offer_display_minutes();
   if(save>0)*out_pace_min=(int)save;
  }
  u32 var_ds=pr->variance_ds?pr->variance_ds:ml_route_var_ds;
  if(var_ds>0u&&pr->total_ds>0u){
   int vp=(int)udiv32(var_ds*80u,pr->total_ds)/2;
   if(vp>18)vp=18;
   pct+=vp;
  }
  if(traffic_warn)pct+=28;
  if(traffic_offer_valid()&&ml_offer_kind==0)pct+=18;
  if(ml_slowdown_cold||(wx_ok&&wx->outlook_kind!=WXR_NONE))pct+=12;
  if(route_hazards>0)pct+=route_hazards>2?12:route_hazards*6;
  if(pct<5)pct=5;
  if(pct>95)pct=95;
  return pct;
 }
 if(!mob.n&&!a6_runtime.ready&&!ml_session_saw_cold&&!dash_intel_cache.total_hazards)return -1;
 int pct=14;
 if(ml_session_saw_cold)pct+=16;
 if(forecast_local_current(hud_now_ms())&&wxr_adverse_sample(&forecast_local)!=WXR_NONE)pct+=18;
 else if(lw_valid(hud_now_ms())&&lw_cond()>=LW_COND_RAIN)pct+=14;
 if(dash_intel_cache.total_hazards>=2)pct+=10;
 if(pct>75)pct=75;
 return pct;
}

static u16 dash_intel_risk_colour(int pct){
 if(pct<0)return C_MUTED;
 if(pct<25)return dash_green();
 if(pct<65)return C_WARN;
 return dash_red();
}
static const char* dash_intel_risk_label(int pct){
 if(pct<0)return ui_tr("Learning");
 if(pct<25)return ui_tr("Low");
 if(pct<65)return ui_tr("Moderate");
 return ui_tr("High");
}
static void dash_intel_risk_bar(int x,int y,int w,int h,int pct){
 char val[48]="";
 copystr(val,sizeof(val),dash_intel_risk_label(pct));
 if(pct>=0){
  appendstr(val,sizeof(val)," · ");
  append_int(val,sizeof(val),pct);
  appendstr(val,sizeof(val),"%");
 }
 u16 col=dash_intel_risk_colour(pct);
 int vw=width(val,1)+4;
 int row_h=h>=30?15:13;
 dash_line(x+2,y+1,w-vw-4,row_h,0,ui_tr("Traffic risk"),C_MUTED);
 dash_line(x+w-vw,y+1,vw,row_h,1,val,col);
 int by=y+row_h+4,bw=w-4;
 if(by+5<=y+h){
  round_rect(x+2,by,bw,5,2,C_BORDER,9);
  if(pct>0){
   int fw=(bw*pct+50)/100;
   if(fw<6)fw=6;
   if(fw>bw)fw=bw;
   round_rect(x+2,by,fw,5,2,col,15);
  }
 }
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
   dash_line(x+2,y,w-4,header,header>=22?3:1,ui_tr("Route breakdown"),dash_accent());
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
    copystr(wx_line,sizeof(wx_line),ui_tr("Dry roads"));
    wx_col=dash_green();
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
   }else if(ml_park_valid){
    copystr(hz_line,sizeof(hz_line),ui_tr("Usual parking available"));
    hz_col=dash_accent();
   }else if(ml_stop_valid){
    copystr(hz_line,sizeof(hz_line),ui_tr("Usual stop available"));
    hz_col=dash_accent();
   }else{
    copystr(hz_line,sizeof(hz_line),ui_tr("No hazards ahead"));
    hz_col=dash_green();
   }
   dash_line(x+2,r2y,w-4,r2,1,hz_line,hz_col);
   return;
  }
  /* Page 1: Live Traffic Probability, ETA+ Pace/Confidence & Route Outlook */
  const char*badge=pr.personal?"ETA+":ui_tr("Learning");
  int bw=width(badge,0)+10;
  dash_line(x+2,y,w-bw-6,header,header>=22?3:1,ui_tr("Route Intel"),dash_accent());
  if(pr.personal){
   int bh=15,by=y+(header-bh)/2;
   u16 bg=dash_accent(),fg=ap_lum(bg)>3000?rgb(5,14,24):0xffff;
   round_rect(x+w-bw,by,bw,bh,5,bg,14);
   call_text(x+w-bw,by,bw,bh,0,badge,fg);
  }else{
   dash_line(x+w-bw,y,bw,header,0,badge,C_MUTED);
  }
  dash_rule(b,y+header);
  int pace_min=0;
  int pct=dash_intel_traffic_pct(&pr,&wx,wx_ok,dash_intel_cache.route_hazards,&pace_min);
  int rem_h=b.h-header;
  int has_foot=rem_h>=84;
  int foot_h=has_foot?(rem_h>=120?24:19):0;
  int bar_h=rem_h-foot_h>=72?32:27;
  int mid_h=rem_h-foot_h-bar_h;
  dash_intel_risk_bar(x,y+header+1,w,bar_h-1,pct);
  int my=y+header+bar_h,half=w/2;
  dash_rule(b,my);
  dash_divider(x+half,my+6,mid_h-12);
  char pace_s[24]="",conf_s[24]="";
  u16 pace_col=C_WHITE,conf_col=C_WHITE;
  if(!pr.personal&&!traffic_offer_valid()){
   copystr(pace_s,sizeof(pace_s),ui_tr("Learning"));pace_col=C_MUTED;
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
  if(!pr.personal&&!var_ds){
   copystr(conf_s,sizeof(conf_s),ui_tr("Learning"));conf_col=C_MUTED;
  }else{
   int spread=(int)((var_ds+300u)/600u);
   if(spread<1)spread=1;
   if(spread>15)spread=15;
   copystr(conf_s,sizeof(conf_s),"±");append_int(conf_s,sizeof(conf_s),spread);appendstr(conf_s,sizeof(conf_s),"m");
   conf_col=spread<=2?dash_green():spread<=5?dash_accent():C_WARN;
  }
  dash_metric(x,my,half,mid_h,ui_tr("Pace"),pace_s,pace_col);
  dash_metric(x+half,my,w-half,mid_h,ui_tr("Confidence"),conf_s,conf_col);
  if(has_foot){
   int fy=my+mid_h;
   dash_rule(b,fy);
   char out[64]="";
   u16 ocol=dash_green();
   if(traffic_offer_valid()){
    copystr(out,sizeof(out),ui_tr(ml_offer_kind==1?"Usual route available":"Faster route"));
    s32 sv=ni_offer_display_minutes();
    if(sv>0){appendstr(out,sizeof(out)," · -");append_int(out,sizeof(out),(int)sv);appendstr(out,sizeof(out),"m");}
    ocol=dash_accent();
   }else if(ml_park_valid){
    copystr(out,sizeof(out),ui_tr("Usual parking available"));
    ocol=dash_accent();
   }else if(ml_stop_valid){
    copystr(out,sizeof(out),ui_tr("Usual stop available"));
    ocol=dash_accent();
   }else if(wx_ok&&wx.outlook_kind!=WXR_NONE){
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
    copystr(out,sizeof(out),ui_tr("Clear ahead"));
   }
   dash_line(x+2,fy,w-4,foot_h,0,out,ocol);
  }
  return;
 }
 /* Free Drive (Idle): Page 2 = Driving Profile 2x2 Grid */
 if(page){
  dash_line(x+2,y,w-4,header,header>=22?3:1,ui_tr("Driving profile"),dash_accent());
  dash_rule(b,y+header);
  int grid_h=b.h-header,r1=grid_h/2,r2=grid_h-r1,half=w/2;
  int y1=y+header,y2=y1+r1;
  char trips_s[16]="",roads_s[16]="",haz_s[16]="";
  append_int(trips_s,sizeof(trips_s),(int)mob.n);
  append_int(roads_s,sizeof(roads_s),dash_intel_cache.known_roads);
  append_int(haz_s,sizeof(haz_s),dash_intel_cache.total_hazards);
  const char*aut=ui_tr(pref.nav_autonomy==2?"Auto":pref.nav_autonomy==1?"Ask":"Manual");
  dash_divider(x+half,y1+6,r1-12);
  dash_metric(x,y1,half,r1,ui_tr("Trips learned"),trips_s,dash_accent());
  dash_metric(x+half,y1,w-half,r1,ui_tr("Known roads"),roads_s,C_WHITE);
  dash_rule(b,y2);
  dash_divider(x+half,y2+6,r2-12);
  dash_metric(x,y2,half,r2,ui_tr("Caution spots"),haz_s,dash_intel_cache.total_hazards?C_WARN:C_WHITE);
  dash_metric(x+half,y2,w-half,r2,ui_tr("Autonomy"),aut,dash_green());
  return;
 }
 /* Free Drive (Idle): Page 1 = Predicted Destination + Area Flow + Road Conditions */
 int ready=a6_runtime.ready&&mob.n>0u;
 const char*st=ui_tr(ready?"ETA+ ready":"Learning");
 int sw=width(st,0)+6;
 dash_line(x+2,y,w-sw-4,header,header>=22?3:1,ui_tr("Drive Intel"),dash_accent());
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
 struct RoutePrediction empty={0};
 int pct=dash_intel_traffic_pct(&empty,0,0,0,0);
 dash_intel_risk_bar(x,by+2,w,bar_h-2,pct);
 if(foot_h){
  int fy=by+bar_h;
  dash_rule(b,fy);
  const char*cond=ml_session_saw_cold?ui_tr("Cold roads"):
   (lw_valid(now)&&lw_cond()>=LW_COND_RAIN)?wx_cond_label(lw_cond()):ui_tr("Dry roads");
  u16 ccol=ml_session_saw_cold?C_WARN:(lw_valid(now)&&lw_cond()>=LW_COND_RAIN)?dash_accent():dash_green();
  dash_line(x+2,fy,w-4,foot_h,0,cond,ccol);
 }
}
