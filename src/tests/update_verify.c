/* Exercise production staging and boot verification in a temporary fake card. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
typedef uint8_t u8;
typedef uint32_t u32;
#define MAP_ANTIALIAS 1
#define CLIOPLAY_VERSION "5.0.0"
#define s_write write
#define s_read read
#define s_open open
#define s_close close
#define s_unlink unlink
#define s_rename rename
#define s_lseek lseek
#define s_munmap munmap
#define s_sync() ((void)0)
#define s_mmap2(a,n,p,f,d,o) mmap(NULL,n,p,MAP_PRIVATE|MAP_ANON,-1,0)
#define sc1(n,fd) fsync(fd)
#define O_RDONLY_ O_RDONLY
#define O_WRONLY_ O_WRONLY
#define O_CREAT_ O_CREAT
#define O_TRUNC_ O_TRUNC
static int power_onoff_peek(void){return getenv("POWER_OFF")!=NULL;}
static u32 rd32u(const u8*p){return p[0]|(p[1]<<8)|(p[2]<<16)|((u32)p[3]<<24);}
#include <string.h>
#define copystr(p,n,s) snprintf(p,n,"%s",s)
#define appendstr(p,n,s) snprintf(p+strlen(p),n-strlen(p),"%s",s)
#define append_int(p,n,i) snprintf(p+strlen(p),n-strlen(p),"%d",i)
#include "update/install.h"
int main(int argc,char **argv){
 if(argc==2&&argv[1][0]=='S')return update_sync_splash()?0:1;
 if(argc==2&&argv[1][0]=='T')return update_sync_launcher()?0:1;
 if(argc==2)return update_apply(argv[1][0])?0:1;
 return update_apply(-1)&&update_apply(0)?0:1;
}
