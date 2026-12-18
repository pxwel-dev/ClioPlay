/* Host harness for the same RAM-only installer used by the signed UI. */
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#define O_RDONLY_ O_RDONLY
#define O_WRONLY_ O_WRONLY
#define O_CREAT_ O_CREAT
#define O_EXCL_ O_EXCL
#define s_open open
#define s_close close
#define s_read read
#define s_unlink unlink
#define s_rename rename
#define CLIO_SLEEP_HELPER_PATH "cliosleep.sh"
static int fail;
static long s_write(int fd,const char*data,unsigned n){
 if(fail&&fail++>1)return -1;
 return write(fd,data,n>31?31:n);
}
#include "../clio843/src/sleep_install.h"
int main(int argc,char**argv){
 fail=argc>1;
 return sleep_install_helper()?0:1;
}
