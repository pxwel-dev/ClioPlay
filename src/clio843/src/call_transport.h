#include "calls.h"
#include "call_protocol.h"
enum { HF_DOWN,HF_SDP_CONNECT,HF_SDP_READ,HF_RF_CONNECT,HF_RF_READ };
static struct HandsFree hf;
static int hf_fd=-1,hf_phase,hf_paused;
static u8 hf_peer[6];
static u32 hf_started,hf_retry,hf_resume;
static void hf_close(void){
 if(hf_fd>=0)s_close(hf_fd);
 hf_fd=-1;hf_phase=HF_DOWN;hf_paused=0;hf_resume=0;
}
static void hf_reset(int state,u32 now){
 hf_close();memzero(&hf,sizeof(hf));
 hf.status.state=state;hf.status.signal=hf.status.battery=-1;
 hf.status.token=now;hf_retry=now;
 s_unlink(CALL_REQUEST);
}
/* ServiceSearchAttribute, Handsfree Audio Gateway, ProtocolDescriptorList only. */
static const u8 hf_query[]={6,0,1,0,13,53,3,25,17,31,255,255,53,3,9,0,4,0};
/* SDP data-element sequences can use either 8 or 16 bit lengths even
 * for a short record. Only accept RFCOMM inside attribute 0x0004. */
static int hf_seq(const u8*b,int*at,int end){
 int pos=*at,len;
 if(pos+2>end)return -1;
 if(b[pos]==0x35){len=b[pos+1];pos+=2;}
 else if(b[pos]==0x36&&pos+3<=end){len=be16(b+pos+1);pos+=3;}
 else return -1;
 if(len>end-pos)return -1;
 *at=pos;return pos+len;
}
static int hf_channel(const u8*b,int n){
 if(n<15||b[0]!=7||b[1]||b[2]!=1||be16(b+3)!=n-5||be16(b+5)!=n-8||b[n-1])return 0;
 int at=7,end=hf_seq(b,&at,n-1);
 if(end!=n-1)return 0;
 while(at<end){
  int record=hf_seq(b,&at,end);
  if(record<0)return 0;
  if(at+3<=record&&b[at]==9&&be16(b+at+1)==4){
   at+=3;int list=hf_seq(b,&at,record);
   while(at<list){
    int desc=hf_seq(b,&at,list);
    if(desc<0)return 0;
    if(desc-at==5&&b[at]==25&&be16(b+at+1)==3&&b[at+3]==8&&b[at+4]>=1&&b[at+4]<=30)return b[at+4];
    at=desc;
   }
  }
  at=record;
 }
 return 0;
}
/* D1. Static labels, anonymous phase codes and counters only. */
static int profile_trace(const char*what,int value){
 char b[104]={0};
 append_str(b,sizeof b,"D3 ");append_uint(b,sizeof b,alert_now_ms());
 append_char(b,sizeof b,' ');append_str(b,sizeof b,what);
 append_char(b,sizeof b,' ');append_sint(b,sizeof b,value);
 append_char(b,sizeof b,'\n');bt_log_append(b);return value;
}
static int profile_connect(int*fd,int channel,const u8*peer){
 if((*fd)>=0)s_close((*fd));

 int rc;
 if(!channel){
  (*fd)=bt_socket();
  if((*fd)<0){profile_trace("socket failed",*fd);return 0;}
  rc=s_fcntl(*fd,F_SETFL,O_NONBLOCK_);
  if(rc<0){profile_trace("nonblock failed",rc);return 0;}
  rc=bt_connect_nb((*fd),1,peer);
 }else{
  /* Linux sockaddr_rc, RFCOMM_LM_AUTH | RFCOMM_LM_ENCRYPT. */
  /* Carminat rfcomm_sock_connect requires addrlen >= 12. The channel
   * remains at byte 8, followed by three explicit zero bytes. */
  struct {u16 family;u8 addr[6],channel,pad[3];} a={AF_BLUETOOTH,{0},(u8)channel,{0}};
  _Static_assert(sizeof(a)==12&&__builtin_offsetof(__typeof__(a),channel)==8,"RFCOMM address layout");
  memcopy(a.addr,peer,6);
  unsigned long sock[]={AF_BLUETOOTH,SOCK_STREAM,3};
  (*fd)=s_socketcall(SC_SOCKET,sock);
  if((*fd)<0){profile_trace("socket failed",*fd);return 0;}
  rc=s_fcntl(*fd,F_SETFL,O_NONBLOCK_);
  if(rc<0){profile_trace("nonblock failed",rc);return 0;}
  int lm=6;unsigned long opt[]={(*fd),18,3,(unsigned long)&lm,sizeof(lm)};
  rc=s_socketcall(SC_SETSOCKOPT,opt);if(rc<0){profile_trace("RFCOMM security failed",rc);return 0;}
  unsigned long dest[]={(*fd),(unsigned long)&a,sizeof(a)};
  rc=s_socketcall(SC_CONNECT,dest);
 }
 profile_trace(channel?"RFCOMM connect":"SDP connect",rc);
 /* As in avrcp_open, old Carminat kernels can return EAGAIN
  * for pending connections. Both callers poll and check SO_ERROR. */
 return rc==0||rc==-115||rc==-114||rc==-11;
}
#include "pbap.h"
static int hf_connect(int channel,u32 now){
 profile_trace("HFP channel (0=SDP)",channel);hf_phase=channel?HF_RF_CONNECT:HF_SDP_CONNECT;hf_started=now;
 return profile_connect(&hf_fd,channel,hf_peer);
}
static int hf_send(const void*buf,int len){
 /* MSG_NOSIGNAL keeps a disappearing phone from terminating music. */
 unsigned long a[]={hf_fd,(unsigned long)buf,len,0x4000};
 return s_socketcall(9,a)==len;
}
/* Linux BlueZ HCIGETCONNLIST on hci0. Read handles on demand because
 * the controller can reuse them. Only release this phone's connected
 * SCO/eSCO audio bearer. ACL carries RFCOMM call control and music. */
struct HfLink {u16 handle;u8 addr[6],type,out;u16 state;u32 mode;};
struct HfLinks {u16 dev,count;struct HfLink links[16];};
static void hf_phone_audio(void){
 struct HfLinks list={0};
 list.count=16;
 if(hcifd<0||!live_peer_valid||!addr_eq(live_peer,hf_peer))return;
 if(s_ioctl(hcifd,0x800448d4u,(long)&list)<0||list.count>16){
  bt_log_append("CALL AUDIO QUERY FAILED\n");return;
 }
 for(int i=0;i<list.count;i++){
  const struct HfLink*l=&list.links[i];
  if((l->type!=0&&l->type!=2)||l->state!=1||l->handle>0xeff||!addr_eq(l->addr,hf_peer))continue;
  /* HCI Disconnect, reason Remote User Terminated Connection. */
  u8 cmd[]={HCI_COMMAND_PKT,0x06,0x04,3,(u8)l->handle,(u8)(l->handle>>8),0x13};
  bt_log_append(s_write(hcifd,cmd,sizeof(cmd))==sizeof(cmd)?"CALL AUDIO RELEASE REQUESTED\n":"CALL AUDIO RELEASE FAILED\n");
  return;
 }
 bt_log_append("CALL NO VOICE LINK\n");
}
static int hf_step(u32 now){
 struct CallStatus*s=&hf.status;
 if(hf_phase!=HF_RF_READ&&now-hf_started>6000)return 0;
 struct pollfd0 p={hf_fd,POLLIN,0};
 if(hf_phase==HF_SDP_CONNECT||hf_phase==HF_RF_CONNECT)p.events=POLLOUT;
 if(s_poll(&p,1,0)<0||(p.revents&(POLLHUP|POLLERR|POLLNVAL)))return 0;
 if(p.events==POLLOUT){
  if(!(p.revents&POLLOUT))return 1;
  if(bt_so_error(hf_fd))return 0;
  if(hf_phase==HF_SDP_CONNECT){
   hf_phase=HF_SDP_READ;return hf_send(hf_query,sizeof(hf_query));
  }
  hf_phase=HF_RF_READ;
 }
 if(p.revents&POLLIN){
  u8 b[672];long n=s_read(hf_fd,b,sizeof(b));
  if(n<=0)return n==-11;
  if(hf_phase==HF_SDP_READ){int ch=hf_channel(b,n);profile_trace("HFP discovery",ch);return ch&&hf_connect(ch,now);}
  if(!hf_feed(&hf,(const char*)b,n,now))return 0;
  if(n==sizeof(b))return 1;
 }
 if(hf_phase!=HF_RF_READ)return 1;
 if(hf.waiting&&now-hf.sent>5000)return 0;
 if(s->failed&&now-hf.failed_at>3000)s->failed=0;
 struct CallRequest r={0};
 if(call_read(CALL_REQUEST,&r,sizeof(r))){
  s_unlink(CALL_REQUEST);
  if(r.action==CALL_RELEASE&&r.token==s->token&&now-r.stamp<1500){
   if(s->state>=CALL_DIAL)voice_release();
  }
 }
 char dial[32];const char*cmd=hf_next(&hf,&r,now,dial);
 if(cmd){
  if(hf.stage==HF_ACTION&&r.action==CALL_START&&meta_playing&&avrcp_state==2){
   avrcp_passthrough(0x46);hf_paused=1;hf_resume=now;
  }
  if(!hf_send(cmd,slen(cmd)))return 0;
 }
 if(s->state>=CALL_RING)hf_resume=now;
 if(hf_paused&&s->state==CALL_IDLE&&!s->busy&&now-hf_resume>2500){
  if(!meta_playing&&avrcp_state==2&&!nav_weather_active)avrcp_passthrough(0x44);
  hf_paused=0;
 }
 return 1;
}
static void call_service(u32 now){
 int enabled=auto_path_exists(CALL_ENABLE);
 if(!enabled||updating||manual_block||!meta_connected||!live_peer_valid){
  if(hf.status.state||!hf.status.stamp){hf_reset(CALL_OFF,now);hf.status.stamp=now|1u;s_unlink(CALL_STATUS);}
  return;
 }
 if(!addr_eq(hf_peer,live_peer)){hf_reset(CALL_OFF,now);memcopy(hf_peer,live_peer,6);}
 struct CallStatus*s=&hf.status;
 int old=s->state,busy=s->busy,failed=s->failed;
 if(!old||(old==CALL_FAILED&&now-hf_retry>=30000)){
  hf_reset(CALL_CONNECT,now);
  if(!profile_trace("HFP bond",bond_find(hf_peer,0,0))||!hf_connect(0,now))hf_reset(CALL_FAILED,now);
 }
 if(hf_fd>=0&&!hf_step(now)){
  bt_log_append(hf_phase<=HF_SDP_READ?"CALL SDP FAILED\n":hf_phase==HF_RF_CONNECT?"CALL RFCOMM FAILED\n":"CALL CONTROL LOST\n");
  hf_reset(CALL_FAILED,now);
 }
 if(old==CALL_CONNECT&&s->state>=CALL_IDLE)bt_log_append("CALL CONTROL READY\n");
 if(s->state!=old||s->busy!=busy||s->failed!=failed||now-s->stamp>=500){
  s->rca=0;
  if(s->state==CALL_ACTIVE&&voice_fd>=0){
   if(rca_disabled)s->rca=-1;
   else if(rca_attempt&&rca_packets&&now-rca_last_tx<300)
    s->rca=1+(rca_peak>32)+(rca_peak>256)+(rca_peak>1024)+(rca_peak>4096);
   else if(snd_started)s->rca=-2;
  }
  rca_peak=0;
  s->stamp=now;call_write(CALL_STATUS ".new",CALL_STATUS,s,sizeof(*s));
 }
}
