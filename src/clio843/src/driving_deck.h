/* The road column has one job in either layout. The right/left widget
 * column keeps all input focus and never has to page a second selection. */
#include "cluster_digits.h"
static int deck_digits(int x,int cy,const char*text,int room,int h,u16 colour){
 int n=slen(text),face=5,slots=n<3?3:n;
 while(face&&(cluster_glyphs[face*10].h>h||cluster_glyphs[face*10].w*slots>room))face--;
 /* Keep the same face through 99 → 100. Tighten only the side
  * bearings of three-digit readings to clear the unit column. */
 int cell=cluster_glyphs[face*10].w;
 int advance=cell-(n==3?cell/10:0);
 int x0=x+(room-n*cell)/2;
 for(int i=0;i<n;i++){
  if(text[i]<'0'||text[i]>'9')continue;
  const struct CpGlyph*g=&cluster_glyphs[face*10+text[i]-'0'];
  for(int y=0;y<g->h;y++)for(int x=0;x<g->w;x++){
   int k=y*g->w+x;
   int a=(cluster_masks[g->off+k/2]>>((k&1)*4))&15;
   if(a)blend_pixel(x0+i*advance+x,cy-g->h/2+y,colour,a);
  }
 }
 return x0+(n-1)*advance+cell;
}
/* Fixed primary readout. The warning row spends the space normally used by
 * the gauge. Only lane arrows need a third level, using the ETA margin. */
static int deck_header_height(u32 now){
 return DASH_TOP_H+hud_lerp(dash_stack.road_extra,0,lg_hud_alpha_raw(now));
}
/* Destination and current road are both place names. A finish flag is
 * legible at this size and avoids another translated caption. */
static void deck_destination(int x,int y,int w,int h,const char*name,int face){
 int rtl=ui_language_rtl(),space=w-36;
 face=dash_fit(name,space,face);
 int tw=width(name,face);if(tw>space)tw=space;
 int start=x+(w-tw-19)/2;
 int fx=start+(rtl?tw+6:0),fy=y+h/2-6;
 u16 tint=dash_accent();
 round_rect(fx,fy,2,13,1,tint,15);
 round_rect(fx+2,fy,10,8,1,tint,4);
 for(int i=0;i<3;i++)for(int j=0;j<3;j++)if(!((i+j)&1))
  round_rect(fx+2+i*3,fy+j*3,3,3,0,tint,14);
 box_text(start+(rtl?0:19),y,tw,h,face,name,face>1?C_WHITE:C_MUTED);
}
static void deck_heading(struct HudBox top,u32 now){
 int ink=hud_ink_alpha;
 const struct DashItem*i=&dash_corner.item;
 int guidance=dash_guidance(dash_card(HC_STATUS))&&!dash_notice_blocked()&&modal==MOD_NONE;
 struct HudBox pose=dash_notice_pose(i,now);
 int a=i->key&&!guidance?pose.a:0;
 const struct TripTarget*stop=dash_journey()?trip_current():0;
 const char*dest=stop&&stop->name[0]?place_display_name(stop->name):"";
 const char*street=gps_display_fix()?hud_current_road_name():"";
 int two=top.h>=60&&*street;
 int alpha=ink*top.a/256;
 int primary=two?hud_lerp(36,top.h-pose.h,a):top.h;
 struct HudBox slot=top;
 if(two){slot.y+=primary;slot.h-=primary;}
 int x=top.x,w=top.w,y=top.y,h=top.h;
 dash_glass(top,0);
 if(guidance){
  int fade=hud_status_pose(now).a;
  alpha=alpha*(256-fade)/256;
 }
 /* The street keeps its centre. Each notice takes the destination's
  * place, with separate halves of the handoff to avoid double ink. */
 int fade=a<128?a*2:256;
 slot.a=a<128?0:a*2-256;
 hud_ink_alpha=alpha*(256-fade)/256;
 if(*street||*dest){
  if(two&&*dest&&!streq(street,dest)&&hud_ink_alpha)
   deck_destination(x,slot.y-fade/48,w,slot.h,dest,1);
  if(two)hud_ink_alpha=alpha;
  if(*street){
   int shift=0,opacity=16;
   const struct HudTween*name=&hud_tween[HC_ROAD_NAME];
   if(name->target.box.a&&streq(name->target.title,street)){
    const struct HudCard*label=hud_ink_card(name,now,&opacity,&shift);
    if(label->title[0])street=label->title;
   }
   hud_ink_alpha=hud_ink_alpha*opacity/16;
   call_text(x+9,y+shift+(two?2:0),w-18,primary,4,street,C_WHITE);
  }else deck_destination(x,y,w,h,dest,4);
 }else if(dash_active_card()==DASH_CARD_TRIP&&!dash_pages[DASH_CARD_TRIP]){
  char alt[24]="--",moving[24]="";
  if(gps.fix&&gps.alt_valid)gps_altitude_text(alt,sizeof(alt),gps.alt_dm);
  ts_format_duration(moving,sizeof(moving),ts_live.cur.moving_s);
  dash_metric(x,y,w/2,h,ui_tr("Altitude"),alt,C_WHITE);
  dash_metric(x+w/2,y,w-w/2,h,ui_tr("Moving"),moving,C_WHITE);
  dash_divider(x+w/2,y+8,h-16);
 }else{
  char avg[24]="",mx[24]="";
  ts_format_speed(avg,sizeof(avg),ts_live.cur.avg_mph10);
  ts_format_speed(mx,sizeof(mx),ts_live.cur.max_mph10);
  dash_metric(x,y,w/2,h,ui_tr("Avg speed"),avg,C_WHITE);
  dash_metric(x+w/2,y,w-w/2,h,ui_tr("Max speed"),mx,C_WHITE);
  dash_divider(x+w/2,y+8,h-16);
 }
 if(a){
  hud_ink_alpha=alpha;
  dash_paint_notices(now,0,0,slot.w,0,&slot);
 }
 hud_ink_alpha=ink;
}
static void deck_instruments(int x,int w,int q,u32 now){
 if(q<=0)return;
 const struct HudCard*turn=dash_card(HC_TURN),*road=dash_card(HC_ROAD),*next=dash_card(HC_TURN_NEXT);
 int sign=road->kind==HUD_ROAD_SIGNBOARD;
 int cam_a=0,next_a=0;
 const struct HudCard*rc=0,*nc=0;
 if(turn->box.a&&!sign){
  int qa=hud_pose(&hud_tween[HC_ROAD],now).a;
  rc=road->kind&&road->kind!=HUD_ROAD_SIGNBOARD?road:
   (qa&&!road->box.a&&hud_tween[HC_ROAD].previous.kind&&
    hud_tween[HC_ROAD].previous.kind!=HUD_ROAD_SIGNBOARD?&hud_tween[HC_ROAD].previous:0);
  if(rc)cam_a=qa;
 }
 if(turn->box.a){
  int na=hud_pose(&hud_tween[HC_TURN_NEXT],now).a;
  nc=next->box.a?next:
   (na&&hud_tween[HC_TURN_NEXT].previous.box.a?&hud_tween[HC_TURN_NEXT].previous:0);
  if(nc)next_a=na;
 }
 int raw_a=sign?256:(cam_a>next_a?cam_a:next_a);
 /* Hand space smoothly between the alert row and the speed card: the alert
  * clears in the upper half of raw_a while the speed card expands below 160. */
 int alert_t=raw_a>=160?256:raw_a*256/160;
 int alert_h=sign?dash_alert_height():
  ((cam_a||(nc&&nc->kind==MAN_ROUNDABOUT))?(lg_hud_to?DASH_ALERT_COMPACT_H:DASH_ALERT_H):31);
 int lanes=lg_hud_alpha_raw(now);
 int lower=DASH_PILL_Y-DASH_GAP-hud_lerp(0,LG_HUD_H+4,lanes);
 int bottom=lower-(alert_t?hud_lerp(0,alert_h+(lg_hud_to?4:DASH_GAP),alert_t):0);
 int pushed=hud_lerp(8,0,q);
 struct HudBox top=hud_box(x,DASH_MARGIN+pushed,w,deck_header_height(now));
 top.a=q;
 deck_heading(top,now);
 int start=top.y+top.h+DASH_GAP;
 struct HudBox b=hud_box(x,start,w,bottom+pushed-start);
 const struct HudCard*s=dash_card(HC_SPEED);
 int ink=hud_ink_alpha,red=hud_speed_red(now);
 b.a=q;dash_glass(b,red);
 hud_ink_alpha=(ink*q+128)/256;
 /* Reserve one stable band for a speed scale, a second turn, or a
  * sign and warning. Numeric changes never change the type size. */
 int available=lower+pushed-start-DASH_ALERT_H-DASH_GAP;
 int cy=start+available/2;
 int live=s->box.a&&gps_display_fix();
 int r=available>=94?32:28;
 int lx=x+w-r-14,room=lx-r-x-46;
 if(!live){
  box_text(x,b.y+b.h/2-15,w-44,31,6,"--",C_MUTED);
  box_text(x+w/2+6,b.y+b.h/2-8,42,16,1,speed_unit(),C_MUTED);
 }else{
  u16 speed=hud_mix16(C_WHITE,dash_red(),(red+8)/16);
  int save=hud_ink_alpha;
  hud_ink_alpha=save*(208+hud_ease(now-dial.at,180)*48/256)/256;
  int end=dash_sport_digits()
   ?sp_speed_digits(x+5,cy,s->title,room,available-14,4,speed)
   :deck_digits(x+5,cy,s->title,room,available-14,speed);
  hud_ink_alpha=save;
  speed_roundel(lx,cy,r,s,now);
  /* Centre the caption in the clear space but keep it beside the
   * reading even when only a single digit is visible. */
  int unit=(end+lx-r-40)/2;
  if(unit>end+6)unit=end+6;
  speed_caption(unit,cy,40,1);
  int ob=clip_bottom;
  if(clip_bottom>b.y+b.h-2)clip_bottom=b.y+b.h-2;
  if(alert_t<128){
   int scale_a=(128-alert_t)*2;
   hud_ink_alpha=(save*scale_a+128)>>8;
   if(hud_ink_alpha){
    if(dial.drop&&!dash_has_camera())speed_reduction(lx,cy+r+10,x+w-6,now);
    speed_scale(x+21,b.y+b.h-30,w-42,1,now);
   }
  }else if(b.y+b.h-cy-r>=17){
   int scale_a=(alert_t-128)*2;
   hud_ink_alpha=(save*scale_a+128)>>8;
   if(hud_ink_alpha)speed_scale(x+20,b.y+b.h-8,w-40,0,now);
  }
  clip_bottom=ob;hud_ink_alpha=save;
 }
 hud_ink_alpha=ink;
}
static void deck_footer(struct HudBox b,const struct HudCard*t,const struct HudCard*road,u32 now,int q){
 int ink=hud_ink_alpha;b.a=q;dash_glass(b,0);hud_ink_alpha=(ink*q+128)/256;
 if(t->box.a){
  hud_draw_turn(b.x+28,b.y+b.h/2,t);
  int face=dash_fit(t->title,b.w/2-16,5);
  int dist=width(t->title,face);
  if(dash_sport_digits()&&sp_has_digits(t->title)){
   int sf=1;
   if(sp_reading_width(t->title,sf)>b.w/2-16)sf=0;
   int sw=sp_reading_width(t->title,sf);
   if(sw<=b.w/2-14&&sp_reading(b.x+55,b.y,sw+2,b.h,sf,t->title,dash_accent(),-1))dist=sw;
   else dash_line(b.x+55,b.y,dist+2,b.h,face,t->title,dash_accent());
  }else dash_line(b.x+55,b.y,dist+2,b.h,face,t->title,dash_accent());
  call_text(b.x+dist+62,b.y,b.w-dist-69,b.h,3,t->detail,C_WHITE);
 }else if(dash_has_camera())dash_camera(b,road,now);
 else if(dash_active_card()==DASH_CARD_TRIP&&!dash_pages[DASH_CARD_TRIP]){
  dash_course(b,0);
 }else{
  char dist[24]="",dur[24]="";
  append_miles_hud(dist,sizeof(dist),ts_live.cur.dist_m);
  ts_format_duration(dur,sizeof(dur),ts_live.cur.dur_s);
  dash_metric(b.x,b.y,b.w/2,b.h,ui_tr("Distance"),dist,C_WHITE);
  dash_metric(b.x+b.w/2,b.y,b.w/2,b.h,ui_tr("Duration"),dur,C_WHITE);
  dash_divider(b.x+b.w/2,b.y+8,b.h-16);
 }
 hud_ink_alpha=ink;
}
static void deck_surface(int x,int mw,int expand,u32 now,int tilt){
 int inset=hud_lerp(DASH_MARGIN,0,expand);
 int cluster=deck_fraction(now);
 /* Trips already retained the outgoing glass. Composing a second
  * copy against the wider map would double every digit. */
 if(rp_active)cluster=deck_view.only&&tilt>160?(tilt-160)*125/96:0;
 else if(tilt<256)cluster=tilt>160?hud_lerp(0,cluster,(tilt-160)*256/96):0;
 else if(expand>0)cluster=0;
 /* Only the layout transition owns the map frame. Warnings and guidance
  * sit over the live road without changing the crop or the corner radii. */
 struct HudBox map=hud_box(x+inset,inset,mw-2*inset,H-2*inset);
 map_window.box=map;map_window.radius=hud_lerp(10,0,expand);
 map_window.open=cluster<125?256-cluster*256/125:0;
 dash_bay_surface(W,0,256);
 /* A stationary map can still change behind the glass during a dissolve. */
 hud_glass_bay_sig^=((u32)map_window.open<<20)^((u32)map.x<<10)^(u32)map.w;
 map_window.open=0;
 if(!rp_active&&cluster>118){
  int area=tilt==256?mw:W-dash_column_width()+DASH_MARGIN;
  int start=tilt==256?x:pref.map_right?W-area:0;
  deck_instruments(start+DASH_MARGIN,area-2*DASH_MARGIN,(cluster-118)*256/138,now);
 }
}
