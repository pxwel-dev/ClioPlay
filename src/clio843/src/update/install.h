static int update_watchdog=-1;
void update_feed(void){if(update_watchdog>=0)s_write(update_watchdog,"W",1);}
#include "verify.h"

/* The Carminat SD mount enforces 8.3 filenames (longer names fail with ENAMETOOLONG). */
#define UPDATE_PENDING "./clio843/ota.nxt"
#define UPDATE_ACTIVE "./clio843/ota.cur"
#define UPDATE_TRIAL "./clio843/ota.try"
#define UPDATE_TEMP "./clio843/ota.tmp"
#define UPDATE_INPUT "/tmp/clupd.data"
#define UPDATE_ARM "/tmp/clupd.arm"
#define UPDATE_PROGRESS "/tmp/clupd.progress"
#define UPDATE_BOOT "/tmp/clupd.boot"

static int update_marker(const char *path){
 char c=0;
 int fd=s_open(path,O_RDONLY_,0);
 if(fd<0)return 0;
 long n=s_read(fd,&c,1);
 s_close(fd);
 return n==1&&(c=='A'||c=='B')?c:0;
}
static int update_write(const char *path,const u8 *data,u32 bytes,int sd){
 int fd=s_open(path,O_WRONLY_|O_CREAT_|O_TRUNC_,0755);
 if(fd<0)return 0;
 while(bytes){
  u32 n=bytes>32768?32768:bytes;
  long w=s_write(fd,data,n);
  if(w<=0)break;
  bytes-=(u32)w;data+=w;update_feed();
 }
 int ok=!bytes&&(!sd||sc1(118,fd)==0);
 return s_close(fd)==0&&ok;
}
static const char *update_slot(int slot){
 return slot=='A'?"./clio843/ota.a":"./clio843/ota.b";
}
static const char *const update_paths[]={
 "/tmp/clioplay-bin/clio040","/tmp/clioplay-bin/clioa2dp","/tmp/clioplay-bin/btstart.sh"
};

// Hash the running RAM copies, including any previously promoted overlay.
static u32 update_base(u8 *base,u8 digest[32]){
 struct A6Hash h;
 u8 chunk[4096];
 u32 used=0;
 a6_hash_init(&h);
 for(int i=0;i<3;i++){
  int fd=s_open(update_paths[i],O_RDONLY_,0);
  if(fd<0)return 0;
  long n;
  u32 before=used;
  while((n=s_read(fd,chunk,sizeof(chunk)))>0){
   if((u32)n>UPDATE_RAW-used){s_close(fd);return 0;}
   if(base)for(long j=0;j<n;j++)base[used+j]=chunk[j];
   a6_hash_update(&h,chunk,n);
   used+=n;update_feed();
  }
  s_close(fd);
  if(n<0||used==before)return 0;
 }
 a6_hash_final(&h,digest);
 return used;
}
static int update_arm(void){
 static const char hex[]="0123456789abcdef";
 u8 digest[32],id[64];
 if(!update_base(0,digest))return update_write(UPDATE_ARM,(const u8*)"1",1,0);
 for(int i=0;i<32;i++){
  id[2*i]=hex[digest[i]>>4];id[2*i+1]=hex[digest[i]&15];
 }
 return update_write(UPDATE_ARM,id,64,0);
}
static int update_delta(const u8 *wire,u32 size,u8 *raw,u32 total){
 if(size<=32)return 0;
 u8 *base=s_mmap2(0,UPDATE_RAW,3,34,-1,0);
 if(!base)return 0;
 u8 digest[32];
 u32 len=update_base(base,digest),table=((total+63)/64)*4;
 int ok=len&&!crypto_verify32(wire,digest)&&
        update_inflate(wire+32,size-32,raw,table+total);
 // Decode in place after the shift table. Unsigned addition also handles
 // negative displacements. A wrapped source range is rejected below.
 for(u32 pos=0;ok&&pos<total;pos+=64){
  u32 shift=rd32u(raw+(pos>>6)*4);
  u32 start=pos+shift,n=total-pos<64?total-pos:64;
  if(shift&&(start>len||n>len-start)){ok=0;break;}
  for(u32 k=0;k<n;k++)raw[table+pos+k]+=(start+k<len?base[start+k]:0);
  if(!(pos&32767))update_feed();
 }
 s_munmap(base,UPDATE_RAW);
 if(ok)for(u32 i=0;i<total;i++)raw[i]=raw[table+i];
 return ok;
}
static u8 *update_verify(u8 *p,u32 bytes,u8 *raw,int stored){
 u32 total=update_layout(p,bytes);
 if(!total)return 0;
 int delta=rd32u(p)==UPDATE_DIFF;
 if(stored&&delta){
  if(bytes!=152+total)return 0;
  raw=p+152;
 }else{
  if(bytes>UPDATE_MAX||rd32u(p+8)!=bytes-152||!update_hash(p+152,bytes-152,p+24))return 0;
  if(delta){
   if(!update_delta(p+152,bytes-152,raw,total))return 0;
  }else if(!update_inflate(p+152,bytes-152,raw,total))return 0;
 }
 return update_hash(raw,total,p+56)?raw:0;
}
static int update_read(const char *path,u8 *p,int padded){
 int fd=s_open(path,O_RDONLY_,0);
 if(fd<0)return 0;
 long size=s_lseek(fd,0,2);
 long limit=(long)(padded?UPDATE_MAX:UPDATE_RAW+152);
 long got=0;
 if(size>=152&&size<=limit&&s_lseek(fd,0,0)==0){
  while(got<size){
   u32 n=(u32)(size-got);
   if(n>32768)n=32768;
   long r=s_read(fd,p+got,n);
   if(r<=0)break;
   got+=r;update_feed();
  }
 }
 s_close(fd);
 if(got!=size||size<152)return 0;
 if(!padded&&rd32u(p)==UPDATE_DIFF)return (int)size;
 u32 bytes=rd32u(p+8);
 if(bytes>UPDATE_MAX-152)return 0;
 bytes+=152;
 return (u32)size==(padded?((bytes+511)&~511u):bytes)?(int)bytes:0;
}
static u8 update_approved[32];
static char update_label[48];
static int update_fail_step;
static int update_apply(int boot){
 update_fail_step=0;
 int slot=boot>0?boot:update_marker(UPDATE_ACTIVE)=='A'?'B':'A';
 u8 *buf=s_mmap2(0,UPDATE_MAX+UPDATE_RAW+UPDATE_TABLE,3,34,-1,0);
 if(!buf){update_fail_step=1;return 0;}
 u8 *raw=buf+UPDATE_MAX;
 int bytes=update_read(boot>0?update_slot(slot):UPDATE_INPUT,buf,boot<=0);
 if(!bytes)update_fail_step=2;
 raw=bytes?update_verify(buf,bytes,raw,boot>0):0;
 if(bytes&&!raw)update_fail_step=3;
 int ok=raw!=0;
 if(boot<0){
  if(ok){
   for(int j=0;j<32;j++)update_approved[j]=buf[24+j];
   copystr(update_label,sizeof(update_label),"ClioPlay ");
   for(int i=4;i<=6;i++){
    if(i>4)appendstr(update_label,sizeof(update_label),".");
    append_int(update_label,sizeof(update_label),buf[i]);
   }
  }
 }else if(boot){
  for(int i=0;i<3&&ok;i++){
   u32 len=rd32u(buf+12+i*4);
   ok=update_write(update_paths[i],raw,len,0);
   raw+=len;
  }
 }else if(ok&&!crypto_verify32(update_approved,buf+24)&&!power_onoff_peek()&&!update_marker(UPDATE_PENDING)){
  const char *path=update_slot(slot);
  u8 id=slot;
  u8 *image=buf;
  if(rd32u(buf)==UPDATE_DIFF){
   image=raw-152;
   for(int i=0;i<152;i++)image[i]=buf[i];
   bytes=152+rd32u(buf+12)+rd32u(buf+16)+rd32u(buf+20);
  }
  ok=0;
  if(!update_write(path,image,bytes,1))update_fail_step=5;
  else if(update_read(path,buf,0)!=bytes)update_fail_step=6;
  else if(!update_verify(buf,bytes,raw,1))update_fail_step=7;
  else if(power_onoff_peek())update_fail_step=8;
  else if(!update_write(UPDATE_TEMP,&id,1,1))update_fail_step=9;
  else if(s_rename(UPDATE_TEMP,UPDATE_PENDING)!=0){update_fail_step=10;s_unlink(UPDATE_TEMP);}
  else ok=1;
  s_sync();
 }else{
  if(ok)update_fail_step=4;
  ok=0;
 }
 s_munmap(buf,UPDATE_MAX+UPDATE_RAW+UPDATE_TABLE);
 return ok;
}

#include "splash_payload.inc"
#include "launcher_payload.inc"
#define UPDATE_SPLASH_PATH "./clio843/cliospl"
#define UPDATE_SPLASH_TEMP "./clio843/spl.tmp"
#define UPDATE_TTN_PATH "./ttn"
#define UPDATE_TTN_TEMP "./ttn.tmp"
static int update_file_matches(const char *path,u32 expected_len,const u8 expected_sha[32]){
 int fd=s_open(path,O_RDONLY_,0);
 if(fd<0)return 0;
 struct A6Hash h;
 a6_hash_init(&h);
 u8 chunk[4096];
 u32 total=0;
 long n;
 while((n=s_read(fd,chunk,sizeof(chunk)))>0){
  total+=(u32)n;
  if(total>expected_len){s_close(fd);return 0;}
  a6_hash_update(&h,chunk,n);
  update_feed();
 }
 s_close(fd);
 if(n<0||total!=expected_len)return 0;
 u8 digest[32];
 a6_hash_final(&h,digest);
 return !crypto_verify32(digest,expected_sha);
}
static int update_sync_file(const char *path,const char *tmp,u32 raw_len,const u8 expected_sha[32],const u8 *z,u32 z_len){
 if(power_onoff_peek())return 0;
 if(update_file_matches(path,raw_len,expected_sha))return 1;
 u8 *raw=s_mmap2(0,raw_len,3,34,-1,0);
 if(!raw)return 0;
 int ok=update_inflate(z,z_len,raw,raw_len)&&
        update_hash(raw,raw_len,expected_sha)&&
        !power_onoff_peek()&&
        update_write(tmp,raw,raw_len,1)&&
        update_file_matches(tmp,raw_len,expected_sha)&&
        !power_onoff_peek()&&
        s_rename(tmp,path)==0;
 s_munmap(raw,raw_len);
 if(!ok)s_unlink(tmp);
 s_sync();
 return ok;
}
static int update_sync_splash(void){
 return update_sync_file(UPDATE_SPLASH_PATH,UPDATE_SPLASH_TEMP,UPDATE_SPLASH_RAW,
                         update_splash_sha256,update_splash_z,(u32)sizeof(update_splash_z));
}
static int update_sync_launcher(void){
 return update_sync_file(UPDATE_TTN_PATH,UPDATE_TTN_TEMP,UPDATE_TTN_RAW,
                         update_ttn_sha256,update_ttn_z,(u32)sizeof(update_ttn_z));
}
