/* All surfaces and instruments inherit the active cabin roles. */
#include "dashboard_weather.h"
static u16 dash_accent(void){return C_CYAN;}
static u16 dash_red(void){return theme_resolved?rgb(255,100,105):rgb(192,32,50);}
static u16 dash_green(void){return theme_resolved?rgb(86,231,173):rgb(0,123,85);}
/* Universal elevated 3D frosted glass pill used across Dashboard, Full Map,
 * Trips Preview, menus, popups and driving instruments so transitions never pop. */
static void dash_glass(struct HudBox b,int alert){
 if(b.a<=0)return;
 overlay_mark_rows(b.y,b.y+b.h+4);
 u16 hud=appearance_role(AP_HUD,theme_resolved?rgb(13,21,33):rgb(247,251,255));
 u16 rim=appearance_role(AP_BORDER,C_BORDER);
 u16 base=theme_resolved?hud_mix16(hud,rim,5u):hud_mix16(hud,0xffffu,10u);
 if(alert)rim=hud_mix16(rim,dash_red(),(alert+8)/16);
 hud_glass_pill_shadow(b,rim,10,theme_resolved);
 hud_glass_surface(b,base,rim,theme_resolved?11u:13u,alert);
 hud_glass_top_bevel(b,rim,10,theme_resolved);
}
/* Recessed full-height frosted glass bay behind the dashboard column. */
static void dash_bay_surface(int extent,int left_side,int spread){
 if(extent<=0)return;
 u16 hud=appearance_role(AP_HUD,theme_resolved?rgb(13,21,33):rgb(247,251,255));
 u16 border=appearance_role(AP_BORDER,C_BORDER);
 u16 tint=theme_resolved?hud_mix16(hud,border,2u):hud_mix16(hud,border,7u);
 u16 edge=theme_resolved?hud_mix16(border,0xffffu,6u):hud_mix16(border,0u,3u);
 unsigned frost=hud_glass_tint_weight(9u);
 int fade=extent<16?extent*256/16:256;
 int x=left_side?0:W-extent;
 hud_glass_bay(x,extent,tint,edge,frost,left_side,fade,theme_resolved,spread);
}
static void dash_bay_draw(int extent,int left_side){
 dash_bay_surface(extent,left_side,0);
}
static void dash_card_glass(struct HudBox b,int alert,int role){
 (void)role;
 dash_glass(b,alert);
}
static void dash_rule(struct HudBox b,int y){
 round_rect(b.x+11,y,b.w-22,1,0,C_BORDER,9);
}
static int dash_fit(const char*text,int w,int face){
 while(face>0&&width(text,face)>w)face--;
 return face;
}
static void dash_pair(struct HudBox b,int y,int h,const char*key,const char*value,u16 ink){
 int w=b.w-24,face=dash_fit(value,w*3/4,1),vw=width(value,face);
 if(dash_sport_digits()&&sp_has_digits(value)){
  int kw=width(key,0);
  if(kw>w/2)kw=w/2;
  int rtl=ui_language_rtl();
  if(sp_reading(b.x+12+(rtl?0:kw+4),y,w-kw-4,h,h>=26?0:-1,value,ink,rtl?-1:1)){
   dash_line(b.x+12+(rtl?w-kw:0),y,kw,h,0,key,C_MUTED);
   return;
  }
 }
 if(vw>w-28)vw=w-28;
 int rtl=ui_language_rtl();
 dash_line(b.x+12+(rtl?vw+4:0),y,w-vw-4,h,0,key,C_MUTED);
 dash_line(b.x+12+(rtl?0:w-vw),y,vw,h,face,value,ink);
}
static void dash_weather_symbol(int cx,int cy,int glyph,int large){
 if(glyph<0||glyph>LW_ICON_MOON)return;
 const u8*sheet=large?dash_large_sky[glyph]:dash_sky[glyph];
 int size=large?51:27;
 u16 main,accent;lw_glyph_colours(glyph,&main,&accent);
 if(glyph==LW_COND_CLOUD||glyph==LW_COND_RAIN||glyph==LW_COND_HEAVY_RAIN)main=hud_mix16(main,dash_accent(),4);
 if(glyph==LW_COND_RAIN||glyph==LW_COND_HEAVY_RAIN)accent=dash_accent();
 for(int j=0;j<size;j++)for(int i=0;i<size;i++){
  int v=sheet[j*size+i];if(!v)continue;
  int x=cx+i-size/2,y=cy+j-size/2;
  if(v&15)blend_pixel(x,y,main,v&15);
  if(v>>4)blend_pixel(x,y,accent,v>>4);
 }
}
static void dash_sky_glyph(int cx,int cy,int glyph){
 dash_weather_symbol(cx,cy,glyph,0);
}
static void dash_metric(int x,int y,int w,int h,const char*label_text,const char*value,u16 ink){
 if(dash_sport_digits()&&h>=30&&sp_has_digits(value)){
  int cap=h>=46?16:13;
  int block=h>=46?40:h>=36?33:29;
  int top=y+(h-block)/2;
  int pad=w<86?1:2;
  if(sp_reading(x+pad,top+cap,w-2*pad,block-cap,h>=46?0:-1,value,ink,0)){
   call_text(x+pad,top,w-2*pad,cap,0,label_text,C_MUTED);
   return;
  }
 }
 int face=h>=45?4:h>=36?3:1;
 int block=h>=45?42:h>=36?35:31;
 int top=y+(h-block)/2;
 int pad=w<86?1:2;
 call_text(x+pad,top,w-2*pad,14,0,label_text,C_MUTED);
 call_text(x+pad,top+14,w-2*pad,block-14,face,value,ink);
}
static void dash_divider(int x,int y,int h){
 round_rect(x,y,1,h,0,C_BORDER,10);
}
