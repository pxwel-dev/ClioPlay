static void phone_row_text(int page,int i,char num[96],const char**name,const char**val){
  const char*label,*value="";
  if(page==P_TELEPHONE){
   const char*labels[]={"Calls","Car call audio","Mic gain","Echo cancellation","Noise suppression","Message alerts","Auto-sync contacts","Refresh contacts","Recent calls","Contacts","Favourites"};
   label=ui_tr(labels[i]);
   if(i==PHONE_CALLS)value=ui_tr(pref.calls?"On":"Off");
   else if(i==PHONE_VOICE)value=ui_tr(pref.calls&&voice_owner[0]&&streq(voice_owner,btui.device_addr)?"RCA / AUX mic":"Phone only");
   else if(i==PHONE_GAIN){
    const char*gain[]={"Auto","0 dB","+6 dB","+12 dB","+18 dB","+24 dB"};
    value=ui_tr(gain[voice_settings[0]]);
   }else if(i==PHONE_ECHO||i==PHONE_NOISE)value=ui_tr(voice_settings[i-PHONE_GAIN]?"On":"Off");
   else if(i==PHONE_MESSAGES)value=ui_tr(!msg_peer[0]||!streq(msg_peer,btui.device_addr)?"Off":messages_ready?"On":"Connecting");
   else if(i==PHONE_SYNC)value=directory_label();
   else if(i==PHONE_REFRESH&&directory_status.state==PB_BUSY)value="...";
   else if(i==PHONE_CONTACTS||i==PHONE_FAVOURITES){append_int(num,96,i==PHONE_CONTACTS?directory.count:contact_count);value=num;}
  }else if(page==P_PHONE_ENTRY){
   label=i?ui_tr("Call"):ui_tr(phone_favourite(phone_choice.number)>=0?"Remove favourite":"Add to favourites");
   if(i&&(!pref.calls||handset.state!=CALL_IDLE))value=ui_tr("Calls unavailable");
  }else{
   const struct Contact*r=phone_entry(page,i);
   label=r->name;value=streq(r->name,r->number)?"":r->number;
   if(page==P_CALL_LOG&&(r->kind||r->time[0])){
    if(r->kind)copystr(num,96,ui_tr(r->kind==PB_MISSED?"Missed":r->kind==PB_RECEIVED?"Received":"Dialled"));
    if(r->kind&&r->time[0])appendstr(num,96," ");
    appendstr(num,96,slen(r->time)==11?r->time+6:r->time);value=num;
   }
  }
 *name=label;*val=value;
}
static void phone_menu_draw(int page,struct HudBox b,int selected,int opacity){
 if(!hw_bluetooth_enabled)return;
 int count=phone_menu_count(page),top=phone_top(page,count,b.h),pitch=phone_pitch(page);
 hud_ink_alpha=opacity;
 title_draw(b,phone_menu_title(page));
 if(!count){
  const char*empty=page==P_SPEED_DIAL?ui_tr("No favourites"):
   directory_status.state==PB_READY?ui_tr("No data"):directory_label();
  box_text(b.x+12,b.y+top,b.w-24,b.h-top-8,1,empty,C_MUTED);return;
 }
 if(page==P_PHONE_ENTRY){
  if(top==70)box_text(b.x+14,b.y+30,b.w-28,19,1,phone_choice.name,C_WHITE);
  else box_text(b.x+14,b.y+28,b.w-28,14,0,phone_choice.number,C_CYAN);
  if(top==70)box_text(b.x+14,b.y+49,b.w-28,16,0,phone_choice.number,C_CYAN);
 }else if(page==P_SPEED_DIAL&&top==48){
  box_text(b.x+12,b.y+28,b.w-24,17,0,ui_tr("Left / Right to reorder"),C_MUTED);
 }
 struct MenuRows rows=menu_rows(b.y+top,b.h-top-7,pitch,count,selected);
 for(int i=rows.first;i<rows.end;i++){
  int y=rows.top+i*pitch-rows.offset;
  int alpha=menu_row_opacity(rows,y,pitch,opacity);if(!alpha)continue;
  char num[96]={0};const char*label,*value;
  phone_row_text(page,i,num,&label,&value);
  /* A number or call time needs more space than a settings value.
   * Retain the shared baseline and centre the two labels as one unit. */
  int light=focus_light(menu_list_pose(selected),i),adjust=phone_adjustable(page,i);
  int face=width(value,1)>(b.w-36)/2-(adjust?28:0)?0:1;
  struct RowPair pair=pair_layout_inset(b,face,label,value,adjust,18);
  row_selection(b,y,i,selected,alpha,pitch-2,pitch);hud_ink_alpha=alpha;
  pair_draw(&pair,y,pitch-2,face,hud_mix16(C_WHITE,C_ACTIVE_TEXT,light),hud_mix16(C_MUTED,C_ACTIVE_TEXT,light),1,1);
 }
 menu_rows_end(rows,b.x+b.w-6,pitch,count,opacity);
}
