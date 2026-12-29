/* Keep navigation and phone favourites distinct. A detail sheet captures
 * the displayed number so an asynchronous refresh cannot retarget OK. */
enum {PHONE_CALLS,PHONE_VOICE,PHONE_GAIN,PHONE_ECHO,PHONE_NOISE,PHONE_MESSAGES,PHONE_SYNC,PHONE_REFRESH,PHONE_RECENTS,PHONE_CONTACTS,PHONE_FAVOURITES,PHONE_OPTIONS};
static int recent_menu_visible(void){return sheet_page==P_CALL_LOG;}
static const char*phone_menu_title(int p){
 return p==P_DIRECTORY?"Contacts":p==P_CALL_LOG?"Recent calls":p==P_SPEED_DIAL?"Favourites":"Phone";
}
static int phone_menu_count(int p){
 if(!hw_bluetooth_enabled)return 0;
 if(p==P_TELEPHONE)return PHONE_OPTIONS;
 if(p==P_SPEED_DIAL)return contact_count;
 if(p==P_PHONE_ENTRY)return phone_choice_valid?2:0;
 if(!directory_enabled())return 0;
 return p==P_CALL_LOG?recent_count:directory.count;
}
static const struct Contact*phone_entry(int p,int i){
 return p==P_DIRECTORY?directory.row+i:p==P_CALL_LOG?recent_calls+i:contacts+i;
}
static const char*directory_label(void){
 if(!btui.connected||!btui.device_addr[0])return ui_tr("Disconnected");
 if(!directory_enabled())return ui_tr("Off");
 switch(directory_status.state){
 case PB_BUSY:return ui_tr("Syncing");
 case PB_DENIED:return ui_tr("Allow contacts on phone");
 case PB_ERROR:return ui_tr("Sync failed");
 case PB_LIMIT:return ui_tr("Limit reached");
 default:return ui_tr("On");
 }
}
static void phone_toggle_sync(u32 now){
 if(!directory_enabled()&&(!btui.connected||slen(btui.device_addr)!=17)&&!book_peer[0]){
  notice_fail(ui_tr("Disconnected"));return;
 }
 directory_clear();
 if(directory_enabled()||!btui.connected||slen(btui.device_addr)!=17)book_peer[0]=0;
 else copystr(book_peer,sizeof(book_peer),btui.device_addr);
 if(!directory_request(0,now)){book_peer[0]=0;directory_request(0,now);notice_fail(ui_tr("Sync failed"));}
 prefs_mark_dirty();
}
static int phone_edit(int move,int position){
 struct Contact previous[20];for(int i=0;i<contact_count;i++)previous[i]=contacts[i];
 int old=contact_count;
 if(move){
  int target=position+move;
  if(position<0||position>=old||target<0||target>=old)return 0;
  contacts[position]=previous[target];contacts[target]=previous[position];
 }else{
  int found=phone_favourite(phone_choice.number);
  if(found>=0){
   for(int i=found;i<old-1;i++)contacts[i]=contacts[i+1];
   contact_count--;
  }else{
   if(old>=20){notice_fail(ui_tr("Limit reached"));return 0;}
   contacts[contact_count]=phone_choice;contacts[contact_count].kind=0;
   memzero(contacts[contact_count++].time,12);
  }
 }
 if(phone_save())return 1;
 contact_count=old;for(int i=0;i<old;i++)contacts[i]=previous[i];
 notice_fail(ui_tr("Save failed"));return 0;
}
/* Rendering and input must agree on which rows are values. */
static int phone_adjustable(int page,int row){
 return page==P_TELEPHONE&&row>=PHONE_CALLS&&row<=PHONE_SYNC;
}
static void phone_toggle_calls(void){
 if(!hw_bluetooth_enabled)return;
 pref.calls=!pref.calls;call_configure();prefs_mark_dirty();
}
static void phone_menu_key(int code,int delta,u32 now){
 int p=sheet_page,i=sheet_focus,count=phone_menu_count(p);
 if(!hw_bluetooth_enabled)return;
 if(p==P_TELEPHONE&&i>=PHONE_GAIN&&i<=PHONE_NOISE&&(code==K_ENTER||code==K_LEFT||code==K_RIGHT)){
  int k=i-PHONE_GAIN,old=voice_settings[k];
  voice_settings[k]=k?!old:(old+(code==K_LEFT?5:1))%6;
  if(!voice_settings_write()){voice_settings[k]=old;notice_fail(ui_tr("Save failed"));return;}
  prefs_mark_dirty();call_serial++;return;
 }
 if((code==K_LEFT||code==K_RIGHT)&&!phone_adjustable(p,i)){
  if(p==P_SPEED_DIAL&&phone_edit(delta,i))selected_focus(i+delta,now);
  if((p==P_DIRECTORY||p==P_CALL_LOG)&&count){
   int next=i+delta*5;
   selected_focus(next<0?0:next>=count?count-1:next,now);
  }
  return;
 }
 if((code!=K_ENTER&&code!=K_LEFT&&code!=K_RIGHT)||i<0||i>=count)return;
 if(p==P_TELEPHONE){
  if(i==PHONE_CALLS){phone_toggle_calls();return;}
  if(i==PHONE_MESSAGES||i==PHONE_VOICE){
   char*peer=i==PHONE_MESSAGES?msg_peer:voice_owner;
   if(peer[0]&&(!btui.connected||streq(peer,btui.device_addr)))peer[0]=0;
   else{
    if(!btui.connected||slen(btui.device_addr)!=17){notice_fail(ui_tr("Disconnected"));return;}
    if(i==PHONE_VOICE&&!pref.calls){notice_fail(ui_tr("Calls"));return;}
    copystr(peer,18,btui.device_addr);
   }
   if(!phone_permissions()){peer[0]=0;phone_permissions();notice_fail(ui_tr("Save failed"));}
   if(i==PHONE_MESSAGES)hud_clear_messages();
   messages_ready=0;call_serial++;prefs_mark_dirty();return;
  }
  if(i==PHONE_SYNC){phone_toggle_sync(now);return;}
  if(i==PHONE_FAVOURITES){menu_push(P_SPEED_DIAL,0,now);return;}
  if(!directory_enabled()){notice_fail(ui_tr("Auto-sync contacts"));return;}
  if(i==PHONE_REFRESH||(i==PHONE_RECENTS&&recent_due(now)&&directory_status.state!=PB_BUSY)){
   if(directory_status.state==PB_BUSY){notice_fail(ui_tr("Syncing"));return;}
   if(!directory_request(i==PHONE_RECENTS,now)){notice_fail(ui_tr("Sync failed"));return;}
   if(i==PHONE_REFRESH)return;
   recent_refresh=0;
  }
  menu_push(i==PHONE_RECENTS?P_CALL_LOG:P_DIRECTORY,0,now);return;
 }
 if(p!=P_PHONE_ENTRY){
  phone_choice=*phone_entry(p,i);phone_choice_local=p==P_SPEED_DIAL;phone_choice_valid=1;
  menu_push(P_PHONE_ENTRY,0,now);return;
 }
 if(!phone_choice_valid||(!phone_choice_local&&!directory_enabled()))return;
 if(!i){
  if(phone_edit(0,0)){menu_back(now);if(sheet_focus>=menu_count(sheet_page))sheet_focus=contact_count?contact_count-1:0;}
  return;
 }
 if(!pref.calls||handset.state!=CALL_IDLE||handset.busy||now-handset.stamp>2200){
  notice_fail(ui_tr("Calls unavailable"));return;
 }
 struct CallRequest r={now,handset.token,CALL_START,{0}};
 copystr(r.number,sizeof(r.number),phone_choice.number);
 if(!call_write(CALL_REQUEST ".new",CALL_REQUEST,&r,sizeof(r))){notice_fail(ui_tr("Call failed"));return;}
 call_pending=call_guard=now;call_show=1;call_auto=call_actions=call_row=call_compact=0;
 menu_close(now);
}
