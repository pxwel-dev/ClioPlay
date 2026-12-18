/* Match the clock divider's 8 px inset. All selectable rows share the
 * menu tile, and use the same bounds for both fill and glyph centring. */
enum {CALL_INSET=8,CALL_BOTTOM=GPS_HUD_FULL_H-CALL_INSET};
static void call_text(int x,int y,int w,int h,int face,const char*text,u16 colour){
 while(face&&(width(text,face)>w||ink_bounds(text,face)->h>h-2))face--;
 box_text(x,y,w,h,face,text,colour);
}
static void call_row_draw(struct HudBox b,int index,int count,const char*name,int selected,const char*time){
 int h=count==3?22:26,gap=count==3?3:4;
 int top=CALL_BOTTOM-count*h-(count-1)*gap;
 if(count==1)top=(46+CALL_BOTTOM-h)/2;
 int x=b.x+CALL_INSET,y=b.y+top+index*(h+gap),w=b.w-2*CALL_INSET;
 menu_tile(x,y,w,h,selected,hud_ink_alpha);
 u16 ink=selected?C_ACTIVE_TEXT:C_WHITE;
 if(time&&slen(time)==11){
  int tw=width("88:88",0)+4,rtl=ui_language_rtl();
  call_text(rtl?x+4:x+w-4-tw,y,tw,h,0,time+6,selected?ink:C_MUTED);
  call_text(x+5+(rtl?tw+4:0),y,w-14-tw,h,1,name,ink);
 }else call_text(x+5,y,w-10,h,1,name,ink);
}
static void call_item(struct HudBox b,int index,int count,const char*name,int selected){
 call_row_draw(b,index,count,name,selected,0);
}
static void call_meters(struct HudBox b){
 /* Two 22 px columns, each centred vertically on the elapsed time. */
 int x=b.x+14,y=b.y+77;
 if(handset.signal>=0&&handset.signal<=5)for(int i=0;i<5;i++){
  int height=4+2*i;
  hud_rect_ink(x+1+i*4,y+6-height,3,height,i<handset.signal?C_CYAN:C_BORDER);
 }
 if(handset.battery>=0&&handset.battery<=5){
  x=b.x+b.w-14-22;
  round_rect(x,y-5,20,10,2,C_BORDER,15);
  hud_rect_ink(x+20,y-2,2,4,C_BORDER);
  for(int i=0;i<handset.battery;i++)hud_rect_ink(x+3+i*3,y-3,2,6,C_CYAN);
 }
}
static void call_draw_compact(struct HudBox b){
 char duration[16];call_time(duration);
 const char*label=ui_tr("In call");
 int timer=width(duration,0),tw=width(label,0),room=b.w-28-timer;
 if(tw>room)tw=room;
 if(tw<=0)return;
 int start=b.x+(b.w-tw-12-timer)/2,cy=b.y+32;
 compact_fit(start,cy,tw,0,label,C_CYAN);
 hud_rect_ink(start+tw+5,cy+1,1,11,C_BORDER);
 compact_fit(start+tw+12,cy,timer,0,duration,C_WHITE);
}
static int call_list_count(void){
 if(!call_recents)return contact_count;
 return directory_enabled()&&!recent_refresh?recent_count:0;
}
static void call_draw(struct HudBox b,int target_mode,int prev_mode,int body_a){
 if(b.w<GPS_HUD_W)return;
 if((target_mode==GPS_HUD_COMPACT||prev_mode==GPS_HUD_COMPACT)&&handset.state==CALL_ACTIVE&&b.h>=34&&b.h<68){
  int strip_q=b.h<48?hud_ease((u32)(b.h-34),14):(b.h<=54?256:256-hud_ease((u32)(b.h-54),14));
  hud_ink_alpha=(body_a*strip_q+128)>>8;
  if(hud_ink_alpha)call_draw_compact(b);
 }
 if(b.h<92)return;
 int full_q=b.h<GPS_HUD_FULL_H?hud_ease((u32)(b.h-92),GPS_HUD_FULL_H-92):256;
 hud_ink_alpha=(body_a*full_q+128)>>8;
 if(!hud_ink_alpha)return;
 int state=handset.state,x=b.x+CALL_INSET,y=b.y,w=b.w-2*CALL_INSET;
 const char*label=handset.failed?ui_tr("Call failed"):handset.busy?"...":call_label();
 if(state<CALL_IDLE){
  call_text(x,y+51,w,22,2,ui_tr("Calls (beta)"),C_WHITE);
  call_text(x,y+77,w,18,1,label,C_MUTED);return;
 }
 if(state==CALL_IDLE){
  int total=call_list_count(),selected=call_recents?recent_index:contact_index;
  const struct Contact*rows=call_recents?recent_calls:contacts;
  int count=total>3?3:total;
  int header=count==3?18:34;
  call_text(x,y+28,w,header,0,label,C_CYAN);
  if(!count){
   const char*empty=ui_tr("Settings > Phone");
   if(call_recents)empty=recent_refresh?ui_tr("Syncing"):directory_status.state==PB_READY?ui_tr("Empty"):directory_label();
   call_text(x,y+62,w,26,1,empty,C_MUTED);return;
  }
  int first=selected>0?selected-1:0;
  if(first+count>total)first=total-count;
  for(int i=0;i<count;i++)call_row_draw(b,i,count,rows[first+i].name,first+i==selected,call_recents?rows[first+i].time:0);
  if(total>count){
   int thumb=udiv32(72u*count,total);
   int offset=udiv32((72u-thumb)*first,total-count);
   int rail=ui_language_rtl()?b.x+3:b.x+b.w-5;
   hud_rect_ink(rail,y+46,2,72,C_BORDER);
   hud_rect_ink(rail,y+46+offset,2,thumb,C_CYAN);
  }
  return;
 }
 const char*who=phone_lookup(handset.number);
 int rows=call_actions&&state!=CALL_MULTI?3:2;
 call_text(x,y+28,w,call_actions&&rows==2?34:18,1,who,C_WHITE);
 if(call_actions){
  call_item(b,0,rows,ui_tr("Back"),call_row==0);
  call_item(b,1,rows,ui_tr("Phone only"),call_row==1);
  if(rows==3)call_item(b,2,rows,ui_tr("End call"),call_row==2);
  return;
 }
 if(state==CALL_ACTIVE&&handset.rca&&!handset.failed&&!handset.busy){
  if(handset.rca<0)call_text(x,y+46,w,16,0,handset.rca==-1?"RCA mic off":"RCA ...",handset.rca==-1?C_WARN:C_CYAN);
  else{
   int left=x+(w-62)/2;
   call_text(left,y+46,34,16,0,"RCA",C_CYAN);
   for(int i=0;i<4;i++){
    int h=4+2*i;
    hud_rect_ink(left+39+6*i,y+59-h,4,h,i+1<handset.rca?C_CYAN:C_BORDER);
   }
  }
 }else call_text(x,y+46,w,16,0,label,C_CYAN);
 if(state==CALL_RING){
  call_item(b,0,2,ui_tr("Answer"),!call_row);
  call_item(b,1,2,ui_tr("Decline"),call_row);return;
 }
 char duration[16]="...";
 if(state==CALL_ACTIVE)call_time(duration);
 call_text(x+31,y+62,w-62,30,3,duration,C_WHITE);
 call_meters(b);
 menu_tile(x,y+94,w,24,0,hud_ink_alpha);
 call_text(x+5,y+94,w-10,24,1,ui_tr("OK: Actions"),C_MUTED);
}
static int call_key(int code,u32 now){
 if(!hw_bluetooth_enabled||!call_clock_pane())return 0;
 if(call_clock_compact()){
  if(code==K_DOWN){call_show=1;call_compact=0;call_hidden=0;call_guard=now;call_serial++;render_background_dirty=1;return 1;}
  return 0;
 }
 if(!call_show)return 0;
 int*selection=call_recents?&recent_index:&contact_index;
 if(handset.state==CALL_IDLE&&*selection>0&&(code==K_UP||code==(pref.top_swap?K_ESC:K_SR))){
  if(code==K_UP)(*selection)--;
  else *selection=0;
  call_serial++;return 1;
 }
 if(code==K_UP&&handset.state==CALL_IDLE&&!call_recents&&directory_enabled()){
  call_recents=recent_refresh=1;recent_index=0;call_guard=now;call_serial++;
  recent_service(now);return 1;
 }
 if(code==K_BACK){
  if(call_actions)call_actions=call_row=0;
  else gps_hud_toggle();
  call_serial++;return 1;
 }
 if(code!=K_DOWN&&code!=K_ROTCW&&code!=K_ROTCCW&&code!=K_ENTER)return 0;
 if(gps_hud_mode()!=GPS_HUD_FULL)return 1;
 int state=handset.state;
 if(code==K_DOWN&&state==CALL_ACTIVE&&!call_actions){
  call_compact=1;call_serial++;render_background_dirty=1;return 1;
 }
 if(code!=K_ENTER){
  int count=state==CALL_RING?2:call_actions?(state==CALL_MULTI?2:3):state==CALL_IDLE?call_list_count():0;
  int*row=state==CALL_IDLE?selection:&call_row;
  if(count){*row+=code==K_ROTCCW?-1:1;if(*row<0)*row=count-1;if(*row>=count)*row=0;call_serial++;}
  return 1;
 }
 if(now-call_guard<400||handset.busy||(call_pending&&now-call_pending<1800)||now-handset.stamp>2200)return 1;
 struct CallRequest r={now,handset.token,0,{0}};
 if(state==CALL_IDLE&&*selection<call_list_count()){
  r.action=CALL_START;copystr(r.number,sizeof(r.number),(call_recents?recent_calls:contacts)[*selection].number);
 }else if(state==CALL_RING)r.action=call_row?CALL_END:CALL_ANSWER;
 else if(state>=CALL_DIAL){
  if(!call_actions||!call_row){call_actions=!call_actions;call_row=0;call_serial++;return 1;}
  r.action=call_row==1?CALL_RELEASE:CALL_END;
 }
 if(r.action&&call_write(CALL_REQUEST ".new",CALL_REQUEST,&r,sizeof(r))){
  call_pending=now;
  if(r.action==CALL_RELEASE){call_actions=call_row=0;call_serial++;}
 }
 return 1;
}
