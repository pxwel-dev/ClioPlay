/* Stereo pulse-amplitude modem. Input is one unpacked block of SBC samples,
 * before the synthesis filter bank. Using the fused matched filter avoids
 * reconstructing PCM, carrier transforms and Viterbi decoding. */
#include "subband_filters.h"
struct SubRx {
 s16 history[2][32*5];  /* doubled 16-block ring */
 s32 training[2][256];
 u32 block;
 int phase,remaining,bits,bit,warmup;
 s32 gain[2],timing,decision[2],residual[2];
 u8 code[576];
};
static void update_packet(const u8 *bytes);
static u8 rs_exp[510],rs_log[256];
static void rs_init(void){
 if(rs_exp[0])return;
 unsigned v=1;
 for(int i=0;i<255;i++){
  rs_exp[i]=rs_exp[i+255]=v;
  rs_log[v]=i;
  v=(v<<1)^((v&128)?0x11d:0);
 }
}
static u8 rs_mul(u8 a,u8 b){return (a&&b)?rs_exp[rs_log[a]+rs_log[b]]:0;}
static u8 rs_div(u8 a,u8 b){return a?rs_exp[255+rs_log[a]-rs_log[b]]:0;}
static u8 rs_eval(const u8 *p,int degree,u8 x){
 u8 v=p[degree];
 while(degree)v=rs_mul(v,x)^p[--degree];
 return v;
}
// Berlekamp-Massey, Chien search and Forney magnitudes for roots 0..13.
// Rows are interleaved at byte granularity. CRC32 gates all repaired data.
static int rs_repair(u8 *row){
 u8 synd[14]={0},locator[15]={1},prev[15]={1};
 int nonzero=0;
 for(int i=0;i<14;i++){
  for(int j=0;j<144;j++)synd[i]=rs_mul(synd[i],rs_exp[i])^row[4*j];
  nonzero|=synd[i];
 }
 if(!nonzero)return 1;
 int degree=0,shift=1;
 u8 scale=1;
 for(int i=0;i<14;i++){
  u8 d=synd[i];
  for(int j=1;j<=degree;j++)d^=rs_mul(locator[j],synd[i-j]);
  if(!d){shift++;continue;}
  u8 old[15],factor=rs_div(d,scale);
  for(int j=0;j<15;j++)old[j]=locator[j];
  for(int j=shift;j<15;j++)locator[j]^=rs_mul(factor,prev[j-shift]);
  if(2*degree<=i){
   degree=i+1-degree;
   if(degree>7)return 0;
   for(int j=0;j<15;j++)prev[j]=old[j];
   scale=d;shift=1;
  }else shift++;
 }
 u8 omega[7]={0},deriv[7]={0};
 for(int i=0;i<degree;i++){
  for(int j=0;j<=i;j++)omega[i]^=rs_mul(locator[j],synd[i-j]);
  if(!(i&1))deriv[i]=locator[i+1];
 }
 int found=0;
 for(int i=0;i<144;i++){
  u8 inv=rs_exp[255-i];
  if(rs_eval(locator,degree,inv))continue;
  u8 denom=rs_mul(inv,rs_eval(deriv,degree-1,inv));
  if(!denom)return 0;
  row[4*(143-i)]^=rs_div(rs_eval(omega,degree-1,inv),denom);
  found++;
 }
 return found==degree;
}
static int sub_valid(const u8 *data){
 u32 crc=~0u;
 for(int i=0;i<520;i++){
  crc^=data[i];
  for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
 }
 return crc==0xdebb20e3u;
}
static void sub_finish(struct SubRx *r){
 if(!sub_valid(r->code)){
  rs_init();
  for(int i=0;i<4;i++)if(!rs_repair(r->code+i))return;
  if(!sub_valid(r->code))return;
 }
 update_packet(r->code);
}
static int sub_dot(const struct SubRx *r,int ch,int block,int phase){
 const s16 *p=r->history[ch]+5*(block&15),*t=sub_filter[phase];
 int sum=0;
 for(int i=0;i<50;i+=5)
  sum+=p[i]*t[i]+p[i+1]*t[i+1]+p[i+2]*t[i+2]+p[i+3]*t[i+3]+p[i+4]*t[i+4];
 return sum>>9;
}
static int sub_correlate(const struct SubRx *r,int ch,int end){
 static const signed char sync[64]={
-1,1,-1,-1,1,-1,1,-1,-1,1,1,-1,-1,-1,1,-1,-1,1,-1,1,-1,-1,1,-1,-1,1,-1,1,-1,1,-1,1,1,1,1,-1,-1,-1,-1,-1,1,-1,-1,-1,-1,-1,1,-1,-1,1,-1,1,1,1,1,1,1,-1,-1,-1,-1,-1,-1,-1, };
 int sum=0;
 for(int i=0;i<64;i++)sum+=sync[i]*r->training[ch][(end-126+2*i)&255];
 return sum;
}
// Seek a local correlation peak, then estimate fractional sample timing
// from the adjacent phases. Track both channel gains independently.
static int sub_sync(struct SubRx *r,int end){
 int mid=sub_correlate(r,0,end);
 if(mid<64*120)return 0;
 int left=sub_correlate(r,0,end-1),right=sub_correlate(r,0,end+1);
 if(mid*5<left*4||mid*5<right*4)return 0;
 int energy=0,active=0;
 for(int i=0;i<64;i++){
  int x=r->training[0][(end-i*2)&255];
  int amp=x<0?-x:x;energy+=amp;active+=amp>mid/256;
 }
 if(active<38||mid*10<energy*7)return 0;
 int cross=sub_correlate(r,1,end);
 if(cross<0)r->bits=2,cross=-cross;
 else r->bits=3;
 if(cross<mid/4||cross>mid*4)return 0;
 int polarity=r->bits==2?-1:1;
 left+=polarity*sub_correlate(r,1,end-1);
 right+=polarity*sub_correlate(r,1,end+1);
 int den=2*(mid+cross)-left-right;
 if(mid+cross<left||mid+cross<=right||den<=0)return 0;
 // Halve before scaling so even full-scale, unrelated audio stays
 // within signed ARM arithmetic.
 if(den<2)return 0;
 int offset=(8*((right-left)/2)+(right>left?den/4:-den/4))/(den/2);
 if(offset< -8||offset>8)return 0;
 r->phase=end*16+offset+32;
 r->timing=0;
 for(int c=0;c<2;c++)r->decision[c]=r->residual[c]=0;
 r->remaining=2304/r->bits;r->bit=0;
 int factor=r->bits==3?4583:2236;
 // Correct attenuation when sampling the calibration peak off centre.
 int gain=mid+offset*((right-left)/128);
 r->gain[0]=((gain>>4)*256)/factor;
 r->gain[1]=((cross>>4)*256)/factor+(r->gain[0]-((mid>>4)*256)/factor);
 return 1;
}
static void sub_symbol(struct SubRx *r,int ch,int sample){
 int gain=r->gain[ch];
 int v=sample,level=0;
 int threshold=(1<<(r->bits-1));
 for(int step=threshold;step;step>>=1){
  if(v>=0){level|=step;v-=gain*step;}
  else v+=gain*step;
 }
 // Decision-directed Mueller and Muller clock recovery. Clip outliers
 // so a lost sample cannot pull the timing loop across multiple symbols.
 int decision=level*2+1-(1<<r->bits);
 if(v>gain)v=gain;
 if(v< -gain)v=-gain;
 r->timing+=r->decision[ch]*v-decision*r->residual[ch];
 r->decision[ch]=decision;r->residual[ch]=v;
 int gray=level^(level>>1);
 int at=r->bit>>3,shift=r->bit&7;
 if(!shift)r->code[at]=0;
 r->code[at]|=gray<<shift;
 if(shift+r->bits>8)r->code[at+1]=gray>>(8-shift);
 r->bit+=r->bits;
}
static void sub_block(struct SubRx *r,const s32 sb[2][8]){
 int slot=r->block++&15;
 for(int ch=0;ch<2;ch++)for(int i=0;i<5;i++){
  int v=sb[ch][i];
  r->history[ch][5*slot+i]=r->history[ch][5*slot+i+80]=
    v>32767?32767:v< -32768?-32768:v;
 }
 // The last ten subband rows form one matched-filter window.
 int block=(slot+7)&15;
 if(!r->remaining){
  // The pilot spans 16 blocks. Accumulate its samples before searching.
  if(r->warmup<16)r->warmup++;
  for(int i=0;i<8;i++){
   int t=((r->block-10u)&31u)*8+i;
   for(int ch=0;ch<2;ch++)r->training[ch][t]=sub_dot(r,ch,block,i*16);
   if(r->warmup==16&&sub_sync(r,t+255))break;
  }
 }
 while(r->remaining){
  int source=(r->phase>>7)&15;
  if(source==((block+1)&15))break;
  for(int ch=0;ch<2;ch++)sub_symbol(r,ch,sub_dot(r,ch,source,r->phase&127));
  r->phase+=32;
  if((r->remaining&63)==1){
   int limit=(r->gain[0]+r->gain[1])*(r->bits==3?48:13);
   if(r->timing>limit)r->phase++;
   else if(r->timing< -limit)r->phase--;
   r->timing=0;
  }
  if(!--r->remaining){
   sub_finish(r);r->warmup=0;
   for(int i=0;i<256;i++)r->training[0][i]=r->training[1][i]=0;
  }
 }
}
