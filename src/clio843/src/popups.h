/* Shared live popup model and presentation. Action handlers retain ownership of
 * modal state; copied view data survives closing, deletion and page changes. */
enum {POPUP_ITEMS=9};
struct PopupItem {int x,y,w,face,button;u16 ink;char text[193];};
struct PopupView {int key,count,selected;struct HudBox box;struct PopupItem item[POPUP_ITEMS];};
static struct {
 struct PopupView card,previous;
 struct HudBox from,to,focus_from,focus_to;
 u32 at,content_at,focus_at,presented_at;
 int key;
} popup;
static int popup_requested_key(void){
 if(ts_active||qr_pill_presenting())return 0;
 if(modal!=MOD_NONE)return modal;


 return 0;
}
static void popup_text(struct PopupView*v,int x,int y,int w,int face,const char*s,u16 ink,int button){
 if(v->count>=POPUP_ITEMS)return;
 struct PopupItem*i=&v->item[v->count++];i->x=x;i->y=y;i->w=w;i->face=face;i->ink=ink;i->button=button;
 copystr(i->text,sizeof(i->text),s);
}
static void popup_option(struct PopupView*v,int x,int y,int w,const char*s,int choice){
 if(choice==modal_choice)v->selected=v->count;
 popup_text(v,x,y,w,CONFIRMATION_FACE,s,C_WHITE,1);
}
static void popup_build(struct PopupView*v,int key){
 memzero(v,sizeof(*v));v->key=key;v->selected=-1;
 if(key==MOD_ARRIVED_STOP||key==MOD_ARRIVED_DEST){
  v->box=hud_box(100,101,280,70);
  popup_text(v,112,112,256,1,ui_tr(key==MOD_ARRIVED_STOP?"Arrived at stop":"Destination reached"),C_WHITE,0);
  char hint[64];copystr(hint,sizeof(hint),ui_tr(key==MOD_ARRIVED_STOP?"Continue in ":"Finish in "));
  u32 now=s_now_ms(),left=arrival_modal_deadline&&time_before_u32(now,arrival_modal_deadline)?arrival_modal_deadline-now:0;
  append_int(hint,sizeof(hint),(int)((left+999u)/1000u));appendstr(hint,sizeof(hint),"s");
  popup_text(v,112,138,256,0,hint,C_CYAN,0);return;
 }
 if(key==MOD_INTELLIGENCE_NOTICE){
  const char*ttl=ui_tr("Intelligent Navigation");
  const char*l1=ui_tr("Learns from your journeys.");
  const char*l2=ui_tr("Driving history stays on this device.");
  const char*l3=ui_tr("Change or disable it in Settings.");
  const char*btn=ui_tr("Continue");
  int tw=width(ttl,1),w1=width(l1,0),w2=width(l2,0),w3=width(l3,0);
  if(w1>tw)tw=w1;if(w2>tw)tw=w2;if(w3>tw)tw=w3;
  int bw=width(btn,CONFIRMATION_FACE)+44;
  if(bw<132)bw=132;if(bw>200)bw=200;
  int w=(tw>bw?tw:bw)+36;
  if(w<224)w=224;if(w>432)w=432;
  int x=(W-w)/2;
  v->box=hud_box(x,68,w,128);
  popup_text(v,x+14,78,w-28,1,ttl,C_WHITE,0);
  popup_text(v,x+14,101,w-28,0,l1,C_MUTED,0);
  popup_text(v,x+14,119,w-28,0,l2,C_MUTED,0);
  popup_text(v,x+14,137,w-28,0,l3,C_MUTED,0);
  popup_option(v,x+(w-bw)/2,164,bw,btn,0);return;
 }
 /* Only the live route-point and resume confirmations use this
  * popup renderer. Stop and place actions belong to the route hub. */
 if(key!=MOD_ROUTE_POINT&&key!=MOD_RESUME_TRIP)return;
 int w=280,h=72,x=(W-w)/2,y=(H-h)/2;
 v->box=hud_box(x,y,w,h);
 const char*title=key==MOD_ROUTE_POINT?(pending_point_stop?"Add point as stop?":"Route to point?"):
  "Resume saved trip?";
 popup_text(v,x+12,y+10,w-24,CONFIRMATION_FACE,ui_tr(title),C_WHITE,0);
 int bw=(w-40)/2;popup_option(v,x+14,y+38,bw,ui_tr("Yes"),0);popup_option(v,x+26+bw,y+38,bw,ui_tr("No"),1);
}
/* Every confirmation and keyboard-triggered popup remains
 * above the bottom driving pills. Rebase the content with the card, rather
 * than merely clipping or shrinking its glass background. */
static void popup_fit_between_pills(struct PopupView*v){
 int top=44,bottom=HUD_BOTTOM_Y-8;
 for(int i=HC_STATUS;i<=HC_CLOCK;i++){
  struct HudBox pill=hud_tween[i].target.box;
  if(pill.a&&pill.y+pill.h+8>top)top=pill.y+pill.h+8;
 }
 const int bottom_ids[]={HC_SPEED,HC_ROAD,HC_TURN};
 for(unsigned i=0;i<sizeof(bottom_ids)/sizeof(bottom_ids[0]);i++){
  struct HudBox pill=hud_tween[bottom_ids[i]].target.box;
  if(pill.a&&pill.y-8<bottom)bottom=pill.y-8;
 }
 if(bottom<top+76)top=bottom-76;
 struct HudBox old=v->box;
 if(!old.a)return;
 int available=bottom-top,h=old.h<available?old.h:available;
 int y=44+(bottom-44-h)/2;
 if(y<top)y=top;
 if(y==old.y&&h==old.h)return;
 for(int i=0;i<v->count;i++){
  int rel=v->item[i].y-old.y;
  /* Keep a margin for text and selection surfaces at each edge. */
  v->item[i].y=y+8+(rel-8)*(h-16)/(old.h-16);
 }
 v->box.y=y;v->box.h=h;
}

static struct HudBox popup_lerp_box(struct HudBox a,struct HudBox b,int q){
 if(q==256)return b;if(!q)return a;
 return (struct HudBox){hud_lerp(a.x,b.x,q),hud_lerp(a.y,b.y,q),hud_lerp(a.w,b.w,q),hud_lerp(a.h,b.h,q),hud_lerp(a.a,b.a,q)};
}
static struct HudBox popup_pose(u32 now){return popup_lerp_box(popup.from,popup.to,hud_ease(now-popup.at,320));}
static struct HudBox popup_focus(u32 now){return popup_lerp_box(popup.focus_from,popup.focus_to,hud_ease(now-popup.focus_at,160));}
static struct HudBox popup_item_box(const struct PopupView*v){
 if(v->selected<0||v->selected>=v->count)return (struct HudBox){0};
 const struct PopupItem*i=&v->item[v->selected];return (struct HudBox){i->x-v->box.x,i->y-v->box.y,i->w,22,256};
}
static int popup_text_changed(const struct PopupView*a,const struct PopupView*b){
 if(a->count!=b->count)return 1;
 for(int i=0;i<a->count;i++)if(!streq(a->item[i].text,b->item[i].text)||a->item[i].ink!=b->item[i].ink)return 1;
 return 0;
}
static void popup_reset(void){memzero(&popup,sizeof(popup));}
static void popup_prepare(u32 now){
 int key=popup_requested_key();
 if(!key){
  if(popup.key){
   struct HudBox b=popup_pose(now);popup.from=b;popup.to=b;
   /* Retain the live content/focus phase while fading out: interrupting a
    * text or selection transition must not jump to its final appearance. */
   popup.to.x+=12;popup.to.y+=8;popup.to.w-=24;popup.to.h-=16;popup.to.a=0;popup.at=now;popup.key=0;
  }return;
 }
 struct PopupView next;popup_build(&next,key);popup_fit_between_pills(&next);
 struct HudBox here=popup_pose(now);
 int changed=popup.key!=next.key||!hud_box_eq(popup.to,next.box);
 if(changed){
  popup.previous=popup.card;popup.card=next;
  popup.from=here;popup.to=next.box;popup.at=now;popup.key=next.key;
  if(here.a<=0){popup.from=next.box;popup.from.x+=12;popup.from.y+=8;popup.from.w-=24;popup.from.h-=16;popup.from.a=0;popup.content_at=now-320u;}
  else popup.content_at=now;
  popup.focus_from=popup.focus_to=popup_item_box(&next);popup.focus_at=now-160u;
 }else{
  if(popup_text_changed(&popup.card,&next)){
   if(now-popup.content_at>=110u)popup.previous=popup.card;
   popup.content_at=now;
  }
  struct HudBox focus=popup_item_box(&next);
  if(!hud_box_eq(popup.focus_to,focus)){popup.focus_from=popup_focus(now);popup.focus_to=focus;popup.focus_at=now;}
  popup.card=next;
 }
}
static int popup_animating(u32 now){
 return (popup.from.a||popup.to.a)&&((now-popup.at<320u||(s32)(popup.presented_at-popup.at)<320)||
  (popup.to.a&&(now-popup.content_at<320u||(s32)(popup.presented_at-popup.content_at)<320||
   now-popup.focus_at<160u||(s32)(popup.presented_at-popup.focus_at)<160)));
}
static void popup_settle_for_capture(u32 now){
 popup.at=now-320u;popup.content_at=now-320u;popup.focus_at=now-160u;popup.presented_at=now;
}
static void popup_paint(u32 now){
 struct HudBox b=popup_pose(now);if(b.a<=0)return;
 hud_menu_glass(b,0);
 int ox=clip_x,oy=clip_y,orr=clip_right,ob=clip_bottom,oa=hud_ink_alpha;
 if(b.x+8>clip_x)clip_x=b.x+8;if(b.y+5>clip_y)clip_y=b.y+5;
 if(b.x+b.w-8<clip_right)clip_right=b.x+b.w-8;if(b.y+b.h-5<clip_bottom)clip_bottom=b.y+b.h-5;
 const struct PopupView*v=&popup.card;unsigned age=now-popup.content_at;int opacity=256;
 if(age<110u){v=&popup.previous;opacity=256-hud_ease(age,110u);}
 else if(age<320u)opacity=hud_ease(age-110u,210u);
 int alpha=(b.a*opacity+128)>>8;
 int dx=b.x+b.w/2-(v->box.x+v->box.w/2),dy=b.y-v->box.y;
 for(int i=0;i<v->count;i++)if(v->item[i].button){
  const struct PopupItem*r=&v->item[i];
  hud_glass_surface((struct HudBox){r->x+dx,r->y+dy,r->w,22,alpha},appearance_role(AP_MENU,theme_resolved?rgb(26,39,54):rgb(226,235,244)),C_BORDER,appearance.enabled?14u:5u,0);
 }
 struct HudBox focus=age<110u?popup_item_box(v):popup_focus(now);
 if(focus.a){
  focus.x+=v->box.x+dx;focus.y+=v->box.y+dy;focus.a=alpha;
  /* Day selections retain the menu's exact blue rather than a pale blend. */
  hud_glass_surface(focus,C_ACTIVE,C_CYAN,appearance.enabled?16u:(theme_resolved?12u:16u),0);
 }
 hud_ink_alpha=(16*alpha+128)>>8;
 for(int i=0;i<v->count;i++){
  const struct PopupItem*r=&v->item[i];
  u16 ink=r->ink;
  if(r->button&&focus.a){
   int x0=r->x+dx>focus.x?r->x+dx:focus.x,y0=r->y+dy>focus.y?r->y+dy:focus.y;
   int x1=r->x+dx+r->w<focus.x+focus.w?r->x+dx+r->w:focus.x+focus.w;
   int y1=r->y+dy+22<focus.y+focus.h?r->y+dy+22:focus.y+focus.h;
   if(x1>x0&&y1>y0)ink=hud_mix16(ink,C_ACTIVE_TEXT,(unsigned)((x1-x0)*(y1-y0)*16/(r->w*22)));
  }
  compact_center(r->x+dx+r->w/2,r->y+dy+(r->button?3:0),r->w- (r->button?16:0),r->face,r->text,ink);
 }
 clip_x=ox;clip_y=oy;clip_right=orr;clip_bottom=ob;hud_ink_alpha=oa;
}

static void draw_modal(void){
 u32 now=hud_now_ms();popup_prepare(now);popup_paint(now);popup.presented_at=now;
}
