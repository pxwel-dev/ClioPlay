// Streaming receiver. Only the sync search runs outside packet boundaries.
// Caller supplies update_packet() and resets the state when arming.
struct UpdateRx {
 s16 ring[128], symbol[80];
 int gain,robust,first, pos, best, wait, sample, symbols;
 s32 re[24], im[24];
 s32 score[16];
 u16 trace[4180];
 u8 bytes[520];
};
static void update_packet(const u8 *bytes);
static void update_bit(struct UpdateRx *r,int at,int a,int b){
 static const u8 code[32]={0,3,1,2,2,1,3,0,2,1,3,0,0,3,1,2,3,0,2,1,1,2,0,3,1,2,0,3,3,0,2,1};
 int metric[4]={a+b,b-a,a-b,-a-b},next[16];
 unsigned mask=0;
 for(int i=0;i<16;i++){
  int lo=r->score[i>>1]+metric[code[i]],hi=r->score[8+(i>>1)]+metric[code[16+i]];
  if(hi>lo)mask|=1u<<i;
  next[i]=hi>lo?hi:lo;
 }
 r->trace[at]=mask;
 for(int i=0;i<16;i++)r->score[i]=next[i];
}
static void update_sample(struct UpdateRx *r,s16 x){
 static const s16 cosine[64]={
256,255,251,245,237,226,213,198,181,162,142,121,98,74,50,25,0,-25,-50,-74,-98,-121,-142,-162,-181,-198,-213,-226,-237,-245,-251,-255,-256,-255,-251,-245,-237,-226,-213,-198,-181,-162,-142,-121,-98,-74,-50,-25,0,25,50,74,98,121,142,162,181,198,213,226,237,245,251,255};
 static const signed char sync[128]={
-1,1,-1,-1,1,-1,1,-1,-1,1,1,-1,-1,-1,1,-1,-1,1,-1,1,-1,-1,1,-1,-1,1,-1,1,-1,1,-1,1,1,1,1,-1,-1,-1,-1,-1,1,-1,-1,-1,-1,-1,1,-1,-1,1,-1,1,1,1,1,1,1,-1,-1,-1,-1,-1,-1,-1,1,-1,1,1,-1,1,-1,1,-1,1,1,1,1,1,-1,1,1,1,1,-1,1,1,-1,-1,-1,-1,-1,1,1,-1,-1,-1,1,-1,1,-1,1,1,1,-1,1,1,-1,-1,1,1,-1,1,1,1,-1,-1,-1,-1,1,-1,1,1,1,-1,1,1,1,1,};
 if(!r->symbols){
  r->ring[r->pos]=x;r->pos=(r->pos+1)&127;
  int corr=0,level=0,signs=0;
  for(int i=0;i<128;i++){
   int v=r->ring[(r->pos+i)&127];
   signs+=sync[i]*((v>0)-(v<0));corr+=sync[i]*v;level+=v<0?-v:v;
  }
  int inverse=corr<0;
  if(inverse)corr=-corr;
  if((signs>50||signs< -50)&&level>128*60&&corr>level*6/10&&corr>r->best){
   // Normalise from the known preamble level. Bound the DFT input even
   // if the volume changes abruptly between sync and payload.
   r->gain=1;
   while(level*r->gain<128*6000&&r->gain<64)r->gain*=2;
   r->robust=inverse;
   r->best=corr;r->wait=33;
  }
  if(r->wait&&!--r->wait){
   r->best=0;r->symbols=1;r->sample=0;
   for(int i=0;i<520;i++)r->bytes[i]=0;
  }
  return;
 }
 int scaled=x*r->gain;
 r->symbol[r->sample++]=scaled>32767?32767:scaled< -32768?-32768:scaled;
 if(r->sample!=(r->robust?80:68))return;
 r->sample=0;
 for(int j=0;j<(r->robust?20:24);j++){
  int bin=3+(r->robust?(j*7)%20:(j*7)%24);
  s32 re=0,im=0;
  for(int i=0;i<64;i++){
   int a=i*bin,v=r->symbol[i+(r->robust?8:2)];
   re+=v*cosine[a&63];im+=v*cosine[(a+16)&63];
  }
  re>>=18;im>>=18;
  if(r->symbols>1){
   int dot=re*r->re[j]+im*r->im[j],cross=im*r->re[j]-re*r->im[j];
   int pair=(r->symbols-2)*(r->robust?20:24)+j;
   // Inverted sync selects the full rate-1/2 code for weak links.
   // For rate 2/3 restore each omitted parity with a zero likelihood.
   if(r->robust)update_bit(r,pair,(dot-cross)>>6,(dot+cross)>>6);
   else for(int k=0;k<2;k++){
    int bit=2*pair+k,at=2*(bit/3);
    if(at>=4180)break;
    int soft=(dot+(k?cross:-cross))>>6;
    if(bit%3==0)r->first=soft;
    else if(bit%3==1)update_bit(r,at,r->first,soft);
    else update_bit(r,at+1,soft,0);
   }
  }
  r->re[j]=re;r->im[j]=im;
 }
 if(++r->symbols==(r->robust?211:133)){
  r->symbols=0;
  int state=0;
  for(int i=4179;i>=0;i--){
   if(i<4160)r->bytes[i>>3]|=(state&1)<<(i&7);
   state=(state>>1)|(((r->trace[i]>>state)&1)<<3);
  }
  for(int i=0;i<16;i++)r->score[i]=0;
  u32 crc=~0u;
  for(int i=0;i<520;i++){
   crc^=r->bytes[i];
   for(int b=0;b<8;b++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
  }
  if(crc==0xdebb20e3u)update_packet(r->bytes);
 }
}
