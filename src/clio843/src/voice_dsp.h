/* 8 kHz mono, integer arithmetic for ARM9. One instance per live ADC.
 * The reference is the DAC ring at playback time, including inserted silence.
 * Normalized LMS uses Q16 coefficients and 10-bit samples. Train a full model every fifth
 * sample. Track the strongest delay in each 8 ms band for playback. */
#define ECHO_TAPS 640
static u32 echo_work,echo_pause;
static struct {
 int delay[10],train,blend;
 u32 step; int weight[ECHO_TAPS],head,trust;
 s16 history[2*ECHO_TAPS];
 u32 energy;
 int input,err,far;
} dsp;
static struct {
 int active,noise,minimum,window,gate,gain,peak,hold,headroom;
} levels;
static int mic_mode=0,mic_echo=1,mic_noise=1;
static int speech_abs(int x){return x<0?-x:x;}
static int speech_track(int old,int level,int attack,int release){
 int d=level-old;
 return old+(d>0?((d+(1<<attack)-1)>>attack):(d>>release));
}
static int speech_cancel(int v,int ref){
 if(!mic_echo||echo_pause)return v;
 /* Symmetric rounding keeps small negative values out of the model. */
 int x=ref<0?-((-ref)>>5):ref>>5;
 int h=dsp.head?dsp.head-1:ECHO_TAPS-1;
 dsp.head=h;
 int old=dsp.history[h];
 dsp.energy+=x*x-old*old;
 dsp.history[h]=dsp.history[h+ECHO_TAPS]=(s16)x;
 dsp.far=speech_track(dsp.far,speech_abs(ref),3,10);
 if(dsp.energy<16384||dsp.far<96){
  dsp.trust=dsp.blend=dsp.err=dsp.input=0;
  return v;
 }
 echo_work++;
 const s16 *p=dsp.history+h;
 int sum=0;
 /* Follow moving delay peaks without a 640-tap dot on every sample.
  * Match sixteen neighbours per peak. Bands never overlap. */
 if(!(dsp.step++&255)){
  for(int j=0;j<10;j++){
   int best=0;
   for(int i=1;i<64;i++)
    if(speech_abs(dsp.weight[j*64+i])>speech_abs(dsp.weight[j*64+best]))best=i;
   dsp.delay[j]=best<8?0:best>56?48:best-8;
  }
 }
 for(int j=0;j<10;j++){
  int start=j*64+dsp.delay[j];
  for(int i=start;i<start+16;i++)sum+=(dsp.weight[i]>>4)*p[i];
 }
 int prediction=sum>>7;
 if(prediction>32767)prediction=32767;
 if(prediction< -32767)prediction=-32767;
 int e=v-prediction;
 dsp.input=speech_track(dsp.input,speech_abs(v),6,6);
 dsp.err=speech_track(dsp.err,speech_abs(e),6,6);
 /* Preserve the learned path when a local speaker dominates. */
 int talking=dsp.input>dsp.far+128||dsp.err>dsp.input+128;
 if(++dsp.train==5){
  dsp.train=0;
  if(!talking){
   int model=0;
   for(int i=0;i<ECHO_TAPS;i++)model+=(dsp.weight[i]>>4)*p[i];
   e=v-(model>>7);
   if(e>65000)e=65000;
   if(e< -65000)e=-65000;
   int k=udiv32((u32)speech_abs(e)*32768u,dsp.energy+32768);
   if(e<0)k=-k;
   for(int i=0;i<ECHO_TAPS;i++){
    int w=dsp.weight[i]+((k*p[i]+16)>>5);
    dsp.weight[i]=w>65535?65535:w< -65535?-65535:w;
   }
  }
 }
 int good=!talking&&dsp.err*100<dsp.input*98;
 dsp.trust=speech_track(dsp.trust,good?256:0,6,4);
 int clean=v-((prediction*dsp.trust)>>8);
 /* Gently suppress residual echo only while the estimate dominates. */
 dsp.blend=speech_track(dsp.blend,dsp.err*3<dsp.input?128:0,7,4);
 clean=(clean*(256-dsp.blend))>>8;
 return clean;
}
static int speech_process(int v,int ref){
 v=speech_cancel(v,ref);
 int a=speech_abs(v);
 if(!levels.window)levels.minimum=65535;
 levels.active=speech_track(levels.active,a,4,7);
 if(levels.active<levels.minimum)levels.minimum=levels.active;
 if(++levels.window==1600){
  int floor=levels.minimum>128?128:levels.minimum;
  levels.noise=speech_track(levels.noise,floor,1,0);
  levels.window=0;
 }
 /* Follow changing background level, leaving a short hangover
  * for weak consonants. Avoid a fixed gate on quiet input. */
 int threshold=6+2*levels.noise;
 if(levels.active>=threshold)levels.hold=960;
 else if(levels.hold)levels.hold--;
 int target=!mic_noise||levels.hold?256:
  48+(int)udiv32(levels.active*levels.active*208,threshold*threshold);
 levels.gate=speech_track(levels.gate,target,2,9);
 levels.peak=speech_track(levels.peak,a,0,12);
 /* Automatic digital trim complements the slower analogue stage.
  * Avoid boosting background sound in the gaps between phrases. */
 int gain=mic_mode?(256<<(mic_mode-1)):
  (int)udiv32(14000u*256,levels.peak<875?875:levels.peak);
 if(!mic_mode&&mic_noise&&!levels.hold&&gain>512)gain=512;
 /* Keep automatic make-up gain from bringing the residual echo
  * back up during far-end-only speech. */
 if(!mic_mode&&mic_echo&&!echo_pause&&dsp.far>300&&dsp.err*3<dsp.input&&gain>512)gain=512;
 if(!levels.gain)levels.gain=gain;
 levels.gain=speech_track(levels.gain,gain,10,3);
 /* Catch sudden input changes before the hardware settles,
  * including a saved +24 dB setting from a previous build.
  * Immediate attack, gradual release, then the soft limiter. */
 int ceiling=a<=1500?4096:(int)udiv32(24000u*256,a);
 if(!levels.headroom)levels.headroom=ceiling;
 levels.headroom=speech_track(levels.headroom,ceiling,11,0);
 int applied=levels.gain<levels.headroom?levels.gain:levels.headroom;
 int out=((v*levels.gate>>8)*applied)>>8;
 int mag=speech_abs(out);
 if(mag>24000){
  u32 excess=mag-24000;
  int limited=32000-(int)udiv32(64000000u,8000+excess);
  return out<0?-limited:limited;
 }
 return out;
}
