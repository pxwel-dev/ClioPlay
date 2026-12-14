/* Production receiver with in-memory AVRCP and local, isolated file I/O. */
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
typedef uint8_t u8;
typedef int16_t s16;
typedef int32_t s32;
typedef uint16_t u16;
typedef uint32_t u32;
#define O_RDONLY_ O_RDONLY
#define O_RDWR_ O_RDWR
#define O_WRONLY_ O_WRONLY
#define O_CREAT_ O_CREAT
#define O_TRUNC_ O_TRUNC
#define s_open(path,flags,mode) open((path)+5,flags,mode)
#define s_close close
#define s_write write
#define s_read read
#define s_rename(a,b) rename((a)+5,(b)+5)
#define sc3(n,fd,pos,mode) lseek(fd,pos,mode)
#define snd_close() ((void)0)
#define streq(a,b) (!strcmp(a,b))
#define starts0(a,b) (!strncmp(a,b,strlen(b)))
#define slen strlen
#define memzero(p,n) memset(p,0,n)
#define copystr(p,n,s) snprintf(p,n,"%s",s)
static unsigned now,alert_last_media;
static unsigned alert_now_ms(void){return now;}
static const char *meta_artist="ClioPlay Link",*meta_title,*meta_album="CLIOPLAY-UPDATE";
static int meta_connected=1,live_peer_valid=1,av_started=1,bonded=1;
static u8 live_peer[6]={1};
#define addr_eq(a,b) (!memcmp(a,b,6))
#define bond_find(a,b,c) bonded
#include "../clio843/src/update/receive.h"
#define s_unlink(p) unlink((p)+5)
#define s_now_ms alert_now_ms
#define TS_NONE 0
#define UPD_ARM 1
#define UPDATE_PENDING 1
#define UPDATE_TRIAL 2
#define update_marker(which) (blocked==(which))
#define gps_stationary_now(t) parked
static int ts_mode,hw_bluetooth_enabled=1,parked=1,blocked,update_state;
#include "../clio843/src/update/request.h"
static int responses,mask;
static void avrcp_passthrough(u8 op){
 assert(op==0x4b||op==0x4c);
 mask|=(op==0x4c)<<responses++;
}
static void expect(int bits,int value){
 responses=mask=0;
 for(int i=0;i<8;i++){update_service(now,0);now+=220;}
 assert(responses==bits&&mask==value);
}
static void send_index(int idx,int request){
 u8 bytes[520]={idx,request?128:0,19};
 memset(bytes+4,idx,512);
 update_packet(bytes);
}
static void test_repair(void){
 rs_init();
 // The all-zero codeword is valid. Test all seven correctable locations
 // in each interleaved row, including the first and last bytes.
 u8 data[576]={0};
 for(int row=0;row<4;row++){
  for(int j=0;j<7;j++)data[row+4*(j==6?143:j*21)]=33+row*5+j;
  assert(rs_repair(data+row));
 }
 for(int i=0;i<576;i++)assert(!data[i]);
}
static void test_start(void){
 meta_title="CPU1-9997-01234567";
 assert(update_intercept()); // cached hello alone
 meta_title="CPU1-9993-0123456z";
 assert(update_intercept());
 meta_title="CPU1-9993-01234567";
 bonded=0;assert(update_intercept());bonded=1;
 av_started=0;assert(update_intercept());av_started=1;
 expect(0,0);
 assert(update_intercept());expect(4,11);
 assert(update_intercept());expect(0,0);
 meta_title="CPU1-9997-01234568";
 assert(update_intercept());
 meta_title="CPU1-9997-01234567";
 live_peer[0]++;assert(update_intercept());live_peer[0]--;
 update_listen();assert(!update_state);
 now+=8001;
 assert(update_intercept());update_listen();assert(!update_state);
 for(int i=0;i<6;i++){
  char title[32];
  snprintf(title,sizeof(title),"CPU1-9993-%08x",i);
  meta_title=title;assert(update_intercept());expect(4,11);
  title[8]='7';assert(update_intercept());assert(update_fd<0);
  parked=i!=0;ts_mode=i==1;blocked=i==2?1:i==3?2:0;
  if(i==4)now+=2001;
  update_listen();assert(update_state==(i==5));
  assert(update_intercept());assert(access("clupd.req",F_OK)!=0);
  now+=3001;
 }
}
int main(void){
 test_start();
 test_repair();
 close(open("clupd.arm",O_WRONLY|O_CREAT,0600));
 update_service(now,1);
 meta_title="CPU1-9997-00000005";
 assert(!update_intercept());update_query();expect(4,5);
 assert(update_intercept());expect(0,0);
 meta_artist="CPD1-wrong";
 meta_title="CPU1-9998-00000000";
 update_query();expect(4,7);
 meta_artist="ClioPlay Link";
 meta_title="CPU1-9998-00000001";
 update_query();expect(4,7);
 int arm=open("clupd.arm",O_WRONLY);
 meta_artist="CPD1-0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
 assert(write(arm,meta_artist+5,64)==64);
 close(arm);
 meta_title="CPU1-9998-00000002";
 update_query();expect(4,5);
 meta_artist="ClioPlay Link";
 meta_title="CPU1-9999-0123abcd";
 update_query();expect(4,5);
 update_query();expect(0,0);
 for(int i=0;i<16;i++)if(i!=2&&i!=13)send_index(i,i==15);
 expect(5,1+2*2);
 send_index(2,1);expect(5,1+2*13);
 send_index(2,1);expect(5,1+2*13);
 send_index(13,1);expect(1,0);
 send_index(17,0);send_index(16,0);
 meta_title="CPU1-0016-01234567";
 update_query();expect(5,1+2*2);
 meta_title="CPU1-9999-12345678";
 update_query();expect(4,13);
 send_index(18,1);expect(1,0);
 assert(update_received==19);
 FILE *file=fopen("clupd.data","rb");
 assert(file);
 for(int i=0;i<19*512;i++)assert(fgetc(file)==i/512);
 assert(fgetc(file)==EOF);
 fclose(file);
 meta_title="CPU1-9997-01234567";update_query();expect(4,13);
 assert(direct_mode&&wide_groups);
 for(int i=0;i<7;i++){
  u8 p[520]={i};sub_rx.bits=i<4?3:2;
  update_packet(p);
 }
 meta_title="CPU1-9995-01234567";update_query();expect(4,5);
 probes=112;
 meta_title="CPU1-9995-12345678";update_query();expect(4,13);
 // Missing packet 48 is recovered locally, two missing packets need feedback.
 memset(received,0,sizeof(received));update_received=update_total=0;
 u8 parity[520]={0,192,64};
 for(int i=0;i<64;i++)if(i!=48&&i!=55){
  u8 pkt[520]={i,0,64};memset(pkt+4,i,512);update_packet(pkt);
 }
 update_packet(parity);expect(7,97);
 u8 last[520]={55,0,64};memset(last+4,55,512);update_packet(last);
 update_packet(parity);expect(1,0);
 assert(update_received==64);
 file=fopen("clupd.data","rb");
 for(int i=0;i<64*512;i++)assert(fgetc(file)==i/512);
 fclose(file);
 meta_title="CPU1-9994-01234567";update_query();expect(4,7);
 assert(!direct_mode&&wide_groups);
 unlink("clupd.arm");update_service(now,1);
 assert(!updating&&update_fd<0);
 return 0;
}
