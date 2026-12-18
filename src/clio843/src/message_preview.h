/* Fetch only the message identified by a live NewMessage event. One OBEX
 * request at a time, with a short queue for bursts. No folder enumeration. */
struct MsgPreview {char handle[17],sender[56],number[24],text[96];};
static struct {
 struct MsgPreview queue[4];
 int count,id_len,used;
 u8 id[5];
 u32 started,last;
 char body[4097];
} preview;

static void msg_clean(char*out,int cap,const char*s,int xml){
 char buf[192];int n=0;
 while(*s&&n<sizeof(buf)-1){
  char ch=*s++;
  if(xml&&ch=='&'){
   if(starts0(s,"amp;")){ch='&';s+=4;}
   else if(starts0(s,"lt;")){ch='<';s+=3;}
   else if(starts0(s,"gt;")){ch='>';s+=3;}
   else if(starts0(s,"quot;")){ch='"';s+=5;}
   else if(starts0(s,"apos;")){ch=39;s+=5;}
  }
  if((u8)ch<=32){if(!n||buf[n-1]==' ')continue;ch=' ';}
  buf[n++]=ch;
 }
 if(n&&buf[n-1]==' ')n--;
 meta_text(out,cap,(const u8*)buf,n);
}
static int msg_space(char c){return c==' '||c=='\t'||c=='\n'||c=='\r';}
static void msg_event(char*xml){
 if(preview.count>=4)return;
 while(*xml&&!starts0(xml,"<event"))xml++;
 if(!*xml||!msg_space(xml[6]))return;
 char*p=xml+6;
 struct MsgPreview item={0};int fresh=0;
 while(*p){
  while(msg_space(*p))p++;
  if(*p=='>'||*p=='/')break;
  char*key=p;
  while(*p&&*p!='='&&!msg_space(*p))p++;
  char*end=p;
  while(msg_space(*p))p++;
  if(*p!='=')return;
  *end=0;p++;
  while(msg_space(*p))p++;
  char quote=*p;if(quote!=39&&quote!='"')return;
  char*value=++p;
  while(*p&&*p!=quote)p++;
  if(!*p)return;
  *p++=0;
  if(streq(key,"type"))fresh=streq(value,"NewMessage");
  else if(streq(key,"handle")&&slen(value)<=16){
   int ok=1;
   for(char*q=value;*q;q++)if(!((*q>='0'&&*q<='9')||(*q>='a'&&*q<='f')||(*q>='A'&&*q<='F')))ok=0;
   if(ok)copystr(item.handle,sizeof(item.handle),value);
  }else if(streq(key,"sender_name"))msg_clean(item.sender,sizeof(item.sender),value,1);
  else if(streq(key,"subject"))msg_clean(item.text,sizeof(item.text),value,1);
 }
 if(fresh&&(*p=='>'||(*p=='/'&&p[1]=='>')))preview.queue[preview.count++]=item;
}
/* The originator vCard precedes BENV. Ignore recipient cards, MIME headers
 * and encoded data. Accept a bounded prefix of a UTF-8 text message. */
static void msg_bmessage(struct MsgPreview*m){
 char*p=preview.body;int envelope=0,card=0,body=0;
 while(*p){
  char*line=p;
  while(*p&&*p!='\r'&&*p!='\n')p++;
  while(*p=='\r'||*p=='\n')*p++=0;
  if(pb_key(line,"BEGIN:BENV"))envelope=1;
  if(pb_key(line,"BEGIN:BBODY"))body=1;
  if(!envelope){
   if(pb_key(line,"BEGIN:VCARD"))card=1;
   if(pb_key(line,"END:VCARD"))card=0;
   if(!card)continue;
   char*v=line;while(*v&&*v!=':')v++;
   if(!*v)continue;
   *v++=0;
   if(pb_key(line,"TEL")&&(!line[3]||line[3]==';')){
    char num[24];int n=0;
    while(*v&&n<23){if(*v!=' '&&*v!='-'&&*v!='('&&*v!=')')num[n++]=*v;v++;}
    num[n]=0;if(!*v&&call_number(num))copystr(m->number,sizeof(m->number),num);
   }else if((pb_key(line,"FN")&&(!line[2]||line[2]==';'))||
            (!m->sender[0]&&pb_key(line,"N")&&(!line[1]||line[1]==';'))){
    for(char*q=v;*q;q++)if(*q==';')*q=' ';
    if(*v)msg_clean(m->sender,sizeof(m->sender),v,0);
   }
  }
  if(body&&pb_key(line,"BEGIN:MSG")){
   if(pb_key(p,"MIME-VERSION:")||pb_key(p,"CONTENT-TYPE:")||pb_key(p,"FROM:"))return;
   for(char*q=p;*q;q++)if((q==p||q[-1]=='\n'||q[-1]=='\r')&&pb_key(q,"END:MSG")){*q=0;break;}
   if(*p&&!m->text[0])msg_clean(m->text,sizeof(m->text),p,0);
   return;
  }
 }
}
static void msg_publish(u32 now){
 struct MsgPreview*m=preview.queue;
 copystr(msg_status.sender,sizeof(msg_status.sender),m->sender);
 copystr(msg_status.number,sizeof(msg_status.number),m->number);
 copystr(msg_status.text,sizeof(msg_status.text),m->text);
 msg_status.event=preview.last=now?now:1;
 preview.count--;
 for(int i=0;i<preview.count;i++)preview.queue[i]=preview.queue[i+1];
 memzero(preview.queue+preview.count,sizeof(*m));
 memzero(preview.body,sizeof(preview.body));preview.used=0;
}
static int msg_get(int first){
 u8 q[96]={0x83,0,0};int at=3;
 memcopy(q+at,preview.id,preview.id_len);at+=preview.id_len;
 if(first){
  const char*h=preview.queue[0].handle;
  q[at++]=1;q[at++]=0;q[at++]=5+2*slen(h);
  while(*h){q[at++]=0;q[at++]=*h++;}
  q[at++]=0;q[at++]=0;
  static const char type[]="x-bt/message";
  q[at++]=0x42;q[at++]=0;q[at++]=3+sizeof(type);
  memcopy(q+at,type,sizeof(type));at+=sizeof(type);
  /* Attachment = no, Charset = UTF-8. */
  const u8 params[]={0x4c,0,9,10,1,0,20,1,1};
  memcopy(q+at,params,sizeof(params));at+=sizeof(params);
 }
 q[2]=at;return msg_send(mas.fd,q,at);
}
static int msg_next(u32 now){
 if(msg_phase!=MSG_READY||!preview.count||(preview.last&&now-preview.last<500))return 1;
 struct MsgPreview*m=preview.queue;
 if(!m->handle[0]||(m->sender[0]&&m->text[0])){msg_publish(now);return 1;}
 preview.started=now;msg_phase=MSG_GET;
 return msg_get(1);
}
static int msg_response(int n,u32 now){
 u8*b=mas.packet;
 if(b[0]==0x90||b[0]==0xa0){
  for(int i=3;i<n;){
   int len=msg_header(b+i,n-i);if(len<0)return 0;
   if(b[i]==72||b[i]==73){
    int take=len-3;
    if(take>4096-preview.used)take=4096-preview.used;
    memcopy(preview.body+preview.used,b+i+3,take);preview.used+=take;
   }
   i+=len;
  }
  if(b[0]==0x90)return msg_get(0);
  msg_bmessage(preview.queue);
 }
 msg_publish(now);msg_phase=MSG_READY;return 1;
}
