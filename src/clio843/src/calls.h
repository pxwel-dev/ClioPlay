/* Private, local UI <-> audio service messages. Both processes use CLOCK_MONOTONIC. */
#ifdef HOST_TEST
#ifndef CLIO_HOST_ROOT
#define CLIO_HOST_ROOT "/tmp/clioplay-ui-host/"
#endif
#define CALL_ROOT CLIO_HOST_ROOT
#define CALL_BOOK_TMP CLIO_HOST_ROOT "clio843/phone.tmp"
#define CALL_BOOK CLIO_HOST_ROOT "clio843/phone.txt"
#else
#define CALL_ROOT "/tmp/"
#define CALL_BOOK_TMP "./clio843/phone.tmp"
#define CALL_BOOK "./clio843/phone.txt"
#endif
#define CALL_ENABLE CALL_ROOT "clcalls"
#define CALL_STATUS CALL_ROOT "clcallst"
#define CALL_REQUEST CALL_ROOT "clcallrq"
enum { CALL_OFF, CALL_CONNECT, CALL_FAILED, CALL_RELEASED, CALL_IDLE, CALL_RING, CALL_DIAL, CALL_ACTIVE, CALL_MULTI };
enum { CALL_ANSWER=1, CALL_END, CALL_START, CALL_RELEASE };
struct CallStatus {u32 stamp,token,since;int state,signal,battery,busy,failed;char number[24];int rca;};
struct CallRequest {u32 stamp,token;int action;char number[24];};
static int call_number(const char*s){
 int i=s[0]=='+';int start=i;
 for(;i<23&&s[i]>='0'&&s[i]<='9';i++){}
 return i<23&&!s[i]&&i>start&&i-start<=15;
}
static int call_write(const char*tmp,const char*path,const void*data,int size){
 int fd=s_open(tmp,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);
 if(fd<0)return 0;
 long n=s_write(fd,data,size);long rc=s_close(fd);
 if(n==size&&!rc&&!s_rename(tmp,path))return 1;
 s_unlink(tmp);return 0;
}
static int call_read(const char*path,void*data,int size){
 int fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;
 long n=s_read(fd,data,size);s_close(fd);return n==size;
}

/* Only the explicitly selected favourites go on the card. PBAP snapshots
 * live in tmpfs and belong to one connection and one permission generation. */
#define PB_CONTROL CALL_ROOT "clpbctl"
#define PB_STATUS CALL_ROOT "clpbst"
#define PB_BOOK CALL_ROOT "clpbdir"
#define PB_LOG CALL_ROOT "clpblog"
enum {PB_IDLE,PB_BUSY,PB_READY,PB_DENIED,PB_ERROR,PB_LIMIT};
enum {PB_MAX=1024,PB_RECENT=40,PB_PAGE=128};
enum {PB_UNKNOWN,PB_MISSED,PB_RECEIVED,PB_DIALED};
struct Contact {char number[24],name[56],time[12];int kind;};
struct PbControl {char peer[18];u32 request,recent;};
struct PbStatus {char peer[18];u32 stamp,request,recent,book_id,log_id;int state;};
struct PbDirectory {u32 id;int count;struct Contact row[PB_MAX];};

#define VOICE_DSP CALL_ROOT "cldsp"
#define VOICE_ENABLE CALL_ROOT "clrcamic"
#define MSG_ENABLE CALL_ROOT "clmsgon"
#define MSG_STATUS CALL_ROOT "clmsgst"
struct MsgStatus {char peer[18];u32 stamp,event;int ready;char sender[56],number[24],text[96];};
