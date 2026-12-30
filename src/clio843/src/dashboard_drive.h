/* One baseline for both sides of the map. The second row is always the
 * width of the first, even when only a camera or a follow-up turn exists. */
enum { DASH_ALERT_H=44, DASH_ALERT_COMPACT_H=40 };
static int dash_has_camera(void){
 int kind=dash_card(HC_ROAD)->kind;
 return kind&&kind!=HUD_ROAD_SIGNBOARD;
}
static int dash_alert_height(void){
 const struct HudCard*road=dash_card(HC_ROAD);
 int single=!road->kind||(road->kind==HUD_ROAD_SIGNBOARD&&(!road->title[0]||
  (!dash_card(HC_TURN_NEXT)->box.a&&lg_inline(road,W-dash_motion.side-2*DASH_MARGIN))));
 if(single&&dash_card(HC_TURN_NEXT)->kind!=MAN_ROUNDABOUT)return 31;
 return dash_motion.side&&lg_hud_to?DASH_ALERT_COMPACT_H:DASH_ALERT_H;
}
static struct HudBox dash_drive_box(int x,int w){
 return hud_box(x+DASH_MARGIN,DASH_PILL_Y,w-2*DASH_MARGIN,DASH_PILL_H);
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
 if(y1>=DASH_PILL_Y-3)return 1;
 if(y0<dash_label_top(dash_motion.side))return 1;
 int stacked=dash_guidance_stacked(dash_motion.side),gap=stacked?4:DASH_GAP,lg_gap=stacked?4:LG_HUD_GAP;
 if(dash_card(HC_ROAD)->kind==HUD_ROAD_SIGNBOARD&&y1>=DASH_PILL_Y-gap-dash_alert_height()-3-(lg_hud_to?LG_HUD_H+lg_gap:0))return 1;
 if(lg_hud_to&&y1>=DASH_PILL_Y-lg_gap-LG_HUD_H-
    ((dash_has_camera()||dash_card(HC_TURN_NEXT)->box.a)?dash_alert_height()+gap:0)-3)return 1;
 return dash_card(HC_TURN)->box.a&&(dash_card(HC_TURN_NEXT)->box.a||dash_has_camera())&&
   y1>=DASH_PILL_Y-gap-dash_alert_height()-3;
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
static void dash_speed(struct HudBox b,const struct HudCard*c,u32 now){
 int over=hud_speed_red(now),cy=b.y+b.h/2;
 int r=20,cx=b.x+b.w-r-9,sw=b.w-2*r-14;
 int face=dash_fit(c->title,sw,6);
 u16 speed=hud_mix16(C_WHITE,dash_red(),(over+8)/16);
 box_text(b.x+3,b.y-5,sw,b.h-2,face,c->title,speed);
 box_text(b.x+3,b.y+b.h-17,sw,14,0,display_imperial()?"mph":"km/h",C_MUTED);
 u16 rim=c->flags?dash_red():C_BORDER;
 int ri=r*8-(c->flags?22:12);
 /* Soft overhead drop shadow under the glass roundel matching the pill shadow. */
 u16 sh=theme_resolved?0u:hud_mix16(C_BORDER,0u,8u);
 gps_ring(cx*8,(cy+1)*8,r*8+4,ri,sh,theme_resolved?7:4);
 /* Translucent frosted glass lens interior (lets the pill's frosted glass
  * show through instead of stamping an opaque flat disc over it). */
 u16 lens=theme_resolved?hud_mix16(appearance_role(AP_HUD,C_PANEL),0xffffu,3u):0xffffu;
 gps_ring(cx*8,cy*8,ri,0,lens,theme_resolved?4:7);
 if(over){
  int wash=(over*6+128)>>8;
  if(wash)gps_ring(cx*8,cy*8,ri,0,dash_red(),wash);
 }
 /* Crisp 4x4 antialiased hollow outer ring + cosine-feathered top inner rim sheen
  * that dissolves smoothly well above the equator (zero semi-circular cutoff). */
 gps_ring(cx*8,cy*8,r*8,ri,rim,c->flags?15:11);
 {
  u16 sheen=theme_resolved?hud_mix16(rim,0xffffu,7u):0xffffu;
  int sheen_a=theme_resolved?4:8;
  int ro2=ri*ri,ri2=(ri-9)*(ri-9);
  for(int py=cy-r;py<cy;py++){
   if(py<clip_y||py>=clip_bottom)continue;
   int up=cy-py;
   int taper=(up*up*16+(r*r)/2)/(r*r);
   int row_a=(sheen_a*taper+8)>>4;
   if(!row_a)continue;
   for(int px=cx-r;px<=cx+r;px++){
    if(px<clip_x||px>=clip_right)continue;
    int hits=0;
    for(int sy=1;sy<=7;sy+=2){
     int dy=(py*8+sy)-cy*8,dy2=dy*dy;
     for(int sx=1;sx<=7;sx+=2){
      int dx=(px*8+sx)-cx*8;
      int d2=dx*dx+dy2;
      if(d2<=ro2&&d2>=ri2)hits++;
     }
    }
    if(hits){
     int a=(row_a*hits+8)>>4;
     if(a)blend_pixel(px,py,sheen,a);
    }
   }
  }
 }
 call_text(cx-r+3,cy-14,2*r-6,28,4,c->detail,C_WHITE);
}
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
 int x=b.x+icon,room=b.w-icon-6;
 if(single&&b.w>170){
  int text=width(primary,3);if(text>room)text=room;
  x=b.x+(b.w-text+icon)/2;room=text;
 }
 if(small)hud_draw_turn_small(x-15,cy,t);
 else hud_draw_turn(x-21,cy,t);
 if(single){
  dash_line(x,b.y,room,b.h,dash_fit(primary,room,3),primary,C_WHITE);return;
 }
 int face=dash_fit(primary,room,next?1:4);
 dash_line(x,cy-21,room,24,face,primary,next?C_MUTED:dash_accent());
 dash_line(x,cy+3,room,16,0,t->detail,C_WHITE);
}
static void dash_camera(struct HudBox b,const struct HudCard*c,u32 now){
 int wide=b.w>170,cy=b.y+b.h/2-2;
 u16 tone=(c->flags&2)?dash_red():C_WARN;
 int x=b.x+10;
 hud_draw_camera_icon(x,cy-7,c->kind,c->flags&2,tone);
 x+=21;
 int w=b.x+b.w-x-9;
 if(wide){
  int bw=width(c->badge,3);if(bw>w/2)bw=w/2;
  dash_line(x+w-bw,b.y,bw,b.h-4,dash_fit(c->badge,bw,3),c->badge,tone);
  w-=bw+6;
  dash_line(x,cy-(c->detail[0]?18:10),w,20,dash_fit(c->title,w,3),c->title,C_WHITE);
  dash_line(x,cy+1,w,16,0,c->detail,C_MUTED);
 }else{
  const char*limit=(c->flags&1)||!c->detail[0]?c->title:c->detail;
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
  (q&&hud_tween[HC_ROAD].previous.kind&&hud_tween[HC_ROAD].previous.kind!=HUD_ROAD_SIGNBOARD?&hud_tween[HC_ROAD].previous:0);
 const struct HudCard*nc=next->box.a?next:
  (a&&hud_tween[HC_TURN_NEXT].previous.box.a?&hud_tween[HC_TURN_NEXT].previous:0);
 int cam=rc!=0&&q>0,then=nc!=0&&a>0;
 if(!cam&&!then)return;
 int gap=dash_motion.side&&lg_hud_to?4:DASH_GAP;
 struct HudBox b=base;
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
