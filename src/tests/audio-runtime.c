/* Real receiver playback helpers with an in-memory old-driver ABI mock.
 * No radio, Bluetooth stack, kernel timing or physical audio is validated. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static unsigned mock_now=10000,mock_rate_cap=44100,mock_rate,mock_chunk,mock_chunks;
static unsigned mock_cursor_at,mock_starts,mock_pauses,mock_formats,mock_closes,mock_logs;
static int mock_running,mock_source=1,mock_debug=0,mock_alert=0,mock_shutdown=0;
static unsigned mock_alert_words[4];
static short mock_adc[32768];
static int freeze_adc;
static int tx_samples,tx_peak,tx_err,duplex_fail,adc_released;
static unsigned char mock_ring[65536] __attribute__((aligned(4)));
static char mock_nav[512];
static char mock_nav_ack[128];
static unsigned char mock_avrcp_tx[32][80];
static unsigned mock_avrcp_tx_len[32],mock_avrcp_tx_n;
static struct MockFile{const char*path;unsigned char data[1280];unsigned size;} mock_files[]={
 {"./clio843/btnames.dat",{0},0},{"./clio843/btbonds.dat",{0},0},
 {"/tmp/clbtdevices",{0},0},{"/tmp/clbtdevices.tmp",{0},0},
 {"/tmp/clbtmeta",{0},0},{"/tmp/clbtmeta.tmp",{0},0}};
static int mock_file(const char*p){for(unsigned i=0;i<sizeof(mock_files)/sizeof(mock_files[0]);i++)if(!strcmp(p,mock_files[i].path))return (int)i;return-1;}
static unsigned char mock_request[64];
static unsigned mock_request_len;
static long sc1(long nr,long a){
 if(nr==10&&strstr((const char*)a,"/clcallrq"))mock_request_len=0;
 return 0;
}
static long sc2(long nr,long a,long b){
 if(nr==263){long*t=(long*)b;t[0]=mock_now/1000;t[1]=(mock_now%1000)*1000000L;return 0;}
 (void)a;return -38;
}
static long sc3(long nr,long a,long b,long c){(void)nr;(void)a;(void)b;(void)c;return 0;}
static long s_open(const char*p,int flags,int mode){
 (void)mode;
 int i=mock_file(p);if(i>=0){if(flags&512)mock_files[i].size=0;else if(!mock_files[i].size&&!(flags&64))return-2;return 20+i;}
 if(strstr(p,"/proc/barcelona/codectype"))return 96;
 if(strstr(p,"/clcallrq"))return mock_request_len?93:-2;
 if(!strcmp(p,"/dev/barc-snd")){mock_formats++;return 3;}
 if(!strcmp(p,"/tmp/clbt"))return 4;
 if(!strcmp(p,"/tmp/cldebug"))return 5;
 if(!strcmp(p,"/tmp/clalert"))return mock_alert?6:-2;
 if(!strcmp(p,"/tmp/clshutdown"))return mock_shutdown?7:-2;
 if(!strcmp(p,"/tmp/clnav_ack"))return mock_nav_ack[0]?12:-2;
 if(flags&64)return !strcmp(p,"./clio843/bt.log")?11:!strcmp(p,"/tmp/clnav.tmp")?9:8;
 return -2;
}
static const unsigned char gateway[]={7,0,1,0,24,0,21,53,19,53,17,9,0,4,53,12,53,3,25,1,0,53,5,25,0,3,8,12,0};
static const char*hf_rx;
static char hf_tx[128];
static const unsigned char*pb_rx;
static unsigned pb_left;
static long s_read(int fd,void*p,unsigned n){
 if(fd==96){memcpy(p,"2\n",2);return 2;}
 if(fd==97){static int toggle;if(toggle++%2)return -11;memset(p,0,48);return 48;}
 if(fd==93){assert(n==mock_request_len);memcpy(p,mock_request,n);return n;}
 if(fd==90){assert(n>=sizeof(gateway));memcpy(p,gateway,sizeof(gateway));return sizeof(gateway);}
 if(fd==91&&pb_rx){
  if(!pb_left)return -11;
  if(n>pb_left)n=pb_left;if(n>5)n=5;
  memcpy(p,pb_rx,n);pb_left-=n;pb_rx+=n;return n;
 }
 if(fd==91&&hf_rx){unsigned len=strlen(hf_rx);assert(n>=len);memcpy(p,hf_rx,len);hf_rx=0;return len;}
 if(fd>=20&&fd<26){struct MockFile*f=&mock_files[fd-20];if(n>f->size)n=f->size;memcpy(p,f->data,n);return n;}
 if(fd==4||fd==5){if(n)((char*)p)[0]=(fd==4?mock_source:mock_debug)?'1':'0';return n?1:0;}
 if(fd==6){unsigned size=sizeof(mock_alert_words);if(n<size)size=n;memcpy(p,mock_alert_words,size);return size;}
 if(fd==12){unsigned len=(unsigned)strlen(mock_nav_ack);if(n>len)n=len;memcpy(p,mock_nav_ack,n);return n;}
 return -2;
}
static unsigned char mock_links[260],mock_disconnect[7];
static int mock_releases;
static long s_write(int fd,const void*p,unsigned n){
 if(fd==92){assert(n==7);memcpy(mock_disconnect,p,n);mock_releases++;return n;}
 if(fd>=20&&fd<26){struct MockFile*f=&mock_files[fd-20];assert(n<sizeof(f->data));memcpy(f->data,p,n);f->data[n]=0;f->size=n;return n;}
 if(fd==30){assert(mock_avrcp_tx_n<32&&n<=sizeof(mock_avrcp_tx[0]));memcpy(mock_avrcp_tx[mock_avrcp_tx_n],p,n);mock_avrcp_tx_len[mock_avrcp_tx_n]=n;mock_avrcp_tx_n++;return n;}
 if(fd==9){unsigned size=n<sizeof(mock_nav)-1?n:sizeof(mock_nav)-1;memcpy(mock_nav,p,size);mock_nav[size]=0;}
 if(fd==11){
  mock_logs++;
  if(n>=3&&!memcmp(p,"D3 ",3)){
   assert(((const char*)p)[n-1]=='\n');
   assert(!strstr(p,"Example")&&!strstr(p,"447700")&&!strstr(p,"0123456"));
   fputs(p,stdout);
  }
 }
 return n;
}
static long s_close(int fd){if(fd==3){mock_closes++;mock_running=0;}return 0;}
static long s_rename(const char*a,const char*b){int i=mock_file(a),j=mock_file(b);if(i>=0&&j>=0){memcpy(mock_files[j].data,mock_files[i].data,mock_files[i].size+1);mock_files[j].size=mock_files[i].size;mock_files[i].size=0;}return 0;}
static unsigned codec_regs[128],fail_alc;
static long s_ioctl(int fd,unsigned req,long arg){
 if(req==0x40045301u){
  unsigned reg=(unsigned)arg>>9,val=arg&511;
  assert(reg<128);
  if(reg==17&&val==489){
   assert(codec_regs[0]==23&&codec_regs[1]==279);
   assert(codec_regs[18]==6&&codec_regs[19]==65);
   if(fail_alc)return -1;
  }
  codec_regs[reg]=val;return 0;
 }
 if(fd==92&&req==0x800448d4u){memcpy((void*)arg,mock_links,sizeof(mock_links));return 0;}
 if(req==0x40145314u){unsigned*f=(unsigned*)arg;if(f[0]>mock_rate_cap)return -22;mock_rate=f[0];return f[4]==2?0:1;}
 if(req==0x40045313u)return 65536;
 if(req==0x40045315u&&arg==0)adc_released++;
 static unsigned rec_start;
 if(req==0x4008531fu)assert(0);
 if(req==0x40045317u&&arg==0){
  assert(mock_running);rec_start=mock_now;return duplex_fail?-1:0;
 }
 if(req==0x40045318u&&arg==0)return 0;
 if(req==0x4008531bu&&*(unsigned*)arg==0)return 0;
 if(req==0x4014531du){unsigned*f=(unsigned*)arg;mock_chunk=f[3];mock_chunks=f[4];return 0;}
 if(req==0x40045317u){mock_running=1;mock_cursor_at=mock_now;mock_starts++;return 0;}
 if(req==0x40045318u){mock_running=0;mock_pauses++;return 0;}
 if(req==0x4008531bu){mock_running=0;return 0;}
 if(req==0x4004531au){
  unsigned chunk=mock_chunk*4;
  if(arg==0){
   static long cursor;
   if(!freeze_adc)cursor=(long)((uint64_t)(mock_now-rec_start)*44100/1000*4)&65535;
   return cursor;
  }
  return mock_running?(long)((chunk*mock_chunks+((uint64_t)(mock_now-mock_cursor_at)*mock_rate/1000/mock_chunk)*chunk)&65535):0;
 }
 return 0;
}
static int hold_socket;static long s_poll(void*p,unsigned n,int timeout){
 int fd;memcpy(&fd,p,sizeof(fd));
 if(n==1&&!timeout&&(fd==90||fd==91)){
  short events;memcpy(&events,(char*)p+4,2);
  if(hold_socket)return 0;
  if(events==4||fd==90||hf_rx||pb_left){memcpy((char*)p+6,&events,2);return 1;}
 }
 return 0;
}
static long s_audio_priority(void){return 0;}
static void*s_mmap2(void*a,unsigned len,int prot,int flags,int fd,unsigned off){
 (void)a;(void)prot;(void)flags;(void)fd;(void)off;assert(len==sizeof(mock_ring));if(prot==1)return mock_adc;return mock_ring;
}
static long s_munmap(void*p,unsigned len){(void)p;(void)len;return 0;}
static long s_nanosleep(long s,long ns){(void)s;(void)ns;return 0;}
struct timeval0{long tv_sec,tv_usec;};
static long s_gettimeofday(void*p){long*t=p;t[0]=mock_now/1000;t[1]=(mock_now%1000)*1000L;return 0;}
__attribute__((noreturn)) static void s_exit(int n){exit(n);}
static int gateway_test,connect_result=-11;
static long s_socketcall(int n,unsigned long*a){
 if(n==9&&a[0]==97){
  if(tx_err)return tx_err;
  const short*pcm=(const short*)a[1];assert(a[2]==48&&a[3]==0x4000);
  for(int i=0;i<24;i++){int v=abs(pcm[i]);if(v>tx_peak)tx_peak=v;}
  tx_samples+=24;return 48;
 }
 if(!gateway_test)return -97;
 if(n==1){assert(a[0]==31);return a[2]==3?91:90;}
 if(n==3){if(a[0]==91){
   const unsigned char*rc=(const unsigned char*)a[1];
   if(a[2]<12||rc[0]!=31||rc[1])return -22;
   assert(a[2]==12&&rc[8]==12&&!rc[9]&&!rc[10]&&!rc[11]);
  }return connect_result;}
 if(n==14){assert(a[1]==18&&a[2]==3&&*(int*)a[3]==6);return 0;}
 if(n==15)return 0;
 if(n==9){
  assert(a[2]<sizeof(hf_tx)&&a[3]==0x4000);
  memcpy(hf_tx,(void*)a[1],a[2]);hf_tx[a[2]]=0;return a[2];
 }
 return -97;
}
#define HOST_TEST 1
#define AUDIO_RUNTIME_TEST 1
#include "../clio843/src/clioa2dp.c"

static void reset(unsigned rate){
 snd_close();mock_now=10000;mock_rate_cap=rate;mock_running=mock_alert=mock_debug=0;mock_source=1;
 mock_starts=mock_pauses=mock_closes=mock_formats=mock_logs=0;mock_nav[0]=0;mock_nav_ack[0]=0;
 source_active=0;av_reset_stream();cfg_ok=av_opened=av_started=1;
 meta_connected=meta_playing=1;meta_dirty=0;meta_title[0]=meta_artist[0]=meta_album[0]=0;
 nav_last_seq_valid=0;nav_ack_pending=0;nav_last_ack_valid=0;nav_fenced=nav_replay_armed=nav_legacy_replays=nav_marker_seen=0;nav_fence_until=nav_ack_sent_ms=0;nav_resume_music=0;real_media_was_playing=0;nav_last_activity_ms=0;
 camera_chime.total=0;alert_idle_until=alert_last_media=alert_seq=0;
 snd_underruns=snd_pcm_drops=0;status_last[0]=0;
 audio_source_refresh();
}
static int packet(u8*out,int frames){
 u32 r=0x12345;int at=13;memset(out,0,2048);out[0]=0x80;out[1]=0x60;out[12]=(u8)frames;
 for(int k=0;k<frames;k++){
  u8 d[128];for(int i=0;i<128;i++){r^=r<<13;r^=r>>17;r^=r<<5;d[i]=(u8)r;}
  d[0]=0x9c;d[1]=0xbd;d[2]=53;struct SbcFrame f;int n=sbc_unpack(d,sizeof(d),&f);assert(n>0);
  memcpy(out+at,d,n);at+=n;
 }
 return at;
}
static void pump(const u8*p,int n,int count,int first){
 for(int i=first;i<first+count;i++){
  mock_now=10000+(unsigned)((uint64_t)i*5*128*1000/44100);
  media_packet(p,n);audio_playback_service(mock_now);
 }
}
static void rate_checks(void){
 u8 p[2048];int n=packet(p,5);
 const unsigned rates[]={44100,22050,11025};
 for(unsigned i=0;i<3;i++){
  reset(rates[i]);pump(p,n,345,0);
  assert(mock_rate==rates[i]&&mock_chunk==audio_primary_frames((int)(44100/rates[i]))&&mock_chunks==3);
  assert(mock_starts==1&&snd_underruns==0&&snd_pcm_drops==0&&snd_started);
  assert(media_frames==1725&&mock_formats==i+1);
 }
}
static void source_checks(void){
 u8 p[2048];int n=packet(p,5);reset(44100);pump(p,n,30,0);
 assert(media_frames>0&&snd_started);u32 frames=media_frames,packets=media_packets;
 mock_source=0;audio_source_refresh();assert(sndfd<0&&sbc_resume_reset);
 pump(p,n,20,30);assert(media_packets==packets+20&&media_frames==frames);
 /* Malformed media is still bounded while muted; it cannot reopen output. */
 p[12]=0xe5;media_packet(p,n);assert(sndfd<0);p[12]=5;
 mock_source=1;audio_source_refresh();assert(sbc_resume_reset);
 /* A resumed frame must use fresh synthesis history, never old radio-era PCM. */
 struct SbcState fresh={0};struct SbcFrame expected;int pos=13;
 for(int i=0;i<5;i++){int used=sbc_decode(p+pos,(u32)(n-pos),&fresh,&expected);assert(used>0);pos+=used;}
 mock_now+=20;media_packet(p,n);
 assert(!sbc_resume_reset&&!memcmp(expected.pcm,decfr.pcm,sizeof(expected.pcm)));
 /* AVRCP still accepts metadata and destination messages with output disabled. */
 mock_source=0;audio_source_refresh();
 u8 status[22]={2,0x11,0x0e,0x0c,0x48,0,0,0x19,0x58,0x30,0,0,9};
 put_be32(status+13,180000);put_be32(status+17,65000);status[21]=1;
 avrcp_parse(status,sizeof(status));assert(meta_playing&&meta_pos==65&&meta_dur==180);
 char title[96]="CLP2:N:5497032:-160208:1234";u16 crc=crc16_ccitt_text(title,slen(title));char tail[6];
 snprintf(tail,sizeof(tail),":%04X",crc);strcat(title,tail);
 u8 meta[384]={2,0x11,0x0e,0x0c,0x48,0,0,0x19,0x58,0x20};int off=14;meta[13]=3;
 const char*values[]={title,"Muted destination","CLIOPLAY-NAV"};
 const unsigned ids[]={1,2,3};
 for(int i=0;i<3;i++){unsigned len=(unsigned)strlen(values[i]);put_be32(meta+off,ids[i]);meta[off+4]=0;meta[off+5]=106;meta[off+6]=(u8)(len>>8);meta[off+7]=(u8)len;memcpy(meta+off+8,values[i],len);off+=8+(int)len;}
 meta[11]=(u8)((off-13)>>8);meta[12]=(u8)(off-13);avrcp_parse(meta,off);
 assert(nav_last_seq_valid&&nav_last_seq==0x1234&&strstr(mock_nav,"NAME=Muted destination"));
 assert(!source_active&&sndfd<0);
}
static void idle_checks(void){
 u8 p[2048];int n=packet(p,5);reset(44100);pump(p,n,30,0);u32 at=mock_now,queued=snd_feed_bytes;
 mock_now=at+100;audio_playback_service(mock_now);assert(snd_started);
 mock_now=at+1000;audio_playback_service(mock_now);
 assert(sndfd<0&&media_audio_idle&&av_started&&sbc_resume_reset&&meta_connected);
 unsigned closes=mock_closes;audio_source_refresh();audio_playback_service(mock_now+1000);assert(mock_closes==closes&&streq(status_last,"BT CONNECTED"));
 mock_now+=20;media_packet(p,n);assert(sndfd>=0&&!media_audio_idle&&!sbc_resume_reset);
 /* A nearly full slow-rate ring gets enough time to drain, not a fixed 250 ms. */
 assert(!audio_idle_expired(999,1000,0,176400));
 assert(!audio_idle_expired(1000,0,65532,44100));assert(audio_idle_expired(2000,0,65532,44100));
 assert(!audio_idle_expired(0x30,0xfffffff0u,queued,176400));
 assert(audio_idle_expired(0x500,0xfffffff0u,queued,176400));
 /* A legitimate AVDTP suspend/close still releases output immediately. */
 const u8 suspend[]={0,9,4};av_signal(-1,suspend,3);assert(!av_started&&sndfd<0&&meta_connected);
}
static void cue_checks(void){
 reset(44100);mock_now=20000;mock_alert=1;
 mock_alert_words[0]=0x4c414c43u;mock_alert_words[1]=1;mock_alert_words[2]=mock_now+500;mock_alert_words[3]=1;
 alert_service();assert(snd_started&&alert_idle_until);
 for(int i=1;i<=10;i++){mock_now=20000+(unsigned)i*100;alert_service();audio_playback_service(mock_now);assert(sndfd>=0);}
 mock_now=21200;alert_service();audio_playback_service(mock_now);assert(sndfd<0&&!alert_idle_until);
 assert(!mock_logs); /* no diagnostics are written with Debug off */
}
static void copy_checks(void){
 unsigned char from[1040] __attribute__((aligned(4))),to[1040] __attribute__((aligned(4))),expected[1040];
 for(unsigned i=0;i<sizeof(from);i++)from[i]=(u8)(i*73u);
 for(unsigned so=0;so<4;so++)for(unsigned dest=0;dest<4;dest++)for(unsigned n=0;n<=1024;n++){
  memset(to,0xa5,sizeof(to));memset(expected,0xa5,sizeof(expected));memcpy(expected+dest,from+so,n);
  audio_pcm_copy(to+dest,from+so,n);assert(!memcmp(expected,to,sizeof(to)));
 }
}
static void bluetooth_identity_checks(void){
 u8 a[6]={1,2,3,4,5,6},b[6]={2,2,3,4,5,6},key[16]={0};char addr_a[18],addr_b[18],name[33];
 addr_text(a,addr_a);addr_text(b,addr_b);bond_store(a,key,0);bond_store(b,key,0);
 live_peer_valid=1;memcopy(live_peer,a,6);meta_connected=1;saved_peer_valid=1;memcopy(saved_peer,b,6);
 remote_name_store(a,(const u8*)"First phone",11);
 assert(streq(meta_device,"First phone")&&streq(meta_device_addr,addr_a));assert(!device_name_find(b,name,sizeof(name)));
 remote_name_store(b,(const u8*)"Second phone",12);
 assert(streq(meta_device,"First phone")&&streq(meta_device_addr,addr_a));
 assert(device_name_find(a,name,sizeof(name))&&streq(name,"First phone"));assert(device_name_find(b,name,sizeof(name))&&streq(name,"Second phone"));
 device_list_write();assert(strstr((char*)mock_files[2].data,"DEV=06:05:04:03:02:01|1|First phone\n"));assert(strstr((char*)mock_files[2].data,"DEV=06:05:04:03:02:02|0|Second phone\n"));
 meta_write();assert(strstr((char*)mock_files[4].data,"DEVICE_ADDR=06:05:04:03:02:01\nDEVICE=First phone\n"));
 memcopy(live_peer,b,6);meta_device_set_addr(b);remote_name_store(a,(const u8*)"First renamed",13);
 assert(streq(meta_device,"Second phone")&&streq(meta_device_addr,addr_b));
 assert(device_name_find(a,name,sizeof(name))&&streq(name,"First renamed"));assert(device_name_find(b,name,sizeof(name))&&streq(name,"Second phone"));
 remote_name_store(b,(const u8*)"",0);assert(streq(meta_device,"Second phone"));device_list_write();
 assert(strstr((char*)mock_files[2].data,"DEV=06:05:04:03:02:02|1|Second phone\n"));
 assert(strstr((char*)mock_files[2].data,"DEV=06:05:04:03:02:01|0|First renamed\n"));
}
static void avrcp_notify_checks(void){
 reset(44100);avrcp_close();avrcp_tl=0;mock_avrcp_tx_n=0;
 avrcpfd=30;avrcp_state=2;
 avrcp_on_ready();
 /* Expect initial GetPlayStatus (0x30), GetElementAttributes (0x20),
  * RegisterNotification(PLAYBACK=1) and RegisterNotification(TRACK=2). */
 assert(mock_avrcp_tx_n==4);
 assert(mock_avrcp_tx[0][3]==0x01&&mock_avrcp_tx[0][9]==0x30);
 assert(mock_avrcp_tx[1][3]==0x01&&mock_avrcp_tx[1][9]==0x20);
 assert(mock_avrcp_tx[2][3]==0x03&&mock_avrcp_tx[2][9]==0x31&&mock_avrcp_tx_len[2]==18&&mock_avrcp_tx[2][13]==AVRCP_EVT_PLAYBACK);
 assert(mock_avrcp_tx[3][3]==0x03&&mock_avrcp_tx[3][9]==0x31&&mock_avrcp_tx_len[3]==18&&mock_avrcp_tx[3][13]==AVRCP_EVT_TRACK);
 assert(avrcp_notify_state[AVRCP_EVT_PLAYBACK]==1&&avrcp_notify_state[AVRCP_EVT_TRACK]==1);
 u8 tl_pb=(u8)(mock_avrcp_tx[2][0]>>4),tl_tr=(u8)(mock_avrcp_tx[3][0]>>4);
 /* INTERIM arms playback & updates meta_playing immediately. */
 mock_avrcp_tx_n=0;meta_playing=1;meta_dirty=0;
 u8 interim_pb[]={(u8)((tl_pb<<4)|2),0x11,0x0e,0x0f,0x48,0,0,0x19,0x58,0x31,0,0,2,AVRCP_EVT_PLAYBACK,2};
 avrcp_parse(interim_pb,sizeof(interim_pb));
 assert(avrcp_notify_state[AVRCP_EVT_PLAYBACK]==2&&!meta_playing&&meta_dirty&&mock_avrcp_tx_n==0);
 u8 interim_tr[]={(u8)((tl_tr<<4)|2),0x11,0x0e,0x0f,0x48,0,0,0x19,0x58,0x31,0,0,9,AVRCP_EVT_TRACK,0,0,0,0,0,0,0,1};
 avrcp_parse(interim_tr,sizeof(interim_tr));
 assert(avrcp_notify_state[AVRCP_EVT_TRACK]==2&&mock_avrcp_tx_n==0);
 /* Duplicate registration while armed is suppressed. */
 avrcp_register_notify(AVRCP_EVT_TRACK);assert(mock_avrcp_tx_n==0);
 /* TRACK_CHANGED fires immediate metadata + status fetch and re-arms track notify. */
 u8 changed_tr[]={(u8)((tl_tr<<4)|2),0x11,0x0e,0x0d,0x48,0,0,0x19,0x58,0x31,0,0,9,AVRCP_EVT_TRACK,0,0,0,0,0,0,0,2};
 avrcp_parse(changed_tr,sizeof(changed_tr));
 assert(mock_avrcp_tx_n==3);
 assert(mock_avrcp_tx[0][9]==0x20&&mock_avrcp_tx[1][9]==0x30&&mock_avrcp_tx[2][3]==0x03&&mock_avrcp_tx[2][9]==0x31&&mock_avrcp_tx[2][13]==AVRCP_EVT_TRACK);
 assert(avrcp_notify_state[AVRCP_EVT_TRACK]==1);
 /* PLAYBACK_STATUS_CHANGED updates playing flag, requests status, and re-arms playback notify. */
 mock_avrcp_tx_n=0;meta_dirty=0;
 u8 changed_pb[]={(u8)((tl_pb<<4)|2),0x11,0x0e,0x0d,0x48,0,0,0x19,0x58,0x31,0,0,2,AVRCP_EVT_PLAYBACK,1};
 avrcp_parse(changed_pb,sizeof(changed_pb));
 assert(meta_playing&&meta_dirty&&mock_avrcp_tx_n==2);
 assert(mock_avrcp_tx[0][9]==0x30&&mock_avrcp_tx[1][3]==0x03&&mock_avrcp_tx[1][9]==0x31&&mock_avrcp_tx[1][13]==AVRCP_EVT_PLAYBACK);
 /* REJECTED / NOT_IMPLEMENTED marks event unsupported using transaction label and suppresses retry spam. */
 u8 tl_pb2=(u8)(mock_avrcp_tx[1][0]>>4);
 mock_avrcp_tx_n=0;
 u8 rejected_pb[]={(u8)((tl_pb2<<4)|2),0x11,0x0e,0x0a,0x48,0,0,0x19,0x58,0x31,0,0,1,0x01};
 avrcp_parse(rejected_pb,sizeof(rejected_pb));
 assert(avrcp_notify_state[AVRCP_EVT_PLAYBACK]==3);
 avrcp_register_notify(AVRCP_EVT_PLAYBACK);assert(mock_avrcp_tx_n==0);
 /* REJECTED status response does not clobber valid metadata. */
 meta_dur=210;meta_pos=42;meta_playing=1;
 u8 rejected_status[]={2,0x11,0x0e,0x0a,0x48,0,0,0x19,0x58,0x30,0,0,1,0x00};
 avrcp_parse(rejected_status,sizeof(rejected_status));
 assert(meta_dur==210&&meta_pos==42&&meta_playing==1);
 /* Closing AVRCP resets notification state so reconnects re-negotiate cleanly. */
 avrcp_close();
 assert(avrcp_notify_state[AVRCP_EVT_PLAYBACK]==0&&avrcp_notify_state[AVRCP_EVT_TRACK]==0);
}
static void shutdown_checks(void){
 reset(44100);mock_shutdown=0;assert(!shutdown_requested());
 u8 p[2048];int n=packet(p,5);pump(p,n,16,0);
 assert(sndfd>=0&&mock_running);
 listenfd=40;ctrllistenfd=41;avr_sdpfd=42;hcifd=43;sigfd=44;mediafd=45;avrcpfd=46;
 mock_shutdown=1;assert(shutdown_requested());
 unsigned closes_before=mock_closes;
 audio_shutdown_cleanup();
 assert(sndfd<0&&!mock_running&&mock_closes==closes_before+1);
 assert(listenfd<0&&ctrllistenfd<0&&avr_sdpfd<0&&hcifd<0&&sigfd<0&&mediafd<0&&avrcpfd<0);
 mock_shutdown=0;
}
static void feed_avrcp_meta(const char*title,const char*artist,const char*album){
 u8 meta[384]={2,0x11,0x0e,0x0c,0x48,0,0,0x19,0x58,0x20};int off=14;meta[13]=3;
 const char*values[]={title,artist,album};
 const unsigned ids[]={1,2,3};
 for(int i=0;i<3;i++){unsigned len=(unsigned)strlen(values[i]);put_be32(meta+off,ids[i]);meta[off+4]=0;meta[off+5]=106;meta[off+6]=(u8)(len>>8);meta[off+7]=(u8)len;memcpy(meta+off+8,values[i],len);off+=8+(int)len;}
 meta[11]=(u8)((off-13)>>8);meta[12]=(u8)(off-13);avrcp_parse(meta,off);
}
static void clp3_signed(char*out,unsigned cap,const char*body){
 u16 crc=crc16_ccitt_text(body,(u32)strlen(body));
 snprintf(out,cap,"%s:%04X",body,crc);
}
static void clp3_link_checks(void){
 reset(44100);avrcpfd=30;avrcp_state=2;mock_avrcp_tx_n=0;
 /* Suppress ClioPlay Link fallback title while silent transport activates. */
 feed_avrcp_meta("ClioPlay Link","","");
 assert(meta_link_stream);
 feed_avrcp_meta("","","");assert(meta_link_stream);
 feed_avrcp_meta("Regular music","Artist","");assert(!meta_link_stream);
 feed_avrcp_meta("ClioPlay Link","","");
 assert(meta_title[0]==0&&meta_album[0]==0);
 /* Establish real music playing prior to CLP3 transfer for smart resume. */
 meta_playing=1;feed_avrcp_meta("Midnight City","M83","Hurry Up");
 assert(real_media_was_playing&&!nav_resume_music);
 /* Atomic trip stop 0 of 3 with instant ACK + chime kind=3. */
 char pkt[128];clp3_signed(pkt,sizeof(pkt),"CLP3:T:0:3:2A:5497032:-160208:0101");
 feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");
 assert(nav_ack_pending&&nav_ack_seq==0x0101&&nav_resume_music);
 assert(strstr(mock_nav,"VER=3\n")&&strstr(mock_nav,"ACTION=T\n")&&strstr(mock_nav,"A=0\n")&&strstr(mock_nav,"B=3\n")&&strstr(mock_nav,"C=42\n"));
 snprintf(mock_nav_ack,sizeof(mock_nav_ack),"SEQ=%u\nRES=OK\nCHIME=3\n",0x0101u);
 mock_now+=50;nav_ack_service(mock_now);
 assert(!nav_ack_pending&&mock_avrcp_tx_n==2);
 assert(mock_avrcp_tx[0][5]==0x7c&&mock_avrcp_tx[0][6]==0x4b&&mock_avrcp_tx[1][6]==(0x4b|0x80));
 assert(camera_chime.kind==3u&&chime_active(&camera_chime));
 /* Legacy peer gets at most two spaced compatibility replays. */
 mock_avrcp_tx_n=0;feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");assert(!mock_avrcp_tx_n);
 mock_now+=400;feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");assert(mock_avrcp_tx_n==2&&mock_avrcp_tx[0][6]==0x4b);
 mock_now+=400;feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");assert(mock_avrcp_tx_n==4);
 mock_now+=400;feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");assert(mock_avrcp_tx_n==4);
 /* Explicit neutral fence arms one replay, never repeated by polling. */
 mock_avrcp_tx_n=0;feed_avrcp_meta("ClioPlay Link","CLP-ACK-FENCE","");
 assert(nav_fenced&&!nav_replay_armed);u32 fence_deadline=nav_fence_until;
 mock_now+=200;feed_avrcp_meta("ClioPlay Link","CLP-ACK-FENCE","");assert(nav_fence_until==fence_deadline);
 feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");assert(!mock_avrcp_tx_n);
 feed_avrcp_meta("ClioPlay Link","CLP-ACK-RETRY:0102","");assert(!nav_replay_armed);
 feed_avrcp_meta("ClioPlay Link","CLP-ACK-RETRY:0101","");assert(nav_replay_armed);
 feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");assert(mock_avrcp_tx_n==2&&!nav_replay_armed);
 for(int k=0;k<20;k++){mock_now+=200;feed_avrcp_meta(pkt,"Tesco Extra","CLIOPLAY-NAV");}assert(mock_avrcp_tx_n==2);
 /* Same sequence but changed payload is not a replay. */
 feed_avrcp_meta(pkt,"Different name","CLIOPLAY-NAV");assert(mock_avrcp_tx_n==2);
 /* Restore legacy state for the existing independent music tests below. */
 feed_avrcp_meta("ClioPlay Link","","");assert(!nav_fenced);
 /* NACK returns 0x4c PREV pass-through. */
 mock_avrcp_tx_n=0;clp3_signed(pkt,sizeof(pkt),"CLP3:N:5150740:-12780:0102");
 feed_avrcp_meta(pkt,"Outside Map","CLIOPLAY-NAV");
 assert(nav_ack_pending&&nav_ack_seq==0x0102);
 /* Different sequence cannot overwrite the one-slot mailbox while pending. */
 char other[128];clp3_signed(other,sizeof(other),"CLP3:N:5150741:-12780:0103");
 feed_avrcp_meta(other,"Other","CLIOPLAY-NAV");assert(nav_ack_pending&&nav_ack_seq==0x0102&&strstr(mock_nav,"SEQ=258\n"));
 snprintf(mock_nav_ack,sizeof(mock_nav_ack),"SEQ=%u\nRES=NACK\nCHIME=0\n",0x0102u);
 mock_now+=40;nav_ack_service(mock_now);
 assert(!nav_ack_pending&&mock_avrcp_tx_n==2&&mock_avrcp_tx[0][6]==0x4c&&mock_avrcp_tx[1][6]==(0x4c|0x80));
 /* Parse every remaining CLP3 packet kind: F, P, C(X/K/T), Q(S/A/D), H. */
 struct NavPacket np;
 char extended[193];
 clp3_signed(extended,sizeof(extended),"CLP3:A:020007000000FFFFFFFFA30867195CAEA3088B096880906383088308FFFF5EE7CA19FFFFFF8EDAFCD77C821CD7BFEF5665784C5ABEBCA6559E50E183EBA3082B2AF243574C42004C1A4A2B36FBE8F4:0103");
 assert(nav_packet_parse_ex(extended,&np)&&np.action=='A'&&streq(np.hex,"020007000000FFFFFFFFA30867195CAEA3088B096880906383088308FFFF5EE7CA19FFFFFF8EDAFCD77C821CD7BFEF5665784C5ABEBCA6559E50E183EBA3082B2AF243574C42004C1A4A2B36FBE8F4"));
 clp3_signed(pkt,sizeof(pkt),"CLP3:F:1:5497032:-160208:0103");
 assert(nav_packet_parse_ex(pkt,&np)&&np.ver==3&&np.action=='F'&&np.a==1);
 clp3_signed(pkt,sizeof(pkt),"CLP3:P:013209030200A40174043C00:0104");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='P'&&streq(np.hex,"013209030200A40174043C00"));
 clp3_signed(pkt,sizeof(pkt),"CLP3:P:013209030200A40174043C00295A23142868017B40750000:0104");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='P'&&streq(np.hex,"013209030200A40174043C00295A23142868017B40750000"));
 clp3_signed(pkt,sizeof(pkt),"CLP3:P:013209030200A40174043C00295A23142868017B407500:0104");
 assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:C:X:0105");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='C'&&np.sub=='X');
 clp3_signed(pkt,sizeof(pkt),"CLP3:C:K:0106");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='C'&&np.sub=='K');
 clp3_signed(pkt,sizeof(pkt),"CLP3:C:T:69F01234:60:0107");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='C'&&np.sub=='T'&&np.a==0x69f01234u&&np.b==60);
 clp3_signed(pkt,sizeof(pkt),"CLP3:Q:S:0108");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='Q'&&np.sub=='S');
 clp3_signed(pkt,sizeof(pkt),"CLP3:Q:A:3:0109");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='Q'&&np.sub=='A'&&np.a==3);
 clp3_signed(pkt,sizeof(pkt),"CLP3:Q:D:010A");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='Q'&&np.sub=='D');
 clp3_signed(pkt,sizeof(pkt),"CLP3:H:3:010B");
 assert(nav_packet_parse_ex(pkt,&np)&&np.action=='H'&&np.a==3);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Q2:1:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='Q'&&np.a==1);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Q2:0:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='Q'&&np.a==0);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Q2:2:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:S2:3:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='S'&&np.a==3);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:S2:4:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:H2:00000001:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='H'&&np.a==1);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:H2:00000000:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Y2:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='Y'&&nav_ack_window(&np)==8000u);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Y2:1:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:L2:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='L'&&nav_ack_window(&np)==8000u);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:L3:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:L2:1:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Y3:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:Z2:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='Z');
 /* Retired WFC1/WFC2 wire commands are rejected; shared T2 remains. */
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:P:2:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:P:1:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:T2:6b49d200:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='T'&&np.a==1800000000u);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:B2:ABCD:108:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:R2:ABCD:108:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:D2:ABCD:1:-_8:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:D2:ABCD:25:AA:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:D2:ABCD:0:A=:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:I2:deadbeef:200:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:X2:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:E2:ABCD:010B");assert(!nav_packet_parse_ex(pkt,&np));
 /* H2 commands retain case-sensitive Base64 and distinct internal subcommands. */
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:P:3:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='P'&&np.a==3);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:B3:ABCD:108:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='b'&&np.a==0xABCD&&np.c==108);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:R3:ABCD:108:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='r');
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:D3:ABCD:1:-_8:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='d'&&streq(np.hex,"-_8"));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:I3:deadbeef:200:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='i'&&np.a==0xdeadbeefu);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:X3:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='x');
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:T3:6b49d200:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:E3:ABCD:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='e');
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:U3:ABCD:108:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='u'&&np.a==0xABCD&&np.c==108);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:K3:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='k');
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:J3:ABCD:deadbeef:010B");assert(nav_packet_parse_ex(pkt,&np)&&np.sub=='j'&&np.a==0xABCD&&np.c==0xdeadbeefu);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:K2:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:D3:ABCD:25:AA:010B");assert(!nav_packet_parse_ex(pkt,&np));
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:D3:ABCD:0:A=:010B");assert(!nav_packet_parse_ex(pkt,&np));
 /* Bad CRC must be rejected. */
 pkt[strlen(pkt)-1]^=1;
 assert(!nav_packet_parse_ex(pkt,&np));
 /* Smart Music Resume fires 0x44 PLAY once silent transfer finishes and settles. */
 mock_avrcp_tx_n=0;av_started=0;meta_playing=0;
 mock_now+=950;nav_ack_service(mock_now);
 assert(mock_avrcp_tx_n==2&&mock_avrcp_tx[0][6]==0x44&&mock_avrcp_tx[1][6]==(0x44|0x80)&&!nav_resume_music);
 /* Weather bursts have their own fast poll and defer music resume. */
 real_media_was_playing=1;real_media_playing_at=mock_now;mock_avrcp_tx_n=0;
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:P:3:0140");feed_avrcp_meta(pkt,"Forecast","CLIOPLAY-NAV");
 assert(nav_weather_active&&nav_ack_pending&&nav_resume_music);
 snprintf(mock_nav_ack,sizeof(mock_nav_ack),"SEQ=%u\nRES=OK\nCHIME=0\n",0x0140u);mock_now+=40;nav_ack_service(mock_now);
 mock_now+=950;nav_ack_service(mock_now);assert(nav_weather_active&&nav_resume_music&&mock_avrcp_tx_n==2);
 clp3_signed(pkt,sizeof(pkt),"CLP3:V:E3:0001:0141");feed_avrcp_meta(pkt,"Forecast","CLIOPLAY-NAV");
 assert(!nav_weather_active&&nav_ack_pending&&nav_ack_deadline==mock_now+8000u);
 snprintf(mock_nav_ack,sizeof(mock_nav_ack),"SEQ=%u\nRES=OK\nCHIME=0\n",0x0141u);mock_now+=40;nav_ack_service(mock_now);
 mock_now+=950;nav_ack_service(mock_now);assert(!nav_resume_music&&!nav_weather_active);
 /* Active QR sync (Q:S / Q:A) enables fast metadata polling and defers Smart Music Resume until Q:D. */
 meta_playing=1;feed_avrcp_meta("Midnight City","M83","Hurry Up");
 assert(real_media_was_playing&&!nav_qr_active);
 clp3_signed(pkt,sizeof(pkt),"CLP3:Q:S:010D");
 feed_avrcp_meta(pkt,"QR Sync","CLIOPLAY-NAV");
 assert(nav_qr_active&&!nav_resume_music);
 snprintf(mock_nav_ack,sizeof(mock_nav_ack),"SEQ=%u\nRES=OK\nCHIME=0\n",0x010Du);
 mock_now+=40;nav_ack_service(mock_now);
 mock_avrcp_tx_n=0;av_started=0;meta_playing=0;
 mock_now+=1200;nav_ack_service(mock_now);
 assert(mock_avrcp_tx_n==0&&nav_qr_active); /* Must NOT fire PLAY during active QR scan! */
 clp3_signed(pkt,sizeof(pkt),"CLP3:Q:D:010E");
 feed_avrcp_meta(pkt,"QR Done","CLIOPLAY-NAV");
 assert(!nav_qr_active&&nav_resume_music);
 snprintf(mock_nav_ack,sizeof(mock_nav_ack),"SEQ=%u\nRES=OK\nCHIME=3\n",0x010Eu);
 mock_now+=40;nav_ack_service(mock_now);
 mock_avrcp_tx_n=0;av_started=0;meta_playing=0;
 mock_now+=950;nav_ack_service(mock_now);
 assert(mock_avrcp_tx_n==2&&mock_avrcp_tx[0][6]==0x44&&!nav_resume_music);
 /* Legacy CLP2 must never arm AVRCP ACK. */
 mock_avrcp_tx_n=0;clp3_signed(pkt,sizeof(pkt),"CLP2:N:5497032:-160208:010C");
 feed_avrcp_meta(pkt,"Legacy Send","CLIOPLAY-NAV");
 assert(!nav_ack_pending&&mock_avrcp_tx_n==0);
}
static void call_discovery_checks(void){
 u8 response[sizeof(gateway)];memcpy(response,gateway,sizeof(response));
 assert(hf_channel(response,sizeof(response))==12);
 assert(!hf_channel(response,sizeof(response)-1));
 response[27]=31;assert(!hf_channel(response,sizeof(response)));
 response[27]=3;response[28]=1;assert(!hf_channel(response,sizeof(response)));
 gateway_test=1;hf_reset(CALL_CONNECT,100);
 assert(hf_connect(0,100)&&hf_step(150)&&!memcmp(hf_tx,hf_query,sizeof(hf_query)));
 assert(hf_step(200)&&hf_step(250)&&!strcmp(hf_tx,"AT+BRSF=4\r"));
 hf_rx="+BRSF: 0\rOK\r";assert(hf_step(300)&&!strcmp(hf_tx,"AT+CIND=?\r"));
 hf_rx="+CIND: (\"call\",(0,1)),(\"callsetup\",(0-3))\rOK\r";
 assert(hf_step(350)&&!strcmp(hf_tx,"AT+CIND?\r"));
 hf_rx="+CIND: 0,0\rOK\r";assert(hf_step(400)&&!strcmp(hf_tx,"AT+CMER=3,0,0,1\r"));
 hf_rx="OK\r";assert(hf_step(450)&&!strcmp(hf_tx,"AT+CLIP=1\r"));
 hf_rx="OK\rRING\r";assert(hf_step(500)&&hf.status.state==CALL_RING);
 hf_rx="+CIEV: 1,1\r+CIEV: 2,0\r";assert(hf_step(520)&&hf.status.state==CALL_ACTIVE);
 int saved_fd=hcifd,valid=live_peer_valid;hcifd=92;live_peer_valid=1;memcpy(hf_peer,live_peer,6);
 mock_releases=0;struct HfLinks list={0};assert(sizeof(list)==sizeof(mock_links));list.count=3;
 for(int i=0;i<3;i++){list.links[i].state=1;memcpy(list.links[i].addr,hf_peer,6);}
 list.links[0].type=1;list.links[1].addr[0]^=1;list.links[2].state=0;
 memcpy(mock_links,&list,sizeof(list));hf_phone_audio();assert(!mock_releases);
 list.links[2].state=1;list.links[2].handle=0x123;
 for(int type=0;type<=2;type+=2){
  list.links[2].type=type;memcpy(mock_links,&list,sizeof(list));
  struct CallRequest r={520,hf.status.token-1,CALL_RELEASE,{0}};
  memcpy(mock_request,&r,sizeof(r));mock_request_len=sizeof(r);
  assert(hf_step(525)&&!mock_request_len&&mock_releases==type/2);
  r.token++;memcpy(mock_request,&r,sizeof(r));mock_request_len=sizeof(r);
  assert(hf_step(530)&&!mock_request_len&&hf.status.state==CALL_ACTIVE&&hf_fd==91);
  assert(mock_releases==1+type/2&&!memcmp(mock_disconnect,(u8[]){1,6,4,3,35,1,19},7));
 }
 hcifd=saved_fd;live_peer_valid=valid;
 hf_rx="+CIEV: 1,0\r";assert(hf_step(540)&&hf.status.state==CALL_IDLE&&hf_fd==91);
 hf_reset(CALL_OFF,600);gateway_test=0;
}
static int mock_pb_reply(int code,const char*body,u32 now){
 int n=strlen(body);
 unsigned char frame[512]={code,0,n+6,code==0x90?0x48:0x49,0,n+3};
 assert(n<=506);frame[1]=(n+6)>>8;frame[4]=(n+3)>>8;memcpy(frame+6,body,n);
 pb_rx=frame;pb_left=n+6;int status=PB_BUSY;
 while(pb_left&&status==PB_BUSY)status=pb_step(now);
 return status;
}
static void phonebook_checks(void){
 gateway_test=1;pb_close();pb.phase=PB_SDP_OPEN;pb.started=pb.progress=100;
 assert(profile_connect(&pb_fd,0,live_peer));
 hold_socket=1;assert(pb_step(100)==PB_BUSY&&pb.phase==PB_SDP_OPEN);hold_socket=0;
 assert(pb_step(101)==PB_BUSY);
 assert((u8)hf_tx[9]==0x2f&&pb_step(110)==PB_BUSY&&pb_step(120)==PB_BUSY);
 assert((u8)hf_tx[0]==0x80&&hf_tx[2]==26&&hf_tx[10]==0x79);
 const u8 reply[]={0xa0,0,12,0x10,0,0x10,0,0xcb,0,0,0,42};
 pb_rx=reply;pb_left=sizeof(reply);while(pb_left)assert(pb_step(130)==PB_BUSY);
 assert(pb.phase==PB_GET&&(u8)hf_tx[0]==0x83&&(u8)hf_tx[3]==0xcb&&hf_tx[7]==42);
 assert(!memcmp(hf_tx+11,"\0t\0e\0l\0e\0c\0o\0m\0/\0p\0b",20));
 assert(mock_pb_reply(0x90,"BEGIN:VCARD\r\nFN:Zoë \r\n Example\r\nitem1.TEL;TYPE=CELL:+44 (7700) 90",140)==PB_BUSY);
 assert(hf_tx[2]==8&&hf_tx[7]==42&&!pb_status.book_id);
 assert(mock_pb_reply(0xa0,"0123\r\nTEL:+447700900123\r\nTEL:12345;ATA\r\nTEL:0123456\r\nEND:VCARD\r\n",150)==PB_READY);
 assert(pb_status.book_id==150&&pb.data.count==2&&!strcmp(pb.data.row[0].name,"Zoë Example"));
 assert(!strcmp(pb.data.row[0].number,"+447700900123")&&!strcmp(pb.data.row[1].number,"0123456"));
 pb.history=1;pb.data.count=0;pb.offset=0;assert(pb_get(1));
 assert(!memcmp(hf_tx+27,"\0c\0c\0h",6));
 assert(mock_pb_reply(0xa0,"BEGIN:VCARD\nN:Family;Given;;;\nX-IRMC-CALL-DATETIME;TYPE=MISSED:20261215T120500\nTEL:123456\nEND:VCARD\n",160)==PB_READY);
 assert(pb.data.row[0].kind==PB_MISSED&&!strcmp(pb.data.row[0].time,"12-15 12:05"));
 assert(pb_status.log_id==160&&!strcmp(pb.data.row[0].name,"Family Given"));
 assert(mock_pb_reply(0xc3,"",170)==PB_DENIED);
 assert(mock_pb_reply(0xa0,"BEGIN:VCARD\nFN:Incomplete",180)==PB_ERROR);
 assert(pb_status.book_id==150&&pb_status.log_id==160);
 assert(pb_step(50000)==PB_ERROR);
 /* Preserve duplicates at minute resolution and stop at the exact
  * old sequence. A repeated probe must not republish the log. */
 pb_close();pb.history=1;pb.phase=PB_GET;pb.started=pb.progress=200;
 pb_fd=91;assert(pb_get(1)&&pb.page==PB_PROBE);
 #define RECORD(t) "BEGIN:VCARD\nFN:Ana\nX-IRMC-CALL-DATETIME;TYPE=MISSED:20261215T1205" t "\nTEL:123456\nEND:VCARD\n"
 #define FOUR RECORD("44") RECORD("33") RECORD("22") RECORD("11")
 assert(mock_pb_reply(0xa0,FOUR,210)==PB_BUSY&&pb.offset==4);
 assert(mock_pb_reply(0xa0,RECORD("00"),220)==PB_READY&&pb_log.count==5);
 pb_close();pb.history=1;pb.phase=PB_GET;pb.started=pb.progress=230;pb_fd=91;
 assert(pb_get(1)&&mock_pb_reply(0xa0,FOUR,240)==PB_READY);
 assert(pb_status.log_id==220&&pb.data.count==5);
 pb_close();pb.history=1;pb.phase=PB_GET;pb.started=pb.progress=250;pb_fd=91;
 assert(pb_get(1)&&mock_pb_reply(0xa0,RECORD("55") RECORD("44") RECORD("33") RECORD("22"),260)==PB_READY);
 assert(pb_status.log_id==260&&pb_log.count==6&&!strcmp(pb_log.stamp[5],"20261215T120500"));
 pb_clear();assert(!pb_log.count&&!pb_status.log_id);
 #undef FOUR
 #undef RECORD
 pb_rx=0;pb_close();gateway_test=0;
}
static void phone_profile_checks(void){
 for(int trial=0;trial<7;trial++){
  fail_alc=trial==6;
  reset(trial==5?22050:44100);voice_fd=97;voice_has_previous=voice_phase=0;
  voice_blocked=rca_disabled=rca_live_at=0;
  tx_samples=tx_peak=adc_released=0;duplex_fail=trial==2;tx_err=trial==3?-90:trial==4?-11:0;
  for(int j=0;j<32768;j++)mock_adc[j]=(j%2==trial%2)?((j/2)%100<50?700:-700):0;
  hf.status.state=CALL_RING;
  for(int i=0;i<100;i++){mock_now+=3;voice_read();}
  assert(snd_started&&!rca_configured&&!tx_samples);
  hf.status.state=CALL_ACTIVE;
  for(int i=0;i<650;i++){
   mock_now+=3;voice_read();
   assert(voice_fd==97&&snd_started&&mock_running&&!voice_blocked);
   if(i<250)assert(!rca_attempt&&!tx_samples);
  }
  if(trial<2)assert(codec_regs[17]==489);
  if(trial<2)assert(tx_peak>1000&&tx_samples>8000&&rca_attempt);
  else assert(!tx_samples&&rca_disabled&&!rca_ring);
  assert(mock_starts==1);
  if(trial<2){
   /* Reproduce two gaps from the road test, then a full ring wrap.
    * ADC packets must continue during every DAC prefill. */
   for(int j=0;j<3;j++){
    int before=tx_samples;unsigned underruns=snd_underruns;
    mock_now+=j==2?410:180;voice_read();
    assert(!snd_started&&snd_underruns==underruns+1);
    assert(rca_attempt&&!rca_disabled&&!adc_released&&tx_samples==before+24);
    tx_peak=0;
    for(int k=0;k<120;k++){mock_now+=3;voice_read();}
    assert(snd_started&&tx_peak>1000&&tx_samples==before+121*24);
   }
   /* Downlink jitter, duplicate wakes and transient send backpressure. */
   int sent_before=tx_samples;
   u32 lost=uplink.fade;
   for(int j=1;j<=48;j++){
    mock_now++;
    tx_err=j==6?-11:0;
    voice_deadline(mock_now,100);
    if(j%12==0){voice_read();voice_read();}
   }
   assert(tx_samples==sent_before+16*24&&uplink.waits==1&&uplink.fade==lost);
   capture_restarts=0;freeze_adc=1;
   for(int k=0;k<125;k++){mock_now+=3;voice_read();}
   assert(snd_started&&!rca_attempt&&!rca_disabled&&capture_restarts==1);
   freeze_adc=0;tx_peak=0;
   for(int k=0;k<400;k++){mock_now+=3;voice_read();}
   assert(snd_started&&rca_attempt&&!rca_disabled&&tx_peak>1000);
  }
  int sent=tx_samples;hf.status.state=CALL_IDLE;mock_now+=3;voice_read();assert(sent==tx_samples);
  voice_release();assert(voice_fd<0&&sndfd<0&&voice_blocked&&!mic.count&&!rca_ring);
 }
 assert(codec_regs[17]==123&&codec_regs[18]==0&&codec_regs[19]==50);
 assert(codec_regs[0]==128&&codec_regs[1]==384);
 fail_alc=0;tx_err=duplex_fail=0;memzero(&hf,sizeof(hf));
 gateway_test=1;connect_result=-11;
 mas.fd=90;msg_phase=MSG_DISCOVER;msg_progress=100;
 assert(mas_step(101)&&msg_phase==MSG_LOOKUP&&(u8)hf_tx[9]==0x32);
 assert(mas_step(102)&&msg_phase==MSG_OPEN&&mas.fd==91);
 assert(mas_step(103)&&msg_phase==MSG_CONNECT&&(u8)hf_tx[13]==0x40);
 const u8 reply[]={160,0,12,16,0,8,0,0xcb,0,0,0,7};
 pb_rx=reply;pb_left=sizeof(reply);
 for(int i=0;i<4&&msg_phase==MSG_CONNECT;i++)assert(mas_step(104+i));
 assert(msg_phase==MSG_REGISTER&&(u8)hf_tx[0]==130&&hf_tx[7]==7);
 assert(!strcmp(hf_tx+11,"x-bt/MAP-NotificationRegistration"));
 const u8 registered[]={160,0,3};pb_rx=registered;pb_left=3;
 assert(mas_step(110)&&msg_phase==MSG_READY);pb_rx=0;
 mns.fd=91;
 u8 connect[26]={128,0,26,16,0,8,0,70,0,19};memcpy(connect+10,mns_target,16);
 connect[13]^=1;assert(!msg_report(connect,26,10));connect[13]^=1;
 assert(msg_report(connect,26,10)&&msg_connected&&(u8)hf_tx[0]==160);
 u8 put[128]={2,0,0,72,0,0};
 const char*parts[]={"<MAP-event-report><event type=\"New","Message\"/></MAP-event-report>"};
 for(int i=0;i<2;i++){
  put[0]=i?130:2;put[2]=6+strlen(parts[i]);put[5]=put[2]-3;memcpy(put+6,parts[i],strlen(parts[i]));
  assert(msg_report(put,put[2],33)&&msg_next(33));assert(msg_status.event==(i?33:0));
 }
 put[5]++;assert(!msg_report(put,put[2],34));
 char event[]="<event type='NewMessage' handle='1234ABCD' />";
 msg_event(event);assert(msg_next(600)&&msg_phase==MSG_GET);
 assert((u8)hf_tx[0]==0x83&&(u8)hf_tx[3]==0xcb&&hf_tx[7]==7&&hf_tx[8]==1);
 const char*body[]={"BEGIN:BMSG\r\nBEGIN:VCARD\r\nFN:Alex\r\nTEL:0123456\r\nEND:VCARD\r\nBEGIN:BENV\r\nBEGIN:VCARD\r\nFN:Recipient\r\nEND:VCARD\r\nBEGIN:BBODY\r\nBEGIN:MSG\r\nH","éllo\r\nthere\r\nEND:MSG\r\nEND:BBODY\r\nEND:BENV\r\nEND:BMSG"};
 for(int i=0;i<2;i++){
  int n=6+strlen(body[i]);u8*b=mas.packet;
  b[0]=i?160:144;b[1]=b[4]=0;b[2]=n;b[3]=i?73:72;b[5]=n-3;
  memcpy(b+6,body[i],n-6);assert(msg_response(n,610+i));
 }
 assert(msg_phase==MSG_READY&&streq(msg_status.sender,"Alex")&&streq(msg_status.number,"0123456")&&streq(msg_status.text,"Héllo there"));
 char rich[]="<event type='NewMessage' sender_name='Sam &amp; Jo' subject='How are you?' />";
 msg_event(rich);assert(msg_next(1200)&&streq(msg_status.sender,"Sam & Jo")&&streq(msg_status.text,"How are you?"));
 char denied[]="<event type='NewMessage' handle='42'/>";
 msg_event(denied);assert(msg_next(1800)&&msg_phase==MSG_GET);
 mas.packet[0]=0xc3;assert(msg_response(3,1810)&&!msg_status.sender[0]&&!msg_status.text[0]);
 messages_stop();assert(!msg_connected&&!msg_status.event);
 gateway_test=0;mock_rate_cap=44100;mock_logs=0;
 char payload[180],pkt[200];struct NavPacket np;
 strcpy(payload,"CLP3:A:");memset(payload+7,'A',166);strcpy(payload+173,":0011");
 clp3_signed(pkt,sizeof(pkt),payload);assert(nav_packet_parse_ex(pkt,&np)&&strlen(np.hex)==166);
 assert(nav_packet_parse_ex("CLP3:A:BAAHAAAA_____6MIZxlcrqMIiwlogJBjgwiDCP__XufKGf___47a_Nd8gv__v-9WZXhMWr68plWeUOGD66MIKyryQ1dMQgBMGkorNvvo9Pp6v6MfAACj8E8A-A:0001:7DEB",&np)&&!strcmp(np.hex,"BAAHAAAA_____6MIZxlcrqMIiwlogJBjgwiDCP__XufKGf___47a_Nd8gv__v-9WZXhMWr68plWeUOGD66MIKyryQ1dMQgBMGkorNvvo9Pp6v6MfAACj8E8A-A"));
}
static void check_voice_queue(void){
 for(int drift=-1;drift<=1;drift++){
  memzero(&mic,sizeof(mic));struct VoiceCursor q={0};
  u32 missing=0;
  for(int k=0;k<20000;k++){
   /* 3 ms SCO, ADC in jittery bursts, up to 1000 ppm mismatch. */
   int n=(k%4==0?96:0)+((k+1)*24/1000-k*24/1000)*drift;
   if(!k)n+=256;
   if(n<0){mic.tail--;mic.count--;}
   for(int j=0;j<n;j++){mic.fifo[mic.tail++&(RCA_FIFO-1)]=1000;mic.count++;}
   s16 out[24];
   mic.count=voice_render(&q,out,24,&missing,0);
   assert(mic.count<512&&!missing);
   if(k>4)assert(out[23]==1000);
  }
  assert(mic.count>100&&mic.count<400);
  s16 end[24];mic.count=0;
  voice_render(&q,end,24,&missing,0);
  assert(missing==24&&end[0]>end[23]&&end[23]>0);
 }
 memzero(&mic,sizeof(mic));
}
static void check_voice_dsp(void){
 check_voice_queue();
 echo_work=0;
 for(int i=0;i<8000;i++){
  int ref=i<4000?-1:48;
  assert(speech_cancel(1234,ref)==1234);
 }
 assert(!echo_work);
 memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));
 static int a[48000];unsigned r=1;double raw=0,err=0,near=0,both=0;
 for(int i=0;i<48000;i++){
  r=r*1664525u+1013904223u;
  a[i]=((int)(r>>16)-32768)/4;
  int echo=i<500?0:a[i-180]/3+a[i-260]/8-a[i-480]/12;
  int local=i<32000?0:(i%36<18?3200:-3200);
  int z=speech_cancel(echo+local,a[i]);
  if(i>=24000&&i<32000){raw+=echo*echo;err+=z*z;}
  if(i>=40000){near+=local*local;both+=(double)z*local;}
 }
 assert(err*10<raw&&both>near*.85&&both<near*1.15);
 memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));mic_echo=0;
 assert(speech_cancel(700,900)==700);
 mic_mode=1;mic_noise=1;
 for(int i=0;i<8000;i++)speech_process(90,0);
 assert(speech_abs(speech_process(90,0))<50);
 mic_noise=0;
 for(int i=0;i<8000;i++)speech_process(500,0);
 assert(speech_process(500,0)==500);
 mic_mode=5;
 for(int i=0;i<8000;i++)speech_process(500,0);
 assert(speech_process(500,0)==8000);
 for(int k=0;k<400;k++){
  int level=speech_abs(speech_process(k&1?-65000:32767,0));
  assert(level<=24001&&level>9500);
 }
 for(int k=0;k<12000;k++)speech_process(500,0);
 assert(speech_process(500,0)==8000);
 mic_noise=1;memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));
 for(int k=0;k<8000;k++)speech_process(0,0);
 for(int k=0;k<100;k++)speech_process(14,0);
 assert(speech_process(14,0)>=200);
 for(int k=0;k<400;k++)speech_process(0,0);
 assert(speech_process(4,0)>=60);
 mic_mode=0;mic_echo=mic_noise=1;memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));
 for(int i=0;i<16000;i++)speech_process(500,0);
 assert(speech_process(500,0)>6000);
 memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));
}
/* Replay both one-minute Trial 6 schedules. The delayed case merges
 * two 10 ms wakes every 100 ms. Always measure the mock socket too. */
static void check_voice_schedule(void){
 reset(44100);voice_fd=97;hf.status.state=CALL_ACTIVE;
 for(int i=0;i<32768;i++)mock_adc[i]=i%100<50?700:-700;
 for(int i=0;i<700;i++){mock_now+=3;voice_read();}
 for(int delayed=0;delayed<=1;delayed++){
  u32 start=rca_packets,caught=uplink.caught;
  int sent=tx_samples;
  for(int i=0;i<600;i++){
   for(int k=0;k<10;k++){
    if(delayed&&k==9)continue;
    int merged=delayed&&k==8;
    mock_now+=merged?20:10;
    voice_deadline(mock_now,100);
    for(int l=0;l<(merged?6:3);l++)voice_read();
    assert(mic.count<384);
   }
  }
  assert(rca_packets-start==20000&&tx_samples-sent==480000);
  assert(!uplink.trim&&!uplink.fade&&!uplink.late&&!uplink.skipped);
  assert(uplink.caught>caught&&voice_rate()==8000);
 }
 /* Several bursts are required after an unusually late wake. */
 u32 before=rca_packets;
 mock_now+=96;
 for(int i=0;i<32;i++)voice_read();
 assert(rca_packets-before==32&&mic.count<384&&!uplink.trim&&!uplink.fade);
 voice_release();hf.status.state=CALL_IDLE;
}
int main(void){
 check_voice_dsp();
 check_voice_schedule();
 phone_profile_checks();
 const int results[]={-11,-114,-115,0};
 for(unsigned i=0;i<4;i++){
  connect_result=results[i];call_discovery_checks();phonebook_checks();assert(!mock_logs);pb_clear();
 }
 gateway_test=1;connect_result=-111;assert(!profile_connect(&pb_fd,0,live_peer));pb_close();
 connect_result=-11;mock_debug=1;
 phonebook_checks();assert(mock_logs>0);mock_debug=0;mock_logs=0;bluetooth_identity_checks();avrcp_notify_checks();clp3_link_checks();rate_checks();source_checks();idle_checks();cue_checks();copy_checks();shutdown_checks();snd_close();puts("Playback: three rates, gated decode/fresh resume, AVRCP notifications/CLP3 bidirectional ACK+NACK+resume, bounded idle drain, transport suspend, paused cues, cooperative shutdown cleanup and PCM copies passed.");return 0;}
