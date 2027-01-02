/* Each selection owns one full-height glass surface. Sections below are
 * laid out from actual rows and observations, in native screen pixels. */
static int dash_hours(const struct ForecastPanelSnapshot*s,int first){
 for(int i=first;i<first+3;i++)if(s->slot[i].valid)return 1;
 return 0;
}
static int dash_readings(const struct ForecastPanelSnapshot*s){
 return s->state==WX_PANEL_OK&&(s->has_wind||s->has_vis||s->has_pop);
}
static void dash_forecast_row(struct HudBox b,int y,int h,const struct ForecastPanelSnapshot*s,int start,int right_pad){
 int w=(b.w-14-right_pad)/3;
 for(int i=0;i<3;i++){
  int x=b.x+(b.w-right_pad-3*w)/2+i*w;
  if(i)dash_divider(x,y+6,h-12);
  const struct ForecastPanelSlot*slot=&s->slot[start+i];
  char hour[12]="+",temp[16]="";
  append_int(hour,sizeof(hour),start+i+1);appendstr(hour,sizeof(hour),"h");
  if(slot->valid&&slot->has_temp)wx_format_temp_short(temp,sizeof(temp),slot->temp_dc,0);
  int icon=slot->valid&&slot->cond<=LW_COND_ICE;
  int glyph=slot->moon?LW_ICON_MOON:slot->cond;
  if(h>=59){
   int tight=h<66;
   box_text(x,y+1,w,tight?14:16,0,hour,C_MUTED);
   if(icon)dash_sky_glyph(x+w/2,y+h/2-(tight?1:2),glyph);
   call_text(x+1,y+h-(tight?18:21),w-2,tight?16:17,1,*temp?temp:"--",C_WHITE);
  }else{
   box_text(x,y+1,w,h/2,0,hour,C_MUTED);
   int iw=icon?16:0,tw=width(temp,0),ix=x+(w-iw-tw)/2;
   if(ix<x+1)ix=x+1;
   if(icon)lw_draw_glyph(ix,y+h*3/4-9,glyph,16);
   if(*temp)dash_line(ix+iw,y+h/2-2,x+w-ix-iw-1,h/2,0,temp,C_WHITE);
   else if(!icon)box_text(x,y+h/2-2,w,h/2,0,"--",C_MUTED);
  }
 }
}

/* The road scale follows the filtered vehicle course. Its index stays
 * still through north, with a tick every five degrees and named octants. */
static void dash_course(struct HudBox b,int right_pad){
 int heading=gps_panel_heading(),cx=b.x+(b.w-right_pad)/2;
 if(heading<0){
  call_text(b.x+8,b.y,b.w-16-right_pad,b.h,3,ui_tr("Heading"),C_MUTED);
  return;
 }
 int high=b.h>=78,face=high?5:b.h>=55?4:3;
 int span=b.w-24-right_pad,base=b.y+b.h/2+(high?6:2);
 char angle[20];gps_heading_degrees(angle,sizeof(angle),heading);
 int aw=width(angle,face);
 const char*dir=gps_cardinal_text(heading);
 int dw=width(dir,1);
 if(dash_sport_digits()&&sp_has_digits(angle)){
  int sf=high?1:0;
  int sw=sp_reading_width(angle,sf);
  int left=cx-(sw+6+dw)/2;
  if(sw+6+dw<=span&&sp_reading(left,b.y,sw+2,base-b.y-4,sf,angle,C_WHITE,-1)){
   dash_line(left+sw+6,b.y+2,dw+1,base-b.y-4,1,dir,dash_accent());
   goto course_ticks;
  }
 }
 int left=cx-(aw+6+dw)/2;
 dash_line(left,b.y,aw+2,base-b.y-4,face,angle,C_WHITE);
 dash_line(left+aw+6,b.y+2,dw+1,base-b.y-4,1,dir,dash_accent());
course_ticks:
 for(int d=heading/5*5-75;d<=heading+75;d+=5){
  int x=cx+(d-heading)*span/150,major=d%45==0;
  int len=major?9:d%15==0?6:3;
  int dist=x>cx?x-cx:cx-x;
  int ink=dist>span*2/5?6:major?15:11;
  round_rect(x,base,major?2:1,len,0,major?C_WHITE:C_MUTED,ink);
  if(major&&dist<span/2-8)
   box_text(x-11,base+9,23,14,0,gps_cardinal_text((d+360)%360),C_MUTED);
 }
 gps_triangle((cx-4)*8,(base-4)*8,(cx+4)*8,(base-4)*8,cx*8,(base+1)*8,dash_accent(),15);
 round_rect(cx-1,base,3,10,1,dash_accent(),15);
}
static int dash_gps_solar_ok(void){
 int dawn=-1,dusk=-1;
 return solar_theme_resolve(&dawn,&dusk)==SOLAR_OK;
}
static int dash_gps_fits(int h){return gps_display_fix()&&h>=196;}
static int dash_page_count(int card,int height,const struct ForecastPanelSnapshot*s){
 if(card==DASH_CARD_GPS)return gps_display_fix()&&!dash_gps_fits(height)?2:1;
 if(card==DASH_CARD_INTEL||card==DASH_CARD_TRIP||card==DASH_CARD_DYNAMICS)return 2;
 if(card!=DASH_CARD_WEATHER||s->state!=WX_PANEL_OK)return 1;
 int dest=s->has_dest&&dash_journey()&&s->dest_cond<=7;
 int rows=dash_hours(s,0)+dash_hours(s,3);
 return rows&&height<28+(height<120?21:25)*dash_readings(s)+(height<120?21:24)*dest+34*rows?2:1;
}
static void dash_fix_metrics(struct HudBox b,int y,int h,int right_pad){
 char accuracy[20]="--",sats[12]="",key[64];
 int dm=gps.fix?gps_accuracy_dm():-1,half=(b.w-12-right_pad)/2;
 if(dm>=0)gps_accuracy_text(accuracy,sizeof(accuracy),dm);
 append_int(sats,sizeof(sats),gps.sats);
 copystr(key,sizeof(key),ui_tr("Satellites: "));
 unsigned n=slen(key);while(n&&(key[n-1]==' '||key[n-1]==':'))key[--n]=0;
 if(y>b.y+4)dash_rule(b,y);
 dash_divider(b.x+6+half,y+6,h-12);
 dash_metric(b.x+6,y,half,h,ui_tr("Accuracy"),accuracy,dm>=0?gps_error_colour(dm):C_MUTED);
 dash_metric(b.x+6+half,y,half,h,key,sats,C_WHITE);
}
static void dash_coordinates(struct HudBox b,int y,int right_pad){
 char lat[28],lon[28],alt[24]="--";
 gps_coordinate_text(lat,sizeof(lat),gps.fix?gps.lat:car_lat(),'N','S');
 gps_coordinate_text(lon,sizeof(lon),gps.fix?gps.lon:car_lon(),'E','W');
 if(gps.fix&&gps.alt_valid)gps_altitude_text(alt,sizeof(alt),gps.alt_dm);
 if(y>b.y+4)dash_rule(b,y);
 struct HudBox pb=b;pb.w-=right_pad;
 int rh=(b.y+b.h-y-4)/3;
 dash_pair(pb,y,rh,ui_tr("Altitude"),alt,dash_accent());
 dash_pair(pb,y+rh,rh,ui_tr("Lat"),lat,C_WHITE);
 dash_pair(pb,y+2*rh,rh,ui_tr("Lon"),lon,C_WHITE);
}
#include "dashboard_deck.h"

static void dash_gps_widget(struct HudBox b,int page){
 /* Leave acquisition status to the corner. Show measured reception
  * and astronomical daylight here; drive stats live in Trip computer. */
 if(!gps_display_fix()){
  int solar=b.h>=110&&dash_gps_solar_ok();
  int h=solar?b.h/2:b.h;
  dash_fix_metrics(b,b.y,h,0);
  if(solar)dash_solar_strip(b,b.y+h,b.h-h,0);
  return;
 }
 int coordinates=dash_gps_fits(b.h);
 int right_pad=coordinates?0:8;
 int solar=!coordinates&&b.h>=166&&dash_gps_solar_ok();
 int quality=b.h>=(solar?166:106)&&gps_display_fix();
 if(page){
  int y=b.y+3;
  if(!quality){
   if(b.h>=108){dash_fix_metrics(b,y,40,right_pad);y+=40;}
   else{
    int dm=gps_accuracy_dm();char accuracy[20]="--",sats[12]="";
    if(dm>=0)gps_accuracy_text(accuracy,sizeof(accuracy),dm);
    append_int(sats,sizeof(sats),gps.sats);
    gps_signal_bars(b.x+13,y+6,1,gps.sats,dm);
    dash_line(b.x+28,y,40,22,1,sats,C_WHITE);
    dash_line(b.x+b.w-15-right_pad-width(accuracy,1),y,width(accuracy,1)+1,22,1,accuracy,dash_accent());
    y+=22;
   }
  }
  if(!solar&&b.y+b.h-y>=100&&dash_gps_solar_ok()){dash_solar_strip(b,y,34,right_pad);y+=34;}
  dash_coordinates(b,y,right_pad);return;
 }
 /* The instruments already name the road in Dashboard Only. */
 const char*road=gps_display_fix()&&!deck_view.only?hud_current_road_name():"";
 int foot=b.h>=160?40:b.h>=116?34:31;
 int head=*road?(b.h>=160?34:b.h>=116?24:21):0;
 if(head){
  call_text(b.x+10,b.y,b.w-20-right_pad,head,head>30?4:3,road,C_WHITE);
  dash_rule(b,b.y+head);
 }
 int y=b.y+b.h-(solar+quality)*foot-(coordinates?62:0);
 dash_course(hud_box(b.x,b.y+head,b.w,y-b.y-head),right_pad);
 if(quality){dash_fix_metrics(b,y,foot,right_pad);y+=foot;}
 if(solar)dash_solar_strip(b,y,foot,right_pad);
 if(coordinates)dash_coordinates(b,y,0);
}
static void dash_weather_widget(struct HudBox b,const struct ForecastPanelSnapshot*s,int page,int pages){
 int right_pad=pages>1?8:0;
 if(page){
  int both=dash_hours(s,0)&&dash_hours(s,3);
  int h=both?b.h/2:b.h;
  dash_forecast_row(b,b.y,h,s,dash_hours(s,0)?0:3,right_pad);
  if(both){dash_rule(b,b.y+h);dash_forecast_row(b,b.y+h,b.h-h,s,3,right_pad);}
  return;
 }
 int dest=s->has_dest&&dash_journey()&&s->dest_cond<=7;
 int slim=b.h<120;
 int readings=dash_readings(s),measure=readings?(slim?21:25):0;
 int dest_h=dest?(slim?21:24):0;
 int available=b.h-28-measure-dest_h;
 int rows=s->state==WX_PANEL_OK?dash_hours(s,0)+dash_hours(s,3):0;
 while(rows&&rows*34>available)rows--;
 int first=dash_hours(s,0)?0:3;
 int empty=!readings&&!rows&&!dest;
 int expanded=readings&&!rows&&b.h>=104+dest_h;
 if(expanded)measure=(b.h-dest_h)/2;
 int free_h=b.h-measure-dest_h;
 int head=rows?free_h/(rows+1):empty?b.h/2:free_h;
 if(rows&&head<28)head=28;
 if(rows&&head>48)head=48;
 const char*condition=s->cond<=7?wx_cond_label(s->cond):ui_tr("Weather");
 int avail=b.w-right_pad;
 if(s->has_age){
  char age[16]="";
  if(!s->age_min)appendstr(age,sizeof(age),"<");
  append_int(age,sizeof(age),s->age_min>=60?s->age_min/60:s->age_min?s->age_min:1);
  appendstr(age,sizeof(age),s->age_min>=60?"h":"m");
  int aw=width(age,0),cx=b.x+avail-aw-18,cy=b.y+head/2;
  u16 tint=s->aged?C_WARN:C_MUTED;
  round_rect(cx-6,cy-6,13,13,6,tint,5);
  round_rect(cx,cy-4,1,5,0,tint,15);round_rect(cx,cy,4,1,0,tint,15);
  dash_line(cx+9,b.y,aw+1,head,0,age,tint);
  avail-=aw+29;
 }
 int icon=s->cond<=7&&head>=36&&width(condition,1)<=avail-56;
 int face=dash_fit(condition,avail-20-36*icon,head>=48?5:head>=33?4:3);
 int tw=width(condition,face);
 if(icon&&head>=82){
  dash_weather_symbol(b.x+avail/2,b.y+head/2-15,lw_current_glyph(s->cond),1);
  call_text(b.x+10,b.y+head/2+10,avail-20,30,5,condition,C_WHITE);
 }else if(icon){
  int ix=b.x+(avail-tw-34)/2;
  dash_sky_glyph(ix+13,b.y+head/2,lw_current_glyph(s->cond));
  dash_line(ix+34,b.y,tw+1,head,face,condition,C_WHITE);
 }else call_text(b.x+8,b.y,avail-16,head,face,condition,C_WHITE);
 int y=b.y+head;
 if(readings){
  dash_rule(b,y);
  if(expanded){
   int count=s->has_wind+s->has_vis+s->has_pop;
   int w=(b.w-12)/count,x=b.x+6;
   for(int i=0;i<3;i++){
    if(!(i==0?s->has_pop:i==1?s->has_wind:s->has_vis))continue;
    char val[20]="";
    if(!i){append_int(val,sizeof(val),s->pop_pct);appendstr(val,sizeof(val),"%");}
    else if(i==1)wx_format_wind(val,sizeof(val),s->wind_kmh);
    else wx_format_vis(val,sizeof(val),s->vis_10m);
    if(x>b.x+6)dash_divider(x,y+9,measure-18);
    const char*key=!i?"Rain":i==1?(s->wind_is_gust?"Gusts":"Wind"):"Visibility";
    int inset=measure>=75?16:0;
    u16 tone=i==0&&s->pop_pct>=10?dash_accent():(i==1&&s->wind_kmh>=55)||(i==2&&s->vis_10m<100)?C_WARN:dash_accent();
    if(inset)wx_draw_micro_icon(x+w/2-4,y+measure/2-30,i,tone);
    dash_metric(x,y+inset,w,measure-inset,ui_tr(key),val,tone);
    x+=w;
   }
  }else dash_weather_strip(hud_box(b.x,y-26,b.w,50),s,right_pad);
  y+=measure;
 }
 if(dest){
  char temp[20]="";
  if(s->dest_has_temp)wx_format_temp_short(temp,sizeof(temp),s->dest_temp_dc,1);
  int tw=width(temp,0);
  dash_rule(b,y);dash_line(b.x+11,y,b.w-tw-44-right_pad,dest_h,1,ui_tr("Destination"),C_MUTED);
  lw_draw_icon(b.x+b.w-tw-30-right_pad,y+(dest_h-16)/2,s->dest_cond,16);
  dash_line(b.x+b.w-tw-10-right_pad,y,tw+1,dest_h,0,temp,C_WHITE);y+=dest_h;
 }
 for(int i=0;i<rows;i++){
  int rh=(b.y+b.h-y)/(rows-i);
  dash_rule(b,y);dash_forecast_row(b,y,rh,s,first+3*i,right_pad);y+=rh;
 }
 if(empty){
  const char*status=s->state==WX_PANEL_OFF?"Weather is off":
   s->state==WX_PANEL_EXPIRED?"Forecast expired":"No forecast synced";
  dash_rule(b,y);
  if(s->state==WX_PANEL_GPS){dash_fix_metrics(b,y,b.h-head,right_pad);return;}
  int help=b.h>=135;
  call_text(b.x+8,y,b.w-16,b.h-head-20*help,1,ui_tr(status),s->state==WX_PANEL_EXPIRED?C_WARN:C_MUTED);
  if(help)call_text(b.x+8,y+13,b.w-16,b.h-head-2,0,ui_tr(s->state==WX_PANEL_OFF?"Enable in ClioPlay Link":"Sync from Link to update"),dash_accent());
 }
}

enum { DASH_MAX_COLUMN=DASH_BALANCED-2*DASH_MARGIN };
struct DashViewKey {
 int side,theme,card,media,page,extra,transport,recent,timed;
 u32 content;
};
static struct {
 struct DashViewKey key;
 int valid,active,x,w,y,h,dir,widget,outgoing,step,outgoing_recent;
 u32 at,ms;
 u16 previous[DASH_MAX_COLUMN*DASH_BODY_H];
} dash_slide;

#include "dashboard_dynamics.h"
static void dash_widget(struct HudBox body,int card,const struct ForecastPanelSnapshot*wx,u32 now,int dot_cy8){
 int pages=dash_page_count(card,body.h,wx);
 int page=pages>1?dash_pages[card]:0;
 if(card==DASH_CARD_WEATHER)dash_weather_widget(body,wx,page,pages);
 else if(card==DASH_CARD_GPS)dash_gps_widget(body,page);
 else if(card==DASH_CARD_NAV){
  if(dash_journey())dash_card_journey(body);
  else dash_card_go(body,now);
 }
 else if(card==DASH_CARD_INTEL)dash_card_intel(body,page,pages,now);
 else if(card==DASH_CARD_DYNAMICS)dash_dynamics(body,page,pages,now);
 else if(card==DASH_CARD_TRIP)dash_card_trip(body,page,pages);
 else if(card==DASH_CARD_NEARBY)dash_card_nearby(body,now);
 else{
  int leaving=dash_slide.active&&dash_slide.widget&&dash_slide.outgoing==DASH_CARD_PHONE;
  dash_card_phone(body,now,leaving?dash_slide.outgoing_recent:dash_phone_recent());
 }
 if(pages>1){
  int q=256;
  if(dash_slide.active&&!dash_slide.widget&&dash_slide.key.card==card&&dash_slide.y<H-DASH_MARGIN-dash_stack.media)
   q=frame_ease(now-dash_slide.at,dash_slide.ms);
  int offset=hud_lerp(page?0:64,page?64:0,q);
  int cx8=(body.x+body.w-6)*8+4,top8=dot_cy8-32;
  for(int i=0;i<2;i++)gps_ring(cx8,top8+i*64,14,0,C_MUTED,7);
  gps_ring(cx8,top8+offset,14,0,dash_accent(),15);
 }
}
/* 4x4 supersampled capsule (half_bar=0 draws a smooth circle) with zero seam overlap. */
static void dash_aa_capsule(int cx8,int cy8,int half_bar8,int rad8,u16 col,int alpha){
 int x0=(cx8-half_bar8-rad8-7)>>3,x1=(cx8+half_bar8+rad8+7)>>3;
 int y0=(cy8-rad8-7)>>3,y1=(cy8+rad8+7)>>3;
 int r2=rad8*rad8;
 for(int py=y0;py<=y1;py++){
  if(py<clip_y||py>=clip_bottom)continue;
  for(int px=x0;px<=x1;px++){
   if(px<clip_x||px>=clip_right)continue;
   int hits=0;
   for(int sy=1;sy<=7;sy+=2){
    int dy=(py*8+sy)-cy8,dy2=dy*dy;
    for(int sx=1;sx<=7;sx+=2){
     int dx=(px*8+sx)-cx8;
     if(dx<0)dx=-dx;
     dx-=half_bar8;if(dx<0)dx=0;
     if(dx*dx+dy2<=r2)hits++;
    }
   }
   if(hits)blend_pixel(px,py,col,(alpha*hits+8)>>4);
  }
 }
}
/* One circular marker per widget. Crossfade radii without stretching the
 * selected dot, and keep it stationary while switching tabs within a card. */
static void dash_draw_deck_dots(struct HudBox glass,int card,u32 now){
 int list[DASH_CARD_COUNT],n=dash_dock_list(list);
 if(n<=1)return;
 int sliding=dash_slide.active&&dash_slide.widget&&dash_slide.key.card==card;
 int q=sliding?frame_ease(now-dash_slide.at,dash_slide.ms):256;
 int cx=glass.x+glass.w/2-(n-1)*5,cy8=(glass.y+glass.h-6)*8+4;
 for(int i=0;i<n;i++){
  int a=list[i]==card?q:sliding&&list[i]==dash_slide.outgoing?256-q:0;
  int light=(a+8)>>4;
  int x8=(cx+10*i)*8+4;
  if(light)gps_ring(x8,cy8,32,0,dash_accent(),(light*3+8)>>4);
  gps_ring(x8,cy8,12+(a*11+128)/256,0,hud_mix16(C_MUTED,dash_accent(),light),7+light/2);
 }
}
struct DashPanels {struct HudBox widget,media;};
static struct DashPanels dash_panels(struct HudBox body,int mh){
 struct DashPanels p={body,hud_box(body.x,body.y+body.h-mh,body.w,mh)};
 p.widget.h-=dash_media_space(mh);
 return p;
}
/* Animate the bounds of the glass, never the typography. Measure each
 * incoming page at its settled width and height, including ETA and player.
 * Keep the outer edge and the top of the moving glass as its anchors. */
static struct HudBox dash_content_box(struct HudBox b){
 if(dash_resizing_column())return b;
 int w=dash_column_width()-2*DASH_MARGIN;
 if(!pref.map_right)b.x+=b.w-w;
 b.w=w;
 return b;
}
static struct HudBox dash_widget_content(struct HudBox b,int dots){
 b=dash_content_box(b);
 b.h=DASH_BODY_H-(dash_stack.route?DASH_JOURNEY_H:0)-dash_media_space(dash_stack.target)-dots;
 return b;
}
#include "dashboard_suggest.h"
static int dash_call_ink(u32 now);
static void dash_draw_side_card(struct HudBox body,u32 now){
 int card=dash_active_card();
 if(dash_phone_overlay()){
  /* Let the player retract and grow the phone surface in the same frame.
   * Keep the call content anchored to its final layout during the reveal. */
  struct HudBox reveal=body;
  if(!freecam_returning())reveal.h-=dash_media_space(dash_stack.media);
  dash_card_glass(reveal,0,AP_HUD);
  int bottom=clip_bottom;
  if(clip_bottom>reveal.y+reveal.h-3)clip_bottom=reveal.y+reveal.h-3;
  int ink=hud_ink_alpha;
  hud_ink_alpha=(ink*dash_call_ink(now)+8)/16;
  if(hud_ink_alpha)dash_card_phone(dash_content_box(body),now,0);
  hud_ink_alpha=ink;clip_bottom=bottom;return;
 }
 struct DashPanels p=dash_panels(body,dash_stack.media);
 int top=clip_y,bottom=clip_bottom,left=clip_x,right=clip_right;
 /* Frost both cards before drawing the controls. The blur extends
  * across the gap, so a moving meter must never tint the widget rim. */
 int media=p.media.h>3;
 if(media)dash_card_glass(p.media,0,AP_HUD);
 body=p.widget;
 struct HudBox glass=body;
 if(!media)glass.h+=dash_media_space(dash_stack.media);
 dash_card_glass(glass,0,AP_HUD);
 if(media&&dash_stack.target&&dash_player_visible()){
  struct HudBox content=dash_content_box(p.media);
  content.h=dash_stack.target;
  if(clip_bottom>p.media.y+p.media.h-2)clip_bottom=p.media.y+p.media.h-2;
  dash_card_media(content,now);
  clip_bottom=bottom;
 }
 struct ForecastPanelSnapshot wx=dash_weather(now);
 int sug_live=dash_suggest_visible();
 int sug_trans=dash_sug.trans_active&&!freecam_transition_active();
 int dots=dash_dock_count()>1?DASH_DOTS_H:0;
 struct HudBox sug_box=dash_widget_content(body,0);
 if(clip_x<body.x+3)clip_x=body.x+3;
 if(clip_right>body.x+body.w-3)clip_right=body.x+body.w-3;
 if(clip_y<body.y+2)clip_y=body.y+2;
 if(clip_bottom>body.y+body.h-2)clip_bottom=body.y+body.h-2;
 if(sug_live&&!sug_trans){
  dash_card_suggestion(sug_box,now);
  clip_x=left;clip_right=right;clip_y=top;clip_bottom=bottom;
  return;
 }
 int dot_cy8=(glass.y*2+glass.h)*4;
 if(sug_trans){
  int q=frame_ease(now-dash_sug.trans_at,dash_sug.trans_ms);
  int saved_a=hud_ink_alpha;
  struct HudBox wbox=dash_widget_content(body,dots);
  if(sug_live&&dash_sug.trans_entering){
   int wa=((256-q)*saved_a+128)>>8,sa=(q*saved_a+128)>>8;
   if(wa>0){
    hud_ink_alpha=wa;
    int dy=(q*10+128)>>8;
    struct HudBox wb=wbox;wb.y+=dy;
    dash_widget(wb,card,&wx,now,dot_cy8+dy*8);
   }
   if(sa>0){
    hud_ink_alpha=sa;
    struct HudBox sb=sug_box;sb.y-=((256-q)*10+128)>>8;
    dash_card_suggestion(sb,now);
   }
   hud_ink_alpha=saved_a;
   clip_x=left;clip_right=right;clip_y=top;clip_bottom=bottom;
   if(dots&&wa>0){hud_ink_alpha=wa;dash_draw_deck_dots(glass,card,now);hud_ink_alpha=saved_a;}
   return;
  }
  if(!sug_live&&!dash_sug.trans_entering){
   int sa=((256-q)*saved_a+128)>>8,wa=(q*saved_a+128)>>8;
   if(sa>0){
    hud_ink_alpha=sa;
    struct HudBox sb=sug_box;sb.y-=(q*10+128)>>8;
    dash_card_suggestion_departing(sb,now);
   }
   if(wa>0){
    hud_ink_alpha=wa;
    int dy=((256-q)*10+128)>>8;
    struct HudBox wb=wbox;wb.y+=dy;
    dash_widget(wb,card,&wx,now,dot_cy8+dy*8);
   }
   hud_ink_alpha=saved_a;
   clip_x=left;clip_right=right;clip_y=top;clip_bottom=bottom;
   if(dots&&wa>0){hud_ink_alpha=wa;dash_draw_deck_dots(glass,card,now);hud_ink_alpha=saved_a;}
   return;
  }
 }
 body.h-=dots;
 if(clip_bottom>body.y+body.h-2)clip_bottom=body.y+body.h-2;
 body=dash_widget_content(body,dots);
 if(dash_slide.active&&dash_slide.widget&&card==dash_slide.key.card&&!freecam_transition_active()){
  int span=body.w+DASH_GAP,q=frame_ease(now-dash_slide.at,dash_slide.ms);
  struct HudBox old=body;
  old.x-=dash_slide.dir*((span*q+128)>>8);
  body.x=old.x+dash_slide.dir*span;
  if(q<256)dash_widget(old,dash_slide.outgoing,&wx,now,dot_cy8);
  if(q>0)dash_widget(body,card,&wx,now,dot_cy8);
 }else dash_widget(body,card,&wx,now,dot_cy8);
 clip_x=left;clip_right=right;clip_y=top;clip_bottom=bottom;
 if(dots)dash_draw_deck_dots(glass,card,now);
}
