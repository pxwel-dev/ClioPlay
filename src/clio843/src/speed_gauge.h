/* Shared speed readout. Outside the instrument view the same scale
 * collapses into a short rail. Width and sign position never depend on
 * the number of digits, alert state or the units. */
static int speed_excess(void){
 int delta=display_speed()-dial.limit;
 return hud_is_overspeed()&&delta>0?delta:0;
}
static const char*speed_unit(void){return display_imperial()?"mph":"km/h";}
/* In the instrument panel the caption sits beside the digits. In the
 * map views it shares the lower row with the independent limit scale. */
static void speed_caption(int x,int cy,int w,int beside){
 const char*unit=speed_unit();
 int over=speed_excess();
 char extra[12]="+";
 if(over)append_int(extra,sizeof(extra),over);
 if(beside){
  box_text(x,cy-8,w,16,1,unit,C_MUTED);
  if(over)call_text(x,cy+9,w,16,1,extra,dash_red());
 }else{
  int uw=width(unit,0),ew=over?width(extra,0):0;
  int gap=over?5:0;
  if(uw+gap+ew>w)gap=2;
  x+=(w-uw-gap-ew)/2;
  box_text(x,cy-7,uw,15,0,unit,C_MUTED);
  if(over)box_text(x+uw+gap,cy-7,ew,15,0,extra,dash_red());
 }
}
static void speed_diamond(int cx8,int cy8,int r8,u16 ink,int alpha){
 gps_triangle(cx8,cy8-r8,cx8+r8,cy8,cx8-r8,cy8,ink,alpha);
 gps_triangle(cx8-r8,cy8,cx8+r8,cy8,cx8,cy8+r8,ink,alpha);
}
static void speed_scale(int x,int y,int w,int large,u32 now){
 int q=hud_ease(now-dial.range_at,320);
 int span=hud_lerp(dial.previous*1024,dial.step*1024,q);
 if(!span||!dial.valid||w<2)return;
 /* The last sample is the last painted column, not the first pixel
  * beyond it. Use this interval for the needle, limit and ticks alike. */
 int end=w-1;
 int pos=speed_pointer(now);
 int tip=(pos*end+span/2)/span;
 if(tip>end)tip=end;
 if(tip<0)tip=0;
 int has_limit=hud_confirmed_limit(),lim_val=has_limit?dial.limit:0;
 if(!has_limit&&camera_visible&&camera_average&&camera_has_limit()){
  has_limit=1;lim_val=display_limit(camera_current.speed,camera_current.flags);
 }
 int mark=has_limit?(lim_val*256*end+span/2)/span:w;
 if(mark<0)mark=0;
 if(mark>w)mark=w;
 int drop_a=dial.drop>0&&has_limit&&dial.drop<lim_val?speed_drop_alpha(now):0;
 int drop_x=drop_a?(dial.drop*256*end+span/2)/span:w;
 if(drop_x<0)drop_x=0;
 if(drop_x>=mark){drop_a=0;drop_x=w;}
 int avg_q8=speed_camera_avg_q8();
 u16 tone=dash_accent(),hot=dash_red();
 int sweep=hud_ease(now-dial.fix_at,460)*w/256;
 int style=large?ap_mode_id(&appearance,theme_resolved):AP_FACTORY;
 int shown_step=q<128?dial.previous:dial.step;
 int wide_rail=large||w>=100;
 int sub=wide_rail?speed_scale_sub(shown_step):2;
 int ticks=4*sub;
 int height=large?4:2;
 int centre=y+height/2;
 /* Base rail with dimmed overspeed and upcoming-lower-limit zones. */
 round_rect(x,y,w,height,0,C_BORDER,8);
 if(mark<w)round_rect(x+mark,y,w-mark,height,0,hot,6);
 if(drop_a&&drop_x<mark){
  int da=(6*drop_a+128)>>8;
  if(da)round_rect(x+drop_x,y,mark-drop_x,height,0,C_WARN,da);
 }
 /* Filled current-speed rail: cyan below target, amber in drop zone, red overspeed. */
 int legal_end=tip>mark?mark:tip;
 if(legal_end>0)round_rect(x,y,legal_end,height,0,tone,14);
 if(drop_a&&tip>drop_x){
  int amber_end=tip<mark?tip:mark;
  int aa=(14*drop_a+128)>>8;
  if(amber_end>drop_x&&aa)round_rect(x+drop_x,y,amber_end-drop_x,height,0,C_WARN,aa);
 }
 if(tip>mark)round_rect(x+mark,y,tip-mark,height,0,hot,15);
 /* Graduations snapped to 5/10/20-unit intervals; unreached ticks stay dimmed
  * to match the rail beneath them while reached ticks light up vividly. */
 for(int i=0;i<=ticks;i++){
  int dx=(end*i+ticks/2)/ticks,major=i%sub==0;
  int mid=!major&&(sub%2==0)&&(i%sub==sub/2);
  int lit=dx<=tip,flash=sweep<w&&iabs32(sweep-dx)<13;
  int h=large?(major?10:mid?7:style==AP_SCENIC?5:4):wide_rail?(major?4:mid?3:2):(major?3:1);
  int thick=large&&(style==AP_SCENIC||(major&&style!=AP_LAGUNA))?2:1;
  u16 ink;int alpha;
  if(lit||flash){
   ink=dx>=mark?hot:(drop_a&&dx>=drop_x)?hud_mix16(tone,C_WARN,(drop_a+8)/16):tone;
   alpha=15;
  }else{
   ink=dx>=mark?hud_mix16(C_MUTED,hot,4):
       (drop_a&&dx>=drop_x)?hud_mix16(C_MUTED,C_WARN,(drop_a*4+128)>>8):C_MUTED;
   alpha=major?8:mid?6:5;
  }
  int tx=dx-thick/2;
  if(tx<0)tx=0;
  if(tx+thick>w)tx=w-thick;
  round_rect(x+tx,y-h,thick,h,0,ink,alpha);
  if(large&&major){
   char label[8]="";append_int(label,sizeof(label),shown_step*(i/sub));
   u16 lbl_ink=!lit?C_MUTED:dx>=mark?hot:
               (drop_a&&dx>=drop_x)?hud_mix16(tone,C_WARN,(drop_a+8)/16):tone;
   int save=hud_ink_alpha;
   if(q<256)hud_ink_alpha=save*(128+iabs32(q-128))/256;
   box_text(x+dx-17,y+6,34,15,0,label,lbl_ink);
   hud_ink_alpha=save;
  }
 }
 /* Predictive 2-second speed trend vector on full-width rails. */
 if(wide_rail){
  int tr=speed_trend(now);
  int pred=pos+tr;
  if(pred<0)pred=0;
  if(pred>span)pred=span;
  int pred_x=(pred*end+span/2)/span;
  int d=pred_x-tip;
  if(iabs32(d)>=3){
   int ty=large?y+1:y,th=2;
   if(d>0){
    int leg=pred_x>mark?mark:pred_x;
    if(leg>tip)round_rect(x+tip,ty,leg-tip,th,0,dash_green(),13);
    if(pred_x>mark){
     int rs=tip>mark?tip:mark;
     if(pred_x>rs)round_rect(x+rs,ty,pred_x-rs,th,0,hot,15);
    }
    u16 aink=pred_x>mark?hot:dash_green();
    int ax=x+pred_x,ah=large?3:2,tip_x=pred_x<end?ax+1:x+end;
    gps_triangle((ax-ah)*8,(centre-ah)*8,(ax-ah)*8,(centre+ah)*8,tip_x*8,centre*8,aink,14);
   }else{
    round_rect(x+pred_x,ty,tip-pred_x,th,0,C_WHITE,11);
    int ax=x+pred_x,ah=large?3:2,tip_x=pred_x>0?ax-1:x;
    gps_triangle((ax+ah)*8,(centre-ah)*8,(ax+ah)*8,(centre+ah)*8,tip_x*8,centre*8,C_WHITE,14);
   }
  }
 }
 /* Upcoming lower speed limit marker (amber target). */
 if(drop_a&&drop_x<mark){
  int save=hud_ink_alpha;
  hud_ink_alpha=(save*drop_a+128)>>8;
  int xx=x+drop_x;
  round_rect(xx-(drop_x!=0),y-(large?8:3),2,height+(large?9:4),1,C_WARN,15);
  if(wide_rail&&mark-drop_x>=(large?9:6)){
   int dh=large?5:3;
   gps_triangle((xx-dh)*8,(y-dh*2)*8,(xx+dh)*8,(y-dh*2)*8,xx*8,(y-dh)*8,C_WARN,15);
  }
  hud_ink_alpha=save;
 }
 /* Confirmed current speed limit marker (red triangle). */
 if(mark<=end){
  int xx=x+mark,h=large?6:3;
  round_rect(xx-(mark!=0),y-(large?10:4),2,height+(large?11:5),1,hot,15);
  gps_triangle((xx-h)*8,(y-h*2)*8,(xx+h)*8,(y-h*2)*8,xx*8,(y-h)*8,hot,15);
 }
 /* Average-speed camera live section average pin (distinct diamond). */
 if(avg_q8>=0){
  int avg_x=(avg_q8*end+span/2)/span;
  if(avg_x<0)avg_x=0;
  if(avg_x>end)avg_x=end;
  int ax=x+avg_x;
  u16 avg_ink=camera_is_overspeed()?hot:C_WHITE;
  speed_diamond(ax*8,centre*8,large?42:26,appearance_role(AP_HUD,C_PANEL),15);
  speed_diamond(ax*8,centre*8,large?30:18,avg_ink,15);
 }
 /* Instant speed pointer (always drawn on top for clear legibility). */
 int cx=x+tip;
 u16 tip_ink=hud_is_overspeed()?hot:
             (drop_a&&tip>drop_x)?hud_mix16(tone,C_WARN,(drop_a+8)/16):
             style==AP_LAGUNA?appearance_role(AP_LINE,tone):tone;
 if(large){
  gps_ring(cx*8,centre*8,66,0,tip_ink,3);
  gps_ring(cx*8,centre*8,43,0,appearance_role(AP_HUD,C_PANEL),15);
 }
 gps_ring(cx*8,centre*8,large?33:17,0,tip_ink,15);
 if(large)gps_ring(cx*8,centre*8,13,0,C_WHITE,14);
}
static void speed_roundel(int cx,int cy,int r,const struct HudCard*c,u32 now){
 int over=hud_speed_red(now);
 int near=c->flags?display_speed()*100/(dial.limit?dial.limit:1)-87:0;
 int light=!c->flags?0:over?over/28:near>12?5:near>0?near*5/12:0;
 u16 rim=c->flags?dash_red():C_BORDER;
 int ro=r*8,ri=ro-(c->flags?(r>22?29:22):12);
 if(light)gps_ring(cx*8,cy*8,ro+22,ro-2,over?rim:dash_accent(),light);
 u16 lens=theme_resolved?hud_mix16(appearance_role(AP_HUD,C_PANEL),0xffffu,3u):0xffffu;
 gps_ring(cx*8,cy*8,ri,0,lens,theme_resolved?4:7);
 if(over)gps_ring(cx*8,cy*8,ri,0,rim,(over*5+128)>>8);
 gps_ring(cx*8,cy*8,ro,ri,rim,c->flags?15:11);
 /* Animate the incoming sign without keeping the obsolete number visible. */
 int save=hud_ink_alpha,q=hud_ease(now-dial.sign_at,220);
 hud_ink_alpha=save*(168+(q*88>>8))/256;
 call_text(cx-r+3,cy-r+4+hud_lerp(3,0,q),2*r-6,2*r-8,r>22?5:4,c->detail,c->flags?C_WHITE:C_MUTED);
 hud_ink_alpha=save;
}
static void speed_reduction(int cx,int cy,int right,u32 now){
 int q=speed_drop_alpha(now);
 int save=hud_ink_alpha;hud_ink_alpha=save*q/256;
 char limit[8]="",dist[16]="";
 append_int(limit,sizeof(limit),dial.drop);
 int yd=display_imperial();
 int m=yd?(dial.metres*1094+500)/1000:dial.metres;
 append_int(dist,sizeof(dist),((m+5)/10)*10);appendstr(dist,sizeof(dist),yd?" yd":" m");
 /* Give both numbers the same type and baseline. Centre on the digits,
  * not on the ascender and descender in "yd". */
 int a=width(limit,1),span=21+a+width(dist,1);
 const struct Ink*digit=ink_bounds("0",1);
 int y=cy-digit->h/2-digit->t;
 int x=cx-span/2;
 if(x+span>right)x=right-span;
 round_rect(x+4,cy-5,2,7,1,C_WARN,15);
 gps_triangle(x*8,cy*8,(x+10)*8,cy*8,(x+5)*8,(cy+6)*8,C_WARN,15);
 label(x+14,y,1,limit,C_WARN,0);
 label(x+21+a,y,1,dist,C_WHITE,0);
 hud_ink_alpha=save;
}
static void dash_speed(struct HudBox b,const struct HudCard*c,u32 now){
 /* Both numbers share one optical centre. Keep the lower row clear
  * of the sign glow and reserve its width even when no warning is due. */
 int cx=b.x+b.w-29,sw=b.w-54,cy=b.y+(b.h-12)/2;
 int red=hud_speed_red(now);
 u16 ink=hud_mix16(C_WHITE,dash_red(),(red+8)/16);
 int save=hud_ink_alpha;
 hud_ink_alpha=save*(208+hud_ease(now-dial.at,180)*48/256)/256;
 call_text(b.x+3,cy-13,sw,26,6,c->title,ink);
 hud_ink_alpha=save;
 speed_roundel(cx,cy,18,c,now);
 speed_caption(b.x+3,b.y+b.h-13,sw,0);
 speed_scale(cx-21,b.y+b.h-9,43,0,now);
 if(dial.drop&&!dash_has_camera()&&!dash_card(HC_TURN_NEXT)->box.a&&
    dash_card(HC_ROAD)->kind!=HUD_ROAD_SIGNBOARD&&!lg_hud_alpha_raw(now)){
  /* Keep the centre of the map clear for the car in either orientation. */
  int tw=b.w-21;
  struct HudBox tab=hud_box(b.x+(pref.map_right?b.w-tw:0),b.y-DASH_GAP-28,tw,28);
  tab.a=speed_drop_alpha(now)*save/16;
  dash_glass(tab,0);speed_reduction(tab.x+tab.w/2,tab.y+14,tab.x+tab.w-4,now);
 }
}
