/* The launcher creates this file before choosing an OTA slot. Install the
 * selected runtime's matching helper on each cold boot, in RAM only.
 * A subsequent rollback gets a fresh RAM directory from the launcher. */
static const char sleep_payload[] =
#include "sleep_payload.inc"
;

static int sleep_helper_matches(const char *path){
 int fd=s_open(path,O_RDONLY_,0);
 if(fd<0)return 0;
 char buf[512];
 unsigned used=0;
 int ok=0;
 for(;;){
  long n=s_read(fd,buf,sizeof(buf));
  if(n==0){ok=used==sizeof(sleep_payload)-1;break;}
  if(n<0||(unsigned)n>sizeof(sleep_payload)-1-used)break;
  for(long i=0;i<n;i++)if(buf[i]!=sleep_payload[used++])goto done;
 }
done:
 s_close(fd);
 return ok;
}

static int sleep_install_helper(void){
 const char *tmp=CLIO_SLEEP_HELPER_PATH ".new";
 if(sleep_helper_matches(CLIO_SLEEP_HELPER_PATH))return 1;
 int fd=s_open(tmp,O_WRONLY_|O_CREAT_|O_EXCL_,0700);
 if(fd<0)return 0;
 unsigned used=0;
 while(used<sizeof(sleep_payload)-1){
  long n=s_write(fd,sleep_payload+used,sizeof(sleep_payload)-1-used);
  if(n<=0)break;
  used+=(unsigned)n;
 }
 if(s_close(fd)==0&&used==sizeof(sleep_payload)-1&&sleep_helper_matches(tmp)&&
    s_rename(tmp,CLIO_SLEEP_HELPER_PATH)==0)return 1;
 s_unlink(tmp);
 return 0;
}
