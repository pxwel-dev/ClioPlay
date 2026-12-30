/* Only live samples change targets. Frame preparation reads these clocks
 * without advancing them or sending a second transport command. */
struct DashControlMotion {
 int visible,from,to,group,old_row,row,row_from;
 u32 at,ms,focus_at,focus_ms,press[3],last_press;
 int last_button;
 int tab_card,tab_from,tab_to;
 u32 tab_at,tab_ms;
};
static struct DashControlMotion dash_controls;
static int dash_play_pose(u32 now){
 const struct DashControlMotion*m=&dash_controls;
 return hud_lerp(m->from,m->to,frame_ease(now-m->at,m->ms));
}
static int dash_tab_pose(u32 now){
 const struct DashControlMotion*m=&dash_controls;
 return hud_lerp(m->tab_from,m->tab_to,frame_ease(now-m->tab_at,m->tab_ms));
}
static int dash_tab_moving(u32 now){
 return dash_controls.tab_ms&&(s32)(now-dash_controls.tab_at)<(s32)dash_controls.tab_ms;
}
static int dash_controls_moving(u32 now){
 const struct DashControlMotion*m=&dash_controls;
 if(dash_tab_moving(now))return 1;
 if(m->group&&m->focus_ms&&(s32)(now-m->focus_at)<(s32)m->focus_ms)return 1;
 if(!m->visible)return 0;
 if(m->ms&&(s32)(now-m->at)<(s32)m->ms)return 1;
 return m->last_button&&(s32)(now-m->last_press)<BT_PRESS_MS;
}
static int dash_row_pose(u32 now){
 const struct DashControlMotion*m=&dash_controls;
 return hud_lerp(m->row_from,m->row*256,frame_ease(now-m->focus_at,m->focus_ms));
}
static void dash_controls_sample(u32 now){
 struct DashControlMotion*m=&dash_controls;
 if(!dash_eligible(now)||sheet_page||dash_expanded||modal!=MOD_NONE||qr_pill_presenting()){
  memzero(m,sizeof(*m));return;
 }
 int card=dash_active_card();
 int actions=handset.state==CALL_RING||call_actions;
 int group=0,row=0;
 if(dash_phone_overlay()){group=actions?10+handset.state:0;row=call_row;}
 else if(card==DASH_CARD_PHONE){group=card;row=dash_phone_recent()?recent_index:contact_index;}
 else if(card==DASH_CARD_NAV&&!dash_journey()){group=card;row=dash_go_sel;}
 else if(card==DASH_CARD_NEARBY){
  group=dash_nearby_pick?30:card;
  row=dash_nearby_pick?dash_nearby_pick_sel:dash_nearby_sel;
 }
 int tab_card=(group==DASH_CARD_PHONE||group==DASH_CARD_NEARBY)?group:0;
 int tab=(tab_card==DASH_CARD_PHONE?dash_phone_recent():tab_card==DASH_CARD_NEARBY?dash_nearby_cat:0)*256;
 int changed=tab_card!=m->tab_card||tab!=m->tab_to;
 if(changed){
  m->tab_from=dash_tab_pose(now);m->tab_to=tab;m->tab_at=now;
  m->tab_ms=tab_card==m->tab_card?(pref.dash_motion==1?115u:155u):0;
  m->tab_card=tab_card;
 }else if(now-m->tab_at>1000u)m->tab_ms=0;
 if(changed||!group||group!=m->group){
  m->group=group;m->row=m->old_row=row;m->focus_ms=0;
 }else if(row!=m->row){
  m->row_from=focus_start(dash_row_pose(now),m->row,row);
  m->old_row=m->row;m->row=row;m->focus_at=now;
  m->focus_ms=pref.dash_motion==1?105u:125u;
 }
 if(m->focus_ms&&now-m->focus_at>1000u)m->focus_ms=0;
 int visible=dash_stack.target>0&&!dash_phone_overlay();
 int to=bt_transport_playing(now)?256:0;
 if(!visible||!m->visible){
  m->from=m->to=to;m->ms=0;m->last_button=0;
  for(int i=0;i<3;i++)m->press[i]=now-BT_PRESS_MS;
 }else if(m->to!=to){
  m->from=dash_play_pose(now);m->to=to;m->at=now;
  m->ms=230u;
 }
 if(m->ms&&now-m->at>1000u){m->ms=0;m->from=m->to;}
 if(m->last_button&&now-m->last_press>1000u)m->last_button=0;
 m->visible=visible;
 if(visible&&hud_pulse_live(&bt_transport_press,now)){
  int button=bt_transport_press.kind;
  if(button>=BT_TRANSPORT_PREVIOUS&&button<=BT_TRANSPORT_NEXT&&
     (button!=m->last_button||m->last_press!=bt_transport_press.changed)){
   m->last_button=button;m->last_press=bt_transport_press.changed;
   m->press[button-BT_TRANSPORT_PREVIOUS]=m->last_press;
  }
 }
}
/* A short highlight leads the selected row. The action itself is immediate. */
static int dash_row_light(int row,int selected,u32 now){
 const struct DashControlMotion*m=&dash_controls;
 if(!m->group||m->row!=selected||m->old_row==selected)return row==selected?16:0;
 return focus_light(dash_row_pose(now),row);
}
/* A partial row at each edge keeps both the contents and the thumb
 * moving together. Clip before painting text, icons or separators. */
struct DashScroll {int first,end,shift,offset,cy,cb;};
static struct DashScroll dash_scroll_begin(int group,int selected,int count,int visible,int top,int span,u32 now){
 int pose=dash_controls.group==group&&dash_controls.row==selected?dash_row_pose(now):selected*256;
 int offset=pose-(visible/2)*256;
 if(offset<0)offset=0;
 if(offset>(count-visible)*256)offset=(count-visible)*256;
 int frac=offset%256;
 struct DashScroll s={offset/256,visible+(frac!=0),(frac*span+128*visible)/(256*visible),offset,clip_y,clip_bottom};
 if(clip_y<top)clip_y=top;
 if(clip_bottom>top+span)clip_bottom=top+span;
 return s;
}
static void dash_scroll_end(struct DashScroll s){clip_y=s.cy;clip_bottom=s.cb;}
static int dash_press_light(int index,u32 now){
 if(!dash_controls.last_button)return 0;
 u32 age=now-dash_controls.press[index],end=BT_PRESS_MS;
 if(age>=end)return 0;
 u32 peak=90u;
 return age<peak?4+(12*frame_ease(age,peak)+128)/256:
  16-(frame_ease(age-peak,end-peak)+8)/16;
}

/* Rasterise the two halves of the triangle into separate pause bars.
 * 17 coverage masks cost 1.7 KiB. Colour comes from the current theme. */
static u8 dash_play_mask[17][10][10];
static void dash_prepare_play_masks(void){
 static int ready;
 if(ready)return;
 for(int k=0;k<=16;k++)for(int y=0;y<10;y++){
  int d=y<5?4-y:y-5;
  int tip=256-(2*d+1)*48;
  int split=(-192+tip)/2;
  int left=hud_lerp(-192,-256,k*16),right=hud_lerp(tip,256,k*16);
  int a=hud_lerp(split,-64,k*16),b=hud_lerp(split,64,k*16);
  for(int x=0;x<10;x++){
   int lo=(x-5)*64,hi=lo+64;
   int first=(a<hi?a:hi)-(left>lo?left:lo);
   int last=(right<hi?right:hi)-(b>lo?b:lo);
   int coverage=(first>0?first:0)+(last>0?last:0);
   dash_play_mask[k][y][x]=(coverage*15+32)/64;
  }
 }
 ready=1;
}
static void dash_transport_glyph(int cx,int cy,int pose,int light){
 const u8(*mask)[10]=dash_play_mask[(pose+8)/16];
 u16 ink=dash_accent();
 gps_ring(cx*8,cy*8,92+(light*10+8)/16,0,ink,4+(light*6+8)/16);
 for(int y=0;y<10;y++)for(int x=0;x<10;x++){
  if(mask[y][x])blend_pixel(cx+x-5,cy+y-5,ink,mask[y][x]);
 }
}

/* A single state indicator replaces the three virtual buttons. Collapse
 * the outer bars into the two pause strokes. Skip feedback is momentary. */
static void dash_media_symbol(int cx,int cy,int pose,int dir,int light,u32 now){
 int saved=hud_ink_alpha;
 hud_ink_alpha=saved*(16-light)/16;
 for(int i=0;i<4;i++){
  int phase=(now/55u+i*5u)%16,peak=phase>8?16-phase:phase;
  int inner=i==1||i==2;
  int h=hud_lerp(inner?12:0,5+peak,pose);
  int x=cx+hud_lerp(i<2?-5:2,i*4-7,pose);
  if(h)round_rect(x,cy-h/2,inner&&pose<128?3:2,h,1,dash_accent(),15);
 }
 if(light){
  hud_ink_alpha=saved*light/16;
  int x=cx+dir*(light-8)/4;
  hud_play_triangle(x-dir*5,cy,dir,dash_accent());
  hud_rect_ink(x+dir*4-(dir<0),cy-5,2,11,dash_accent());
 }
 hud_ink_alpha=saved;
}

/* One pixel per 20 Hz tick, with a reading pause and gentle acceleration.
 * A repeated run enters through the other edge before the first disappears.
 * Short-lived notices travel only as far as the last visible character. */
static int dash_marquee_offset(int span,int room,u32 elapsed,int notice){
 if(span<=room)return 0;
 if(notice){
  if(elapsed<=600u)return 0;
  int d=(int)((elapsed-600u)/40u);
  return d<span-room?d:span-room;
 }
 int cycle=span+24;
 int tick=(elapsed/50u)%(cycle+32u);
 if(tick<24)return 0;
 tick-=24;
 if(tick<8)return (tick*tick+8)/16;
 if(tick>cycle){int tail=cycle+8-tick;return cycle-(tail*tail+8)/16;}
 return tick-4;
}
static void dash_media_line(int x,int y,int w,int h,int face,const char*s,u16 ink,u32 elapsed,int notice){
 if(!s[0]||w<12||h<=0||h>20)return;
 struct Ink a=*ink_bounds(s,face);
 int rtl=ui_language_rtl(),overflow=a.w>w;
 int ox=clip_x,orr=clip_right,oy=clip_y,ob=clip_bottom;
 if(clip_x<x)clip_x=x;
 if(clip_right>x+w)clip_right=x+w;
 if(clip_y<y)clip_y=y;
 if(clip_bottom>y+h)clip_bottom=y+h;
 if(clip_x<clip_right&&clip_y<clip_bottom){
  int shift=dash_marquee_offset(a.w,w,elapsed,notice);
  int start=rtl?x+w-a.w+shift:x-shift,top=y+(h-a.h)/2-a.t;
  /* Soften cut edges cleanly into the glass below (8 px full-alpha ramp). */
  u16 rim[20][16];
  int fade=overflow&&w>=20&&x>=clip_x&&x+w<=clip_right;
  if(fade)for(int j=clip_y;j<clip_bottom;j++)for(int i=0;i<8;i++){
   rim[j-y][i]=fb[j*W+x+i];rim[j-y][i+8]=fb[j*W+x+w-1-i];
  }
  label(start-a.l,top,face,s,ink,0);
  if(overflow&&!notice&&shift+w>a.w+24)
   label(start-a.l+(rtl?-1:1)*(a.w+24),top,face,s,ink,0);
  if(fade){
   int lead=shift<8?shift:8,tail=notice&&a.w-w-shift<8?a.w-w-shift:8;
   if(!notice&&a.w+24-shift<lead)lead=a.w+24-shift;
   if(lead<0)lead=0;if(tail<0)tail=0;
   for(int j=clip_y;j<clip_bottom;j++)for(int i=0;i<8;i++){
    u16*l=fb+j*W+x+i,*r=fb+j*W+x+w-1-i;
    int al=((rtl?tail:lead)*(8-i)+2)/4;if(al>16)al=16;
    int ar=((rtl?lead:tail)*(8-i)+2)/4;if(ar>16)ar=16;
    if(al)*l=hud_mix16(*l,rim[j-y][i],al);
    if(ar)*r=hud_mix16(*r,rim[j-y][i+8],ar);
   }
  }
 }
 clip_x=ox;clip_right=orr;clip_y=oy;clip_bottom=ob;
}
