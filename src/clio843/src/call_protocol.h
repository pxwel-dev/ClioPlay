/* Hands-Free unit, caller identification only. No codec negotiation, voice
 * socket, microphone, phonebook download or inbound service advertisement. */
enum { HF_BRSF,HF_NAMES,HF_VALUES,HF_REPORT,HF_CLIP,HF_READY,HF_ACTION };
struct HandsFree {
 struct CallStatus status;
 int stage,waiting,seen,call,setup,held,idx[5],used,overflow;
 u32 sent,failed_at;
 char line[512];
};
static int hf_prefix(const char*s,const char*p){
 while(*p)if(*s++!=*p++)return 0;
 return 1;
}
static const char*hf_skip(const char*s){while(*s==' '||*s=='\t')s++;return s;}
static int hf_uint(const char**p){
 const char*s=hf_skip(*p);int v=0;
 if(*s<'0'||*s>'9')return -1;
 while(*s>='0'&&*s<='9'){if(v>999)return -1;v=v*10+*s++-'0';}
 *p=hf_skip(s);return v;
}
static void hf_state(struct HandsFree*h,u32 now){
 struct CallStatus*s=&h->status;
 if(h->stage<HF_READY)return;
 int state=h->held||(h->call&&h->setup)?CALL_MULTI:h->call?CALL_ACTIVE:
           h->setup==1?CALL_RING:h->setup?CALL_DIAL:CALL_IDLE;
 if(state==s->state)return;
 if(state==CALL_ACTIVE&&(!s->since||s->state!=CALL_MULTI))s->since=now;
 if(state==CALL_IDLE){s->number[0]=0;s->since=0;}
 s->state=state;s->token++;s->failed=0;
}
static int hf_indicator(struct HandsFree*h,int i,int v){
 if(v<0)return 0;
 if(i==h->idx[0]){if(v>1)return 0;h->call=v;}
 else if(i==h->idx[1]){if(v>3)return 0;h->setup=v;}
 else if(i==h->idx[2]){if(v>2)return 0;h->held=v;}
 else if(i==h->idx[3]&&v<=5)h->status.signal=v;
 else if(i==h->idx[4]&&v<=5)h->status.battery=v;
 return 1;
}
static int hf_line(struct HandsFree*h,const char*p,u32 now){
 struct CallStatus*s=&h->status;p=hf_skip(p);
 if(hf_prefix(p,"+CIND:")){
  p+=6;
  if(h->stage==HF_NAMES){
   const char*names[]={"call\"","callsetup\"","callheld\"","signal\"","battchg\""};
   int i=0;
   while(*p){
    if(*p++!='"')continue;
    i++;for(int k=0;k<5;k++)if(hf_prefix(p,names[k]))h->idx[k]=i;
    while(*p&&*p!='"')p++;
    if(!*p)return 0;
    p++;
   }
   h->seen=h->idx[0]&&h->idx[1];
  }else if(h->stage==HF_VALUES){
   int i=0;
   for(;;){
    if(!hf_indicator(h,++i,hf_uint(&p)))return 0;
    if(*p!=',')break;
    p++;
   }
   h->seen=i>=h->idx[0]&&i>=h->idx[1]&&i>=h->idx[2];
  }
 }else if(hf_prefix(p,"+CIEV:")){
  p+=6;int i=hf_uint(&p);
  if(i>0&&*p++==','&&hf_indicator(h,i,hf_uint(&p)))hf_state(h,now);
 }else if(hf_prefix(p,"RING")&&!h->call&&!h->setup){
  h->setup=1;hf_state(h,now);
 }else if(hf_prefix(p,"+CLIP:")&&h->setup==1&&!h->call){
  p=hf_skip(p+6);if(*p++!='"')return 1;
  char num[24];int i=0;
  while(*p&&*p!='"'&&i<22)num[i++]=*p++;
  num[i]=0;if(*p=='"'&&call_number(num))copystr(s->number,sizeof(s->number),num);
 }else if(h->waiting){
  int ok=hf_prefix(p,"OK")&&!p[2];
  if(!ok&&!hf_prefix(p,"ERROR")&&!hf_prefix(p,"+CME ERROR")&&!hf_prefix(p,"NO CARRIER")&&!hf_prefix(p,"BUSY"))return 1;
  if(h->stage<HF_CLIP&&!ok)return 0;
  if((h->stage==HF_NAMES||h->stage==HF_VALUES)&&!h->seen)return 0;
  if(h->stage==HF_ACTION){
   if(!ok){s->failed=1;h->failed_at=now;if(s->state==CALL_IDLE)s->number[0]=0;}
   h->stage=HF_READY;s->busy=0;
  }else h->stage++;
  h->waiting=h->seen=0;hf_state(h,now);
 }
 return 1;
}
static int hf_feed(struct HandsFree*h,const char*b,int n,u32 now){
 for(int i=0;i<n;i++){
  char c=b[i];
  if(c=='\r'||c=='\n'){
   h->line[h->used]=0;
   if(h->used&&!h->overflow&&!hf_line(h,h->line,now))return 0;
   h->used=h->overflow=0;
  }else if(!c||h->used>=511)h->overflow=1;
  else h->line[h->used++]=c;
 }
 return 1;
}
static const char*hf_next(struct HandsFree*h,const struct CallRequest*r,u32 now,char dial[32]){
 static const char*const init[]={"AT+BRSF=4\r","AT+CIND=?\r","AT+CIND?\r","AT+CMER=3,0,0,1\r","AT+CLIP=1\r"};
 struct CallStatus*s=&h->status;
 if(h->waiting)return 0;
 const char*cmd=0;
 if(h->stage<HF_READY)cmd=init[h->stage];
 else if(r&&r->token==s->token&&now-r->stamp<1500){
  if(r->action==CALL_ANSWER&&s->state==CALL_RING)cmd="ATA\r";
  if(r->action==CALL_END&&s->state>=CALL_RING&&s->state<=CALL_ACTIVE)cmd="AT+CHUP\r";
  if(r->action==CALL_START&&s->state==CALL_IDLE&&call_number(r->number)){
   copystr(dial,32,"ATD");append_str(dial,32,r->number);append_str(dial,32,";\r");
   copystr(s->number,sizeof(s->number),r->number);cmd=dial;
  }
  if(cmd){h->stage=HF_ACTION;s->busy=1;s->failed=0;s->token++;}
 }
 if(cmd){h->waiting=1;h->sent=now;}
 return cmd;
}
