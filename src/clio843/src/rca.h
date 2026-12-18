/* Model 29 WM8971, following ap4 dup44. Never monitor the ADC locally.
 * One read-only record ring, one DAC ring. All microphone state is volatile. */
#include "voice_dsp.h"
#define RCA_SIZE 0x40045313u
/* Leave headroom for jitter without increasing the normal 32 ms delay.
 * Deadlines are in 8 kHz sample units, modulo 2^32. */
#define RCA_FIFO 2048u
#define RCA_MAX_DEBT 960u
#define RCA_CAPTURE_FRAMES 5292u
static int rca_disabled;
static u32 rca_live_at,rca_packets,rca_last_tx;
static int rca_peak;
static struct {
 u32 due,bytes,retry,fade,trim,waits,late,slow,max_ms,guard,miss;
 u32 start,sent,last,peak_delay,peak_queue,caught,skipped,live;
} uplink;
struct VoiceCursor {int phase,rate,prior,ramp,ready;};
static struct VoiceCursor cursor;
static void voice_metric(char*b,int n,const char*label,u32 value){
 append_str(b,n,label);append_uint(b,n,value);
}
/* Count only samples accepted by the local SCO socket. Include the
 * final packet duration. Scale both operands for long calls on ARM9. */
static u32 voice_rate(void){
 u32 ticks=(uplink.last-uplink.start)*8u+uplink.bytes/2;
 u32 sent=uplink.sent;
 if(!sent||!ticks)return 0;
 while(sent>536870u){sent>>=1;ticks>>=1;}
 return udiv32(sent*8000u,ticks);
}
static void voice_report(void){
 if(!uplink.bytes)return;
 char b[448]="RCA7";
 voice_metric(b,sizeof(b)," sent=",rca_packets);
 voice_metric(b,sizeof(b)," tx_sps=",voice_rate());
 voice_metric(b,sizeof(b)," tx_samples=",uplink.sent);
 voice_metric(b,sizeof(b)," tx_ms=",uplink.last-uplink.start);
 voice_metric(b,sizeof(b)," caught_up=",uplink.caught);
 voice_metric(b,sizeof(b)," max_late_samples=",uplink.peak_delay);
 voice_metric(b,sizeof(b)," peak_queue=",uplink.peak_queue);
 voice_metric(b,sizeof(b)," skipped_slots_samples=",uplink.skipped);
 voice_metric(b,sizeof(b)," concealed_samples=",uplink.fade);
 voice_metric(b,sizeof(b)," trimmed_samples=",uplink.trim);
 voice_metric(b,sizeof(b)," busy=",uplink.waits);
 voice_metric(b,sizeof(b)," clock_resets=",uplink.late);
 voice_metric(b,sizeof(b)," capture_max_ms=",uplink.max_ms);
 voice_metric(b,sizeof(b)," echo_samples=",echo_work);
 voice_metric(b,sizeof(b)," bypasses=",uplink.slow);
 append_char(b,sizeof(b),'\n');bt_log_append(b);
}
static int rca_handle=-1,rca_attempt,rca_configured;
static const volatile s16 *rca_ring;
static struct {
 u32 pos,last,phase,head,tail,count,skip,aligned,offset,blocked;
 int dc;
 s16 taps[64],fifo[RCA_FIFO];
} mic;

static int rca_codec(void){
 char id[8];int f=s_open("/proc/barcelona/codectype",O_RDONLY_,0);
 if(f<0)return 0;
 long n=s_read(f,id,sizeof(id));s_close(f);
 return n>=1&&id[0]=='2'&&(n==1||id[1]=='\n'||id[1]=='\r');
}
static int rca_reg(int r,int v){return s_ioctl(sndfd,IO_SET_REG,(r<<9)|v)==0;}
static int rca_setup(int restore){
 /* WM8971L tables 5 and 9. Disable stereo ALC before touching
  * the input PGAs. Latch both muted together. Restore reset timings
  * on every exit, including partial startup. */
 int ok=rca_reg(17,0x7b);
 ok&=rca_reg(0,128);ok&=rca_reg(1,384);
 ok&=rca_reg(18,restore?0:6);
 ok&=rca_reg(19,restore?0x32:0x41);
 ok&=rca_reg(20,0);ok&=rca_reg(31,0);
 ok&=rca_reg(32,0);ok&=rca_reg(33,0);
 ok&=rca_reg(21,restore?255:195);ok&=rca_reg(22,restore?511:451);
 ok&=rca_reg(34,restore?144:272);ok&=rca_reg(37,restore?144:272);
 if(!restore&&ok){
  /* Start both channels at 0 dB. Stereo ALC follows the louder
   * input, targeting -15 dBFS with +24 dB maximum analogue gain.
   * The codec handles peaks even when the CPU is servicing playback. */
  ok=rca_reg(0,23)&&rca_reg(1,256+23)&&rca_reg(17,0x180|0x60|9);
 }
 return ok;
}
static void rca_close(void){
 if(rca_attempt)s_ioctl(sndfd,IO_PAUSE,rca_handle);
 if(rca_configured){
  rca_setup(1);
  /* Keep AUX isolated if the DAC is still playing a call. */
  if(snd_mix_active){snd_reg(34,272);snd_reg(37,272);}
 }
 if(rca_ring)s_munmap((void*)rca_ring,SND_RING);
 if(rca_handle>=0)s_ioctl(sndfd,IO_DESTROY,rca_handle);
 if(snd_allocated)s_ioctl(sndfd,IO_SELECT,sndhandle);
 rca_handle=-1;rca_ring=0;rca_attempt=rca_configured=0;
 voice_report();memzero(&uplink,sizeof(uplink));memzero(&cursor,sizeof(cursor));
 echo_work=echo_pause=0;
 rca_peak=0;rca_packets=rca_last_tx=0;
 memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));memzero(&mic,sizeof(mic));
}
static int rca_alloc(void){
 struct SndFmt input={44100,2,16,16384,2};
 rca_handle=s_ioctl(sndfd,IO_SET_FORMAT,(long)&input);
 if(rca_handle<0||s_ioctl(sndfd,RCA_SIZE,rca_handle)!=SND_RING||
    s_ioctl(sndfd,IO_SELECT,rca_handle)<0)return 0;
 rca_ring=s_mmap2(0,SND_RING,PROT_READ_,MAP_SHARED_,sndfd,0);
 return rca_ring!=0;
}
static int rca_prepare(void){
 struct SndPair reset={(u32)rca_handle,0};
 if(s_ioctl(sndfd,IO_RESET,(long)&reset)!=0)return 0;
 rca_configured=1;
 return rca_setup(0);
}
static int rca_start(void){
 /* Start the ADC against the running 44.1 kHz primary stream. Do not
  * reset the DAC, recreate the primary, or use a combined start. */
 rca_attempt=1;mic.skip=4410;mic.last=snd_feed_now;
 long rc=s_ioctl(sndfd,IO_START,rca_handle);
 s_ioctl(sndfd,IO_SELECT,sndhandle);
 return rc==0;
}
/* Low-pass before fractional 44100 -> 8000 decimation. 64-tap Hamming
 * windowed sinc at 3.35 kHz, Q15. Symmetry halves the multiply count. */
static void rca_sample(int x){
 static const s16 fir[32]={16,26,31,32,23,4,-25,-61,-95,-113,-104,-59,23,131,240,319,332,255,79,-178,-471,-729,-872,-820,-516,57,871,1850,2876,3814,4530,4917};
 mic.head=(mic.head-1)&63;mic.taps[mic.head]=(s16)x;
 mic.phase+=80;if(mic.phase<441)return;mic.phase-=441;
 int sum=0;
 for(int i=0;i<32;i++)sum+=fir[i]*(mic.taps[(mic.head+i)&63]+mic.taps[(mic.head+63-i)&63]);
 int v=sum>>15;
 mic.dc+=(v*256-mic.dc)>>5;v-=mic.dc>>8;
 int ref=0;
 if(mic.aligned){
  u32 at=(mic.pos+mic.offset-4)&(SND_RING-1);
  ref=(s16)(sndring[at]|((u16)sndring[at+1]<<8));
 }
 v=speech_process(v,ref);
 mic.fifo[mic.tail++&(RCA_FIFO-1)]=(s16)v;
 if(mic.count<RCA_FIFO)mic.count++;else uplink.trim++;
}
static int rca_capture(u32 now){
 if(!rca_attempt)return 1;
 long p=s_ioctl(sndfd,IO_GET_POS,rca_handle);
 if(p<0||p>SND_RING||(p&3))return 0;
 u32 end=(u32)p&(SND_RING-1);
 if(now-mic.last>320){
  if(end==mic.pos)return 0;
  /* A long packet gap may span the 372 ms capture ring. Drop stale
   * speech and resume from the current cursor, never replay old audio. */
  uplink.trim+=mic.count;
  memzero(&cursor,sizeof(cursor));
  memzero(&levels,sizeof(levels));memzero(&dsp,sizeof(dsp));memzero(&mic,sizeof(mic));mic.pos=end;mic.last=now;return 1;
 }
 if(end!=mic.pos)mic.last=now;
 /* Limit catch-up work after a long stall to 120 ms of fresh input. */
 u32 span=(end-mic.pos)&(SND_RING-1);
 if(span>RCA_CAPTURE_FRAMES*4){
  uplink.trim+=udiv32((span-RCA_CAPTURE_FRAMES*4)*20,441);
  mic.pos=(end-RCA_CAPTURE_FRAMES*4)&(SND_RING-1);
  mic.skip=0;cursor.ramp=48;
 }
 /* Both rings run on the same codec clock. Lock the relative cursor
  * once per playback start to avoid packet jitter in the reference.
  * FIR group delay is 31 frames. Allow 4 ms of cursor uncertainty. */
 if(!snd_started)mic.aligned=0;
 else if(!mic.aligned&&end!=mic.pos){
  mic.offset=(snd_read_pos-end+(176-31)*4)&(SND_RING-1);
  mic.aligned=1;
 }
 while(mic.pos!=end){
  int l=rca_ring[mic.pos/2],r=rca_ring[mic.pos/2+1];
  mic.pos=(mic.pos+4)&(SND_RING-1);
  if(mic.skip){mic.skip--;continue;}
  rca_sample((l+r)/2);
 }
 return 1;
}
/* Q14 read cursor. Keep 32 ms of speech behind the producer. Smooth
 * clock drift rather than deleting samples at ordinary packet boundaries. */
static u32 voice_render(struct VoiceCursor*c,s16*out,u32 samples,u32 *missing,u32 debt){
 u32 left=mic.count;
 if(!c->ready&&left>=256+samples){c->ready=1;c->ramp=48;}
 /* Captured speech includes the frames still owed to the controller.
  * Do not misinterpret a delayed wake as clock drift. */
 int diff=(int)left-(int)samples-256-(int)debt;
 int desired=diff*2;
 if(desired>400)desired=400;
 if(desired< -400)desired=-400;
 c->rate+=(desired-c->rate)/8;
 for(u32 i=0;i<samples;i++){
  if(!c->ready||left<2){
   if(c->ready){c->ready=0;c->phase=0;}
   (*missing)++;
   c->prior=c->prior*15/16;
  }else{
   u32 at=mic.tail-left;
   int a=mic.fifo[at&(RCA_FIFO-1)],b=mic.fifo[(at+1)&(RCA_FIFO-1)];
   int value=a+(((b-a)*c->phase)>>14);
   c->phase+=16384+c->rate;
   left-=c->phase>>14;c->phase&=16383;
   if(c->ramp){
    value=c->prior+sdiv32(value-c->prior,c->ramp);
    c->ramp--;
   }
   c->prior=value;
  }
  out[i]=(s16)c->prior;
 }
 return left;
}
static int rca_send(const u8*rx,int n,u32 now){
 s16 packet[336];
 if(n<=0||n>(int)sizeof(packet)||(n&1))return 0;
 (void)rx;
 u32 samples=n/2,clock=now*8u;
 if(!uplink.bytes){uplink.due=clock;uplink.start=now;}
 uplink.bytes=n;
 if((s32)(clock-uplink.due)<0)return 1;
 if(uplink.retry&&uplink.retry==now)return 1;
 /* Preserve the original deadline across scheduler stalls. Only
  * abandon stale deadlines beyond the bounded conversation window. */
 u32 lag=clock-uplink.due;
 if(lag>uplink.peak_delay)uplink.peak_delay=lag;
 if(lag>RCA_MAX_DEBT){
  uplink.skipped+=lag;uplink.due=clock;uplink.late++;
 }
 if(echo_pause&&(s32)(now-uplink.guard)>=0){
  echo_pause=0;memzero(&dsp,sizeof(dsp));
 }
 u32 work=echo_work,started=alert_now_ms();
 if(!rca_capture(now))return -1;
 u32 elapsed=alert_now_ms()-started;
 if(elapsed>uplink.max_ms)uplink.max_ms=elapsed;
 if(echo_work!=work&&elapsed>=2&&elapsed*8>=samples){
  if(++uplink.miss>=3){
   echo_pause=1;uplink.guard=now+2000;uplink.slow++;uplink.miss=0;
  }
 }else if(uplink.miss)uplink.miss--;
 if(mic.count>uplink.peak_queue)uplink.peak_queue=mic.count;
 u32 desired=256+samples+(clock-uplink.due);
 if(mic.count>desired+384){
  uplink.trim+=mic.count-desired;mic.count=desired;cursor.ramp=48;
 }
 /* Only commit consumed audio on accepted sends. Retry backpressure
  * on the next millisecond without replaying an already sent packet. */
 for(int burst=0;burst<4&&(s32)(clock-uplink.due)>=0;burst++){
  struct VoiceCursor next=cursor;
  u32 debt=clock-uplink.due;
  u32 missing=0,left=voice_render(&next,packet,samples,&missing,debt);
  unsigned long args[]={voice_fd,(unsigned long)packet,(unsigned)n,0x4000};
  long sent=s_socketcall(9,args);
  if(sent!=n){
   if((sent==-11||sent==-4||sent==-105)&&++mic.blocked<64){
    uplink.waits++;uplink.retry=now;return 1;
   }
   char log[64]="RCA7 SCO send failed ";append_sint(log,sizeof(log),sent);
   append_char(log,sizeof(log),'\n');bt_log_append(log);return 0;
  }
  if(next.ready)uplink.live=1;
  if(uplink.live)uplink.fade+=missing;
  if(debt>=samples)uplink.caught++;
  uplink.last=now;uplink.sent+=samples;
  cursor=next;mic.count=left;uplink.due+=samples;uplink.retry=0;
  mic.blocked=0;rca_last_tx=now;
  for(u32 i=0;i<samples;i++){
   int level=packet[i];if(level<0)level=-level;
   if(level>rca_peak)rca_peak=level;
  }
  rca_packets++;
 }
 return 1;
}
