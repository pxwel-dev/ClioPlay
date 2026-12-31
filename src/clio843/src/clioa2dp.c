/*
 * ClioPlay Bluetooth audio receiver with persistent legacy-BlueZ bond storage.
 *
 * Target: ARMv4T / ARM7TDMI, freestanding old-Linux ABI, no libc at runtime.
 * Bluetooth control uses the kernel L2CAP socket ABI directly.  SDP publication
 * is performed by the stock BlueZ 2.x `sdptool add A2SNK` in btstart.sh.
 *
 * The SBC decoder below is a deliberately small 8-subband decoder derived from
 * the classic BlueZ SBC implementation (LGPL-2.1-or-later).  The A2DP endpoint
 * advertises the validated 44.1 kHz stereo/joint-stereo family:
 * 16 blocks, 8 subbands, loudness allocation, bitpool 2..53.
 */
#include "release_version.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned int u32;
typedef signed int s32;

#ifndef HOST_TEST
static inline long sc0(long nr){ register long r0 __asm__("r0"); __asm__ volatile("svc %1":"=r"(r0):"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc1(long nr,long a){ register long r0 __asm__("r0")=a; __asm__ volatile("svc %1":"+r"(r0):"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc2(long nr,long a,long b){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; __asm__ volatile("svc %2":"+r"(r0):"r"(r1),"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc3(long nr,long a,long b,long c){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; register long r2 __asm__("r2")=c; __asm__ volatile("svc %3":"+r"(r0):"r"(r1),"r"(r2),"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc6(long nr,long a,long b,long c,long d,long e,long f){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; register long r2 __asm__("r2")=c; register long r3 __asm__("r3")=d; register long r4 __asm__("r4")=e; register long r5 __asm__("r5")=f; __asm__ volatile("svc %6":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"i"(0x900000+nr):"memory","cc"); return r0; }
static long s_read(int fd,void*p,unsigned n){return sc3(3,fd,(long)p,(long)n);}
static long s_write(int fd,const void*p,unsigned n){return sc3(4,fd,(long)p,(long)n);}
static long s_open(const char*p,int f,int m){return sc3(5,(long)p,f,m);}
static long s_close(int fd){return sc1(6,fd);}
static long s_rename(const char*a,const char*b){return sc2(38,(long)a,(long)b);}
static long s_ioctl(int fd,u32 req,long arg){return sc3(54,fd,(long)req,arg);}
static long s_poll(void*p,u32 n,int timeout){return sc3(168,(long)p,(long)n,timeout);}
/* Legacy ARM Linux setpriority(2): PRIO_PROCESS=0, who=0 (self).  Prefer audio at nice -4; no RT scheduling. */
static long s_audio_priority(void){return sc3(97,0,0,-4);}
static void*s_mmap2(void*addr,u32 len,int prot,int flags,int fd,u32 pgoff){long r=sc6(192,(long)addr,(long)len,prot,flags,fd,(long)pgoff);return (u32)r>=0xfffff001u?0:(void*)r;}
static long s_munmap(void*p,u32 len){return sc2(91,(long)p,(long)len);}
static long s_nanosleep(long sec,long ns){struct {long sec,nsec;}t={sec,ns};return sc2(162,(long)&t,0);}
struct timeval0{long tv_sec,tv_usec;};
static long s_gettimeofday(struct timeval0*t){return sc2(78,(long)t,0);}
__attribute__((noreturn)) static void s_exit(int c){sc1(1,c);for(;;){}}
static long s_socketcall(int call,unsigned long*a){return sc2(102,call,(long)a);}
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

enum { O_RDONLY_=0,O_WRONLY_=1,O_RDWR_=2,O_CREAT_=64,O_TRUNC_=512,O_APPEND_=1024,O_NONBLOCK_=2048 };
enum { PROT_READ_=1,PROT_WRITE_=2,MAP_SHARED_=1 };
#define SOUND_PATH "/dev/barc-snd"
#define BT_ACTIVE_PATH "/tmp/clbt"
#define CAMERA_ALERT_PATH "/tmp/clalert"
#define BT_STATUS_PATH "/tmp/clbtstat"
#define BT_LOG_PATH "./clio843/bta2dp.log"
#define BT_EVENT_LOG_PATH "./clio843/bt.log"
#define DEBUG_STATE_PATH "/tmp/cldebug"
#define PREF_PATH "./clio843/prefs.ini"

static void memzero(void*p,u32 n){u8*d=(u8*)p;while(n--)*d++=0;}
static void memcopy(void*d0,const void*s0,u32 n){u8*d=(u8*)d0;const u8*s=(const u8*)s0;while(n--)*d++=*s++;}
static u32 slen(const char*s){u32 n=0;while(s&&s[n])n++;return n;}
static int streq(const char*a,const char*b){u32 i=0;while(a[i]&&b[i]){if(a[i]!=b[i])return 0;i++;}return a[i]==b[i];}
#include "utf8.h"
static void copystr(char*d,u32 cap,const char*s){utf8_copy(d,cap,s,0xffffffffu);}
static u32 udiv32(u32 n,u32 d){u32 q=0,r=0;if(!d)return 0;for(int i=31;i>=0;i--){r=(r<<1)|((n>>i)&1u);if(r>=d){r-=d;q|=1u<<i;}}return q;}
static s32 sdiv32(s32 n,s32 d){int neg=(n<0)^(d<0);u32 a=n<0?(u32)(-(n+1))+1u:(u32)n,b=d<0?(u32)(-(d+1))+1u:(u32)d;u32 q=udiv32(a,b);return neg?-(s32)q:(s32)q;}
#ifndef HOST_TEST
/* Prevent LLVM loop idiom lowering from creating libc dependencies. */
void *memset(void*d,int c,u32 n){u8*p=(u8*)d;while(n--)*p++=(u8)c;return d;}
#endif
#include "arm_runtime.h"

#include "audio_schedule.h"
#include "audio_playback.h"

/* ---------------- SBC decoder (8 subbands, stereo/joint stereo) ----------- */
#define ASR32(v,b) ((s32)(v)>>(b))
#define SS8(v) ASR32((s32)(u32)(v),14)
#define SN8(v) ASR32((s32)(u32)(v),11)
#define SCALE8(v) ASR32((s32)(v),15)

static const s32 sbc_proto_8_80m0[40]={
SS8(0x00000000u),SS8(0xfe8d1970u),SS8(0xee979f00u),SS8(0x11686100u),SS8(0x0172e690u),SS8(0xfff5bd1au),SS8(0xfdf1c8d4u),SS8(0xeac182c0u),
SS8(0x0d9daee0u),SS8(0x00e530dau),SS8(0xffe9811du),SS8(0xfd52986cu),SS8(0xe7054ca0u),SS8(0x0a00d410u),SS8(0x006c1de4u),SS8(0xffdba705u),
SS8(0xfcbc98e8u),SS8(0xe3889d20u),SS8(0x06af2308u),SS8(0x000bb7dbu),SS8(0xffca00edu),SS8(0xfc3fbb68u),SS8(0xe071bc00u),SS8(0x03bf7948u),
SS8(0xffc4e05cu),SS8(0xffb54b3bu),SS8(0xfbedadc0u),SS8(0xdde26200u),SS8(0x0142291cu),SS8(0xff960e94u),SS8(0xff9f3e17u),SS8(0xfbd8f358u),
SS8(0xdbf79400u),SS8(0xff405e01u),SS8(0xff7d4914u),SS8(0xff8b1a31u),SS8(0xfc1417b8u),SS8(0xdac7bb40u),SS8(0xfdbb828cu),SS8(0xff762170u)};
static const s32 sbc_proto_8_80m1[40]={
SS8(0xff7c272cu),SS8(0xfcb02620u),SS8(0xda612700u),SS8(0xfcb02620u),SS8(0xff7c272cu),SS8(0xff762170u),SS8(0xfdbb828cu),SS8(0xdac7bb40u),
SS8(0xfc1417b8u),SS8(0xff8b1a31u),SS8(0xff7d4914u),SS8(0xff405e01u),SS8(0xdbf79400u),SS8(0xfbd8f358u),SS8(0xff9f3e17u),SS8(0xff960e94u),
SS8(0x0142291cu),SS8(0xdde26200u),SS8(0xfbedadc0u),SS8(0xffb54b3bu),SS8(0xffc4e05cu),SS8(0x03bf7948u),SS8(0xe071bc00u),SS8(0xfc3fbb68u),
SS8(0xffca00edu),SS8(0x000bb7dbu),SS8(0x06af2308u),SS8(0xe3889d20u),SS8(0xfcbc98e8u),SS8(0xffdba705u),SS8(0x006c1de4u),SS8(0x0a00d410u),
SS8(0xe7054ca0u),SS8(0xfd52986cu),SS8(0xffe9811du),SS8(0x00e530dau),SS8(0x0d9daee0u),SS8(0xeac182c0u),SS8(0xfdf1c8d4u),SS8(0xfff5bd1au)};
static const s32 synmatrix8[16][8]={
{SN8(0x05a82798u),SN8(0xfa57d868u),SN8(0xfa57d868u),SN8(0x05a82798u),SN8(0x05a82798u),SN8(0xfa57d868u),SN8(0xfa57d868u),SN8(0x05a82798u)},
{SN8(0x0471ced0u),SN8(0xf8275a10u),SN8(0x018f8b84u),SN8(0x06a6d988u),SN8(0xf9592678u),SN8(0xfe70747cu),SN8(0x07d8a5f0u),SN8(0xfb8e3130u)},
{SN8(0x030fbc54u),SN8(0xf89be510u),SN8(0x07641af0u),SN8(0xfcf043acu),SN8(0xfcf043acu),SN8(0x07641af0u),SN8(0xf89be510u),SN8(0x030fbc54u)},
{SN8(0x018f8b84u),SN8(0xfb8e3130u),SN8(0x06a6d988u),SN8(0xf8275a10u),SN8(0x07d8a5f0u),SN8(0xf9592678u),SN8(0x0471ced0u),SN8(0xfe70747cu)},
{0,0,0,0,0,0,0,0},
{SN8(0xfe70747cu),SN8(0x0471ced0u),SN8(0xf9592678u),SN8(0x07d8a5f0u),SN8(0xf8275a10u),SN8(0x06a6d988u),SN8(0xfb8e3130u),SN8(0x018f8b84u)},
{SN8(0xfcf043acu),SN8(0x07641af0u),SN8(0xf89be510u),SN8(0x030fbc54u),SN8(0x030fbc54u),SN8(0xf89be510u),SN8(0x07641af0u),SN8(0xfcf043acu)},
{SN8(0xfb8e3130u),SN8(0x07d8a5f0u),SN8(0xfe70747cu),SN8(0xf9592678u),SN8(0x06a6d988u),SN8(0x018f8b84u),SN8(0xf8275a10u),SN8(0x0471ced0u)},
{SN8(0xfa57d868u),SN8(0x05a82798u),SN8(0x05a82798u),SN8(0xfa57d868u),SN8(0xfa57d868u),SN8(0x05a82798u),SN8(0x05a82798u),SN8(0xfa57d868u)},
{SN8(0xf9592678u),SN8(0x018f8b84u),SN8(0x07d8a5f0u),SN8(0x0471ced0u),SN8(0xfb8e3130u),SN8(0xf8275a10u),SN8(0xfe70747cu),SN8(0x06a6d988u)},
{SN8(0xf89be510u),SN8(0xfcf043acu),SN8(0x030fbc54u),SN8(0x07641af0u),SN8(0x07641af0u),SN8(0x030fbc54u),SN8(0xfcf043acu),SN8(0xf89be510u)},
{SN8(0xf8275a10u),SN8(0xf9592678u),SN8(0xfb8e3130u),SN8(0xfe70747cu),SN8(0x018f8b84u),SN8(0x0471ced0u),SN8(0x06a6d988u),SN8(0x07d8a5f0u)},
{SN8(0xf8000000u),SN8(0xf8000000u),SN8(0xf8000000u),SN8(0xf8000000u),SN8(0xf8000000u),SN8(0xf8000000u),SN8(0xf8000000u),SN8(0xf8000000u)},
{SN8(0xf8275a10u),SN8(0xf9592678u),SN8(0xfb8e3130u),SN8(0xfe70747cu),SN8(0x018f8b84u),SN8(0x0471ced0u),SN8(0x06a6d988u),SN8(0x07d8a5f0u)},
{SN8(0xf89be510u),SN8(0xfcf043acu),SN8(0x030fbc54u),SN8(0x07641af0u),SN8(0x07641af0u),SN8(0x030fbc54u),SN8(0xfcf043acu),SN8(0xf89be510u)},
{SN8(0xf9592678u),SN8(0x018f8b84u),SN8(0x07d8a5f0u),SN8(0x0471ced0u),SN8(0xfb8e3130u),SN8(0xf8275a10u),SN8(0xfe70747cu),SN8(0x06a6d988u)}};
static const int sbc_offset8[4][8]={{-2,0,0,0,0,0,0,1},{-3,0,0,0,0,0,1,2},{-4,0,0,0,0,0,1,2},{-4,0,0,0,0,0,1,2}};

enum { SBC_MONO=0,SBC_DUAL=1,SBC_STEREO=2,SBC_JOINT=3 };
struct SbcFrame {int frequency,blocks,mode,channels,allocation,subbands,bitpool;u8 joint;u8 scale[2][8];s32 sb[16][2][8];s16 pcm[2][128];};
/* Each PCM phase uses alternating matrix rows i and i+8 over ten ages.
 * Interleave them into two mirrored rings so the FIR reads one contiguous
 * window and the cursor wraps once per block, rather than once per row. */
struct SbcState {
 s32 history[2][8][2][20];
 unsigned cursor[2];
};

/* Floor reciprocals leave a quotient at most one low. Correct the
 * remainder to keep the original fixed-point result for every sample. */
static const u32 sbc_reciprocal[17]={0,0,
  0xffffffffu/3u,0xffffffffu/7u,0xffffffffu/15u,0xffffffffu/31u,
  0xffffffffu/63u,0xffffffffu/127u,0xffffffffu/255u,0xffffffffu/511u,
  0xffffffffu/1023u,0xffffffffu/2047u,0xffffffffu/4095u,0xffffffffu/8191u,
  0xffffffffu/16383u,0xffffffffu/32767u,0xffffffffu/65535u};

static inline u32 sbc_dequantize(u32 n,u32 levels,u32 reciprocal){
 if(levels==1)return n;
 u32 q=(u32)(((unsigned long long)n*reciprocal)>>32);
 return q+(n-q*levels>=levels);
}

static void sbc_bits(struct SbcFrame*f,int bits[2][8]){
  int bitneed[2][8],maxneed=0,bitcount=0,slicecount=0,bitslice,ch,sb;
  for(ch=0;ch<2;ch++)for(sb=0;sb<8;sb++){
    int n;if(f->allocation){n=f->scale[ch][sb];}else if(f->scale[ch][sb]==0)n=-5;else{int loud=f->scale[ch][sb]-sbc_offset8[f->frequency][sb];n=loud>0?loud/2:loud;}
    bitneed[ch][sb]=n;if(n>maxneed)maxneed=n;
  }
  bitslice=maxneed+1;
  do{bitslice--;bitcount+=slicecount;slicecount=0;for(ch=0;ch<2;ch++)for(sb=0;sb<8;sb++){int n=bitneed[ch][sb];if(n>bitslice+1&&n<bitslice+16)slicecount++;else if(n==bitslice+1)slicecount+=2;}}while(bitcount+slicecount<f->bitpool);
  if(bitcount+slicecount==f->bitpool){bitcount+=slicecount;bitslice--;}
  for(ch=0;ch<2;ch++)for(sb=0;sb<8;sb++){int n=bitneed[ch][sb];bits[ch][sb]=n<bitslice+2?0:n-bitslice;if(bits[ch][sb]>16)bits[ch][sb]=16;}
  ch=0;sb=0;while(bitcount<f->bitpool&&sb<8){if(bits[ch][sb]>=2&&bits[ch][sb]<16){bits[ch][sb]++;bitcount++;}else if(bitneed[ch][sb]==bitslice+1&&f->bitpool>bitcount+1){bits[ch][sb]=2;bitcount+=2;}if(ch){ch=0;sb++;}else ch=1;}
  ch=0;sb=0;while(bitcount<f->bitpool&&sb<8){if(bits[ch][sb]<16){bits[ch][sb]++;bitcount++;}if(ch){ch=0;sb++;}else ch=1;}
}
static int sbc_unpack(const u8*d,u32 len,struct SbcFrame*f){
  if(len<4||d[0]!=0x9c)return -1;f->frequency=(d[1]>>6)&3;f->blocks=4+4*((d[1]>>4)&3);f->mode=(d[1]>>2)&3;f->channels=f->mode==SBC_MONO?1:2;f->allocation=(d[1]>>1)&1;f->subbands=(d[1]&1)?8:4;f->bitpool=d[2];
  if(f->frequency!=2||f->blocks!=16||f->subbands!=8||(f->mode!=SBC_STEREO&&f->mode!=SBC_JOINT)||f->bitpool<2||f->bitpool>53)return -2;
  unsigned header=f->mode==SBC_JOINT?13u:12u;
  /* Sixteen blocks at bitpool bits each give an exact byte length. */
  unsigned frame_bytes=header+2u*(unsigned)f->bitpool;
  if(len<frame_bytes)return -3;

  const u8*scale=d+header-8;
  f->joint=0;
  if(f->mode==SBC_JOINT){
   unsigned joint=d[4];
   for(int sb=0;sb<7;sb++)if(joint&(128u>>sb))f->joint|=(u8)(1u<<sb);
  }
  for(int ch=0;ch<2;ch++)for(int i=0;i<4;i++){
   u8 pair=*scale++;
   f->scale[ch][2*i]=pair>>4;
   f->scale[ch][2*i+1]=pair&15;
  }

  struct Quantizer {unsigned width,scale,levels,reciprocal;};
  struct Quantizer plan[2][8];
  int bits[2][8],block_bits=0;
  sbc_bits(f,bits);
  for(int ch=0;ch<2;ch++)for(int sb=0;sb<8;sb++){
   unsigned width=(unsigned)bits[ch][sb];
   plan[ch][sb]=(struct Quantizer){width,f->scale[ch][sb],(1u<<width)-1u,sbc_reciprocal[width]};
   block_bits+=(int)width;
  }
  if(block_bits!=f->bitpool)return -3;

  const u8*payload=d+header;
  u32 reservoir=0;
  unsigned available=0;
  for(int block=0;block<16;block++){
   for(int ch=0;ch<2;ch++)for(int sb=0;sb<8;sb++){
    const struct Quantizer*q=&plan[ch][sb];
    s32 sample=0;
    if(q->width){
     while(available<q->width){
      reservoir=(reservoir<<8)|*payload++;
      available+=8;
     }
     available-=q->width;
     u32 value=(reservoir>>available)&q->levels;
     u32 numerator=((value<<1)|1u)<<q->scale;
     sample=(s32)sbc_dequantize(numerator,q->levels,q->reciprocal)-(1<<q->scale);
    }
    f->sb[block][ch][sb]=sample;
   }
  }
  if(f->joint){
   for(int sb=0;sb<7;sb++)if(f->joint&(1u<<sb)){
    for(int block=0;block<16;block++){
     s32 left=f->sb[block][0][sb],right=f->sb[block][1][sb];
     f->sb[block][0][sb]=left+right;
     f->sb[block][1][sb]=left-right;
    }
   }
  }
  return (int)frame_bytes;
}
static s16 clip16(s32 v){return v>32767?32767:(v<-32768?-32768:(s16)v);}
static s32 madd(s32 a,s32 b,s32 r){return (s32)((u32)a*(u32)b+(u32)r);} /* intentional fixed-point wrap */
/* Fold exact quantised-matrix identities. Odd rows pair c and -c-1,
 * rather than exact negatives: subtract the right-hand sum before shifting.
 * All arithmetic stays modulo 2^32, preserving the original fixed-point PCM. */
static inline u32 sbc_dot4(const s32*c,u32 a,u32 b,u32 d,u32 e){
 return (u32)c[0]*a+(u32)c[1]*b+(u32)c[2]*d+(u32)c[3]*e;
}
static void sbc_matrix8(const s32*x,s32*out){
 u32 e0=(u32)x[0]+(u32)x[7],e1=(u32)x[1]+(u32)x[6];
 u32 e2=(u32)x[2]+(u32)x[5],e3=(u32)x[3]+(u32)x[4];
 u32 d0=(u32)x[0]-(u32)x[7],d1=(u32)x[1]-(u32)x[6];
 u32 d2=(u32)x[2]-(u32)x[5],d3=(u32)x[3]-(u32)x[4];
 u32 tail=(u32)x[4]+(u32)x[5]+(u32)x[6]+(u32)x[7],total=e0+e1+e2+e3;
 u32 r0=(u32)synmatrix8[0][0]*(e0+e3)+(u32)synmatrix8[0][1]*(e1+e2);
 u32 r1=sbc_dot4(synmatrix8[1],d0,d1,d2,d3)-tail;
 u32 r2=sbc_dot4(synmatrix8[2],e0,e1,e2,e3);
 u32 r3=sbc_dot4(synmatrix8[3],d0,d1,d2,d3)-tail;
 u32 r9=sbc_dot4(synmatrix8[9],d0,d1,d2,d3)-tail;
 u32 r10=sbc_dot4(synmatrix8[10],e0,e1,e2,e3);
 u32 r11=sbc_dot4(synmatrix8[11],d0,d1,d2,d3)-tail;
 out[0]=(s32)r0;out[1]=(s32)r1;out[2]=(s32)r2;out[3]=(s32)r3;out[4]=0;
 out[5]=(s32)(0u-r3-total);out[6]=(s32)(0u-r2-total);out[7]=(s32)(0u-r1-total);out[8]=(s32)(0u-r0-total);
 out[9]=out[15]=(s32)r9;out[10]=out[14]=(s32)r10;out[11]=out[13]=(s32)r11;
 out[12]=(s32)((u32)synmatrix8[12][0]*total);
}
static void sbc_synth8(struct SbcState*s,struct SbcFrame*f,int ch,int blk){
 s32 matrix[16];
 sbc_matrix8(f->sb[blk][ch],matrix);
 unsigned phase=s->cursor[ch]?s->cursor[ch]-1u:9u;
 s->cursor[ch]=phase;
 for(int i=0;i<8;i++){
  s32 *current=&s->history[ch][i][phase&1u][phase];
  s32 *alternate=&s->history[ch][i][(phase&1u)^1u][phase];
  current[0]=current[10]=SCALE8(matrix[i]);
  alternate[0]=alternate[10]=SCALE8(matrix[i+8]);

  const s32 *even=&sbc_proto_8_80m0[i*5],*odd=&sbc_proto_8_80m1[i*5];
  s32 sum=madd(current[0],even[0],0);
  sum=madd(current[1],odd[0],sum);
  sum=madd(current[2],even[1],sum);
  sum=madd(current[3],odd[1],sum);
  sum=madd(current[4],even[2],sum);
  sum=madd(current[5],odd[2],sum);
  sum=madd(current[6],even[3],sum);
  sum=madd(current[7],odd[3],sum);
  sum=madd(current[8],even[4],sum);
  sum=madd(current[9],odd[4],sum);
  f->pcm[ch][blk*8+i]=clip16(SCALE8(sum));
 }
}
static int sbc_decode(const u8*d,u32 len,struct SbcState*s,struct SbcFrame*f){
 int n=sbc_unpack(d,len,f);
 if(n<0)return n;
 for(int ch=0;ch<2;ch++)for(int blk=0;blk<16;blk++)sbc_synth8(s,f,ch,blk);
 return n;
}

/* The PCM ring consumes little-endian stereo frames. Use one aligned
 * word store for a left/right pair on the ARM target and little-endian hosts. */
static inline u32 pcm_word(s16 left,s16 right){
 u32 word=(u32)(u16)left|((u32)(u16)right<<16);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
 word=__builtin_bswap32(word);
#endif
 return word;
}
static void sbc_pcm_interleave(u32*out,const struct SbcFrame*f){
 for(int i=0;i<128;i++)out[i]=pcm_word(f->pcm[0][i],f->pcm[1][i]);
}

#if !defined(HOST_TEST) || defined(AUDIO_RUNTIME_TEST)
/* -------------------------------------------------------------------------
 * A2DP/AVRCP receiver and multi-device bond manager
 *
 * Bluetooth ownership rules:
 *   - hcid/sdpd and the Renault HID hidd are owned by btstart.sh.
 *   - this daemon never resets hci0 and never touches the HID PSMs.
 *   - incoming AVDTP uses authenticated+encrypted L2CAP on PSM 0x19.
 *   - Retain the real AVRCP Controller SDP record, persistent profile-first reconnect, and stable remembered names.
 *   - Explicit PAIR uses the proven legacy PIN 0000. RECONNECT never enters pairing mode.
 *   - Phone link keys are captured from HCI LINK_KEY_NOTIFICATION and persisted by CLIOPLAY for up to eight remembered devices.
 *   - Before reconnect, the saved key is restored into TomTom's legacy hcid link-key database.
 *   - CONNECT never enables pairing mode; a failed remembered-bond reconnect reports REPAIR REQUIRED.
 *   - UNPAIR remains the only operation that clears bond state.
 *   - address-specific HCI actions (pair scan / disconnect / delkey) are
 *     requested through /tmp/clbthci and performed by btstart.sh's tiny helper.
 *
 * UI IPC shared with clio040:
 *   /tmp/clbt       selected Bluetooth PCM output (CD or no readable radio source), 0/1
 *   /tmp/clbtstat   one-line status
 *   /tmp/clbtmeta   DEVICE/TITLE/ARTIST/ALBUM/PAIRED/CONNECTED/PLAYING/POS/DUR
 *   /tmp/clnav      validated CLP2/CLP3 phone packet for clio040
 *   /tmp/clnav_ack  clio040 ACK/NACK response for CLP3 instant AVRCP feedback
 *   /tmp/clbtcmd    monotonically sequenced commands from clio040
 * ------------------------------------------------------------------------- */
#define BT_META_PATH "/tmp/clbtmeta"
#define BT_META_TMP_PATH "/tmp/clbtmeta.tmp"
#define BT_NAV_PATH "/tmp/clnav"
#define BT_NAV_TMP_PATH "/tmp/clnav.tmp"
#define BT_NAV_ACK_PATH "/tmp/clnav_ack"
#define BT_CMD_PATH "/tmp/clbtcmd"
#define BT_HCI_PATH "/tmp/clbthci"
#define BT_PHONE_PATH "./clio843/btphone.dat"
#define BT_PIN_PATH "/tmp/clbtpin"
#define BT_LOCAL_PATH "/tmp/clbtlocal"
#define BT_BOOT_READY_PATH "/tmp/clbtrdy"
#define SHUTDOWN_PATH "/tmp/clshutdown"
#define BT_BONDS_PATH "./clio843/btbonds.dat"
#define BT_NAMES_PATH "./clio843/btnames.dat"
#define BT_DEVLIST_PATH "/tmp/clbtdevices"
#define BT_DEVLIST_TMP_PATH "/tmp/clbtdevices.tmp"
#define HCID_KEY_DB "/etc/bluetooth/link_key"

static long s_unlink(const char*p){return sc1(10,(long)p);}
static long s_fcntl(int fd,int cmd,long arg){return sc3(55,fd,cmd,arg);}

static char status_last[28];
static int meta_dirty=1,meta_paired=0,meta_connected=0,meta_playing=0,meta_pos=0,meta_dur=0;
static char meta_device[33],meta_device_addr[18],meta_title[193],meta_artist[161],meta_album[161];
static int hcifd=-1;static u8 live_peer[6];static int live_peer_valid=0;
static int voice_fd=-1;
static u32 command_seq_seen=0;

static void append_char(char*b,u32 cap,char c){u32 n=slen(b);if(n+1<cap){b[n]=c;b[n+1]=0;}}
static void append_str(char*b,u32 cap,const char*s){u32 n=slen(b),i=0;while(n+1<cap&&s&&s[i])b[n++]=s[i++];b[n]=0;}
static void append_uint(char*b,u32 cap,u32 v){char t[12];int n=0;if(!v){append_char(b,cap,'0');return;}while(v&&n<11){t[n++]=(char)('0'+v%10u);v=udiv32(v,10u);}while(n--)append_char(b,cap,t[n]);}
static void append_sint(char*b,u32 cap,s32 v){if(v<0){append_char(b,cap,'-');append_uint(b,cap,(u32)(-(v+1))+1u);}else append_uint(b,cap,(u32)v);}
static int hexval0(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return-1;}
static int parse_dec_span(const char*s,const char*e,s32*out){int neg=0;u32 v=0;if(s<e&&*s=='-'){neg=1;s++;}if(s>=e)return 0;for(;s<e;s++){if(*s<'0'||*s>'9')return 0;v=v*10u+(u32)(*s-'0');if(v>200000000u)return 0;}*out=neg?-(s32)v:(s32)v;return 1;}
static int parse_u32_span(const char*s,const char*e,u32*out){u32 v=0;if(s>=e)return 0;for(;s<e;s++){if(*s<'0'||*s>'9')return 0;u32 d=(u32)(*s-'0');if(v>(0xffffffffu-d)/10u)return 0;v=v*10u+d;}*out=v;return 1;}
static int parse_hex16_span(const char*s,const char*e,u16*out){u32 v=0;if(e-s!=4)return 0;for(;s<e;s++){int h=hexval0(*s);if(h<0)return 0;v=(v<<4)|(u32)h;}*out=(u16)v;return 1;}
static int parse_hex32_span(const char*s,const char*e,int min_len,int max_len,u32*out){int ln=(int)(e-s);if(ln<min_len||ln>max_len)return 0;u32 v=0;for(;s<e;s++){int h=hexval0(*s);if(h<0)return 0;v=(v<<4)|(u32)h;}*out=v;return 1;}
static u16 crc16_ccitt_text(const char*s,u32 n){u16 crc=0xffffu;for(u32 i=0;i<n;i++){crc^=(u16)((u8)s[i]<<8);for(int bit=0;bit<8;bit++)crc=(u16)((crc&0x8000u)?((crc<<1)^0x1021u):(crc<<1));}return crc;}
struct NavPacket {
 u8 ver;
 char action,sub;
 u16 seq;
 s32 lat,lon,b;
 u32 a,c;
 char hex[167];
};
static int nav_packet_parse_ex(const char*t,struct NavPacket*out){
 if(!t||!out)return 0;memzero(out,sizeof(*out));
 const char*fs[10],*fe[10];int nf=0;
 const char*p=t,*start=t;
 for(;;p++){
  if(*p==':'||*p==0){
   if(nf>=10)return 0;
   fs[nf]=start;fe[nf]=p;nf++;
   if(!*p)break;
   start=p+1;
  }
 }
 if(nf<4)return 0;
 u16 sq=0,want=0;
 if(!parse_hex16_span(fs[nf-2],fe[nf-2],&sq)||!parse_hex16_span(fs[nf-1],fe[nf-1],&want))return 0;
 const char*crc_sep=fs[nf-1]-1;
 if(crc16_ccitt_text(t,(u32)(crc_sep-t))!=want)return 0;
 if(fe[0]-fs[0]!=4||fs[0][0]!='C'||fs[0][1]!='L'||fs[0][2]!='P')return 0;
 u8 ver=0;if(fs[0][3]=='2')ver=2;else if(fs[0][3]=='3')ver=3;else return 0;
 if(fe[1]-fs[1]!=1)return 0;
 char act=fs[1][0];
 out->ver=ver;out->action=act;out->seq=sq;
 if(act=='N'||act=='S'){
  if(nf!=6)return 0;
  s32 la=0,lo=0;
  if(!parse_dec_span(fs[2],fe[2],&la)||!parse_dec_span(fs[3],fe[3],&lo))return 0;
  if(la<-9000000||la>9000000||lo<-18000000||lo>18000000)return 0;
  out->lat=la;out->lon=lo;return 1;
 }
 if(ver<3)return 0;
 if(act=='T'){
  if(nf!=9)return 0;
  u32 idx=0,tot=0,batch=0;s32 la=0,lo=0;
  if(!parse_u32_span(fs[2],fe[2],&idx)||!parse_u32_span(fs[3],fe[3],&tot)||!parse_hex32_span(fs[4],fe[4],1,3,&batch))return 0;
  if(tot<1||tot>24||idx>=tot)return 0;
  if(!parse_dec_span(fs[5],fe[5],&la)||!parse_dec_span(fs[6],fe[6],&lo))return 0;
  if(la<-9000000||la>9000000||lo<-18000000||lo>18000000)return 0;
  out->a=idx;out->b=(s32)tot;out->c=batch;out->lat=la;out->lon=lo;return 1;
 }
 if(act=='F'){
  if(nf!=7)return 0;
  u32 op=0;s32 la=0,lo=0;
  if(!parse_u32_span(fs[2],fe[2],&op)||op>4u)return 0;
  if(!parse_dec_span(fs[3],fe[3],&la)||!parse_dec_span(fs[4],fe[4],&lo))return 0;
  if(la<-9000000||la>9000000||lo<-18000000||lo>18000000)return 0;
  out->a=op;out->lat=la;out->lon=lo;return 1;
 }
 if(act=='P'||act=='A'){
  int len=(int)(fe[2]-fs[2]);
  /* Appearance v4 uses unpadded base64url to stay within AVRCP title limits. */
  if(act=='A'&&nf==5&&len==122){
   for(int i=0;i<len;i++){
    char c=fs[2][i];
    if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;
    out->hex[i]=c;
   }
   out->hex[len]=0;return 1;
  }
  int ok_len=act=='P'?(len==24||len==26||len==38||len==48):(len==84||len==158||len==166);
  if(nf!=5||!ok_len)return 0;
  for(int i=0;i<len;i++){
   int h=hexval0(fs[2][i]);if(h<0)return 0;
   out->hex[i]=(char)(h<10?'0'+h:'A'+h-10);
  }
  out->hex[len]=0;return 1;
 }
 if(act=='C'){
  if(fe[2]-fs[2]!=1)return 0;
  char sub=fs[2][0];out->sub=sub;
  if(sub=='X'||sub=='K')return nf==5;
  if(sub=='T'){
   if(nf!=7)return 0;
   u32 utc=0;s32 tz=0;
   if(!parse_hex32_span(fs[3],fe[3],1,8,&utc)||!parse_dec_span(fs[4],fe[4],&tz))return 0;
   if(tz<-720||tz>840)return 0;
   out->a=utc;out->b=tz;return 1;
  }
  return 0;
 }
 if(act=='Q'){
  if(fe[2]-fs[2]!=1)return 0;
  char sub=fs[2][0];out->sub=sub;
  if(sub=='S'||sub=='D')return nf==5;
  if(sub=='A'){
   if(nf!=6)return 0;
   u32 idx=0;if(!parse_u32_span(fs[3],fe[3],&idx)||idx>63u)return 0;
   out->a=idx;return 1;
  }
  return 0;
 }
 if(act=='H'){
  if(nf!=5)return 0;
  u32 proto=0;if(!parse_u32_span(fs[2],fe[2],&proto)||proto<1u||proto>99u)return 0;
  out->a=proto;return 1;
 }
 if(act=='V'){
  int len=(int)(fe[2]-fs[2]);char sub=fs[2][0];out->sub=sub;
  if(sub=='P'&&len==1){if(nf!=6||!parse_u32_span(fs[3],fe[3],&out->a)||out->a!=3)return 0;return 1;}
  if(len!=2||(fs[2][1]!='2'&&fs[2][1]!='3'))return 0;
  if(fs[2][1]=='3'){if(sub!='B'&&sub!='R'&&sub!='D'&&sub!='E'&&sub!='I'&&sub!='X'&&sub!='U'&&sub!='J'&&sub!='K')return 0;out->sub=(char)(sub-'A'+'a');}
  else if(sub!='T'&&sub!='Q'&&sub!='S'&&sub!='H'&&sub!='L'&&sub!='Y'&&sub!='Z')return 0;
  if(sub=='X'||sub=='L'||sub=='Y'||sub=='Z'||(sub=='K'&&fs[2][1]=='3'))return nf==5;
  if(sub=='H')return nf==6&&parse_hex32_span(fs[3],fe[3],8,8,&out->a)&&out->a>0&&out->a<=2147483647u;
  /* Positive readback of either value, or compare-and-set (expected*2+desired). */
  if(sub=='Q'||sub=='S')return nf==6&&fe[3]-fs[3]==1&&parse_u32_span(fs[3],fe[3],&out->a)&&out->a<=(sub=='Q'?1u:3u);
  if(sub=='T')return nf==6&&parse_hex32_span(fs[3],fe[3],8,8,&out->a)&&out->a>=1577836800u&&out->a<=4102444799u;
  if(sub=='I')return nf==7&&parse_hex32_span(fs[3],fe[3],8,8,&out->a)&&parse_u32_span(fs[4],fe[4],&out->c)&&out->c>=16&&out->c<=1488&&(out->c-16)%92==0;
  u16 batch=0;if(nf<6||!parse_hex16_span(fs[3],fe[3],&batch)||!batch)return 0;out->a=batch;
  if(sub=='E')return nf==6;
  if(sub=='J')return fs[2][1]=='3'&&nf==7&&parse_hex32_span(fs[4],fe[4],8,8,&out->c);
  if(sub=='B'||sub=='R'||(sub=='U'&&fs[2][1]=='3'))return nf==7&&parse_u32_span(fs[4],fe[4],&out->c)&&out->c>=16&&out->c<=1488&&(out->c-16)%92==0;
  if(sub=='D'){
   if(nf!=8||!parse_u32_span(fs[4],fe[4],&out->c)||out->c>=25)return 0;
   int n=(int)(fe[5]-fs[5]);if(n<2||n>80||n%4==1)return 0;
   for(int i=0;i<n;i++){char c=fs[5][i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;out->hex[i]=c;}
   out->hex[n]=0;return 1;
  }
  return 0;
 }
 if(act=='W'){
  if(nf!=10)return 0;
  u32 cond=0,wind=0,vis=0,haz=0,ttl=0;s32 temp=0;
  if(!parse_u32_span(fs[2],fe[2],&cond)||!parse_dec_span(fs[3],fe[3],&temp)||!parse_u32_span(fs[4],fe[4],&wind)||!parse_u32_span(fs[5],fe[5],&vis)||!parse_u32_span(fs[6],fe[6],&haz)||!parse_u32_span(fs[7],fe[7],&ttl))return 0;
  if(cond>15u||temp<-60||temp>70||wind>255u||vis>255u||haz>255u||ttl>360u)return 0;
  out->a=(cond&0xffu)|((wind&0xffu)<<8)|((vis&0xffu)<<16)|((haz&0xffu)<<24);
  out->b=temp;out->c=ttl;return 1;
 }
 return 0;
}
static int nav_packet_parse(const char*t,char*action,s32*lat,s32*lon,u16*seq){
 struct NavPacket p;if(!nav_packet_parse_ex(t,&p)||(p.action!='N'&&p.action!='S'))return 0;
 *action=p.action;*lat=p.lat;*lon=p.lon;*seq=p.seq;return 1;
}
static void file_write(const char*path,const char*s);
static void bt_log_append(const char*s);
static void avrcp_passthrough(u8 op);
static u32 alert_now_ms(void);
static u16 nav_last_seq=0,nav_ack_seq=0,nav_last_ack_seq=0;
static int nav_last_seq_valid=0,nav_ack_pending=0,nav_last_ack_valid=0,nav_last_ack_ok=0;
static u32 nav_ack_deadline=0,nav_last_activity_ms=0,real_media_playing_at=0,nav_qr_until=0;
static int real_media_was_playing=0,nav_resume_music=0,nav_qr_active=0,nav_weather_active=0;
static u32 nav_weather_until=0;
/* Link r051 publishes neutral metadata between requests. Polls of an
 * unchanged command are not retransmissions; replay only after that fence.
 * Old Link versions retain two bounded compatibility replays. */
static u32 nav_fence_until=0,nav_ack_sent_ms=0;
static int nav_fenced=0,nav_replay_armed=0,nav_legacy_replays=0,nav_marker_seen=0,nav_marker_retry=0;
static u16 nav_marker_seq=0;
static struct NavPacket nav_last_packet;
static char nav_last_name[161];
static void nav_packet_log(const char*msg,const struct NavPacket*p){
 char b[128];b[0]=0;append_str(b,sizeof(b),msg);append_str(b,sizeof(b)," SEQ=");append_uint(b,sizeof(b),p->seq);
 append_str(b,sizeof(b)," ACTION=");append_char(b,sizeof(b),p->action);
 if(p->sub){append_str(b,sizeof(b)," SUB=");append_char(b,sizeof(b),p->sub);}
 if(p->action=='V'&&(p->sub=='d'||p->sub=='b'||p->sub=='r'||p->sub=='u'||p->sub=='j'||p->sub=='e')){
  append_str(b,sizeof(b)," BATCH=");append_uint(b,sizeof(b),p->a);
  if(p->sub=='d'){append_str(b,sizeof(b)," CHUNK=");append_uint(b,sizeof(b),p->c);}
 }
 append_char(b,sizeof(b),'\n');bt_log_append(b);
}
static u32 nav_ack_window(const struct NavPacket*p){return (p->action=='V'&&(p->sub=='e'||p->sub=='x'||p->sub=='S'||p->sub=='L'||p->sub=='Y'||p->sub=='Z'))?8000u:1800u;}
static int nav_same_packet(const struct NavPacket*p,const char*name){
 const struct NavPacket*q=&nav_last_packet;
 return p->ver==q->ver&&p->action==q->action&&p->sub==q->sub&&p->seq==q->seq&&p->lat==q->lat&&p->lon==q->lon&&p->a==q->a&&p->b==q->b&&p->c==q->c&&streq(p->hex,q->hex)&&streq(name?name:"",nav_last_name);
}
static void nav_ack_fence(u32 now,int retry,u16 seq){
 /* A persistent neutral track is not an infinite renewal of the fence. */
 if(nav_marker_seen&&nav_marker_retry==retry&&nav_marker_seq==seq)return;
 nav_marker_seen=1;nav_marker_retry=retry;nav_marker_seq=seq;
 nav_fenced=1;nav_replay_armed=retry&&nav_last_seq_valid&&seq==nav_last_seq;nav_fence_until=now+4000u;
}
static int nav_fence_meta(u32 now,const char*artist){
 if(streq(artist,"CLP-ACK-FENCE")){nav_ack_fence(now,0,0);return 1;}
 const char prefix[]="CLP-ACK-RETRY:";u32 n=sizeof(prefix)-1;
 if(slen(artist)!=n+4)return 0;
 for(u32 i=0;i<n;i++)if(artist[i]!=prefix[i])return 0;
 u16 seq;if(!parse_hex16_span(artist+n,artist+n+4,&seq))return 0;
 nav_ack_fence(now,1,seq);return 1;
}

static void nav_publish_ex(const struct NavPacket*p,const char*name){
 u32 now=alert_now_ms();
 nav_marker_seen=0;
 if(nav_last_seq_valid&&nav_last_seq==p->seq){
  if(!nav_same_packet(p,name)){nav_packet_log("NAV RX SEQ COLLISION",p);return;}
  int replay=nav_replay_armed||(!nav_fenced&&nav_legacy_replays<2&&(u32)(now-nav_ack_sent_ms)>=400u);
  if(p->ver>=3&&replay&&!nav_ack_pending){
   nav_replay_armed=0;
   if(nav_last_ack_valid&&nav_last_ack_seq==p->seq){
    if(!nav_fenced)nav_legacy_replays++;
    avrcp_passthrough(nav_last_ack_ok?0x4b:0x4c);nav_ack_sent_ms=now;
    nav_packet_log(nav_last_ack_ok?"NAV TX ACK RETRY":"NAV TX NACK RETRY",p);
   }else if(nav_fenced){/* Recheck a late UI response, never re-execute. */
    nav_ack_pending=1;nav_ack_seq=p->seq;nav_ack_deadline=now+nav_ack_window(p);
   }
  }
  return;
 }
 /* The native mailbox is a single slot. Never overwrite unconfirmed work. */
 if(nav_ack_pending){nav_packet_log("NAV RX BUSY",p);return;}
 nav_replay_armed=0;nav_legacy_replays=0;nav_last_ack_valid=0;
 nav_last_packet=*p;copystr(nav_last_name,sizeof(nav_last_name),name?name:"");
 s_unlink(BT_NAV_ACK_PATH);
 char b[448];b[0]=0;
 append_str(b,sizeof(b),"VER=");append_uint(b,sizeof(b),p->ver);append_char(b,sizeof(b),'\n');
 append_str(b,sizeof(b),"SEQ=");append_uint(b,sizeof(b),(u32)p->seq);append_char(b,sizeof(b),'\n');
 append_str(b,sizeof(b),"ACTION=");append_char(b,sizeof(b),p->action);append_char(b,sizeof(b),'\n');
 if(p->sub){append_str(b,sizeof(b),"SUB=");append_char(b,sizeof(b),p->sub);append_char(b,sizeof(b),'\n');}
 append_str(b,sizeof(b),"LAT=");append_sint(b,sizeof(b),p->lat);append_char(b,sizeof(b),'\n');
 append_str(b,sizeof(b),"LON=");append_sint(b,sizeof(b),p->lon);append_char(b,sizeof(b),'\n');
 append_str(b,sizeof(b),"A=");append_uint(b,sizeof(b),p->a);append_char(b,sizeof(b),'\n');
 append_str(b,sizeof(b),"B=");append_sint(b,sizeof(b),p->b);append_char(b,sizeof(b),'\n');
 append_str(b,sizeof(b),"C=");append_uint(b,sizeof(b),p->c);append_char(b,sizeof(b),'\n');
 if(p->hex[0]){append_str(b,sizeof(b),"HEX=");append_str(b,sizeof(b),p->hex);append_char(b,sizeof(b),'\n');}
 append_str(b,sizeof(b),"NAME=");append_str(b,sizeof(b),(name&&name[0])?name:"PHONE DESTINATION");append_char(b,sizeof(b),'\n');
 file_write(BT_NAV_TMP_PATH,b);
 if(s_rename(BT_NAV_TMP_PATH,BT_NAV_PATH)<0){file_write(BT_NAV_PATH,b);s_unlink(BT_NAV_TMP_PATH);}
 nav_last_seq=p->seq;nav_last_seq_valid=1;nav_last_activity_ms=now;
 if(p->ver>=3){
  nav_ack_pending=1;nav_ack_seq=p->seq;nav_ack_deadline=now+nav_ack_window(p);
  if(p->action=='V'){
   if(p->sub=='P'||p->sub=='T'||p->sub=='b'||p->sub=='r'||p->sub=='u'||p->sub=='j'||p->sub=='d'||p->sub=='i'||p->sub=='k'||p->sub=='Q'||p->sub=='S'||p->sub=='H'||p->sub=='L'||p->sub=='Y'||p->sub=='Z'){nav_weather_active=1;nav_weather_until=now+4000u;if(real_media_was_playing)nav_resume_music=1;}
   else{nav_weather_active=0;nav_weather_until=0;}
  }else{nav_weather_active=0;nav_weather_until=0;}
  if(p->action=='Q'&&p->sub!='D'){
   /* Keep AVRCP metadata polling snappy (100 ms) while scanning QR frames and
    * defer Smart Music Resume until Q:D so Spotify/Apple Music cannot steal
    * MediaSession away from ClioPlay Link mid-scan. */
   nav_qr_active=1;nav_qr_until=now+35000u;nav_resume_music=0;
   if(real_media_was_playing)real_media_playing_at=now;
  }else{
   if(p->action=='Q'&&p->sub=='D'){nav_qr_active=0;nav_qr_until=0;}
   if(real_media_was_playing&&(u32)(now-real_media_playing_at)<=6000u)nav_resume_music=1;
  }
 }
 nav_packet_log(p->ver>=3?"NAV RX CLP3 ACCEPTED":"NAV RX ACCEPTED",p);
}
static void nav_publish(char action,s32 lat,s32 lon,u16 seq,const char*name){
 struct NavPacket p;memzero(&p,sizeof(p));p.ver=2;p.action=action;p.lat=lat;p.lon=lon;p.seq=seq;
 nav_publish_ex(&p,name);
}
static int parse_uint0(const char*s,u32*out){u32 v=0;int any=0;while(*s>='0'&&*s<='9'){any=1;v=v*10u+(u32)(*s-'0');s++;}if(out)*out=v;return any;}
static int starts0(const char*s,const char*p){u32 i=0;while(p[i]){if(s[i]!=p[i])return 0;i++;}return 1;}
static void file_write(const char*path,const char*s){long fd=s_open(path,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd>=0){s_write((int)fd,s,slen(s));s_close((int)fd);}}
static void file_append(const char*path,const char*s){long fd=s_open(path,O_WRONLY_|O_CREAT_|O_APPEND_,0666);if(fd>=0){s_write((int)fd,s,slen(s));s_close((int)fd);}}
/* CLIOPLAY owns the user-facing Debug toggle.  clio040 mirrors it into /tmp so
 * this daemon can honour changes immediately without repeatedly reading the SD
 * prefs file.  Before clio040 has started, prefs.ini is a safe boot fallback. */
static int debug_enabled(void){char b[4]={0};long fd=s_open(DEBUG_STATE_PATH,O_RDONLY_,0);if(fd>=0){long n=s_read((int)fd,b,3);s_close((int)fd);return n>0&&b[0]=='1';}char p[512];fd=s_open(PREF_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,p,sizeof(p)-1);s_close((int)fd);if(n<=0)return 0;p[n]=0;for(long i=0;i<n;i++)if((i==0||p[i-1]=='\n'||p[i-1]=='\r')&&i+6<n&&p[i]=='d'&&p[i+1]=='e'&&p[i+2]=='b'&&p[i+3]=='u'&&p[i+4]=='g'&&p[i+5]=='=')return p[i+6]=='1';return 0;}
static void bt_log_append(const char*s){if(debug_enabled())file_append(BT_EVENT_LOG_PATH,s);}
static void status_set(const char*s){if(streq(status_last,s))return;copystr(status_last,sizeof(status_last),s);file_write(BT_STATUS_PATH,s);meta_dirty=1;}
static int source_enabled(void){char b[4]={0};long fd=s_open(BT_ACTIVE_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,b,3);s_close((int)fd);return n>0&&b[0]=='1';}
/* Refresh on the 100 ms maintenance clock, never once per media packet. */
static int source_active=0;
static int audio_profile_on=0;static u32 audio_maintenance_runs=0,audio_packet_max_ms=0;
static void meta_text(char*d,u32 cap,const u8*s,u32 n){u32 at=0,out=0;while(at<n&&out+1<cap){unsigned c=s[at],bytes=c<128?1:c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;if(!bytes||bytes>n-at){at++;continue;}char tmp[5];for(unsigned i=0;i<bytes;i++)tmp[i]=(char)s[at+i];tmp[bytes]=0;if(!utf8_span(tmp)){at++;continue;}if(c<32||c==127){at+=bytes;continue;}if(out+bytes>=cap)break;for(unsigned i=0;i<bytes;i++)d[out++]=(char)s[at++];}d[out]=0;}
static void meta_clear_track(void){meta_title[0]=meta_artist[0]=meta_album[0]=0;meta_pos=meta_dur=0;meta_playing=0;meta_dirty=1;}
/* Mobile browsers can briefly expose the PWA/document title as AVRCP metadata
 * while the silent ClioPlay Link transport session is being activated.  That
 * title is transport plumbing, not user media, so never publish it to clio040. */
static int nav_sender_fallback_meta(void){return streq(meta_title,"ClioPlay Link");}
/* Link uses a silent AVRCP stream. A play-state event alone cannot
 * restore the music card after a transfer, even across blank replies. */
static int meta_link_stream;
static void meta_hide_track(void){meta_link_stream=1;meta_title[0]=meta_artist[0]=meta_album[0]=0;meta_pos=meta_dur=0;meta_dirty=1;}
/* Publish complete IPC snapshots, never partially rewritten records. */
static int bt_publish_snapshot(const char*path,const char*tmp,const char*data){
 long fd=s_open(tmp,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);if(fd<0)return 0;
 u32 n=slen(data);long wrote=s_write((int)fd,data,n);long closed=s_close((int)fd);
 if(wrote!=(long)n||closed<0||s_rename(tmp,path)<0){s_unlink(tmp);return 0;}return 1;
}
static void meta_write(void){char b[1024];b[0]=0;append_str(b,sizeof(b),"DEVICE_ADDR=");append_str(b,sizeof(b),meta_device_addr);append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"DEVICE=");append_str(b,sizeof(b),meta_device);append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),meta_link_stream?"LINK=1\n":"LINK=0\n");append_str(b,sizeof(b),"TITLE=");append_str(b,sizeof(b),meta_title);append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"ARTIST=");append_str(b,sizeof(b),meta_artist);append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"ALBUM=");append_str(b,sizeof(b),meta_album);append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"PAIRED=");append_char(b,sizeof(b),meta_paired?'1':'0');append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"CONNECTED=");append_char(b,sizeof(b),meta_connected?'1':'0');append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"PLAYING=");append_char(b,sizeof(b),meta_playing?'1':'0');append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"POS=");append_sint(b,sizeof(b),meta_pos);append_char(b,sizeof(b),'\n');append_str(b,sizeof(b),"DUR=");append_uint(b,sizeof(b),(u32)(meta_dur<0?0:meta_dur));append_char(b,sizeof(b),'\n');if(bt_publish_snapshot(BT_META_PATH,BT_META_TMP_PATH,b))meta_dirty=0;}

/* Bluetooth addresses are stored in kernel byte order; display is reversed. */
static const char HX[]="0123456789ABCDEF";
static void append_hex8(char*b,u32 cap,u8 v){append_char(b,cap,HX[(v>>4)&15]);append_char(b,cap,HX[v&15]);}
static void addr_text(const u8 a[6],char out[18]){int p=0;for(int i=5;i>=0;i--){out[p++]=HX[(a[i]>>4)&15];out[p++]=HX[a[i]&15];if(i)out[p++]=':';}out[p]=0;}
static int hex0(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return-1;}
static int addr_parse(const char*s,u8 out[6]){u8 fwd[6];for(int i=0;i<6;i++){int a=hex0(s[i*3]),b=hex0(s[i*3+1]);if(a<0||b<0)return 0;fwd[i]=(u8)((a<<4)|b);if(i<5&&s[i*3+2]!=':')return 0;}for(int i=0;i<6;i++)out[i]=fwd[5-i];return 1;}
static int addr_eq(const u8*a,const u8*b);
static void hci_log(const char*tag,const u8*addr,int status);
static int hci_store_link_key(const u8 addr[6],const u8 key[16]);
#define MAX_DEVICES 10
struct DevNameRec {u8 addr[6];char name[33];};
static void device_list_write(void);
static int name_is_unknown(const char*n){return !n||!n[0]||streq(n,"UNKNOWN DEVICE")||streq(n,"PHONE");}
static int devnames_read(struct DevNameRec out[MAX_DEVICES]){char b[768];long fd=s_open(BT_NAMES_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return 0;b[n]=0;int c=0;char*ln=b;for(long i=0;i<=n&&c<MAX_DEVICES;i++){if(b[i]=='\r'||b[i]=='\n'||b[i]==0){char save=b[i];b[i]=0;if(slen(ln)>=18&&ln[17]=='|'&&addr_parse(ln,out[c].addr)){copystr(out[c].name,sizeof(out[c].name),ln+18);if(!out[c].name[0])copystr(out[c].name,sizeof(out[c].name),"UNKNOWN DEVICE");c++;}if(!save)break;ln=b+i+1;}}return c;}
static void devnames_write(struct DevNameRec r[MAX_DEVICES],int c){char b[768];b[0]=0;for(int i=0;i<c;i++){char a[18];addr_text(r[i].addr,a);append_str(b,sizeof(b),a);append_char(b,sizeof(b),'|');append_str(b,sizeof(b),r[i].name[0]?r[i].name:"UNKNOWN DEVICE");append_char(b,sizeof(b),'\n');}file_write(BT_NAMES_PATH,b);}
static int device_name_find(const u8 addr[6],char*out,u32 cap){struct DevNameRec r[MAX_DEVICES];int c=devnames_read(r);for(int i=0;i<c;i++)if(addr_eq(r[i].addr,addr)){if(out&&cap)copystr(out,cap,r[i].name);return 1;}return 0;}
static void device_name_store(const u8 addr[6],const char*name){if(name_is_unknown(name))return;struct DevNameRec r[MAX_DEVICES];int c=devnames_read(r),at=-1;for(int i=0;i<c;i++)if(addr_eq(r[i].addr,addr)){at=i;break;}if(at<0){if(c<MAX_DEVICES)at=c++;else{for(int i=1;i<MAX_DEVICES;i++)r[i-1]=r[i];at=MAX_DEVICES-1;}memcopy(r[at].addr,addr,6);}copystr(r[at].name,sizeof(r[at].name),name);devnames_write(r,c);}
static void device_name_remove(const u8 addr[6]){struct DevNameRec r[MAX_DEVICES],o[MAX_DEVICES];int c=devnames_read(r),n=0;for(int i=0;i<c;i++)if(!addr_eq(r[i].addr,addr))o[n++]=r[i];devnames_write(o,n);}
static void meta_device_set_addr(const u8 a[6]){char n[33];addr_text(a,meta_device_addr);if(device_name_find(a,n,sizeof(n))&&!name_is_unknown(n))copystr(meta_device,sizeof(meta_device),n);else copystr(meta_device,sizeof(meta_device),"PHONE");meta_dirty=1;}
static u8 saved_peer[6];static int saved_peer_valid=0;
static void peer_save(const u8 a[6]){char s[24];addr_text(a,s);append_char(s,sizeof(s),'\n');file_write(BT_PHONE_PATH,s);memcopy(saved_peer,a,6);saved_peer_valid=1;meta_paired=1;meta_device_set_addr(live_peer_valid?live_peer:a);device_list_write();}
static void peer_load(void){char b[24]={0};long fd=s_open(BT_PHONE_PATH,O_RDONLY_,0);if(fd<0)return;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return;b[n]=0;if(addr_parse(b,saved_peer)){saved_peer_valid=1;meta_paired=1;meta_device_set_addr(saved_peer);}}
static void peer_clear(void){memzero(saved_peer,6);saved_peer_valid=0;meta_paired=0;if(live_peer_valid)meta_device_set_addr(live_peer);else meta_device_addr[0]=meta_device[0]=0;s_unlink(BT_PHONE_PATH);meta_clear_track();meta_dirty=1;}

/* ---------------- Persistent phone bond store ----------------------------
 * This TomTom image uses pre-2.16 BlueZ.  Its /etc/bluetooth/link_key is a
 * binary database of 36-byte records:
 *   local_bdaddr[6], remote_bdaddr[6], link_key[16], key_type[1], pad[3], time[4]
 * CLIOPLAY also keeps a compact multi-phone copy (23 bytes/record) on SD so
 * future UI can enumerate remembered phones without depending on hcid.
 */
#define MAX_BONDS 10
#define BOND_REC_SIZE 23
#define HCID_REC_SIZE 36
static u8 local_bdaddr[6];static int local_bdaddr_valid=0;
static int local_bdaddr_load(void){char b[24]={0};long fd=s_open(BT_LOCAL_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return 0;b[n]=0;if(!addr_parse(b,local_bdaddr))return 0;local_bdaddr_valid=1;return 1;}
static int bond_read(u8 out[MAX_BONDS][BOND_REC_SIZE]){long fd=s_open(BT_BONDS_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,out,MAX_BONDS*BOND_REC_SIZE);s_close((int)fd);if(n<=0)return 0;int c=(int)(n/BOND_REC_SIZE);if(c>MAX_BONDS)c=MAX_BONDS;return c;}
static void bond_write(u8 rec[MAX_BONDS][BOND_REC_SIZE],int count){long fd=s_open(BT_BONDS_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);if(fd<0)return;if(count>0)s_write((int)fd,rec,(u32)(count*BOND_REC_SIZE));s_close((int)fd);}
static int bond_find(const u8 addr[6],u8 key[16],u8*type){u8 r[MAX_BONDS][BOND_REC_SIZE];int c=bond_read(r);for(int i=0;i<c;i++)if(addr_eq(r[i],addr)){if(key)memcopy(key,r[i]+6,16);if(type)*type=r[i][22];return 1;}return 0;}
static void bond_store(const u8 addr[6],const u8 key[16],u8 type){u8 r[MAX_BONDS][BOND_REC_SIZE];int c=bond_read(r),at=-1;for(int i=0;i<c;i++)if(addr_eq(r[i],addr)){at=i;break;}if(at<0){if(c<MAX_BONDS)at=c++;else{for(int i=1;i<MAX_BONDS;i++)memcopy(r[i-1],r[i],BOND_REC_SIZE);at=MAX_BONDS-1;}}memcopy(r[at],addr,6);memcopy(r[at]+6,key,16);r[at][22]=type;bond_write(r,c);}
static void bond_remove(const u8 addr[6]){u8 r[MAX_BONDS][BOND_REC_SIZE],o[MAX_BONDS][BOND_REC_SIZE];int c=bond_read(r),n=0;for(int i=0;i<c;i++)if(!addr_eq(r[i],addr)){memcopy(o[n],r[i],BOND_REC_SIZE);n++;}bond_write(o,n);}
static void hcid_db_update(const u8 remote[6],const u8 key[16],u8 type,int add){if(!local_bdaddr_valid)return;u8 in[HCID_REC_SIZE*16],out[HCID_REC_SIZE*16];long fd=s_open(HCID_KEY_DB,O_RDONLY_,0);long nr=0;if(fd>=0){nr=s_read((int)fd,in,sizeof(in));s_close((int)fd);if(nr<0)nr=0;}int rc=(int)(nr/HCID_REC_SIZE),oc=0;for(int i=0;i<rc&&oc<15;i++){u8*p=in+i*HCID_REC_SIZE;if(addr_eq(p,local_bdaddr)&&addr_eq(p+6,remote))continue;memcopy(out+oc*HCID_REC_SIZE,p,HCID_REC_SIZE);oc++;}if(add&&oc<16){u8*p=out+oc*HCID_REC_SIZE;memzero(p,HCID_REC_SIZE);memcopy(p,local_bdaddr,6);memcopy(p+6,remote,6);memcopy(p+12,key,16);p[28]=type;struct timeval0 tv;memzero(&tv,sizeof(tv));s_gettimeofday(&tv);u32 ts=(u32)tv.tv_sec;memcopy(p+32,&ts,4);oc++;}fd=s_open(HCID_KEY_DB,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);if(fd>=0){if(oc)s_write((int)fd,out,(u32)(oc*HCID_REC_SIZE));s_close((int)fd);}}
static int hcid_db_find(const u8 remote[6],u8 key[16],u8*type){if(!local_bdaddr_valid)return 0;u8 in[HCID_REC_SIZE*16];long fd=s_open(HCID_KEY_DB,O_RDONLY_,0);if(fd<0)return 0;long nr=s_read((int)fd,in,sizeof(in));s_close((int)fd);if(nr<=0)return 0;int rc=(int)(nr/HCID_REC_SIZE);for(int i=0;i<rc;i++){u8*p=in+i*HCID_REC_SIZE;if(addr_eq(p,local_bdaddr)&&addr_eq(p+6,remote)){memcopy(key,p+12,16);if(type)*type=p[28];return 1;}}return 0;}
static int bond_restore_hcid(const u8 addr[6]){u8 key[16],type=0;if(!bond_find(addr,key,&type)){if(!hcid_db_find(addr,key,&type))return 0;bond_store(addr,key,type);hci_log("PHONE BOND IMPORTED FROM HCID",addr,-1);}hcid_db_update(addr,key,type,1);hci_store_link_key(addr,key);hci_log("PHONE BOND RESTORED TO HCID",addr,-1);return 1;}
static void bond_capture(const u8*p){/* HCI Link Key Notification payload: addr6,key16,type1 */if(!p)return;bond_store(p,p+6,p[22]);hci_store_link_key(p,p+6);hci_log("PHONE BOND KEY STORED",p,-1);device_list_write();}
/* Device names belong to the HCI address, not to global playback metadata. */
static int device_list_known=0,device_list_connected=0,device_list_live=0,device_list_saved=0;
static u8 device_list_live_addr[6],device_list_saved_addr[6];static char device_list_name[33];
static void device_list_write(void){u8 r[MAX_BONDS][BOND_REC_SIZE];int c=bond_read(r);char b[1280];b[0]=0;append_str(b,sizeof(b),"COUNT=");append_uint(b,sizeof(b),(u32)c);append_char(b,sizeof(b),'\n');for(int i=0;i<c;i++){char a[18],n[33];int live=(meta_connected&&live_peer_valid&&addr_eq(r[i],live_peer));addr_text(r[i],a);if(!device_name_find(r[i],n,sizeof(n)))copystr(n,sizeof(n),"UNKNOWN DEVICE");append_str(b,sizeof(b),"DEV=");append_str(b,sizeof(b),a);append_char(b,sizeof(b),'|');append_char(b,sizeof(b),live?'1':'0');append_char(b,sizeof(b),'|');append_str(b,sizeof(b),n);append_char(b,sizeof(b),'\n');}if(!bt_publish_snapshot(BT_DEVLIST_PATH,BT_DEVLIST_TMP_PATH,b))return;
 device_list_connected=meta_connected;device_list_live=live_peer_valid;device_list_saved=saved_peer_valid;
 memcopy(device_list_live_addr,live_peer,6);memcopy(device_list_saved_addr,saved_peer,6);
 copystr(device_list_name,sizeof(device_list_name),meta_device);device_list_known=1;
}
static void device_list_service(void){
 if(!device_list_known||device_list_connected!=meta_connected||device_list_live!=live_peer_valid||
    device_list_saved!=saved_peer_valid||!addr_eq(device_list_live_addr,live_peer)||
    !addr_eq(device_list_saved_addr,saved_peer)||!streq(device_list_name,meta_device))device_list_write();
}
static void hci_remote_name_request(const u8 addr[6]){if(hcifd<0||!addr)return;u8 b[14];memzero(b,sizeof(b));b[0]=0x01;b[1]=0x19;b[2]=0x04;b[3]=10;memcopy(b+4,addr,6);b[10]=0x02;long n=s_write(hcifd,b,sizeof(b));hci_log(n==(long)sizeof(b)?"HCI REMOTE NAME REQUEST":"HCI REMOTE NAME REQUEST FAIL",addr,n==(long)sizeof(b)?-1:1);}
static void remote_name_store(const u8 addr[6],const u8*src,u32 n){char d[33],known[33];u32 j=0;for(u32 i=0;i<n&&j+1<sizeof(d);i++){u8 c=src[i];if(!c)break;if(c>=32&&c<127&&c!='|')d[j++]=(char)c;else if(c>=128){if(!j||d[j-1]!=' ')d[j++]=' ';}}while(j&&d[j-1]==' ')j--;d[j]=0;int target=live_peer_valid?addr_eq(addr,live_peer):(saved_peer_valid&&addr_eq(addr,saved_peer));if(name_is_unknown(d)){/* A transient/blank Remote Name result is not new identity information. Preserve the last resolved name instead of exposing UNKNOWN DEVICE. */if(device_name_find(addr,known,sizeof(known))&&!name_is_unknown(known))copystr(d,sizeof(d),known);else copystr(d,sizeof(d),"PHONE");}else device_name_store(addr,d);if(target)meta_device_set_addr(addr);meta_dirty=1;device_list_write();char l[96];l[0]=0;append_str(l,sizeof(l),"PHONE NAME ");append_str(l,sizeof(l),d);append_char(l,sizeof(l),'\n');bt_log_append(l);}
static void hci_request(const char*verb,const u8*a){char b[64];b[0]=0;append_str(b,sizeof(b),verb);if(a){char t[18];addr_text(a,t);append_char(b,sizeof(b),' ');append_str(b,sizeof(b),t);}append_char(b,sizeof(b),'\n');file_write(BT_HCI_PATH,b);}

/* ---------------- Carminat continuous PCM ring -------------------------- */
#define SND_CHANNELS 2
#define SND_BITS 16
#define SND_FRAMES 16384
#define SND_RING 65536u
#define IO_SET_FORMAT 0x40145314u
#define IO_DESTROY 0x40045315u
#define IO_SELECT 0x40045316u
#define IO_START 0x40045317u
#define IO_PAUSE 0x40045318u
#define IO_GET_POS 0x4004531au
#define IO_RESET 0x4008531bu
#define IO_SET_STREAM 0x4014531du
#define IO_SET_REG 0x40045301u
#define IO_SET_VOL 0x40045305u
#define IO_SET_VOL_EXT 0x40045307u
#define IO_UNMUTE 0x00005304u
#define IO_MUTE_NAV 0x00005320u
#define IO_UNMUTE_NAV 0x00005321u
struct SndFmt{u32 rate,channels,bits,frames,mode;};struct SndPair{u32 handle,pos;};
/* Playback buffering: existing 64 KiB device ring, with an explicit 200 ms prefill
 * and byte-accurate validity tracking between successive hardware cursor reads.
 * The driver does not expose an underrun flag; clock elapsed since the last
 * cursor sample also guards against cursor wrap or freeze during starvation. */
#define SND_PREFILL_44K_BYTES 35280u /* 200 ms * 44100 samples/s * 4 bytes */
#define SND_RING_GUARD 4u
#define SND_UNDERRUN_MARGIN_MS 40u
static int sndfd=-1,snd_started=0,snd_mix_active=0,snd_div=1;
static u32 sndhandle=0,snd_write=0,snd_queued=0,snd_used=0,snd_read_pos=0;
static u32 snd_last_sample_ms=0,snd_output_bps=176400u;
static int snd_clock_valid=0,snd_feed_valid=0;
static u32 snd_feed_now=0,snd_feed_at=0,snd_feed_bytes=0;
static u32 snd_underruns=0,snd_pcm_drops=0;
static u8*sndring=0;
static u32 snd_now_ms(void){struct timeval0 tv;if(s_gettimeofday(&tv)<0)return 0;return (u32)tv.tv_sec*1000u+(u32)(tv.tv_usec/1000L);}
static void snd_reg(int reg,int value){u32 packed=((u32)reg<<9)|((u32)value&0x1ffu);s_ioctl(sndfd,IO_SET_REG,(long)packed);}
static void snd_mix_on(void){if(snd_mix_active)return;s_ioctl(sndfd,IO_MUTE_NAV,0);snd_reg(34,272);snd_reg(37,272);snd_reg(10,253);snd_reg(11,253);s_ioctl(sndfd,IO_SET_VOL,116);snd_mix_active=1;}
static void snd_mix_restore(void){if(!snd_mix_active||sndfd<0)return;s_ioctl(sndfd,IO_UNMUTE_NAV,0);snd_reg(34,144);snd_reg(37,144);s_ioctl(sndfd,IO_SET_VOL_EXT,118);snd_mix_active=0;}
static int snd_allocated;
#include "rca.h"
static void snd_close(void){
 if(sndfd>=0){
  if(snd_started)s_ioctl(sndfd,IO_PAUSE,(long)sndhandle);
  rca_close();
  if(snd_allocated){
   struct SndPair p={sndhandle,0};s_ioctl(sndfd,IO_RESET,(long)&p);
   snd_mix_restore();
   if(sndring)s_munmap(sndring,SND_RING);
   s_ioctl(sndfd,IO_DESTROY,(long)sndhandle);
  }
  s_close(sndfd);
 }
 sndfd=-1;sndring=0;sndhandle=0;snd_allocated=0;
 snd_write=snd_queued=snd_used=snd_read_pos=0;snd_started=snd_mix_active=0;
 snd_div=1;snd_clock_valid=snd_feed_valid=0;
}
static int snd_try_rate(u32 rate,int div){
 sndfd=(int)s_open(SOUND_PATH,O_RDWR_,0);if(sndfd<0)return 0;
 struct SndFmt f={rate,SND_CHANNELS,SND_BITS,SND_FRAMES,1};
 long h=s_ioctl(sndfd,IO_SET_FORMAT,(long)&f);if(h<0)goto fail;
 sndhandle=(u32)h;snd_allocated=1;
 if(s_ioctl(sndfd,IO_SELECT,h)<0)goto fail;
 sndring=s_mmap2(0,SND_RING,PROT_READ_|PROT_WRITE_,MAP_SHARED_,sndfd,0);
 if(!sndring)goto fail;
 memzero(sndring,SND_RING);f.frames=audio_primary_frames(div);f.mode=3;
 if(s_ioctl(sndfd,IO_SET_STREAM,(long)&f)!=0)goto fail;
 struct SndPair p={sndhandle,0};if(s_ioctl(sndfd,IO_RESET,(long)&p)<0)goto fail;
 snd_write=snd_queued=snd_used=snd_read_pos=0;snd_started=snd_mix_active=snd_clock_valid=0;
 snd_div=div;snd_output_bps=rate*4u;return 1;
fail:
 snd_close();return 0;
}
static void bt_log_rate(const char*tag,u32 rate){char b[80];b[0]=0;append_str(b,sizeof(b),tag);append_char(b,sizeof(b),' ');append_uint(b,sizeof(b),rate);append_char(b,sizeof(b),'\n');bt_log_append(b);}
static int snd_open(void){if(sndfd>=0)return 1;/* Preserve the known-good device setup and sample-rate fallback. */if(snd_try_rate(44100,1)){bt_log_rate("BARC-SND OPEN",44100);return 1;}bt_log_rate("BARC-SND REJECT",44100);if(snd_try_rate(22050,2)){bt_log_rate("BARC-SND OPEN",22050);return 1;}bt_log_rate("BARC-SND REJECT",22050);if(snd_try_rate(11025,4)){bt_log_rate("BARC-SND OPEN",11025);return 1;}bt_log_rate("BARC-SND REJECT",11025);status_set("BT AUDIO ERR");return 0;}
/* Do not destroy/recreate the sound handle to recover: pause + reset the
 * selected stream, erase stale PCM, and prefill it again before IO_START. */
static void snd_reprime(void){
  if(sndfd<0||!snd_started)return;
  snd_underruns++;mic.aligned=0;memzero(&dsp,sizeof(dsp));
  /* A DAC underrun does not invalidate the separately running ADC.
   * Pause and reset only the output handle. Keep reading the input ring
   * while voice_pcm refills the DAC. Avoid synchronous SD logging here. */
  if(s_ioctl(sndfd,IO_PAUSE,(long)sndhandle)<0){snd_close();status_set("BT BUFFERING");return;}
  struct SndPair p={sndhandle,0};
  if(s_ioctl(sndfd,IO_RESET,(long)&p)<0){snd_close();status_set("BT BUFFERING");return;}
  memzero(sndring,SND_RING);
  snd_write=snd_queued=snd_used=snd_read_pos=0;
  snd_started=snd_clock_valid=snd_feed_valid=0;
  status_set("BT BUFFERING");
}
/* A sample is taken ONCE per received media packet, not for each SBC frame.
 * The elapsed-time guard handles a wrapped or frozen playback cursor following
 * a long scheduling stall.  The hardware cursor is treated as valid only while
 * it advances within the bytes we actually submitted. */
static void snd_sample_playback(void){
  if(!snd_started||sndfd<0)return;
  long raw=s_ioctl(sndfd,IO_GET_POS,(long)sndhandle);
  if(raw<0)return; /* Unknown hardware position; do not invent an offset. */
  u32 now=voice_fd>=0?snd_feed_now:snd_now_ms(),p=(u32)raw&(SND_RING-1u);
  u32 advance=(p-snd_read_pos)&(SND_RING-1u);
  if(snd_clock_valid&&now){
    u32 elapsed=now-snd_last_sample_ms;
    u32 buffered_ms=udiv32(snd_used*1000u,snd_output_bps);
    if(elapsed>buffered_ms+SND_UNDERRUN_MARGIN_MS){snd_reprime();return;}
  }
  if(advance>=snd_used){if(advance||snd_used==0){snd_reprime();return;}}
  snd_used-=advance;snd_read_pos=p;
  if(now){snd_last_sample_ms=now;snd_clock_valid=1;}
}
static int snd_push(const u8*data,u32 n){
  if(!snd_open())return 0;
  u32 used=snd_started?snd_used:snd_queued;
  if(n>SND_RING-SND_RING_GUARD-used){
    if(snd_started){snd_sample_playback();used=snd_started?snd_used:snd_queued;}
    if(n>SND_RING-SND_RING_GUARD-used){snd_pcm_drops++;return 0;}
  }
  u32 first=SND_RING-snd_write;if(first>n)first=n;
  audio_pcm_copy(sndring+snd_write,data,first);
  if(n>first)audio_pcm_copy(sndring,data+first,n-first);
  snd_write=(snd_write+n)&(SND_RING-1u);
  if(snd_started){snd_used+=n;snd_feed_at=snd_feed_now;snd_feed_bytes=snd_used;snd_feed_valid=1;return 1;}
  snd_queued+=n;
  /* 125 ms for voice covers the initial 70 ms driver cursor jump. */
  if(snd_queued>=(voice_fd>=0?udiv32(snd_output_bps,8):udiv32(SND_PREFILL_44K_BYTES,(u32)snd_div))){
    snd_mix_on();
    if(s_ioctl(sndfd,IO_START,(long)sndhandle)<0){snd_close();return 0;}
    snd_started=1;snd_used=snd_queued;snd_read_pos=0;
    snd_last_sample_ms=voice_fd>=0?snd_feed_now:snd_now_ms();snd_clock_valid=snd_last_sample_ms!=0;
  }
  snd_feed_at=snd_feed_now;snd_feed_bytes=snd_started?snd_used:snd_queued;snd_feed_valid=1;
  return 1;
}

/* ---------------- Old Linux Bluetooth sockets --------------------------- */
#define AF_UNIX 1
#define AF_BLUETOOTH 31
#define SOCK_STREAM 1
#define SOCK_RAW 3
#define SOCK_SEQPACKET 5
#define BTPROTO_L2CAP 0
#define BTPROTO_HCI 1
#define SOL_HCI 0
#define HCI_FILTER 2
#define HCI_EVENT_PKT 0x04
#define HCI_COMMAND_PKT 0x01
#define EVT_CONN_COMPLETE 0x03
#define EVT_DISCONN_COMPLETE 0x05
#define EVT_AUTH_COMPLETE 0x06
#define EVT_ENCRYPT_CHANGE 0x08
#define EVT_CMD_COMPLETE 0x0e
#define EVT_CMD_STATUS 0x0f
#define EVT_REMOTE_NAME 0x07
#define EVT_PIN_CODE_REQ 0x16
#define EVT_LINK_KEY_REQ 0x17
#define EVT_LINK_KEY_NOTIFY 0x18
#define SOL_L2CAP 6
#define L2CAP_LM 3
#define L2CAP_LM_AUTH 0x0002
#define L2CAP_LM_ENCRYPT 0x0004
#define PSM_AVRCP 0x0017
#define PSM_AVDTP 0x0019
#define POLLIN 1
#define POLLOUT 4
#define POLLERR 8
#define POLLHUP 16
#define POLLNVAL 32
#define SOL_SOCKET 1
#define SO_ERROR 4
#define F_SETFL 4
struct pollfd0{int fd;short events,revents;};
struct sockaddr_l2_0{u16 family;u16 psm;u8 bdaddr[6];u16 cid;} __attribute__((packed));
enum{SC_SOCKET=1,SC_BIND=2,SC_CONNECT=3,SC_LISTEN=4,SC_ACCEPT=5,SC_SETSOCKOPT=14,SC_GETSOCKOPT=15};
struct sockaddr_hci_0{u16 family;u16 dev;} __attribute__((packed));
struct sockaddr_un_0{u16 family;char path[108];} __attribute__((packed));
struct hci_filter_0{u32 type_mask;u32 event_mask[2];u16 opcode;} __attribute__((packed));
static int hci_pair_armed=0,hci_pair_ticks=0;static u8 hci_pin_peer[6];static int hci_pin_peer_valid=0;
/* Use TomTom's stock blueserver pairing gate.  Raw HCI remains
 * diagnostic only; only stock hcid may answer PIN_CODE_REQUEST. */
static int pair_policy_on=0,pair_policy_fallback=0;
static char pair_pin[5]="0000";
static int reconnect_wait_ticks=-1;
/* Boot reconnect: boot-only, asynchronous, bounded and user-preemptible.
 * The bootstrap marks /tmp/clbtrdy only after the Renault HID quiet window,
 * HCI/SDP services, A2DP registration and the phone-command helper are ready.
 * Reconnect deliberately does NOT wait for clio040, /tmp/clbt, GPS or a GPS fix.
 * /tmp/clbt remains only the later audio-source gate: a connected phone may be
 * established early while PCM output stays closed until the UI selects CD/BT or the no-radio-data fallback. */
enum {AUTO_WAIT_READY=0,AUTO_SETTLE=1,AUTO_CONNECTING=2,AUTO_RETRY_WAIT=3,AUTO_DONE=4};
static int auto_boot_state=AUTO_WAIT_READY,auto_attempts=0,auto_acl_fallback=0;
static u32 auto_next_tick=10,auto_started_tick=0;
static int avr_sdpfd=-1;
static u32 avrcp_sdp_retry_at=0;
static int avrcp_listen_warned=0;
static void hci_log(const char*tag,const u8*addr,int status){char b[112];b[0]=0;append_str(b,sizeof(b),tag);if(addr){char a[18];addr_text(addr,a);append_char(b,sizeof(b),' ');append_str(b,sizeof(b),a);}if(status>=0){append_str(b,sizeof(b)," STATUS=0x");append_hex8(b,sizeof(b),(u8)status);}append_char(b,sizeof(b),'\n');bt_log_append(b);}
static void hci_log_opcode(const char*tag,u16 op,int status){char b[96];b[0]=0;append_str(b,sizeof(b),tag);append_str(b,sizeof(b)," OP=0x");append_hex8(b,sizeof(b),(u8)(op>>8));append_hex8(b,sizeof(b),(u8)op);if(status>=0){append_str(b,sizeof(b)," STATUS=0x");append_hex8(b,sizeof(b),(u8)status);}append_char(b,sizeof(b),'\n');bt_log_append(b);}
static int hci_raw_open(void){unsigned long a[3]={AF_BLUETOOTH,SOCK_RAW,BTPROTO_HCI};int fd=(int)s_socketcall(SC_SOCKET,a);if(fd<0)return-1;struct sockaddr_hci_0 sa;sa.family=AF_BLUETOOTH;sa.dev=0;unsigned long bv[3]={(unsigned long)fd,(unsigned long)&sa,sizeof(sa)};if(s_socketcall(SC_BIND,bv)<0){s_close(fd);return-1;}struct hci_filter_0 f;memzero(&f,sizeof(f));f.type_mask=1u<<HCI_EVENT_PKT;int evs[]={EVT_CONN_COMPLETE,EVT_DISCONN_COMPLETE,EVT_AUTH_COMPLETE,EVT_REMOTE_NAME,EVT_ENCRYPT_CHANGE,EVT_CMD_COMPLETE,EVT_CMD_STATUS,EVT_PIN_CODE_REQ,EVT_LINK_KEY_REQ,EVT_LINK_KEY_NOTIFY};for(unsigned i=0;i<sizeof(evs)/sizeof(evs[0]);i++){int e=evs[i];f.event_mask[e>>5]|=1u<<(e&31);}unsigned long sv[5]={(unsigned long)fd,SOL_HCI,HCI_FILTER,(unsigned long)&f,sizeof(f)};long fr=s_socketcall(SC_SETSOCKOPT,sv);s_fcntl(fd,F_SETFL,O_NONBLOCK_);hci_log(fr<0?"HCI MONITOR READY FILTER-WARN":"HCI MONITOR READY",0,-1);return fd;}
static int hci_store_link_key(const u8 addr[6],const u8 key[16]){if(hcifd<0)return 0;u8 b[27];memzero(b,sizeof(b));b[0]=HCI_COMMAND_PKT;b[1]=0x11;b[2]=0x0c;b[3]=23;b[4]=1;memcopy(b+5,addr,6);memcopy(b+11,key,16);long n=s_write(hcifd,b,sizeof(b));hci_log(n==(long)sizeof(b)?"HCI STORED KEY LOAD":"HCI STORED KEY LOAD FAIL",addr,n==(long)sizeof(b)?-1:1);return n==(long)sizeof(b);}
static void pair_pin_prepare(void){copystr(pair_pin,sizeof(pair_pin),"0000");file_write(BT_PIN_PATH,pair_pin);}
static void pair_pin_status(void){char b[28];b[0]=0;append_str(b,sizeof(b),"BT PAIRING PIN ");append_str(b,sizeof(b),pair_pin);status_set(b);}
static int blueserver_cmd(const char*cmd){
  unsigned long a[3]={AF_UNIX,SOCK_STREAM,0};int fd=(int)s_socketcall(SC_SOCKET,a);if(fd<0)return 0;
  struct sockaddr_un_0 sa;memzero(&sa,sizeof(sa));sa.family=AF_UNIX;copystr(sa.path,sizeof(sa.path),"/var/run/bluesock");
  u32 plen=slen(sa.path)+1u;unsigned long cv[3]={(unsigned long)fd,(unsigned long)&sa,(unsigned long)(2u+plen)};
  if(s_socketcall(SC_CONNECT,cv)<0){s_close(fd);return 0;}
  long n=s_write(fd,cmd,slen(cmd));s_close(fd);return n==(long)slen(cmd);
}
static int pairing_policy_set(int enable){
  char cmd[32];cmd[0]=0;if(enable){append_str(cmd,sizeof(cmd),"PAIRING ENABLE|");append_str(cmd,sizeof(cmd),pair_pin);}else append_str(cmd,sizeof(cmd),"PAIRING DISABLE");int ok=blueserver_cmd(cmd);
  if(ok){if(enable){char l[40];l[0]=0;append_str(l,sizeof(l),"PAIRING POLICY ENABLE PIN ");append_str(l,sizeof(l),pair_pin);hci_log(l,0,-1);}else hci_log("PAIRING POLICY DISABLE SENT",0,-1);pair_policy_on=enable;pair_policy_fallback=0;return 1;}
  hci_log(enable?"PAIRING POLICY ENABLE SOCKET FAIL":"PAIRING POLICY DISABLE SOCKET FAIL",0,-1);return 0;
}
static void pairing_policy_finish(void){
  if(pair_policy_fallback){hci_request("PAIR_END_FALLBACK",0);pair_policy_fallback=0;pair_policy_on=0;s_unlink(BT_PIN_PATH);return;}
  if(pair_policy_on){if(!pairing_policy_set(0)){hci_request("PAIR_END_FALLBACK",0);pair_policy_on=0;s_unlink(BT_PIN_PATH);return;}}
  hci_request("PAIR_END",0);pair_policy_on=0;s_unlink(BT_PIN_PATH);
}
static void hci_event_service(void){if(hcifd<0)return;for(;;){u8 b[320];long n=s_read(hcifd,b,sizeof(b));if(n<=0)return;if(n<3||b[0]!=HCI_EVENT_PKT)continue;u8 evt=b[1],ln=b[2];if((long)(3+ln)>n)continue;const u8*p=b+3;
  if(evt==EVT_PIN_CODE_REQ&&ln>=6){hci_log("HCI PIN REQUEST",p,-1);if(hci_pair_armed){memcopy(hci_pin_peer,p,6);hci_pin_peer_valid=1;hci_log("HCI PIN STOCK POLICY ACTIVE",p,-1);}else{hci_log("HCI PIN REQUEST IGNORED",p,-1);if(saved_peer_valid&&addr_eq(p,saved_peer)){status_set("BT REPAIR REQUIRED");reconnect_wait_ticks=-1;}}continue;}
  if(evt==EVT_CMD_COMPLETE&&ln>=4){u16 op=(u16)p[1]|((u16)p[2]<<8);int st=p[3];if(op==0x040b)hci_log_opcode("HCI LINK KEY POS CMD COMPLETE STOCK",op,st);else if(op==0x040c)hci_log_opcode("HCI LINK KEY NEG CMD COMPLETE STOCK",op,st);else if(op==0x040d)hci_log_opcode("HCI PIN POS CMD COMPLETE STOCK",op,st);else if(op==0x040e)hci_log_opcode("HCI PIN NEG CMD COMPLETE STOCK",op,st);else if(op==0x0c11)hci_log_opcode("HCI STORED KEY WRITE COMPLETE",op,st);continue;}
  if(evt==EVT_CMD_STATUS&&ln>=4){u16 op=(u16)p[2]|((u16)p[3]<<8);if(op==0x040d||op==0x040e)hci_log_opcode("HCI PIN CMD STATUS",op,p[0]);continue;}
  if(evt==EVT_AUTH_COMPLETE&&ln>=3){hci_log("HCI AUTH COMPLETE",hci_pin_peer_valid?hci_pin_peer:0,p[0]);if(p[0]==0){hci_pair_armed=0;hci_pair_ticks=0;pairing_policy_finish();if(hci_pin_peer_valid){peer_save(hci_pin_peer);meta_paired=1;meta_dirty=1;hci_remote_name_request(hci_pin_peer);}}continue;}
  if(evt==EVT_REMOTE_NAME&&ln>=7){if(p[0]==0){remote_name_store(p+1,p+7,(u32)(ln-7));hci_log("HCI REMOTE NAME OK",p+1,-1);}else hci_log("HCI REMOTE NAME FAIL",p+1,p[0]);continue;}
  if(evt==EVT_ENCRYPT_CHANGE&&ln>=4){hci_log("HCI ENCRYPT CHANGE",hci_pin_peer_valid?hci_pin_peer:0,p[0]);continue;}
  if(evt==EVT_LINK_KEY_REQ&&ln>=6){hci_log("HCI LINK KEY REQUEST",p,-1);continue;}
  if(evt==EVT_LINK_KEY_NOTIFY&&ln>=23){hci_log("HCI LINK KEY",p,-1);if(hci_pair_armed||hci_pin_peer_valid||(saved_peer_valid&&addr_eq(p,saved_peer))){bond_capture(p);peer_save(p);meta_paired=1;meta_dirty=1;hci_remote_name_request(p);hci_pair_armed=0;hci_pair_ticks=0;pairing_policy_finish();}continue;}
  if(evt==EVT_CONN_COMPLETE&&ln>=11){hci_log("HCI CONN COMPLETE",p+3,p[0]);continue;}
  if(evt==EVT_DISCONN_COMPLETE&&ln>=4){hci_log("HCI DISCONNECT",hci_pin_peer_valid?hci_pin_peer:0,p[3]);continue;}
 }}
static int bt_socket(void){unsigned long a[3]={AF_BLUETOOTH,SOCK_SEQPACKET,BTPROTO_L2CAP};return(int)s_socketcall(SC_SOCKET,a);}
static int bt_secure(int fd){int lm=L2CAP_LM_AUTH|L2CAP_LM_ENCRYPT;unsigned long a[5]={(unsigned long)fd,SOL_L2CAP,L2CAP_LM,(unsigned long)&lm,sizeof(lm)};return(int)s_socketcall(SC_SETSOCKOPT,a);}
static int bt_bind_psm(int fd,u16 psm){struct sockaddr_l2_0 a;memzero(&a,sizeof(a));a.family=AF_BLUETOOTH;a.psm=psm;unsigned long v[3]={(unsigned long)fd,(unsigned long)&a,sizeof(a)};return(int)s_socketcall(SC_BIND,v);}
static int bt_listen(int fd){unsigned long a[2]={(unsigned long)fd,4};return(int)s_socketcall(SC_LISTEN,a);}
static int bt_accept_peer(int fd,u8 peer[6]){struct sockaddr_l2_0 a;u32 alen=sizeof(a);memzero(&a,sizeof(a));unsigned long v[3]={(unsigned long)fd,(unsigned long)&a,(unsigned long)&alen};int c=(int)s_socketcall(SC_ACCEPT,v);if(c>=0&&peer)memcopy(peer,a.bdaddr,6);return c;}
static int bt_connect_nb(int fd,u16 psm,const u8 peer[6]){struct sockaddr_l2_0 a;memzero(&a,sizeof(a));a.family=AF_BLUETOOTH;a.psm=psm;memcopy(a.bdaddr,peer,6);s_fcntl(fd,F_SETFL,O_NONBLOCK_);unsigned long v[3]={(unsigned long)fd,(unsigned long)&a,sizeof(a)};return(int)s_socketcall(SC_CONNECT,v);}
static int bt_so_error(int fd){int e=0;u32 l=sizeof(e);unsigned long a[5]={(unsigned long)fd,SOL_SOCKET,SO_ERROR,(unsigned long)&e,(unsigned long)&l};if(s_socketcall(SC_GETSOCKOPT,a)<0)return-1;return e;}
static int addr_eq(const u8*a,const u8*b){for(int i=0;i<6;i++)if(a[i]!=b[i])return 0;return 1;}


/* ---------------- Local AVRCP Controller SDP registration ----------------
 * TomTom's old sdptool lacks the AVRCT template even though sdpd itself
 * supports normal local service registration.  Register a minimal AVRCP 1.3
 * Controller record directly over BlueZ's /var/run/sdp compatibility socket.
 * Keep avr_sdpfd open: non-persistent records are collected when this local
 * registration connection closes. */
#define AF_UNIX_ 1
#define SDP_SVC_REGISTER_REQ_ 0x75
#define SDP_SVC_REGISTER_RSP_ 0x76
static const u8 avrcp_sdp_record[]={
  0x35,0x58,
  0x09,0x00,0x00, 0x0a,0xff,0xff,0xff,0xff,
  0x09,0x00,0x01, 0x35,0x06,0x19,0x11,0x0e,0x19,0x11,0x0f,
  0x09,0x00,0x04, 0x35,0x10,0x35,0x06,0x19,0x01,0x00,0x09,0x00,0x17,
                    0x35,0x06,0x19,0x00,0x17,0x09,0x01,0x03,
  0x09,0x00,0x05, 0x35,0x03,0x19,0x10,0x02,
  0x09,0x00,0x09, 0x35,0x08,0x35,0x06,0x19,0x11,0x0e,0x09,0x01,0x03,
  0x09,0x01,0x00, 0x25,0x10,'A','V','R','C','P',' ','C','o','n','t','r','o','l','l','e','r',
  0x09,0x03,0x11, 0x09,0x00,0x01
};
static int local_sdp_register(const u8*record,u32 size,int*slot){
  if(size>122)return 0;
  unsigned long a[3]={AF_UNIX_,SOCK_STREAM,0};int fd=(int)s_socketcall(SC_SOCKET,a);if(fd<0){hci_log("AVRCP SDP SOCKET FAIL",0,(int)(-fd));return 0;}
  struct sockaddr_un_0 sa;memzero(&sa,sizeof(sa));sa.family=AF_UNIX_;copystr(sa.path,sizeof(sa.path),"/var/run/sdp");u32 plen=slen(sa.path)+1u;unsigned long cv[3]={(unsigned long)fd,(unsigned long)&sa,(unsigned long)(2u+plen)};
  if(s_socketcall(SC_CONNECT,cv)<0){copystr(sa.path,sizeof(sa.path),"/var/run/bluetooth/sdp");plen=slen(sa.path)+1u;cv[2]=(unsigned long)(2u+plen);if(s_socketcall(SC_CONNECT,cv)<0){hci_log("AVRCP SDP CONNECT FAIL",0,-1);s_close(fd);return 0;}}
  u8 req[128];u32 rn=0;req[rn++]=SDP_SVC_REGISTER_REQ_;req[rn++]=0;req[rn++]=1;u16 pay=(u16)(1u+size);req[rn++]=(u8)(pay>>8);req[rn++]=(u8)pay;req[rn++]=0;memcopy(req+rn,record,size);rn+=(u32)size;
  if(s_fcntl(fd,F_SETFL,O_NONBLOCK_)<0){s_close(fd);return 0;}
  if(s_write(fd,req,rn)!=(long)rn){hci_log("AVRCP SDP WRITE FAIL",0,-1);s_close(fd);return 0;}
  struct pollfd0 ack={fd,POLLIN,0};
  if(s_poll(&ack,1,100)<=0||!(ack.revents&POLLIN)){s_close(fd);return 0;}
  u8 rsp[32];long n=s_read(fd,rsp,sizeof(rsp));if(n<9||rsp[0]!=SDP_SVC_REGISTER_RSP_){hci_log("AVRCP SDP REGISTER FAIL",0,(int)(n<0?-n:0));s_close(fd);return 0;}*slot=fd;return 1;
}

static int avrcp_sdp_register(void){return local_sdp_register(avrcp_sdp_record,sizeof(avrcp_sdp_record),&avr_sdpfd);}

/* ---------------- AVDTP / SBC Sink -------------------------------------- */
static int listenfd=-1,ctrllistenfd=-1,sigfd=-1,mediafd=-1;
static int cfg_ok=0,av_opened=0,av_started=0,manual_block=0;
static int sbc_resume_reset=1,media_audio_idle=0;
static int avrcp_delay_ticks=-1,reconnect_profile_ticks=-1;
static struct SbcState decst;static struct SbcFrame decfr;static u32 pcm_out[128];
/* Capability is a mask: 44.1 kHz + Stereo + Joint Stereo.  A SET_CONFIGURATION
 * selects exactly one channel mode, so accept 0x22 (Stereo) or 0x21 (Joint). */
static const u8 SBC_CAP0=0x23;
static const u8 SBC_CAP1=0x15; /* 16 blocks + 8 subbands + loudness */
static u8 sbc_sel0=0x22,sbc_sel1=0x15,sbc_sel_min=2,sbc_sel_max=53;
static u32 media_packets=0,media_bytes=0,media_frames=0,media_decode_errors=0,media_epoch=0;
struct AvSbcCfg{u8 c0,c1,mn,mx;int found;};
static const char*av_sig_name(int sig){switch(sig){case 1:return"DISCOVER";case 2:return"GET_CAPABILITIES";case 3:return"SET_CONFIGURATION";case 4:return"GET_CONFIGURATION";case 5:return"RECONFIGURE";case 6:return"OPEN";case 7:return"START";case 8:return"CLOSE";case 9:return"SUSPEND";case 10:return"ABORT";case 11:return"SECURITY_CONTROL";case 12:return"GET_ALL_CAPABILITIES";case 13:return"DELAY_REPORT";default:return"UNKNOWN";}}
static void av_log_msg(const char*dir,int sig,int tl,int n){char b[128];b[0]=0;append_str(b,sizeof(b),"AVDTP ");append_str(b,sizeof(b),dir);append_char(b,sizeof(b),' ');append_str(b,sizeof(b),av_sig_name(sig));append_str(b,sizeof(b)," TL=");append_uint(b,sizeof(b),(u32)tl);append_str(b,sizeof(b)," LEN=");append_uint(b,sizeof(b),(u32)(n<0?0:n));append_str(b,sizeof(b)," STATE=");append_str(b,sizeof(b),av_started?"STREAMING":(av_opened?"OPEN":(cfg_ok?"CONFIGURED":"IDLE")));append_char(b,sizeof(b),'\n');bt_log_append(b);}
static void av_log_reject(int sig,int err){char b[112];b[0]=0;append_str(b,sizeof(b),"AVDTP TX REJECT ");append_str(b,sizeof(b),av_sig_name(sig));append_str(b,sizeof(b)," ERR=0x");append_hex8(b,sizeof(b),(u8)err);append_char(b,sizeof(b),'\n');bt_log_append(b);}
static void av_log_sbc(const char*tag,const struct AvSbcCfg*c){char b[144];b[0]=0;append_str(b,sizeof(b),tag);append_str(b,sizeof(b)," C0=0x");append_hex8(b,sizeof(b),c->c0);append_str(b,sizeof(b)," C1=0x");append_hex8(b,sizeof(b),c->c1);append_str(b,sizeof(b)," MODE=");append_str(b,sizeof(b),(c->c0&1)?"JOINT":((c->c0&2)?"STEREO":"OTHER"));append_str(b,sizeof(b)," MIN=");append_uint(b,sizeof(b),c->mn);append_str(b,sizeof(b)," MAX=");append_uint(b,sizeof(b),c->mx);append_char(b,sizeof(b),'\n');bt_log_append(b);}
static void av_log_media(void){if(!audio_profile_on)return;char b[144];b[0]=0;append_str(b,sizeof(b),"SBC MEDIA RX PACKETS=");append_uint(b,sizeof(b),media_packets);append_str(b,sizeof(b)," BYTES=");append_uint(b,sizeof(b),media_bytes);append_str(b,sizeof(b)," FRAMES=");append_uint(b,sizeof(b),media_frames);append_str(b,sizeof(b)," DECODE_ERR=");append_uint(b,sizeof(b),media_decode_errors);append_str(b,sizeof(b)," SOURCE=");append_char(b,sizeof(b),source_active?'1':'0');append_char(b,sizeof(b),'\n');bt_log_append(b);}
static int av_send(int fd,const u8*req,u8 sig,const u8*payload,int plen,int accept){u8 b[40];if(plen>38)return 0;b[0]=(req[0]&0xf0)|(accept?2:3);b[1]=sig&0x3f;for(int i=0;i<plen;i++)b[2+i]=payload[i];return s_write(fd,b,(u32)(2+plen))==2+plen;}
static void av_caps(u8 p[10]){p[0]=1;p[1]=0;/* Media Transport */p[2]=7;p[3]=6;p[4]=0;p[5]=0;/* audio/SBC */p[6]=SBC_CAP0;p[7]=SBC_CAP1;p[8]=2;p[9]=53;}
static void av_selected(u8 p[10]){p[0]=1;p[1]=0;p[2]=7;p[3]=6;p[4]=0;p[5]=0;p[6]=sbc_sel0;p[7]=sbc_sel1;p[8]=sbc_sel_min;p[9]=sbc_sel_max;}
static int av_parse_sbc(const u8*b,int n,int start,struct AvSbcCfg*out){memzero(out,sizeof(*out));int i=start;while(i+2<=n){int cat=b[i],ln=b[i+1];if(i+2+ln>n)return 0;if(cat==7&&ln>=6){if(b[i+2]!=0||b[i+3]!=0)return 0;out->c0=b[i+4];out->c1=b[i+5];out->mn=b[i+6];out->mx=b[i+7];out->found=1;}i+=2+ln;}return out->found;}
static int av_sbc_supported(const struct AvSbcCfg*c){if(!c->found)return 0;if(c->c0!=0x21&&c->c0!=0x22)return 0;if(c->c1!=SBC_CAP1)return 0;if(c->mn<2||c->mn>53||c->mx<c->mn||c->mx>53)return 0;return 1;}
static int av_seid_is_ours(const u8*b,int n){return n>=3&&((b[2]>>2)&0x3f)==1;}
static void av_store_cfg(const struct AvSbcCfg*c){sbc_sel0=c->c0;sbc_sel1=c->c1;sbc_sel_min=c->mn;sbc_sel_max=c->mx;cfg_ok=1;av_opened=av_started=0;}
static void av_reset_stream(void){sbc_resume_reset=1;media_audio_idle=0;media_epoch++;cfg_ok=av_opened=av_started=0;sbc_sel0=0x22;sbc_sel1=0x15;sbc_sel_min=2;sbc_sel_max=53;media_packets=media_bytes=media_frames=media_decode_errors=0;memzero(&decst,sizeof(decst));}
static int av_signal(int fd,const u8*b,int n){if(n<2)return 1;int tl=(b[0]>>4)&15,ptype=(b[0]>>2)&3,msg=b[0]&3,sig=b[1]&0x3f;if(ptype!=0){hci_log("AVDTP FRAGMENT UNSUPPORTED",live_peer_valid?live_peer:0,ptype);return 1;}if(msg!=0){/* We are an acceptor for A2DP; ignore peer responses to commands we never originate. */return 1;}u8 p[16];av_log_msg("RX",sig,tl,n);
  if(sig==1){p[0]=1u<<2;p[1]=1u<<3;av_send(fd,b,sig,p,2,1);av_log_msg("TX ACCEPT",sig,tl,4);return 1;} /* SEID 1, Sink */
  if(sig==2||sig==12){if(!av_seid_is_ours(b,n)){p[0]=0x11;av_send(fd,b,sig,p,1,0);av_log_reject(sig,0x11);return 1;}av_caps(p);av_send(fd,b,sig,p,10,1);av_log_msg("TX ACCEPT CAPS",sig,tl,12);return 1;}
  if(sig==3){struct AvSbcCfg c;int ok=n>=12&&av_seid_is_ours(b,n)&&av_parse_sbc(b,n,4,&c)&&av_sbc_supported(&c);if(c.found)av_log_sbc("AVDTP SBC SET",&c);if(ok){av_store_cfg(&c);av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);status_set("BT CONFIGURED");}else{p[0]=7;p[1]=0x29;av_send(fd,b,sig,p,2,0);av_log_reject(sig,0x29);}return 1;}
  if(sig==4){if(!cfg_ok||!av_seid_is_ours(b,n)){p[0]=cfg_ok?0x11:0x13;av_send(fd,b,sig,p,1,0);av_log_reject(sig,p[0]);return 1;}av_selected(p);av_send(fd,b,sig,p,10,1);av_log_msg("TX ACCEPT CONFIG",sig,tl,12);return 1;}
  if(sig==5){struct AvSbcCfg c;int ok=cfg_ok&&av_seid_is_ours(b,n)&&av_parse_sbc(b,n,3,&c)&&av_sbc_supported(&c);if(c.found)av_log_sbc("AVDTP SBC RECONFIG",&c);if(ok){av_store_cfg(&c);av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);}else{p[0]=7;p[1]=0x29;av_send(fd,b,sig,p,2,0);av_log_reject(sig,0x29);}return 1;}
  if(sig==6){if(cfg_ok&&av_seid_is_ours(b,n)){av_opened=1;av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);status_set("BT OPEN");}else{p[0]=!cfg_ok?0x13:0x11;av_send(fd,b,sig,p,1,0);av_log_reject(sig,p[0]);}return 1;}
  if(sig==7){if(av_opened&&av_seid_is_ours(b,n)){av_started=1;media_audio_idle=0;meta_playing=1;meta_dirty=1;av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);status_set(source_enabled()?"BT BUFFERING":"BT CONNECTED");avrcp_delay_ticks=10;}else{p[0]=0x31;av_send(fd,b,sig,p,1,0);av_log_reject(sig,0x31);}return 1;}
  if(sig==9){if((av_opened||av_started)&&av_seid_is_ours(b,n)){av_started=0;meta_playing=0;meta_dirty=1;if(voice_fd<0)snd_close();av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);status_set("BT PAUSED");}else{p[0]=0x31;av_send(fd,b,sig,p,1,0);av_log_reject(sig,0x31);}return 1;}
  if(sig==8){if((cfg_ok||av_opened)&&av_seid_is_ours(b,n)){av_started=0;av_opened=0;cfg_ok=0;meta_playing=0;meta_dirty=1;if(voice_fd<0)snd_close();av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);status_set("BT CONNECTED");}else{p[0]=0x31;av_send(fd,b,sig,p,1,0);av_log_reject(sig,0x31);}return 1;}
  if(sig==10){av_started=0;av_opened=0;cfg_ok=0;meta_playing=0;meta_dirty=1;if(voice_fd<0)snd_close();av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);status_set("BT CONNECTED");return 1;}
  if(sig==13){av_send(fd,b,sig,0,0,1);av_log_msg("TX ACCEPT",sig,tl,2);return 1;} /* tolerate delay report */
  p[0]=0x19;av_send(fd,b,sig,p,1,0);av_log_reject(sig,0x19);return 1;
}
#include "audio_chime.h"
static struct AudioChime camera_chime;
static u32 alert_seq=0,alert_last_id=0,alert_last_kind=0,alert_idle_until=0,alert_last_media=0;
static u32 alert_now_ms(void){struct {long sec,nsec;}t;if(sc2(263,1,(long)&t)>=0)return (u32)t.sec*1000u+(u32)(t.nsec/1000000L);return snd_now_ms();}
static void alert_service(void){u32 now=alert_now_ms(),msg[4];snd_feed_now=now;long f=s_open(CAMERA_ALERT_PATH,O_RDONLY_,0);
 if(f>=0){long n=s_read((int)f,msg,sizeof(msg));s_close((int)f);if(n==sizeof(msg)&&msg[0]==0x4c414c43u&&(msg[2]!=alert_seq||msg[1]!=alert_last_id||msg[3]!=alert_last_kind)){alert_seq=msg[2];alert_last_id=msg[1];alert_last_kind=msg[3];if(!msg[3]){camera_chime.total=0;alert_idle_until=0;if(voice_fd<0&&sndfd>=0&&now-alert_last_media>200)snd_close();}else if(source_active&&(s32)(msg[2]-now)>=0&&(s32)(msg[2]-now)<=1500&&snd_open()){unsigned kind=(msg[3]>=1u&&msg[3]<=5u)?msg[3]:1u;chime_start_kind(&camera_chime,udiv32(44100u,(u32)snd_div),kind);alert_idle_until=now+(kind==2u?1200u:kind>=3u?950u:1100u);}}}
 if(!source_active){camera_chime.total=0;alert_idle_until=0;return;}
 if(voice_fd>=0||!alert_idle_until)return;
 if((s32)(now-alert_idle_until)>=0){alert_idle_until=0;if(now-alert_last_media>200&&sndfd>=0)snd_close();return;}
 if(now-alert_last_media<=200)return; /* Incoming PCM owns the same ring. */
 if(!snd_open())return;if(snd_started)snd_sample_playback();u32 target=udiv32(snd_output_bps,5u);
 /* At most 250ms of PCM per poll, including the initial 200ms prefill. */
 for(unsigned block=0;block<88&&(snd_started?snd_used:snd_queued)<target;block++){
  for(int i=0;i<128;i++){int gain,tone=chime_sample(&camera_chime,&gain);s16 v=(s16)tone;pcm_out[i]=pcm_word(v,v);}if(!snd_push((const u8*)pcm_out,sizeof(pcm_out)))break;
 }
}
static void pcm_pack(void){int q=0,d=snd_div;
 if(d==1&&!chime_active(&camera_chime)){
  sbc_pcm_interleave(pcm_out,&decfr);
  q=128;
 }else{if(d<1)d=1;for(int i=0;i<128;i+=d){s32 l=0,r=0;for(int j=0;j<d;j++){l+=decfr.pcm[0][i+j];r+=decfr.pcm[1][i+j];}if(d==2){l>>=1;r>>=1;}else if(d==4){l>>=2;r>>=2;}int gain,tone=chime_sample(&camera_chime,&gain);s16 ls=(s16)chime_mix(l,gain,tone),rs=(s16)chime_mix(r,gain,tone);pcm_out[q++]=pcm_word(ls,rs);}}if(!snd_push((const u8*)pcm_out,(u32)q*4u))status_set("BT BUFFERING");else status_set(snd_started?"BT STREAMING":"BT BUFFERING");}
#include "update/receive.h"
static void media_packet(const u8*b,int n){if(voice_fd>=0||!av_started||n<14)return;alert_last_media=alert_now_ms();snd_feed_now=alert_last_media;if(source_active&&snd_started)snd_sample_playback();media_packets++;media_bytes+=(u32)n;int cc=b[0]&15,off=12+4*cc;if(b[0]&0x10){if(off+4>n){media_decode_errors++;return;}int ext=((int)b[off+2]<<8)|b[off+3];off+=4+ext*4;}if(off>=n){media_decode_errors++;return;}u8 ph=b[off++];if(ph&0xe0){media_decode_errors++;return;}int frames=ph&15;if(frames<1){media_decode_errors++;return;}if(!source_active&&!updating){sbc_resume_reset=1;return;}media_audio_idle=0;int direct=updating&&direct_mode;
 if(sbc_resume_reset&&!direct){memzero(&decst,sizeof(decst));sbc_resume_reset=0;}
 int decoded=0;
 for(int k=0;k<frames&&off<n;k++){
 int used=direct?sbc_unpack(b+off,(u32)(n-off),&decfr):sbc_decode(b+off,(u32)(n-off),&decst,&decfr);
 if(used<=0){media_decode_errors++;break;}off+=used;decoded++;media_frames++;if(updating){
  if(direct){
   sbc_resume_reset=1;
   if(update_fd>=0)for(int i=0;i<16;i++)sub_block(&sub_rx,decfr.sb[i]);
  }else if(update_fd>=0)for(int i=0;i<128;i++)update_sample(&update_rx,decfr.pcm[0][i]);
  continue;
 }if(sndfd<0&&!snd_open())return;pcm_pack();}u32 finished=alert_now_ms();if(decoded&&snd_feed_valid)snd_feed_at=finished;if(audio_profile_on){u32 elapsed=finished-alert_last_media;if(elapsed>audio_packet_max_ms)audio_packet_max_ms=elapsed;}if(media_packets==1||media_packets==10||(media_packets%100u)==0||decoded!=frames)av_log_media();}

/* ---------------- AVRCP Controller: metadata + notifications + 4 transport commands */
#define AVRCP_EVT_PLAYBACK 0x01u
#define AVRCP_EVT_TRACK    0x02u
static int avrcpfd=-1,avrcp_state=0;/*0 none,1 connecting,2 ready*/static u8 avrcp_tl=0;static u32 avrcp_retry_at=0;
/* Per-event notification state: 0=unregistered, 1=sent, 2=interim(armed), 3=unsupported. */
static u8 avrcp_notify_state[3],avrcp_notify_tl[16];
static u16 be16(const u8*p){return(u16)(((u16)p[0]<<8)|p[1]);}static u32 be32(const u8*p){return((u32)p[0]<<24)|((u32)p[1]<<16)|((u32)p[2]<<8)|p[3];}
static void put_be32(u8*p,u32 v){p[0]=(u8)(v>>24);p[1]=(u8)(v>>16);p[2]=(u8)(v>>8);p[3]=(u8)v;}
static void avrcp_notify_reset(void){memzero(avrcp_notify_state,sizeof(avrcp_notify_state));memzero(avrcp_notify_tl,sizeof(avrcp_notify_tl));}
static void avrcp_close(void){if(avrcpfd>=0)s_close(avrcpfd);avrcpfd=-1;avrcp_state=0;avrcp_notify_reset();}
static int avrcp_write(const u8*b,u32 n){return avrcp_state==2&&avrcpfd>=0&&s_write(avrcpfd,b,n)==(long)n;}
static void avrcp_passthrough(u8 op){if(avrcp_state!=2)return;for(int rel=0;rel<2;rel++){u8 b[8];u8 tl=avrcp_tl++&15;b[0]=(u8)(tl<<4);b[1]=0x11;b[2]=0x0e;b[3]=0x00;b[4]=0x48;b[5]=0x7c;b[6]=(u8)(op|(rel?0x80:0));b[7]=0;avrcp_write(b,sizeof(b));}}
static int avrcp_vendor_cmd(u8 ctype,u8 pdu,const u8*params,u16 plen){u8 b[80];if(plen>67||avrcp_state!=2)return-1;u8 tl=avrcp_tl++&15;b[0]=(u8)(tl<<4);b[1]=0x11;b[2]=0x0e;b[3]=ctype;b[4]=0x48;b[5]=0x00;b[6]=0x00;b[7]=0x19;b[8]=0x58;b[9]=pdu;b[10]=0;b[11]=(u8)(plen>>8);b[12]=(u8)plen;for(u16 i=0;i<plen;i++)b[13+i]=params[i];return avrcp_write(b,(u32)(13+plen))?(int)tl:-1;}
static void avrcp_vendor(u8 pdu,const u8*params,u16 plen){(void)avrcp_vendor_cmd(0x01/* STATUS */,pdu,params,plen);}
static void avrcp_get_status(void){avrcp_vendor(0x30,0,0);}
static void avrcp_get_meta(void){u8 p[25];memzero(p,sizeof(p));p[8]=4;put_be32(p+9,1);put_be32(p+13,2);put_be32(p+17,3);put_be32(p+21,7);avrcp_vendor(0x20,p,sizeof(p));}
static void avrcp_register_notify(u8 event_id){
  if(avrcp_state!=2||event_id<1||event_id>2)return;
  if(avrcp_notify_state[event_id])return;
  u8 p[5]={event_id,0,0,0,0};
  int tl=avrcp_vendor_cmd(0x03/* NOTIFY */,0x31,p,sizeof(p));
  if(tl>=0){avrcp_notify_tl[tl]=event_id;avrcp_notify_state[event_id]=1;}
}
static void avrcp_on_ready(void){
  avrcp_notify_reset();
  avrcp_get_status();
  avrcp_get_meta();
  avrcp_register_notify(AVRCP_EVT_PLAYBACK);
  avrcp_register_notify(AVRCP_EVT_TRACK);
}
static void reconnect_profile_ready(const u8*peer){if(reconnect_wait_ticks<0)return;if(peer){memcopy(live_peer,peer,6);live_peer_valid=1;meta_device_set_addr(live_peer);}meta_connected=1;meta_dirty=1;reconnect_wait_ticks=-1;reconnect_profile_ticks=-1;status_set("BT CONNECTED");hci_log("PHONE RECONNECT PROFILE READY",peer,-1);}
static void avrcp_open(u32 tick){if(avrcp_state||manual_block||tick<avrcp_retry_at)return;const u8*peer=live_peer_valid?live_peer:(saved_peer_valid?saved_peer:0);if(!peer)return;hci_log("AVRCP CONNECT TRY",peer,-1);int fd=bt_socket();if(fd<0){hci_log("AVRCP SOCKET FAIL",peer,(int)(-fd));avrcp_retry_at=tick+50;return;}/* ACL is already authenticated/encrypted by A2DP.  Do not trigger a second legacy security negotiation here. */int r=bt_connect_nb(fd,PSM_AVRCP,peer);if(r==0){avrcpfd=fd;avrcp_state=2;avrcp_retry_at=tick+50;hci_log("AVRCP CONNECTED",peer,-1);reconnect_profile_ready(peer);avrcp_on_ready();return;}/* EINPROGRESS/EALREADY on old Linux. */if(r==-115||r==-114||r==-11){avrcpfd=fd;avrcp_state=1;hci_log("AVRCP CONNECT PENDING",peer,(int)(-r));return;}hci_log("AVRCP CONNECT IMMEDIATE FAIL",peer,(int)(-r));s_close(fd);avrcp_retry_at=tick+50;}
static void avrcp_connect_finish(u32 tick){if(avrcp_state!=1||avrcpfd<0)return;int e=bt_so_error(avrcpfd);const u8*peer=live_peer_valid?live_peer:(saved_peer_valid?saved_peer:0);if(e==0){avrcp_state=2;avrcp_retry_at=tick+50;hci_log("AVRCP CONNECTED",peer,-1);reconnect_profile_ready(peer);avrcp_on_ready();}else if(e==11||e==114||e==115){return;}else{hci_log("AVRCP CONNECT FAIL",peer,e<0?-e:e);avrcp_close();avrcp_retry_at=tick+50;if(reconnect_wait_ticks>=0)reconnect_profile_ticks=20;}}
/* Track-length attributes use milliseconds; the all-ones sentinel is unknown. */
static int avrcp_duration_seconds(const u8*p,u16 n){
 if(!n)return 0;u32 ms=0;
 for(u16 i=0;i<n;i++){
  if(p[i]<'0'||p[i]>'9')return 0;
  u32 d=(u32)(p[i]-'0');if(ms>(0xfffffffeu-d)/10u)return 0;ms=ms*10u+d;
 }
 return (int)udiv32(ms,1000);
}
static void nav_note_real_playback(int playing,u32 now){
 if(streq(meta_album,"CLIOPLAY-NAV")||nav_sender_fallback_meta())return;
 if(playing){real_media_was_playing=1;real_media_playing_at=now;nav_resume_music=0;}
 else if(!nav_ack_pending&&(!nav_last_activity_ms||(s32)(now-nav_last_activity_ms)>2500)){real_media_was_playing=0;}
}
static int hf_call_busy;
static void nav_ack_service(u32 now){
 if(nav_ack_pending){
  if((s32)(now-nav_ack_deadline)>=0){
   nav_ack_pending=0;nav_packet_log("NAV ACK TIMEOUT",&nav_last_packet);
  }else{
   char b[128];long fd=s_open(BT_NAV_ACK_PATH,O_RDONLY_,0);
   if(fd>=0){
    long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);
    if(n>0){
     b[n]=0;u32 seq=0,chime=0;int have_seq=0,have_res=0,is_ok=0;
     char*ln=b;
     for(long i=0;i<=n;i++){
      if(b[i]=='\r'||b[i]=='\n'||b[i]==0){
       char save=b[i];b[i]=0;
       if(starts0(ln,"SEQ=")){have_seq=parse_uint0(ln+4,&seq);}
       else if(starts0(ln,"RES=")){
        if(streq(ln+4,"OK")){have_res=1;is_ok=1;}
        else if(streq(ln+4,"NACK")){have_res=1;is_ok=0;}
       }else if(starts0(ln,"CHIME=")){(void)parse_uint0(ln+6,&chime);}
       if(!save)break;
       ln=b+i+1;
      }
     }
     if(have_seq&&have_res&&seq==(u32)nav_ack_seq){
      nav_ack_pending=0;nav_last_ack_valid=1;nav_last_ack_seq=nav_ack_seq;nav_last_ack_ok=is_ok;nav_last_activity_ms=now;
      avrcp_passthrough(is_ok?0x4b:0x4c);
      nav_ack_sent_ms=now;nav_packet_log(is_ok?"NAV TX ACK":"NAV TX NACK",&nav_last_packet);
      if(chime>=1u&&chime<=5u&&source_active&&voice_fd<0&&snd_open()){
       chime_start_kind(&camera_chime,udiv32(44100u,(u32)snd_div),chime);
       alert_idle_until=now+950u;
      }
     }
    }
   }
  }
 }
 if(nav_weather_active&&(s32)(now-nav_weather_until)>=0){nav_weather_active=0;nav_weather_until=0;}
 if(!hf_call_busy&&nav_resume_music&&!nav_weather_active&&!nav_ack_pending&&(!nav_fenced||((s32)(now-nav_fence_until)>=0&&(!av_started||!alert_last_media||now-alert_last_media>1500u)))&&avrcp_state==2&&(s32)(now-nav_last_activity_ms)>=900){
  if(!av_started||!meta_playing){
   avrcp_passthrough(0x44);
   bt_log_append("NAV SMART MUSIC RESUME\n");
  }
  nav_resume_music=0;real_media_was_playing=0;
 }
}
static void avrcp_parse(const u8*b,int n){if(n<6||b[1]!=0x11||b[2]!=0x0e)return;if((b[0]&2)==0)return;/* only AVCTP responses */if(b[5]==0x7c)return;if(b[5]!=0x00||n<13)return;if(b[6]!=0||b[7]!=0x19||b[8]!=0x58)return;u8 ctype=b[3]&0x0f,tl=(b[0]>>4)&0x0f,pdu=b[9],pkt=b[10];u16 plen=be16(b+11);if(13+(int)plen>n)plen=(u16)(n-13);if(pkt!=0)return;const u8*p=b+13;
  if(pdu==0x31){
    if(ctype==0x08||ctype==0x0a){
      u8 ev=avrcp_notify_tl[tl];avrcp_notify_tl[tl]=0;
      if(ev>=1&&ev<=2)avrcp_notify_state[ev]=3;
      return;
    }
    if(plen<1)return;
    u8 ev=p[0];
    if(ctype==0x0f){
      if(ev>=1&&ev<=2)avrcp_notify_state[ev]=2;
      if(ev==AVRCP_EVT_PLAYBACK&&plen>=2){meta_playing=p[1]==1;meta_dirty=1;nav_note_real_playback(meta_playing,alert_now_ms());}
      return;
    }
    if(ctype==0x0d){
      if(avrcp_notify_tl[tl]==ev)avrcp_notify_tl[tl]=0;
      if(ev>=1&&ev<=2)avrcp_notify_state[ev]=0;
      if(ev==AVRCP_EVT_PLAYBACK){
        if(plen>=2){meta_playing=p[1]==1;meta_dirty=1;nav_note_real_playback(meta_playing,alert_now_ms());}
        avrcp_get_status();
        avrcp_register_notify(AVRCP_EVT_PLAYBACK);
      }else if(ev==AVRCP_EVT_TRACK){
        avrcp_get_meta();
        avrcp_get_status();
        avrcp_register_notify(AVRCP_EVT_TRACK);
      }
    }
    return;
  }
  if(ctype==0x08||ctype==0x0a)return;
  if(pdu==0x30&&plen>=9){u32 dur=be32(p),pos=be32(p+4);int play=p[8]==1;meta_dur=dur==0xffffffffu?0:(int)udiv32(dur,1000);meta_pos=(pos==0xffffffffu)?-1:(int)udiv32(pos,1000);meta_playing=play;meta_dirty=1;nav_note_real_playback(meta_playing,alert_now_ms());return;}
  if(pdu==0x20&&plen>=1){char previous_title[sizeof(meta_title)];copystr(previous_title,sizeof(previous_title),meta_title);int has_duration=0;u32 off=1,count=p[0];meta_title[0]=meta_artist[0]=meta_album[0]=0;for(u32 k=0;k<count&&off+8<=plen;k++){u32 id=be32(p+off);u16 cs=be16(p+off+4),ln=be16(p+off+6);off+=8;if(off+ln>plen)break;if(cs==106){if(id==1)meta_text(meta_title,sizeof(meta_title),p+off,ln);else if(id==2)meta_text(meta_artist,sizeof(meta_artist),p+off,ln);else if(id==3)meta_text(meta_album,sizeof(meta_album),p+off,ln);else if(id==7){has_duration=1;meta_dur=avrcp_duration_seconds(p+off,ln);}}off+=ln;}if(streq(meta_album,"CLIOPLAY-UPDATE")){if(!update_intercept())update_query();meta_hide_track();return;}if(updating){meta_hide_track();return;}if(streq(meta_album,"CLIOPLAY-NAV")){struct NavPacket np;if(nav_packet_parse_ex(meta_title,&np))nav_publish_ex(&np,meta_artist);else bt_log_append("NAV RX REJECTED\n");meta_hide_track();return;}if(nav_sender_fallback_meta()){if(!nav_fence_meta(alert_now_ms(),meta_artist)){nav_fenced=0;nav_replay_armed=0;nav_marker_seen=0;}bt_log_append("NAV SENDER FALLBACK METADATA HIDDEN\n");meta_hide_track();return;}nav_fenced=0;nav_replay_armed=0;nav_marker_seen=0;if(meta_title[0]||meta_artist[0]||meta_album[0])meta_link_stream=0;nav_note_real_playback(meta_playing,alert_now_ms());if(!streq(previous_title,meta_title)){meta_pos=-1;if(!has_duration)meta_dur=0;}meta_dirty=1;return;}
}

/* The daemon shares no auto-connect command file with the UI.  That means
 * manual CONNECT/PAIR/DISCONNECT/UNPAIR always wins over a pending boot attempt. */
static void auto_boot_cancel(void){auto_boot_state=AUTO_DONE;}
static void auto_boot_preempt(void){
  if(auto_boot_state==AUTO_CONNECTING){
    reconnect_wait_ticks=-1;reconnect_profile_ticks=-1;avrcp_close();
  }
  auto_boot_cancel();
}
static int auto_path_exists(const char*path){long fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;s_close((int)fd);return 1;}
static void auto_boot_service(u32 tick){
  if(auto_boot_state==AUTO_DONE)return;
  if(!saved_peer_valid||manual_block||hci_pair_armed||meta_connected||live_peer_valid||sigfd>=0||
     (auto_boot_state!=AUTO_CONNECTING&&avrcpfd>=0)){
    auto_boot_cancel();return;
  }
  if(auto_boot_state==AUTO_CONNECTING){
    /* If an authentication error or session teardown cancelled the underlying
     * reconnect, do not silently start another attempt. */
    if(reconnect_wait_ticks<0){reconnect_profile_ticks=-1;avrcp_close();auto_boot_cancel();return;}
    /* Profile-first is preferable on this old BlueZ stack.  One ACL fallback
     * is allowed if the phone has not answered after the initial grace. */
    if(!auto_acl_fallback&&tick-auto_started_tick>=80u&&avrcp_state!=2){
      auto_acl_fallback=1;hci_request("CONNECT",saved_peer);
      hci_log("AUTO RECONNECT ACL FALLBACK",saved_peer,-1);
    }
    return;
  }
  if(auto_boot_state==AUTO_WAIT_READY){
    if(tick>=600u){hci_log("AUTO RECONNECT BOOT READINESS TIMEOUT",0,-1);auto_boot_cancel();return;}
    /* A busy receiver can skip maintenance ticks. A deadline must not depend
     * on landing on an exact multiple of ten. */
    if(tick<auto_next_tick)return;auto_next_tick=tick+10u;
    /* Bluetooth readiness is the only boot barrier.  GPS and the framebuffer UI
     * start independently and must never delay restoration of the last phone. */
    if(hcifd<0||listenfd<0||ctrllistenfd<0||avr_sdpfd<0||!local_bdaddr_valid||
       !auto_path_exists(BT_BOOT_READY_PATH))return;
    auto_next_tick=tick+10u;auto_boot_state=AUTO_SETTLE;
    hci_log("AUTO RECONNECT BT CORE READY - EARLY SETTLE",saved_peer,-1);
    return;
  }
  if(tick<auto_next_tick)return;
  if(avrcpfd>=0){auto_boot_cancel();return;} /* incoming phone owns the link */
  if(!bond_restore_hcid(saved_peer)){
    hci_log("AUTO RECONNECT SAVED BOND MISSING",saved_peer,-1);
    status_set("BT REPAIR REQUIRED");auto_boot_cancel();return;
  }
  auto_attempts++;auto_acl_fallback=0;auto_started_tick=tick;
  reconnect_profile_ticks=0;reconnect_wait_ticks=250;avrcp_retry_at=0;
  auto_boot_state=AUTO_CONNECTING;
  status_set("BT RECONNECTING");
  hci_log(auto_attempts==1?"AUTO RECONNECT PROFILE-FIRST":"AUTO RECONNECT SECOND TRY",saved_peer,-1);
}
static void session_close(int keep_status){snd_close();avrcp_close();avrcp_delay_ticks=-1;reconnect_profile_ticks=-1;reconnect_wait_ticks=-1;if(mediafd>=0)s_close(mediafd);if(sigfd>=0)s_close(sigfd);mediafd=sigfd=-1;av_reset_stream();live_peer_valid=0;meta_connected=0;meta_playing=0;nav_ack_pending=0;nav_fenced=nav_replay_armed=nav_legacy_replays=nav_marker_seen=0;nav_fence_until=0;nav_resume_music=0;real_media_was_playing=0;nav_qr_active=0;nav_qr_until=0;nav_weather_active=0;nav_weather_until=0;if(saved_peer_valid)meta_device_set_addr(saved_peer);else meta_device_addr[0]=meta_device[0]=0;meta_dirty=1;if(!keep_status)status_set("BT WAIT PHONE");}
static int shutdown_requested(void){return auto_path_exists(SHUTDOWN_PATH);}
static void voice_release(void);
#include "call_transport.h"
#include "call_audio.h"
#include "messages.h"
static void audio_shutdown_cleanup(void){
 voice_stop();messages_stop();
 pb_clear();hf_close();s_unlink(CALL_STATUS);s_unlink(CALL_REQUEST);
 session_close(1);
 if(avr_sdpfd>=0){s_close(avr_sdpfd);avr_sdpfd=-1;}
 if(ctrllistenfd>=0){s_close(ctrllistenfd);ctrllistenfd=-1;}
 if(listenfd>=0){s_close(listenfd);listenfd=-1;}
 if(hcifd>=0){s_close(hcifd);hcifd=-1;}
}

/* clio040 command file is a single latest-command record; sequence prevents repeats. */
static void process_command(void){char b[96]={0};long fd=s_open(BT_CMD_PATH,O_RDONLY_,0);if(fd<0)return;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return;b[n]=0;u32 seq=0;if(!parse_uint0(b,&seq)||seq==command_seq_seen)return;command_seq_seen=seq;char*p=b;while(*p>='0'&&*p<='9')p++;while(*p==' '||*p=='\t')p++;
  if(starts0(p,"PLAY")){avrcp_passthrough(0x44);return;}if(starts0(p,"PAUSE")){nav_resume_music=0;real_media_was_playing=0;avrcp_passthrough(0x46);return;}if(starts0(p,"NEXT")){avrcp_passthrough(0x4b);return;}if(starts0(p,"PREV")){avrcp_passthrough(0x4c);return;}
  if(starts0(p,"PAIR")){auto_boot_preempt();if(hci_pair_armed){pair_pin_status();return;}manual_block=0;pair_pin_prepare();hci_pair_armed=1;hci_pair_ticks=600;hci_pin_peer_valid=0;{char l[40];l[0]=0;append_str(l,sizeof(l),"HCI PAIR ARMED 60S PIN ");append_str(l,sizeof(l),pair_pin);hci_log(l,0,-1);}if(pairing_policy_set(1)){hci_request("PAIR",0);}else{pair_policy_fallback=1;pair_policy_on=1;hci_request("PAIR_FALLBACK",0);}pair_pin_status();return;}
  if(starts0(p,"CONNECT")){auto_boot_preempt();u8 target[6];const u8*t=0;char*q=p+7;while(*q==' '||*q=='\t')q++;if(addr_parse(q,target))t=target;else if(saved_peer_valid)t=saved_peer;manual_block=0;if(!t){status_set("BT NO SAVED DEVICE");return;}if(hci_pair_armed){hci_pair_armed=0;hci_pair_ticks=0;pairing_policy_finish();}hci_pin_peer_valid=0;if(!bond_restore_hcid(t)){status_set("BT REPAIR REQUIRED");hci_log("PHONE RECONNECT NO SAVED KEY",t,-1);return;}if(live_peer_valid&&!addr_eq(t,live_peer)){hci_request("DISCONNECT",live_peer);session_close(1);}peer_save(t);hci_remote_name_request(t);avrcp_close();reconnect_profile_ticks=0;reconnect_wait_ticks=250;avrcp_retry_at=0;hci_log("PHONE RECONNECT PROFILE-FIRST+BOND",t,-1);status_set("BT RECONNECTING");return;}
  if(starts0(p,"DISCONNECT")){auto_boot_preempt();u8 target[6];const u8*t=live_peer_valid?live_peer:(saved_peer_valid?saved_peer:0);char*q=p+10;while(*q==' '||*q=='\t')q++;if(addr_parse(q,target))t=target;manual_block=1;if(hci_pair_armed){hci_pair_armed=0;hci_pair_ticks=0;pairing_policy_finish();}if(t)hci_request("DISCONNECT",t);if(!t||(live_peer_valid&&addr_eq(t,live_peer)))session_close(1);status_set("BT DISCONNECTED");device_list_write();return;}
  if(starts0(p,"UNPAIR")){auto_boot_preempt();u8 target[6];const u8*t=saved_peer_valid?saved_peer:0;char*q=p+6;while(*q==' '||*q=='\t')q++;if(addr_parse(q,target))t=target;manual_block=1;if(hci_pair_armed){hci_pair_armed=0;hci_pair_ticks=0;pairing_policy_finish();}if(t){u8 oldpeer[6];memcopy(oldpeer,t,6);bond_remove(oldpeer);device_name_remove(oldpeer);hcid_db_update(oldpeer,0,0,0);hci_request("UNPAIR",oldpeer);if(live_peer_valid&&addr_eq(oldpeer,live_peer))session_close(1);if(saved_peer_valid&&addr_eq(oldpeer,saved_peer)){u8 r[MAX_BONDS][BOND_REC_SIZE];int c=bond_read(r);if(c>0)peer_save(r[0]);else peer_clear();}}device_list_write();status_set("BT DEVICE FORGOTTEN");return;}
}

static int make_listener_psm(u16 psm){int l=bt_socket();if(l<0)return-1;bt_secure(l);if(bt_bind_psm(l,psm)<0||bt_listen(l)<0){s_close(l);return-1;}return l;}
static void accept_avdtp(void){u8 peer[6];int c=bt_accept_peer(listenfd,peer);if(c<0)return;
  /* Security was configured on the listening PSM before listen().  Do not
   * re-apply L2CAP_LM to an already accepted channel on this old kernel. */
  if(manual_block){hci_log("AVDTP ACCEPT BLOCKED",peer,-1);s_close(c);return;}
  if(sigfd<0){sigfd=c;memcopy(live_peer,peer,6);live_peer_valid=1;peer_save(peer);meta_connected=1;meta_dirty=1;reconnect_profile_ticks=-1;reconnect_wait_ticks=-1;if(hci_pair_armed){hci_pair_armed=0;hci_pair_ticks=0;pairing_policy_finish();}av_reset_stream();status_set("BT CONNECTED");hci_remote_name_request(peer);device_list_write();hci_log("AVDTP SIGNAL ACCEPT",peer,-1);return;}
  if(mediafd<0&&av_opened&&live_peer_valid&&addr_eq(peer,live_peer)){mediafd=c;hci_log("AVDTP MEDIA ACCEPT",peer,-1);return;}
  hci_log("AVDTP EXTRA CHANNEL REJECT",peer,av_opened?1:0);s_close(c);
}
static void accept_avrcp(void){u8 peer[6];int c=bt_accept_peer(ctrllistenfd,peer);if(c<0)return;if(manual_block){s_close(c);return;}int known=bond_find(peer,0,0);int ok=(live_peer_valid&&addr_eq(peer,live_peer))||(!live_peer_valid&&((saved_peer_valid&&addr_eq(peer,saved_peer))||known));if(!ok){s_close(c);return;}if(!live_peer_valid){memcopy(live_peer,peer,6);live_peer_valid=1;peer_save(peer);meta_connected=1;meta_dirty=1;}hci_remote_name_request(peer);if(avrcpfd>=0)s_close(avrcpfd);avrcpfd=c;s_fcntl(avrcpfd,F_SETFL,O_NONBLOCK_);avrcp_state=2;avrcp_retry_at=0;hci_log("AVRCP ACCEPTED",peer,-1);reconnect_profile_ready(peer);avrcp_on_ready();}

static void audio_source_refresh(void){
 int en=source_enabled();if(en!=source_active)sbc_resume_reset=1;
 source_active=en;if(!en&&sndfd>=0)snd_close();
 if(av_started)status_set(!en||media_audio_idle?"BT CONNECTED":(snd_started?"BT STREAMING":"BT BUFFERING"));
}
static void audio_playback_service(u32 now){
 /* Cue generation owns its existing window, including already queued tails. */
 if(sndfd<0||!snd_feed_valid||alert_idle_until||chime_active(&camera_chime))return;
 if(!audio_idle_expired(now,snd_feed_at,snd_feed_bytes,snd_output_bps))return;
 snd_close();media_audio_idle=1;sbc_resume_reset=1;status_set("BT CONNECTED");
}
static void audio_profile_service(u32 now){
 static struct AudioPeriodic window;static u32 packets,frames,maintenance,underruns,drops,epoch;
 int enabled=debug_enabled();
 if(!enabled){audio_profile_on=0;window.initialized=0;audio_packet_max_ms=0;return;}
 if(!audio_profile_on||epoch!=media_epoch){epoch=media_epoch;audio_profile_on=1;audio_packet_max_ms=0;window.at=now;window.initialized=1;
  packets=media_packets;frames=media_frames;maintenance=audio_maintenance_runs;underruns=snd_underruns;drops=snd_pcm_drops;return;}
 if(!audio_periodic(&window,now,5000u))return;
 char b[224]="AUDIO 5S PACKETS=";append_uint(b,sizeof(b),media_packets-packets);
 append_str(b,sizeof(b)," FRAMES=");append_uint(b,sizeof(b),media_frames-frames);
 append_str(b,sizeof(b)," MAINT=");append_uint(b,sizeof(b),audio_maintenance_runs-maintenance);
 append_str(b,sizeof(b)," MAX_PACKET_MS=");append_uint(b,sizeof(b),audio_packet_max_ms);
 append_str(b,sizeof(b)," UNDERRUNS=");append_uint(b,sizeof(b),snd_underruns-underruns);
 append_str(b,sizeof(b)," DROPS=");append_uint(b,sizeof(b),snd_pcm_drops-drops);append_char(b,sizeof(b),'\n');bt_log_append(b);
 packets=media_packets;frames=media_frames;maintenance=audio_maintenance_runs;underruns=snd_underruns;drops=snd_pcm_drops;audio_packet_max_ms=0;
}
static void serve(void){
 int ready=s_open("/tmp/clupd.audio",O_WRONLY_|O_CREAT_|O_TRUNC_,0600);
 if(ready>=0){s_write(ready,"A",1);s_close(ready);}
 long prio=s_audio_priority();bt_log_append("CLIOPLAY " CLIOPLAY_VERSION " BLUETOOTH AUDIO START\n");peer_load();local_bdaddr_load();meta_write();status_set("BT WAIT PHONE");hcifd=hci_raw_open();if(hcifd<0)hci_log("HCI MONITOR OPEN FAIL",0,-1);if(saved_peer_valid)bond_restore_hcid(saved_peer);device_list_write();hci_log("AVRCP SDP / MULTI-DEVICE BONDS / BUFFERED AUDIO / EARLY PHONE RECONNECT",0,-1);hci_log(prio<0?"AUDIO PRIORITY -4 REQUEST DENIED, UNCHANGED":"AUDIO PRIORITY -4 SET",0,-1);u32 tick=0;struct AudioPeriodic maintenance={0},status_poll={0},metadata_poll={0};for(;;){
    u32 now=alert_now_ms(),steps=audio_periodic(&maintenance,now,100u);
    update_service(now,steps);
    if(!updating)nav_ack_service(now);
    if(steps){
    if(shutdown_requested()){bt_log_append("BT SHUTDOWN REQUESTED\n");audio_shutdown_cleanup();return;}
    tick+=steps;audio_maintenance_runs++;
    /* Service due voice frames between maintenance stages. Avoid
     * periodic music diagnostics and metadata queries during SCO. */
    if(voice_fd>=0)voice_deadline(alert_now_ms(),0);
    else audio_profile_service(now);
    if(listenfd<0){listenfd=make_listener_psm(PSM_AVDTP);if(listenfd<0){status_set("BT L2CAP ERR");s_nanosleep(1,0);continue;}}
    if(ctrllistenfd<0){ctrllistenfd=make_listener_psm(PSM_AVRCP);if(ctrllistenfd>=0){hci_log("AVRCP LISTEN PSM17 READY",0,-1);avrcp_listen_warned=0;}else if(!avrcp_listen_warned){hci_log("AVRCP LISTEN PSM17 FAIL",0,-1);avrcp_listen_warned=1;}}
    if(ctrllistenfd>=0&&avr_sdpfd<0&&tick>=avrcp_sdp_retry_at){if(!avrcp_sdp_register())avrcp_sdp_retry_at=tick+50;}
    /* Charge elapsed time only to timers that already existed. A command or
     * boot reconnect started below must receive its full new timeout even
     * after a long scheduling stall. */
    reconnect_profile_ticks=audio_countdown(reconnect_profile_ticks,steps);
    reconnect_wait_ticks=audio_countdown(reconnect_wait_ticks,steps);
    avrcp_delay_ticks=audio_countdown(avrcp_delay_ticks,steps);
    if(hci_pair_ticks>0){hci_pair_ticks=audio_countdown(hci_pair_ticks,steps);if(hci_pair_ticks==0&&hci_pair_armed){hci_pair_armed=0;hci_log("HCI PAIR/RECONNECT WINDOW EXPIRED",0,-1);pairing_policy_finish();}}
    process_command();
    call_service(now);
    if(voice_fd>=0)voice_deadline(alert_now_ms(),0);
    pb_service(now);
    hf_call_busy=hf.status.state>=CALL_RING||hf.status.busy;
    auto_boot_service(tick);
    if(reconnect_profile_ticks==0&&!manual_block&&saved_peer_valid&&!meta_connected){avrcp_open(tick);if(avrcp_state==2){reconnect_profile_ticks=-1;}else if(avrcp_state==1){reconnect_profile_ticks=-1;hci_log("AVRCP RECONNECT PROFILE PENDING",saved_peer,-1);}else reconnect_profile_ticks=20;}
    if(reconnect_wait_ticks==0&&!meta_connected){
      reconnect_wait_ticks=-1;reconnect_profile_ticks=-1;
      if(auto_boot_state==AUTO_CONNECTING){
        avrcp_close();
        if(auto_attempts<2){auto_boot_state=AUTO_RETRY_WAIT;auto_next_tick=tick+120u;
          hci_log("AUTO RECONNECT PHONE NOT READY - ONE DELAYED RETRY",saved_peer,-1);}
        else{auto_boot_cancel();hci_log("AUTO RECONNECT STOPPED - PHONE UNAVAILABLE",saved_peer,-1);}
        status_set("BT WAIT PHONE");
      }else{status_set("BT REPAIR REQUIRED");hci_log("PHONE RECONNECT PROFILE TIMEOUT REPAIR REQUIRED",saved_peer_valid?saved_peer:0,-1);}
    }
    if(avrcp_delay_ticks==0&&meta_connected&&!manual_block){avrcp_open(tick);if(avrcp_state)avrcp_delay_ticks=-1;}
    else if(avrcp_delay_ticks<0&&meta_connected&&avrcp_state==0&&av_started&&!manual_block&&tick>=avrcp_retry_at)avrcp_open(tick);
    audio_source_refresh();
    voice_service(now);messages_service(now);
    if(!updating){alert_service();if(voice_fd<0)audio_playback_service(now);}
    if(nav_qr_active&&(s32)(now-nav_qr_until)>=0){nav_qr_active=0;nav_qr_until=0;}
    if(voice_fd<0&&meta_connected&&avrcp_state==2){
      if(audio_periodic(&status_poll,now,1000u))avrcp_get_status();
      if(audio_periodic(&metadata_poll,now,(nav_qr_active||nav_weather_active)?100u:(updating||(wake_pending&&now-wake_at<8000u)||(nav_fenced&&(s32)(now-nav_fence_until)<0))?200u:3000u))avrcp_get_meta();
    }else{status_poll.initialized=metadata_poll.initialized=0;}
    if(meta_dirty)meta_write();
    device_list_service();
    }
    struct pollfd0 pf[8];int np=0,ih=-1,il=-1,ir=-1,is=-1,im=-1,ic=-1,idl=-1,idv=-1;
    if(voice_listener>=0){idl=np;pf[np++]=(struct pollfd0){voice_listener,POLLIN,0};}
    if(voice_fd>=0){idv=np;pf[np++]=(struct pollfd0){voice_fd,POLLIN,0};}
    if(hcifd>=0){ih=np;pf[np].fd=hcifd;pf[np].events=POLLIN;pf[np].revents=0;np++;}
    il=np;pf[np].fd=listenfd;pf[np].events=POLLIN;pf[np].revents=0;np++;if(ctrllistenfd>=0){ir=np;pf[np].fd=ctrllistenfd;pf[np].events=POLLIN;pf[np].revents=0;np++;}
    if(sigfd>=0){is=np;pf[np].fd=sigfd;pf[np].events=POLLIN;pf[np].revents=0;np++;}
    if(mediafd>=0){im=np;pf[np].fd=mediafd;pf[np].events=POLLIN;pf[np].revents=0;np++;}
    if(avrcpfd>=0){ic=np;pf[np].fd=avrcpfd;pf[np].events=POLLIN|(avrcp_state==1?POLLOUT:0);pf[np].revents=0;np++;}
    /* A media packet may wake poll every few milliseconds. Only socket work
     * runs at that rate; maintenance remains on its 100 ms wall-clock schedule. */
    int poll_wait=audio_periodic_wait(&maintenance,alert_now_ms(),100u);
    if(nav_ack_pending&&poll_wait>10)poll_wait=10;
    if(idv>=0)poll_wait=voice_deadline(alert_now_ms(),poll_wait);
    long pr=s_poll(pf,(u32)np,poll_wait);
    if(pr<0){hci_log("POLL ERROR",0,(int)(-pr));s_nanosleep(0,50000000);continue;}if(pr==0)continue;
    if(ih>=0&&(pf[ih].revents&POLLIN))hci_event_service();
    if(idl>=0&&voice_listener>=0){if(pf[idl].revents&POLLIN)voice_accept(alert_now_ms());if(voice_listener>=0&&(pf[idl].revents&(POLLERR|POLLHUP|POLLNVAL))){s_close(voice_listener);voice_listener=-1;}}
    if(idv>=0&&voice_fd>=0){if(pf[idv].revents&POLLIN)voice_read();if(voice_fd>=0&&(pf[idv].revents&(POLLHUP|POLLERR|POLLNVAL)))voice_stop();}
    if(il>=0&&(pf[il].revents&POLLIN))accept_avdtp();if(ir>=0&&ctrllistenfd>=0&&(pf[ir].revents&POLLIN))accept_avrcp();
    if(is>=0&&sigfd>=0&&(pf[is].revents&POLLIN)){u8 b[512];long n=s_read(sigfd,b,sizeof(b));if(n<=0){hci_log("AVDTP SIGNAL READ CLOSE",live_peer_valid?live_peer:0,(int)(n<0?-n:0));session_close(0);continue;}av_signal(sigfd,b,(int)n);}
    if(is>=0&&sigfd>=0&&(pf[is].revents&(POLLERR|POLLHUP|POLLNVAL))){hci_log("AVDTP SIGNAL POLL CLOSE",live_peer_valid?live_peer:0,(int)pf[is].revents);session_close(0);continue;}
    if(im>=0&&mediafd>=0&&(pf[im].revents&POLLIN)){u8 b[2048];long n=s_read(mediafd,b,sizeof(b));if(n<=0){hci_log("AVDTP MEDIA READ CLOSE",live_peer_valid?live_peer:0,(int)(n<0?-n:0));s_close(mediafd);mediafd=-1;av_started=0;snd_close();meta_playing=0;meta_dirty=1;status_set("BT CONNECTED");}else media_packet(b,(int)n);}
    if(im>=0&&mediafd>=0&&(pf[im].revents&(POLLERR|POLLHUP|POLLNVAL))){hci_log("AVDTP MEDIA POLL CLOSE",live_peer_valid?live_peer:0,(int)pf[im].revents);s_close(mediafd);mediafd=-1;av_started=0;snd_close();meta_playing=0;meta_dirty=1;status_set("BT CONNECTED");}
    if(ic>=0&&avrcpfd>=0){
      if(avrcp_state==1&&(pf[ic].revents&POLLOUT))avrcp_connect_finish(tick);
      if(avrcp_state==2&&(pf[ic].revents&POLLIN)){u8 b[512];long n=s_read(avrcpfd,b,sizeof(b));if(n<=0){hci_log("AVRCP READ CLOSE",live_peer_valid?live_peer:0,(int)(n<0?-n:0));avrcp_close();avrcp_retry_at=tick+50;}else{avrcp_parse(b,(int)n);if(meta_dirty)meta_write();}}
      if(avrcpfd>=0&&(pf[ic].revents&(POLLERR|POLLHUP|POLLNVAL))){hci_log("AVRCP POLL CLOSE",live_peer_valid?live_peer:0,(int)pf[ic].revents);avrcp_close();avrcp_retry_at=tick+50;}
    }
  }}

#ifndef HOST_TEST
__attribute__((noreturn)) void _start(void){memzero(status_last,sizeof(status_last));s_unlink(CAMERA_ALERT_PATH);s_unlink(BT_STATUS_PATH);s_unlink(BT_META_PATH);s_unlink(BT_NAV_PATH);s_unlink(BT_NAV_TMP_PATH);s_unlink(BT_NAV_ACK_PATH);s_unlink(BT_HCI_PATH);serve();s_exit(0);}
#endif

#else
/* Host decoder validation: read the entire SBC stream, not just one chunk. */
int main(int argc,char**argv){if(argc!=3)return 2;FILE*fi=fopen(argv[1],"rb"),*fo=fopen(argv[2],"wb");if(!fi||!fo)return 3;u8 in[8192];u32 have=0;struct SbcState s;struct SbcFrame f;memzero(&s,sizeof(s));for(;;){size_t got=fread(in+have,1,sizeof(in)-have,fi);have+=(u32)got;u32 off=0;while(off<have){int u=sbc_decode(in+off,have-off,&s,&f);if(u>0){off+=(u32)u;for(int i=0;i<128;i++){fwrite(&f.pcm[0][i],2,1,fo);fwrite(&f.pcm[1][i],2,1,fo);}continue;}if(u==-1){off++;continue;}break;}if(off){for(u32 i=off;i<have;i++)in[i-off]=in[i];have-=off;}if(!got)break;if(have==sizeof(in)){/* invalid/unsupported frame cannot wedge validation */for(u32 i=1;i<have;i++)in[i-1]=in[i];have--;}}fclose(fi);fclose(fo);return 0;}
#endif
