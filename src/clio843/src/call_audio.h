/* HFP advertises baseline CVSD only. The Linux SCO socket must deliver
 * signed little-endian 8 kHz PCM. RCA capture is opt-in per peer and active call. */
static int voice_listener=-1,voice_blocked,voice_in_call;
static int capture_restarts;
static u32 voice_last,voice_start,voice_phase;
static s16 voice_previous;
static int voice_has_previous;
static u8 voice_peer[6];
static void phone_close_fd(int*fd){if(*fd>=0)s_close(*fd);*fd=-1;}
static void voice_stop(void){
 if(voice_fd>=0){phone_close_fd(&voice_fd);snd_close();sbc_resume_reset=1;}
 phone_close_fd(&voice_listener);
}
static void voice_release(void){
 voice_blocked=1;
 if(voice_fd<0)hf_phone_audio();
 voice_stop();
}
struct VoiceAddress{u16 family;u8 addr[6];};
static void voice_service(u32 now){
 int state=hf.status.state;
 if(!live_peer_valid||!meta_connected||!addr_eq(voice_peer,live_peer)||state<CALL_IDLE){
  voice_stop();voice_blocked=voice_in_call=0;
  if(live_peer_valid)memcopy(voice_peer,live_peer,6);
 }
 if(state!=CALL_ACTIVE){
  if(rca_configured)rca_close();
  rca_live_at=0;
 }
 if(state==CALL_IDLE&&voice_in_call){voice_stop();voice_in_call=voice_blocked=0;}
 if(state>=CALL_RING)voice_in_call=1;
 char owner[18],connected[18];addr_text(live_peer,connected);
 if(!source_active||!live_peer_valid||!meta_connected||manual_block||updating||
    state<CALL_IDLE||voice_blocked||!call_read(VOICE_ENABLE,owner,18)||owner[17]||!streq(owner,connected)){
  voice_stop();return;
 }
 static u32 checked;
 if(!checked||now-checked>=250){
  u8 settings[3];checked=now;
  if(call_read(VOICE_DSP,settings,3)&&settings[0]<=5&&settings[1]<=1&&settings[2]<=1){
   if(mic_echo!=settings[1])memzero(&dsp,sizeof(dsp));
   mic_mode=settings[0];mic_echo=settings[1];mic_noise=settings[2];
  }
 }
 if(voice_fd>=0){
  /* A delayed route or transient radio failure must not disable the
   * listener for the rest of this call. Only Phone only does that. */
  if(now-voice_last>2000u||(state==CALL_IDLE&&now-voice_start>2000u)){
   bt_log_append("RCA7 SCO idle, rearm\n");voice_stop();
  }
  return;
 }
 if(voice_listener>=0)return;

 unsigned long sock[]={AF_BLUETOOTH,SOCK_SEQPACKET,2};
 int fd=s_socketcall(SC_SOCKET,sock);
 struct VoiceAddress sa={AF_BLUETOOTH,{0}};
 if(local_bdaddr_valid)memcopy(sa.addr,local_bdaddr,6);
 unsigned long bind[]={fd,(unsigned long)&sa,sizeof(sa)},listen[]={fd,1};
 if(fd<0||s_fcntl(fd,F_SETFL,O_NONBLOCK_)<0||s_socketcall(SC_BIND,bind)<0||s_socketcall(SC_LISTEN,listen)<0){
  phone_close_fd(&fd);voice_blocked=1;return;
 }
 voice_listener=fd;
}
static void voice_accept(u32 now){
 struct VoiceAddress sa={0};u32 len=sizeof(sa);
 unsigned long a[]={voice_listener,(unsigned long)&sa,(unsigned long)&len};
 int fd=s_socketcall(SC_ACCEPT,a);if(fd<0)return;
 if(len<sizeof(sa)||sa.family!=AF_BLUETOOTH||!live_peer_valid||
    !addr_eq(sa.addr,live_peer)||!addr_eq(sa.addr,voice_peer)||!bond_find(sa.addr,0,0)||
    s_fcntl(fd,F_SETFL,O_NONBLOCK_)<0){s_close(fd);return;}
 phone_close_fd(&voice_listener);voice_fd=fd;
 capture_restarts=rca_disabled=0;rca_live_at=rca_packets=0;
 bt_log_append("RCA7 SCO connected\n");
 voice_start=voice_last=now;voice_has_previous=voice_phase=0;snd_close();
}
/* Carry fractional sample position across packet boundaries. Do not carry queued music into voice playback. */
static int voice_pcm(const u8*b,int n,u32 now){
 if(n<=0||(n&1)||!snd_open())return 0;
 snd_feed_now=now;if(snd_started)snd_sample_playback();
 if(sndfd<0)return 0;
 u32 rate=snd_output_bps>>2,out[128];int used=0;
 if(snd_started&&snd_used>snd_output_bps/5u)return 1;
 /* Reserve one extra 1024-frame playback period when a late voice packet
  * leaves less than one DMA period buffered. No extra delay on stable links. */
 if(snd_started&&snd_used<audio_primary_frames(snd_div)*4u){
  static const u8 silence[4096]={0};
  if(!snd_push(silence,audio_primary_frames(snd_div)*4u))return 0;
 }
 for(int i=0;i<n;i+=2){
  s16 v=(s16)(b[i]|((u16)b[i+1]<<8));
  if(!voice_has_previous){voice_previous=v;voice_has_previous=1;}
  while(voice_phase<rate){
   int q=udiv32(voice_phase<<14,rate);
   s16 sample=voice_previous+(((int)v-voice_previous)*q>>14);
   if(chime_active(&camera_chime)){
    int gain,tone=chime_sample(&camera_chime,&gain);
    sample=(s16)chime_mix(sample,gain,tone);
   }
   out[used++]=pcm_word(sample,sample);
   if(used==128){if(!snd_push((const u8*)out,sizeof(out)))return 0;used=0;}
   voice_phase+=8000;
  }
  voice_phase-=rate;voice_previous=v;
 }
 return !used||snd_push((const u8*)out,used*4);
}
static void voice_uplink(const u8*b,int n,u32 now){
 if(rca_disabled||hf.status.state!=CALL_ACTIVE||(!snd_started&&!rca_attempt))return;
 if(!rca_live_at){rca_live_at=now;profile_trace("RCA7 DAC rate",snd_output_bps/4);return;}
 if(now-rca_live_at<800)return;
 if(!rca_attempt){
  if(snd_output_bps!=176400||!rca_codec()){
   bt_log_append("RCA7 unsupported capture format\n");rca_disabled=1;return;
  }
  if(!rca_alloc()||!rca_prepare()||!rca_start()){
   bt_log_append("RCA7 ADC startup failed, playback only\n");
   rca_close();rca_disabled=1;return;
  }
  bt_log_append("RCA7 ADC started\n");
 }
 int tx=rca_send(b,n,now);
 if(tx<0&&capture_restarts<2){
  /* Some drivers stop both handles when the primary stream resets. */
  capture_restarts++;rca_close();rca_live_at=now;
  bt_log_append("RCA7 capture stalled, restarting input\n");return;
 }
 if(tx<=0){
  rca_close();rca_disabled=1;
  bt_log_append("RCA7 microphone unavailable, playback only\n");
 }
}
/* The phone establishes the frame size. Once live, the monotonic
 * clock also wakes the uplink through short gaps in the downlink.
 * Never prolong capture through a lost route or inactive call. */
static int voice_deadline(u32 now,int wait){
 if(voice_fd<0||!rca_attempt||rca_disabled||!uplink.bytes||
    hf.status.state!=CALL_ACTIVE||now-voice_last>=60)return wait;
 if((s32)(now*8u-uplink.due)>=0)
  voice_uplink(0,(int)uplink.bytes,now);
 if(!uplink.bytes)return wait;
 int remaining=(s32)(uplink.due-now*8u);
 int ms=remaining>0?(remaining+7)/8:1;
 return ms<wait?ms:wait;
}
static void voice_read(void){
 for(int i=0;i<16;i++){
  u8 b[672];int n=s_read(voice_fd,b,sizeof(b));
  if(n==-11)return;
  if(n==-4)continue;
  if(n<=0){profile_trace("RCA7 SCO read closed",n);voice_stop();return;}
  voice_last=alert_now_ms();
  if(!voice_pcm(b,n,voice_last)){
   bt_log_append("RCA7 playback failed, retrying DAC\n");
   snd_close();rca_live_at=0;voice_has_previous=voice_phase=0;
   return;
  }
  voice_uplink(b,n,voice_last);
 }
}
