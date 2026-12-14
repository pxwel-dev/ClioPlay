#include "../update_modem.h"
#include "subband.h"
static struct UpdateRx update_rx;
static struct SubRx sub_rx;
static int direct_mode,wide_groups;
static unsigned probes;
static int update_width(void){return wide_groups?64:16;}
static void update_mode(int direct,int wide){
 direct_mode=direct;wide_groups=wide;
 memzero(&sub_rx,sizeof(sub_rx));
 memzero(&update_rx,sizeof(update_rx));
}
static int updating,update_fd=-1,update_total,update_received;
static u8 received[3072];
static unsigned reply,reply_left;
static u32 reply_at;
static void avrcp_passthrough(u8 op);

static void update_report(void){
 u32 progress[2]={update_received,update_total};
 int fd=s_open("/tmp/clupd.stat",O_WRONLY_|O_CREAT_|O_TRUNC_,0600);
 if(fd<0)return;
 int ok=s_write(fd,progress,sizeof(progress))==sizeof(progress);
 s_close(fd);
 if(ok)s_rename("/tmp/clupd.stat","/tmp/clupd.progress");
}
static char last_query[64];
static void update_reply(int base,int total){
 reply=0;reply_left=1;
 for(int i=0;i<update_width()&&base+i<total;i++)if(!received[base+i]){
  reply=1|(i<<1);reply_left=wide_groups?7:5;break;
 }
 reply_at=alert_now_ms();
}
// A cached track must never open the UI. First acknowledge a silent probe,
// then accept only a matching live hello from the same bonded audio peer.
static char wake_nonce[9];
static u8 wake_peer[6];
static u32 wake_at;
static int wake_pending;
// Return zero only for a query that the armed receiver should process.
static int update_intercept(void){
 if(!streq(meta_album,"CLIOPLAY-UPDATE"))return 1;
 if(slen(meta_title)!=18||!starts0(meta_title,"CPU1-")||meta_title[9]!='-')return 1;
 for(int i=10;i<18;i++){
  char c=meta_title[i];
  if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return 1;
 }
 u32 now=alert_now_ms();
 if(starts0(meta_title,"CPU1-9993-")){
  if(!streq(meta_artist,"ClioPlay Link")||!meta_connected||!live_peer_valid||!av_started||
     streq(wake_nonce,meta_title+10)||(wake_nonce[0]&&update_fd<0&&now-wake_at<3000u)||
     !bond_find(live_peer,0,0))return 1;
  copystr(wake_nonce,sizeof(wake_nonce),meta_title+10);
  for(int i=0;i<6;i++)wake_peer[i]=live_peer[i];
  wake_pending=1;wake_at=now;
  reply=11;reply_left=4;reply_at=now;
  return 1;
 }
 if(!starts0(meta_title,"CPU1-999")||meta_title[8]<'6'||meta_title[8]>'9')return !updating;
 if(!wake_pending||now-wake_at>8000u||!streq(meta_title+10,wake_nonce)||
    !meta_connected||!live_peer_valid||!addr_eq(wake_peer,live_peer)||!av_started)return 1;
 if(update_fd>=0){wake_pending=0;return 0;}
 // Keep the hello available for the next metadata poll after arming.
 if(wake_pending==1){
  wake_pending=2;
  int fd=s_open("/tmp/clupd.req.tmp",O_WRONLY_|O_TRUNC_|O_CREAT_,0600);
  if(fd>=0){
   int ok=s_write(fd,&now,sizeof(now))==sizeof(now);
   s_close(fd);
   if(ok)s_rename("/tmp/clupd.req.tmp","/tmp/clupd.req");
  }
 }
 return 1;
}
// A fresh silent metadata query can check the bitmap even if the last
// packet (carrying the feedback flag) was lost.
static void update_query(void){
 if(update_fd<0||!streq(meta_album,"CLIOPLAY-UPDATE")||!starts0(meta_title,"CPU1-")||
    streq(meta_title,last_query)||slen(meta_title)!=18)return;
 int base=0;
 for(int i=5;i<9;i++){
  if(meta_title[i]<'0'||meta_title[i]>'9')return;
  base=base*10+meta_title[i]-'0';
 }
 copystr(last_query,sizeof(last_query),meta_title);
 if(base>=9996){
  probes=0;
  update_mode(base<=9997,base<=9997);
  reply=update_received?13:5;
  if(base==9998||base==9996){
   char id[65]={0};
   int fd=s_open("/tmp/clupd.arm",O_RDONLY_,0);
   long n=fd<0?0:s_read(fd,id,64);
   if(fd>=0)s_close(fd);
   if(n!=64||!starts0(meta_artist,"CPD1-")||!streq(meta_artist+5,id))reply=7;
  }
  reply_left=4;reply_at=alert_now_ms();
 }
 else if((base==9995||base==9994)&&wide_groups){
  // Calibration uses reserved zero-count packets. Require every probe
  // at a rate to pass CRC before selecting it. 7 means mono fallback.
  reply=base==9994?7:(probes&15)==15?5:(probes&112)==112?13:7;
  if(reply==7)update_mode(0,1);
  reply_left=4;reply_at=alert_now_ms();
 }
 else if(base<3072&&!(base&(update_width()-1)))update_reply(base,update_total?update_total:3072);
}
static int update_store(int idx,int total,const u8 *payload){
 if(received[idx])return 1;
 if(sc3(19,update_fd,idx*512,0)!=idx*512||s_write(update_fd,payload,512)!=512)return 0;
 received[idx]=1;update_received++;update_total=total;
 // The progress display polls at 4 Hz. Avoid a file rename for every
 // 39 ms packet. Always publish the first and final packet immediately.
 if(!direct_mode||update_received==1||update_received%5==0||update_received==total)
  update_report();
 return 1;
}
// One extra parity packet repairs one entire lost packet without AVRCP.
// Only read back the group on an actual loss. The signed image hash is
// still checked on the completed file.
static void update_parity(int base,int total,const u8 *parity){
 int missing=-1,end=base+64<total?base+64:total;
 for(int i=base;i<end;i++)if(!received[i]){
  if(missing>=0)return;
  missing=i;
 }
 if(missing<0)return;
 u8 data[512],part[512];
 for(int j=0;j<512;j++)data[j]=parity[j];
 for(int i=base;i<end;i++)if(i!=missing){
  if(sc3(19,update_fd,i*512,0)!=i*512||s_read(update_fd,part,512)!=512)return;
  for(int j=0;j<512;j++)data[j]^=part[j];
 }
 update_store(missing,total,data);
}
static void update_packet(const u8 *bytes){
 int idx=bytes[0]+((bytes[1]&63)<<8),total=bytes[2]+(bytes[3]<<8);
 if(!total&&direct_mode&&idx<7){
  if(sub_rx.bits==(idx<4?3:2))probes|=1u<<idx;
  return;
 }
 if(idx>=total||total>3072||update_fd<0||(update_total&&total!=update_total))return;
 int base=idx&~(update_width()-1);
 if(bytes[1]&64){
  if(!direct_mode||idx!=base)return;
  update_parity(base,total,bytes+4);
 }else if(!update_store(idx,total,bytes+4))return;
 if(bytes[1]&128)update_reply(base,total);
}
static void update_service(u32 now,int check){
 if(check){
  int fd=s_open("/tmp/clupd.arm",O_RDONLY_,0);
  if(fd>=0)s_close(fd);
  if(fd>=0&&(!updating||update_fd<0)){
   snd_close();last_query[0]=0;
   update_mode(0,0);memzero(received,sizeof(received));
   update_received=update_total=0;
   update_fd=s_open("/tmp/clupd.data",O_RDWR_|O_TRUNC_|O_CREAT_,0600);
   updating=1;
   if(update_fd>=0)update_report();
  }else if(fd<0&&updating){
   if(update_fd>=0){s_close(update_fd);reply_left=0;}
   update_fd=-1;
   // Keep the DAC muted until the sender stops streaming after cancellation.
   if(now-alert_last_media>2000u)updating=0;
  }
 }
 if(reply_left&&(s32)(now-reply_at)>=0){
  avrcp_passthrough((reply&1)?0x4c:0x4b);
  reply>>=1;reply_left--;reply_at=now+220;
 }
}
