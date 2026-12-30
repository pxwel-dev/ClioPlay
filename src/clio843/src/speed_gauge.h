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
 int mark=hud_confirmed_limit()?(dial.limit*256*end+span/2)/span:w;
 u16 tone=dash_accent(),hot=dash_red();
 int sweep=hud_ease(now-dial.fix_at,460)*w/256;
 int style=large?ap_mode_id(&appearance,theme_resolved):AP_FACTORY;
 int ticks=large?20:10;
 int height=large?4:2;
 int centre=y+height/2;
 /* Sweep illuminates the graduations only. It never shows a false speed. */
 round_rect(x,y,w,height,0,C_BORDER,8);
 if(mark<w)round_rect(x+mark,y,w-mark,height,0,hot,6);
 round_rect(x,y,tip>mark?mark:tip,height,0,tone,14);
 if(tip>mark)round_rect(x+mark,y,tip-mark,height,0,hot,15);
 if(large){
  int old=(dial.from*end+span/2)/span;
  int strength=12-(hud_ease(now-dial.at,560)*12>>8);
  int side=old<tip?-1:1,n=iabs32(tip-old);
  if(n>42)n=42;
  for(int i=1;strength&&i<n;i++){
   int xx=tip+i*side;
   if(xx>end||xx<0)break;
   round_rect(x+xx,y-2,1,height+4,0,xx>mark?hot:tone,strength*(n-i)/n);
  }
 }
 for(int i=0;i<=ticks;i++){
  int dx=(end*i+ticks/2)/ticks,major=i%5==0;
  int lit=dx<=tip,flash=sweep<w&&iabs32(sweep-dx)<13;
  int h=large?(major?10:style==AP_SCENIC?5:4):(major?3:1);
  int thick=large&&(style==AP_SCENIC||(major&&style!=AP_LAGUNA))?2:1;
  u16 ink=dx>=mark?hot:lit||flash?tone:C_MUTED;
  int tx=dx-thick/2;
  if(tx<0)tx=0;
  round_rect(x+tx,y-h,thick,h,0,ink,flash||lit?15:major?13:8);
  if(large&&major){
   char label[8]="";append_int(label,sizeof(label),(q<128?dial.previous:dial.step)*i/5);
   int save=hud_ink_alpha;
   if(q<256)hud_ink_alpha=save*(128+iabs32(q-128))/256;
   box_text(x+dx-17,y+6,34,15,0,label,lit?tone:C_MUTED);
   hud_ink_alpha=save;
  }
 }
 if(mark<=end){
  int xx=x+mark,h=large?6:3;
  round_rect(xx-(mark!=0),y-(large?10:4),2,height+(large?11:5),1,hot,15);
  gps_triangle((xx-h)*8,(y-h*2)*8,(xx+h)*8,(y-h*2)*8,xx*8,(y-h)*8,hot,15);
 }
 int cx=x+tip;
 u16 tip_ink=hud_is_overspeed()?hot:style==AP_LAGUNA?appearance_role(AP_LINE,tone):tone;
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
