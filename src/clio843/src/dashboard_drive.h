/* The lower row anchors guidance. Only shared alerts span both halves. */
static int dash_has_camera(void){
 int kind=dash_card(HC_ROAD)->kind;
 return kind&&kind!=HUD_ROAD_SIGNBOARD;
}
static int dash_alert_height(void){
 const struct HudCard*road=dash_card(HC_ROAD);
 int single=!road->kind||(road->kind==HUD_ROAD_SIGNBOARD&&(!road->title[0]||
  (!dash_card(HC_TURN_NEXT)->box.a&&lg_inline(road,W-iabs32(dash_motion.side)-3*DASH_MARGIN))));
 if(single&&dash_card(HC_TURN_NEXT)->kind!=MAN_ROUNDABOUT)return 31;
 return dash_motion.side&&lg_hud_to?DASH_ALERT_COMPACT_H:DASH_ALERT_H;
}
static struct HudBox dash_drive_box(int x,int w,int pad){
 return hud_box(x+DASH_MARGIN+pad,DASH_PILL_Y-pad,w-2*(DASH_MARGIN+pad),DASH_PILL_H);
}
static struct HudBox dash_half(struct HudBox b,int right){
 int half=b.w/2;
 if(right){b.x+=half;b.w-=half;}else b.w=half;
 return b;
}
/* Lay out the driving row from the map edge inward. Reflect only the
 * rectangles, never the road artwork, turn direction or lane order. */
static struct HudBox dash_slot(struct HudBox base,struct HudBox slot){
 if(pref.map_right)slot.x=base.x+base.w-(slot.x-base.x)-slot.w;
 return slot;
}
static int dash_label_blocked(int x0,int y0,int x1,int y1){
 (void)x0;(void)x1;
 if(!dash_label_margin())return 0;
 int bottom=DASH_PILL_Y-DASH_MARGIN;
 if(y1>=bottom-3)return 1;
 if(y0<dash_label_top(dash_motion.side))return 1;
 int stacked=dash_guidance_stacked(dash_motion.side),gap=stacked?4:DASH_GAP,lg_gap=stacked?4:LG_HUD_GAP;
 if(dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD&&y1>=bottom-gap-dash_alert_height()-3-(lg_hud_to?LG_HUD_H+lg_gap:0))return 1;
 if(lg_hud_to&&y1>=bottom-lg_gap-LG_HUD_H-
    ((dash_has_camera()||dash_card(HC_TURN_NEXT)->box.a)?dash_alert_height()+gap:0)-3)return 1;
 return dash_card(HC_TURN)->box.a&&(dash_card(HC_TURN_NEXT)->box.a||dash_has_camera())&&
   y1>=bottom-gap-dash_alert_height()-3;
}
static struct HudBox dash_sign_box(struct HudBox base,int paired){
 struct HudBox plate=base;
 if(paired)plate.w=(base.w-DASH_GAP)/2;
 int gap=dash_motion.side&&lg_hud_to?4:DASH_GAP;
 plate.h=dash_alert_height();plate.y-=gap+plate.h;
 return plate;
}
static void dash_sign(struct HudBox b,const struct HudCard*c){
 lg_draw_signboard_glass(b,c);
 lg_draw_signboard_content(b,c,(b.h-c->box.h)/2);
}
#include "speed_gauge.h"
static void dash_manoeuvre(struct HudBox b,const struct HudCard*t,int next){
 int single=next&&t->kind!=MAN_ROUNDABOUT;
 int small=single||(b.w<115&&t->kind!=MAN_ROUNDABOUT);
 int cy=b.y+b.h/2,icon=small?31:43;
 const char*primary=t->title;
 char distance[48]="";
 if(next&&nav_next_m>=70u){
  append_nav_distance(distance,sizeof(distance),nav_next_m);
  if(width(primary,1)>b.w-icon-8)primary=distance;
 }
 int x=b.x+icon,room=b.w-icon-9;
 int reading=dash_sport_digits()&&sp_has_digits(primary);
 int single_face=single?dash_fit(primary,room,3):0;
 if(single){
  int text=width(primary,single_face);
  if(reading){
   int span=sp_reading_width(primary,0);
   if(span>room)span=sp_reading_width(primary,-1);
   if(span<=room)text=span;
  }
  if(text>room)text=room;
  x=b.x+(b.w-text+icon)/2;room=text;
 }
 if(small)hud_draw_turn_small(x-15,cy,t);
 else hud_draw_turn(x-21,cy,t);
 if(single){
  if(!reading||!sp_reading(x,b.y,room,b.h,0,primary,C_WHITE,-1))
   dash_line(x,b.y,room,b.h,single_face,primary,C_WHITE);
  return;
 }
 int face=dash_fit(primary,room,next?1:4);
 if(!reading||!sp_reading(x,cy-21,room,24,0,primary,next?C_MUTED:dash_accent(),-1))
  dash_line(x,cy-21,room,24,face,primary,next?C_MUTED:dash_accent());
 dash_line(x,cy+3,room,16,0,t->detail,C_WHITE);
}
static void dash_camera(struct HudBox b,const struct HudCard*c,u32 now){
 int wide=b.w>170,cy=b.y+b.h/2-2;
 int zone=c->flags&1;
 int reading=dash_sport_digits()&&sp_has_digits(c->badge);
 u16 tone=(c->flags&2)?dash_red():zone?dash_accent():C_WARN;
 int x=b.x+10;
 hud_draw_camera_icon(x,cy-7,c->kind,c->flags&2,tone);
 x+=21;
 int w=b.x+b.w-x-9;
 if(zone){
  /* The average, remaining distance and progress belong to this section
   * alone. Keep the instantaneous road speed independent of the average. */
  if(wide&&c->detail[0]){
   int dw=width(c->detail,0)+4;
   if(dw>w/2)dw=w/2;
   call_text(x+w-dw,b.y,dw,b.h-5,0,c->detail,C_MUTED);
   w-=dw+5;
  }
  if(!dash_sport_digits()||!sp_has_digits(c->title)||!sp_reading(x,cy-19,w,22,wide?0:-1,c->title,tone,0))
   call_text(x,cy-19,w,22,wide?3:1,c->title,tone);
  if(!reading||!sp_reading(x,cy+2,w,15,-1,c->badge,C_WHITE,0))
   call_text(x,cy+2,w,15,0,c->badge,C_WHITE);
 }else if(wide){
  int bw=width(c->badge,3);
  if(reading){
   int sw=sp_reading_width(c->badge,0);
   if(sw<=w/2)bw=sw;
  }
  if(bw>w/2)bw=w/2;
  if(!reading||!sp_reading(x+w-bw,b.y,bw,b.h-4,0,c->badge,tone,1))
   dash_line(x+w-bw,b.y,bw,b.h-4,dash_fit(c->badge,bw,3),c->badge,tone);
  w-=bw+6;
  dash_line(x,cy-(c->detail[0]?18:10),w,20,dash_fit(c->title,w,3),c->title,C_WHITE);
  dash_line(x,cy+1,w,16,0,c->detail,C_MUTED);
 }else{
  const char*limit=(c->flags&1)||!c->detail[0]?c->title:c->detail;
  if(!reading||!sp_reading(x,cy-18,w,20,0,c->badge,tone,-1))
   dash_line(x,cy-18,w,20,dash_fit(c->badge,w,3),c->badge,tone);
  dash_line(x,cy+1,w,16,0,limit,C_WHITE);
 }
 if(hud_camera_bar.valid){
  int length=b.w-20,y=b.y+b.h-6;
  int filled=(int)((hud_camera_bar_fraction(now)*(u32)length+32768u)>>16);
  round_rect(b.x+10,y,length,3,1,C_BORDER,10);
  round_rect(b.x+10+(ui_language_rtl()?length-filled:0),y,filled,3,1,tone,15);
 }
}
static void dash_alert_row(struct HudBox base,const struct HudCard*road,const struct HudCard*next,u32 now){
 int q=hud_pose(&hud_tween[HC_ROAD],now).a;
 int a=hud_pose(&hud_tween[HC_TURN_NEXT],now).a;
 const struct HudCard*rc=road->kind&&road->kind!=HUD_ROAD_SIGNBOARD?road:
  /* A street name reuses the road channel at full opacity. Only a
   * genuinely disappearing box can carry a departing camera. */
  (q&&!road->box.a&&hud_tween[HC_ROAD].previous.kind&&hud_tween[HC_ROAD].previous.kind!=HUD_ROAD_SIGNBOARD?&hud_tween[HC_ROAD].previous:0);
 const struct HudCard*nc=next->box.a?next:
  (a&&hud_tween[HC_TURN_NEXT].previous.box.a?&hud_tween[HC_TURN_NEXT].previous:0);
 int cam=rc!=0&&q>0,then=nc!=0&&a>0;
 if(!cam&&!then)return;
 /* In Dashboard Only, finish clearing the alert pill in the first half of
  * its tween so the speed widget expands cleanly into the freed space. */
 int deck_t=deck_fraction(now);
 if(deck_t>128){
  q=q>128?(q-128)*2:0;
  a=a>128?(a-128)*2:0;
  cam=rc!=0&&q>0;then=nc!=0&&a>0;
  if(!cam&&!then)return;
 }
 int gap=dash_motion.side&&lg_hud_to?4:DASH_GAP;
 struct HudBox b=base;
 /* Leave the road behind the car visible when there is just one turn.
  * The instrument-only layout has a full-width footer to align with. */
 if(!cam&&then){
  struct HudBox half=dash_half(base,!pref.map_right);
  b.x=hud_lerp(half.x,base.x,deck_t);
  b.w=hud_lerp(half.w,base.w,deck_t);
 }
 int tall=cam||(then&&nc->kind==MAN_ROUNDABOUT);
 b.h=tall?(dash_motion.side&&lg_hud_to?DASH_ALERT_COMPACT_H:DASH_ALERT_H):31;
 b.y-=gap+b.h;
 int alpha=cam?q:0;if(then&&a>alpha)alpha=a;
 b.a=alpha;b.y+=(256-alpha)*gap/256;
 dash_glass(b,cam?hud_camera_red(now):0);
 int ink=hud_ink_alpha;hud_ink_alpha=(alpha+8)>>4;
 if(cam&&then)dash_divider(b.x+b.w/2,b.y+7,b.h-14);
 if(cam){hud_ink_alpha=(q+8)>>4;dash_camera(then?dash_half(b,pref.map_right):b,rc,now);}
 if(then){hud_ink_alpha=(a+8)>>4;dash_manoeuvre(cam?dash_half(b,!pref.map_right):b,nc,1);}
 hud_ink_alpha=ink;
}
