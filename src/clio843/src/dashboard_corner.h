/* One glass surface, no taller than the dashboard clock. The content,
 * glass bounds and volume readout have independent animation clocks.
 * Speculative frames read poses, never advancing the queue or its timers. */
enum { DN_MAX=2,DN_SOURCE=1,DN_VOLUME,DN_LINK,DN_FEEDBACK,DN_ROUTE,DN_CALL,DN_GPS,
 DN_EVENT,DN_MOVE=200,DN_CHANGE=160,DN_VOLUME_W=51 };
struct DashItem {
 struct DashNotice notice,old;
 struct HudBox from,target;
 int key,change;
 u32 at,text_at,old_at;
};
struct DashCandidate {struct DashNotice notice;int key,priority;u32 stamp;};
static struct {
 struct DashItem item;
 int active,to,progress,top,bottom,volume_from,volume_to,volume_change;
 char volume[16],previous[16];
 u32 serial,volume_at,value_at;
} dash_corner;
static int dash_preview_header_busy(void){
 return dash_idle_preview()&&dash_corner.top==DASH_MARGIN&&(dash_corner.to||dash_corner.active);
}
static int dash_corner_room(void){
 if(dash_expanded&&!sheet_page&&modal==MOD_NONE&&!ts_active&&!qr_pill_presenting()){
  const struct HudCard*c=dash_card(HC_CLOCK);
  int has_icon=c->kind!=0;
  int has_temp=c->detail[0]!=0&&!streq(c->detail,"--");
  int clock_w=has_icon&&has_temp?DASH_FULL_WEATHER:has_temp?122:has_icon?106:80;
  if(dash_journey()&&clock_w<DASH_FULL_JOURNEY)clock_w=DASH_FULL_JOURNEY;
  return W-clock_w-3*DASH_MARGIN;
 }
 int panel=dash_panel_width();
 if(dash_journey()&&panel<DASH_FULL_JOURNEY+DASH_MARGIN)panel=DASH_FULL_JOURNEY+DASH_MARGIN;
 return W-panel-((rp_active||deck_view.only)?2:3)*DASH_MARGIN;
}
static struct HudBox dash_notice_pose(const struct DashItem*i,u32 now){
 return popup_lerp_box(i->from,i->target,frame_ease(now-i->at,DN_MOVE));
}
static int dash_volume_pose(u32 now){
 return hud_lerp(dash_corner.volume_from,dash_corner.volume_to,frame_ease(now-dash_corner.volume_at,DN_MOVE));
}
static int dash_notice_animating(u32 now){
 const struct DashItem*i=&dash_corner.item;
 if(!dash_corner.to)return 0;
 return i->change||dash_corner.volume_change||
  (i->notice.media&&(i->notice.media==D_MEDIA_TRACK||now-i->text_at<260u||
   (i->notice.detail[0]&&ink_bounds(i->notice.detail,0)->w>i->target.w-49-dash_corner.volume_to)));
}
static void dash_offer(struct DashCandidate*list,int*count,int key,int priority,u32 stamp,const struct DashNotice*n){
 if(!n->title[0])return;
 int pos=0;
 for(;pos<*count;pos++){
  if(streq(n->title,list[pos].notice.title)&&streq(n->detail,list[pos].notice.detail))return;
  if(priority>list[pos].priority||(priority==list[pos].priority&&!time_before_u32(stamp,list[pos].stamp)))break;
 }
 if(pos==DN_MAX)return;
 if(*count<DN_MAX)(*count)++;
 for(int k=*count-1;k>pos;k--)list[k]=list[k-1];
 list[pos]=(struct DashCandidate){*n,key,priority,stamp};
}
static void dash_offer_text(struct DashCandidate*list,int*count,int key,int level,u32 stamp,const char*s){
 struct DashNotice n={.ink=hud_status_colour(level,C_WHITE)};
 copystr(n.title,sizeof(n.title),s);
 dash_offer(list,count,key,level>=HUD_WARNING,stamp,&n);
}
static int dash_collect_notices(struct DashCandidate*list,u32 now){
 const struct HudCard*s=dash_card(HC_STATUS);
 int count=0;
 struct DashNotice n={0};
 if(hw_bluetooth_enabled&&handset.state==CALL_ACTIVE&&
    (dash_idle_preview()||dash_expanded||dash_call_yielded()||(dash_call_minimized&&hud_event_visible<0))){
  n.counter=1;char dur[16];call_time(dur);copystr(n.title,sizeof(n.title),ui_tr("In call"));
  appendstr(n.title,sizeof(n.title),"  ");appendstr(n.title,sizeof(n.title),dur);
  n.ink=hud_status_colour(HUD_SUCCESS,C_CYAN);dash_offer(list,&count,DN_CALL,2,now,&n);
 }
 if(s->kind==HUD_CALC||s->kind==HUD_FAILURE||s->kind==HUD_SLOWDOWN||s->kind==HUD_CONGESTION||
    s->kind==HUD_NOTICE||(s->kind==HUD_SYSTEM&&hud_event_visible<0)){
  n=(struct DashNotice){0};
  if(dash_notice(&n,s))dash_offer(list,&count,DN_ROUTE,2,hud_navigation.changed,&n);
 }
 if(hud_media.kind){
  n=(struct DashNotice){0};
  if(dash_notice(&n,&hud_media))
   dash_offer(list,&count,DN_SOURCE,0,dash_transport.kind?dash_transport.changed:hud_source.changed,&n);
 }
 if(hud_connection.kind){
  char link[96]="";int named=reading_present(hud_connected_name);
  copystr(link,sizeof(link),ui_tr(named?"Connected to":"Connected"));
  if(named){appendstr(link,sizeof(link)," ");appendstr(link,sizeof(link),hud_connected_name);}
  dash_offer_text(list,&count,DN_LINK,HUD_SUCCESS,hud_connection.changed,link);
 }
 if(hud_bt_feedback.kind&&!(sheet_page==P_PAIR&&menu_pair_connected&&streq(hud_bt_text,ui_tr("Phone connected"))))
  dash_offer_text(list,&count,DN_FEEDBACK,hud_bt_level,hud_bt_feedback.changed,hud_bt_text);
 for(int j=0;j<HUD_EVENT_COUNT;j++){
  const struct HudEvent*e=&hud_events[j];if(!e->left)continue;
  n=(struct DashNotice){.message=e->message,.weather=j==HUD_EVENT_WEATHER,
    .ink=e->message?C_CYAN:hud_status_colour(e->level,C_WHITE)};
  copystr(n.title,sizeof(n.title),e->text);
  if(e->message)copystr(n.detail,sizeof(n.detail),e->preview);
  int prio=e->level>=HUD_WARNING?1:0;
  if(j>=HUD_EVENT_ACTION&&e->level==HUD_SUCCESS&&(streq(e->text,ui_tr("Arrived at stop"))||streq(e->text,ui_tr("Destination reached"))))prio=3;
  dash_offer(list,&count,DN_EVENT+j,prio,e->changed,&n);
 }
 if(!count&&!hud_audio.kind&&!gps_display_fix())dash_offer_text(list,&count,DN_GPS,HUD_INFO,now,ui_tr("Waiting for GPS"));
 return count;
}
/* Measure changing numbers consistently for both layout and text fitting. */
static const char*dash_notice_measure(const struct DashNotice*n,char steady[193]){
 if(!n->counter)return n->title;
 copystr(steady,193,n->title);
 for(char*p=steady;*p;p++)if(*p>='0'&&*p<='9')*p='8';
 return steady;
}
static struct HudBox dash_notice_target(const struct DashNotice*n,int y,int volume){
 if(!n->title[0])return hud_box(pref.map_right?W-DASH_MARGIN-68:DASH_MARGIN,y,68,32);
 char steady[193];const char*title=dash_notice_measure(n,steady);
 int w=width(title,3),d=width(n->detail,0);
 int tag=n->tag[0]?width(n->tag,0)+18:0;
 int room=dash_corner_room();
 int h=!n->media&&!n->detail[0]&&!n->message&&!n->progress&&!n->weather&&
   width(title,1)+tag+volume<=room-22?32:DASH_TOP_H;
 w=(w>d?w:d)+(n->media?51:20+(n->message||n->weather?23:0)+tag);
 if(n->media&&w<128)w=128;
 if(w<56)w=56;
 w+=volume;
 if(w>room)w=room;
 return hud_box(pref.map_right?W-DASH_MARGIN-w:DASH_MARGIN,y,w,h);
}
static int dash_notice_changed(const struct DashNotice*a,const struct DashNotice*b){
 return a->counter!=b->counter||a->media!=b->media||a->message!=b->message||a->weather!=b->weather||
  a->ink!=b->ink||!streq(a->tag,b->tag)||!streq(a->title,b->title)||!streq(a->detail,b->detail);
}
static void dash_mark_event(int key){
 if(key>=DN_EVENT){
  struct HudEvent*e=&hud_events[key-DN_EVENT];e->shown=e->order;
 }
}
static void dash_corner_sample(u32 now){
 int idle=dash_idle_preview();
 struct DashItem*i=&dash_corner.item;
 if(dash_guidance(dash_card(HC_STATUS))||(!idle&&!dash_eligible(now))||modal!=MOD_NONE||
    dash_notice_blocked()||freecam_transition_active()){
  if(i->key){
   u32 serial=dash_corner.serial+1;memzero(&dash_corner,sizeof(dash_corner));dash_corner.serial=serial;
  }
  return;
 }
 struct DashCandidate list[DN_MAX];
 int count=dash_collect_notices(list,now);
 int top=DASH_MARGIN,bottom=H;
 if(idle){
  struct HudBox drawer=rp_drawer_live_box(now),pill=rp_pill_pose(now);
  if(drawer.a)bottom=drawer.y-DASH_GAP;
  if(pill.a&&bottom>=DASH_BODY_Y+DASH_TOP_H)top=DASH_BODY_Y;
 }
 dash_corner.top=top;dash_corner.bottom=bottom;
 struct DashNotice n={0};
 int key=count?list[0].key:hud_audio.kind?DN_VOLUME:0;
 if(count){
  n=list[0].notice;
  dash_mark_event(key);
  /* Two short notices share the title and subtitle. Preserve paired
   * content (sender and message, track and artist, call actions). */
  if(count>1&&list[0].priority==list[1].priority&&!hud_busy_approach()&&!n.detail[0]&&!n.progress&&!n.media&&!n.message&&!n.weather&&
     !list[1].notice.message&&!list[1].notice.progress&&!list[1].notice.weather&&key!=DN_CALL){
   const struct DashNotice*sub=&list[1].notice;
   if(sub->tag[0]){
    copystr(n.detail,sizeof(n.detail),sub->tag);appendstr(n.detail,sizeof(n.detail),"  ");
   }
   appendstr(n.detail,sizeof(n.detail),sub->title);
   dash_mark_event(list[1].key);
  }
 }
 if(hud_event_visible>=0&&!hud_events[hud_event_visible].shown)hud_event_visible=-1;
 if(!key&&!i->key)return;
 if(key){
  int volume=hud_audio.kind&&key!=DN_CALL?DN_VOLUME_W:0;
  struct HudBox target=dash_notice_target(&n,top,volume);
  int fresh=!i->key;
  if(fresh){
   i->from=i->target=target;i->from.y-=target.h+DASH_GAP;i->from.a=0;
   i->at=i->text_at=now;dash_corner.serial++;
   dash_corner.volume_from=dash_corner.volume_to=volume;
   dash_corner.volume_at=now;dash_corner.volume_change=0;
  }else if(!hud_box_eq(target,i->target)){
   i->from=dash_notice_pose(i,now);i->target=target;i->at=now;dash_corner.serial++;
  }
  if(dash_corner.volume_to!=volume){
   dash_corner.volume_from=dash_volume_pose(now);
   dash_corner.volume_to=volume;dash_corner.volume_at=now;dash_corner.serial++;
  }
  if(volume&&!streq(dash_corner.volume,car.volume)){
   dash_corner.volume_change=!fresh&&dash_volume_pose(now)>0;
   copystr(dash_corner.previous,sizeof(dash_corner.previous),dash_corner.volume);
   copystr(dash_corner.volume,sizeof(dash_corner.volume),car.volume);
   dash_corner.value_at=now;dash_corner.serial++;
  }
  /* One transition per event. Tick the call clock and transfer count
   * in place without restarting the entrance or changing its deadline. */
  int tick=key==i->key&&n.counter&&n.counter==i->notice.counter;
  if(tick&&(!streq(n.title,i->notice.title)||n.value!=i->notice.value))dash_corner.serial++;
  if(!fresh&&!tick&&(key!=i->key||dash_notice_changed(&i->notice,&n))){
   if(!i->change||now-i->text_at>=DN_CHANGE/2){
    i->old=i->notice;i->old_at=i->text_at;i->text_at=now;i->change=1;
   }
   dash_corner.serial++;
  }
  i->key=key;i->notice=n;dash_corner.to=target.h+DASH_GAP;
  dash_corner.progress=n.progress;
 }else if(i->target.a){
  i->from=dash_notice_pose(i,now);i->target=i->from;i->target.a=0;
  i->target.y=top-i->target.h-DASH_GAP;i->at=now;dash_corner.serial++;
  dash_corner.to=0;
 }
 if(i->change&&now-i->text_at>=DN_CHANGE)i->change=0;
 if(dash_corner.volume_change&&now-dash_corner.value_at>=100u)dash_corner.volume_change=0;
 dash_corner.active=now-i->at<DN_MOVE||now-dash_corner.volume_at<DN_MOVE;
 if(!dash_corner.active&&!key){
  i->key=0;dash_corner.progress=0;
 }
}

static void dash_notice_media_line(int x,int y,int w,int h,int face,const char*text,u16 ink,u32 age,int centre){
 /* Use up to three pixels of each text inset before scrolling.
  * Centre the visible glyphs, including their side bearings. */
 if(centre){
  struct Ink a=*ink_bounds(text,face);
  if(a.w<=w+6){
   label(x+(w-a.w)/2-a.l,y+(h-a.h)/2-a.t,face,text,ink,0);return;
  }
 }
 dash_media_line(x,y,w,h,face,text,ink,age,1);
}
static void dash_paint_media_notice(const struct DashNotice*n,struct HudBox b,u32 age,u32 now,int centre){
 int rtl=ui_language_rtl(),cy=b.y+b.h/2;
 int cx=rtl?b.x+b.w-20:b.x+20;
 int x=b.x+(rtl?10:39),w=b.w-49;
 if(centre&&w>0){
  int tw=width(n->title,3),dw=n->detail[0]?width(n->detail,0):0;
  int text_w=tw>dw?tw:dw;
  if(text_w>w)text_w=w;
  int group_w=29+text_w;
  int gx=b.x+(b.w-group_w)/2;
  cx=rtl?gx+group_w-10:gx+10;
  x=rtl?gx:gx+29;
  w=text_w;
 }
 int q=frame_ease(age,210u);
 if(n->media==D_MEDIA_PLAY||n->media==D_MEDIA_PAUSE){
  dash_transport_glyph(cx,cy,n->media==D_MEDIA_PLAY?256-q:q,(256-q)/16);
 }else{
  int skip=n->media==BT_TRANSPORT_PREVIOUS||n->media==BT_TRANSPORT_NEXT;
  gps_ring(cx*8,cy*8,99,0,dash_accent(),3);
  dash_media_symbol(cx,cy,256,n->media==BT_TRANSPORT_PREVIOUS?-1:1,
    skip?16:0,now);
 }
 dash_notice_media_line(x,b.y+(n->detail[0]?4:12),w,20,3,n->title,C_WHITE,age,centre);
 if(n->detail[0])dash_notice_media_line(x,b.y+23,w,15,0,n->detail,C_MUTED,age,centre);
}
static void dash_notice_ink(const struct DashNotice*n,struct HudBox b,u32 age,u32 now,int in_header){
 if(n->media){dash_paint_media_notice(n,b,age,now,in_header);return;}
 int x=b.x+10,w=b.w-20,rtl=ui_language_rtl();
 int px=x,pw=w;
 char steady[193];const char*measure=dash_notice_measure(n,steady);
 int icon_w=(n->message||n->weather)?23:0;
 int tag_w=n->tag[0]?width(n->tag,0)+18:0;
 if(in_header&&(icon_w||tag_w)){
  int lead_w=icon_w+tag_w;
  int avail=w-lead_w;if(avail<0)avail=0;
  int text_w=0;
  if(n->detail[0]){
   int tf=dash_fit(measure,avail,3);
   int tw=width(n->title,tf),dw=width(n->detail,0);
   text_w=tw>dw?tw:dw;
  }else{
   char wa[193],wz[193];
   if(b.h>32&&width(measure,1)>avail&&hud_split_title(n->title,1,avail,wa,wz)){
    int aw=width(wa,1),zw=width(wz,1);
    text_w=aw>zw?aw:zw;
   }else{
    int tf=dash_fit(measure,avail,3);
    text_w=width(n->title,tf);
   }
  }
  if(text_w>avail)text_w=avail;
  int group_w=lead_w+text_w;
  int gx=b.x+(b.w-group_w)/2;
  if(gx<b.x+8)gx=b.x+8;
  x=gx;w=group_w;
 }
 if(icon_w){
  int ix=rtl?x+w-16:x;
  if(n->message)hud_message_icon(ix,b.y+14);
  else lw_draw_icon(ix,b.y+(b.h-15)/2,lw_banner_icon_cond(),16);
  if(!rtl)x+=23;
  w-=23;
 }
 if(tag_w){
  int pill_w=tag_w-6;
  int tx=in_header?(rtl?x+w-pill_w:x):(rtl?x+w-pill_w:x-3);
  round_rect(tx,b.y+(b.h-18)/2,pill_w,18,5,dash_accent(),3);
  box_text(tx,b.y,pill_w,b.h,0,n->tag,dash_accent());
  if(!rtl)x+=tag_w;
  w-=tag_w;
 }
 if(n->detail[0]){
  int tf=dash_fit(measure,w,3);
  if(in_header){
   box_text(x,b.y+3,w,20,tf,n->title,n->ink);
   box_text(x,b.y+23,w,15,0,n->detail,C_MUTED);
  }else if(rtl){
   int tw=width(n->title,tf);if(tw>w)tw=w;
   int dw=width(n->detail,0);if(dw>w)dw=w;
   dash_line(x+w-tw,b.y+3,tw+1,20,tf,n->title,n->ink);
   compact_fit(x+w-dw,b.y+22,dw+1,0,n->detail,C_MUTED);
  }else{
   dash_line(x,b.y+3,w,20,tf,n->title,n->ink);
   compact_fit(x,b.y+22,w,0,n->detail,C_MUTED);
  }
 }else{
  char a[193],z[193];
  if(b.h>32&&width(measure,1)>w&&hud_split_title(n->title,1,w,a,z)){
   if(in_header){
    box_text(x,b.y+3,w,18,1,a,n->ink);
    box_text(x,b.y+21,w,18,1,z,n->ink);
   }else{
    compact_fit(x,b.y+4,w,1,a,n->ink);
    compact_fit(x,b.y+22,w,1,z,n->ink);
   }
  }else{
   int tf=dash_fit(measure,w,3);
   if(in_header)box_text(x,b.y,w,b.h-(n->progress?6:0),tf,n->title,n->ink);
   else if(rtl){
    int tw=width(n->title,tf);if(tw>w)tw=w;
    dash_line(x+w-tw,b.y,tw+1,b.h-(n->progress?6:0),tf,n->title,n->ink);
   }else dash_line(x,b.y,w,b.h-(n->progress?6:0),tf,n->title,n->ink);
  }
 }
 if(n->progress){
  int bx=in_header?px:x,bw=in_header?pw:w;
  hud_rect_ink(bx,b.y+b.h-8,bw,2,C_BORDER);
  if(n->progress&HUD_PROGRESS_FILL){
   int filled=(bw*n->value+128)>>8;
   hud_rect_ink(bx+(rtl?bw-filled:0),b.y+b.h-8,filled,2,dash_accent());
  }else hud_loading_sweep(bx,b.y+b.h-8,bw,now);
 }

}
/* The speaker and reading live inside the shared glass. Only the number
 * rolls when the driver turns the volume knob. */
static void dash_speaker(int x,int y,int muted){
 static const u16 speaker[]={1,3,7,127,127,127,127,127,7,3,1};
 for(int row=0;row<11;row++)for(int k=0;k<7;k++)
  if(speaker[row]&(1<<k))blend_pixel(x+6-k,y+row-5,dash_accent(),15);
 if(muted){
  for(int k=-2;k<=2;k++){
   blend_pixel(x+12+k,y+k,dash_accent(),15);blend_pixel(x+12-k,y+k,dash_accent(),15);
  }
 }else for(int j=-6;j<=6;j++)for(int k=1;k<=8;k++){
  int r=k*k+j*j,a=0;
  if(j>=-3&&j<=3)a=16-iabs32(r-12)*2;
  int outer=16-iabs32(r-48);
  if(outer>a)a=outer;
  if(a>0)blend_pixel(x+6+k,y+j,dash_accent(),a>15?15:a);
 }
}
static const char*dash_volume_number(const char*s){return starts(s,"VOL ")?s+4:s;}
static void dash_paint_volume(struct HudBox b,int amount,u32 now){
 int alpha=hud_ink_alpha,cy=b.y+b.h/2,rtl=ui_language_rtl();
 int cx=dash_corner.item.key==DN_VOLUME?b.x+b.w/2:
   rtl?b.x+29-(DN_VOLUME_W-amount):b.x+b.w-29+(DN_VOLUME_W-amount);
 const char*s=dash_volume_number(dash_corner.volume);
 int oy=clip_y,ob=clip_bottom;
 hud_ink_alpha=alpha*amount/DN_VOLUME_W;
 if(dash_corner.item.key!=DN_VOLUME)round_rect(cx-23,cy-11,46,22,7,dash_accent(),3);
 dash_speaker(cx-17,cy,streq(s,"0"));
 int q=dash_corner.volume_change?frame_ease(now-dash_corner.value_at,100u):256;
 if(clip_y<cy-9)clip_y=cy-9;
 if(clip_bottom>cy+9)clip_bottom=cy+9;
 if(q<256)box_text(cx,cy-9-q*18/256,20,18,1,dash_volume_number(dash_corner.previous),C_WHITE);
 box_text(cx,cy-9+(256-q)*18/256,20,18,1,s,C_WHITE);
 clip_y=oy;clip_bottom=ob;hud_ink_alpha=alpha;
}
static void dash_paint_notices(u32 now,int map_x,int pad,int room,int q,const struct HudBox*slot){
 const struct DashItem*i=&dash_corner.item;
 if(!i->key)return;
 struct HudBox b=dash_notice_pose(i,now);
 if(slot){
  /* Travel inside the header's clipped row. The header owns the glass. */
  /* Use the animated width of the whole group, including its icon
   * and any volume readout. Both map orientations share one centre. */
  if(b.w>slot->w)b.w=slot->w;
  b.x=slot->x+(slot->w-b.w)/2;b.a=slot->a;
  b.y=slot->y+(slot->h-b.h)/2+hud_lerp(7,0,b.a);
 }else hud_place_in_map(&b,map_x,pad,room,q);
 if(!b.a||b.y+b.h<=clip_y)return;
 int ox=clip_x,orr=clip_right,oy=clip_y,ob=clip_bottom,oa=hud_ink_alpha;
 if(clip_y<dash_corner.top+pad)clip_y=dash_corner.top+pad;
 if(clip_bottom>dash_corner.bottom)clip_bottom=dash_corner.bottom;
 if(slot){
  if(clip_y<slot->y)clip_y=slot->y;
  if(clip_bottom>slot->y+slot->h)clip_bottom=slot->y+slot->h;
 }else{
  struct HudBox glass=b;glass.a=(b.a*oa+8)/16;dash_glass(glass,0);
 }
 if(clip_x<b.x+3)clip_x=b.x+3;
 if(clip_right>b.x+b.w-3)clip_right=b.x+b.w-3;
 if(clip_y<b.y+2)clip_y=b.y+2;
 if(clip_bottom>b.y+b.h-2)clip_bottom=b.y+b.h-2;
 if(clip_x<clip_right&&clip_y<clip_bottom){
  int centered=slot!=0||q<128;
  int tq=i->change?frame_ease(now-i->text_at,DN_CHANGE):256;
  int a=(oa*b.a+128)/256;
  int amount=dash_volume_pose(now);
  if(amount){
   hud_ink_alpha=a;
   /* Reveal from the text boundary, never over the title. */
   int left=clip_x,right=clip_right;
   if(i->key!=DN_VOLUME){
    if(ui_language_rtl()){if(clip_right>b.x+amount)clip_right=b.x+amount;}
    else if(clip_x<b.x+b.w-amount)clip_x=b.x+b.w-amount;
   }
   if(clip_x<clip_right)dash_paint_volume(b,amount,now);
   clip_x=left;clip_right=right;
   if(ui_language_rtl()){b.x+=amount;clip_x+=amount;}else clip_right-=amount;
   b.w-=amount;
  }
  if(b.w>=56&&tq<256&&i->old.title[0]){
   struct HudBox old=b;
   /* Clip outgoing labels at their original type size as glass contracts. */
   int room=dash_notice_target(&i->old,0,0).w;
   if(room>old.w){
    if(centered)old.x-=(room-old.w)/2;
    else if(pref.map_right)old.x-=room-old.w;
    old.w=room;
   }
   old.y-=tq*(b.h-4)/256;
   hud_ink_alpha=a*(256-tq)/256;
   if(hud_ink_alpha)dash_notice_ink(&i->old,old,now-i->old_at,now,centered);
  }
  if(tq<256&&b.w<i->target.w-dash_corner.volume_to){
   int w=i->target.w-dash_corner.volume_to;
   if(centered)b.x-=(w-b.w)/2;
   else if(pref.map_right)b.x-=w-b.w;
   b.w=w;
  }
  b.y+=(256-tq)*(b.h-4)/256;
  hud_ink_alpha=a*tq/256;
  if(b.w>=56&&hud_ink_alpha&&i->notice.title[0])
   dash_notice_ink(&i->notice,b,now-i->text_at,now,centered);
 }
 clip_x=ox;clip_right=orr;clip_y=oy;clip_bottom=ob;hud_ink_alpha=oa;
}
