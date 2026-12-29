/* The paired address is a permission, never an SD-card contact cache. */
static struct PbControl directory_ctl;
static struct PbStatus directory_status;
static struct PbDirectory directory;
static struct Contact recent_calls[PB_RECENT],phone_choice;
static int recent_count,phone_choice_valid,phone_choice_local;
static u32 recent_id,recent_checked;
static int dash_recents_visible(void);
static int call_recents,recent_index,recent_refresh;
static void directory_clear(void){
 memzero(&directory,sizeof(directory));memzero(recent_calls,sizeof(recent_calls));
 memzero(&directory_status,sizeof(directory_status));recent_checked=recent_id=recent_count=recent_index=call_recents=recent_refresh=0;
 if(!phone_choice_local){memzero(&phone_choice,sizeof(phone_choice));phone_choice_valid=0;}
 call_serial++;
}
static int directory_enabled(void){
 return hw_bluetooth_enabled&&btui.connected&&book_peer[0]&&streq(book_peer,btui.device_addr);
}
static int directory_request(int history,u32 now){
 if(!hw_bluetooth_enabled||!book_peer[0]){
  s_unlink(PB_CONTROL);memzero(&directory_ctl,sizeof(directory_ctl));directory_clear();
  s_unlink(PB_BOOK);s_unlink(PB_LOG);s_unlink(PB_STATUS);return 1;
 }
 struct PbControl next=directory_ctl;
 copystr(next.peer,18,book_peer);
 if(history)next.recent=now&&now!=next.recent?now:next.recent+1;
 else {next.request=now&&now!=next.request?now:next.request+1;next.recent=0;}
 if(!call_write(PB_CONTROL ".new",PB_CONTROL,&next,sizeof(next)))return 0;
 if(history)recent_checked=now;
 directory_ctl=next;directory_status.state=PB_BUSY;call_serial++;return 1;
}
static int directory_receive(const char*path,u32 id,struct Contact*rows,int max){
 struct {u32 id;int count;} h;
 int fd=s_open(path,O_RDONLY_,0);if(fd<0)return -1;
 int ok=s_read(fd,&h,sizeof(h))==sizeof(h)&&h.id==id&&h.count>=0&&h.count<=max;
 if(ok){
  int size=h.count*sizeof(struct Contact);
  ok=s_read(fd,rows,size)==size;
 }
 s_close(fd);
 if(!ok)return -1;
 for(int i=0;i<h.count;i++){
  rows[i].name[55]=rows[i].number[23]=rows[i].time[11]=0;
  if(!call_number(rows[i].number)||!rows[i].name[0])return -1;
 }
 return h.count;
}
static void directory_poll(u32 now){
 if(!directory_enabled()){
  if(directory_status.peer[0]||directory.id||recent_id)directory_clear();
  return;
 }
 struct PbStatus s;
 if(!call_read(PB_STATUS,&s,sizeof(s))||now-s.stamp>3000||s.peer[17]||!streq(s.peer,book_peer)){
  if(directory_status.peer[0]||directory.id||recent_id)directory_clear();
  if(now-directory_ctl.request>5000&&directory_status.state!=PB_ERROR){directory_status.state=PB_ERROR;call_serial++;}
  return;
 }
 if(s.request!=directory_ctl.request||s.recent!=directory_ctl.recent)return;
 if(s.book_id!=directory.id){
  int n=s.book_id?directory_receive(PB_BOOK,s.book_id,directory.row,PB_MAX):0;
  directory.count=n<0?0:n;directory.id=n<0?0:s.book_id;
  if(n<0)s.state=PB_ERROR;
  call_serial++;
 }
 if(s.log_id!=recent_id){
  int n=s.log_id?directory_receive(PB_LOG,s.log_id,recent_calls,PB_RECENT):0;
  if(((call_recents&&call_show)||dash_recents_visible())&&handset.state==CALL_IDLE)call_guard=now;
  recent_index=0;recent_count=n<0?0:n;recent_id=n<0?0:s.log_id;
  if(n<0)s.state=PB_ERROR;
  call_serial++;
 }
 if(directory_status.state!=s.state)call_serial++;
 directory_status=s;
}
/* Share the approved PBAP log with Settings. Never interrupt a contact pull. */
static int recent_due(u32 now){
 /* HFP reports call endings. Phones without HFP get a bounded probe
  * on re-entry, never a polling loop while the widget is visible. */
 return !recent_id||recent_refresh||((!pref.calls||handset.state<CALL_IDLE)&&now-recent_checked>=30000u);
}
static int recent_menu_visible(void);
static void recent_service(u32 now){
 static int was_visible;
 int visible=(dash_recents_visible()||recent_menu_visible())&&directory_enabled();
 if(visible&&!was_visible&&recent_due(now)&&!(directory_status.state==PB_BUSY&&directory_ctl.recent))recent_refresh=1;
 was_visible=visible;
 if(!visible&&(!call_recents||!call_show||handset.state!=CALL_IDLE||!directory_enabled()))return;
 if(!recent_refresh||directory_status.state==PB_BUSY||handset.state>=CALL_RING)return;
 recent_refresh=0;call_serial++;
 if(!directory_request(1,now))directory_status.state=PB_ERROR;
}
static int phone_favourite(const char*number){
 for(int i=0;i<contact_count;i++)if(streq(number,contacts[i].number))return i;
 return -1;
}
static const char*phone_lookup(const char*number){
 int fav=phone_favourite(number);
 if(fav>=0)return contacts[fav].name;
 if(directory_enabled())for(int i=0;i<directory.count;i++)
  if(streq(number,directory.row[i].number))return directory.row[i].name;
 return number[0]?number:ui_tr("Phone");
}
static int phone_save(void){
 char out[2048];out[0]=0;
 if(!hw_bluetooth_enabled||book_readonly)return 0;
 for(int i=0;i<contact_count;i++){
  appendstr(out,sizeof(out),contacts[i].number);appendstr(out,sizeof(out),"|");
  appendstr(out,sizeof(out),contacts[i].name);appendstr(out,sizeof(out),"\n");
 }
 if(!call_write(CALL_BOOK_TMP,CALL_BOOK,out,slen(out)))return 0;
 s_sync();contact_index=0;call_serial++;return 1;
}
