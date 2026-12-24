/* Expandable live Weather / GPS widget inside the top clock/temperature pill (HC_CLOCK).
 * Adapts across three saved heights while keeping clock + seconds visible and
 * fitting above secondary manoeuvre + lane guidance without collapsing:
 *   GPS_HUD_MIN     (27 px)  — Standard clock and weather with seconds
 *   GPS_HUD_COMPACT (50 px)  — Clock and compact strip
 *   GPS_HUD_MEDIUM  (88 px)  — Compass / local +1h/+3h/+6h forecast
 *   GPS_HUD_FULL    (126 px) — Full telemetry + recessed lower tray
 * Every vector mark uses sampled subpixel coverage so it follows glass clip
 * and fade transitions cleanly in both Day and Night themes. */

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
static void gps_quad(int ax,int ay,int bx,int by,int cx,int cy,int dx,int dy,u16 c,int a){
 if(gps_edge(ax,ay,bx,by,cx,cy)<0){int tx=bx,ty=by;bx=dx;by=dy;dx=tx;dy=ty;}
 int xs[4]={ax,bx,cx,dx},ys[4]={ay,by,cy,dy},lo_x=ax,hi_x=ax,lo_y=ay,hi_y=ay;
 for(int i=1;i<4;i++){if(xs[i]<lo_x)lo_x=xs[i];if(xs[i]>hi_x)hi_x=xs[i];if(ys[i]<lo_y)lo_y=ys[i];if(ys[i]>hi_y)hi_y=ys[i];}
 for(int y=lo_y/8-1;y<=hi_y/8+1;y++)for(int x=lo_x/8-1;x<=hi_x/8+1;x++){
  int cov=0;
  for(int sy=1;sy<8;sy+=2)for(int sx=1;sx<8;sx+=2){int px_=x*8+sx,py_=y*8+sy,in=1;
   for(int i=0;i<4&&in;i++)in=gps_edge(xs[i],ys[i],xs[(i+1)&3],ys[(i+1)&3],px_,py_)>=0;cov+=in;}
  gps_cover(x,y,cov,c,a);
 }
}
/* Capsule of half-width hw around segment a-b. */
static void gps_segment(int ax,int ay,int bx,int by,int hw,u16 c,int a){
 int lo_x=(ax<bx?ax:bx)-hw,hi_x=(ax>bx?ax:bx)+hw,lo_y=(ay<by?ay:by)-hw,hi_y=(ay>by?ay:by)+hw;
 long long vx=bx-ax,vy=by-ay,len=vx*vx+vy*vy,hw2=(long long)hw*hw;
 for(int y=lo_y/8-1;y<=hi_y/8+1;y++)for(int x=lo_x/8-1;x<=hi_x/8+1;x++){
  int cov=0;
  for(int sy=1;sy<8;sy+=2)for(int sx=1;sx<8;sx+=2){
   long long wx=x*8+sx-ax,wy=y*8+sy-ay,t=wx*vx+wy*vy,d;
   if(t<=0||!len)d=wx*wx+wy*wy;
   else if(t>=len){long long ex=wx-vx,ey=wy-vy;d=ex*ex+ey*ey;}
   else{long long cr=wx*vy-wy*vx;cov+=cr*cr<=hw2*len;continue;}
   cov+=d<=hw2;
  }
  gps_cover(x,y,cov,c,a);
 }
}
static void gps_trig(int deg,int*s,int*c){
 deg%=360;if(deg<0)deg+=360;int k=deg/10,f=deg%10,n=(k+1)%36;
 *s=(SIN36[k]*(10-f)+SIN36[n]*f)/10;*c=(COS36[k]*(10-f)+COS36[n]*f)/10;
}
/* Point at radius r8 (1/8 px) and compass bearing deg, screen y downward. */
static void gps_polar(int cx8,int cy8,int r8,int deg,int*x,int*y){int s,c;gps_trig(deg,&s,&c);*x=cx8+(r8*s)/32767;*y=cy8-(r8*c)/32767;}

/* Accuracy colour: green up to 5 m, amber up to 15 m, red beyond. */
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
static void gps_dial(int cx,int cy,int r,int heading,int dim){
 /* Odd-width N/S (7 px) centre cleanly on x=cx+0.5; even-height E/W (8 px)
  * centre cleanly on y=cy.0, matching the needle pivot with zero pixel bias. */
 int cx8=cx*8+4,cy8=cy*8,r8=r*8;
 u16 well=appearance_role(AP_HUD,theme_resolved?rgb(10,17,28):rgb(212,223,236));
 u16 bezel=dim?C_BORDER:appearance_role(AP_BORDER,theme_resolved?rgb(96,122,152):rgb(122,144,168));
 gps_ring(cx8,cy8,r8-6,0,well,10);
 gps_ring(cx8,cy8,r8,r8-12,bezel,15);
 for(int d=0;d<360;d+=15){
  if(d%90==0)continue;
  int ax,ay,bx,by,major=d%30==0;
  gps_polar(cx8,cy8,r8-18,d,&ax,&ay);
  gps_polar(cx8,cy8,r8-(major?42:28),d,&bx,&by);
  gps_segment(ax,ay,bx,by,major?5:4,major?C_MUTED:C_BORDER,15);
 }
 struct Ink mn=*ink_bounds("N",0),me=*ink_bounds("E",0),ms=*ink_bounds("S",0),mw=*ink_bounds("W",0);
 int pad=r-4;
 u16 c_n=dim?C_BORDER:appearance_role(AP_ACCENT,hud_status_colour(HUD_ERROR,C_WHITE)),c_o=dim?C_BORDER:C_MUTED;
 label(cx-mn.w/2-mn.l,cy-pad-mn.t,0,"N",c_n,0);
 label(cx-ms.w/2-ms.l,cy+pad-ms.h-ms.t,0,"S",c_o,0);
 label(cx+pad-me.w+1-me.l,cy-me.h/2-me.t,0,"E",c_o,0);
 label(cx-pad-mw.l,cy-mw.h/2-mw.t,0,"W",c_o,0);
 if(heading<0)return;
 u16 red=gps_needle_colour();
 int tip=r8-30,base=r8*10/100,half=r8*10/100,tail=r8*30/100;
 int tx,ty,mx,my,lx,ly,rx,ry,ex,ey;
 gps_polar(cx8,cy8,tip,heading,&tx,&ty);gps_polar(cx8,cy8,base,heading,&mx,&my);
 gps_polar(mx,my,half,heading+90,&lx,&ly);gps_polar(mx,my,half,heading-90,&rx,&ry);
 gps_polar(cx8,cy8,tail,heading+180,&ex,&ey);
 gps_quad(tx,ty,lx,ly,ex,ey,rx,ry,red,15);
 /* Subtle centre pivot cap. */
 gps_ring(cx8,cy8,13,0,(ap_active(&appearance,theme_resolved)||theme_resolved)?C_WHITE:rgb(42,58,76),14);
 gps_ring(cx8,cy8,5,0,well,15);
}

/* Miniature live compass badge (14x14 px) for the compact popup strip. */
static void gps_dial_mini(int cx,int cy,int r,int heading,int dim){
 int cx8=cx*8+4,cy8=cy*8+4,r8=r*8;
 u16 well=appearance_role(AP_HUD,theme_resolved?rgb(10,17,28):rgb(212,223,236));
 u16 bezel=dim?C_BORDER:appearance_role(AP_BORDER,theme_resolved?rgb(96,122,152):rgb(122,144,168));
 u16 red=gps_needle_colour();
 gps_ring(cx8,cy8,r8-4,0,well,9);
 gps_ring(cx8,cy8,r8,r8-10,bezel,15);
 gps_ring(cx8,cy8-r8+4,7,0,dim?C_BORDER:appearance_role(AP_ACCENT,hud_status_colour(HUD_ERROR,C_WHITE)),15);
 if(heading<0)return;
 int tip=r8-12,tail=r8*35/100,half=r8*24/100;
 int tx,ty,bx,by,lx,ly,rx,ry;
 gps_polar(cx8,cy8,tip,heading,&tx,&ty);
 gps_polar(cx8,cy8,tail,heading+180,&bx,&by);
 gps_polar(bx,by,half,heading+90,&lx,&ly);
 gps_polar(bx,by,half,heading-90,&rx,&ry);
 gps_triangle(tx,ty,lx,ly,rx,ry,red,15);
}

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
 if(!gps.fix)return -1;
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

static int gps_hud_mode(void){
 if(!pref.gps_hud&&!call_clock_pane())return GPS_HUD_OFF;
 if(freecam||rp_active||qr_pill_presenting())return GPS_HUD_MIN;
 if(screen!=SCR_MAP&&sheet_page!=P_CONFIRM)return GPS_HUD_MIN;
 if(call_clock_pane()){
  int compact=call_clock_compact();
  int lane=lg_hud_lane_y();
  if(modal!=MOD_NONE||screen!=SCR_MAP)return compact&&sheet_page==P_CONFIRM?GPS_HUD_COMPACT:GPS_HUD_MIN;
  if(lane&&pref.top_swap==pref.bottom_swap){
   int height=lane-LG_HUD_GAP-HUD_CLOCK_Y;
   if(height<GPS_HUD_COMPACT_H)return GPS_HUD_MIN;
   if(compact||height<GPS_HUD_FULL_H)return call_active()?GPS_HUD_COMPACT:GPS_HUD_MIN;
  }
  return compact?GPS_HUD_COMPACT:GPS_HUD_FULL;
 }
 int want=gps_hud_effective_pane()?pref.gps_hud_size:pref.wx_hud_size;
 if(want<GPS_HUD_COMPACT||want>GPS_HUD_FULL)want=GPS_HUD_FULL;
 if(modal!=MOD_NONE||(screen!=SCR_MAP&&sheet_page==P_CONFIRM))return GPS_HUD_COMPACT;
 int lane_y=lg_hud_lane_y();
 if(lane_y&&pref.top_swap==pref.bottom_swap){
  int height=lane_y-LG_HUD_GAP-HUD_CLOCK_Y;
  if(height<GPS_HUD_COMPACT_H)return GPS_HUD_MIN;
  if(height<GPS_HUD_MEDIUM_H)return GPS_HUD_COMPACT;
  if(height<GPS_HUD_FULL_H&&want>GPS_HUD_MEDIUM)return GPS_HUD_MEDIUM;
 }
 return want;
}

static void gps_hud_toggle(void){
 if(hw_bluetooth_enabled&&call_show&&call_compact){call_compact=0;call_hidden=0;call_guard=hud_now_ms();}
 else if(hw_bluetooth_enabled&&call_show){call_show=call_auto=call_actions=call_row=call_compact=0;call_hidden=1;pref.gps_hud=0;}
 else if(hw_bluetooth_enabled&&!pref.gps_hud&&pref.calls&&(call_hidden||handset.state>=CALL_RING)){call_show=1;call_compact=0;call_hidden=0;call_guard=hud_now_ms();}
 else pref.gps_hud=!pref.gps_hud;
 prefs_mark_dirty();
 render_background_dirty=1;
}

/* Key-value row on one baseline inside the lower tray, RTL-mirrored for ar/he. */
static void gps_tray_row(int x,int y,int w,const char*key,const char*val,u16 val_col){
 int origin=box_text_origin(y,14,0,"0"),rtl=ui_language_rtl();
 int vw=width(val,0),kw=width(key,0),avail=w-vw-4;
 if(avail<0)avail=0;
 if(rtl){
  label(x,origin,0,val,val_col,0);
  if(kw<=avail)label(x+w-kw,origin,0,key,C_MUTED,0);
  else compact_fit(x+vw+4,y+2,avail,0,key,C_MUTED);
 }else{
  if(kw<=avail)label(x,origin,0,key,C_MUTED,0);
  else compact_fit(x,y+2,avail,0,key,C_MUTED);
  label(x+w-vw,origin,0,val,val_col,0);
 }
}

static void gps_hud_draw_compact(struct HudBox b,int base_alpha,int fix,int heading,int dm){
 int mid_y=b.y+38;
 gps_dial_mini(b.x+15,mid_y,7,heading,!fix);
 if(!fix){
  box_text(b.x+27,b.y+28,b.w-37,20,0,ui_tr("No fix"),C_MUTED);
  return;
 }
 char hdg[20]="";
 if(heading<0)copystr(hdg,sizeof(hdg),"--");
 else{gps_heading_degrees(hdg,sizeof(hdg),heading);appendstr(hdg,sizeof(hdg)," ");appendstr(hdg,sizeof(hdg),gps_cardinal_text(heading));}
 box_text(b.x+24,b.y+28,52,20,0,hdg,heading<0?C_MUTED:C_WHITE);
 hud_rect_ink(b.x+78,b.y+33,1,11,C_BORDER);
 if(dm<0){
  box_text(b.x+80,b.y+28,50,20,0,"--",C_MUTED);
 }else{
  char acc[16];gps_accuracy_text(acc,sizeof(acc),dm);
  u16 col=gps_error_colour(dm);
  int pm=5,gap=2,tw=width(acc,0),total=pm+gap+tw,sx=b.x+80+(50-total)/2;
  int origin=box_text_origin(b.y+28,20,0,"0");
  gps_plus_minus(sx,origin+4,pm,col);
  label(sx+pm+gap,origin,0,acc,col,0);
 }
 hud_rect_ink(b.x+132,b.y+33,1,11,C_BORDER);
 char sc[8]="";append_int(sc,sizeof(sc),gps.sats>0?gps.sats:0);
 int bw=8,gap=2,sw=width(sc,0),sx=b.x+134+(30-(bw+gap+sw))/2;
 int origin=box_text_origin(b.y+28,20,0,"0");
 gps_signal_bars(sx,origin+2,fix,gps.sats,dm);
 label(sx+bw+gap,origin,0,sc,C_MUTED,0);
 (void)base_alpha;
}

static void gps_hud_draw_medium(struct HudBox b,int fix,int heading,int dm,int show_nofix_here){
 gps_dial(b.x+35,b.y+57,24,heading,!fix);
 int rx=b.x+66,rw=b.w-74;
 /* Row 1: Bold degree heading + accented cardinal direction on one baseline. */
 if(heading<0){
  box_text(rx,b.y+32,rw,16,3,"--",C_MUTED);
 }else{
  char deg[12];gps_heading_degrees(deg,sizeof(deg),heading);
  const char*card=gps_cardinal_text(heading);
  int dw=width(deg,3),cw=width(card,0),gap=4,total=dw+gap+cw;
  int sx=rx+(rw-total)/2;
  int d_org=box_text_origin(b.y+32,16,3,"0");
  int c_org=d_org+3;
  label(sx,d_org,3,deg,C_WHITE,0);
  label(sx+dw+gap,c_org,0,card,C_CYAN,0);
 }
 /* Row 2: Colour-coded accuracy with crisp drawn +/- sign on digit bounds. */
 if(dm<0){
  box_text(rx,b.y+50,rw,14,1,"--",C_MUTED);
 }else{
  char acc[16];gps_accuracy_text(acc,sizeof(acc),dm);
  u16 col=gps_error_colour(dm);
  int pm=7,gap=3,aw=width(acc,1),total=pm+gap+aw,sx=rx+(rw-total)/2;
  int origin=box_text_origin(b.y+50,14,1,"0");
  gps_plus_minus(sx,origin+4,pm,col);
  label(sx+pm+gap,origin,1,acc,col,0);
 }
 /* Row 3: Rising signal bars + satellite count (RTL-mirrored, graceful fit for wide locales). */
 int rtl=ui_language_rtl();
 if(fix&&gps.sats>0){
  char sats[48]="";appendstr(sats,sizeof(sats),ui_tr("Satellites: "));append_int(sats,sizeof(sats),gps.sats);
  int sw=width(sats,0),bw=8,gap=4;
  int origin=box_text_origin(b.y+66,14,0,"0");
  if(bw+gap+sw<=rw){
   int sx=rx+(rw-(bw+gap+sw))/2;
   if(rtl){
    label(sx,origin,0,sats,C_MUTED,0);
    gps_signal_bars(sx+sw+gap,origin+2,fix,gps.sats,dm);
   }else{
    gps_signal_bars(sx,origin+2,fix,gps.sats,dm);
    label(sx+bw+gap,origin,0,sats,C_MUTED,0);
   }
  }else if(sw<=rw){
   label(rx+(rw-sw)/2,origin,0,sats,C_MUTED,0);
  }else{
   compact_fit(rx,b.y+68,rw,0,sats,C_MUTED);
  }
 }else if(show_nofix_here){
  box_text(rx,b.y+66,rw,14,0,ui_tr("No fix"),C_MUTED);
 }else{
  int bw=8,gap=4,dw=width("--",0),sx=rx+(rw-(bw+gap+dw))/2;
  int origin=box_text_origin(b.y+66,14,0,"0");
  gps_signal_bars(sx,origin+2,0,0,-1);
  label(sx+bw+gap,origin,0,"--",C_MUTED,0);
 }
}

static void gps_hud_draw_tray(struct HudBox b,int fix){
 int tx=b.x+6,ty=b.y+84,tw=b.w-12,th=37;
 u16 rim=appearance_role(AP_BORDER,theme_resolved?rgb(56,78,102):rgb(154,174,196));
 u16 fill_c=appearance_role(AP_HUD,theme_resolved?rgb(10,18,29):rgb(220,231,243));
 round_rect(tx,ty,tw,th,5,rim,5);
 round_rect(tx+1,ty+1,tw-2,th-2,4,fill_c,9);
 int ix=tx+6,iw=tw-12;
 char alt[16];
 if(fix&&gps.alt_valid)gps_altitude_text(alt,sizeof(alt),gps.alt_dm);
 else copystr(alt,sizeof(alt),"--");
 gps_tray_row(ix,ty+0,iw,ui_tr("Altitude"),alt,fix&&gps.alt_valid?C_WHITE:C_MUTED);
 if(fix){
  char lat[24],lon[24];
  gps_coordinate_text(lat,sizeof(lat),gps.lat,'N','S');
  gps_coordinate_text(lon,sizeof(lon),gps.lon,'E','W');
  gps_tray_row(ix,ty+12,iw,ui_tr("Lat"),lat,C_WHITE);
  gps_tray_row(ix,ty+24,iw,ui_tr("Lon"),lon,C_WHITE);
 }else{
  box_text(ix,ty+13,iw,22,0,ui_tr("No fix"),C_MUTED);
 }
}

/* ---------- Right Pane: Weather Panel (pref.right_pane == 0) ---------- */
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
static void wx_hud_draw_blank(struct HudBox b,u8 state,int compact){
 const char*title=state==WX_PANEL_GPS?ui_tr("Acquiring GPS"):state==WX_PANEL_OFF?ui_tr("Weather is off"):
  state==WX_PANEL_EXPIRED?ui_tr("Forecast expired"):ui_tr("No forecast synced");
 const char*sub=state==WX_PANEL_GPS?"":state==WX_PANEL_OFF?ui_tr("Enable in ClioPlay Link"):ui_tr("Sync from Link to update");
 u16 tcol=state==WX_PANEL_EXPIRED?C_WARN:(state==WX_PANEL_OFF?C_MUTED:C_WHITE);
 if(compact){
  box_text(b.x+8,b.y+28,b.w-16,20,0,title,tcol);
  return;
 }
 int body_top=b.y+28,body_h=b.h-32;
 if(body_h<30)return;
 int cy=body_top+(body_h-28)/2;
 compact_center(b.x+b.w/2,cy,b.w-16,1,title,tcol);
 compact_center(b.x+b.w/2,cy+16,b.w-16,0,sub,C_MUTED);
}
/* Compact micro-icons (9x9) for the telemetry strip: 0=raindrop, 1=wind, 2=eye */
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
static void wx_format_wind_compact(char*b,unsigned cap,u16 kmh){
 b[0]=0;
 if(display_imperial()){
  u32 mph=udiv32((u32)kmh*621u+500u,1000u);
  append_int(b,cap,(int)mph);appendstr(b,cap,"mph");
 }else{
  append_int(b,cap,(int)kmh);appendstr(b,cap,"kmh");
 }
}
static void wx_format_vis_compact(char*b,unsigned cap,u16 vis_10m){
 b[0]=0;
 u32 m=(u32)vis_10m*10u;
 if(display_imperial()){
  if(m<1609u){u32 yd=udiv32(m*1094u+500u,1000u);yd=((yd+25u)/50u)*50u;if(yd<50u)yd=50u;append_int(b,cap,(int)yd);appendstr(b,cap,"yd");}
  else{u32 mi=udiv32(m+804u,1609u);if(mi<1u)mi=1u;append_int(b,cap,(int)mi);appendstr(b,cap,"mi");}
 }else{
  if(m<1000u){u32 rm=((m+25u)/50u)*50u;if(rm<50u)rm=50u;append_int(b,cap,(int)rm);appendstr(b,cap,"m");}
  else{u32 km=udiv32(m+500u,1000u);if(km<1u)km=1u;append_int(b,cap,(int)km);appendstr(b,cap,"km");}
 }
}
static void wx_hud_draw_compact(struct HudBox b,const struct ForecastPanelSnapshot*s){
 if(s->state!=WX_PANEL_OK){wx_hud_draw_blank(b,s->state,1);return;}
 /* Evenly spaced, centered 3-column telemetry row: Precipitation | Wind | Visibility. */
 char txt[3][16]={"--","--","--"};
 u16 col[3]={C_MUTED,C_MUTED,C_MUTED};
 u16 icol[3]={C_MUTED,C_MUTED,C_MUTED};
 if(s->has_pop){
  txt[0][0]=0;append_int(txt[0],sizeof(txt[0]),s->pop_pct);appendstr(txt[0],sizeof(txt[0]),"%");
  col[0]=s->pop_pct>=10u?C_CYAN:C_WHITE;
  icol[0]=s->pop_pct>=10u?C_CYAN:C_MUTED;
 }
 if(s->has_wind){
  wx_format_wind_compact(txt[1],sizeof(txt[1]),s->wind_kmh);
  col[1]=s->wind_kmh>=55u?C_WARN:C_WHITE;
  icol[1]=s->wind_kmh>=55u?C_WARN:C_MUTED;
 }
 if(s->has_vis){
  wx_format_vis_compact(txt[2],sizeof(txt[2]),s->vis_10m);
  col[2]=s->vis_10m<100u?C_WARN:C_WHITE;
  icol[2]=s->vis_10m<100u?C_WARN:C_MUTED;
 }
 int base_y=box_text_origin(b.y+28,20,0,"0");
 int iw[3]={7,9,9},cw[3],sum_w=0;
 for(int i=0;i<3;i++){cw[i]=iw[i]+2+width(txt[i],0);sum_w+=cw[i];}
 int inner_x=b.x+6,inner_w=b.w-12;
 int spare=inner_w-sum_w;
 int pad=(spare>0)?spare/3:0;
 int col_w[3];
 for(int i=0;i<3;i++)col_w[i]=cw[i]+pad;
 int rem_px=inner_w-(col_w[0]+col_w[1]+col_w[2]);
 if(rem_px>0)col_w[1]+=rem_px;
 int cx=inner_x;
 for(int i=0;i<3;i++){
  if(i>0)hud_rect_ink(cx,b.y+32,1,12,C_BORDER);
  int sx=cx+(col_w[i]-cw[i])/2;
  if(sx<cx+2)sx=cx+2;
  wx_draw_micro_icon(sx,b.y+34,i,icol[i]);
  compact_fit(sx+iw[i]+2,base_y,cx+col_w[i]-(sx+iw[i]+2)-1,0,txt[i],col[i]);
  cx+=col_w[i];
 }
}
static void wx_hud_draw_slots_row(struct HudBox b,const struct ForecastPanelSnapshot*s,int row_y,int first_slot){
 static const char*lbls[6]={"+1h","+2h","+3h","+4h","+5h","+6h"};
 hud_rect_ink(b.x+8,row_y,b.w-16,1,C_BORDER);
 int col_w=(b.w-12)/3;
 for(int i=0;i<3;i++){
  int si=first_slot+i;
  int cx=b.x+6+i*col_w;
  if(i>0)hud_rect_ink(cx,row_y+4,1,28,C_BORDER);
  compact_center(cx+col_w/2,row_y+3,col_w-4,0,lbls[si],C_MUTED);
  const struct ForecastPanelSlot*sl=&s->slot[si];
  if(!sl->valid){
   compact_center(cx+col_w/2,row_y+18,col_w-4,0,"--",C_MUTED);
   continue;
  }
  char tb[12]="";
  if(sl->has_temp)wx_format_temp_short(tb,sizeof(tb),sl->temp_dc,0);
  int has_ic=(sl->cond<=LW_COND_ICE);
  int tw2=tb[0]?width(tb,0):0;
  int total=(has_ic?15:0)+((has_ic&&tb[0])?2:0)+tw2;
  int sx=cx+(col_w-total)/2;if(sx<cx+2)sx=cx+2;
  if(has_ic){lw_draw_glyph(sx,row_y+16,sl->moon?LW_ICON_MOON:sl->cond,hud_ink_alpha);sx+=17;}
  if(tb[0])compact_fit(sx,row_y+18,cx+col_w-sx-1,0,tb,C_WHITE);
 }
}
static void wx_hud_draw_medium(struct HudBox b,const struct ForecastPanelSnapshot*s){
 if(s->state!=WX_PANEL_OK){wx_hud_draw_blank(b,s->state,0);return;}
 wx_hud_draw_slots_row(b,s,b.y+50,0);
}
static void wx_hud_draw_tray(struct HudBox b,const struct ForecastPanelSnapshot*s){
 if(s->state!=WX_PANEL_OK)return;
 wx_hud_draw_slots_row(b,s,b.y+88,3);
}

/* Render the unified expandable Clock + Right Pane (Weather / Live GPS). */
static void gps_hud_draw(struct HudBox b,const struct HudCard*c,const struct HudTween*t){
 int ink_a=hud_ink_alpha;
 int full_a=(16*b.a+128)>>8;
 if(full_a<=0)return;
 int body_a=(t->target.flags!=t->previous.flags)?ink_a:full_a;
 int target_mode=t->target.value,prev_mode=t->previous.value;
 int has_temp=c->detail[0]!=0,has_clock=local_clock_minutes()>=0;
 const char*time_text=t->target.title[0]?t->target.title:c->title;
 if(target_mode<=GPS_HUD_MIN){
  hud_draw_clock_header(b,&t->target,time_text,target_mode==GPS_HUD_MIN);
 }else if(b.w<120){
  hud_ink_alpha=full_a;
  compact_center(b.x+b.w/2,b.y+4,b.w-10,3,time_text,has_clock?C_WHITE:C_MUTED);
 }else{
  struct HudClockLayout layout=hud_clock_header_layout(b,1);
  if(b.w>=108){
   int q=hud_ease((u32)(b.w-108),22);
   hud_ink_alpha=(full_a*q+128)>>8;
   if(hud_ink_alpha){
    hud_rect_ink(layout.divider_x,b.y+7,1,12,C_BORDER);
    if(has_temp){
     /* Symmetric outer padding (10 px, matching the clock's right margin). */
     if(c->kind&&b.w>=156){
      int left=b.x+b.w/2<W/2;
      int ix=left?(layout.divider_x+7):(b.x+10);
      int tx=left?(ix+17+(b.x+b.w-8-(ix+17))/2):(ix+17+(layout.divider_x-4-(ix+17))/2);
      lw_draw_icon(ix,b.y+6,(u8)(c->kind-1u),hud_ink_alpha);
      compact_center(tx,b.y+6,b.w-122,0,c->detail,C_MUTED);
     }else compact_center(layout.temp_x,b.y+6,b.w-96,0,c->detail,C_MUTED);
    }else if(b.w>=126){
     int gq=hud_ease((u32)(b.w-126),24);
     hud_ink_alpha=(hud_ink_alpha*gq+128)>>8;
     if(hud_ink_alpha&&c->flags==2)box_text(layout.temp_x-35,b.y,70,27,0,ui_tr("Phone"),C_CYAN);
     else if(hud_ink_alpha)compact_center(layout.temp_x,b.y+6,b.w-96,0,ui_tr(c->flags?"GPS":"Weather"),C_CYAN);
    }
   }
  }
  hud_ink_alpha=full_a;
  if(c->flags==2&&target_mode==GPS_HUD_FULL)box_text(layout.time_x-39,b.y,78,27,3,time_text,has_clock?C_WHITE:C_MUTED);
  else compact_center(layout.time_x,b.y+4,78,3,time_text,has_clock?C_WHITE:C_MUTED);
 }
 /* Horizontal hairline separator below header when expanded past 32 px. */
 if(b.h<34)return;
 int sep_q=hud_ease((u32)(b.h-32),14);
 hud_ink_alpha=(full_a*sep_q+128)>>8;
 if(hud_ink_alpha)hud_rect_ink(b.x+8,b.y+27,b.w-16,1,C_BORDER);

 int pane=c->flags;
 if(target_mode<=GPS_HUD_MIN){
  pane=t->clock_body_pane;
  prev_mode=t->clock_body_mode;
  body_a=full_a;
  /* Keep the original layout inside the shrinking card's clip. */
  if(!pref.top_swap)b.x+=b.w-GPS_HUD_W;
  b.w=GPS_HUD_W;
 }
 if(pane==2){call_draw(b,target_mode,prev_mode,body_a);return;}
 if(!pane){
  const struct ForecastPanelSnapshot*snap=forecast_panel_snapshot(hud_now_ms());
  if(snap->state!=WX_PANEL_OK){
   if((target_mode==GPS_HUD_COMPACT||prev_mode==GPS_HUD_COMPACT)&&b.h>=34&&b.h<68){
    int strip_q=b.h<48?hud_ease((u32)(b.h-34),14):(b.h<=54?256:256-hud_ease((u32)(b.h-54),14));
    hud_ink_alpha=(body_a*strip_q+128)>>8;
    if(hud_ink_alpha)wx_hud_draw_blank(b,snap->state,1);
   }else if((target_mode>=GPS_HUD_MEDIUM||prev_mode>=GPS_HUD_MEDIUM)&&b.h>=58){
    int mid_q=hud_ease((u32)(b.h-58),30);
    hud_ink_alpha=(body_a*mid_q+128)>>8;
    if(hud_ink_alpha)wx_hud_draw_blank(b,snap->state,0);
   }
   hud_ink_alpha=full_a;
   return;
  }
  /* Progressive weather panel disclosure:
   * Compact (50px): Precip | Wind | Visibility stays anchored at top across all 3 sizes;
   * Medium (88px): adds +1h | +2h | +3h row; Full (126px): adds +4h | +5h | +6h row. */
  if(b.h>=34){
   int strip_q=b.h<48?hud_ease((u32)(b.h-34),14):256;
   hud_ink_alpha=(body_a*strip_q+128)>>8;
   if(hud_ink_alpha)wx_hud_draw_compact(b,snap);
  }
  if((target_mode>=GPS_HUD_MEDIUM||prev_mode>=GPS_HUD_MEDIUM)&&b.h>=58){
   int mid_q=hud_ease((u32)(b.h-58),30);
   hud_ink_alpha=(body_a*mid_q+128)>>8;
   if(hud_ink_alpha)wx_hud_draw_medium(b,snap);
  }
  if((target_mode==GPS_HUD_FULL||prev_mode==GPS_HUD_FULL)&&b.h>=92){
   int tray_q=hud_ease((u32)(b.h-92),32);
   hud_ink_alpha=(body_a*tray_q+128)>>8;
   if(hud_ink_alpha)wx_hud_draw_tray(b,snap);
  }
  hud_ink_alpha=full_a;
  return;
 }

 int fix=gps.fix,heading=gps_panel_heading(),dm=gps_accuracy_dm();
 /* Compact popup strip (50 px) — only shown when entering, in, or leaving COMPACT. */
 if((target_mode==GPS_HUD_COMPACT||prev_mode==GPS_HUD_COMPACT)&&b.h>=34&&b.h<68){
  int strip_q=b.h<48?hud_ease((u32)(b.h-34),14):(b.h<=54?256:256-hud_ease((u32)(b.h-54),14));
  hud_ink_alpha=(body_a*strip_q+128)>>8;
  if(hud_ink_alpha)gps_hud_draw_compact(b,body_a,fix,heading,dm);
 }
 /* The compass remains in place as the lower tray folds or opens. */
 if((target_mode>=GPS_HUD_MEDIUM||prev_mode>=GPS_HUD_MEDIUM)&&b.h>=58){
  int mid_q=hud_ease((u32)(b.h-58),30);
  hud_ink_alpha=(body_a*mid_q+128)>>8;
  if(hud_ink_alpha)gps_hud_draw_medium(b,fix,heading,dm,0);
 }
 /* Recessed Altitude / Lat / Lon tray (126 px driving mode). */
 if((target_mode==GPS_HUD_FULL||prev_mode==GPS_HUD_FULL)&&b.h>=92){
  int tray_q=hud_ease((u32)(b.h-92),32);
  hud_ink_alpha=(body_a*tray_q+128)>>8;
  if(hud_ink_alpha)gps_hud_draw_tray(b,fix);
 }
 hud_ink_alpha=full_a;
}
