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
static u16 dash_g_ink(int v){
 return v<0?dash_red():v>0?dash_green():C_MUTED;
}
/* Sample each screen column once. Cover the interval between successive
 * half-pixel boundaries so even steep slopes stay continuous. */
static void dash_g_trace(int x,int w,int zero,int span,int scale,u32 now){
 int pos[DYN_BINS],height[DYN_BINS],slope[DYN_BINS]={0};
 int age=(s32)(now-dynamics.received);
 int progress=pref.dash_motion==2||!dynamics.bin[DYN_BINS-2].valid?256:
  hud_ease(age<0?0:(u32)age,pref.dash_motion?160:280);
 int step=(w-6)/(DYN_BINS-1);
 int end=x+w-4,offset=step*(256-progress)/256;
 for(int i=0;i<DYN_BINS;i++){
  pos[i]=x+3+i*(w-7)/(DYN_BINS-1)+offset;
  height[i]=dynamics.bin[i].value*(span-2)*8/scale;
 }
 for(int i=1;i<DYN_BINS-1;i++)
  if(dynamics.bin[i-1].valid&&dynamics.bin[i].valid&&dynamics.bin[i+1].valid)
   slope[i]=dash_g_slope(height[i]-height[i-1],height[i+1]-height[i]);
 for(int i=1;i<DYN_BINS;i++){
  if(!dynamics.bin[i-1].valid||!dynamics.bin[i].valid)continue;
  int previous=height[i-1],len=pos[i]-pos[i-1];
  for(int px=pos[i-1];px<pos[i]&&px<=end;px++){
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
 for(int i=0;i<DYN_BINS;i++)if(dynamics.bin[i].valid&&pos[i]<=end){
  int newest=i==DYN_BINS-1;
  int sx=pos[i]*8+4,sy=zero*8+4-height[i];
  u16 ink=dash_g_ink(dynamics.bin[i].value);
  if(newest)gps_ring(sx,sy,31,0,ink,4);
  gps_ring(sx,sy,newest?19:11,0,ink,15);
 }
}
static void dash_dynamics(struct HudBox b,u32 now){
 int live=gps.fix&&dynamics_fresh(now),v=live?dynamics.value:0;
 int compact=b.h<140,tall=b.h>=176;
 int head=tall?28:compact?20:24,read=tall?42:compact?25:32;
 int peaks=tall?46:compact?33:37;
 int x=b.x+12,w=b.w-24,cx=b.x+b.w/2,foot=b.y+b.h-peaks;
 const char*title=ui_tr("Driving dynamics");
 int tag=width("10 s",0);
 int room=w-tag-6;
 if(width(title,0)>room)room=w;
 dash_line(x,b.y,room,head,dash_fit(title,room,tall?3:1),title,dash_accent());
 if(room<w)dash_line(x+w-tag,b.y,tag,head,0,"10 s",C_MUTED);
 dash_rule(b,b.y+head);
 char text[16];
 if(live)dash_g_text(text,v);
 const char*value=live?text:ui_tr("Waiting for GPS");
 call_text(x,b.y+head+1,w,read,dash_fit(value,w,live?(tall?5:compact?3:4):1),value,live?C_WHITE:C_MUTED);
 /* Shared scale for the current reading and the trailing samples. Extend
  * it only when an observation exceeds the normal half-g range. */
 int scale=50;
 if(live)for(int i=0;i<DYN_BINS;i++){
  if(!dynamics.bin[i].valid)continue;
  int a=iabs32(dynamics.bin[i].value);
  if(a>scale)scale=a<=100?100:125;
 }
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
  round_rect(x,zero,w,1,0,C_MUTED,6);
  if(live&&span>=3&&w>=32)dash_g_trace(x,w,zero,span,scale,now);
 }
 dash_rule(b,foot);
 dash_divider(cx,foot+5,peaks-10);
 dash_g_text(text,dynamics.low);
 dash_metric(b.x+4,foot,b.w/2-4,peaks,ui_tr("Max braking"),dynamics.low?text:"--",dynamics.low?dash_red():C_MUTED);
 dash_g_text(text,dynamics.high);
 dash_metric(cx,foot,b.w/2-4,peaks,ui_tr("Max accel."),dynamics.high?text:"--",dynamics.high?dash_green():C_MUTED);
}
