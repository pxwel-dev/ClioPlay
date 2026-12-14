/* Exercise actual SBC unpacking, matched filter, error correction and group
 * recovery in a scratch directory. No device or system audio is accessed. */
#define HOST_TEST
#define main host_decode_main
#include "../clio843/src/clioa2dp.c"
#undef main
#define main feedback_main
#include "update_feedback.c"
#undef main
#include <time.h>

int main(int argc,char **argv){
 int baseline=argc==2&&!strcmp(argv[1],"music");
 int mono=argc==2&&!strcmp(argv[1],"mono");
 struct SbcFrame f;
 struct SbcState synth={0};
 u8 frame[256];
 volatile unsigned checksum=0;
 int groups=0,frames=0;
 update_fd=open("received",O_CREAT|O_TRUNC|O_RDWR,0600);
 assert(update_fd>=0);
 update_mode(!mono,!mono);
 clock_t start=clock();
 while(fread(frame,1,4,stdin)==4){
  int bytes=((frame[1]>>2&3)==SBC_JOINT?13:12)+2*frame[2];
  if(bytes<12||bytes>256||fread(frame+4,1,bytes-4,stdin)!=(size_t)bytes-4)return 2;
  if(baseline){
   if(sbc_decode(frame,bytes,&synth,&f)!=bytes)return 3;
   for(int j=0;j<128;j++)checksum^=pcm_word(f.pcm[0][j],f.pcm[1][j]);
  }else{
   if(mono){
    if(sbc_decode(frame,bytes,&synth,&f)!=bytes)return 4;
    for(int i=0;i<128;i++)update_sample(&update_rx,f.pcm[0][i]);
   }else{
    if(sbc_unpack(frame,bytes,&f)!=bytes)return 4;
    for(int i=0;i<16;i++)sub_block(&sub_rx,f.sb[i]);
   }
   if(reply_left){groups++;reply_left=0;}
  }
  frames++;
 }
 fprintf(stderr,"%s: %d SBC frames, %.3f host CPU seconds, %d feedback requests, %d packets\n",
  baseline?"Music":mono?"Mono modem":"Stereo modem",frames,(clock()-start)/(double)CLOCKS_PER_SEC,groups,update_received);
 close(update_fd);
 return 0;
}
