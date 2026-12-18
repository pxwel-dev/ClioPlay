/* Classic Bluetooth MAP 1.0. Subscribe to the phone's MAS and accept
 * event reports on an authenticated MNS channel. No inbox downloads. */
enum {MSG_DOWN,MSG_DISCOVER,MSG_LOOKUP,MSG_OPEN,MSG_CONNECT,MSG_REGISTER,MSG_READY,MSG_GET,MSG_DRAIN};
struct MsgStream {int fd,used;u8 packet[2048];};
static struct MsgStream mas={.fd=-1},mns={.fd=-1};
static int msg_listener=-1,msg_sdp=-1,msg_phase,msg_connected,msg_len;
static u32 msg_retry,msg_progress,msg_in_at;
static struct MsgStatus msg_status;
static char msg_xml[4097];
static const u8 mns_target[]={0xbb,0x58,0x2b,0x41,0x42,0x0c,0x11,0xdb,0xb0,0xde,8,0,0x20,0x0c,0x9a,0x66};
static void msg_drop_client(void){
 phone_close_fd(&mns.fd);mns.used=msg_connected=msg_len=0;memzero(msg_xml,sizeof(msg_xml));memzero(mns.packet,sizeof(mns.packet));
}
static int msg_listen(void){
 /* Service class MNS, L2CAP / RFCOMM channel 17 / OBEX, public browse,
  * MAP 1.0. SDP record lifetime follows the local registration socket. */
 static const u8 record[]={0x35,59,
  9,0,0,10,255,255,255,255,
  9,0,1,53,3,25,17,0x33,
  9,0,4,53,17,53,3,25,1,0,53,5,25,0,3,8,17,53,3,25,0,8,
  9,0,5,53,3,25,16,2,
  9,0,9,53,8,53,6,25,17,0x34,9,1,0};
 struct {u16 family;u8 addr[6],channel,pad[3];} sa={AF_BLUETOOTH,{0},17,{0}};
 unsigned long sock[]={AF_BLUETOOTH,SOCK_STREAM,3};
 int fd=msg_listener=s_socketcall(SC_SOCKET,sock),lm=6;
 unsigned long opt[]={fd,18,3,(unsigned long)&lm,sizeof(lm)},bind[]={fd,(unsigned long)&sa,sizeof(sa)},listen[]={fd,1};
 return fd>=0&&s_fcntl(fd,F_SETFL,O_NONBLOCK_)>=0&&s_socketcall(SC_SETSOCKOPT,opt)>=0&&
  s_socketcall(SC_BIND,bind)>=0&&s_socketcall(SC_LISTEN,listen)>=0&&local_sdp_register(record,sizeof(record),&msg_sdp);
}
static int msg_send(int fd,const u8*b,int n){
 unsigned long a[]={fd,(unsigned long)b,n,0x4000};return s_socketcall(9,a)==n;
}
/* Read exactly one OBEX frame, even across RFCOMM segment boundaries. */
static int msg_read(struct MsgStream*s){
 for(int i=0;i<2;i++){
  int need=s->used<3?3:be16(s->packet+1);
  if(need<3||need>(int)sizeof(s->packet))return -1;
  int n=s_read(s->fd,s->packet+s->used,need-s->used);
  if(n==-11||n==-4)return 0;
  if(n<=0)return -1;
  s->used+=n;
  if(s->used>=3&&s->used==be16(s->packet+1)){n=s->used;s->used=0;return n;}
 }
 return 0;
}
static int msg_header(const u8*b,int n){
 if(n<=0)return -1;
 int len=b[0]>=192?5:b[0]>=128?2:n>=3?be16(b+1):0;
 return len<2||len>n||(b[0]<128&&len<3)?-1:len;
}
#include "message_preview.h"
static void messages_stop(void){
 memzero(&preview,sizeof(preview));memzero(mas.packet,sizeof(mas.packet));
 msg_drop_client();phone_close_fd(&msg_sdp);phone_close_fd(&msg_listener);phone_close_fd(&mas.fd);
 mas.used=msg_phase=0;memzero(&msg_status,sizeof(msg_status));s_unlink(MSG_STATUS);
}
static int msg_register(const u8*b,int n){
 if(n<7||b[0]!=0xa0)return 0;
 u8 q[64]={0x82,0,0};int at=3;
 for(int i=7;i<n;){
  int len=msg_header(b+i,n-i);if(len<0)return 0;
  if(b[i]==0xcb){if(at!=3)return 0;memcopy(preview.id,b+i,5);preview.id_len=5;memcopy(q+at,b+i,5);at+=5;}
  i+=len;
 }
 static const char type[]="x-bt/MAP-NotificationRegistration";
 q[at++]=0x42;q[at++]=0;q[at++]=3+sizeof(type);memcopy(q+at,type,sizeof(type));at+=sizeof(type);
 const u8 params[]={0x4c,0,6,14,1,1,0x49,0,4,0x30};
 memcopy(q+at,params,sizeof(params));at+=sizeof(params);q[2]=at;
 return msg_send(mas.fd,q,at);
}
static int mas_step(u32 now){
 static const u8 query[]={6,0,1,0,13,53,3,25,17,0x32,255,255,53,3,9,0,4,0};
 static const u8 connect[]={128,0,26,16,0,8,0,0x46,0,19,
  0xbb,0x58,0x2b,0x40,0x42,0x0c,0x11,0xdb,0xb0,0xde,8,0,0x20,0x0c,0x9a,0x66};
 /* A slow phone still gets a generic alert. Drain the in-flight response
  * separately so it can never be attributed to the following sender. */
 if(msg_phase==MSG_GET&&now-preview.started>3500){
  msg_publish(now);msg_phase=MSG_DRAIN;
 }
 if(msg_phase==MSG_DRAIN&&now-preview.started>8500)return 0;
 if(msg_phase!=MSG_READY&&now-msg_progress>30000)return 0;
 int opening=msg_phase==MSG_DISCOVER||msg_phase==MSG_OPEN;
 struct pollfd0 p={mas.fd,opening?POLLOUT:POLLIN,0};
 if(s_poll(&p,1,0)<0||p.revents&(POLLERR|POLLNVAL|POLLHUP))return 0;
 if(!(p.revents&p.events))return 1;
 if(opening&&bt_so_error(mas.fd))return 0;
 msg_progress=now;
 if(msg_phase==MSG_DISCOVER){msg_phase=MSG_LOOKUP;return msg_send(mas.fd,query,sizeof(query));}
 if(msg_phase==MSG_LOOKUP){
  int n=s_read(mas.fd,mas.packet,sizeof(mas.packet));
  int ch=hf_channel(mas.packet,n);msg_phase=MSG_OPEN;
  return ch&&profile_connect(&mas.fd,ch,live_peer);
 }
 if(msg_phase==MSG_OPEN){msg_phase=MSG_CONNECT;return msg_send(mas.fd,connect,sizeof(connect));}
 int n=msg_read(&mas);if(n<=0)return n==0;
 if(msg_phase==MSG_DRAIN){
  int more=mas.packet[0]==0x90;memzero(mas.packet,n);
  if(more)return msg_get(0);
  msg_phase=MSG_READY;return 1;
 }
 if(msg_phase==MSG_GET){int ok=msg_response(n,now);memzero(mas.packet,n);return ok;}
 if(msg_phase==MSG_CONNECT){msg_phase=MSG_REGISTER;return msg_register(mas.packet,n);}
 if(msg_phase!=MSG_REGISTER||mas.packet[0]!=0xa0)return 0;
 msg_phase=MSG_READY;return 1;
}
static int msg_report(const u8*b,int n,u32 now){
 (void)now;
 if(n<3)return 0;
 int connect=b[0]==128,target=0;
 if(connect){if(n<7||msg_connected)return 0;}
 else if(!msg_connected)return 0;
 else if(b[0]==129||b[0]==255){
  memzero(msg_xml,sizeof(msg_xml));msg_len=0;msg_send(mns.fd,(const u8[]){160,0,3},3);return b[0]==255;
 }else if(b[0]!=2&&b[0]!=130)return 0;
 for(int i=connect?7:3;i<n;){
  int len=msg_header(b+i,n-i);if(len<0)return 0;
  if(connect&&b[i]==0x46){
   if(len!=19)return 0;
   for(int j=0;j<16;j++)if(b[i+3+j]!=mns_target[j])return 0;
   target=1;
  }
  if(!connect&&(b[i]==72||b[i]==73)){
   if(len-3>4096-msg_len)return 0;
   memcopy(msg_xml+msg_len,b+i+3,len-3);msg_len+=len-3;
  }
  i+=len;
 }
 if(connect){
  if(!target)return 0;
  u8 rsp[]={160,0,31,16,0,8,0,0xcb,0,0,0,1,0x4a,0,19,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
  memcopy(rsp+15,mns_target,16);msg_connected=1;return msg_send(mns.fd,rsp,sizeof(rsp));
 }
 if(b[0]==130){
  msg_xml[msg_len]=0;
  msg_event(msg_xml);
  memzero(msg_xml,sizeof(msg_xml));msg_len=0;
 }
 return msg_send(mns.fd,(const u8[]){b[0]==130?160:144,0,3},3);
}
static void mns_step(u32 now){
 if(mns.fd<0){
  struct {u16 family;u8 addr[6],channel,pad[3];} sa={0};
  u32 len=sizeof(sa);unsigned long a[]={msg_listener,(unsigned long)&sa,(unsigned long)&len};
  int fd=s_socketcall(SC_ACCEPT,a);if(fd<0)return;
  if(len<9||sa.family!=AF_BLUETOOTH||!addr_eq(sa.addr,live_peer)||s_fcntl(fd,F_SETFL,O_NONBLOCK_)<0){s_close(fd);return;}
  mns.fd=fd;msg_in_at=now;
 }
 int n=msg_read(&mns);
 if(n<0||(n>0&&!msg_report(mns.packet,n,now))||
   (!n&&(!msg_connected||mns.used||msg_len)&&now-msg_in_at>10000)){msg_drop_client();return;}
 if(n){msg_in_at=now;memzero(mns.packet,n);}
}
static void messages_service(u32 now){
 char peer[18],allowed[18];
 if(live_peer_valid)addr_text(live_peer,peer);
 if(!live_peer_valid||!meta_connected||updating||manual_block||!call_read(MSG_ENABLE,allowed,18)||
    allowed[17]||!streq(peer,allowed)){
  if(msg_phase)messages_stop();
  msg_retry=0;return;
 }
 if(msg_phase&&!streq(peer,msg_status.peer)){messages_stop();msg_retry=0;}
 if(!msg_phase){
  if(msg_retry==0xffffffffu||(msg_retry&&(s32)(now-msg_retry)<0)||pb.phase||hf_phase==HF_SDP_READ||hf_phase==HF_SDP_CONNECT)return;
  msg_retry=now+30000;
  if(!bond_find(live_peer,0,0)||!msg_listen()||!profile_connect(&mas.fd,0,live_peer)){messages_stop();return;}
  copystr(msg_status.peer,18,peer);msg_phase=MSG_DISCOVER;msg_progress=now;
 }
 if(!mas_step(now)){
  /* A permission denial requires a new user gesture or reconnect. */
  int denied=msg_phase>=MSG_CONNECT&&(mas.packet[0]==0xc1||mas.packet[0]==0xc3);
  messages_stop();msg_retry=denied?0xffffffffu:now+30000;return;
 }
 if(msg_phase>=MSG_REGISTER)mns_step(now);
 if(!msg_next(now)){messages_stop();msg_retry=now+30000;return;}
 if(msg_status.event&&now-msg_status.event>5000){
  msg_status.event=0;memzero(msg_status.sender,sizeof(msg_status.sender));
  memzero(msg_status.text,sizeof(msg_status.text));memzero(msg_status.number,sizeof(msg_status.number));
 }
 int ready=msg_phase>=MSG_READY;
 if(ready!=msg_status.ready||now-msg_status.stamp>=1000||msg_status.event==now){
  msg_status.ready=ready;msg_status.stamp=now;call_write(MSG_STATUS ".new",MSG_STATUS,&msg_status,sizeof(msg_status));
 }
}
