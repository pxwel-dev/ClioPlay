/* PBAP 1.1 client. PullPhoneBook over authenticated RFCOMM/OBEX.
 * Keep one bounded working set; never pass vCard text to the AT socket. */
enum {PB_DOWN,PB_SDP_OPEN,PB_SDP_READ,PB_RF_OPEN,PB_CONNECT,PB_GET};
struct PbTransfer {
 int phase,history,used,limit,has_id,offset,cards,page;
 char stamp[16],stamps[PB_RECENT][16];
 u32 started,progress,bytes;
 u8 id[4],packet[4096];
 char line[512],name[56],fallback[56],numbers[8][24];
 int len,overflow,newline,inside,numbers_used,kind;
 char time[12];
 struct PbDirectory data;
};
static struct PbTransfer pb;
static struct PbStatus pb_status;
static int pb_fd=-1;
/* PBAP 1.1 has no change token. Keep one approved peer's ordered window
 * in RAM. A short newest-first probe normally finds the previous head.
 * Include seconds and repeated calls, never deduplicate by number. */
enum {PB_PROBE=4};
static struct {
 int count;
 struct Contact row[PB_RECENT];
 char stamp[PB_RECENT][16];
} pb_log;
static int pb_same_call(int i,int j){
 const struct Contact*a=&pb.data.row[i],*b=&pb_log.row[j];
 return a->kind==b->kind&&streq(a->number,b->number)&&streq(a->name,b->name)&&
  streq(pb.stamps[i],pb_log.stamp[j]);
}
static int pb_history_more(void){
 int n=pb.data.count;
 if(pb.limit||pb.cards<pb.page||pb.offset>=PB_RECENT||n>=PB_RECENT)return 0;
 for(int i=0;i<n;i++){
  int matched=n-i;
  if(matched>pb_log.count||matched<2||!pb.stamps[i][0])continue;
  int j=0;
  while(j<matched&&pb_same_call(i+j,j))j++;
  if(j!=matched)continue;
  while(j<pb_log.count&&n<PB_RECENT){
   pb.data.row[n]=pb_log.row[j];copystr(pb.stamps[n],16,pb_log.stamp[j]);
   n++;j++;
  }
  pb.data.count=n;return 0;
 }
 return 1;
}
static int pb_history_unchanged(void){
 if(!pb_status.log_id||pb.data.count!=pb_log.count)return 0;
 for(int i=0;i<pb_log.count;i++)if(!pb_same_call(i,i))return 0;
 return 1;
}
static void pb_forget_history(void){
 memzero(&pb_log,sizeof(pb_log));pb_status.log_id=0;s_unlink(PB_LOG);
}
static int pb_key(const char*s,const char*key){
 while(*key){
  char c=*s++;if(c>='a'&&c<='z')c-=32;
  if(c!=*key++)return 0;
 }
 return 1;
}
static void pb_field(void){
 char*s=pb.line;s[pb.len]=0;
 if(pb.overflow)return;
 if(pb_key(s,"BEGIN:VCARD")){
  pb.inside=1;pb.numbers_used=0;pb.kind=0;pb.stamp[0]=pb.time[0]=0;pb.name[0]=pb.fallback[0]=0;return;
 }
 if(!pb.inside)return;
 if(pb_key(s,"END:VCARD")){
  pb.inside=0;pb.cards++;
  for(int i=0;i<pb.numbers_used;i++){
   if(pb.data.count>=(pb.history?PB_RECENT:PB_MAX)){pb.limit=1;break;}
   if(pb.history)copystr(pb.stamps[pb.data.count],16,pb.stamp);
   struct Contact*r=&pb.data.row[pb.data.count++];
   r->kind=pb.kind;copystr(r->time,12,pb.time);
   copystr(r->number,sizeof(r->number),pb.numbers[i]);
   copystr(r->name,sizeof(r->name),pb.name[0]?pb.name:pb.fallback[0]?pb.fallback:r->number);
  }
  return;
 }
 char*v=s;
 while(*v&&*v!=':'){if(*v=='.')s=v+1;v++;}
 if(!*v)return;
 *v++=0;
 if(pb.history&&pb_key(s,"X-IRMC-CALL-DATETIME")){
  for(const char*a=s;*a;a++){
   if(*a!=';'&&*a!='=')continue;
   if(pb_key(a+1,"MISSED"))pb.kind=PB_MISSED;
   if(pb_key(a+1,"RECEIVED"))pb.kind=PB_RECEIVED;
   if(pb_key(a+1,"DIALED"))pb.kind=PB_DIALED;
  }
  if(slen(v)>=13&&v[8]=='T'){
   for(int j=0;j<13;j++)if(j!=8&&(v[j]<'0'||v[j]>'9'))return;
   copystr(pb.stamp,16,v);
   char text[]={v[4],v[5],'-',v[6],v[7],' ',v[9],v[10],':',v[11],v[12],0};
   copystr(pb.time,12,text);
  }
 }else if(pb_key(s,"TEL")&&(s[3]==';'||!s[3])){
  if(pb.numbers_used==8)return;
  char number[24];int n=0;
  if(pb_key(v,"TEL:"))v+=4;
  for(;*v;v++){
   if(*v==' '||*v=='-'||*v=='('||*v==')'||*v=='.')continue;
   if(n>=16)return;
   number[n++]=*v;
  }
  number[n]=0;
  if(!call_number(number)||n<5+(number[0]=='+'))return;
  for(int i=0;i<pb.numbers_used;i++)if(streq(number,pb.numbers[i]))return;
  copystr(pb.numbers[pb.numbers_used++],24,number);
 }else if((pb_key(s,"FN")&&(!s[2]||s[2]==';'))||(pb_key(s,"N")&&(!s[1]||s[1]==';'))){
  char*out=v;int n=0;
  for(;*v;v++){
   char c=*v;
   if(c=='\\'&&v[1]){c=*++v;if(c=='n'||c=='N')c=' ';}
   else if(c==';'||c=='|')c=' ';
   if((u8)c<32||c=='|')c=' ';
   if(c==' '&&(!n||out[n-1]==' '))continue;
   out[n++]=c;
  }
  if(n&&out[n-1]==' ')n--;
  meta_text(pb_key(s,"FN")?pb.name:pb.fallback,56,(const u8*)out,n);
 }
}
static void pb_flush(void){
 if(pb.len)pb_field();
 pb.newline=pb.overflow=pb.len=0;
}
static void pb_body(const u8*s,int len){
 for(int i=0;i<len;i++){
  u8 c=s[i];if(c=='\r'||c=='\n'){pb.newline=1;continue;}
  if(pb.newline){
   pb.newline=0;
   if(c==' '||c=='\t')continue;
   pb_flush();
  }
  if(!c||pb.len>=511)pb.overflow=1;
  else pb.line[pb.len++]=c;
 }
}
static int pb_send(const u8*b,int len){
 unsigned long a[]={pb_fd,(unsigned long)b,len,0x4000};
 int sent=s_socketcall(9,a);if(sent!=len)profile_trace("PBAP send failed",sent);return sent==len;
}
static int pb_get(int first){
 u8 q[128]={0x83,0,0};int n=3;
 if(pb.has_id){q[n++]=0xcb;memcopy(q+n,pb.id,4);n+=4;}
 if(first){profile_trace("PBAP GET offset",pb.offset);
  const char*path=pb.history?"telecom/cch.vcf":"telecom/pb.vcf";
  const char type[]="x-bt/phonebook";
  q[n++]=1;q[n++]=0;q[n++]=5+2*slen(path);
  while(*path){q[n++]=0;q[n++]=*path++;}
  q[n++]=0;q[n++]=0;
  q[n++]=0x42;q[n++]=0;q[n++]=3+sizeof(type);
  memcopy(q+n,type,sizeof(type));n+=sizeof(type);
  /* MaxListCount, ListStartOffset, Filter (VERSION/FN/N/TEL), vCard 3.0. */
  pb.page=pb.history?(pb_status.log_id?PB_PROBE:PB_RECENT):PB_PAGE;
  if(pb.history&&pb.page>PB_RECENT-pb.offset)pb.page=PB_RECENT-pb.offset;
  u8 params[]={0x4c,0,24,4,2,0,pb.page,5,2,pb.offset>>8,pb.offset,
               6,8,0,0,0,0,0,0,0,0x87,7,1,1};
  if(pb.history)params[17]=0x10; /* X-IRMC-CALL-DATETIME */
  memcopy(q+n,params,sizeof(params));n+=sizeof(params);pb.cards=0;
 }
 q[2]=n;pb.phase=PB_GET;return pb_send(q,n);
}
static int pb_response(u32 now){
 u8*b=pb.packet;int n=pb.used,connect=pb.phase==PB_CONNECT;
 if(connect||b[0]!=0x90)profile_trace(connect?"PBAP OBEX connect response":"PBAP GET response",b[0]);
 if(b[0]==0xc1||b[0]==0xc3)return PB_DENIED;
 if(b[0]!=0xa0&&(connect||b[0]!=0x90))return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
 int i=connect?7:3;if(i>n)return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
 while(i<n){
  int tag=b[i],kind=tag>>6;
  if(kind<2&&n-i<3)return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
  int len=kind==3?5:kind==2?2:be16(b+i+1);
  if(len>n-i||(kind<2&&len<3))return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
  if(tag==0xcb){memcopy(pb.id,b+i+1,4);pb.has_id=1;}
  if(!connect&&(tag==0x48||tag==0x49))pb_body(b+i+3,len-3);
  i+=len;
 }
 if(connect||b[0]==0x90)return pb_get(connect)?PB_BUSY:PB_ERROR;
 pb_flush();
 if(pb.inside)return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
 pb.offset+=pb.cards;
 if(!pb.history&&pb.cards>=PB_PAGE&&!pb.limit){
  if(pb.offset>=2048||pb.data.count==PB_MAX)pb.limit=1;
  else return pb_get(1)?PB_BUSY:PB_ERROR;
 }
 if(pb.history){
  if(pb_history_more())return pb_get(1)?PB_BUSY:PB_ERROR;
  if(pb_history_unchanged())return PB_READY;
 }
 pb.data.id=now?now:1;
 if(pb.history&&pb.data.id==pb_status.log_id)pb.data.id=pb.data.id==1?2:1;
 int size=sizeof(pb.data)-sizeof(struct Contact)*(PB_MAX-pb.data.count);
 if(!call_write(pb.history?PB_LOG ".new":PB_BOOK ".new",pb.history?PB_LOG:PB_BOOK,&pb.data,size))return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
 if(pb.history){
  pb_log.count=pb.data.count;
  memcopy(pb_log.row,pb.data.row,pb.data.count*sizeof(struct Contact));
  memcopy(pb_log.stamp,pb.stamps,sizeof(pb_log.stamp));
  pb_status.log_id=pb.data.id;
 }else pb_status.book_id=pb.data.id;
 return pb.limit?PB_LIMIT:PB_READY;
}
static int pb_step(u32 now){
 static const u8 query[]={6,0,1,0,13,53,3,25,0x11,0x2f,255,255,53,3,9,0,4,0};
 static const u8 connect[]={0x80,0,26,0x10,0,0x10,0,0x46,0,19,
  0x79,0x61,0x35,0xf0,0xf0,0xc5,0x11,0xd8,0x09,0x66,0x08,0x00,0x20,0x0c,0x9a,0x66};
 if(now-pb.started>180000||now-pb.progress>45000||pb.bytes>4194304)return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
 int opening=pb.phase==PB_SDP_OPEN||pb.phase==PB_RF_OPEN;
 struct pollfd0 p={pb_fd,opening?POLLOUT:POLLIN,0};
 int rc=s_poll(&p,1,0);
 if(rc<0){profile_trace("PBAP poll failed",rc);return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);}
 if(p.revents&(POLLERR|POLLHUP|POLLNVAL)){
  profile_trace("PBAP poll flags",p.revents);
  if(!(p.revents&p.events))profile_trace("PBAP socket error",bt_so_error(pb_fd));
 }
 if(p.revents&POLLNVAL)return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
 if(!(p.revents&p.events))return p.revents&(POLLERR|POLLHUP)?PB_ERROR:PB_BUSY;
 if(opening){
  if(profile_trace("PBAP socket status",bt_so_error(pb_fd)))return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
  if(pb.phase==PB_SDP_OPEN){pb.phase=PB_SDP_READ;return pb_send(query,sizeof(query))?PB_BUSY:PB_ERROR;}
  pb.phase=PB_CONNECT;return pb_send(connect,sizeof(connect))?PB_BUSY:PB_ERROR;
 }
 if(pb.phase==PB_SDP_READ){
  int n=s_read(pb_fd,pb.packet,sizeof(pb.packet));int ch=hf_channel(pb.packet,n);
  profile_trace("PBAP SDP bytes",n);profile_trace("PBAP channel",ch);
  if(n>=8&&!ch){profile_trace("PBAP SDP code",pb.packet[0]);profile_trace("PBAP SDP length/error",be16(pb.packet+5));}
  if(!ch||!profile_connect(&pb_fd,ch,live_peer))return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
  pb.phase=PB_RF_OPEN;return PB_BUSY;
 }
 /* RFCOMM is a stream. Read exactly one frame, with a bounded service
  * budget so a large phonebook cannot starve the music decoder. */
 for(int k=0;k<6;k++){
  int len=pb.used<3?3:be16(pb.packet+1);
  if(len<3||len>4096)return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);
  if(pb.used==len){
   int result=pb_response(now);pb.used=0;
   if(result!=PB_BUSY)return result;
   continue;
  }
  int n=s_read(pb_fd,pb.packet+pb.used,len-pb.used);
  if(n==-11)return PB_BUSY;
  if(n<=0){profile_trace("PBAP stream read",n);return (profile_trace("PBAP failure line",__LINE__),PB_ERROR);}
  pb.progress=now;pb.bytes+=n;pb.used+=n;
  if(pb.used>=3&&pb.used==be16(pb.packet+1)){
   int result=pb_response(now);pb.used=0;
   if(result!=PB_BUSY)return result;
  }
 }
 return PB_BUSY;
}
static void pb_close(void){
 if(pb_fd>=0)s_close(pb_fd);
 pb_fd=-1;memzero(&pb,sizeof(pb));
}
static void pb_clear(void){
 pb_close();memzero(&pb_status,sizeof(pb_status));
 s_unlink(PB_BOOK);pb_forget_history();s_unlink(PB_STATUS);
}
static void pb_service(u32 now){
 static int initialized,last_gate=-1,last_phase=-1,last_write=-1;static u32 heartbeat;
 struct PbControl ctl;
 int gate=!live_peer_valid?1:!meta_connected?2:updating?3:manual_block?4:!call_read(PB_CONTROL,&ctl,sizeof(ctl))?5:0;
 if(gate!=last_gate||now-heartbeat>=10000){
  if(debug_enabled()){profile_trace("PBAP gate (0=ready)",gate);profile_trace("PBAP state",pb_status.state);profile_trace("HFP state",hf.status.state);}
  last_gate=gate;heartbeat=now;
 }
 if(gate){
  if(!initialized||pb_status.peer[0])pb_clear();
  initialized=1;return;
 }
 char peer[18];addr_text(live_peer,peer);ctl.peer[17]=0;
 if(!streq(peer,pb_status.peer)){
  pb_clear();
  if(!bond_find(live_peer,0,0)){if(last_phase!=-2)profile_trace("PBAP bond missing",0);last_phase=-2;return;}
  copystr(pb_status.peer,18,peer);
 }
 int allowed=streq(ctl.peer,peer)&&ctl.request;
 int old=pb_status.state;
 if(!allowed&&last_phase!=-3){profile_trace("PBAP unapproved or no request",0);last_phase=-3;}
 if(!allowed&&pb_status.request){pb_clear();copystr(pb_status.peer,18,peer);}
 if(allowed&&(ctl.request!=pb_status.request||ctl.recent!=pb_status.recent)){
  pb_close();pb.history=ctl.recent!=0&&pb_status.request==ctl.request;
  pb_status.request=ctl.request;pb_status.recent=ctl.recent;
  profile_trace(pb.history?"PBAP recent request":"PBAP contacts request",1);
  last_phase=-1;pb.started=pb.progress=now;pb.phase=PB_SDP_OPEN;
  pb_status.state=profile_connect(&pb_fd,0,live_peer)?PB_BUSY:PB_ERROR;
 }
 if(pb_status.state==PB_BUSY)pb_status.state=pb_step(now);
 if(pb_status.state==PB_DENIED&&(pb_status.log_id||pb_status.book_id)){
  pb_forget_history();pb_status.book_id=0;s_unlink(PB_BOOK);
 }
 if(allowed&&pb.phase&&pb.phase!=last_phase){last_phase=pb.phase;profile_trace("PBAP phase",pb.phase);}
 if(pb.phase&&pb_status.state!=PB_BUSY){
  profile_trace("PBAP elapsed ms",now-pb.started);profile_trace("PBAP received bytes",pb.bytes);
  profile_trace("PBAP rows",pb.data.count);profile_trace("PBAP result",pb_status.state);
  if(pb_fd<0)pb_close();
 }
 if(pb_status.state!=PB_BUSY&&pb_fd>=0){
  if(pb.phase==PB_GET){
   u8 end[8]={0x81,0,pb.has_id?8:3,0xcb};
   if(pb.has_id)memcopy(end+4,pb.id,4);
   pb_send(end,end[2]);
  }
  pb_close();
 }
 if(!pb_status.stamp||old!=pb_status.state||now-pb_status.stamp>=750){
  pb_status.stamp=now;int ok=call_write(PB_STATUS ".new",PB_STATUS,&pb_status,sizeof(pb_status));
  if(ok!=last_write){profile_trace("PBAP status written",ok);last_write=ok;}
 }
}
