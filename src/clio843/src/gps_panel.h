/* Geometry is in 1/8 pixel units; pixel (x,y) has its centre at x*8+4. */
static void gps_cover(int x,int y,int cov,u16 c,int a){if(cov>0)blend_pixel(x,y,c,(cov*a+8)>>4);}
/* Annulus between ri and ro (ri=0 gives a disc). */
static void gps_ring(int cx8,int cy8,int ro,int ri,u16 c,int a){
 int x0=(cx8-ro)/8-1,x1=(cx8+ro)/8+1,y0=(cy8-ro)/8-1,y1=(cy8+ro)/8+1;
 int ro2=ro*ro,ri2=ri*ri,outer=(ro+6)*(ro+6),inner=ro>6?(ro-6)*(ro-6):0,hole=(ri+6)*(ri+6),edge=ri>6?(ri-6)*(ri-6):0;
 for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
  int dx=x*8+4-cx8,dy=y*8+4-cy8,d=dx*dx+dy*dy;
  if(d>outer||(ri&&d<edge))continue;
  if(d<=inner&&(!ri||d>=hole)){gps_cover(x,y,16,c,a);continue;}
  int cov=0;
  for(int sy=1;sy<8;sy+=2)for(int sx=1;sx<8;sx+=2){int px_=x*8+sx-cx8,py_=y*8+sy-cy8,e=px_*px_+py_*py_;cov+=e<=ro2&&e>=ri2;}
  gps_cover(x,y,cov,c,a);
 }
}
static int gps_edge(int ax,int ay,int bx,int by,int px_,int py_){return (bx-ax)*(py_-ay)-(by-ay)*(px_-ax);}
static void gps_triangle(int ax,int ay,int bx,int by,int cx,int cy,u16 c,int a){
 if(gps_edge(ax,ay,bx,by,cx,cy)<0){int tx=bx,ty=by;bx=cx;by=cy;cx=tx;cy=ty;}
 int lo_x=ax<bx?(ax<cx?ax:cx):(bx<cx?bx:cx),hi_x=ax>bx?(ax>cx?ax:cx):(bx>cx?bx:cx);
 int lo_y=ay<by?(ay<cy?ay:cy):(by<cy?by:cy),hi_y=ay>by?(ay>cy?ay:cy):(by>cy?by:cy);
 for(int y=lo_y/8-1;y<=hi_y/8+1;y++)for(int x=lo_x/8-1;x<=hi_x/8+1;x++){
  int cov=0;
  for(int sy=1;sy<8;sy+=2)for(int sx=1;sx<8;sx+=2){int px_=x*8+sx,py_=y*8+sy;
   cov+=gps_edge(ax,ay,bx,by,px_,py_)>=0&&gps_edge(bx,by,cx,cy,px_,py_)>=0&&gps_edge(cx,cy,ax,ay,px_,py_)>=0;}
  gps_cover(x,y,cov,c,a);
 }
}
/* Convex quadrilateral a-b-c-d in either winding order. */
static u16 gps_error_colour(int dm){if(ap_active(&appearance,theme_resolved)&&dm<=50)return C_CYAN;return hud_status_colour(dm<=50?HUD_SUCCESS:dm<=150?HUD_WARNING:HUD_ERROR,C_CYAN);}
static u16 gps_needle_colour(void){return appearance_role(AP_ACCENT,theme_resolved?0xfb2c:0xd925);}

/* Crisp plus-minus sign (absent from Bitstream Vera font.bin): an exact
 * odd-width square '+' (equal horizontal and vertical arms centred on one
 * pixel) above a matching '-' bar separated by a 1 px gap.
 * Bounding box: w x (w + 2) px (5x7 for face 0, 7x9 for face 1). */
static void gps_plus_minus(int x,int y,int size,u16 c){
 int w=size|1,arm=w/2;
 hud_rect_ink(x,y+arm,w,1,c);
 hud_rect_ink(x+arm,y,1,w,c);
 hud_rect_ink(x,y+w+1,w,1,c);
}

/* Three rising signal-quality bars (8x9 px) tinted by fix quality. */
static void gps_signal_bars(int x,int y,int fix,int sats,int dm){
 int lit=!fix?0:sats>=8?3:sats>=5?2:sats>0?1:0;
 u16 active=dm>=0?gps_error_colour(dm):C_CYAN;
 const int heights[3]={3,6,9};
 for(int i=0;i<3;i++){
  int h=heights[i];
  round_rect(x+i*3,y+9-h,2,h,0,i<lit?active:C_BORDER,i<lit?15:11);
 }
}

/* Precision recessed compass dial with 15/30 degree ticks, cardinal markers
 * aligned to the exact subpixel pivot axes (cx+0.5, cy.0), theme-tuned red
 * heading arrow and tiny machined centre pivot cap. */
static void gps_accuracy_text(char*b,unsigned cap,int dm){
 b[0]=0;int imperial=display_imperial(),v=imperial?(dm*328+500)/1000:(dm+5)/10;if(v<1)v=1;
 if(v>999){appendstr(b,cap,">");v=999;}
 append_int(b,cap,v);appendstr(b,cap,imperial?" ft":" m");
}
static void gps_time_text(char*b,unsigned cap){
 int seconds=local_clock_seconds();
 if(seconds<0){copystr(b,cap,"--:--:--");return;}
 int parts[3]={seconds/3600,(seconds/60)%60,seconds%60};b[0]=0;
 for(int i=0;i<3;i++){if(i)appendstr(b,cap,":");char d[3]={(char)('0'+parts[i]/10),(char)('0'+parts[i]%10),0};appendstr(b,cap,d);}
}
/* Marine degrees and decimal minutes, e.g. "47° 29.887' N" or "001° 39.383' W".
 * Latitude pads degrees to two digits and longitude to three. The fonts have no
 * prime glyph, so minutes use an apostrophe. 1e-5 degree is 0.6 thousandths of
 * a minute, so the rounded thousandths are (fraction*3+2)/5, at most 59999. */
static void gps_coordinate_text(char*b,unsigned cap,s32 e5,char positive,char negative){
 u32 a=(u32)(e5<0?-(long long)e5:(long long)e5);int deg=(int)(a/100000u),milli=(int)(((a%100000u)*3u+2u)/5u);
 b[0]=0;for(int p=positive=='N'?10:100;p>1&&deg<p;p/=10)appendstr(b,cap,"0");
 append_int(b,cap,deg);appendstr(b,cap,"° ");
 int minutes=milli/1000,thousandths=milli%1000;
 if(minutes<10)appendstr(b,cap,"0");append_int(b,cap,minutes);appendstr(b,cap,".");
 if(thousandths<100)appendstr(b,cap,"0");if(thousandths<10)appendstr(b,cap,"0");append_int(b,cap,thousandths);
 char h[4]={'\'',' ',e5<0?negative:positive,0};appendstr(b,cap,h);
}
/* Altitude above mean sea level, rounded to whole metres or feet. */
static void gps_altitude_text(char*b,unsigned cap,int dm){
 int imperial=display_imperial();long long v=imperial?((long long)dm*328):((long long)dm*100);
 v=v<0?-((-v+500)/1000):(v+500)/1000;b[0]=0;append_int(b,cap,(int)v);appendstr(b,cap,imperial?" ft":" m");
}
/* The last course while a fix is held. Below the course-update speed the map
 * freezes its course, so the arrow holds still instead of following GPS noise. */
static int gps_panel_heading(void){
 if(!gps_display_fix())return -1;
 int c=map_course();return c>=0&&c<360?c:-1;
}
static const char*gps_cardinal_text(int heading){
 static const char*n[8]={"N","NE","E","SE","S","SW","W","NW"};
 return n[((heading+22)/45)&7];
}
static void gps_heading_degrees(char*b,unsigned cap,int heading){
 b[0]=0;
 if(heading<100)appendstr(b,cap,"0");
 if(heading<10)appendstr(b,cap,"0");
 append_int(b,cap,heading);appendstr(b,cap,"°");
}

static const char* wx_cond_label(u8 cond){
 switch(cond){
 case LW_COND_CLEAR:return ui_tr("Clear");
 case LW_COND_CLOUD:return ui_tr("Cloudy");
 case LW_COND_FOG:return ui_tr("Fog");
 case LW_COND_RAIN:return ui_tr("Rain");
 case LW_COND_HEAVY_RAIN:return ui_tr("Heavy rain");
 case LW_COND_SNOW:return ui_tr("Snow");
 case LW_COND_STORM:return ui_tr("Storm");
 case LW_COND_ICE:return ui_tr("Ice");
 default:return ui_tr("Weather");
 }
}
static const char* wx_outlook_short_label(u32 kind){
 switch(kind){
 case WXR_ICE:return ui_tr("Ice");
 case WXR_SNOW:return ui_tr("Snow");
 case WXR_STORM:return ui_tr("Storm");
 case WXR_FOG:return ui_tr("Fog");
 case WXR_HEAVY_RAIN:return ui_tr("Heavy rain");
 case WXR_RAIN:return ui_tr("Rain");
 case WXR_WIND:return ui_tr("Wind");
 default:return ui_tr("Clear");
 }
}
static void wx_format_temp_short(char*b,unsigned cap,s16 dc,int with_unit){
 b[0]=0;
 int f=pref.units==2||(pref.units==0&&region_iso[0]=='U'&&region_iso[1]=='S');
 int v=f?(int)dc*9+1600:(int)dc,den=f?50:10;
 int val=v<0?-((-v+den/2)/den):(v+den/2)/den;
 appendstr(b,cap,"~");append_int(b,cap,val);
 appendstr(b,cap,with_unit?(f?"°F":"°C"):"°");
}
static void wx_format_wind(char*b,unsigned cap,u16 kmh){
 b[0]=0;
 if(display_imperial()){append_int(b,cap,(int)udiv32((u32)kmh*621u+500u,1000u));appendstr(b,cap," mph");}
 else{append_int(b,cap,(int)kmh);appendstr(b,cap," km/h");}
}
static void wx_format_vis(char*b,unsigned cap,u16 vis_10m){
 b[0]=0;
 u32 m=(u32)vis_10m*10u;
 if(display_imperial()){
  if(m<800u){u32 yd=udiv32(m*1094u+500u,1000u);yd=((yd+25u)/50u)*50u;if(yd<50u)yd=50u;append_int(b,cap,(int)yd);appendstr(b,cap," yd");}
  else{u32 mi10=udiv32(m*10u+804u,1609u);if(mi10>=100u){append_int(b,cap,(int)udiv32(mi10+5u,10u));appendstr(b,cap," mi");}
   else{append_int(b,cap,(int)(mi10/10u));appendstr(b,cap,".");char d[2]={(char)('0'+mi10%10u),0};appendstr(b,cap,d);appendstr(b,cap," mi");}}
 }else{
  if(m<1000u){u32 rm=((m+25u)/50u)*50u;if(rm<50u)rm=50u;append_int(b,cap,(int)rm);appendstr(b,cap," m");}
  else{u32 km10=udiv32(m+50u,100u);if(km10>=100u){append_int(b,cap,(int)udiv32(km10+5u,10u));appendstr(b,cap," km");}
   else{append_int(b,cap,(int)(km10/10u));appendstr(b,cap,".");char d[2]={(char)('0'+km10%10u),0};appendstr(b,cap,d);appendstr(b,cap," km");}}
 }
}
static void wx_draw_micro_icon(int x,int y,int kind,u16 col){
 static const u16 rows[3][9]={
  /* 0: Raindrop (centered in 7x9) */
  {0x008,0x008,0x01c,0x01c,0x03e,0x03e,0x03e,0x01c,0x000},
  /* 1: Wind waves with curled tips (9x9) */
  {0x000,0x00c,0x002,0x0fc,0x000,0x1fe,0x002,0x00c,0x000},
  /* 2: Visibility almond eye (9x9) */
  {0x000,0x000,0x07c,0x092,0x139,0x092,0x07c,0x000,0x000}
 };
 int w=kind==0?7:9;
 int a=hud_ink_alpha;if(a<=0)return;
 if(a>15)a=15;
 for(int r=0;r<9;r++){
  u16 bits=rows[kind][r];
  for(int c=0;c<w;c++){
   if(bits&(1u<<(w-1-c)))blend_pixel(x+c,y+r,col,a);
  }
 }
}
