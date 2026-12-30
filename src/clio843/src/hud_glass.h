/* Area-filtered RGB565 frost with a wider, separable background blend.
 * Cache unchanged backdrop samples; preserve fractions until final rounding.
 * Screen-anchored dithering only at the final glass write; no full-screen blur. */
struct HudBox {int x,y,w,h,a;}; /* opacity in Q8 */
struct HudCard {
 struct HudBox box;
 int kind, flags, value;
 u16 ink;u8 message_prefix;
 char title[193], detail[112], tag[24], badge[24], connection[96], feedback[112], traffic_title[193], traffic_detail[112], traffic_hint[160];
 u32 traffic_serial,suggestion_serial,parking_serial,stop_serial,favourite_serial;
};
struct HudTween {
 struct HudBox from;
 struct HudCard target, previous;
 u32 position_at, content_at, fast_content_at;
 int seen;
 u16 pos_delay;
 u8 clock_body_pane,clock_body_mode;
};
enum {HC_STATUS,HC_CLOCK,HC_SPEED,HC_ROAD,HC_TURN,HC_TURN_NEXT,HC_ROAD_NAME,HC_COUNT};
static struct HudTween hud_tween[HC_COUNT];

static int hud_ease(u32 elapsed,u32 duration){return frame_ease(elapsed,duration);}

static int hud_lerp(int a,int b,int t){int d=(b-a)*t;return a+(d>=0?(d+128)/256:(d-128)/256);}
static int hud_box_eq(struct HudBox a,struct HudBox b){
 return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h&&a.a==b.a;
}
static int hud_content_eq(const struct HudCard*a,const struct HudCard*b){
 return a->kind==b->kind&&a->flags==b->flags&&a->value==b->value&&a->ink==b->ink&&
  streq(a->title,b->title)&&streq(a->detail,b->detail)&&streq(a->tag,b->tag)&&streq(a->badge,b->badge)&&
  streq(a->connection,b->connection)&&streq(a->feedback,b->feedback)&&
  streq(a->traffic_title,b->traffic_title)&&streq(a->traffic_detail,b->traffic_detail)&&streq(a->traffic_hint,b->traffic_hint)&&
  a->traffic_serial==b->traffic_serial&&a->suggestion_serial==b->suggestion_serial&&a->parking_serial==b->parking_serial&&a->stop_serial==b->stop_serial&&a->favourite_serial==b->favourite_serial;
}
static int hud_same_status_except_volume(const struct HudCard*a,const struct HudCard*b){
 return a->kind==b->kind&&a->flags==b->flags&&a->value==b->value&&a->ink==b->ink&&streq(a->tag,b->tag)&&
  (a->kind==HUD_VOLUME||streq(a->title,b->title))&&streq(a->detail,b->detail)&&
  streq(a->connection,b->connection)&&streq(a->feedback,b->feedback)&&
  streq(a->traffic_title,b->traffic_title)&&streq(a->traffic_hint,b->traffic_hint)&&
  a->traffic_serial==b->traffic_serial&&a->suggestion_serial==b->suggestion_serial&&a->parking_serial==b->parking_serial&&a->stop_serial==b->stop_serial&&a->favourite_serial==b->favourite_serial;
}
/* Existing numeric channels crossfade on the live clock. New labels,
 * notification rows, symbols and geometry can also request prepared frames. */
static int hud_value_update(int id,const struct HudCard*a,const struct HudCard*b){
 if(a->kind!=b->kind||a->flags!=b->flags||a->value!=b->value||a->ink!=b->ink||
    !streq(a->tag,b->tag)||!streq(a->connection,b->connection)||!streq(a->feedback,b->feedback))return 0;
 if(id==HC_STATUS)return hud_same_status_except_volume(a,b)&&!!a->badge[0]==!!b->badge[0]&&
   (a->kind!=HUD_VOLUME||!!a->title[0]==!!b->title[0]);
 if(id==HC_CLOCK)return !!a->title[0]==!!b->title[0]&&!!a->detail[0]==!!b->detail[0]&&streq(a->badge,b->badge);
 if(id==HC_SPEED||id==HC_TURN||id==HC_TURN_NEXT)return streq(a->detail,b->detail)&&streq(a->badge,b->badge);
 if(id==HC_ROAD)return a->kind!=16&&streq(a->title,b->title)&&streq(a->detail,b->detail);
 return 0;
}
static struct HudBox hud_pose(const struct HudTween*t,u32 now){
 struct HudBox b=t->target.box,a=t->from;
 u32 age=now-t->position_at;
 if(age<=t->pos_delay)return a;
 u32 dur=t->pos_delay&&t->pos_delay<320u?(320u-t->pos_delay):320u;
 int q=hud_ease(age-t->pos_delay,dur);
 if(q==256)return b;
 return (struct HudBox){hud_lerp(a.x,b.x,q),hud_lerp(a.y,b.y,q),hud_lerp(a.w,b.w,q),hud_lerp(a.h,b.h,q),hud_lerp(a.a,b.a,q)};
}
static void hud_set_card(int id,struct HudCard target,u32 now){
 struct HudTween*t=&hud_tween[id];
 if(!t->seen){t->seen=1;t->pos_delay=0;t->content_at=t->fast_content_at=now-220u;t->position_at=now-320u;}
 int dy=id==HC_STATUS?-6:6;
 if(id==HC_CLOCK)dy=-4;
 if(id==HC_TURN_NEXT)dy=3;
 if(!target.box.a){
  if(!t->target.box.a)return;
  /* Keep outgoing ink for the fade, but revoke the invitation immediately.
   * This matters when a fork is passed with no replacement status. */
  if(id==HC_STATUS){
   t->target.traffic_hint[0]=0;
   t->target.traffic_serial=t->target.suggestion_serial=t->target.parking_serial=0;
   t->target.stop_serial=t->target.favourite_serial=0;
  }
  t->from=hud_pose(t,now);t->target.box.a=0;t->target.box.y+=dy;t->position_at=now;t->pos_delay=0;
  return;
 }
 if(hud_box_eq(t->target.box,target.box)&&hud_content_eq(&t->target,&target))return;
 struct HudBox here=hud_pose(t,now);
 if(!here.a){
  t->from=target.box;t->from.a=0;t->position_at=now;
  t->pos_delay=0;
  t->from.y+=dy;
  t->previous=target;t->content_at=now-220u;
 }else{
  if(!hud_box_eq(t->target.box,target.box)){t->from=here;t->position_at=now;t->pos_delay=0;}
  if(!hud_content_eq(&t->target,&target)){
   if(!hud_value_update(id,&t->target,&target))t->fast_content_at=now;
   /* Rapid adjustments retarget the latest state instead of replaying the
    * card's entrance. Keep the more visible outgoing text as the handoff. */
   if(id!=HC_ROAD_NAME&&now-t->content_at<220u&&t->target.kind==target.kind&&t->target.flags==target.flags&&
      (id!=HC_STATUS||(hud_same_status_except_volume(&t->previous,&t->target)&&
                       hud_same_status_except_volume(&t->target,&target)))){
    t->previous=target;t->content_at=now-95u;
   }else{
    if(now-t->content_at>=95u)t->previous=t->target;
    t->content_at=now;
   }
  }
 }
 t->target=target;
}
static const struct HudCard* hud_ink_card(const struct HudTween*t,u32 now,int*alpha,int*offset){
 u32 age=now-t->content_at;
 *alpha=16;*offset=0;
 if(age>=220u)return &t->target;
 if(age<95u){
  int q=hud_ease(age,95);
  *alpha=16-(q*5>>8);*offset=-(q*2>>8);
  return &t->previous;
 }
 int q=hud_ease(age-95u,125);
 *alpha=11+(q*5>>8);*offset=2-(q*2>>8);
 return &t->target;
}

static inline u16 hud_mix16(u16 a,u16 b,unsigned q){
 u32 rb=(((a&0xf81fu)*(16u-q)+(b&0xf81fu)*q)>>4)&0xf81fu;
 u32 g=(((a&0x07e0u)*(16u-q)+(b&0x07e0u)*q)>>4)&0x07e0u;
 return (u16)(rb|g);
}
/* Four-by-four subpixel coverage, precomputed for the glass corner/rim. */
static const u8 hud_corner_8[8*8]={
 0,0,0,0,3,10,14,16,
 0,0,1,9,16,16,16,16,
 0,1,13,16,16,16,16,16,
 0,9,16,16,16,16,16,16,
 3,16,16,16,16,16,16,16,
 10,16,16,16,16,16,16,16,
 14,16,16,16,16,16,16,16,
 16,16,16,16,16,16,16,16
};
static const u8 hud_corner_9[9*9]={
 0,0,0,0,0,4,10,14,16,
 0,0,0,3,12,16,16,16,16,
 0,0,3,15,16,16,16,16,16,
 0,3,15,16,16,16,16,16,16,
 0,12,16,16,16,16,16,16,16,
 4,16,16,16,16,16,16,16,16,
 10,16,16,16,16,16,16,16,16,
 14,16,16,16,16,16,16,16,16,
 16,16,16,16,16,16,16,16,16
};
static const u8 hud_corner_10[10*10]={
 0,0,0,0,0,0,6,11,14,16,
 0,0,0,0,5,14,16,16,16,16,
 0,0,0,10,16,16,16,16,16,16,
 0,0,10,16,16,16,16,16,16,16,
 0,5,16,16,16,16,16,16,16,16,
 0,14,16,16,16,16,16,16,16,16,
 6,16,16,16,16,16,16,16,16,16,
 11,16,16,16,16,16,16,16,16,16,
 14,16,16,16,16,16,16,16,16,16,
 16,16,16,16,16,16,16,16,16,16
};
static unsigned hud_corner(int dx,int dy,int r){
 if(dx>=r||dy>=r)return 16;
 return r==10?hud_corner_10[dy*10+dx]:r==9?hud_corner_9[dy*9+dx]:hud_corner_8[dy*8+dx];
}
/* Seven fractional bits per native channel retain colour detail through the
 * sampler, tint, reconstruction, rim and opacity. RGB565 is quantized only at
 * the final write. RB fields are 16 bits apart: 31*128*16 cannot carry. */
struct HudGlassColour {u32 rb,g;};
static inline __attribute__((always_inline)) struct HudGlassColour hud_glass_expand(u16 c){
 return (struct HudGlassColour){((u32)(c&0xf800u)<<12)|((u32)(c&31u)<<7),(u32)(c&0x07e0u)<<2};
}
static inline __attribute__((always_inline)) struct HudGlassColour hud_glass_mix(struct HudGlassColour a,struct HudGlassColour b,unsigned q){
 return (struct HudGlassColour){((a.rb*(16u-q)+b.rb*q)>>4)&0x0fff0fffu,(a.g*(16u-q)+b.g*q)>>4};
}
static inline __attribute__((always_inline)) u16 hud_glass_quantize_bias(struct HudGlassColour c,u32 bias){
 u32 rb=(c.rb+bias)>>7;
 return (u16)(((rb>>5)&0xf800u)|(rb&31u)|(((c.g+(bias>>16))>>2)&0x07e0u));
}
static inline __attribute__((always_inline)) u16 hud_glass_quantize(struct HudGlassColour c){
 return hud_glass_quantize_bias(c,0x00400040u);
}
static const u32*hud_glass_bias_row(int y){
 /* All 64 thresholds have mean 64 in Q7. Exact RGB565 colours (including
  * menu selection blue) remain exact. The fixed screen pattern never cycles
  * with time or follows a resizing card, and needs no diffusion buffers. */
#define HUD_GLASS_BIAS(n) ((1u+(n)*2u)*0x00010001u)
 static const u32 bias[8][8]={
  {HUD_GLASS_BIAS(0),HUD_GLASS_BIAS(32),HUD_GLASS_BIAS(8),HUD_GLASS_BIAS(40),HUD_GLASS_BIAS(2),HUD_GLASS_BIAS(34),HUD_GLASS_BIAS(10),HUD_GLASS_BIAS(42)},
  {HUD_GLASS_BIAS(48),HUD_GLASS_BIAS(16),HUD_GLASS_BIAS(56),HUD_GLASS_BIAS(24),HUD_GLASS_BIAS(50),HUD_GLASS_BIAS(18),HUD_GLASS_BIAS(58),HUD_GLASS_BIAS(26)},
  {HUD_GLASS_BIAS(12),HUD_GLASS_BIAS(44),HUD_GLASS_BIAS(4),HUD_GLASS_BIAS(36),HUD_GLASS_BIAS(14),HUD_GLASS_BIAS(46),HUD_GLASS_BIAS(6),HUD_GLASS_BIAS(38)},
  {HUD_GLASS_BIAS(60),HUD_GLASS_BIAS(28),HUD_GLASS_BIAS(52),HUD_GLASS_BIAS(20),HUD_GLASS_BIAS(62),HUD_GLASS_BIAS(30),HUD_GLASS_BIAS(54),HUD_GLASS_BIAS(22)},
  {HUD_GLASS_BIAS(3),HUD_GLASS_BIAS(35),HUD_GLASS_BIAS(11),HUD_GLASS_BIAS(43),HUD_GLASS_BIAS(1),HUD_GLASS_BIAS(33),HUD_GLASS_BIAS(9),HUD_GLASS_BIAS(41)},
  {HUD_GLASS_BIAS(51),HUD_GLASS_BIAS(19),HUD_GLASS_BIAS(59),HUD_GLASS_BIAS(27),HUD_GLASS_BIAS(49),HUD_GLASS_BIAS(17),HUD_GLASS_BIAS(57),HUD_GLASS_BIAS(25)},
  {HUD_GLASS_BIAS(15),HUD_GLASS_BIAS(47),HUD_GLASS_BIAS(7),HUD_GLASS_BIAS(39),HUD_GLASS_BIAS(13),HUD_GLASS_BIAS(45),HUD_GLASS_BIAS(5),HUD_GLASS_BIAS(37)},
  {HUD_GLASS_BIAS(63),HUD_GLASS_BIAS(31),HUD_GLASS_BIAS(55),HUD_GLASS_BIAS(23),HUD_GLASS_BIAS(61),HUD_GLASS_BIAS(29),HUD_GLASS_BIAS(53),HUD_GLASS_BIAS(21)}
 };
#undef HUD_GLASS_BIAS
 return bias[(unsigned)y&7u];
}
static inline __attribute__((always_inline)) u16 hud_glass_quantize_row(struct HudGlassColour c,const u32*row,int x){
 return hud_glass_quantize_bias(c,row[(unsigned)x&7u]);
}
#define HUD_GLASS_STEP 8
#define HUD_GLASS_RADIUS 12
#define HUD_GLASS_COLS (W/HUD_GLASS_STEP+2)
#define HUD_GLASS_ROWS (H/HUD_GLASS_STEP+2)
static struct HudGlassColour hud_glass_grid[HUD_GLASS_ROWS][HUD_GLASS_COLS];
static struct HudGlassColour hud_glass_row_a[W],hud_glass_row_b[W];
struct HudGlassSum {u32 rb,g;};
static struct HudGlassSum hud_glass_cells[2][(HUD_GLASS_COLS+2)*2];
static struct HudGlassSum hud_glass_blur[3][HUD_GLASS_COLS];
/* Only the clean-background compositor enables reuse. Reject a cached sample
 * when an earlier card may have painted into its filter footprint; insets must
 * still sample their current parent glass. Legacy/direct draws stay uncached. */
#define HUD_GLASS_CACHE_COUNT 8
static struct {
 struct HudBox box;u32 background,bay_sig;u16 tint;unsigned frost;
 struct HudGlassColour grid[HUD_GLASS_ROWS][HUD_GLASS_COLS];
} hud_glass_cache[HUD_GLASS_CACHE_COUNT];
static struct {
 int x,w;u32 background;u16 tint;unsigned frost;
 struct HudGlassColour grid[HUD_GLASS_ROWS][HUD_GLASS_COLS];
} hud_glass_bay_cache;
static struct HudBox hud_glass_painted[HUD_GLASS_CACHE_COUNT];
static u32 hud_glass_background=1,hud_glass_bay_sig=0;
static unsigned hud_glass_calls;
static int hud_glass_frame_active;
static void hud_glass_background_changed(void){
 hud_glass_frame_active=0;
 if(!++hud_glass_background){
  hud_glass_background=1;
  for(unsigned i=0;i<HUD_GLASS_CACHE_COUNT;i++)hud_glass_cache[i].background=0;
  hud_glass_bay_cache.background=0;
 }
}
static void hud_glass_frame_begin(void){hud_glass_calls=0;hud_glass_bay_sig=0;hud_glass_frame_active=1;}
static void hud_glass_frame_end(void){hud_glass_frame_active=0;}
static int hud_glass_cache_slot(struct HudBox b,int rows,int cols){
 if(!hud_glass_frame_active||hud_glass_calls>=HUD_GLASS_CACHE_COUNT)return -1;
 unsigned slot=hud_glass_calls++;int clear=1;
 /* The blended footprint covers -12 through +11; its exclusive end is +12.
  * Clamp to the source pixels actually read at the display edge. */
 int left=b.x-HUD_GLASS_RADIUS,top=b.y-HUD_GLASS_RADIUS;
 int right=b.x+(cols-1)*HUD_GLASS_STEP+HUD_GLASS_RADIUS,bottom=b.y+(rows-1)*HUD_GLASS_STEP+HUD_GLASS_RADIUS;
 if(left<0)left=0;if(left>=W)left=W-1;if(top<0)top=0;if(top>=H)top=H-1;
 if(right<1)right=1;if(right>W)right=W;if(bottom<1)bottom=1;if(bottom>H)bottom=H;
 for(unsigned i=0;i<slot;i++){
  struct HudBox p=hud_glass_painted[i];
  if(left<p.x+p.w&&right>p.x&&top<p.y+p.h&&bottom>p.y)clear=0;
 }
 hud_glass_painted[slot]=b;
 return clear?(int)slot:-1;
}
/* Combine 4x4 sums to cover EVERY pixel of each 8x8 filter footprint.
 * Each source pixel is read only once per card, with clamping at screen edges.
 * Up to 64 blue values fit below the packed red field, so RB can share a sum. */
static void hud_glass_cell_row(struct HudGlassSum*out,int x,int y,int count){
 const u16*line[4];
 for(int k=0;k<4;k++){int sy=y+k;if(sy<0)sy=0;if(sy>=H)sy=H-1;line[k]=fb+sy*W;}
 for(int i=0;i<count;i++,x+=4){
  u32 rb=0,g=0;
  if(x>=0&&x+3<W){
   for(int k=0;k<4;k++){
    const u16*p=line[k]+x;u32 a=p[0],b=p[1],c=p[2],d=p[3];
    rb+=(a&0xf81fu)+(b&0xf81fu)+(c&0xf81fu)+(d&0xf81fu);
    g+=(a&0x07e0u)+(b&0x07e0u)+(c&0x07e0u)+(d&0x07e0u);
   }
  }else{
   for(int k=0;k<4;k++)for(int n=0;n<4;n++){
    int sx=x+n;if(sx<0)sx=0;if(sx>=W)sx=W-1;
    u32 c=line[k][sx];rb+=c&0xf81fu;g+=c&0x07e0u;
   }
  }
  out[i]=(struct HudGlassSum){rb,g};
 }
}
static struct HudGlassSum hud_glass_area_sum(int k){
 const struct HudGlassSum*a=hud_glass_cells[0],*b=hud_glass_cells[1];
 u32 rb=a[k].rb+a[k+1].rb+b[k].rb+b[k+1].rb;
 /* Separate R/B by 16 bits before weighting: even the final sum fits. */
 return (struct HudGlassSum){((rb>>11)<<16)|(rb&0x07ffu),a[k].g+a[k+1].g+b[k].g+b[k+1].g};
}
static void hud_glass_filter_row(struct HudGlassSum*out,int x,int y,int cols){
 hud_glass_cell_row(hud_glass_cells[0],x-HUD_GLASS_RADIUS,y-4,(cols+2)*2);
 hud_glass_cell_row(hud_glass_cells[1],x-HUD_GLASS_RADIUS,y,(cols+2)*2);
 struct HudGlassSum left=hud_glass_area_sum(0),middle=hud_glass_area_sum(2);
 for(int i=0;i<cols;i++){
  struct HudGlassSum right=hud_glass_area_sum(i*2+4);
  out[i]=(struct HudGlassSum){left.rb+middle.rb*2u+right.rb,left.g+middle.g*2u+right.g};
  left=middle;middle=right;
 }
}
static void hud_glass_sample(struct HudBox b,u16 tint,unsigned frost,int rows,int cols){
 struct HudGlassColour wash=hud_glass_expand(tint);
 /* Fully tinted selections keep the exact menu blue and need no backdrop. */
 if(frost==16u){for(int j=0;j<rows;j++)for(int i=0;i<cols;i++)hud_glass_grid[j][i]=wash;return;}
 struct HudGlassSum*a=hud_glass_blur[0],*c=hud_glass_blur[1],*d=hud_glass_blur[2];
 hud_glass_filter_row(a,b.x,b.y-HUD_GLASS_STEP,cols);
 hud_glass_filter_row(c,b.x,b.y,cols);
 /* A [1 2 1] blend in each axis combines 3x3 complete 8x8 areas. Read
  * one padded row at a time; retain exact sums until conversion to Q7. */
 for(int j=0;j<rows;j++){
  hud_glass_filter_row(d,b.x,b.y+(j+1)*HUD_GLASS_STEP,cols);
  for(int i=0;i<cols;i++){
   u32 rb=a[i].rb+c[i].rb*2u+d[i].rb,g=a[i].g+c[i].g*2u+d[i].g;
   /* 64 pixels * 16 total weight; Q7 is weighted native sum / 8. */
   struct HudGlassColour average={(rb>>3)&0x0fff0fffu,g>>8};
   hud_glass_grid[j][i]=hud_glass_mix(average,wash,frost);
  }
  struct HudGlassSum*swap=a;a=c;c=d;d=swap;
 }
}
static void hud_glass_scan(struct HudGlassColour*row,int j,int w){
 for(int x=0;x<w;x++){
  int i=x/HUD_GLASS_STEP;unsigned q=(x&(HUD_GLASS_STEP-1))*(16u/HUD_GLASS_STEP);
  row[x]=hud_glass_mix(hud_glass_grid[j][i],hud_glass_grid[j][i+1],q);
 }
}
static void hud_glass_surface_round(struct HudBox b,u16 tint,u16 edge,unsigned frost,int alert,unsigned border,int r){
 if(b.a<=0||b.w<4||b.h<4||b.w>W||b.h>(HUD_GLASS_ROWS-1)*HUD_GLASS_STEP)return;
 int cols=(b.w-1)/HUD_GLASS_STEP+2,rows=(b.h-1)/HUD_GLASS_STEP+2;
 unsigned rim_strength=10u+(5u*(unsigned)alert+128u)/256u;
 int slot=hud_glass_cache_slot(b,rows,cols);
 int reuse=slot>=0&&hud_glass_cache[slot].background==hud_glass_background&&
  hud_glass_cache[slot].bay_sig==hud_glass_bay_sig&&
  hud_glass_cache[slot].box.x==b.x&&hud_glass_cache[slot].box.y==b.y&&
  hud_glass_cache[slot].box.w==b.w&&hud_glass_cache[slot].box.h==b.h&&
  hud_glass_cache[slot].tint==tint&&hud_glass_cache[slot].frost==frost;
 if(reuse){
  for(int j=0;j<rows;j++)for(int i=0;i<cols;i++)hud_glass_grid[j][i]=hud_glass_cache[slot].grid[j][i];
 }else{
  hud_glass_sample(b,tint,frost,rows,cols);
  if(slot>=0){
   hud_glass_cache[slot].background=hud_glass_background;hud_glass_cache[slot].bay_sig=hud_glass_bay_sig;
   hud_glass_cache[slot].box=b;
   hud_glass_cache[slot].tint=tint;hud_glass_cache[slot].frost=frost;
   for(int j=0;j<rows;j++)for(int i=0;i<cols;i++)hud_glass_cache[slot].grid[j][i]=hud_glass_grid[j][i];
  }
 }
 struct HudGlassColour edge_colour=hud_glass_expand(edge);
 struct HudGlassColour*row_a=hud_glass_row_a,*row_b=hud_glass_row_b;
 int oldj=-1;
 for(int yy=0;yy<b.h;yy++){
  int sy=b.y+yy;if(sy<clip_y||sy>=clip_bottom)continue;
  int j=yy/HUD_GLASS_STEP;
  if(j!=oldj){
   if(oldj>=0&&j==oldj+1){struct HudGlassColour*swap=row_a;row_a=row_b;row_b=swap;hud_glass_scan(row_b,j+1,b.w);}
   else{hud_glass_scan(row_a,j,b.w);hud_glass_scan(row_b,j+1,b.w);}
   oldj=j;
  }
  const u32*bias_row=hud_glass_bias_row(sy);
  unsigned fy=(yy&(HUD_GLASS_STEP-1))*(16u/HUD_GLASS_STEP);
  int dy=yy<b.h-1-yy?yy:b.h-1-yy;
  int first=r,last=b.w-r;
  if(first<clip_x-b.x)first=clip_x-b.x;if(last>clip_right-b.x)last=clip_right-b.x;
  if(dy<2||first>=last)first=last=0;
  for(int xx=0;xx<b.w;xx++){
   if(xx==first&&first<last){
    u16*dest=&fb[sy*W+b.x+first];unsigned q=(16u*(unsigned)b.a+128u)>>8;
    if(q==16){for(int i=first;i<last;i++,dest++)*dest=hud_glass_quantize_row(hud_glass_mix(row_a[i],row_b[i],fy),bias_row,b.x+i);}
    else if(q){for(int i=first;i<last;i++,dest++)*dest=hud_glass_quantize_row(hud_glass_mix(hud_glass_expand(*dest),hud_glass_mix(row_a[i],row_b[i],fy),q),bias_row,b.x+i);}
    xx=last-1;continue;
   }
   int sx=b.x+xx;if(sx<clip_x||sx>=clip_right)continue;
   int dx=xx<b.w-1-xx?xx:b.w-1-xx;
   unsigned outer=hud_corner(dx,dy,r);if(!outer)continue;
   unsigned inner=dx&&dy?hud_corner(dx-1,dy-1,r-1):0;
   unsigned inner2=dx>=2&&dy>=2?hud_corner(dx-2,dy-2,r-2):0;
   struct HudGlassColour colour=hud_glass_mix(row_a[xx],row_b[xx],fy);
   /* Concentric inset contours give the same physical width at sides and
    * corners. Normalize the ink to outer coverage: opacity is applied below
    * once, so partially covered corner pixels cannot lose the rim twice. */
   unsigned second=border>=2?rim_strength:(15u*(unsigned)alert+128u)/256u;
   unsigned weighted=(outer-inner)*rim_strength+(inner-inner2)*second;
   unsigned ink=outer==16?(weighted+8u)>>4:(weighted+outer/2u)/outer;
   if(ink)colour=hud_glass_mix(colour,edge_colour,ink);
   unsigned q=(outer*(unsigned)b.a+128u)>>8;
   u16*p=&fb[sy*W+sx];if(q<16)colour=hud_glass_mix(hud_glass_expand(*p),colour,q);
   *p=hud_glass_quantize_row(colour,bias_row,sx);
  }
 }
}
/* Q4 tint weight. Keep Factory's day/night blend at zero (old prefs).
 * Adjust before cache lookup and leave dedicated road signs independent. */
static unsigned hud_glass_tint_weight(unsigned factory){
 if(factory==16u||pref.glass==2)return 16u;
 if(pref.glass==3)return (factory+17u)/2u;
 if(pref.glass==1&&factory>1u)return factory-1u;
 return factory;
}
static void hud_glass_surface_rim(struct HudBox b,u16 tint,u16 edge,unsigned frost,int alert,unsigned border){
 hud_glass_surface_round(b,tint,edge,hud_glass_tint_weight(frost),alert,border,10);
}
static void hud_glass_surface(struct HudBox b,u16 tint,u16 edge,unsigned frost,int alert){
 hud_glass_surface_rim(b,tint,edge,frost,alert,1);
}
static void hud_glass_role(struct HudBox b,int alert,int role){
 if(b.a>0)overlay_mark_rows(b.y,b.y+b.h);
 u16 tint=appearance_role(role,theme_resolved?rgb(13,21,33):rgb(247,251,255));
 u16 edge=hud_mix16(appearance_role(AP_BORDER,theme_resolved?rgb(125,152,184):rgb(128,151,174)),rgb(255,43,59),(unsigned)(alert+8)/16u);
 hud_glass_surface(b,tint,edge,theme_resolved?12u:11u,alert);
}
static void hud_glass_role_accent(struct HudBox b,int role,u16 accent){
 if(b.a>0)overlay_mark_rows(b.y,b.y+b.h);
 u16 tint=appearance_role(role,theme_resolved?rgb(13,21,33):rgb(247,251,255));
 u16 base=appearance_role(AP_BORDER,theme_resolved?rgb(125,152,184):rgb(128,151,174));
 u16 edge=hud_mix16(base,accent,8u);
 hud_glass_surface(b,tint,edge,theme_resolved?12u:11u,0);
}
/* A live rounded hole in the same full-width glass used by Trip Summary.
 * Interior pixels come directly from this frame's map, even in Explore. */
static struct {struct HudBox box;int radius,open;} map_window;
static int map_cover(int x,int y,int w,int h,int r){
 if(x<0||y<0||x>=w||y>=h)return 0;
 if(x>w-1-x)x=w-1-x;
 if(y>h-1-y)y=h-1-y;
 return x>=r||y>=r?16:round_corner_coverage(x,y,r);
}
static void hud_glass_bay(int x,int w,u16 tint,u16 edge,unsigned frost,int left_side,int fade_q8,int night,int spread){
 if(w<=0||fade_q8<=0)return;
 if(x<0){w+=x;x=0;}
 if(x+w>W)w=W-x;
 if(w<=0)return;
 /* The receipt moves the bay edge across the map. Keep its sampling
  * grid fixed for the entire sweep, including the fully open frame. */
 int seam=left_side?x+w-1:x,in_dir=left_side?-1:1;
 if(spread){
  seam=hud_lerp(seam,left_side?W+5:-6,spread);
  x=0;w=W;
 }
 overlay_mark_rows(0,H);
 struct HudBox b={x,0,w,H,256};
 int cols=(w-1)/HUD_GLASS_STEP+2,rows=(H-1)/HUD_GLASS_STEP+2;
 int reuse=hud_glass_frame_active&&hud_glass_bay_cache.background==hud_glass_background&&
  hud_glass_bay_cache.x==x&&hud_glass_bay_cache.w==w&&
  hud_glass_bay_cache.tint==tint&&hud_glass_bay_cache.frost==frost;
 if(reuse){
  for(int j=0;j<rows;j++)for(int i=0;i<cols;i++)hud_glass_grid[j][i]=hud_glass_bay_cache.grid[j][i];
 }else{
  hud_glass_sample(b,tint,frost,rows,cols);
  if(hud_glass_frame_active){
   hud_glass_bay_cache.background=hud_glass_background;hud_glass_bay_cache.x=x;hud_glass_bay_cache.w=w;
   hud_glass_bay_cache.tint=tint;hud_glass_bay_cache.frost=frost;
   for(int j=0;j<rows;j++)for(int i=0;i<cols;i++)hud_glass_bay_cache.grid[j][i]=hud_glass_grid[j][i];
  }
 }
 /* Stamp the bay signature so elevated pills drawn on top still hit their
  * own backdrop cache whenever neither the map nor bay changed. */
 hud_glass_bay_sig=((u32)x<<20)^((u32)w<<10)^((u32)tint<<4)^frost^0x5a3cu^((u32)seam<<12)^((u32)fade_q8<<22)^((u32)spread*2654435761u);
 struct HudGlassColour*row_a=hud_glass_row_a,*row_b=hud_glass_row_b;
 int oldj=-1;
 unsigned q_bay=(16u*(unsigned)fade_q8+128u)>>8;
 for(int sy=0;sy<H;sy++){
  if(sy<clip_y||sy>=clip_bottom)continue;
  int j=sy/HUD_GLASS_STEP;
  if(j!=oldj){
   if(oldj>=0&&j==oldj+1){struct HudGlassColour*swap=row_a;row_a=row_b;row_b=swap;hud_glass_scan(row_b,j+1,w);}
   else{hud_glass_scan(row_a,j,w);hud_glass_scan(row_b,j+1,w);}
   oldj=j;
  }
  const u32*bias_row=hud_glass_bias_row(sy);
  unsigned fy=(sy&(HUD_GLASS_STEP-1))*(16u/HUD_GLASS_STEP);
  int first=clip_x>x?clip_x-x:0,last=clip_right<x+w?clip_right-x:w;
  if(spread){
   if(left_side&&last>seam+1)last=seam+1;
   if(!left_side&&first<seam)first=seam;
  }
  if(first>=last)continue;
  u16*dest=&fb[sy*W+x+first];
  const struct HudBox*cut=&map_window.box;
  if(map_window.open&&sy>=cut->y&&sy<cut->y+cut->h){
   int v=sy-cut->y,r=map_window.radius;
   int middle=v>=r&&v<cut->h-r;
   u16 rim=hud_mix16(edge,tint,6);
   int rim_q=(map_window.open*(r>10?10:r)+128)>>8;
   for(int i=first;i<last;i++,dest++){
    int u=x+i-cut->x;
    if(middle&&map_window.open==256&&u>=1&&u<cut->w-1){
     int skip=cut->w-1-u;if(skip>last-i)skip=last-i;
     i+=skip-1;dest+=skip-1;continue;
    }
    int outer=map_cover(u,v,cut->w,cut->h,r);
    int inner=outer?map_cover(u-1,v-1,cut->w-2,cut->h-2,r?r-1:0):0;
    int visible=(outer*map_window.open+128)>>8;
    if(visible<16){
     u16 frost_px=hud_glass_quantize_row(hud_glass_mix(row_a[i],row_b[i],fy),bias_row,x+i);
     *dest=visible?hud_mix16(frost_px,*dest,visible):frost_px;
    }
    if(inner<outer)*dest=hud_mix16(*dest,rim,((outer-inner)*rim_q+8)>>4);
   }
  }else if(q_bay==16u){
   for(int i=first;i<last;i++,dest++)*dest=hud_glass_quantize_row(hud_glass_mix(row_a[i],row_b[i],fy),bias_row,x+i);
  }else if(q_bay){
   for(int i=first;i<last;i++,dest++)*dest=hud_glass_quantize_row(hud_glass_mix(hud_glass_expand(*dest),hud_glass_mix(row_a[i],row_b[i],fy),q_bay),bias_row,x+i);
  }
 }
 if(spread==256)return;
 /* Cut-glass architectural seam: crisp luminous edge, soft 4px inner bevel
  * sheen inside the bay, and a 5px soft shadow inside the 6px map gap. */
 static const u8 in_a[4]={6,4,2,1},in_a_day[4]={6,3,2,1},out_a[5]={10,7,4,2,1};
 u16 sheen=night?edge:0xffffu,shadow=night?0u:hud_mix16(edge,0u,7u);
 unsigned seam_a=(13u*(unsigned)fade_q8+128u)>>8;
 for(int sy=clip_y;sy<clip_bottom;sy++){
  u16*row=&fb[sy*W];
  if(seam>=clip_x&&seam<clip_right&&seam_a)row[seam]=hud_mix16(row[seam],edge,seam_a);
  for(int d=0;d<4;d++){
   int sx=seam+in_dir*(d+1);
   if(sx<x||sx>=x+w||sx<clip_x||sx>=clip_right)continue;
   unsigned a=((unsigned)(night?in_a[d]:in_a_day[d])*(unsigned)fade_q8+128u)>>8;
   if(a)row[sx]=hud_mix16(row[sx],sheen,a);
  }
  for(int d=0;d<5;d++){
   int sx=seam-in_dir*(d+1);
   if(sx<clip_x||sx>=clip_right)continue;
   unsigned a=((unsigned)out_a[d]*(unsigned)fade_q8+128u)>>8;
   if(a)row[sx]=hud_mix16(row[sx],shadow,a);
  }
 }
}
/* Soft overhead 3D drop shadow following the pill's exact rounded bottom
 * contour (zero straight side bars, theme-native shadow tone in Day mode),
 * plus an interior top-edge specular catchlight and subtle inner bottom lip. */
static void hud_glass_pill_shadow(struct HudBox b,u16 rim,int r,int night){
 if(b.a<=0||b.w<16||b.h<12)return;
 if(r*2>b.w)r=b.w/2;
 if(r*2>b.h)r=b.h/2;
 overlay_mark_rows(b.y,b.y+b.h+4);
 u16 sh=night?0u:hud_mix16(rim,0u,8u);
 static const u8 bot_n[3]={13,8,3},bot_d[3]={5,3,1};
 const u8*bot=night?bot_n:bot_d;
 int x_mid0=b.x+r,x_mid1=b.x+b.w-r;
 for(int k=0;k<3;k++){
  int sy=b.y+b.h+k;
  if(sy<clip_y||sy>=clip_bottom)continue;
  unsigned a=((unsigned)bot[k]*(unsigned)b.a+128u)>>8;
  if(!a)continue;
  int x0=x_mid0<clip_x?clip_x:x_mid0,x1=x_mid1>clip_right?clip_right:x_mid1;
  u16*row=&fb[sy*W];
  for(int sx=x0;sx<x1;sx++)row[sx]=hud_mix16(row[sx],sh,a);
 }
 /* Bottom-left and bottom-right rounded corner contours: shadow hugs the
  * lower arc and tapers smoothly to zero at the horizontal side tangent. */
 int cy_p=b.y+b.h-1-r,cy_s=cy_p+1;
 int r_in=(r-1)*(r-1),t0=r*r+r,t1=(r+1)*(r+1)+r,t2=(r+2)*(r+2)+r;
 int sy0=cy_p+1,sy1=b.y+b.h+3;
 if(sy0<clip_y)sy0=clip_y;if(sy1>clip_bottom)sy1=clip_bottom;
 for(int sy=sy0;sy<sy1;sy++){
  int dy_p=sy-cy_p,dy_s=sy-cy_s;if(dy_s<0)dy_s=0;
  int ramp=dy_p>=r?r:dy_p;
  u16*row=&fb[sy*W];
  for(int side=0;side<2;side++){
   int cx=side?b.x+b.w-1-r:b.x+r;
   int sx0=side?x_mid1:b.x-1,sx1=side?b.x+b.w+1:x_mid0;
   if(sx0<clip_x)sx0=clip_x;if(sx1>clip_right)sx1=clip_right;
   for(int sx=sx0;sx<sx1;sx++){
    int dx=sx<cx?cx-sx:sx-cx;
    if(dx*dx+dy_p*dy_p<r_in)continue;
    int d2=dx*dx+dy_s*dy_s;
    unsigned base_a=d2<=t0?bot[0]:d2<=t1?bot[1]:d2<=t2?bot[2]:0u;
    if(!base_a)continue;
    unsigned a=((base_a*(unsigned)ramp+(unsigned)(r/2))/(unsigned)r);
    a=(a*(unsigned)b.a+128u)>>8;
    if(a)row[sx]=hud_mix16(row[sx],sh,a);
   }
  }
 }
}
static void hud_glass_top_bevel(struct HudBox b,u16 edge,int r,int night){
 if(b.a<=0||b.w<8||b.h<12)return;
 if(r*2>b.w)r=b.w/2;
 if(r*2>b.h)r=b.h/2;
 u16 hi=night?hud_mix16(edge,0xffffu,6u):0xffffu;
 u16 lo=night?0u:hud_mix16(edge,0u,6u);
 unsigned a0=night?((4u*(unsigned)b.a+128u)>>8):0u;
 unsigned a1=((unsigned)(night?3:10)*(unsigned)b.a+128u)>>8;
 unsigned a2=((unsigned)(night?1:4)*(unsigned)b.a+128u)>>8;
 unsigned ab=((unsigned)(night?3:2)*(unsigned)b.a+128u)>>8;
 /* Follow the pill's actual top rounded contour across corners with a smooth
  * cosine-squared falloff so the catchlight blends seamlessly into the side rims. */
 int bx0=b.x+r,bx1=b.x+b.w-r;
 int mid0=bx0<clip_x?clip_x:bx0,mid1=bx1>clip_right?clip_right:bx1;
 unsigned top_a[3]={a0,a1,a2};
 for(int k=0;k<3;k++){
  int sy=b.y+k;
  if(!top_a[k]||sy<clip_y||sy>=clip_bottom||mid0>=mid1)continue;
  u16*row=&fb[sy*W];
  for(int sx=mid0;sx<mid1;sx++)row[sx]=hud_mix16(row[sx],hi,top_a[k]);
 }
 if(r>=2&&(a0||a1||a2)){
  unsigned den=(unsigned)((r-1)*(r-1));
  for(int yy=0;yy<r;yy++){
   int sy=b.y+yy;if(sy<clip_y||sy>=clip_bottom)continue;
   int t=r-1-yy;
   unsigned curve=(unsigned)(t*t);
   if(!curve)continue;
   u16*row=&fb[sy*W];
   for(int side=0;side<2;side++){
    int cx0=side?bx1:b.x,cx1=side?b.x+b.w:bx0;
    if(cx0<clip_x)cx0=clip_x;if(cx1>clip_right)cx1=clip_right;
    for(int sx=cx0;sx<cx1;sx++){
     int dx=side?(b.x+b.w-1-sx):(sx-b.x);
     unsigned outer=hud_corner(dx,yy,r);if(!outer)continue;
     unsigned inner=dx&&yy?hud_corner(dx-1,yy-1,r-1):0u;
     unsigned inner2=dx>=2&&yy>=2?hud_corner(dx-2,yy-2,r-2):0u;
     unsigned inner3=dx>=3&&yy>=3?hud_corner(dx-3,yy-3,r-3):0u;
     unsigned w_sum=(outer-inner)*a0+(inner-inner2)*a1+(inner2-inner3)*a2;
     if(!w_sum)continue;
     unsigned qa=(w_sum*curve+den*8u)/(den*16u);
     if(qa)row[sx]=hud_mix16(row[sx],hi,qa);
    }
   }
  }
 }
 /* Soft bottom inner shadow lip with generous corner feathering. */
 int by=b.y+b.h-2;
 if(ab&&by>=clip_y&&by<clip_bottom&&mid0<mid1){
  u16*row=&fb[by*W];
  int feather=12;
  for(int sx=mid0;sx<mid1;sx++){
   int d=sx-bx0,dr=bx1-1-sx;if(dr<d)d=dr;
   unsigned qa=d<feather?(ab*(unsigned)(d+1)+(unsigned)(feather/2))/(unsigned)feather:ab;
   if(qa)row[sx]=hud_mix16(row[sx],lo,qa);
  }
 }
}
static void hud_glass(struct HudBox b,int alert){hud_glass_role(b,alert,AP_HUD);}
static void hud_menu_glass(struct HudBox b,int alert){hud_glass_role(b,alert,AP_MENU);}
