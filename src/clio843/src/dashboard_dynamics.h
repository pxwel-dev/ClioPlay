/* The same glass, content clips, page transitions and dock dots as Trip computer. */
static void dash_g_text(char*b,int v){
 int a=iabs32(v);
 b[0]=0;
 if(v)appendstr(b,16,v<0?"-":"+");
 append_int(b,16,a/100);appendstr(b,16,".");
 if(a%100<10)appendstr(b,16,"0");
 append_int(b,16,a%100);appendstr(b,16," g");
}
static int dash_g_extent(int v,int span,int scale){
 int px=(iabs32(v)*span+scale/2)/scale;
 return px?px:1;
}
/* Monotone cubic Hermite joins. Limiting each tangent to the smaller
 * adjacent slope keeps extrema on measured points, even through reversals. */
static int dash_g_slope(int a,int b){
 if((a<0)!=(b<0))return 0;
 return iabs32(a)<iabs32(b)?a:b;
}
static int dash_g_curve(int a,int b,int ma,int mb,int t){
 /* Horner evaluation in Q8 with subpixel endpoints. */
 int d=b-a;
 int q=(ma+mb-2*d)*t+(3*d-2*ma-mb)*256;
 int v=a+(((((q*t)>>8)+ma*256)*t+32768)>>16);
 int lo=a<b?a:b,hi=a>b?a:b;
 return v<lo?lo:v>hi?hi:v;
}
static void dash_g_scale_text(char*b,int scale,int sign){
 b[0]=0;
 if(sign)appendstr(b,8,sign<0?"-":"+");
 append_int(b,8,scale/100);appendstr(b,8,".");
 int frac=scale%100;
 if(frac%10==0)append_int(b,8,frac/10);
 else{
  if(frac<10)appendstr(b,8,"0");
  append_int(b,8,frac);
 }
}
static void dash_g_corner_label(int x,int y,const char*text){
 struct Ink a=*ink_bounds(text,0);
 label(x-a.l,y-a.t,0,text,C_MUTED,0);
}
static u16 dash_g_ink(int v){
 return v<0?dash_red():v>0?dash_green():C_MUTED;
}
static int dash_g_progress(u32 now){
 if(!dynamics.scroll||pref.dash_motion==2)return 256;
 s32 age=(s32)(now-dynamics.received);
 return hud_ease(age<0?0:(u32)age,pref.dash_motion?160:280);
}
static int dash_g_scale(int previous){
 int peak=previous&&dynamics.departing.valid?iabs32(dynamics.departing.value):0;
 for(int i=0;i<DYN_BINS-previous;i++)if(dynamics.bin[i].valid){
  int a=iabs32(dynamics.bin[i].value);
  if(a>peak)peak=a;
 }
 return peak<=50?50:peak<=100?100:125;
}
/* As with track titles, draw outgoing and incoming data over the same live
 * glass. Index zero is the departing sample, never an extra history bin. */
static void dash_g_trace(int x,int w,int zero,int span,int scale,u32 now){
 int pos[DYN_BINS+1],height[DYN_BINS+1],slope[DYN_BINS+1]={0};
 int q=dash_g_progress(now),start=x+3,end=x+w-4;
 int valid[DYN_BINS+1],old_scale=q<256?dash_g_scale(1):scale;
 int left=clip_x,right=clip_right;
 if(clip_x<x)clip_x=x;
 if(clip_right>x+w)clip_right=x+w;
 for(int i=0;i<=DYN_BINS;i++){
  int from=start+i*(w-7)/(DYN_BINS-1);
  int to=start+(i-1)*(w-7)/(DYN_BINS-1);
  pos[i]=hud_lerp(from,to,q);
  valid[i]=i?dynamics.bin[i-1].valid:q<256&&dynamics.departing.valid;
  int value=i?dynamics.bin[i-1].value:dynamics.departing.value;
  /* Interpolate shared samples between the two scales. The outgoing
   * peak never uses a smaller range than the one it was drawn with. */
  int h=value*(span-2)*8;
  height[i]=i==0?h/old_scale:i==DYN_BINS||old_scale==scale?h/scale:
   hud_lerp(h/old_scale,h/scale,q);
 }
 for(int i=1;i<DYN_BINS;i++)if(valid[i-1]&&valid[i]&&valid[i+1]){
  int m=dash_g_slope(height[i]-height[i-1],height[i+1]-height[i]);
  /* An endpoint becomes an interior point (or vice versa) during a slide. */
  slope[i]=i==1?hud_lerp(m,0,q):i==DYN_BINS-1?hud_lerp(0,m,q):m;
 }
 for(int i=1;i<=DYN_BINS;i++){
  if(!valid[i-1]||!valid[i])continue;
  int len=pos[i]-pos[i-1],first=pos[i-1]<start?start:pos[i-1];
  if(first>=pos[i]||first>=end)continue;
  int previous=dash_g_curve(height[i-1],height[i],slope[i-1],slope[i],(first-pos[i-1])*256/len);
  for(int px=first;px<pos[i]&&px<end;px++){
   int t=((px-pos[i-1]+1)*256)/len;
   int next=dash_g_curve(height[i-1],height[i],slope[i-1],slope[i],t);
   int mid=(previous+next)/2;
   u16 colour=dash_g_ink(mid);
   int size=iabs32(mid)/8;
   if(size)round_rect(px,mid>0?zero-size:zero,1,size,0,colour,3);
   int a=zero*8+4-previous,b=zero*8+4-next;
   int top=(a<b?a:b)-6,bottom=(a>b?a:b)+6;
   for(int y=top/8;y*8<bottom;y++){
    int lo=y*8>top?y*8:top,hi=y*8+8<bottom?y*8+8:bottom;
    blend_pixel(px,y,colour,((hi-lo)*15+4)/8);
   }
   previous=next;
  }
 }
 for(int i=DYN_BINS-1;i<=DYN_BINS;i++)if(valid[i]&&pos[i]>=start&&pos[i]<=end){
  int accent=i==DYN_BINS?q:256-q;
  if(!accent)continue;
  int sx=pos[i]*8+4,sy=zero*8+4-height[i];
  u16 ink=dash_g_ink(dynamics.bin[i-1].value);
  int core=(accent*15+128)/256;
  if(accent>=32)gps_ring(sx,sy,31,0,ink,(accent+32)/64);
  if(core)gps_ring(sx,sy,11+(accent+16)/32,0,ink,core);
 }
 clip_x=left;clip_right=right;
}
static void dash_g_run_text(char*b,u16 ds){
 if(!ds){copystr(b,16,"--");return;}
 b[0]=0;
 append_int(b,16,ds/10);appendstr(b,16,".");
 append_int(b,16,ds%10);appendstr(b,16," s");
}
static void dash_dynamics_times(struct HudBox b,int right_pad){
 int compact=b.h<140,tall=b.h>=176;
 int head=tall?28:compact?20:24;
 int foot_h=tall?28:compact?20:24;
 int x=b.x+12,hw=b.w-24,w=b.w-24-right_pad;
 int imp=display_imperial();
 const char*title=ui_tr("Driving dynamics");
 const char*unit=imp?"mph":"km/h";
 int tag=width(unit,0),room=hw-tag-6;
 if(width(title,0)>room)room=hw;
 dash_line(x,b.y,room,head,dash_fit(title,room,tall?3:1),title,dash_accent());
 if(room<hw)dash_line(x+hw-tag,b.y,tag,head,0,unit,C_MUTED);
 dash_rule(b,b.y+head);

 static const char*const imp_lbl[4]={"0-30","0-60","30-50","50-70"};
 static const char*const met_lbl[4]={"0-50","0-100","50-80","80-110"};
 const char*const*lbls=imp?imp_lbl:met_lbl;
 int base=imp?0:4;
 int gx=b.x+6,gw=b.w-12-right_pad,half=gw/2;
 int grid_h=b.h-head-foot_h;
 int r1=grid_h/2,r2=grid_h-r1,y1=b.y+head,y2=y1+r1;
 dash_divider(gx+half,y1+6,r1-12);
 dash_rule(b,y2);
 dash_divider(gx+half,y2+6,r2-12);
 for(int i=0;i<4;i++){
  char val[16];
  u16 ds=dynamics.best_run[base+i];
  dash_g_run_text(val,ds);
  int cx=gx+(i%2)*half,cw=i%2?gw-half:half;
  int cy=i<2?y1:y2,ch=i<2?r1:r2;
  dash_metric(cx,cy,cw,ch,lbls[i],val,ds?dash_accent():C_MUTED);
 }
 int fy=b.y+b.h-foot_h;
 dash_rule(b,fy);
 char corner[16]="--";
 if(dynamics.corner_peak){
  corner[0]=0;
  appendstr(corner,sizeof(corner),"~");
  append_int(corner,sizeof(corner),dynamics.corner_peak/100);
  appendstr(corner,sizeof(corner),".");
  if(dynamics.corner_peak%100<10)appendstr(corner,sizeof(corner),"0");
  append_int(corner,sizeof(corner),dynamics.corner_peak%100);
  appendstr(corner,sizeof(corner)," g");
 }
 struct HudBox pb=b;pb.w-=right_pad;
 dash_pair(pb,fy,foot_h,ui_tr("Max cornering"),corner,dynamics.corner_peak?dash_accent():C_MUTED);
}
static void dash_dynamics(struct HudBox b,int page,int pages,u32 now){
 int right_pad=pages>1?8:0;
 if(page){dash_dynamics_times(b,right_pad);return;}
 int live=gps.fix&&dynamics_fresh(now),v=live?dynamics.value:0;
 int compact=b.h<140,tall=b.h>=176;
 int head=tall?28:compact?20:24,read=tall?42:compact?25:32;
 int peaks=tall?46:compact?33:37;
 int x=b.x+12,hw=b.w-24,w=b.w-24-right_pad,cx=x+w/2,foot=b.y+b.h-peaks;
 const char*title=ui_tr("Driving dynamics");
 int tag=width("30 s",0);
 int room=hw-tag-6;
 if(width(title,0)>room)room=hw;
 dash_line(x,b.y,room,head,dash_fit(title,room,tall?3:1),title,dash_accent());
 if(room<hw)dash_line(x+hw-tag,b.y,tag,head,0,"30 s",C_MUTED);
 dash_rule(b,b.y+head);
 char text[16];
 if(live)dash_g_text(text,v);
 const char*value=live?text:ui_tr("Waiting for GPS");
 u16 live_ink=!live?C_MUTED:v>0?dash_green():v<0?dash_red():C_WHITE;
 if(!live||!dash_sport_digits()||!sp_reading(x,b.y+head+1,w,read,tall?2:compact?0:1,value,live_ink,0))
  call_text(x,b.y+head+1,w,read,dash_fit(value,w,live?(tall?5:compact?3:4):1),value,live_ink);
 /* Shared scale for the current reading and the trailing samples. Extend
  * it only when an observation exceeds the normal half-g range. */
 int scale=live?dash_g_scale(0):50;
 int gauge=b.y+head+read+6;
 round_rect(x,gauge-2,w,4,2,C_MUTED,4);
 if(v){
  int fill_w=dash_g_extent(v,w/2,scale);
  round_rect(cx-(v<0?fill_w:0),gauge-2,fill_w,4,fill_w>3?2:0,v<0?dash_red():dash_green(),15);
 }
 round_rect(cx-1,gauge-5,2,10,1,C_WHITE,14);
 int top=gauge+(tall?12:8),bottom=foot-(tall?6:3),zero=(top+bottom)/2;
 int span=(bottom-top)/2;
 if(span>0){
  int y_hi=span>=3?zero-(span-2):top,y_lo=span>=3?zero+(span-2):bottom;
  if(span>=4){
   round_rect(x,y_hi,w,1,0,C_MUTED,3);
   round_rect(x,y_lo,w,1,0,C_MUTED,3);
   int plot_w=w-7;
   if(plot_w>=30){
    int gh=y_lo-y_hi+1;
    for(int step=1;step<=2;step++){
     int vx=x+3+(step*plot_w+1)/3;
     round_rect(vx,y_hi,1,gh,0,C_MUTED,3);
    }
   }
  }
  round_rect(x,zero,w,1,0,C_MUTED,7);
  if(live&&span>=3&&w>=32)dash_g_trace(x,w,zero,span,scale,now);
  if(span>=16&&w>=80){
   int q=live?dash_g_progress(now):256;
   int old_scale=live&&q<256?dash_g_scale(1):scale;
   int shown=q<128?old_scale:scale;
   int save=hud_ink_alpha;
   if(old_scale!=scale&&q<256)hud_ink_alpha=save*(128+iabs32(q-128))/256;
   char hi_lbl[8],lo_lbl[8];
   dash_g_scale_text(hi_lbl,shown,1);
   dash_g_scale_text(lo_lbl,shown,-1);
   struct Ink lo_a=*ink_bounds(lo_lbl,0);
   dash_g_corner_label(x+2,y_hi+2,hi_lbl);
   dash_g_corner_label(x+2,y_lo-1-lo_a.h,lo_lbl);
   hud_ink_alpha=save;
  }
 }
 dash_rule(b,foot);
 int fw=b.w-8-right_pad,fmid=b.x+4+fw/2;
 dash_divider(fmid,foot+5,peaks-10);
 dash_g_text(text,dynamics.low);
 dash_metric(b.x+4,foot,fw/2,peaks,ui_tr("Max braking"),dynamics.low?text:"--",dynamics.low?dash_red():C_MUTED);
 dash_g_text(text,dynamics.high);
 dash_metric(fmid,foot,fw-fw/2,peaks,ui_tr("Max accel."),dynamics.high?text:"--",dynamics.high?dash_green():C_MUTED);
}
