/* ClioPlay Global
 * Source-controlled framebuffer UI + offline CPM map renderer for Renault
 * Carminat TomTom (480x272 RGB565, ARMv4T Linux).
 *
 * Runtime inputs:
 *   /var/run/gpspipe       NMEA GPS stream
 *   /tmp/cfbus             volatile focusd event stream (source/volume)
 *   /tmp/cfstate           focusd vehicle state (temp/source mode)
 *   /dev/input/event0..7   TomTom remote (hot-discovered after HID bring-up)
 *   /proc/barcelona/onoff  power request latch
 *
 * CPM5 provides global tiles and directional road metadata. Device-side code uses
 * fixed-point integer maths only; no libc, malloc, SQLite, protobuf or libm.
 */
#include "release_version.h"
/* v5 has one production engine, including host integration tests. The old
 * build marker is accepted only as provenance, not a feature selector. */
#if defined(CLIO_EXPERIMENTAL_A6_SHADOW) || defined(CLIO_EXPERIMENTAL_PREDICTIVE_SHADOW) || defined(CLIO_EXPERIMENTAL_G8E_SHADOW) || defined(CLIO_EXPERIMENTAL_WX_ROUTE) || defined(CLIO_INTELLIGENCE_VALIDATION)
#error Historical intelligence configuration retired; use the selected production engine
#endif
#if defined(CLIO_ACTIVE_INTELLIGENCE) && CLIO_ACTIVE_INTELLIGENCE != 1
#error The selected production engine cannot be disabled
#endif

typedef unsigned char u8;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned int u32;
typedef signed int s32;
#include "frame_schedule.h"

#ifndef HOST_TEST
static inline long sc0(long nr){ register long r0 __asm__("r0"); __asm__ volatile("svc %1":"=r"(r0):"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc1(long nr,long a){ register long r0 __asm__("r0")=a; __asm__ volatile("svc %1":"+r"(r0):"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc2(long nr,long a,long b){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; __asm__ volatile("svc %2":"+r"(r0):"r"(r1),"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc3(long nr,long a,long b,long c){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; register long r2 __asm__("r2")=c; __asm__ volatile("svc %3":"+r"(r0):"r"(r1),"r"(r2),"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc4(long nr,long a,long b,long c,long d){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; register long r2 __asm__("r2")=c; register long r3 __asm__("r3")=d; __asm__ volatile("svc %4":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"i"(0x900000+nr):"memory","cc"); return r0; }
static inline long sc6(long nr,long a,long b,long c,long d,long e,long f){ register long r0 __asm__("r0")=a; register long r1 __asm__("r1")=b; register long r2 __asm__("r2")=c; register long r3 __asm__("r3")=d; register long r4 __asm__("r4")=e; register long r5 __asm__("r5")=f; __asm__ volatile("svc %6":"+r"(r0):"r"(r1),"r"(r2),"r"(r3),"r"(r4),"r"(r5),"i"(0x900000+nr):"memory","cc"); return r0; }
static long s_fork(void){return sc0(2);}
static long s_read(int fd,void*p,unsigned n){return sc3(3,fd,(long)p,(long)n);}
static long s_write(int fd,const void*p,unsigned n){return sc3(4,fd,(long)p,(long)n);}
static long s_open(const char*p,int f,int m){return sc3(5,(long)p,f,m);}
static long s_close(int fd){return sc1(6,fd);}
static long s_unlink(const char*p){return sc1(10,(long)p);}
static long s_execve(const char*p,const char*const*av,const char*const*ep){return sc3(11,(long)p,(long)av,(long)ep);}
static long s_chdir(const char*p){return sc1(12,(long)p);}
static long s_lseek(int fd,long o,int w){return sc3(19,fd,o,w);}
static long s_ioctl(int fd,u32 req,long arg){return sc3(54,fd,(long)req,arg);}
static long s_brk(long a){return sc1(45,a);}
static void*s_mmap2(void*addr,u32 len,int prot,int flags,int fd,u32 pgoff){long r=sc6(192,(long)addr,(long)len,prot,flags,fd,(long)pgoff);return (u32)r>=0xfffff001u?0:(void*)r;}
static long s_munmap(void*p,u32 len){return sc2(91,(long)p,(long)len);}
static long s_wait4(int pid,int*st,int opt){return sc4(114,pid,(long)st,opt,0);}
static long s_sync(void){return sc0(36);}
static long s_rename(const char*a,const char*b){return sc2(38,(long)a,(long)b);}
struct kts { long sec,nsec; };
struct ktv { long sec,usec; };
static long s_nanosleep(long sec,long ns){ struct kts t={sec,ns}; return sc2(162,(long)&t,0); }
/* Monotonic millisecond clock for the cooperative 10 Hz scheduler.  Old
 * Barcelona kernels normally provide clock_gettime(2); gettimeofday is a
 * compatibility fallback so routing never depends on libc. */
static u32 s_now_ms(void){struct kts t;if(sc2(263,1,(long)&t)>=0)return (u32)t.sec*1000u+(u32)(t.nsec/1000000L);struct ktv v;if(sc2(78,(long)&v,0)>=0)return (u32)v.sec*1000u+(u32)(v.usec/1000L);return 0;}
__attribute__((noreturn)) static void s_exit(int c){sc1(1,c);for(;;){}}
#else
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <errno.h>
#include <string.h>
static long s_read(int fd,void*p,unsigned n){return read(fd,p,n);}
static long s_write(int fd,const void*p,unsigned n){return write(fd,p,n);}
/* The runtime uses Linux flag values; native macOS tests need host flags. */
static long s_open(const char*p,int f,int m){
 int flags=f&3;if(f&64)flags|=O_CREAT;if(f&512)flags|=O_TRUNC;
 if(f&1024)flags|=O_APPEND;if(f&2048)flags|=O_NONBLOCK;
 return open(p,flags,m);
}
static long s_close(int fd){return close(fd);}
static long s_unlink(const char*p){return unlink(p);}
static long s_lseek(int fd,long o,int w){return lseek(fd,o,w);}
static long s_ioctl(int fd,u32 req,long arg){return ioctl(fd,(unsigned long)req,(void*)arg);}
static void*s_mmap2(void*addr,u32 len,int prot,int flags,int fd,u32 pgoff){if(flags&32)flags=(flags&~32)|MAP_ANON;void*p=mmap(addr,len,prot,flags,fd,(off_t)pgoff*4096);return p==MAP_FAILED?0:p;}
static long s_munmap(void*p,u32 len){return munmap(p,len);}
static long s_sync(void){return 0;}
static long s_rename(const char*a,const char*b){return rename(a,b);}
static long s_nanosleep(long sec,long ns){(void)sec;(void)ns;return 0;}
static u32 s_now_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)==0)return (u32)t.tv_sec*1000u+(u32)(t.tv_nsec/1000000L);return 0;}
__attribute__((noreturn)) static void s_exit(int c){exit(c);}
#endif

enum { O_RDONLY_=0,O_WRONLY_=1,O_RDWR_=2,O_CREAT_=64,O_EXCL_=128,O_TRUNC_=512,O_APPEND_=1024,O_NONBLOCK_=2048 };
enum { SEEK_SET_=0,SEEK_CUR_=1,SEEK_END_=2 };
enum { PROT_READ_=1,PROT_WRITE_=2,MAP_SHARED_=1,MAP_PRIVATE_=2,MAP_ANONYMOUS_=32 };

/* Local control I/O. Linux 2.6 ARM OABI; host paths use native POSIX types. */
struct ControlPoll {int fd;short events,revents;};
static long control_read(int fd,void*b,unsigned n){
 long rc=s_read(fd,b,n);
#ifdef HOST_TEST
 if(rc<0){if(errno==EAGAIN||errno==EWOULDBLOCK)return -11;if(errno==EINTR)return -4;return -errno;}
#endif
 return rc;
}
static int control_nonblock(int fd){
#ifdef HOST_TEST
 return fcntl(fd,F_SETFL,O_NONBLOCK);
#else
 return (int)sc3(55,fd,4,O_NONBLOCK_);
#endif
}
static int control_fifo(const char*path){
#ifdef HOST_TEST
 if(mkfifo(path,0666)<0&&errno!=EEXIST)return -1;
 int fd=open(path,O_RDWR|O_NONBLOCK|O_NOFOLLOW);struct stat st;
 if(fd>=0&&(fstat(fd,&st)<0||!S_ISFIFO(st.st_mode))){close(fd);fd=-1;}
 return fd;
#else
 long rc=sc3(14,(long)path,0010666,0);if(rc<0&&rc!=-17)return -1;
 int fd=(int)s_open(path,O_RDWR_|O_NONBLOCK_|0x20000,0);if(fd<0)return -1;
 /* ARM stat64 (Linux 2.6.13 asm-arm/stat.h): st_mode is at byte 16. */
 u8 st[128] __attribute__((aligned(8)));rc=sc2(197,fd,(long)st);
 if(rc<0){s_close(fd);return -1;}
 u32 mode=(u32)st[16]|(u32)st[17]<<8|(u32)st[18]<<16|(u32)st[19]<<24;
 if((mode&0170000)!=0010000){s_close(fd);return -1;}return fd;
#endif
}
static int control_socket(void){
#ifdef HOST_TEST
 int fd=socket(AF_UNIX,SOCK_SEQPACKET,0);
#else
 unsigned long a[3]={1,5,0};int fd=(int)sc2(102,1,(long)a);
#endif
 if(fd>=0&&control_nonblock(fd)<0){s_close(fd);fd=-1;}return fd;
}
static int control_address(int fd,const char*path,int connect_peer){
#ifdef HOST_TEST
 struct sockaddr_un a;memset(&a,0,sizeof(a));a.sun_family=AF_UNIX;
 unsigned n=0;while(path[n]&&n+1<sizeof(a.sun_path)){a.sun_path[n]=path[n];n++;}
 if(path[n])return -36;
 int rc=connect_peer?connect(fd,(struct sockaddr*)&a,sizeof(a)):bind(fd,(struct sockaddr*)&a,sizeof(a));
 return rc<0?-errno:0;
#else
 struct {u16 family;char path[108];}a;a.family=1;
 unsigned n=0;while(path[n]&&n+1<sizeof(a.path)){a.path[n]=path[n];n++;}a.path[n]=0;if(path[n])return -36;
 unsigned long v[3]={(unsigned long)fd,(unsigned long)&a,2+n+1};
 return (int)sc2(102,connect_peer?3:2,(long)v);
#endif
}
static int control_listen(int fd){
#ifdef HOST_TEST
 return listen(fd,2);
#else
 unsigned long a[2]={(unsigned long)fd,2};return (int)sc2(102,4,(long)a);
#endif
}
static int control_accept(int fd){
#ifdef HOST_TEST
 int c=accept(fd,0,0);
#else
 unsigned long a[3]={(unsigned long)fd,0,0};int c=(int)sc2(102,5,(long)a);
#endif
 if(c>=0&&control_nonblock(c)<0){s_close(c);c=-1;}return c;
}
static int control_poll(struct ControlPoll*p,unsigned n){
#ifdef HOST_TEST
 return poll((struct pollfd*)p,n,0);
#else
 return (int)sc3(168,(long)p,n,0);
#endif
}

#ifndef HOST_TEST
#define CSW_FIFO_PATH "/dev/input/CswEvent0"
#define CSW_MAP_PATH "./cswmap.ini"
#define CSW_MAP_ALT "./clio843/cswmap.ini"
#define CSW_LOG_PATH "./clio843/csw.log"
#define VSTAT_SOCKET_PREFIX "/var/run/PAC"
#define FB_PATH "/dev/fb"
#define FONT_PATH "./clio843/font.bin"
#define MAP_PATH "./clio843/maps/map.cpm"
#define FOCUS_BUS "/tmp/cfbus"
#define LAST_PATH "./clio843/audlast.dat"
#define CAR_PATH "/tmp/cfstate"
#define GPS_PATH "/var/run/gpspipe"
#define PREF_PATH "./clio843/prefs.ini"
#define THEME_STATE_PATH "./clio843/theme.dat"
#define LASTGPS_PATH "./clio843/gpslast.dat"
#define PREF_TMP_PATH "./clio843/prefs.tmp"
#define RECENT_PATH "./clio843/recent.dat"
#define FAVES_PATH "./clio843/faves.dat"
#define TRIP_PATH "./clio843/trip.dat"
#define LASTTRIP_PATH "./clio843/lasttrip.dat"
#define ROUTE_PATH "./clio843/maps/route.cpr"
#define QADJ_PATH "./clio843/maps/route.qadj"
#define GUIDANCE_PATH "./clio843/maps/guidance.cpg"
#define STATE_LOG "./clio843/state.log"
#define ROUTING_STATUS_PATH "./clio843/routing-status.txt"
#define KEY_LOG "./clio843/key.log"
#define FOCUS_LOG "./clio843/focus.log"
#define BT_LOG "./clio843/bt.log"
#define DEBUG_STATE_PATH "/tmp/cldebug"
#define SHUTDOWN_PATH "/tmp/clshutdown"
#define BT_INIT_LOCK_PATH "/tmp/clbtinit"
#define AUX_INIT_LOCK_PATH "/tmp/clauxini"
#define VEHICLE_INIT_LOCK_PATH "/tmp/clvinit"
#define BT_ACTIVE_PATH "/tmp/clbt"
#define CAMERA_ALERT_PATH "/tmp/clalert"
#define CAMERA_ALERT_TMP "/tmp/clalert.new"
#define BT_STATUS_PATH "/tmp/clbtstat"
#define BT_META_PATH "/tmp/clbtmeta"
#define BT_NAV_PATH "/tmp/clnav"
#define BT_NAV_ACK_PATH "/tmp/clnav_ack"
#define BT_NAV_ACK_TMP_PATH "/tmp/clnav_ack.tmp"
#define BT_DEVLIST_PATH "/tmp/clbtdevices"
#define BT_NAMES_PATH "./clio843/btnames.dat"
#define BT_CMD_PATH "/tmp/clbtcmd"
#define OLD_AUDIO_LOG "./clio843/cpaud.log"
#define OLD_GPS_LOG "./clio843/gps.log"
#define WD_PATH "/dev/watchdog"
#define POWER_PATH "/proc/barcelona/onoff"
#define BL_MAX "/sys/class/backlight/s3c/max_brightness"
#define BL_VAL "/sys/class/backlight/s3c/brightness"
#else
#ifndef CLIO_HOST_ROOT
#define CLIO_HOST_ROOT "/tmp/clioplay-ui-host/"
#endif
#define CSW_FIFO_PATH CLIO_HOST_ROOT "CswEvent0"
#define CSW_MAP_PATH CLIO_HOST_ROOT "cswmap.ini"
#define CSW_MAP_ALT CLIO_HOST_ROOT "clio843/cswmap.ini"
#define CSW_LOG_PATH CLIO_HOST_ROOT "clio843/csw.log"
#define VSTAT_SOCKET_PREFIX CLIO_HOST_ROOT "PAC"
#define CAMERA_ALERT_PATH CLIO_HOST_ROOT "clalert"
#define CAMERA_ALERT_TMP CLIO_HOST_ROOT "clalert.new"
#define FB_PATH CLIO_HOST_ROOT "clio040.fb"
#define FONT_PATH CLIO_HOST_ROOT "clio843/font.bin"
#define MAP_PATH CLIO_HOST_ROOT "clio843/maps/map.cpm"
#define FOCUS_BUS CLIO_HOST_ROOT "cfbus_test"
#define LAST_PATH CLIO_HOST_ROOT "audlast_test.dat"
#define CAR_PATH CLIO_HOST_ROOT "cfstate"
#define GPS_PATH CLIO_HOST_ROOT "gpspipe"
#define PREF_PATH CLIO_HOST_ROOT "clio843/prefs.ini"
#define THEME_STATE_PATH CLIO_HOST_ROOT "clio040_theme.dat"
#define LASTGPS_PATH CLIO_HOST_ROOT "clio040_gpslast.dat"
#define PREF_TMP_PATH CLIO_HOST_ROOT "clio843/prefs.tmp"
#define RECENT_PATH CLIO_HOST_ROOT "recent_test.dat"
#define FAVES_PATH CLIO_HOST_ROOT "faves_test.dat"
#define TRIP_PATH CLIO_HOST_ROOT "trip_test.dat"
#define LASTTRIP_PATH CLIO_HOST_ROOT "lasttrip_test.dat"
#define ROUTE_PATH CLIO_HOST_ROOT "clio843/maps/route.cpr"
#define QADJ_PATH CLIO_HOST_ROOT "clio843/maps/route.qadj"
#define GUIDANCE_PATH CLIO_HOST_ROOT "clio843/maps/guidance.cpg"
#define STATE_LOG CLIO_HOST_ROOT "clio040_state.log"
#define ROUTING_STATUS_PATH CLIO_HOST_ROOT "routing-status.txt"
#define KEY_LOG CLIO_HOST_ROOT "clio040_key.log"
#define FOCUS_LOG CLIO_HOST_ROOT "clio040_focus.log"
#define BT_LOG CLIO_HOST_ROOT "clio040_bt.log"
#define DEBUG_STATE_PATH CLIO_HOST_ROOT "cldebug_test"
#define SHUTDOWN_PATH CLIO_HOST_ROOT "clshutdown_test"
#define BT_INIT_LOCK_PATH CLIO_HOST_ROOT "clbtinit_test"
#define AUX_INIT_LOCK_PATH CLIO_HOST_ROOT "clauxini_test"
#define VEHICLE_INIT_LOCK_PATH CLIO_HOST_ROOT "clvinit_test"
#define BT_ACTIVE_PATH CLIO_HOST_ROOT "clbt_test"
#define BT_STATUS_PATH CLIO_HOST_ROOT "clbtstat_test"
#define BT_META_PATH CLIO_HOST_ROOT "clbtmeta_test"
#define BT_NAV_PATH CLIO_HOST_ROOT "clnav_test"
#define BT_NAV_ACK_PATH CLIO_HOST_ROOT "clnav_ack_test"
#define BT_NAV_ACK_TMP_PATH CLIO_HOST_ROOT "clnav_ack_test.tmp"
#define BT_DEVLIST_PATH CLIO_HOST_ROOT "clbtdevices_test"
#define BT_NAMES_PATH CLIO_HOST_ROOT "btnames_test.dat"
#define BT_CMD_PATH CLIO_HOST_ROOT "clbtcmd_test"
#define OLD_AUDIO_LOG CLIO_HOST_ROOT "clio040_cpaud.log"
#define OLD_GPS_LOG CLIO_HOST_ROOT "clio040_gps.log"
#define WD_PATH CLIO_HOST_ROOT "watchdog"
#define POWER_PATH CLIO_HOST_ROOT "onoff"
#define BL_MAX CLIO_HOST_ROOT "maxbrightness"
#define BL_VAL CLIO_HOST_ROOT "brightness"
#endif

#define W 480
#define H 272
#define FB_PIX (W*H)
#define FONT_BYTES 9120

#include "boot_theme.h"
#include "last_fix.h"
/* Persisted AUTO hint, used only when date or position is unavailable. */
static int read_theme_state_raw(void){char c=0;long fd=s_open(THEME_STATE_PATH,O_RDONLY_,0);if(fd<0)return-1;long n=s_read((int)fd,&c,1);s_close((int)fd);return n==1&&c=='0'?0:(n==1&&c=='1'?1:-1);}
static void write_theme_state_raw(int night){char c=night?'1':'0',old=0;long fd=s_open(THEME_STATE_PATH,O_RDONLY_,0);if(fd>=0){long n=s_read((int)fd,&old,1);s_close((int)fd);if(n==1&&old==c)return;}fd=s_open(THEME_STATE_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd>=0){s_write((int)fd,&c,1);s_close((int)fd);}}

/* Modern dual-theme palette, RGB565. Geometry stays shared between themes,
 * while surfaces/focus treatments are allowed to differ through palette roles.
 * C_WHITE remains the primary text role even though it is dark in DAY mode. */
static u16 C_BG=0x0082,C_PANEL=0x1105,C_PANEL2=0x1146,C_BORDER=0x2a09;
static u16 C_CYAN=0x64ff,C_WHITE=0xf7bf,C_BLUE=0x3c97,C_MUTED=0x9d76;
static u16 C_DIM=0x63af,C_WARN=0xf524,C_ROAD=0x326c,C_WATER=0x1a4c,C_GREEN=0x2b4a;
static u16 C_HEADER=0x08c3,C_ACTIVE=0x1a2b,C_ACTIVE_TEXT=0xf7ff,C_ACCENT=0x46b9,C_SHADOW=0x0041,C_HILITE=0x21a7;
static u16 C_CAR=0xf4e8; /* Vehicle body follows the map theme. */
static u16 C_ROUTE_SKIPPED=0xf64b,C_ROUTE_DIVERSION=0x66d8;
static u16 C_ROUTE=0xfb36; /* Day raspberry / night bright pink; separate from roads and vehicle. */
static u16 C_ROUTE_CASING=0x8848,C_ROUTE_SKIPPED_CASING=0x8320,C_ROUTE_DIVERSION_CASING=0x136c;
static u16 C_ROUTE_FUTURE=0xa3bf,C_ROUTE_FUTURE_CASING=0x392d;
/* Map road colours are independent of text, focus and HUD accent colours.
 * Low-to-high coverage slots preserve the existing six-plane junction blend. */
#define ROAD_RGB(r,g,b) (((r)>>3)<<11|((g)>>2)<<5|((b)>>3))
static const u16 road_palette[2][6]={
 {ROAD_RGB(238,244,248),ROAD_RGB(246,250,252),ROAD_RGB(252,254,255),
  ROAD_RGB(255,255,255),ROAD_RGB(102,168,180),ROAD_RGB(72,140,196)},
 {ROAD_RGB(44,70,88),ROAD_RGB(64,93,114),ROAD_RGB(90,120,141),
  ROAD_RGB(128,158,178),ROAD_RGB(68,126,144),ROAD_RGB(76,136,188)}
};
static const u16 road_casing_palette[2][6]={
 {ROAD_RGB(186,200,210),ROAD_RGB(180,195,206),ROAD_RGB(172,188,200),
  ROAD_RGB(158,176,190),ROAD_RGB(72,126,138),ROAD_RGB(48,102,150)},
 {ROAD_RGB(4,10,16),ROAD_RGB(4,10,16),ROAD_RGB(4,10,16),
  ROAD_RGB(4,10,16),ROAD_RGB(28,64,78),ROAD_RGB(30,68,104)}
};
static u16 road_colours[6]={ROAD_RGB(44,70,88),ROAD_RGB(64,93,114),ROAD_RGB(90,120,141),
 ROAD_RGB(128,158,178),ROAD_RGB(68,126,144),ROAD_RGB(76,136,188)};
static u16 road_casing_colours[6]={ROAD_RGB(4,10,16),ROAD_RGB(4,10,16),ROAD_RGB(4,10,16),
 ROAD_RGB(4,10,16),ROAD_RGB(28,64,78),ROAD_RGB(30,68,104)};
static const u16 map_canvas[2]={ROAD_RGB(255,255,255),ROAD_RGB(9,20,29)};
static u16 C_MAP_BG=ROAD_RGB(9,20,29);
#undef ROAD_RGB
static int theme_resolved=1; /* 0 DAY, 1 NIGHT */
#include "appearance-runtime.h"

static void invalidate_map_palette(void);
static void apply_palette(int night){
  int next=night?1:0,changed=(next!=theme_resolved);theme_resolved=next;
  if(night){
    C_CAR=0xf4e8;C_ROUTE=0xfb36;C_ROUTE_SKIPPED=0xf64b;C_ROUTE_DIVERSION=0x66d8;
    C_ROUTE_CASING=0x8848;C_ROUTE_SKIPPED_CASING=0x8320;C_ROUTE_DIVERSION_CASING=0x136c;
    C_ROUTE_FUTURE=0xa3bf;C_ROUTE_FUTURE_CASING=0x392d;
    /* NIGHT: deep charcoal-blue surfaces with a restrained teal focus colour. */
    C_BG=0x0082; C_PANEL=0x1105; C_PANEL2=0x1146; C_BORDER=0x2a09;
    C_CYAN=0x46b9; C_WHITE=0xf7bf; C_BLUE=0x3c97; C_MUTED=0x9d76;
    C_DIM=0x63af; C_WARN=0xf524; C_ROAD=0x326c; C_WATER=0x1a4c; C_GREEN=0x2b4a;
    C_HEADER=0x08c3; C_PANEL=0x10e4; C_PANEL2=0x1926; C_BORDER=0x39e9; C_CYAN=0x64ff; C_ACTIVE=0x1a2b; C_ACTIVE_TEXT=0xffff; C_ACCENT=0x64ff; C_SHADOW=0x0041; C_HILITE=0x21a7;
  }else{
    C_CAR=0xeb83;C_ROUTE=0xe150;C_ROUTE_SKIPPED=0xf664;C_ROUTE_DIVERSION=0x0bf0;
    C_ROUTE_CASING=0x9028;C_ROUTE_SKIPPED_CASING=0x7300;C_ROUTE_DIVERSION_CASING=0x03e8;
    C_ROUTE_FUTURE=0x7afa;C_ROUTE_FUTURE_CASING=0x4991;
    /* DAY: warm/cool automotive greys rather than plain white inversion. */
    C_BG=0xef7d; C_PANEL=0xf7be; C_PANEL2=0xdf3c; C_BORDER=0xb618;
    C_CYAN=0x03f1; C_WHITE=0x1146; C_BLUE=0x33f3; C_MUTED=0x534e;
    C_DIM=0x7c51; C_WARN=0xb340; C_ROAD=0xadb6; C_WATER=0xa6bc; C_GREEN=0x9e55;
    C_HEADER=0xe73c; C_PANEL=0xf7be; C_PANEL2=0xe71c; C_BORDER=0xb618; C_CYAN=0x039b; C_ACTIVE=0x039b; C_ACTIVE_TEXT=0xffff; C_ACCENT=0x039b; C_SHADOW=0xb618; C_HILITE=0xffff;
  }
  for(int i=0;i<6;i++){road_colours[i]=road_palette[next][i];road_casing_colours[i]=road_casing_palette[next][i];}
  C_ROAD=road_colours[0];C_MAP_BG=map_canvas[next];
  appearance_apply_roles();map_apply_palette();
  invalidate_map_palette();
  if(changed)write_theme_state_raw(theme_resolved);
}

static u16 display_fb[FB_PIX] __attribute__((aligned(4)));
/* Array indirection preserves sizeof(fb) for the native renderer/test tools. */
static u16 (*render_fb)[FB_PIX]=&display_fb;
#define fb (*render_fb)
#include "display_contrast.h"
static int render_background_dirty=1;
static u32 overlay_input_serial;
static void render_checkpoint(void);
static void popup_reset(void);
static void popup_settle_for_capture(u32 now);
static int clip_x=0,clip_y=0,clip_right=W,clip_bottom=H;
/* The top-level glass contains the clipped content of every foreground card. */
static u8 *overlay_rows;
static void overlay_mark_rows(int top,int bottom){
 if(!overlay_rows)return;
 if(top<clip_y)top=clip_y;
 if(bottom>clip_bottom)bottom=clip_bottom;
 if(top<0)top=0;
 if(bottom>H)bottom=H;
 for(int row=top;row<bottom;row++)overlay_rows[row]=1;
}

static u8 font[FONT_BYTES];
static int font_ok=0;

static unsigned slen(const char*s){unsigned n=0;while(s&&s[n])n++;return n;}
static int streq(const char*a,const char*b){if(!a||!b)return 0;while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int starts(const char*s,const char*p){while(*p){if(*s++!=*p++)return 0;}return 1;}
static void memzero(void*p,unsigned n){u8*d=(u8*)p;while(n--)*d++=0;}
static int atoi0(const char*s){int neg=0,v=0;if(*s=='-'){neg=1;s++;}while(*s>='0'&&*s<='9'){v=v*10+(*s-'0');s++;}return neg?-v:v;}
#include "utf8.h"
#ifndef CLIO_UNICODE
#define CLIO_UNICODE 0
#endif
#if CLIO_UNICODE
#include "global_text.h"
#endif
static void copystr(char*d,unsigned cap,const char*s){utf8_copy(d,cap,s,0xffffffffu);}
static void copystr_limit(char*d,unsigned cap,const char*s,unsigned maxc){utf8_copy(d,cap,s,maxc);}
static void appendstr(char*d,unsigned cap,const char*s){unsigned n=slen(d);if(n<cap)utf8_copy(d+n,cap-n,s,0xffffffffu);}
static void append_int(char*d,unsigned cap,int v){char t[16];unsigned n=0;if(v<0){appendstr(d,cap,"-");v=-v;}do{t[n++]=(char)('0'+v%10);v/=10;}while(v&&n<sizeof(t));while(n){char q[2]={t[--n],0};appendstr(d,cap,q);}}

static void log_append(const char*path,const char*s){long fd=s_open(path,O_WRONLY_|O_CREAT_|O_APPEND_,0666);if(fd<0)return;s_write((int)fd,s,slen(s));s_write((int)fd,"\n",1);s_close((int)fd);}

static void px(int x,int y,u16 c){if((unsigned)x<W&&(unsigned)y<H)fb[y*W+x]=c;}
static void fill(int x,int y,int w,int h,u16 c){int yy,xx;if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>W)w=W-x;if(y+h>H)h=H-y;if(w<=0||h<=0)return;for(yy=y;yy<y+h;yy++)for(xx=x;xx<x+w;xx++)fb[yy*W+xx]=c;}
static void rect(int x,int y,int w,int h,u16 c){int i;for(i=0;i<w;i++){px(x+i,y,c);px(x+i,y+h-1,c);}for(i=0;i<h;i++){px(x,y+i,c);px(x+w-1,y+i,c);}}
/* The compact skin shares only font/shape primitives with Next. The original
 * map geometry, shared screens and input state machine remain the UI baseline. */
#define CLIO_UI_ALPHA 1
static int hud_ink_alpha=16;
#include "ui_raster.h"
/* Fit complete UTF-8 code points, adding an ellipsis inside the measured cell. */
static void compact_fit(int x,int y,int w,int face,const char*s,u16 c){
 if(!s||w<=0)return;
#if CLIO_UNICODE
 if(cliou_ready()&&utf8_native(s)){label(x,y,face,s,c,w);return;}
#endif
 if(width(s,face)<=w){label(x,y,face,s,c,w);return;}
 char b[160];int used=0,advance=0,reserve=width("…",face);const char*p=s;
 if(reserve>w)return;
 while(*p){const char*start=p;int cp=cp_code(&p),bytes=(int)(p-start);int step=cp_glyphs[face*98+cp_slot(cp)].advance;
  if(advance+step+reserve>w||used+bytes+4>=(int)sizeof(b))break;
  while(start<p)b[used++]=*start++;advance+=step;
 }b[used]=0;appendstr(b,sizeof(b),"…");label(x,y,face,b,c,w);
}
#if CLIO_UNICODE
int cliou_open(const char*path){return(int)s_open(path,O_RDONLY_,0);}
void cliou_close(int fd){if(fd>=0)s_close(fd);}
int cliou_size(int fd){return(int)s_lseek(fd,0,2);}
int cliou_read(int fd,unsigned off,void*data,unsigned len){if(s_lseek(fd,(long)off,SEEK_SET_)<0)return 0;return s_read(fd,data,len)==(long)len;}
void*cliou_map(int fd,unsigned off,unsigned len){unsigned pagesize=4096;
#ifdef HOST_TEST
 pagesize=(unsigned)getpagesize();
#endif
 unsigned page=off&~(pagesize-1),delta=off-page;if(len>0x7fffffffu-delta)return 0;void*p=s_mmap2(0,len+delta,1,2,fd,page>>12);return p?(u8*)p+delta:0;}
void cliou_unmap(void*p,unsigned off,unsigned len){if(!p)return;unsigned pagesize=4096;
#ifdef HOST_TEST
 pagesize=(unsigned)getpagesize();
#endif
 unsigned page=off&~(pagesize-1),delta=off-page;if(len>0x7fffffffu-delta)return;s_munmap((u8*)p-delta,len+delta);}
void cliou_pixel(int x,int y,unsigned short colour,int alpha){blend_pixel(x,y,colour,alpha);}
#endif
static void compact_center(int cx,int y,int w,int face,const char*s,u16 c){int tw=width(s,face);compact_fit(cx-(tw<w?tw:w)/2,y,w,face,s,c);}
static void ui_surface(int x,int y,int w,int h,u16 c){round_rect(x,y,w,h,4,c,15);}
static void ui_choice(int x,int y,int w,int h,int selected){
 ui_surface(x,y,w,h,selected?C_ACTIVE:C_PANEL2);
}
/* Proportional list position; no indicator when the complete list fits. */
struct UiScroll {int top,height;};
static struct UiScroll ui_scroll_geometry(int y,int height,int first,int visible,int total){
 if(height<=0||visible<=0||total<=visible)return (struct UiScroll){0};
 int thumb=(int)((long long)height*visible/total);if(thumb<8)thumb=8;if(thumb>height)thumb=height;
 int last=total-visible;if(first<0)first=0;if(first>last)first=last;
 return (struct UiScroll){y+(int)((long long)(height-thumb)*first/last),thumb};
}
static void ui_scrollbar(int x,int y,int height,int first,int visible,int total){
 struct UiScroll b=ui_scroll_geometry(y,height,first,visible,total);if(!b.height)return;
 /* Translucent rounded strokes preserve the backing glass and caller fade. */
 round_rect(x,y,4,height,2,C_MUTED,4);
 round_rect(x,b.top,4,b.height,2,C_CYAN,12);
}
static u16 ui_choice_text(int selected){return selected?C_ACTIVE_TEXT:C_WHITE;}
static void line1(int x0,int y0,int x1,int y1,u16 c,int wid){int dx=x1>x0?x1-x0:x0-x1,sx=x0<x1?1:-1;int dy=-(y1>y0?y1-y0:y0-y1),sy=y0<y1?1:-1,err=dx+dy;for(;;){int a,b,r=wid/2;for(a=-r;a<=r;a++)for(b=-r;b<=r;b++)px(x0+a,y0+b,c);if(x0==x1&&y0==y1)break;int e2=2*err;if(e2>=dy){err+=dy;x0+=sx;}if(e2<=dx){err+=dx;y0+=sy;}}}

static int load_font(void){long fd=s_open(FONT_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,font,FONT_BYTES);s_close((int)fd);font_ok=(n==FONT_BYTES);return font_ok;}
static void text(int x,int y,const char*s,u16 c,int scale){
 label(x,y,scale<=1?0:1,s,c,0);
}
static int textw(const char*s,int scale){return width(s,scale<=1?0:1);}
/* Fixed-width font helper used by the global header.  Metadata is shortened
 * before drawing so malformed/very long AVRCP strings can never enter the
 * reserved volume/temperature/time cells. */

#include "boot_transition.h"

static int fb_flush(void){long fd=s_open(FB_PATH,O_WRONLY_|O_CREAT_,0666);if(fd<0)return 0;s_lseek((int)fd,0,SEEK_SET_);long n=s_write((int)fd,display_output_pixels(fb,FB_PIX),sizeof(fb));s_close((int)fd);return n==(long)sizeof(fb);}

#include "power_sleep.h"

enum { THEME_DAY=0, THEME_NIGHT=1, THEME_AUTO=2 };
enum { DASH_MARGIN=6, DASH_TOP_H=44, DASH_GAP=6 };
enum { DASH_CARD_GPS=0, DASH_CARD_WEATHER, DASH_CARD_PHONE, DASH_PREF_RECENTS, DASH_CARD_NAV, DASH_CARD_TRIP, DASH_CARD_NEARBY, DASH_CARD_INTEL, DASH_CARD_DYNAMICS, DASH_CARD_COUNT };
/* Preserve saved widget IDs. ID 3 now selects the second Phone tab. */
enum { DASH_PHONE_BITS=(1<<DASH_CARD_PHONE)|(1<<DASH_PREF_RECENTS) };
/* Persistent deck positions are independent of the phone's Recents tab.
 * Keep disconnected and disabled cards in the ordering. */
enum { DASH_WIDGETS=DASH_CARD_COUNT-1 };
static const u8 dash_widget_ids[DASH_WIDGETS]={
 DASH_CARD_GPS,DASH_CARD_WEATHER,DASH_CARD_NAV,DASH_CARD_INTEL,DASH_CARD_TRIP,DASH_CARD_NEARBY,DASH_CARD_PHONE,DASH_CARD_DYNAMICS
};
#define DASH_DEFAULT_ORDER "01234756"
/* The v6 Link visibility field covers only the original eight card IDs. */
enum { DASH_LINK_MASK=0xff };
static char dash_order[DASH_WIDGETS+1]=DASH_DEFAULT_ORDER;
static void dash_order_load(const char*s){
 unsigned seen=0,len=slen(s);
 if(len!=DASH_WIDGETS&&len!=DASH_WIDGETS-1)return;
 char order[DASH_WIDGETS+1];int j=0;
 for(unsigned i=0;i<len;i++){
  unsigned n=(unsigned)(s[i]-'0');
  if(n>=len||(seen&(1u<<n)))return;
  seen|=1u<<n;
  order[j++]=s[i];
  /* Upgrade seven-widget decks without reordering the driver's choices. */
  if(len<DASH_WIDGETS&&dash_widget_ids[n]==DASH_CARD_TRIP)order[j++]='7';
 }
 order[j]=0;copystr(dash_order,sizeof(dash_order),order);
}
static int dash_widget_id(int id){return id==DASH_PREF_RECENTS?DASH_CARD_PHONE:id;}
/* top_swap, bottom_swap and gps_hud are round-tripped for older Link clients only. */
struct Prefs {int bright,hoff,moff,autozoom,debug,theme,units,cameras,clock_auto,language,day_start,night_start,top_swap,bottom_swap,learn_history,destination_predictions,diversions,gps_hud,nav_chimes,auto_solar,auto_lights,avoid_motorways,avoid_tolls,avoid_ferries,prefer_smooth,trip_summary,lane_guidance,fast_wake,sleep_timeout,nav_autonomy,nav_auto_dest,nav_auto_traffic,nav_auto_usual,date_offset_days,weather_off,habitual_weather,habitual_epoch,calls,reverse_knob,signs_off,passive_off,brief_signs,advance,glass,sport_numerals,map_right,wide_map,dash_card,dash_motion,dash_arrival,dash_widgets_off,dash_media_status;};
static struct Prefs pref={50,0,0,1,0,THEME_AUTO,0,1,1,0,CLIO_DAY_START,CLIO_NIGHT_START,0,0,1,1,1,0,1,1,1,0,0,0,1,1,0,SLEEP_TIMEOUT_DEFAULT_M,2,1,1,1,0,0,0,0};
/* Independent migration marker; do not repurpose the packed Link settings.
 * The notice gates recording and history-derived assistance until acknowledged. */
#include "date_offset.h"
#define NI_PREF_SCHEMA 1
static int ni_pref_schema=NI_PREF_SCHEMA,ni_notice_pending=0,ni_notice_startup_arm=0;
static int history_locked;
static int ni_history_enabled(void){return !history_locked&&pref.learn_history&&!ni_notice_pending;}
static void ni_pref_defaults(void){pref.learn_history=pref.destination_predictions=pref.diversions=1;pref.nav_autonomy=2;pref.nav_auto_dest=pref.nav_auto_traffic=pref.nav_auto_usual=1;}
static int ni_notice_acknowledged(void){return !ni_notice_pending;}
static int pref_keyboard_language=-1;
/* The TomTom hardware export is authoritative when present; unknown hardware
 * keeps Bluetooth visible when the hardware export is unavailable. */
static int hw_bluetooth_enabled=1;
static u8 voice_settings[3]={0,1,1};
static char book_peer[18],msg_peer[18],voice_owner[18];
#ifdef HOST_TEST
#define CLIO_HW_EXPORT_PATH CLIO_HOST_ROOT "proc/barcelona/export_hw_var"
#else
#define CLIO_HW_EXPORT_PATH "/proc/barcelona/export_hw_var"
#endif
static void hardware_load_bluetooth(void){
 char data[4096];long fd=s_open(CLIO_HW_EXPORT_PATH,O_RDONLY_,0);
 if(fd<0)return;long n=s_read((int)fd,data,sizeof(data)-1);s_close((int)fd);
 if(n<=0)return;data[n]=0;
 for(char*line=data;*line;){
  char*end=line;while(*end&&*end!='\r'&&*end!='\n')end++;
  char sep=*end;*end=0;char*p=line;
  while(*p==' '||*p=='\t')p++;
  if(starts(p,"export ")){p+=7;while(*p==' '||*p=='\t')p++;}
  if(starts(p,"hw_bluetooth")){
   p+=12;while(*p==32||*p==9)p++;
   if(*p=='='){p++;while(*p==' '||*p=='\t'||*p=='\"'||*p=='\'')p++;
   if(*p=='0')hw_bluetooth_enabled=0;
   else if(*p=='1')hw_bluetooth_enabled=1;}
  }
  if(!sep)break;line=end+1;while(*line=='\r'||*line=='\n')line++;
 }
}
#include "ui_translations.h"
/* Internal unnamed-place sentinels are translated only at presentation. */
static const char*place_display_name(const char*s){if(!s)return "";if(streq(s,"MAP POINT"))return ui_tr("Map point");if(streq(s,"PHONE DESTINATION"))return ui_tr("Phone destination");if(streq(s,"FUEL"))return ui_tr("Fuel");if(streq(s,"PARKING"))return ui_tr("Parking");if(streq(s,"HOSPITAL"))return ui_tr("Hospital");return s;}
/* The source badge is BT in every language. Page titles and status messages
 * retain their translated phone wording outside English. */
static const char*bt_label(void){return pref.language==0?"Bluetooth":ui_tr("Phone connection");}
static const char*bt_source_label(void){return "BT";}
static const char*bt_unavailable_label(void){return pref.language==0?"Bluetooth unavailable":ui_tr("Phone connection unavailable");}
#define MAX_EXPLORE_ZOOM 9
static int prefs_dirty=0,prefs_delay=0;
static int pref_saw_auto_solar=0;
static int pref_sleep_timeout_clamped=0,pref_appearance_migrated=0;
static int prefs_last_write_ok;
static void save_prefs(void);
static void parse_pref_line(char*ln){char*eq=ln;while(*eq&&*eq!='=')eq++;if(!*eq)return;*eq++=0;
 /* Legacy head-unit consent cannot opt a phone in. Keep the epoch so an
  * old scan is invalid when Link enables this again. */
 if(streq(ln,"msgpeer")){if(slen(eq)==17)copystr(msg_peer,18,eq);return;}
 if(streq(ln,"rcadsp")){
  if(slen(eq)==3&&eq[0]>='0'&&eq[0]<='5'&&eq[1]>='0'&&eq[1]<='1'&&eq[2]>='0'&&eq[2]<='1')
   for(int i=0;i<3;i++)voice_settings[i]=eq[i]-'0';
  return;
 }
 if(streq(ln,"rcapeer")){if(slen(eq)==17)copystr(voice_owner,18,eq);return;}
 if(streq(ln,"bookpeer")){if(slen(eq)==17)copystr(book_peer,18,eq);return;}
 if(streq(ln,"habitualweatherlink")){pref.habitual_weather=streq(eq,"1");return;}
 if(streq(ln,"habitualepoch")){int v=atoi0(eq);pref.habitual_epoch=v>0?v:0;return;}
 if(streq(ln,"weatheroff")){pref.weather_off=streq(eq,"1");return;}
 if(streq(ln,"dateoffsetdays")){pref.date_offset_days=clio_date_parse_offset(eq);return;}
 if(streq(ln,"daybright")){display_brightness[0]=display_brightness_clamp(display_percent_parse(eq));return;}
 if(streq(ln,"nightbright")){display_brightness[1]=display_brightness_clamp(display_percent_parse(eq));return;}
 if(streq(ln,"daycontrastpct")){display_contrast[0]=display_percent_parse(eq);return;}
 if(streq(ln,"nightcontrastpct")){display_contrast[1]=display_percent_parse(eq);return;}
 /* Upgrade the original local 0..5 shadow calibration if it was installed. */
 if(streq(ln,"daycontrast")){int n=display_percent_parse(eq);display_contrast[0]=display_contrast_clamp(n*20);return;}
 if(streq(ln,"nightcontrast")){int n=display_percent_parse(eq);display_contrast[1]=display_contrast_clamp(n*20);return;}
 if(streq(ln,"appearancecatalog")){appearance_catalog_seen=streq(eq,"1");return;}
 if(starts(ln,"appearanceslot")&&ln[14]>='1'&&ln[14]<='8'&&!ln[15]){
  struct Appearance p;
  if(ap_from_hex(&p,eq)&&ap_present(&p)){p.revision=0;appearance_library.slot[ln[14]-'1']=p;}
  return;
 }
 if(streq(ln,"appearance")||streq(ln,"appearancecustom")){
 struct Appearance p;
 if(ap_from_hex(&p,eq)){
  if(ap_reset_retired(&p))pref_appearance_migrated=1;
  if(streq(ln,"appearance"))appearance=p;
  else if(p.enabled)appearance_custom=p;
 }
 return;
}if(streq(ln,"daystart")){pref.day_start=clio_theme_time(eq,CLIO_DAY_START);return;}if(streq(ln,"nightstart")){pref.night_start=clio_theme_time(eq,CLIO_NIGHT_START);return;}if(streq(ln,"sleeptimeout")){int rw=0;pref.sleep_timeout=sleep_timeout_parse(eq,&rw);if(rw)pref_sleep_timeout_clamped=1;return;}int v=atoi0(eq);if(streq(ln,"bright"))pref.bright=v;else if(streq(ln,"hoff"))pref.hoff=v;else if(streq(ln,"moff"))pref.moff=v;else if(streq(ln,"autozoom"))pref.autozoom=1;else if(streq(ln,"debug"))pref.debug=v?1:0;else if(streq(ln,"theme"))pref.theme=v;else if(streq(ln,"units"))pref.units=v;else if(streq(ln,"cameras"))pref.cameras=v>=0&&v<=3?v:1;else if(streq(ln,"clockauto"))pref.clock_auto=v?1:0;else if(streq(ln,"language"))pref.language=v>=0&&v<UI_LANGUAGE_COUNT?v:0;else if(streq(ln,"manualzoom")){(void)v;}else if(streq(ln,"keyboardlanguage"))pref_keyboard_language=v>=0&&v<UI_LANGUAGE_COUNT?v:-1;
 else if(streq(ln,"map_right"))pref.map_right=v==1;
 else if(streq(ln,"wide_map"))pref.wide_map=v==1;
 else if(streq(ln,"dash_motion"))pref.dash_motion=v>=0&&v<=2?v:0;
 else if(streq(ln,"dash_media_status"))pref.dash_media_status=v==1;
 else if(streq(ln,"dash_arrival"))pref.dash_arrival=v==1;
 /* P1-P4 used 1 for Trip. Trips now lives exclusively on MAP. */
 else if(streq(ln,"dash_card"))pref.dash_card=v==2?DASH_CARD_WEATHER:v==4?DASH_CARD_PHONE:DASH_CARD_GPS;
 else if(streq(ln,"dash_main"))pref.dash_card=v==1?DASH_CARD_WEATHER:v==3?DASH_CARD_PHONE:DASH_CARD_GPS;
 else if(streq(ln,"dash_order"))dash_order_load(eq);
 else if(streq(ln,"dash_widget"))pref.dash_card=v>=0&&v<DASH_CARD_COUNT?v:0;
 else if(streq(ln,"dash_widgets_off")){
  pref.dash_widgets_off=v&((1<<DASH_CARD_COUNT)-1);
  /* Keep Phone if either of the previous lists was enabled. */
  if((v&DASH_PHONE_BITS)!=DASH_PHONE_BITS)pref.dash_widgets_off&=~DASH_PHONE_BITS;
 }
 /* Early templates paired a primary Media card with a forecast. */
 else if(streq(ln,"dash_aux")){if(v==2&&pref.dash_card==DASH_CARD_GPS)pref.dash_card=DASH_CARD_WEATHER;}
 else if(streq(ln,"dash_gps")){if(v==1)pref.dash_card=DASH_CARD_GPS;}
 else if(streq(ln,"hudtopswap"))pref.top_swap=v?1:0;
 else if(streq(ln,"hudbottomswap"))pref.bottom_swap=v?1:0;
 else if(streq(ln,"navschema"))ni_pref_schema=v>0?v:0;
 else if(streq(ln,"navnotice"))ni_notice_pending=v!=1;
 else if(streq(ln,"learnhistory"))pref.learn_history=v?1:0;
 else if(streq(ln,"destpredictions"))pref.destination_predictions=v?1:0;
 else if(streq(ln,"diversions"))pref.diversions=v?1:0;
 else if(streq(ln,"phonecalls"))pref.calls=v==1;
 else if(streq(ln,"gpshud"))pref.gps_hud=v?1:0;
 else if(streq(ln,"navautonomy"))pref.nav_autonomy=v>=0&&v<=2?v:1;
 else if(streq(ln,"navautodest"))pref.nav_auto_dest=!!v;
 else if(streq(ln,"navautotraffic"))pref.nav_auto_traffic=!!v;
 else if(streq(ln,"navautousual"))pref.nav_auto_usual=!!v;
 else if(streq(ln,"navchimes"))pref.nav_chimes=v>=0&&v<=2?v:1;
 else if(streq(ln,"autosolar")){pref.auto_solar=v?1:0;pref_saw_auto_solar=1;}
 else if(streq(ln,"autolights"))pref.auto_lights=v?1:0;
 else if(streq(ln,"avoidmotorways"))pref.avoid_motorways=v?1:0;
 else if(streq(ln,"avoidtolls"))pref.avoid_tolls=v?1:0;
 else if(streq(ln,"prefersmooth"))pref.prefer_smooth=v?1:0;
 else if(streq(ln,"avoidferries"))pref.avoid_ferries=v?1:0;
 else if(streq(ln,"tripsummary"))pref.trip_summary=v?1:0;
 else if(streq(ln,"laneguidance")){pref.lane_guidance=v?1:0;pref.signs_off=pref.passive_off=!v;}
 else if(streq(ln,"signsoff"))pref.signs_off=!!v;
 else if(streq(ln,"passiveoff"))pref.passive_off=!!v;
 else if(streq(ln,"briefsigns"))pref.brief_signs=!!v;
 else if(streq(ln,"glass"))pref.glass=v>=0&&v<=3?v:0;
 else if(streq(ln,"sport_numerals"))pref.sport_numerals=v?1:0;
 else if(streq(ln,"advance"))pref.advance=v>=0&&v<=2?v:0;
 else if(streq(ln,"reverseknob"))pref.reverse_knob=v==1;
 else if(streq(ln,"fastwake"))pref.fast_wake=v?1:0;}
static void load_prefs(void){pref.prefer_smooth=0;dash_order_load(DASH_DEFAULT_ORDER);pref.map_right=pref.wide_map=pref.dash_card=pref.dash_motion=pref.dash_widgets_off=pref.dash_media_status=0;pref.dash_arrival=1;pref.signs_off=pref.passive_off=pref.brief_signs=pref.advance=pref.glass=pref.sport_numerals=0;pref.reverse_knob=0;voice_settings[0]=0;voice_settings[1]=voice_settings[2]=1;msg_peer[0]=voice_owner[0]=book_peer[0]=0;pref.calls=0;pref.habitual_weather=pref.habitual_epoch=0;pref.weather_off=0;pref.date_offset_days=0;pref.bright=50;pref.autozoom=1;display_brightness[0]=display_brightness[1]=-1;display_contrast[0]=display_contrast[1]=0;ap_library_reset(&appearance_library);appearance_catalog_seen=appearance_slot=0;ap_reset(&appearance);ap_reset(&appearance_custom);appearance_initialized=1;pref.day_start=CLIO_DAY_START;pref.night_start=CLIO_NIGHT_START;ni_pref_defaults();ni_pref_schema=0;ni_notice_pending=1;ni_notice_startup_arm=0;pref.nav_chimes=1;pref.auto_solar=1;pref.auto_lights=1;pref.avoid_motorways=pref.avoid_tolls=pref.avoid_ferries=0;pref.trip_summary=1;pref.lane_guidance=1;pref.fast_wake=0;pref.sleep_timeout=SLEEP_TIMEOUT_DEFAULT_M;pref_saw_auto_solar=0;pref_sleep_timeout_clamped=0;pref_appearance_migrated=0;char b[4096],ln[AP_HEX+32];unsigned u=0;long fd=s_open(PREF_PATH,O_RDONLY_,0);if(fd>=0){long n=s_read((int)fd,b,sizeof(b));s_close((int)fd);if(n>0){for(long i=0;i<n;i++){char c=b[i];if(c=='\r'||c=='\n'){if(u){ln[u]=0;parse_pref_line(ln);u=0;}}else if(u+1<sizeof(ln))ln[u++]=c;}if(u){ln[u]=0;parse_pref_line(ln);}}}if(pref.bright<10)pref.bright=10;if(pref.bright>100)pref.bright=100;
 for(int m=0;m<2;m++)if(display_brightness[m]<0)display_brightness[m]=pref.bright;
 pref.bright=display_brightness[theme_resolved?1:0];
 if(pref.theme<THEME_DAY||pref.theme>THEME_AUTO)pref.theme=THEME_AUTO;if(pref.units<0||pref.units>2)pref.units=0;if(pref.nav_chimes<0||pref.nav_chimes>2)pref.nav_chimes=1;if(pref.hoff*60+pref.moff< -720||pref.hoff*60+pref.moff>840)pref.hoff=pref.moff=0;if(!clio_theme_schedule_valid(pref.day_start,pref.night_start)){pref.day_start=CLIO_DAY_START;pref.night_start=CLIO_NIGHT_START;}if(!pref_saw_auto_solar)pref.auto_solar=(pref.day_start==CLIO_DAY_START&&pref.night_start==CLIO_NIGHT_START)?1:0;int st_clamped=sleep_timeout_clamp(pref.sleep_timeout);if(st_clamped!=pref.sleep_timeout){pref.sleep_timeout=st_clamped;pref_sleep_timeout_clamped=1;}appearance_remember();if(!appearance_catalog_seen&&appearance_custom.enabled&&!ap_present(&appearance_library.slot[0]))
  (void)ap_library_save(&appearance_library,0,&appearance_custom);
 /* Legacy opt-in settings could not distinguish untouched defaults from
  * explicit opt-outs. Apply the new defaults once, but do not collect or
  * act until the stationary notice is acknowledged. Persist pending state
  * together with the migrated settings, so a power loss cannot repeat it. */
 int migrate=ni_pref_schema<NI_PREF_SCHEMA;
 if(migrate){ni_pref_defaults();ni_pref_schema=NI_PREF_SCHEMA;ni_notice_pending=1;}
 if(migrate||pref_sleep_timeout_clamped||pref_appearance_migrated)save_prefs();}
/* Shared with the splash; the definition follows the wall-clock helpers. */
static void seed_boot_theme(void);
static void save_prefs(void){char b[4096];b[0]=0;appendstr(b,sizeof(b),"version=10\nbright=");append_int(b,sizeof(b),pref.bright);
 appendstr(b,sizeof(b),"\ndaybright=");append_int(b,sizeof(b),display_brightness_clamp(display_brightness[0]));
 appendstr(b,sizeof(b),"\nnightbright=");append_int(b,sizeof(b),display_brightness_clamp(display_brightness[1]));
 appendstr(b,sizeof(b),"\nhoff=");append_int(b,sizeof(b),pref.hoff);appendstr(b,sizeof(b),"\nmoff=");append_int(b,sizeof(b),pref.moff);appendstr(b,sizeof(b),"\nautozoom=1\ndebug=");append_int(b,sizeof(b),pref.debug);appendstr(b,sizeof(b),"\ntheme=");append_int(b,sizeof(b),pref.theme);appendstr(b,sizeof(b),"\nunits=");append_int(b,sizeof(b),pref.units);appendstr(b,sizeof(b),"\ncameras=");append_int(b,sizeof(b),pref.cameras);appendstr(b,sizeof(b),"\nclockauto=");append_int(b,sizeof(b),pref.clock_auto);appendstr(b,sizeof(b),"\nlanguage=");append_int(b,sizeof(b),pref.language);appendstr(b,sizeof(b),"\ndaystart=");append_int(b,sizeof(b),pref.day_start);appendstr(b,sizeof(b),"\nnightstart=");append_int(b,sizeof(b),pref.night_start);appendstr(b,sizeof(b),"\nkeyboardlanguage=");append_int(b,sizeof(b),pref_keyboard_language);
 appendstr(b,sizeof(b),"\ndaycontrastpct=");append_int(b,sizeof(b),display_contrast_clamp(display_contrast[0]));
 appendstr(b,sizeof(b),"\nnightcontrastpct=");append_int(b,sizeof(b),display_contrast_clamp(display_contrast[1]));
 appendstr(b,sizeof(b),"\nmap_right=");append_int(b,sizeof(b),pref.map_right);
 appendstr(b,sizeof(b),"\nwide_map=");append_int(b,sizeof(b),pref.wide_map);
 appendstr(b,sizeof(b),"\ndash_motion=");append_int(b,sizeof(b),pref.dash_motion);
 appendstr(b,sizeof(b),"\nsport_numerals=");append_int(b,sizeof(b),pref.sport_numerals);
 appendstr(b,sizeof(b),"\ndash_media_status=");append_int(b,sizeof(b),pref.dash_media_status);
 appendstr(b,sizeof(b),"\ndash_arrival=");append_int(b,sizeof(b),pref.dash_arrival);
 appendstr(b,sizeof(b),"\ndash_order=");appendstr(b,sizeof(b),dash_order);
 appendstr(b,sizeof(b),"\ndash_widget=");append_int(b,sizeof(b),pref.dash_card);
 appendstr(b,sizeof(b),"\ndash_widgets_off=");append_int(b,sizeof(b),pref.dash_widgets_off);
 appendstr(b,sizeof(b),"\nhudtopswap=");append_int(b,sizeof(b),pref.top_swap);
 appendstr(b,sizeof(b),"\nhudbottomswap=");append_int(b,sizeof(b),pref.bottom_swap);
 appendstr(b,sizeof(b),"\nhabitualweatherlink=");append_int(b,sizeof(b),pref.habitual_weather);
 appendstr(b,sizeof(b),"\nhabitualepoch=");append_int(b,sizeof(b),pref.habitual_epoch);
 appendstr(b,sizeof(b),"\nweatheroff=");append_int(b,sizeof(b),pref.weather_off);
 appendstr(b,sizeof(b),"\ndateoffsetdays=");append_int(b,sizeof(b),pref.date_offset_days);
 appendstr(b,sizeof(b),"\nnavschema=");append_int(b,sizeof(b),ni_pref_schema);
 appendstr(b,sizeof(b),"\nnavnotice=");append_int(b,sizeof(b),ni_notice_acknowledged());
 appendstr(b,sizeof(b),"\nlearnhistory=");append_int(b,sizeof(b),pref.learn_history);
 appendstr(b,sizeof(b),"\ndestpredictions=");append_int(b,sizeof(b),pref.destination_predictions);
 appendstr(b,sizeof(b),"\ndiversions=");append_int(b,sizeof(b),pref.diversions);
 if(msg_peer[0]){appendstr(b,sizeof(b),"\nmsgpeer=");appendstr(b,sizeof(b),msg_peer);}
 appendstr(b,sizeof(b),"\nrcadsp=");
 for(int i=0;i<3;i++)append_int(b,sizeof(b),voice_settings[i]);
 if(voice_owner[0]){appendstr(b,sizeof(b),"\nrcapeer=");appendstr(b,sizeof(b),voice_owner);}
 if(book_peer[0]){appendstr(b,sizeof(b),"\nbookpeer=");appendstr(b,sizeof(b),book_peer);}
 appendstr(b,sizeof(b),"\nphonecalls=");append_int(b,sizeof(b),pref.calls);
 appendstr(b,sizeof(b),"\ngpshud=");append_int(b,sizeof(b),pref.gps_hud);
 appendstr(b,sizeof(b),"\nnavautonomy=");append_int(b,sizeof(b),pref.nav_autonomy);
 appendstr(b,sizeof(b),"\nnavautodest=");append_int(b,sizeof(b),pref.nav_auto_dest);
 appendstr(b,sizeof(b),"\nnavautotraffic=");append_int(b,sizeof(b),pref.nav_auto_traffic);
 appendstr(b,sizeof(b),"\nnavautousual=");append_int(b,sizeof(b),pref.nav_auto_usual);
 appendstr(b,sizeof(b),"\nnavchimes=");append_int(b,sizeof(b),pref.nav_chimes);
 appendstr(b,sizeof(b),"\nautosolar=");append_int(b,sizeof(b),pref.auto_solar);
 appendstr(b,sizeof(b),"\nautolights=");append_int(b,sizeof(b),pref.auto_lights);
 appendstr(b,sizeof(b),"\navoidmotorways=");append_int(b,sizeof(b),pref.avoid_motorways);
 appendstr(b,sizeof(b),"\navoidtolls=");append_int(b,sizeof(b),pref.avoid_tolls);
 appendstr(b,sizeof(b),"\nprefersmooth=");append_int(b,sizeof(b),pref.prefer_smooth);
 appendstr(b,sizeof(b),"\navoidferries=");append_int(b,sizeof(b),pref.avoid_ferries);
 appendstr(b,sizeof(b),"\ntripsummary=");append_int(b,sizeof(b),pref.trip_summary);
 appendstr(b,sizeof(b),"\nlaneguidance=");append_int(b,sizeof(b),pref.lane_guidance);
 appendstr(b,sizeof(b),"\nsignsoff=");append_int(b,sizeof(b),pref.signs_off);
 appendstr(b,sizeof(b),"\npassiveoff=");append_int(b,sizeof(b),pref.passive_off);
 appendstr(b,sizeof(b),"\nbriefsigns=");append_int(b,sizeof(b),pref.brief_signs);
 appendstr(b,sizeof(b),"\nadvance=");append_int(b,sizeof(b),pref.advance);
 appendstr(b,sizeof(b),"\nglass=");append_int(b,sizeof(b),pref.glass);
 appendstr(b,sizeof(b),"\nreverseknob=");append_int(b,sizeof(b),pref.reverse_knob);
 appendstr(b,sizeof(b),"\nfastwake=");append_int(b,sizeof(b),pref.fast_wake);
 appendstr(b,sizeof(b),"\nsleeptimeout=");append_int(b,sizeof(b),sleep_timeout_clamp(pref.sleep_timeout));
 appearance_init();char themehex[AP_HEX+1];ap_to_hex(&appearance,themehex);
 appendstr(b,sizeof(b),"\nappearance=");appendstr(b,sizeof(b),themehex);
 if(appearance_custom.enabled){
  ap_to_hex(&appearance_custom,themehex);
  appendstr(b,sizeof(b),"\nappearancecustom=");appendstr(b,sizeof(b),themehex);
 }
 appendstr(b,sizeof(b),"\nappearancecatalog=1");
 for(int i=0;i<AP_LIBRARY_MAX;i++)if(ap_present(&appearance_library.slot[i])){
  ap_to_hex(&appearance_library.slot[i],themehex);
  appendstr(b,sizeof(b),"\nappearanceslot");append_int(b,sizeof(b),i+1);
  appendstr(b,sizeof(b),"=");appendstr(b,sizeof(b),themehex);
 }
 appendstr(b,sizeof(b),"\n");
 prefs_last_write_ok=0;long fd=s_open(PREF_TMP_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);
 if(fd>=0){long w=s_write((int)fd,b,slen(b));s_close((int)fd);
  if(w==(long)slen(b)){s_sync();if(s_rename(PREF_TMP_PATH,PREF_PATH)==0){s_sync();prefs_last_write_ok=1;}}
 }
 if(!prefs_last_write_ok)s_unlink(PREF_TMP_PATH);
 prefs_dirty=!prefs_last_write_ok;prefs_delay=prefs_dirty?100:0;}

static void prefs_mark_dirty(void){prefs_dirty=1;prefs_delay=10;}
static void prefs_service(void){if(!prefs_dirty)return;if(prefs_delay>0){prefs_delay--;return;}save_prefs();}

static void remove_stale_logs(void){
  s_unlink(ROUTING_STATUS_PATH);
  s_unlink(STATE_LOG); s_unlink(KEY_LOG); s_unlink(FOCUS_LOG);
  s_unlink(BT_LOG); s_unlink(CSW_LOG_PATH); s_unlink(OLD_AUDIO_LOG); s_unlink(OLD_GPS_LOG);
#ifndef HOST_TEST
  s_unlink("./clio843/wake.txt"); s_unlink("./clio843/wake.tmp"); s_unlink("./clio843/wkstep.txt");
  s_unlink("./clio843/wake.log"); s_unlink("./clio843/wake.bak"); s_unlink("./clio843/wkstep.bak");
  s_unlink("./clio843/wkerr.bak"); s_unlink("./clio843/prevboot.txt");
  s_unlink("/tmp/clioplay-bin/mount.log"); s_unlink("/tmp/clioplay-bin/unmount.log");
#endif
}
/* Shared volatile debug gate for helper daemons.  Publish the new state before
 * deleting logs so an independently-running producer cannot recreate them. */
static void debug_state_write(void){char b[2];b[0]=pref.debug?'1':'0';b[1]='\n';long fd=s_open(DEBUG_STATE_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd>=0){s_write((int)fd,b,2);s_close((int)fd);}}
static void debug_log(const char*path,const char*s){if(pref.debug)log_append(path,s);}
static struct {
 u32 started;
 int active,wake,map_shown,fade_shown,input_used,route_pending;
} startup_timing;
static void startup_timing_begin(u32 now,int wake){
 memzero(&startup_timing,sizeof(startup_timing));
 startup_timing.started=now;
 startup_timing.active=1;
 startup_timing.wake=wake;
}
static void startup_timing_mark(const char*stage,u32 now){
 if(!pref.debug||!startup_timing.active)return;
 char line[112]="STARTUP ";
 appendstr(line,sizeof(line),startup_timing.wake?"WAKE ":"COLD ");
 appendstr(line,sizeof(line),stage);
 appendstr(line,sizeof(line)," ELAPSED_MS=");
 append_int(line,sizeof(line),(int)(now-startup_timing.started));
 appendstr(line,sizeof(line)," MONOTONIC_MS=");
 append_int(line,sizeof(line),(int)now);
 debug_log(STATE_LOG,line);
}

static int read_int_file(const char*p,int def){char b[24];long fd=s_open(p,O_RDONLY_,0);if(fd<0)return def;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return def;b[n]=0;return atoi0(b);}
static void write_int_file(const char*p,int v){char b[16];b[0]=0;append_int(b,sizeof(b),v);long fd=s_open(p,O_WRONLY_,0);if(fd>=0){s_write((int)fd,b,slen(b));s_close((int)fd);}}
static void apply_brightness(void){int mx=read_int_file(BL_MAX,100);if(mx<1)mx=100;write_int_file(BL_VAL,(pref.bright*mx+50)/100);}

static u32 udiv32(u32 n,u32 d);

struct GPS {int fix,sats; s32 lat,lon; int mph10,course; int hour,min,sec,day,mon,year; int hdop10,gst_dm,alt_valid,alt_dm;};
static struct GPS gps;static u32 gps_fix_ms=0,gps_gst_ms=0;
/* Horizontal accuracy for the GPS panel. $GPGST error estimates win while
 * fresh; otherwise the GGA HDOP is scaled by a typical 5 m range error. */
#define GPS_GST_FRESH_MS 3000u
#define GPS_HDOP_UERE_DM 50
#define DISPLAY_COURSE_UPDATE_MPH10 30 /* >=3.0 mph: GPS course is useful; below this freeze the last moving orientation. */

/* persist one tiny trusted last-fix record so a cold start can show
 * useful map context while the receiver reacquires satellites.  This is never
 * exposed as live GPS: speed/road/car marker remain suppressed until gps.fix. */
static int lastfix_valid=0,lastfix_live_seen=0;
static s32 lastfix_lat=0,lastfix_lon=0;static int lastfix_course=0;
static int load_last_fix(void){struct LastFixDisk d;if(!lastfix_read(LASTGPS_PATH,&d))return 0;lastfix_lat=d.lat;lastfix_lon=d.lon;lastfix_course=(int)d.course;lastfix_valid=1;return 1;}
#ifdef CLIO_THEME_TEST
static long theme_test_utc=-1;
#endif
static long theme_wall_clock_utc(void){
#ifdef CLIO_THEME_TEST
 return theme_test_utc;
#elif !defined(HOST_TEST)
 struct ktv v;return sc2(78,(long)&v,0)>=0?v.sec:-1;
#else
 time_t t=time(0);return t==(time_t)-1?-1:(long)t;
#endif
}
static void seed_boot_theme(void){apply_palette(clio_boot_night_ex(pref.theme,pref.auto_solar,theme_wall_clock_utc(),pref.hoff*60+pref.moff,pref.day_start,pref.night_start,lastfix_valid,lastfix_lat,lastfix_lon,read_theme_state_raw()));pref.bright=display_brightness[theme_resolved?1:0];}
static int save_last_fix(void){if(!lastfix_valid)return 0;struct LastFixDisk d;d.magic[0]='L';d.magic[1]='G';d.magic[2]='P';d.magic[3]='1';d.lat=lastfix_lat;d.lon=lastfix_lon;d.course=(u16)(lastfix_course>=0&&lastfix_course<=359?lastfix_course:0);d.pad=0;d.check=lastfix_check(d.lat,d.lon,d.course);long fd=s_open(LASTGPS_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd<0)return-1;long n=s_write((int)fd,&d,sizeof(d));s_close((int)fd);return n==(long)sizeof(d)?1:-1;}
static void remember_live_fix(void){if(!gps.fix)return;lastfix_lat=gps.lat;lastfix_lon=gps.lon;/* Preserve the last trustworthy moving orientation instead of overwriting it with stationary GPS-course noise. */if(!lastfix_valid||gps.mph10>=DISPLAY_COURSE_UPDATE_MPH10)lastfix_course=gps.course;lastfix_valid=1;if(!lastfix_live_seen){save_last_fix();lastfix_live_seen=1;}}
static u32 isqrt32(u32 v){u32 r=0,bit=1u<<30;while(bit>v)bit>>=2;while(bit){if(v>=r+bit){v-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}return r;}
static int parse_dec10(const char*s){int v=0,frac=0,neg=0;if(*s=='-'){neg=1;s++;}while(*s>='0'&&*s<='9'){v=v*10+(*s-'0');s++;}if(*s=='.'&&s[1]>='0'&&s[1]<='9')frac=s[1]-'0';return neg?-(v*10+frac):(v*10+frac);}
static s32 nmea_coord_e5(const char*s,int islon,char hemi){int deg=0;int digs=islon?3:2;for(int i=0;i<digs;i++){if(s[i]<'0'||s[i]>'9')return 0;deg=deg*10+s[i]-'0';}s+=digs;int min10k=0;int whole=0;while(*s>='0'&&*s<='9'){whole=whole*10+(*s-'0');s++;}min10k=whole*10000;if(*s=='.'){s++;int m=1000;while(*s>='0'&&*s<='9'&&m){min10k+=(*s-'0')*m;m/=10;s++;}}s32 e5=(s32)deg*100000+(s32)(min10k/6);if(hemi=='S'||hemi=='W')e5=-e5;return e5;}
static void parse_hhmmss(const char*s){
 for(int i=0;i<6;i++)if(s[i]<'0'||s[i]>'9')return;
 int hour=(s[0]-'0')*10+s[1]-'0',minute=(s[2]-'0')*10+s[3]-'0',second=(s[4]-'0')*10+s[5]-'0';
 if(hour>23||minute>59||second>60)return;
 gps.hour=hour;gps.min=minute;gps.sec=second;
}
static void parse_ddmmyy(const char*s){
 for(int i=0;i<6;i++)if(!s[i]||s[i]<'0'||s[i]>'9'){gps.day=gps.mon=gps.year=0;return;}
 int d=(s[0]-'0')*10+s[1]-'0',m=(s[2]-'0')*10+s[3]-'0',y=2000+(s[4]-'0')*10+s[5]-'0';
 if(d<1||d>clio_month_days(y,m)){gps.day=gps.mon=gps.year=0;return;}
 gps.day=d;gps.mon=m;gps.year=y;
}

/* Calendar helpers are shared with the offline local clock. */
static u32 mob_epoch(int,int,int,int,int,int);
/* Keep the receiver date raw in gps and mobility. Only calendar consumers
 * see the configured offset, so all existing epochs and model keys survive. */
static u32 gps_calendar_epoch(int h,int m,int s){
 return clio_date_shift(mob_epoch(gps.year,gps.mon,gps.day,h,m,s),pref.date_offset_days);
}
static int day_of_year0(void){u32 t=gps_calendar_epoch(0,0,0);return t<631152000u?-1:clio_date_doy(t);}
#include "global_clock.h"
static int phone_clock_valid=0;
static u32 phone_clock_utc=0,phone_clock_ms=0;
static u32 wake_clock_utc=0,wake_clock_ms=0;
static int local_clock_seconds(void){
 int utc_seconds;
 if(gps.hour>=0&&gps.hour<=23&&gps.min>=0&&gps.min<=59){
  int second=gps.sec<0?0:gps.sec>59?59:gps.sec;
  utc_seconds=gps.hour*3600+gps.min*60+second;
 }else if(phone_clock_valid){
  u32 utc=phone_clock_utc+udiv32(s_now_ms()-phone_clock_ms,1000u);
  utc_seconds=(int)(utc%86400u);
 }else if(wake_clock_utc){
  u32 utc=wake_clock_utc+udiv32(s_now_ms()-wake_clock_ms,1000u);
  utc_seconds=(int)(utc%86400u);
 }else{
  long utc=theme_wall_clock_utc();
  if(utc<1577836800L)return -1; /* A reset RTC can report the year 2000. */
  utc_seconds=(int)(utc%86400L);
 }
 int local=utc_seconds+pref.hoff*3600+pref.moff*60;
 return (local+86400)%86400;
}
static int local_clock_minutes(void){
 int seconds=local_clock_seconds();
 return seconds<0?-1:seconds/60;
}
/* Cached astronomical dawn/dusk resolver. Recomputes only on date/TZ change or
 * > 0.5 deg movement so normal 10 Hz model ticks pay zero solar math cost. */
static struct {int valid,doy,tz,status,dawn,dusk;s32 lat,lon;} solar_cache;
static int solar_current_doy(void){
 int doy=day_of_year0();
 if(doy>=0)return doy;
 if(phone_clock_valid){
  u32 utc=phone_clock_utc+udiv32(s_now_ms()-phone_clock_ms,1000u);
  doy=clio_utc_doy((long)utc);
  if(doy>=0)return doy;
 }
 return clio_utc_doy(theme_wall_clock_utc());
}
static int solar_theme_resolve(int*out_dawn,int*out_dusk){
 int has_pos=gps.fix||lastfix_valid;
 if(!has_pos)return SOLAR_INVALID;
 int doy=solar_current_doy();
 if(doy<0)return SOLAR_INVALID;
 s32 lat=gps.fix?gps.lat:lastfix_lat,lon=gps.fix?gps.lon:lastfix_lon;
 int tz=pref.hoff*60+pref.moff;
 s32 dlat=lat-solar_cache.lat;if(dlat<0)dlat=-dlat;
 s32 dlon=lon-solar_cache.lon;if(dlon<0)dlon=-dlon;
 if(!solar_cache.valid||solar_cache.doy!=doy||solar_cache.tz!=tz||dlat>50000||dlon>50000){
  int dawn=-1,dusk=-1;
  int st=clio_solar_times(doy,lat,lon,tz,&dawn,&dusk);
  solar_cache.valid=1;solar_cache.doy=doy;solar_cache.tz=tz;
  solar_cache.lat=lat;solar_cache.lon=lon;
  solar_cache.status=st;solar_cache.dawn=dawn;solar_cache.dusk=dusk;
 }
 if(out_dawn)*out_dawn=solar_cache.dawn;
 if(out_dusk)*out_dusk=solar_cache.dusk;
 return solar_cache.status;
}
/* VehicleStatus (PAC03700) CAN signals from vehicledaemon (model 29 verified):
 * - item 1: UserPerceivedState (1=On, 0/2=Standby/Off)
 * - item 2: HeadLights (0=Day, 1=Night — instant tunnel/auto-light night mode)
 * - item 3: Screen (1=rear camera owns display, 0=navigation)
 * Lights on selects Night immediately. Lights off defers to the solar or
 * custom schedule, including the vehicle daemon's startup replay. */
static struct {
 int lights_valid,lights_on;
 int user_valid,user_state,user_off_edge;
 int screen_valid,screen_state;
} vehicle_can;
/* Keep the yield across a PAC reconnect. Wait for an explicit handback. */
static struct {int yielded,remaining,select_source,report;u32 next;} screen_return;
#ifdef HOST_TEST
static u32 hud_now_ms(void);
#endif
static int auto_is_night(void){
 if(pref.auto_lights&&vehicle_can.lights_valid&&vehicle_can.lights_on)return 1;
 int minute=local_clock_minutes();
 if(pref.auto_solar&&minute>=0){
  int dawn=-1,dusk=-1;
  int st=solar_theme_resolve(&dawn,&dusk);
  if(st==SOLAR_ALWAYS_DAY)return 0;
  if(st==SOLAR_ALWAYS_NIGHT)return 1;
  if(st==SOLAR_OK){
   int night=clio_schedule_night(minute,dawn,dusk);
   if(night>=0)return night;
  }
 }
 int night=clio_schedule_night(minute,pref.day_start,pref.night_start);
 return night>=0?night:theme_resolved;
}
static void traffic_note_offroute_avoidance(void);
static void refresh_theme(void){
 int night=pref.theme==THEME_NIGHT?1:(pref.theme==THEME_DAY?0:auto_is_night());
 if(night!=theme_resolved){
  apply_palette(night);
  pref.bright=display_brightness[night?1:0];
  apply_brightness();
 }
}
static int split_csv(char*s,char**f,int max){int n=0;f[n++]=s;while(*s&&n<max){if(*s==','){*s=0;f[n++]=s+1;}s++;}return n;}
static u32 mob_epoch(int,int,int,int,int,int);
static void mob_rmc(u32,u32,int,s32,s32,int,int);
static int mobility_digits(const char*s,int n){for(int i=0;i<n;i++)if(!s[i]||s[i]<'0'||s[i]>'9')return 0;return 1;}
#include "dynamics.h"
static void parse_nmea(char*ln){char*f[20];int n;if(starts(ln,"$GPRMC,")||starts(ln,"$GNRMC,")){n=split_csv(ln,f,20);if(n>9){parse_hhmmss(f[1]);if(f[2][0]=='A'){gps.fix=1;gps_fix_ms=s_now_ms();gps.lat=nmea_coord_e5(f[3],0,f[4][0]);gps.lon=nmea_coord_e5(f[5],1,f[6][0]);int k10=parse_dec10(f[7]);gps.mph10=(k10*1151+500)/1000;gps.course=parse_dec10(f[8])/10;if(gps.course<0)gps.course=0;if(gps.course>359)gps.course%=360;}else{gps.fix=0;gps.mph10=0;}parse_ddmmyy(f[9]);
 u32 epoch=0xffffffffu;if(mobility_digits(f[1],6)&&mobility_digits(f[9],6))epoch=mob_epoch(2000+(f[9][4]-'0')*10+f[9][5]-'0',(f[9][2]-'0')*10+f[9][3]-'0',(f[9][0]-'0')*10+f[9][1]-'0',(f[1][0]-'0')*10+f[1][1]-'0',(f[1][2]-'0')*10+f[1][3]-'0',(f[1][4]-'0')*10+f[1][5]-'0');
 int valid=gps.fix&&mobility_digits(f[3],4)&&mobility_digits(f[5],5)&&(f[4][0]=='N'||f[4][0]=='S')&&(f[6][0]=='E'||f[6][0]=='W');
 u32 received=s_now_ms();
 mob_rmc(received,epoch,valid,gps.lat,gps.lon,gps.mph10,gps.course);
 dynamics.course_ok=valid&&mobility_digits(f[8],1)&&parse_dec10(f[8])<3600;
 dynamics_rmc(received,valid,f[1],f[7],gps.mph10);
 }}
else if(starts(ln,"$GPGGA,")||starts(ln,"$GNGGA,")){n=split_csv(ln,f,20);if(n>7){parse_hhmmss(f[1]);int q=atoi0(f[6]);gps.sats=atoi0(f[7]);gps.hdop10=q>0&&n>8&&f[8][0]>='0'&&f[8][0]<='9'?parse_dec10(f[8]):0;gps.alt_valid=q>0&&n>9&&((f[9][0]>='0'&&f[9][0]<='9')||(f[9][0]=='-'&&f[9][1]>='0'&&f[9][1]<='9'));gps.alt_dm=gps.alt_valid?parse_dec10(f[9]):0;if(q>0){gps.fix=1;gps.lat=nmea_coord_e5(f[2],0,f[3][0]);gps.lon=nmea_coord_e5(f[4],1,f[5][0]);}else gps.fix=0;}}
else if(starts(ln,"$GPGST,")||starts(ln,"$GNGST,")){n=split_csv(ln,f,20);if(n>7&&f[6][0]>='0'&&f[6][0]<='9'&&f[7][0]>='0'&&f[7][0]<='9'){int a=parse_dec10(f[6]),b=parse_dec10(f[7]);if(a>9999)a=9999;if(b>9999)b=9999;gps.gst_dm=(int)isqrt32((u32)(a*a+b*b));if(!gps.gst_dm)gps.gst_dm=1;gps_gst_ms=s_now_ms();}}
}
/* Estimated horizontal error in decimetres, or -1 when unknown. GST age is
 * measured on the same clock that stamped the sentence. */
static int gps_accuracy_dm(void){
 u32 now=s_now_ms();if(!gps.fix)return -1;
 if(gps.gst_dm>0&&now-gps_gst_ms<GPS_GST_FRESH_MS)return gps.gst_dm;
 if(gps.hdop10>0)return gps.hdop10*GPS_HDOP_UERE_DM/10;
 return -1;
}

#define GPS_RETRY_MS 250u
#define GPS_STREAM_IDLE_MS 5000u
#define GPS_STARTUP_HOLD_MS 30000u
#define GPS_STARTUP_REOPEN_MS 1000u
static char gpsbuf[1024],gpsline[256];
static unsigned gpsused;
static int gpsfd=-1;
static u32 gps_retry_ms,gps_open_ms,gps_stream_ms;
static int gps_retry_pending,gps_received;
static int gps_startup_active;
static u32 gps_startup_until;
static void gps_arm_startup_hold(u32 now){
 gps_startup_active=lastfix_valid?1:0;
 gps_startup_until=now+GPS_STARTUP_HOLD_MS;
}
static int gps_startup_held(u32 now){
 if(!gps_startup_active)return 0;
 if(!lastfix_valid||(s32)(now-gps_startup_until)>=0){
  gps_startup_active=0;
  return 0;
 }
 return !gps.fix;
}

static void gps_close_stream(void){
 if(gpsfd>=0)s_close(gpsfd);
 gpsfd=-1;
 gpsused=0;
 gps_retry_pending=0;
}

static void poll_gps(u32 now){
 if(gps_received&&now-gps_stream_ms>=GPS_STREAM_IDLE_MS){
  memzero(&gps,sizeof(gps));
  gps.hour=-1;
  gps_fix_ms=gps_gst_ms=0;
  gps_received=0;
 }
 if(gpsfd<0){
  if(gps_retry_pending&&now-gps_retry_ms<GPS_RETRY_MS)return;
  gps_retry_ms=now;
  gps_retry_pending=1;
  gpsfd=(int)s_open(GPS_PATH,O_RDONLY_|O_NONBLOCK_,0);
  if(gpsfd<0)return;
  gps_open_ms=now;
 }
 for(;;){
  long n=control_read(gpsfd,gpsbuf,sizeof(gpsbuf));
  if(n==-4)continue; /* EINTR */
  if(n<=0){
   u32 reopen_ms=(gps_startup_active&&(s32)(now-gps_startup_until)<0)?GPS_STARTUP_REOPEN_MS:GPS_STREAM_IDLE_MS;
   if(n==-11&&now-(gps_received?gps_stream_ms:gps_open_ms)<reopen_ms)return; /* EAGAIN */
   /* The stock receiver can replace the FIFO during startup or resume.
    * Reopen by name even if a writer still holds the old pipe open. */
   gps_close_stream();
   gps_retry_ms=now;
   gps_retry_pending=1;
   return;
  }
  gps_stream_ms=gps_open_ms=now;
  gps_received=1;
  for(long i=0;i<n;i++){
   char c=gpsbuf[i];
   if(c=='\n'||c=='\r'){
    if(gpsused){gpsline[gpsused]=0;parse_nmea(gpsline);gpsused=0;}
   }else if(gpsused+1<sizeof(gpsline))gpsline[gpsused++]=c;
   else gpsused=0;
  }
 }
}

/* One current transient per domain; repeated knob events replace the value
 * without replaying the entrance animation. Millisecond subtraction wraps. */
enum {HUD_NONE,HUD_SOURCE,HUD_VOLUME,HUD_JOURNEY,HUD_FAILURE,HUD_CALC,HUD_NOTICE,HUD_CONNECTION,HUD_BT_FEEDBACK,HUD_SYSTEM,HUD_TRACK,HUD_EXPLORE,HUD_TRAFFIC,HUD_SLOWDOWN,HUD_CONGESTION,HUD_CALL};
#ifdef HOST_TEST
static int hud_capture_clock;
static u32 hud_capture_ms;
static u32 hud_now_ms(void){return hud_capture_clock?hud_capture_ms:s_now_ms();}
#else
#define hud_now_ms s_now_ms
#endif
static int gps_display_fix(void){return gps.fix||gps_startup_held(hud_now_ms());}
enum {HUD_INFO,HUD_SUCCESS,HUD_WARNING,HUD_ERROR};
static int hud_bt_level;
struct HudPulse {u32 since,changed,until;int kind;};
static struct HudPulse hud_audio,hud_source,hud_navigation,hud_connection,hud_bt_feedback;
static char hud_connected_name[33],hud_bt_text[96];
static int hud_pulse_live(const struct HudPulse*p,u32 now){return p->kind&&(s32)(p->until-now)>0;}
static void hud_pulse_at(struct HudPulse*p,int kind,u32 now,u32 ms){
 if(!hud_pulse_live(p,now))p->since=now;
 p->kind=kind;p->changed=now;p->until=now+ms;
}
static void hud_pulse(struct HudPulse*p,int kind,u32 ms){hud_pulse_at(p,kind,hud_now_ms(),ms);}
static void hud_bt_notice(const char*message){
 hud_bt_level=streq(message,ui_tr("Disconnected"))||streq(message,ui_tr("Reconnecting"))?HUD_WARNING:
  streq(message,ui_tr("Device forgotten"))?HUD_SUCCESS:HUD_INFO;
 copystr(hud_bt_text,sizeof(hud_bt_text),message);
 hud_pulse(&hud_bt_feedback,HUD_BT_FEEDBACK,2500);
}

struct Car {char source[32],volume[16];int temp,tempok;};static struct Car car;
static int car_temp_valid(int c){return c>=-60&&c<=85;}
static struct {int focus,focus_valid,vehicle,vehicle_valid,vehicle_connected;} temperature;
static void temperature_select(void){
 car.tempok=temperature.focus_valid||(temperature.vehicle_connected&&temperature.vehicle_valid);
 if(temperature.focus_valid)car.temp=temperature.focus;
 else if(car.tempok)car.temp=temperature.vehicle;
 static int last_source=-1,last_value;
 if(!pref.debug){last_source=-1;return;}
 int source=temperature.focus_valid?1:car.tempok?2:0;
 if(source!=last_source||(source&&car.temp!=last_value)){
  char b[80];copystr(b,sizeof(b),source==1?"TEMPERATURE FOCUS":source==2?"TEMPERATURE VEHICLESTATUS":"TEMPERATURE UNAVAILABLE");
  if(source){appendstr(b,sizeof(b)," ");append_int(b,sizeof(b),car.temp);}debug_log(STATE_LOG,b);
  last_source=source;last_value=car.temp;
 }
}
static int reading_present(const char*s){
 if(!s)return 0;
 while(*s==' '||*s=='\t'||*s=='-'||*s=='\r'||*s=='\n')s++;
 return *s!=0;
}

/* Direct Focus audio-state consumer. This is the former clioaudio parsing logic
 * folded into the main runtime: no helper process, /tmp/cpaudio, or state.log
 * shutdown handshake. focusd writes the volatile /tmp/cfbus stream; ClioPlay
 * reconstructs source/station/frequency/volume itself and caches the final
 * display state directly to audlast.dat on orderly power-down. */
struct AudioFeed {char band[8],freq[16],station[24];};static struct AudioFeed af,audio_presented;
static int audio_source_live=0;
static int bt_source_selected(void);
static int dash_media_session,bt_link_stream;
static int audio_source_detected(void){return audio_source_live&&reading_present(af.band);}
static int audiofd=-1;static char audiobuf[4096],audioline[512];static unsigned audioused=0;
static char upc(char c){return(c>='a'&&c<='z')?(char)(c-32):c;}
static void copy_trim(char*out,unsigned cap,const u8*p,unsigned n){unsigned a=0,b=n,k=0;while(a<b&&(p[a]==' '||p[a]=='\t'||p[a]==0))a++;while(b>a&&(p[b-1]==' '||p[b-1]=='\t'||p[b-1]==0))b--;while(a<b&&k+1<cap){u8 c=p[a++];out[k++]=(c>=32&&c<127)?(char)c:' ';}out[k]=0;}
static int setstrx(char*dst,unsigned cap,const char*src,int upper){char t[40];unsigned i=0;while(src[i]&&i+1<cap&&i+1<sizeof(t)){t[i]=upper?upc(src[i]):src[i];i++;}t[i]=0;if(streq(dst,t))return 0;copystr(dst,cap,t);return 1;}
static int set_band(const char*b){
 if(!reading_present(b)){
  int was_bt=bt_source_selected();
  audio_source_live=0;
  af.band[0]=af.freq[0]=af.station[0]=car.source[0]=0;
  hud_audio.kind=HUD_NONE;
  /* Missing radio data selects BT status, without restarting live track notices. */
  if(!was_bt)hud_pulse(&hud_source,HUD_SOURCE,2300);
  return 0;
 }
 if(!streq(b,"CD"))dash_media_session=0;
 int changed=setstrx(af.band,sizeof(af.band),b,1);
 if(!audio_source_live||changed)hud_pulse(&hud_source,HUD_SOURCE,2300);
 audio_source_live=1;
 if(changed)af.freq[0]=af.station[0]=0;
 return changed;
}
static int parse_uint_tail(const char*s){int v=-1,cur=0,seen=0;unsigned i=0;while(s[i]){if(s[i]>='0'&&s[i]<='9'){cur=cur*10+(s[i]-'0');seen=1;}else if(seen){v=cur;cur=0;seen=0;}i++;}if(seen)v=cur;return v;}
static int looks_tuning_label(const char*s){return s[0]=='<'||s[0]=='>'||s[0]=='[';}
static void rebuild_source(void){
 if(!reading_present(af.band))return;
 int radio=streq(af.band,"FM")||streq(af.band,"MW")||streq(af.band,"LW");
 char out[32];copystr(out,sizeof(out),af.band);
 if(radio){
  const char*detail=reading_present(af.station)?af.station:af.freq;
  if(reading_present(detail)){appendstr(out,sizeof(out)," ");appendstr(out,sizeof(out),detail);}
 }
 int changed=setstrx(car.source,sizeof(car.source),out,0);
 int metadata=radio&&((reading_present(af.freq)&&!streq(af.freq,audio_presented.freq))||
                     (reading_present(af.station)&&!streq(af.station,audio_presented.station)));
 audio_presented=af;
 if((changed||metadata)&&audio_source_detected())hud_pulse(&hud_source,HUD_SOURCE,4200);
}
static void set_volume(int v){
 char out[16]="VOL ";
 if(v<0)v=0;if(v>99)v=99;
 append_int(out,sizeof(out),v);
 if(setstrx(car.volume,sizeof(car.volume),out,0)&&audio_source_detected())
  hud_pulse(&hud_audio,HUD_VOLUME,1800);
}
static int valid_saved_char(u8 c){return c==0||(c>=32&&c<127);}
static void infer_band_from_source(void){if(starts(car.source,"FM"))setstrx(af.band,sizeof(af.band),"FM",1);else if(starts(car.source,"MW"))setstrx(af.band,sizeof(af.band),"MW",1);else if(starts(car.source,"LW"))setstrx(af.band,sizeof(af.band),"LW",1);else if(starts(car.source,"CD"))setstrx(af.band,sizeof(af.band),"CD",1);else if(starts(car.source,"AUX"))setstrx(af.band,sizeof(af.band),"AUX",1);}
static int load_last_audio(void){u8 rec[48];unsigned i;long fd=s_open(LAST_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,rec,sizeof(rec));s_close((int)fd);if(n!=(long)sizeof(rec))return 0;for(i=0;i<sizeof(rec);i++)if(!valid_saved_char(rec[i]))return 0;for(i=0;i<31&&rec[i];i++)car.source[i]=(char)rec[i];car.source[i]=0;for(i=0;i<15&&rec[32+i];i++)car.volume[i]=(char)rec[32+i];car.volume[i]=0;if(!car.source[0]&&!car.volume[0])return 0;infer_band_from_source();return 1;}
static int save_last_audio(void){u8 rec[48];unsigned i;memzero(rec,sizeof(rec));for(i=0;i<31&&car.source[i];i++)rec[i]=(u8)car.source[i];for(i=0;i<15&&car.volume[i];i++)rec[32+i]=(u8)car.volume[i];if(!car.source[0]&&!car.volume[0])return 0;long fd=s_open(LAST_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd<0)return-1;long n=s_write((int)fd,rec,sizeof(rec));s_close((int)fd);return n==(long)sizeof(rec)?1:-1;}
static int hexv(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return-1;}
static unsigned decode_rx(const char*line,u8*out,unsigned cap){unsigned i=0,n=0;while(line[i]&&line[i]!=':')i++;if(line[i]!=':')return 0;i++;while(line[i]){while(line[i]==' '||line[i]=='\t')i++;int a=hexv(line[i]),b=hexv(line[i+1]);if(a<0||b<0)break;if(n<cap)out[n++]=(u8)((a<<4)|b);else break;i+=2;}return n;}
static int process_audio_source(const char*t){
 if(!t[0])return 0;
 if(!reading_present(t)||streq(t,"UNKNOWN")||streq(t,"unknown"))return set_band("");
 if(starts(t,"AUDIO VOLUME")||starts(t,"NAV VOLUME")){
  int v=parse_uint_tail(t);if(v>=0)set_volume(v);
  return 0;
 }
 if(streq(t,"FM")||streq(t,"FM RADIO")||streq(t,"RADIO FM"))return set_band("FM");
 if(streq(t,"MW")||streq(t,"MW RADIO")||streq(t,"RADIO MW"))return set_band("MW");
 if(streq(t,"LW")||streq(t,"LW RADIO")||streq(t,"RADIO LW"))return set_band("LW");
 if(streq(t,"MONO CD")||streq(t,"<NO CD>")||streq(t,"CD"))return set_band("CD");
 if(streq(t,"AUX")||streq(t,"AUXILIARY"))return set_band("AUX");
 return 0;
}
static void process_property(unsigned id,const u8*p,unsigned n,int*srcchg){
 char t[40];copy_trim(t,sizeof(t),p,n);
 if(id==100||id==40||id==60){*srcchg|=process_audio_source(t);return;}
 if(!reading_present(t))return;
 if(id==65)*srcchg|=setstrx(af.freq,sizeof(af.freq),t,0);
 if(id==66){
  if(looks_tuning_label(t)){if(af.station[0]){af.station[0]=0;*srcchg=1;}return;}
  *srcchg|=setstrx(af.station,8,t,1);
 }
}
static void process_rx_line(const char*line){u8 b[192];unsigned n=decode_rx(line,b,sizeof(b));if(n<5)return;unsigned i=0;int changed=0;while(i+5<=n){if((b[i]&0x7f)==13&&i+5<=n){unsigned len=b[i+4];if(i+5+len<=n){if(b[i+3]==1)process_property(b[i+2],b+i+5,len,&changed);i+=5+len;continue;}}i++;}if(changed)rebuild_source();}
static const char* after_text(const char*line){const char*k="text=\"";unsigned i=0,j;while(line[i]){j=0;while(k[j]&&line[i+j]==k[j])j++;if(!k[j])return line+i+j;i++;}return 0;}
static void process_decoded_line(const char*line){
 if(!(starts(line,"SOURCE_STATUS")||starts(line,"SOURCE_TEXT")||starts(line,"SOURCE_MODE")))return;
 const char*s=after_text(line);if(!s)return;
 unsigned n=0;while(n<39&&s[n]&&s[n]!='"')n++;
 char text[40];copy_trim(text,sizeof(text),(const u8*)s,n);
 if(process_audio_source(text))rebuild_source();
}
static void process_audio_line(char*line){if(pref.debug)log_append(FOCUS_LOG,line);if(line[0]=='R'&&line[1]=='X'&&line[2]=='#')process_rx_line(line);else process_decoded_line(line);}
static void poll_audio(void){if(audiofd<0){audiofd=(int)s_open(FOCUS_BUS,O_RDONLY_|O_NONBLOCK_,0);if(audiofd<0)return;}for(;;){long n=s_read(audiofd,audiobuf,sizeof(audiobuf));if(n<=0){if(n<0){s_close(audiofd);audiofd=-1;audioused=0;}break;}for(long i=0;i<n;i++){char c=audiobuf[i];if(c=='\r'||c=='\n'){if(audioused){audioline[audioused]=0;process_audio_line(audioline);audioused=0;}}else if(audioused+1<sizeof(audioline))audioline[audioused++]=c;else audioused=0;}}}
static int focus_temperature(const char*b,int*out){
 while(*b&&!starts(b,"temp=")){while(*b&&*b!='\n')b++;if(*b)b++;}
 if(!*b)return 0;b+=5;while(*b==' '||*b=='\t')b++;
 int sign=*b=='-'?-1:1;if(*b=='-'||*b=='+')b++;
 if(*b<'0'||*b>'9')return 0;
 int value=0;do{value=value*10+(*b++-'0');if(value>85)return 0;}while(*b>='0'&&*b<='9');
 while(*b==' '||*b=='\t')b++;
 if(*b&&*b!='\r'&&*b!='\n')return 0;value*=sign;
 if(!car_temp_valid(value))return 0;*out=value;return 1;
}
static void car_read_temperature(const char*b){
 temperature.focus_valid=focus_temperature(b,&temperature.focus);temperature_select();
}
static void poll_car(void){
 char b[256];long fd=s_open(CAR_PATH,O_RDONLY_,0);
 if(fd<0){temperature.focus_valid=0;temperature_select();return;}
 long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);
 if(n<=0){temperature.focus_valid=0;temperature_select();return;}
 b[n]=0;car_read_temperature(b);
}

/* Bluetooth media UI/daemon boundary.
 *
 * The Renault head unit remains in its stable no-disc CD source internally,
 * but CLIOPLAY treats that source as BLUETOOTH everywhere. AUX stays wired AUX.
 * With no valid radio feed, Bluetooth is available independently of radio
 * source/volume telemetry. Audio ownership is
 * deliberately outside clio040: the clioa2dp daemon owns AVDTP/SBC, AVRCP and
 * /dev/barc-snd.  This process only publishes whether the Bluetooth source is
 * selected, consumes daemon state/metadata, and emits small idempotent commands.
 *
 * IPC is volatile (/tmp) and therefore cannot corrupt persistent settings:
 *   /tmp/clbt      : "1" for CD/BT or no readable radio source; else "0"
 *   /tmp/clbtstat  : one-line daemon status (BT CONNECTED/STREAMING/...)
 *   /tmp/clbtmeta  : KEY=VALUE lines (DEVICE/TITLE/ARTIST/ALBUM/...)
 *   /tmp/clbtcmd   : monotonically sequenced "<n> <COMMAND>" command record
 */
enum {SCR_MAP=0,SCR_MENU=1,SCR_SHEET=2,SCR_BT=3,SCR_SET=4,SCR_KEY=5,SCR_COORDINATES=6};static int screen=SCR_MAP;
enum {MENU_BODY_Y=42};
struct BtUi {
  char status[28],device[33],device_addr[18],title[193],artist[161],album[161];
  int paired,connected,playing,pos,dur;
};
struct BtDeviceUi {char addr[18],name[33];int connected;};
struct BtNameCache {char addr[18],name[33];};
#define BT_UI_MAX_DEVICES 10
static struct BtUi btui;
static struct BtDeviceUi btdev[BT_UI_MAX_DEVICES];
static struct BtNameCache btname_cache[BT_UI_MAX_DEVICES];
static int nbtdev=0,nbtname_cache=0;
static int bt_active_written=-1;
static u32 bt_cmd_seq=1;
static char bt_forget_addr[18];
static u32 bt_forget_at;
/* Physical transport is independent of the dashboard presentation and
 * steps aside during menus, Hub/Explore, modals, QR sync or non-BT audio
 * sources and resumes automatically on the live driving map. */
enum {BT_TRANSPORT_PREVIOUS=1,BT_TRANSPORT_PLAY_PAUSE,BT_TRANSPORT_NEXT};
enum {BT_PRESS_MS=420,BT_PLAYBACK_REPLY_MS=1500,BT_TRACK_MS=4000,BT_ACTION_MS=2000};
static struct HudPulse bt_transport_press;
static int bt_playback_request=-1;
static u32 bt_playback_requested_at;

static int dash_idle_preview(void);
static int bt_source_selected(void){
 return hw_bluetooth_enabled&&(!audio_source_detected()||streq(af.band,"CD"));
}
static int bt_controls_available(void){return hw_bluetooth_enabled&&btui.connected&&bt_source_selected();}
static int bt_write_small(const char*path,const char*s){
 long fd=s_open(path,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);
 if(fd<0)return 0;
 unsigned length=slen(s);
 long written=s_write((int)fd,s,length);
 s_close((int)fd);
 return written==(long)length;
}
static void bt_source_service(void){
 int on=bt_source_selected();if(on==bt_active_written)return;
 if(!bt_write_small(BT_ACTIVE_PATH,on?"1\n":"0\n"))return;
 bt_active_written=on;
 if(on&&!audio_source_detected()&&!hud_pulse_live(&hud_source,hud_now_ms()))
  hud_pulse(&hud_source,HUD_SOURCE,2300);
 if(pref.debug)debug_log(STATE_LOG,!on?"BT SOURCE INACTIVE":audio_source_detected()?"BT SOURCE ACTIVE (CD)":"BT SOURCE ACTIVE (DEFAULT)");
}
static int bt_command(const char*cmd){
 char record[48]="";
 append_int(record,sizeof(record),(int)bt_cmd_seq++);
 appendstr(record,sizeof(record)," ");
 appendstr(record,sizeof(record),cmd);
 appendstr(record,sizeof(record),"\n");
 int written=bt_write_small(BT_CMD_PATH,record);
 if(pref.debug){
  char line[64]="BT CMD ";
  appendstr(line,sizeof(line),cmd);debug_log(STATE_LOG,line);
 }
 return written;
}
static int bt_transport_playing(u32 now){
 if(btui.connected&&bt_playback_request>=0&&now-bt_playback_requested_at<BT_PLAYBACK_REPLY_MS)
  return bt_playback_request;
 return btui.playing;
}
static struct HudPulse dash_transport;
static int dash_expanded;
static void bt_transport_command(int button){
 u32 now=hud_now_ms();
 hud_pulse_at(&bt_transport_press,button,now,BT_PRESS_MS);
 if(button==BT_TRANSPORT_PLAY_PAUSE){
  int play=!bt_transport_playing(now);
  if(bt_command(play?"PLAY":"PAUSE")&&btui.connected){
   bt_playback_request=play;
   bt_playback_requested_at=now;
  }else return;
 }else if(!bt_command(button==BT_TRANSPORT_PREVIOUS?"PREV":"NEXT"))return;
 if(dash_expanded||pref.dash_media_status)hud_pulse_at(&dash_transport,button,now,BT_ACTION_MS);

}
static void bt_command_arg(const char*cmd,const char*arg){char b[80];b[0]=0;append_int(b,sizeof(b),(int)bt_cmd_seq++);appendstr(b,sizeof(b)," ");appendstr(b,sizeof(b),cmd);if(arg&&arg[0]){appendstr(b,sizeof(b)," ");appendstr(b,sizeof(b),arg);}appendstr(b,sizeof(b),"\n");bt_write_small(BT_CMD_PATH,b);if(pref.debug){char l[96];l[0]=0;appendstr(l,sizeof(l),"BT CMD ");appendstr(l,sizeof(l),cmd);if(arg&&arg[0]){appendstr(l,sizeof(l)," ");appendstr(l,sizeof(l),arg);}debug_log(STATE_LOG,l);}}
static void bt_copy_value(char*d,unsigned cap,const char*s){char b[1024];unsigned i=0;while(s[i]&&s[i]!='\r'&&s[i]!='\n'&&i+1<sizeof(b)){b[i]=s[i];i++;}b[i]=0;copystr(d,cap,b);}
static int bt_name_unknown(const char*s){return !reading_present(s)||streq(s,"UNKNOWN DEVICE")||streq(s,"PHONE");}
static int bt_name_cache_idx(const char*addr){for(int i=0;i<nbtname_cache;i++)if(streq(btname_cache[i].addr,addr))return i;return-1;}
static const char* bt_name_cache_get(const char*addr){int i=bt_name_cache_idx(addr);return i>=0?btname_cache[i].name:0;}
static void bt_name_cache_remember(const char*addr,const char*name){if(!addr||!addr[0]||bt_name_unknown(name))return;int i=bt_name_cache_idx(addr);if(i<0){if(nbtname_cache>=BT_UI_MAX_DEVICES)return;i=nbtname_cache++;copystr(btname_cache[i].addr,sizeof(btname_cache[i].addr),addr);}copystr(btname_cache[i].name,sizeof(btname_cache[i].name),name);}
static void bt_name_cache_load(void){char b[768];long fd=s_open(BT_NAMES_PATH,O_RDONLY_,0);if(fd<0)return;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return;b[n]=0;char*ln=b;for(long i=0;i<=n;i++){if(b[i]=='\r'||b[i]=='\n'||b[i]==0){char save=b[i];b[i]=0;char*p=ln;while(*p&&*p!='|')p++;if(*p=='|'&&p-ln==17){*p=0;bt_name_cache_remember(ln,p+1);}if(!save)break;ln=b+i+1;}}}
/* AVRCP unknown values and malformed metadata must not masquerade as 0 s. */
static int bt_media_seconds(const char*s){
 if(!s||!*s)return-1;
 u32 value=0;
 for(;*s;s++){
  if(*s<'0'||*s>'9')return-1;
  unsigned digit=(unsigned)(*s-'0');if(value>(4294967u-digit)/10u)return-1;
  value=value*10u+digit;
 }
 return (int)value;
}
static void bt_parse_meta_line(char*ln){
  if(starts(ln,"DEVICE_ADDR=")){bt_copy_value(btui.device_addr,sizeof(btui.device_addr),ln+12);return;}
  if(starts(ln,"DEVICE=")){bt_copy_value(btui.device,sizeof(btui.device),ln+7);return;}
  if(starts(ln,"LINK=")){bt_link_stream=ln[5]=='1';return;}
  if(starts(ln,"TITLE=")){bt_copy_value(btui.title,sizeof(btui.title),ln+6);return;}
  if(starts(ln,"ARTIST=")){bt_copy_value(btui.artist,sizeof(btui.artist),ln+7);return;}
  if(starts(ln,"ALBUM=")){bt_copy_value(btui.album,sizeof(btui.album),ln+6);return;}
  if(starts(ln,"PAIRED=")){btui.paired=atoi0(ln+7)?1:0;return;}
  if(starts(ln,"CONNECTED=")){btui.connected=atoi0(ln+10)?1:0;return;}
  if(starts(ln,"PLAYING=")){btui.playing=atoi0(ln+8)?1:0;return;}
  if(starts(ln,"POS=")){btui.pos=bt_media_seconds(ln+4);return;}
  if(starts(ln,"DUR=")){btui.dur=bt_media_seconds(ln+4);if(btui.dur<0)btui.dur=0;return;}
}
static int bt_meta_matches(const char*addr){
 return btui.connected&&addr&&addr[0]&&streq(addr,btui.device_addr)&&!bt_name_unknown(btui.device);
}
static int bt_device_address(char*a){
 if(slen(a)!=17)return 0;
 for(int i=0;i<17;i++){
  if(i%3==2){if(a[i]!=':')return 0;}
  else{a[i]=upc(a[i]);if(!((a[i]>='0'&&a[i]<='9')||(a[i]>='A'&&a[i]<='F')))return 0;}
 }return 1;
}
static int bt_poll_devices(void){
 char b[1280];long fd=s_open(BT_DEVLIST_PATH,O_RDONLY_,0);if(fd<0)return 0;
 long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);
 if(n<=0||b[n-1]!='\n')return 0;b[n]=0;
 struct BtDeviceUi next[BT_UI_MAX_DEVICES];int count=0,expected=-1,connected=0;char*line=b;
 for(long i=0;i<n;i++)if(b[i]=='\n'){
  b[i]=0;if(i>0&&b[i-1]=='\r')b[i-1]=0;
  if(expected<0){
   if(!starts(line,"COUNT=")||!line[6])return 0;expected=0;
   for(char*p=line+6;*p;p++){if(*p<'0'||*p>'9')return 0;expected=expected*10+*p-'0';if(expected>BT_UI_MAX_DEVICES)return 0;}
  }else{
   if(!starts(line,"DEV=")||count>=expected)return 0;
   char*a=line+4,*state=a;while(*state&&*state!='|')state++;if(!*state)return 0;*state++=0;
   char*name=state;while(*name&&*name!='|')name++;if(!*name)return 0;*name++=0;
   if(!bt_device_address(a)||!(streq(state,"0")||streq(state,"1")))return 0;
   for(int j=0;j<count;j++)if(streq(next[j].addr,a))return 0;
   struct BtDeviceUi*row=&next[count++];copystr(row->addr,sizeof(row->addr),a);row->connected=streq(state,"1");
   if(row->connected&&++connected>1)return 0;copystr(row->name,sizeof(row->name),name);
  }
  line=b+i+1;
 }
 if(expected!=count)return 0;
 /* A name can only be cached against the address in its own DEV record. */
 for(int i=0;i<count;i++){
  struct BtDeviceUi*row=&next[i];
  if(bt_name_unknown(row->name)){const char*cached=bt_name_cache_get(row->addr);copystr(row->name,sizeof(row->name),cached?cached:"UNKNOWN DEVICE");}
  else bt_name_cache_remember(row->addr,row->name);
  if(!btui.connected)row->connected=0;
 }
 for(int i=0;i<count;i++)btdev[i]=next[i];nbtdev=count;return 1;
}
static int bt_connected_idx(void){for(int i=0;i<nbtdev;i++)if(btdev[i].connected)return i;return-1;}
static char bt_hud_peer[18];
static u32 bt_hud_link_at;
static int bt_hud_link,bt_hud_reported;
static void bt_hud_status(const char*before,u32 now,int devices_complete){
 int idx=bt_connected_idx();
 const char*peer=idx>=0?btdev[idx].addr:"";
 if(btui.connected){
  if(!bt_hud_link||(peer[0]&&bt_hud_peer[0]&&!streq(peer,bt_hud_peer))){
   bt_hud_link_at=now;bt_hud_reported=0;hud_connection.kind=HUD_NONE;
  }
  bt_hud_link=1;
  if(peer[0])copystr(bt_hud_peer,sizeof(bt_hud_peer),peer);
  const char*name=idx>=0?(!bt_name_unknown(btdev[idx].name)?btdev[idx].name:bt_meta_matches(btdev[idx].addr)?btui.device:""):btui.device;
  if(!bt_name_unknown(name)){
   if(bt_hud_reported<2){
    copystr(hud_connected_name,sizeof(hud_connected_name),name);
    hud_pulse_at(&hud_connection,HUD_CONNECTION,now,3200);bt_hud_reported=2;
   }
  }else if(!bt_hud_reported&&now-bt_hud_link_at>=1000u){
   hud_connected_name[0]=0;
   hud_pulse_at(&hud_connection,HUD_CONNECTION,now,3200);bt_hud_reported=1;
  }
 }else{
  if(bt_hud_link){hud_connection.kind=HUD_NONE;hud_bt_notice(ui_tr("Disconnected"));}
  bt_hud_link=0;bt_hud_peer[0]=0;
 }
 if(bt_forget_addr[0]){
  if(now-bt_forget_at>=5000u)bt_forget_addr[0]=0;
  else if(devices_complete&&streq(btui.status,"BT DEVICE FORGOTTEN")){
   int i=0;while(i<nbtdev&&!streq(btdev[i].addr,bt_forget_addr))i++;
   if(i==nbtdev){bt_forget_addr[0]=0;hud_bt_notice(ui_tr("Device forgotten"));}
  }
 }
 if(!streq(before,btui.status)){
  if((starts(before,"BT PAIRING")&&streq(hud_bt_text,ui_tr("Pairing phone")))||
     (streq(before,"BT RECONNECTING")&&streq(hud_bt_text,ui_tr("Reconnecting"))))hud_bt_feedback.kind=HUD_NONE;
  if(starts(btui.status,"BT PAIRING"))hud_bt_notice(ui_tr("Pairing phone"));
  else if(streq(btui.status,"BT RECONNECTING"))hud_bt_notice(ui_tr("Reconnecting"));
 }
}
static void bt_forget_device(const char*addr){
 copystr(bt_forget_addr,sizeof(bt_forget_addr),addr);bt_forget_at=hud_now_ms();
 bt_command_arg("UNPAIR",addr);
}
static void bt_poll_status(void){
  char before[sizeof(btui.status)];copystr(before,sizeof(before),btui.status);
  int was_playing=btui.playing,was_connected=btui.connected;
  char old_title[sizeof(btui.title)],old_artist[sizeof(btui.artist)],old_album[sizeof(btui.album)];
  copystr(old_title,sizeof(old_title),btui.title);copystr(old_artist,sizeof(old_artist),btui.artist);copystr(old_album,sizeof(old_album),btui.album);
  char b[1024];long fd=s_open(BT_STATUS_PATH,O_RDONLY_,0);
  if(fd>=0){
   long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);
   if(n<=0)return;
   b[n]=0;bt_copy_value(btui.status,sizeof(btui.status),b);
  }else copystr(btui.status,sizeof(btui.status),"BT DAEMON OFFLINE");
  if(fd<0||!reading_present(btui.status)||streq(btui.status,"BT DISCONNECTED")){
   btui.connected=0;btui.playing=0;bt_playback_request=-1;
   btui.device_addr[0]=btui.device[0]=btui.title[0]=btui.artist[0]=btui.album[0]=0;btui.pos=btui.dur=0;
   for(int i=0;i<nbtdev;i++)btdev[i].connected=0;
   bt_hud_link=0;bt_hud_peer[0]=0;hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
   if(fd>=0&&was_connected&&streq(btui.status,"BT DISCONNECTED"))hud_bt_notice(ui_tr("Disconnected"));
   return;
  }
  if(starts(btui.status,"BT STREAMING")){btui.connected=1;btui.paired=1;btui.playing=1;}
  else if(starts(btui.status,"BT CONNECTED")||starts(btui.status,"BT OPEN")||starts(btui.status,"BT BUFFERING")||starts(btui.status,"BT PAUSED")){btui.connected=1;btui.paired=1;if(starts(btui.status,"BT PAUSED"))btui.playing=0;}
  else{btui.connected=0;btui.playing=0;btui.title[0]=0;btui.artist[0]=0;btui.album[0]=0;btui.pos=btui.dur=0;}
  fd=s_open(BT_META_PATH,O_RDONLY_,0);
  if(fd>=0){
   long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);
   if(n>0){
    b[n]=0;btui.device_addr[0]=0;char*line=b;
    for(long i=0;i<=n;i++)if(b[i]=='\r'||b[i]=='\n'||b[i]==0){
     char end=b[i];b[i]=0;
     if(line[0])bt_parse_meta_line(line);
     if(!end)break;
     line=b+i+1;
    }
   }
  }
  int devices_complete=bt_poll_devices();
  if(!btui.connected)btui.device_addr[0]=btui.device[0]=0;
  u32 now=hud_now_ms();
  /* Hold the requested icon through stale reports, then trust the phone again. */
  int acknowledged=btui.playing!=was_playing&&btui.playing==bt_playback_request&&
    now-bt_playback_requested_at<BT_PLAYBACK_REPLY_MS;
  if(!btui.connected||now-bt_playback_requested_at>=BT_PLAYBACK_REPLY_MS||acknowledged)bt_playback_request=-1;
  bt_hud_status(before,now,devices_complete);
  if(bt_link_stream){
   dash_transport.kind=0;
   if(hud_source.kind==HUD_TRACK)hud_source.kind=HUD_NONE;
   return;
  }
  /* A delayed acknowledgement must not restart the button's two seconds
   * or resurrect a paused notice over a new track. */
  if((dash_expanded||pref.dash_media_status||dash_idle_preview())&&bt_controls_available()&&btui.playing!=was_playing&&
     streq(old_title,btui.title)&&!acknowledged)
   hud_pulse_at(&dash_transport,BT_TRANSPORT_PLAY_PAUSE,now,BT_ACTION_MS);
  /* Track identity is independent of connection and playback position. Never
   * announce blank placeholders or a phone playing while another source is on. */
  if(btui.connected&&bt_source_selected()&&reading_present(btui.title)&&
     (!streq(old_title,btui.title)||
      (reading_present(btui.artist)&&!streq(old_artist,btui.artist))||
      (reading_present(btui.album)&&!streq(old_album,btui.album))))
   hud_pulse_at(&hud_source,HUD_TRACK,now,BT_TRACK_MS);
}

/* CPM5 global map header, index and tile-local road metadata. */
struct CpmHeader {char magic[4];u16 ver;u8 minlvl,maxlvl;u32 flags,count,index_off,data_off; s32 minlat,minlon,maxlat,maxlon;};
struct CpmIndex {u8 lvl,flags;u16 reserved;s32 tx,ty;u32 off,len;u16 features,pad;};
static struct CpmHeader mh;static int mapfd=-1,mapok=0,mapfmt=0,map_atlas_region=-1;
#define TILE_CACHE 96
#define TILE_MAX 32768
struct Tile {int valid;u8 lvl,page;s32 tx,ty;u32 len,age;u8 data[TILE_MAX];};
static struct Tile tc[TILE_CACHE];static u32 agec=1;
static u16 rd16(const u8*p){return(u16)(p[0]|((u16)p[1]<<8));}
static u32 rd32u(const u8*p){return(u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static void atlas_map_cache_clear(void);
#include "atlas_catalog.h"
static int load_map_for_region(int region){
 mapok=mapfmt=0;
 map_atlas_region=-1;
 if(mapfd>=0){s_close(mapfd);mapfd=-1;}
 if(load_atlas()&&region>=0)atlas_set_paths(region);
 mapfd=(int)s_open(atlas_ready?atlas_map_path:MAP_PATH,O_RDONLY_,0);
 if(mapfd<0)return 0;
 if(s_read(mapfd,&mh,sizeof(mh))!=(long)sizeof(mh)||
    mh.magic[0]!='C'||mh.magic[1]!='P'||mh.magic[2]!='M'||mh.magic[3]!='5'||
    mh.ver!=5||mh.minlvl>mh.maxlvl||mh.maxlvl>6){
  s_close(mapfd);mapfd=-1;return 0;
 }
 mapok=1;mapfmt=5;
 if(atlas_ready&&mh.minlvl==0&&mh.maxlvl==6)map_atlas_region=atlas_route_region;
 return 1;
}
static int load_map(void){return load_map_for_region(-1);}
static int keycmp(u8 l,s32 x,s32 y,const struct CpmIndex*e){if(l<e->lvl)return-1;if(l>e->lvl)return 1;if(x<e->tx)return-1;if(x>e->tx)return 1;if(y<e->ty)return-1;if(y>e->ty)return 1;return 0;}
static int find_index(u8 l,s32 x,s32 y,u8 page,struct CpmIndex*out){u32 lo=0,hi=mh.count;u32 size=24;while(lo<hi){u32 mid=lo+(hi-lo)/2;u8 b[24];s_lseek(mapfd,(long)(mh.index_off+mid*size),SEEK_SET_);if(s_read(mapfd,b,size)!=(long)size)return 0;struct CpmIndex e;e.lvl=b[0];e.flags=b[1];e.tx=(s32)rd32u(b+4);e.ty=(s32)rd32u(b+8);unsigned k=12;e.off=rd32u(b+k);e.len=rd32u(b+k+4);e.features=rd16(b+k+8);e.pad=rd16(b+k+10);int c=keycmp(l,x,y,&e);if(!c)c=page<e.flags?-1:(page>e.flags?1:0);if(c==0){*out=e;return 1;}if(c<0)hi=mid;else lo=mid+1;}return 0;}
static struct Tile* get_tile_page_raw(u8 l,s32 x,s32 y,u8 page){int i,best=0;u32 ba=0xffffffff;for(i=0;i<TILE_CACHE;i++){if(tc[i].valid&&tc[i].lvl==l&&tc[i].page==page&&tc[i].tx==x&&tc[i].ty==y){tc[i].age=agec++;return tc[i].valid==2?0:&tc[i];}if(!tc[i].valid){best=i;ba=0;break;}if(tc[i].age<ba){ba=tc[i].age;best=i;}}struct CpmIndex e;if(!find_index(l,x,y,page,&e)){tc[best].valid=2;tc[best].lvl=l;tc[best].page=page;tc[best].tx=x;tc[best].ty=y;tc[best].len=0;tc[best].age=agec++;return 0;}if(e.len>TILE_MAX)return 0;s_lseek(mapfd,(long)(mh.data_off+e.off),SEEK_SET_);if(s_read(mapfd,tc[best].data,e.len)!=(long)e.len)return 0;tc[best].valid=1;tc[best].lvl=l;tc[best].page=page;tc[best].tx=x;tc[best].ty=y;tc[best].len=e.len;tc[best].age=agec++;return &tc[best];}
static int atlas_map_fd[4]={-1,-1,-1,-1},atlas_map_id[4]={-1,-1,-1,-1};static struct CpmHeader atlas_map_header[4];static u32 atlas_map_slot=0;
static void atlas_map_close_slot(int slot){
 if(atlas_map_fd[slot]>=0)s_close(atlas_map_fd[slot]);
 atlas_map_fd[slot]=-1;
 atlas_map_id[slot]=-1;
}
static void atlas_map_cache_clear(void){
 for(int i=0;i<4;i++)atlas_map_close_slot(i);
 atlas_map_slot=0;
 for(int i=0;i<TILE_CACHE;i++)tc[i].valid=0;
 agec=1;
}
static struct Tile* get_tile_page(u8 l,s32 x,s32 y,u8 page){
 if(!atlas_ready)return get_tile_page_raw(l,x,y,page);
 for(int i=0;i<TILE_CACHE;i++){
  if(tc[i].valid&&tc[i].lvl==l&&tc[i].page==page&&tc[i].tx==x&&tc[i].ty==y){
   tc[i].age=agec++;
   return tc[i].valid==2?0:&tc[i];
  }
 }
 int source=l>=8&&l<=11?l-8:l;
 if(source>6)return 0;
 int span=16384>>source;
 int owner=atlas_owner(y*span+span/2,x*span+span/2);
 if(owner<0)return 0;
 /* Routing can switch packs after startup. Reuse this descriptor only for
  * the region whose map header was actually opened. */
 if(mapfd>=0&&owner==map_atlas_region)return get_tile_page_raw(l,x,y,page);
 int slot=-1;
 for(int i=0;i<4;i++)if(atlas_map_id[i]==owner){slot=i;break;}
 if(slot<0){
  slot=(int)(atlas_map_slot++&3u);
  atlas_map_close_slot(slot);
  char path[160];
  atlas_path(path,sizeof(path),(u32)owner,"map.cpm");
  int fd=(int)s_open(path,O_RDONLY_,0);
  if(fd<0)return 0;
  struct CpmHeader h;
  if(s_read(fd,&h,sizeof(h))!=(long)sizeof(h)||h.magic[0]!='C'||h.magic[1]!='P'||h.magic[2]!='M'||h.magic[3]!='5'||
     h.ver!=5||h.minlvl!=0||h.maxlvl!=6){
   s_close(fd);
   return 0;
  }
  atlas_map_fd[slot]=fd;
  atlas_map_header[slot]=h;
  atlas_map_id[slot]=owner;
 }
 int savefd=mapfd;struct CpmHeader save=mh;mapfd=atlas_map_fd[slot];mh=atlas_map_header[slot];struct Tile*t=get_tile_page_raw(l,x,y,page);mapfd=savefd;mh=save;return t;
}
static struct Tile* get_tile(u8 l,s32 x,s32 y){return get_tile_page(l,x,y,0);}
static int span_for_level(int z){if(z>=8&&z<=11)z-=8;static const int sp[7]={16384,8192,4096,2048,1024,512,256};if(z<0)z=0;if(z>6)z=6;return sp[z];}
static int clamp_map_zoom(int z){int lo=mapok?(int)mh.minlvl:0,hi=mapok?(int)mh.maxlvl:6;if(lo<0)lo=0;if(hi>6)hi=6;if(z<lo)z=lo;if(z>hi)z=hi;return z;}
static int max_view_zoom(void){int hi=mapok?(int)mh.maxlvl:6;return hi>=6?MAX_EXPLORE_ZOOM:hi;}
static int clamp_view_zoom(int z){int lo=mapok?(int)mh.minlvl:0,hi=max_view_zoom();if(lo<0)lo=0;if(z<lo)z=lo;if(z>hi)z=hi;return z;}
static int tile_div(int a,int z){int sh=14-z;if(a>=0)return a>>sh;return -(((-a)+(1<<sh)-1)>>sh);}
static int coslat_q15(s32 lat){static s32 previous;static int cached,valid;if(valid&&lat==previous)return cached;previous=lat;valid=1;int d=lat<0?-lat:lat;d/=100;if(d>=90000){cached=0;return 0;}static const u16 c[91]={32767,32762,32747,32722,32687,32642,32587,32523,32448,32364,32269,32165,32051,31927,31794,31650,31498,31335,31163,30982,30791,30591,30381,30162,29934,29697,29451,29196,28932,28659,28377,28087,27788,27481,27165,26841,26509,26169,25821,25465,25101,24730,24351,23964,23571,23170,22762,22347,21925,21497,21062,20621,20173,19720,19260,18794,18323,17846,17364,16876,16384,15886,15383,14876,14364,13848,13328,12803,12275,11743,11207,10668,10126,9580,9032,8481,7927,7371,6813,6252,5690,5126,4560,3993,3425,2856,2286,1715,1144,572,0};int i=d/1000,f=d%1000;cached=c[i]+((int)c[i+1]-c[i])*f/1000;return cached;}
static s32 lon_delta(s32 d){if(d>18000000)d-=36000000;if(d< -18000000)d+=36000000;return d;}
static s32 lon_scale(s32 d,int cq){return(s32)(((long long)lon_delta(d)*cq)>>15);}
static u32 square_distance(s32 x,s32 y){if(x>32767||x< -32767||y>32767||y< -32767)return 0xffffffffu;return(u32)(x*x+y*y);}

static const s16 SIN36[36]={0,5690,11207,16384,21063,25080,28378,30791,32270,32767,32270,30791,28378,25080,21063,16384,11207,5690,0,-5690,-11207,-16384,-21063,-25080,-28378,-30791,-32270,-32767,-32270,-30791,-28378,-25080,-21063,-16384,-11207,-5690};
static const s16 COS36[36]={32767,32270,30791,28378,25080,21063,16384,11207,5690,0,-5690,-11207,-16384,-21063,-25080,-28378,-30791,-32270,-32767,-32270,-30791,-28378,-25080,-21063,-16384,-11207,-5690,0,5690,11207,16384,21063,25080,28378,30791,32270};
static u32 udiv32(u32 n,u32 d){u32 q=0,r=0;if(!d)return 0;for(int i=31;i>=0;i--){r=(r<<1)|((n>>i)&1u);if(r>=d){r-=d;q|=(1u<<i);}}return q;}
static void trig_for_angle(int angle,int*ss,int*c){
 while(angle<0)angle+=360;angle%=360;
 int k=angle/10,f=angle%10,n=(k+1)%36;
 int sine=(SIN36[k]*(10-f)+SIN36[n]*f)/10;
 int cosine=(COS36[k]*(10-f)+COS36[n]*f)/10;
 int norm=(sine*sine+cosine*cosine)>>15,scale=(98304-norm)/2;
 sine=(sine*scale+16384)>>15;cosine=(cosine*scale+16384)>>15;
 if(sine>32767)sine=32767;if(cosine>32767)cosine=32767;
 if(sine< -32767)sine=-32767;if(cosine< -32767)cosine=-32767;
 *ss=sine;*c=cosine;
}
static s32 lon_delta4(s32 d){if(d>288000000)d-=576000000;if(d< -288000000)d+=576000000;return d;}
static s32 q4_to_unit_round(s32 v){return v>=0?(v+8)/16:(v-8)/16;}

/* Smooth locked-camera position in 1/16 world units (Q4) with bounded inter-fix
 * dead-reckoning for 1 Hz GPS and post-stop settling so close zooms (Z7-Z9)
 * neither lag far behind moving junctions nor freeze short when stopping. */
static s32 track_lat=0,track_lon=0;static int track_valid=0,track_course=-1;
static s32 track_lat4=0,track_lon4=0,track_sync_lat=0,track_sync_lon=0;
static int track_q4_valid=0,track_was_moving=0,track_settling=0;
static u32 track_stop_ms=0;
/* UI1: map/car orientation has its own latch. It updates only while the car is
 * moving fast enough for GPS course to be trustworthy, then remains frozen
 * through crawling/stationary periods. This avoids the old <2 mph snap to
 * north-up and is intentionally independent of whether a route is active. */
static int display_course=-1,display_course_valid=0;
static void seed_boot_map_view(void){track_q4_valid=0;track_was_moving=0;track_settling=0;if(lastfix_valid){track_lat=lastfix_lat;track_lon=lastfix_lon;track_course=lastfix_course;track_valid=1;display_course=lastfix_course;display_course_valid=1;return;}if(mapok){track_lat=mh.minlat+(mh.maxlat-mh.minlat)/2;track_lon=mh.minlon+(mh.maxlon-mh.minlon)/2;track_course=0;track_valid=1;}}
static int iabs32(s32 v){return v<0?-v:v;}
static void update_smooth_track(void){
 if(!gps.fix){track_was_moving=0;track_settling=0;return;}
 u32 now=hud_now_ms();
 int is_moving=gps.mph10>=5;
 if(is_moving){track_was_moving=1;track_stop_ms=now;}
 if(!track_valid||iabs32(gps.lat-track_lat)>5000||iabs32(lon_delta(gps.lon-track_lon))>5000){
  track_lat=gps.lat;track_lon=gps.lon;track_lat4=gps.lat*16;track_lon4=gps.lon*16;
  track_sync_lat=track_lat;track_sync_lon=track_lon;track_q4_valid=1;
  track_course=gps.course;track_valid=1;track_settling=0;return;
 }
 if(!track_q4_valid||track_lat!=track_sync_lat||track_lon!=track_sync_lon){
  track_lat4=track_lat*16;track_lon4=track_lon*16;
  track_sync_lat=track_lat;track_sync_lon=track_lon;track_q4_valid=1;
 }
 s32 lead_lat4=0,lead_lon4=0;
 if(gps_fix_ms&&gps.mph10>=25&&gps.course>=0&&gps.course<360&&(s32)(now-gps_fix_ms)>=0){
  u32 age=now-gps_fix_ms,lead_ms=0;
  if(age<=1200u){lead_ms=(age*3u)/4u+150u;if(lead_ms>850u)lead_ms=850u;}
  else if(age<2000u)lead_ms=(850u*(2000u-age))/800u;
  if(lead_ms&&track_course>=0){
   int turn=iabs32(gps.course-track_course);if(turn>180)turn=360-turn;
   if(turn>45)lead_ms=0;else if(turn>20)lead_ms>>=1;
  }
  if(lead_ms&&gps.mph10<60)lead_ms=(lead_ms*(u32)(gps.mph10-25))/35u;
  if(lead_ms){
   u32 spd=(u32)(gps.mph10>1500?1500:gps.mph10);
   u32 dist_q4=udiv32(spd*643u*lead_ms+500000u,1000000u);
   if(dist_q4>160u)dist_q4=160u;
   int ss,c;trig_for_angle(gps.course,&ss,&c);
   lead_lat4=(s32)(((long long)dist_q4*c)>>15);
   s32 deast4=(s32)(((long long)dist_q4*ss)>>15);
   int cq=coslat_q15(gps.lat);if(cq<1024)cq=1024;
   u32 ad=(u32)(deast4<0?-deast4:deast4);
   s32 dlon=(s32)udiv32((ad<<15)+(u32)(cq/2),(u32)cq);
   lead_lon4=deast4<0?-dlon:dlon;
  }
 }
 s32 tgt_lat4=gps.lat*16+lead_lat4,tgt_lon4=lon_delta4(gps.lon*16+lead_lon4);
 s32 dl4=tgt_lat4-track_lat4,do4=lon_delta4(tgt_lon4-track_lon4);
 int active=is_moving||track_was_moving;
 int div=active?2:4,stepped=0;
 if(dl4){s32 q=dl4/div;if(!q)q=dl4>0?1:-1;track_lat4+=q;stepped=1;}
 if(do4){s32 q=do4/div;if(!q)q=do4>0?1:-1;track_lon4=lon_delta4(track_lon4+q);stepped=1;}
 track_lat=q4_to_unit_round(track_lat4);track_lon=lon_delta(q4_to_unit_round(track_lon4));
 track_sync_lat=track_lat;track_sync_lon=track_lon;track_q4_valid=1;
 if(is_moving)track_settling=0;
 else if(track_was_moving){
  int remaining=track_lat4!=tgt_lat4||track_lon4!=tgt_lon4;
  track_settling=stepped||remaining;
  if(!track_settling&&now-track_stop_ms>=2500u)track_was_moving=0;
 }else track_settling=0;
 if(track_course<0)track_course=gps.course;
 else{
  int d=gps.course-track_course;if(d>180)d-=360;if(d<-180)d+=360;
  int q=d/3;if(!q&&d)q=d>0?1:-1;track_course+=q;
  if(track_course<0)track_course+=360;if(track_course>=360)track_course-=360;
 }
}
static int shown_course(void){return track_course>=0?track_course:gps.course;}
static void update_display_course(void){if(!gps.fix)return;int c=shown_course();if(c<0||c>=360)return;if(!display_course_valid){/* A persisted heading is preferred, but on a first-ever boot this gives us a usable orientation until movement confirms it. */display_course=c;display_course_valid=1;return;}/* track_course is already smoothed; while moving, mirror it exactly so UI1 adds no extra steering lag. Below the threshold, deliberately do nothing and freeze. */if(gps.mph10>=DISPLAY_COURSE_UPDATE_MPH10)display_course=c;}
static int map_course(void){if(display_course_valid)return display_course;return shown_course();}

#define FREECAM_ORIENT_ANIM_MS 500u
#define FC_ANIM_NONE 0
#define FC_ANIM_TO_NORTH 1
#define FC_ANIM_TO_CAR 2
#define FC_ANIM_FRAME_ROUTE 3
#define FC_ANIM_FRAME_CAR 4
static int freecam=0,freecam_zoom=5,auto_zoom_level=-1;static s32 cam_lat=0,cam_lon=0;
/* Camera interpolation has its own elapsed-time clock, independent of map
 * and HUD frame counts. MAP toggles are guarded; confirming a selected point
 * may reverse an unfinished entry from its current pose. */
static int freecam_course=0,freecam_course_valid=0,freecam_anim_mode=FC_ANIM_NONE,freecam_anim_from=0;
static u32 freecam_anim_at,freecam_anim_serial;
static int freecam_buffered;
static int freecam_anim_tilt_from=256;
static s32 freecam_frame_lat,freecam_frame_lon,freecam_frame_from_lat,freecam_frame_from_lon;
static int freecam_frame_zoom_q8,freecam_frame_from_zoom_q8,freecam_preview_framed;
static int freecam_framing(void){
 return freecam_anim_mode==FC_ANIM_FRAME_ROUTE||freecam_anim_mode==FC_ANIM_FRAME_CAR;
}
static int freecam_returning(void){
 return freecam_anim_mode==FC_ANIM_TO_CAR||freecam_anim_mode==FC_ANIM_FRAME_CAR;
}
/* Approximate 2^fraction in Q8. Adjacent tile levels now share the
 * same rate of change instead of doubling velocity on each boundary. */
static int freecam_level_scale(int zoom_q8){
 int f=zoom_q8&255;
 return 256+(f*(178+((f*(57+((21*f+128)>>8))+128)>>8))+128)/256;
}
static int freecam_frame_scale(void){
 return freecam_framing()?freecam_level_scale(freecam_frame_zoom_q8):256;
}
static int freecam_render_zoom(int z){
 return freecam_framing()?freecam_frame_zoom_q8>>8:z;
}
/* 256=driving perspective, 0=top-down Explore; rotation and tilt share time. */
static int map_tilt_q8=256;

/* Driving autozoom covers Z9-Z4 with proportional speed hysteresis so speed
 * fluctuations near a boundary do not keep changing zoom. Indexed by z-4. */
static int junction_zoom;
static int speed_auto_zoom(void){
 static const int out_mph10[5]={680,480,270,140,60}; /* Z5->4, Z6->5, Z7->6, Z8->7, Z9->8 */
 static const int in_mph10[5]={620,420,230,100,40};  /* Z4->5, Z5->6, Z6->7, Z7->8, Z8->9 */
 int s=gps.mph10;
 if(auto_zoom_level<4||auto_zoom_level>MAX_EXPLORE_ZOOM){
  if(s>=650)auto_zoom_level=4;
  else if(s>=450)auto_zoom_level=5;
  else if(s>=250)auto_zoom_level=6;
  else if(s>=120)auto_zoom_level=7;
  else if(s>=50)auto_zoom_level=8;
  else auto_zoom_level=9;
 }else{
  while(auto_zoom_level>4&&s>=out_mph10[auto_zoom_level-5])auto_zoom_level--;
  while(auto_zoom_level<MAX_EXPLORE_ZOOM&&s<=in_mph10[auto_zoom_level-4])auto_zoom_level++;
 }
 return auto_zoom_level;
}
enum { MIN_PREVIEW_ZOOM = -6 };
static int preview_min_zoom(void){int lo=mapok?(int)mh.minlvl:0;return lo>0?lo:MIN_PREVIEW_ZOOM;}
static int active_zoom(void){int z;if(freecam){int lo=freecam_preview_framed?preview_min_zoom():(mapok?(int)mh.minlvl:0);z=freecam_zoom;if(z<lo)z=lo;if(z>MAX_EXPLORE_ZOOM)z=MAX_EXPLORE_ZOOM;return z;}z=speed_auto_zoom();return clamp_view_zoom(z+(junction_zoom&&z<8));}
static s32 car_lat(void){return track_valid?track_lat:gps.lat;}static s32 car_lon(void){return track_valid?track_lon:gps.lon;}
static int track_q4_synced(void){return track_q4_valid&&track_valid&&track_lat==track_sync_lat&&track_lon==track_sync_lon;}
static s32 car_lat4(void){return track_q4_synced()?track_lat4:car_lat()*16;}
static s32 car_lon4(void){return track_q4_synced()?track_lon4:car_lon()*16;}
static s32 view_lat(void){return freecam_framing()?freecam_frame_lat:freecam?cam_lat:car_lat();}static s32 view_lon(void){return freecam_framing()?freecam_frame_lon:freecam?cam_lon:car_lon();}
/* Display-only visual road alignment in 1/16 world units (Q4, matching Z6
 * sub-unit road vertices). Keeps raw GPS, routing, roadctx and ML untouched
 * while moving camera, vehicle marker and route origin together on Z6-Z9. */
struct VisualRoadSnap {
 int init,active_z6,matched,on_route;
 s32 dlat4,dlon4,target_dlat4,target_dlon4;
 s32 raw_lat,raw_lon;
 int synced_valid,synced_z6,synced_course,synced_route_status,synced_route_head;
 s32 synced_lat4,synced_lon4;
 int lock_valid;
 s32 lock_tx,lock_ty;
 u16 lock_gi;
 u8 lock_cls,off_ticks;
};
static struct VisualRoadSnap visual_snap;
static int visual_snap_frozen=0;
static void visual_snap_reset(void){memzero(&visual_snap,sizeof(visual_snap));}
static int rp_car_follow_active(void);
static s32 display_car_lat4(void){return car_lat4()+visual_snap.dlat4;}
static s32 display_car_lon4(void){return lon_delta4(car_lon4()+visual_snap.dlon4);}
static s32 display_view_lat4(void){return (freecam||freecam_framing())&&!rp_car_follow_active()?view_lat()*16:display_car_lat4();}
static s32 display_view_lon4(void){return (freecam||freecam_framing())&&!rp_car_follow_active()?view_lon()*16:display_car_lon4();}
static int view_course_valid(void){if(freecam_returning())return freecam_course_valid;return freecam?freecam_course_valid:display_course_valid;}
static int view_course(void){if(freecam_returning()&&freecam_course_valid)return freecam_course;return freecam&&freecam_course_valid?freecam_course:map_course();}
static int view_rotates(void){return view_course_valid();}
/* Continuous camera angles avoid the former ten-degree presentation steps.
 * Interpolated trig is normalized once per angle, then cached per vertex pass. */
static void view_trig(int*ss,int*c){
 static int previous,initialized,sine,cosine;
 int input=view_course();
 /* The camera angle is constant for a whole geometry pass. Check its raw
  * value before normalizing, avoiding a software modulo at every vertex. */
 if(!initialized||input!=previous){
  trig_for_angle(input,&sine,&cosine);
  previous=input;initialized=1;
 }
 *ss=sine;*c=cosine;
}
#define MAP_TOP 0
#define MAP_BOTTOM H
#define HUD_BOTTOM_Y 220
#define MAP_ANCHOR_X 240
#define FREECAM_ANCHOR_Y 160
#define DRIVE_ANCHOR_Y 211
/* Keep the car clear of the floating lower cards. The inverse coverage
 * calculation uses the same animated anchor. */
/* Both raster passes and the inverse tile bounds use the same camera.
 * Route framing keeps its own canonical centre and blends from the last
 * driving pose with the existing native rotation/tilt clock. */
static int drive_cx=MAP_ANCHOR_X,drive_cy=DRIVE_ANCHOR_Y;
static int view_anchor_x(void){
 if(freecam_anim_mode!=FC_ANIM_NONE)return MAP_ANCHOR_X+(drive_cx-MAP_ANCHOR_X)*map_tilt_q8/256;
 return freecam?MAP_ANCHOR_X:drive_cx;
}
static int view_anchor_y(void){
  if(freecam_anim_mode!=FC_ANIM_NONE){
    int q=map_tilt_q8;
    if(q<0)q=0;if(q>256)q=256;
    return FREECAM_ANCHOR_Y+((drive_cy-FREECAM_ANCHOR_Y)*q+128)/256;
  }
  return freecam?FREECAM_ANCHOR_Y:drive_cy;
}
/* A fixed-point flat-ground perspective: screen scale falls with forward
 * distance, but lines stay straight, so the existing roads and route overlays
 * share one transform.  480/(480+2*d) puts the horizon ABOVE the map viewport
 * (y=-44 with driving anchor y=224), so every visible pixel has a finite
 * ground coordinate. Behind the car the existing top-down scale is kept.
 * Rebuild the tiny (2 KiB) table only on a tilt animation frame, never per
 * road vertex; ordinary map drawing needs just one indexed lookup. */
/* Keep the full projected footprint within the 96-entry tile cache even
 * after moving the camera 20 px lower.  A slightly higher horizon offset
 * avoids excessive far-field tile requests without losing the view ahead. */
/* A gentler far-field compression keeps the tile footprint close to the old
 * inset viewport after revealing the map behind the former header. */
#define PERSPECTIVE_BASE 620u
#define PERSPECTIVE_LUT_MAX 4096
#define PERSPECTIVE_LUT_STEP 4
#define PERSPECTIVE_LUT_SIZE (PERSPECTIVE_LUT_MAX/PERSPECTIVE_LUT_STEP+1)
static u16 perspective_scale_q12[PERSPECTIVE_LUT_SIZE];
static int perspective_lut_tilt=-1;
static void perspective_scale_update(void){
  if(perspective_lut_tilt==map_tilt_q8)return;
  if(map_tilt_q8<=0){perspective_lut_tilt=0;return;}
  const u32 base=PERSPECTIVE_BASE*256u, numerator=base*4096u;
  for(int i=0;i<PERSPECTIVE_LUT_SIZE;i++){
    u32 denom=base+2u*(u32)map_tilt_q8*(u32)(i*PERSPECTIVE_LUT_STEP);
    perspective_scale_q12[i]=(u16)udiv32(numerator,denom);
  }
  perspective_lut_tilt=map_tilt_q8;
}
static int perspective_scale_for_forward(long long d){
  if(d<=0||map_tilt_q8<=0)return 4096;
  perspective_scale_update();
  if(d<=PERSPECTIVE_LUT_MAX)return perspective_scale_q12[d/PERSPECTIVE_LUT_STEP];
  unsigned long long base=(unsigned long long)PERSPECTIVE_BASE*256ull;
  unsigned long long denom=base+2ull*(unsigned long long)map_tilt_q8*(unsigned long long)d;
  return (int)((base*4096ull)/denom);
}
/* Exact floor(local*span/4095), for 16-bit local coordinates and spans
 * up to 16384. The shift estimate is at most one low; correct its remainder. */
static int map_tile_offset(u32 local,u32 span){
 u32 value=local*span,q=(value+(value>>12))>>12;
 return (int)(q+(value-((q<<12)-q)>=4095u));
}
/* Exact Q4 (1/16 world-unit) tile offset from 12-bit local coordinate 0..4095.
 * Keeps all four fractional bits at Z6 (span=256) matching draw_path() and
 * eliminates coarse integer snapping on water/grass polygons, labels and POIs. */
static s32 map_tile_offset_q4(u32 local,u32 span){
 if(span==256u)return (s32)(local+(local>=2048u));
 return (s32)(((unsigned long long)local*(unsigned long long)span*16ull+2047ull)/4095ull);
}
static void map_project_delta_q8(s32 dy,s32 dx,int z,int frac,int*ox,int*oy);
static void world_to_screen_q4(s32 lat4,s32 lon4,int z,int*ox,int*oy){
 int qx,qy;
 map_project_delta_q8(lat4-display_view_lat4(),lon_delta4(lon4-display_view_lon4()),z,4,&qx,&qy);
 *ox=(qx+128)>>8;*oy=(qy+128)>>8;
}
static void world_to_screen(s32 lat,s32 lon,int z,int*ox,int*oy){world_to_screen_q4(lat*16,lon*16,z,ox,oy);}
/* PERSPECTIVE2: derive the exact visible world-space bounds from the inverse
 * camera rather than the old fixed +/-2-tile neighbourhood.  A projected map
 * viewport is a trapezoid; sample the two sides at its top, camera-height
 * crease and bottom. The anchor is animated in lockstep with the tilt.
 * The eight-pixel vertical and 24-pixel horizontal bleed
 * accommodate the map line widths and integer/lookup rounding.  Inverse
 * projection uses the same interpolated rotation as world_to_screen().
 * No floating point, dynamic allocations or per-road inverse calculations. */
static void screen_to_world_coverage(int sx,int sy,int z,s32*lat,s32*lon){
  int x=sx-view_anchor_x(),y=sy-view_anchor_y();
  if(y<0&&map_tilt_q8>0){
    u32 base=PERSPECTIVE_BASE*256u;
    u32 ds=(u32)(-y),sub=2u*(u32)map_tilt_q8*ds;
    /* PERSPECTIVE_BASE keeps the full viewport below the horizon. */
    u32 den=base>sub?base-sub:1u;
    x=(int)udiv32((u32)(x<0?-x:x)*base,den)*(x<0?-1:1);
    y=-(int)udiv32(ds*base,den);
  }
  if(view_rotates()){
    int c,ss;view_trig(&ss,&c);
    int rx=(x*c-y*ss)>>15,ry=(x*ss+y*c)>>15;x=rx;y=ry;
  }
  int sh=14-z,unit=1<<sh;
  int scale=freecam_frame_scale();
  s32 east=(s32)(((long long)x*(long long)unit)/scale),north=-(s32)(((long long)y*(long long)unit)/scale);
  s32 vlat=q4_to_unit_round(display_view_lat4()),vlon=q4_to_unit_round(display_view_lon4());
  int cq=coslat_q15(vlat);if(cq<1024)cq=1024;
  unsigned long long a=(unsigned long long)(east<0?-(long long)east:(long long)east);
  s32 dlon=(s32)(((a<<15)+(unsigned long long)(cq/2))/(unsigned long long)cq);
  if(east<0)dlon=-dlon;
  *lat=vlat+north;*lon=vlon+dlon;
}
static void map_visible_tile_bounds(int z,int sourcez,int*tx0,int*tx1,int*ty0,int*ty1){
  s32 minlat=0x7fffffff,maxlat=(-2147483647-1),minlon=0x7fffffff,maxlon=(-2147483647-1);
  const int xs[2]={-24,W+24},ys[3]={MAP_TOP-8,view_anchor_y(),MAP_BOTTOM+8};
  for(int i=0;i<3;i++)for(int j=0;j<2;j++){
    s32 lat,lon;screen_to_world_coverage(xs[j],ys[i],z,&lat,&lon);
    if(lat<minlat)minlat=lat;if(lat>maxlat)maxlat=lat;
    if(lon<minlon)minlon=lon;if(lon>maxlon)maxlon=lon;
  }
  /* Tile-space padding absorbs truncation and boundary-clipped line widths. */
  int unit=1<<(14-z),pad=unit/16+4;
  *tx0=tile_div(minlon-pad,sourcez);*tx1=tile_div(maxlon+pad,sourcez);
  *ty0=tile_div(minlat-pad,sourcez);*ty1=tile_div(maxlat+pad,sourcez);
}
/* Reject tiles wholly outside the physical map pack BEFORE expensive index and
 * SD-card reads.  Slightly expand the envelope to preserve edge-clipped roads. */
static int map_tile_in_pack(int z,int tx,int ty){
  if(atlas_ready){int span=span_for_level(z);return atlas_owner(ty*span+span/2,tx*span+span/2)>=0;}
  int minx=tile_div(mh.minlon,z)-1,maxx=tile_div(mh.maxlon,z)+1;
  int miny=tile_div(mh.minlat,z)-1,maxy=tile_div(mh.maxlat,z)+1;
  return tx>=minx&&tx<=maxx&&ty>=miny&&ty<=maxy;
}
/* Boot opens one child before GPS is ready. Its header describes that physical
 * file, not the entire atlas; saved/live fixes and Explore may be in any core.
 * Keep mh intact because tile index reads still need the child file's header. */
static int map_view_covered(s32 lat,s32 lon){
  if(atlas_ready)return atlas_owner(lat,lon)>=0;
  return lat>=mh.minlat-2&&lat<=mh.maxlat+2&&lon>=mh.minlon-2&&lon<=mh.maxlon+2;
}
/* Continuous Q4 (1/16 px) carriageway fill widths and kerb casing margins across
 * Z0-Z9, indexed by [tier][cls_slot] where cls_slot 0=service, 1=local,
 * 2=tertiary, 3=secondary, 4=primary, 5=trunk, 6=motorway. */
static void road_style_q4(int cls,int zoom,u16*col,int*wid_q4,int*cas_q4){
 static const u16 fills[8][7]={
  /* Z0-Z2 */ {16, 16, 20, 26, 34, 44, 54},
  /* Z3    */ {16, 16, 22, 30, 38, 48, 60},
  /* Z4    */ {16, 18, 26, 34, 44, 56, 68},
  /* Z5    */ {16, 26, 36, 46, 58, 72, 84},
  /* Z6    */ {24, 42, 56, 72, 88,106,124},
  /* Z7    */ {44, 84,106,130,156,184,210},
  /* Z8    */ {84,156,194,234,276,320,360},
  /* Z9    */ {144,264,324,384,448,512,568}
 };
 static const u8 casings[8][7]={
  /* Z0-Z2 */ { 0,  0,  0,  0,  0,  0, 10},
  /* Z3    */ { 0,  0,  0,  0,  0, 10, 12},
  /* Z4    */ { 0,  0,  0, 10, 10, 12, 12},
  /* Z5    */ { 0,  0, 10, 10, 12, 12, 14},
  /* Z6    */ {10, 12, 14, 14, 16, 16, 18},
  /* Z7    */ {14, 16, 18, 18, 20, 20, 22},
  /* Z8    */ {16, 20, 22, 22, 24, 24, 26},
  /* Z9    */ {20, 24, 26, 26, 28, 28, 30}
 };
 int slot=cls>=1&&cls<=5?6-cls:0;
 int idx=cls>=1&&cls<=6?7-cls:0;
 int tier=zoom<=2?0:(zoom>=9?7:zoom-2);
 *col=road_colours[slot];
 *wid_q4=(int)fills[tier][idx];
 *cas_q4=(int)casings[tier][idx];
 if(zoom<=-4){*wid_q4=(cls==1?20:14);*cas_q4=0;}
 else if(zoom<=-2){*wid_q4=(cls==1?28:(cls==2?20:16));*cas_q4=0;}
}
static void road_style(int cls,int zoom,u16*col,int*wid){
 int w4,c4;road_style_q4(cls,zoom,col,&w4,&c4);
 *wid=(w4+8)>>4;if(*wid<1)*wid=1;
}
static void geom_style(int layer,int style,int zoom,u16*col,int*wid){if(layer==0){road_style(style,zoom,col,wid);return;}if(layer==1){*col=C_WATER;*wid=style==1?2:1;return;}if(layer==2){*col=C_GREEN;*wid=1;return;}*col=C_BLUE;*wid=1;}

#include "map_raster.h"
#include "road_layout.h"
/* Keep road/route vertices below pixel precision until rasterization. The
 * driving camera and route engine are unchanged; only drawing gains precision. */
static void map_project_delta_q8(s32 dy,s32 dx,int z,int frac,int*ox,int*oy){
 int sh=14-z+frac,cq=coslat_q15(view_lat());
 long long x=((long long)dx*cq)>>(sh-1),y=-(((long long)dy*65536)>>sh);
 if(freecam_framing()){int scale=freecam_frame_scale();x=x*scale>>8;y=y*scale>>8;}
 if(view_rotates()){int c,ss;view_trig(&ss,&c);long long rx=(x*c+y*ss)>>15,ry=(-x*ss+y*c)>>15;x=rx;y=ry;}
 if(y<0&&map_tilt_q8>0){int q;long long forward=-y;
  perspective_scale_update();
  if(forward<(long long)PERSPECTIVE_LUT_MAX*256){int i=(int)(forward>>10),f=(int)(forward&1023);q=(perspective_scale_q12[i]*(1024-f)+perspective_scale_q12[i+1]*f+512)>>10;}
  else q=perspective_scale_for_forward(forward>>8);
  x=(x*q)>>12;y=(y*q)>>12;
 }
 if(x>4194304)x=4194304;if(x< -4194304)x=-4194304;if(y>4194304)y=4194304;if(y< -4194304)y=-4194304;*ox=view_anchor_x()*256+(int)x;*oy=view_anchor_y()*256+(int)y;
}
static void map_project_q8_4(s32 lat4,s32 lon4,int z,int*ox,int*oy){
 if(!MAP_ANTIALIAS){world_to_screen_q4(lat4,lon4,z,ox,oy);*ox*=256;*oy*=256;return;}
 map_project_delta_q8(lat4-display_view_lat4(),lon_delta4(lon4-display_view_lon4()),z,4,ox,oy);
}
static void map_project_q8(s32 lat,s32 lon,int z,int*ox,int*oy){
 map_project_q8_4(lat*16,lon*16,z,ox,oy);
}

/* The top-centred journey/zoom card reserves only its actual footprint. */
static int nav_card_x=0,nav_card_y=0,nav_card_w=0,nav_card_h=0;
/* Existing CPM packs store boundary polylines. Only fill a complete closed
 * water/green ring; clipped/open fragments and river centre lines stay lines.
 * This deliberately needs no map rebuild and does not guess missing topology.
 * Rasterize at pixel centres with bounded stack storage and per-edge division,
 * then use integer additions for scanlines inside the 480x202 map viewport. */
#ifndef MAP_AREA_FILLS
#define MAP_AREA_FILLS 1
#endif
struct MapAreaEdge {int first,last,x,step,aa_step,smooth;};
static void draw_closed_area(struct Tile*t,int span,int layer,int style,int np,const u8*p,int viewz){
  /* Only complete clipped polygons carry the area bit. */
  if(!(style&128))return;
  style&=127;
  if(!MAP_AREA_FILLS||np<4||np>255||(layer!=2&&!(layer==1&&(style==4||style==5))))return;
  if(rd16(p)!=rd16(p+(np-1)*4)||rd16(p+2)!=rd16(p+(np-1)*4+2))return;
  struct MapAreaEdge edges[254];int ne=0,lo=MAP_BOTTOM,hi=MAP_TOP;
  int x0=0,y0=0;
  s32 base_dx=lon_delta4((s32)t->tx*span*16-display_view_lon4());
  s32 base_dy=(s32)t->ty*span*16-display_view_lat4();
  for(int i=0;i<np;i++){
    s32 lx4=map_tile_offset_q4(rd16(p+i*4),(u32)span);
    s32 ly4=map_tile_offset_q4(rd16(p+i*4+2),(u32)span);
    int x1,y1;
    map_project_delta_q8(base_dy+ly4,base_dx+lx4,viewz,4,&x1,&y1);
    if(i&&y0!=y1){
      int ax=x0,ay=y0,bx=x1,by=y1;
      if(ay>by){int tmp=ax;ax=bx;bx=tmp;tmp=ay;ay=by;by=tmp;}
      /* Scanline y has pixel centre at y*256+128; exact [first,last) in Q8. */
      int first=(ay+127)>>8,last=(by+127)>>8;
      if(first<MAP_TOP)first=MAP_TOP;
      if(last>MAP_BOTTOM)last=MAP_BOTTOM;
      if(first<last){
        long long dy=(long long)by-ay,dx=(long long)bx-ax;
        long long yc=(long long)first*256+128;
        long long x_q12=(long long)ax*16+(dx*16*(yc-ay))/dy;
        long long step_q12=(dx*4096)/dy;
        long long aa_q12=dy>=256?step_q12:(dx*16);
        if(x_q12>268435456LL)x_q12=268435456LL;
        if(x_q12<-268435456LL)x_q12=-268435456LL;
        if(step_q12>268435456LL)step_q12=268435456LL;
        if(step_q12<-268435456LL)step_q12=-268435456LL;
        if(aa_q12>262144LL)aa_q12=262144LL;
        if(aa_q12<-262144LL)aa_q12=-262144LL;
        edges[ne].first=first;edges[ne].last=last;
        edges[ne].x=(int)x_q12;
        edges[ne].step=(int)step_q12;
        edges[ne].aa_step=(int)aa_q12;
        /* Tile clipping adds straight closure edges. Keep those hard so two
         * independently filled neighbours cannot leave a blended seam. */
        int ax0=rd16(p+(i-1)*4),ay0=rd16(p+(i-1)*4+2),ax1=rd16(p+i*4),ay1=rd16(p+i*4+2);
        edges[ne].smooth=!((ax0==ax1&&(ax0==0||ax0==4095))||(ay0==ay1&&(ay0==0||ay0==4095)));ne++;
        if(first<lo)lo=first;if(last>hi)hi=last;
      }
    }
    x0=x1;y0=y1;
  }
  u16 col=layer==1?C_WATER:C_GREEN;
  for(int y=lo;y<hi;y++){
    if(!(y&7))render_checkpoint();
    int cuts[254],steps[254],n=0;
    for(int i=0;i<ne;i++)if(y>=edges[i].first&&y<edges[i].last){
      int x=edges[i].x,step=edges[i].aa_step,k=n;
      if(MAP_ANTIALIAS&&!edges[i].smooth){x=((x+2047)>>12)*4096;step=0;}
      while(k&&cuts[k-1]>x){cuts[k]=cuts[k-1];steps[k]=steps[k-1];k--;}
      cuts[k]=x;steps[k]=step;n++;
      if(y+1<edges[i].last)edges[i].x+=edges[i].step;
    }
    for(int i=0;i+1<n;i+=2){
      if(MAP_ANTIALIAS)map_area_span(y,cuts[i],cuts[i+1],steps[i],steps[i+1],col);
      else{int left=(cuts[i]+2047)>>12,right=(cuts[i+1]+2047)>>12;
        if(left<0)left=0;if(right>W)right=W;if(left<right)fill(left,y,right-left,1,col);}

    }
  }
}
static void crop_label_from_path(const int*x,const int*y,int n,int cls,const u8*meta,const u8*pts,s32 base_lat4,s32 base_lon4,int viewz);
static const u8* cpm_meta_start(struct Tile*t,u16*nm);
static int crop_road_meta_offsets(struct Tile*t,u16 offsets[255]){
 u16 count=0;
 const u8*p=cpm_meta_start(t,&count),*end=t->data+t->len;
 if(!p||count>255)return 0;
 for(int i=0;i<count;i++){
  if(end-p<5||p[4]>end-p-5)return i;
  offsets[i]=p[4]&&p[4]<=112?(u16)(p-t->data):0;
  p+=5+p[4];
 }
 return count;
}
static void draw_path(struct Tile*t,int span,int layer,int style,int np,const u8**pp,const u8*end,int viewz,const u8*meta){
 const u8*pts=*pp,*p=pts;if(np<2||np>255||p+np*4>end){*pp=end;return;}u16 col;int wid;geom_style(layer,style,viewz,&col,&wid);
 map_mask_select(layer==0?((style>=1&&style<=5)?6-style:0):(layer==1?0:(layer==2?1:2)));
 int x[255],y[255];
 s32 lon=(s32)t->tx*span,lat=(s32)t->ty*span;
 if(viewz>=6&&span==256){
  /* Z6 stores 12-bit vertices over 256 world units. At close zooms keep
   * all four fractional bits across roads, water and green outlines. */
  s32 dx=lon_delta4(lon*16-display_view_lon4()),dy=lat*16-display_view_lat4();
  for(int i=0;i<np;i++,p+=4){
   u32 lx=rd16(p),ly=rd16(p+2);
   map_project_delta_q8(dy+(s32)(ly+(ly>=2048)),dx+(s32)(lx+(lx>=2048)),viewz,4,&x[i],&y[i]);
  }
 }else{
  for(int i=0;i<np;i++,p+=4){
   s32 px=lon+map_tile_offset(rd16(p),(u32)span),py=lat+map_tile_offset(rd16(p+2),(u32)span);
   map_project_q8(py,px,viewz,&x[i],&y[i]);
  }
 }
 if(layer==0&&road_pass_active){
  road_pass_add(x,y,np,style);
 }else{
  map_stroke_polyline(x,y,np,col,wid);
 }
 if(meta)crop_label_from_path(x,y,np,style,meta,span==256?pts:0,lat*16,lon*16,viewz);
 *pp=p;
}
enum {MAP_DRAW_CONTEXT=0,MAP_DRAW_AREAS=1,MAP_DRAW_ROADS=2,MAP_DRAW_OCEAN=3};
static void draw_tile_geometry_lod(struct Tile*t,int viewz,int pass,int max_road_cls){
  render_checkpoint();
  if(!t)return;const u8*p=t->data,*end=t->data+t->len;int span=span_for_level((int)t->lvl);

  int hs=8;if(t->len<(u32)hs)return;u16 ng=rd16(p);p+=hs;
  u16 meta_offsets[255];
  int meta_count=pass==MAP_DRAW_ROADS&&viewz>6&&t->lvl==6?crop_road_meta_offsets(t,meta_offsets):0;
  for(u16 f=0;f<ng&&p+4<=end;f++){
    if(!(f&7))render_checkpoint();
    int layer=*p++,style=*p++,np=*p++,mi=*p++;if(p+np*4>end)return;
    int ocean=layer==1&&style==(128|5);
    if(pass==MAP_DRAW_AREAS||pass==MAP_DRAW_OCEAN){
      if((pass==MAP_DRAW_OCEAN)==ocean)draw_closed_area(t,span,layer,style,np,p,viewz);p+=np*4;
    }
    else{
      int area=(style&128);
      int wanted=!area&&((pass==MAP_DRAW_ROADS&&layer==0&&(!max_road_cls||(style>=1&&style<=max_road_cls)))||(pass==MAP_DRAW_CONTEXT&&layer!=0));
      if(wanted){
        const u8*meta=mi<meta_count&&meta_offsets[mi]?t->data+meta_offsets[mi]:0;
        draw_path(t,span,layer,style,np,&p,end,viewz,meta);
      }else p+=np*4;
    }
  }
}
static void draw_tile_geometry(struct Tile*t,int viewz,int pass){draw_tile_geometry_lod(t,viewz,pass,0);}

/* Freecam and car-locked road labels have separate layouts. Car-locked view first
 * displays high-priority names allowed by sparse layout rules, then fills
 * unused slots with visible names previously excluded by distant filtering.
 * Both passes rank by source priority before screen-space vicinity.  Candidate
 * pool is bounded; no heap, new map format or extra tile reads. */
#define DRIVE_LABEL_CANDIDATES 48
#define DRIVE_ROAD_LABELS 6
#define MAP_POI_LABELS 16
#define DRIVE_ROUTE_SEGS 128
#define LABEL_TRACK_MAX 16
#define LABEL_MIN_DWELL_MS 1500u
#define LABEL_COOLDOWN_MS 1200u
#define LABEL_ACTIVE_BONUS 640
#define LABEL_DWELL_BONUS 900
#define LABEL_ANCHOR_BONUS 512
#define LABEL_COOLDOWN_PENALTY 640
struct DriveLabel {
 char name[113];
 s32 lat4,lon4;
 s16 x,y,seg_dx,seg_dy;
 signed char pref_side;
 u8 kind,prio,vertical,has_geo,was_active,anchor_locked;
 int score;
};
struct LabelTrack {
 char name[113];
 s32 lat4,lon4;
 s16 last_x,last_y;
 u32 shown_ms,seen_ms,lost_ms;
 signed char side;
 u8 vertical,kind,prio,active,cropped,has_geo;
};
struct DriveRouteSeg {s16 x0,y0,x1,y1;};
static struct DriveLabel drive_labels[DRIVE_LABEL_CANDIDATES];
static struct LabelTrack label_tracks[LABEL_TRACK_MAX];
static struct DriveRouteSeg drive_route_segs[DRIVE_ROUTE_SEGS];
static int ndrive_labels=0,ndrive_route_segs=0,nlabel_tracks=0;
static int label_track_zoom=-1,label_track_freecam=-1;
static s32 label_track_vlat=0,label_track_vlon=0;
static u32 label_track_now=0;
static int drive_turn_valid=0,drive_turn_x=0,drive_turn_y=0;
static int crop_car_valid,crop_car_x,crop_car_y;
static void drive_label_offer_geo_q4(int x,int y,s32 lat4,s32 lon4,int has_geo,int kind,int prio,const char*name);
static void drive_label_offer_geo(int x,int y,s32 lat,s32 lon,int has_geo,int kind,int prio,const char*name);
static void drive_label_offer(int x,int y,int kind,int prio,const char*name);
static void label_track_reset(void);
static void drive_label_prepare(int z);
static void drive_label_render(int z);
struct LBox{s16 x0,y0,x1,y1;};
#define LABEL_BOXES 40
static struct LBox lbox[LABEL_BOXES];static int nlbox=0;
#define LABEL_TEXTS 24
static char ltxt[LABEL_TEXTS][113];static int nltxt=0;
static int label_text_seen(const char*s){for(int i=0;i<nltxt;i++)if(streq(ltxt[i],s))return 1;return 0;}
static void label_text_add(const char*s){if(nltxt<LABEL_TEXTS)copystr(ltxt[nltxt++],sizeof(ltxt[0]),s);}
static int dash_label_margin(void);
static int dash_road_visible(void);
static int dash_label_top(int side);
static int dash_label_blocked(int x0,int y0,int x1,int y1);
static int map_label_left,map_label_right,map_label_top;
static int label_space_free_ex(int x0,int y0,int x1,int y1,int avoid_status,int extra_pad){
 if(map_label_right&&(x0<map_label_left||x1>map_label_right||y0<map_label_top||
    dash_label_blocked(x0-extra_pad,y0-extra_pad,x1+extra_pad,y1+extra_pad)))return 0;
 if(x0-extra_pad<4||x1+extra_pad>W-4||y0-extra_pad<MAP_TOP+3||y1+extra_pad>MAP_BOTTOM-3)return 0;
 if(!map_label_right&&x1+extra_pad>=350&&y0-extra_pad<=38)return 0; /* clock and temperature */
 if(!freecam&&y1+extra_pad>=HUD_BOTTOM_Y-2)return 0;
 if(freecam&&x1+extra_pad>=390&&y1+extra_pad>=HUD_BOTTOM_Y+5)return 0;
 if(!map_label_right&&avoid_status&&nav_card_w&&x1+extra_pad>=nav_card_x-3&&x0-extra_pad<=nav_card_x+nav_card_w+3&&y1+extra_pad>=nav_card_y-3&&y0-extra_pad<=nav_card_y+nav_card_h+3)return 0;
 for(int i=0;i<nlbox;i++)if(!(x1+extra_pad<lbox[i].x0||x0-extra_pad>lbox[i].x1||y1+extra_pad<lbox[i].y0||y0-extra_pad>lbox[i].y1))return 0;
 if(nlbox<LABEL_BOXES){lbox[nlbox].x0=x0;lbox[nlbox].y0=y0;lbox[nlbox].x1=x1;lbox[nlbox].y1=y1;nlbox++;}
 return 1;
}
static int label_space_free(int x0,int y0,int x1,int y1,int avoid_status){return label_space_free_ex(x0,y0,x1,y1,avoid_status,0);}
static int label_free(int x0,int y0,int x1,int y1){return label_space_free_ex(x0,y0,x1,y1,1,0);}
static u16 label_color(int kind){if(kind==3)return map_label_accent();if(kind==4||kind==1)return map_label_primary();if(kind>=6)return C_WARN;return map_label_muted();}
static int trip_matches_poi(s32 lat,s32 lon);
#include "poi_icons.h"
static void poi_icon_tinted(int kind,int x,int y,int route_tinted){
 if(kind<6||kind>8)return;
 int icon=kind==6?0:kind==7?1:2;
 u16 backing=route_tinted?(theme_resolved?rgb(34,13,29):rgb(255,238,246)):(theme_resolved?rgb(13,26,41):rgb(237,245,253));
 u16 rim=route_tinted?C_ROUTE:(theme_resolved?rgb(83,111,143):rgb(158,182,208));
 u16 ink=route_tinted?C_ROUTE:(icon==0?(theme_resolved?rgb(255,199,102):rgb(157,85,8)):
  icon==1?(theme_resolved?rgb(120,181,255):rgb(0,99,207)):
  (theme_resolved?rgb(97,218,187):rgb(0,116,96)));
 if(ap_active(&appearance,theme_resolved)){
  backing=C_PANEL;
  rim=route_tinted?C_ROUTE:C_BORDER;
  ink=route_tinted?C_ROUTE:C_CYAN;
  if(!ap_contrast(ink,backing,30))ink=C_WHITE;
 }
 int rim_scale=route_tinted?15:10;
 /* Small translucent badges use precomputed coverage, not backdrop filtering.
  * Their full antialiased footprint stays inside the reserved 16x16 box. */
 for(int j=0;j<16;j++)for(int i=0;i<16;i++){
  int at=j*16+i,sx=x+i-8,sy=y+j-8;
  blend_pixel(sx,sy,backing,(poi_coverage[0][at]*13+7)/15);
  blend_pixel(sx,sy,rim,(poi_coverage[1][at]*rim_scale+7)/15);
  blend_pixel(sx,sy,ink,poi_coverage[2+icon][at]);
 }
}
static void poi_icon(int kind,int x,int y){poi_icon_tinted(kind,x,y,0);}
#define POI_CANDIDATES 32
struct PoiLabel {int x,y,kind,prio;s32 lat,lon;u8 has_geo;};
static struct PoiLabel poi_labels[POI_CANDIDATES];static u8 poi_trip_tinted[POI_CANDIDATES];static int npoi,poi_visible;
static int poi_before(struct PoiLabel a,struct PoiLabel b){
 if(a.prio!=b.prio)return a.prio<b.prio;
 /* Stable ordering independent of tile/cache traversal. */
 if(a.y!=b.y)return a.y>b.y;return a.x<b.x;
}
static void poi_offer_at(int x,int y,int kind,int prio,s32 lat,s32 lon,int has_geo){
 if(x<12||x>W-12||y<MAP_TOP+12||y>HUD_BOTTOM_Y-11)return;
 if(has_geo&&trip_matches_poi(lat,lon))prio=0;
 for(int i=0;i<npoi;i++)if(poi_labels[i].kind==kind&&iabs32(poi_labels[i].x-x)<=2&&iabs32(poi_labels[i].y-y)<=2){
  if(prio<poi_labels[i].prio){poi_labels[i].prio=prio;if(has_geo){poi_labels[i].lat=lat;poi_labels[i].lon=lon;poi_labels[i].has_geo=1;}}
  return;
 }
 struct PoiLabel p={x,y,kind,prio,lat,lon,(u8)(has_geo!=0)};int at=0;
 while(at<npoi&&!poi_before(p,poi_labels[at]))at++;
 if(at>=POI_CANDIDATES)return;
 if(npoi<POI_CANDIDATES)npoi++;
 for(int i=npoi-1;i>at;i--)poi_labels[i]=poi_labels[i-1];poi_labels[at]=p;
}
static void poi_offer(int x,int y,int kind,int prio){poi_offer_at(x,y,kind,prio,0,0,0);}
static void poi_reserve(void){
 int count=npoi;poi_visible=0;memzero(poi_trip_tinted,sizeof(poi_trip_tinted));
 for(int i=0;i<count&&poi_visible<MAP_POI_LABELS;i++){
  struct PoiLabel p=poi_labels[i];
  if(label_space_free(p.x-8,p.y-8,p.x+8,p.y+8,0))poi_labels[poi_visible++]=p;
 }
}
static void poi_render(void){for(int i=0;i<poi_visible;i++)poi_icon_tinted(poi_labels[i].kind,poi_labels[i].x,poi_labels[i].y,poi_trip_tinted[i]);}
static void draw_tile_labels(struct Tile*t,int viewz,int plo,int phi){if(!t)return;const u8*p=t->data,*end=t->data+t->len;int hs=8;if(t->len<(u32)hs)return;u16 ng=rd16(p),nl=rd16(p+2);p+=hs;for(u16 f=0;f<ng&&p+4<=end;f++){int np=p[2];p+=4+(unsigned)np*4;if(p>end)return;}int span=span_for_level((int)t->lvl);for(u16 i=0;i<nl&&p+8<=end;i++){if(!(i&15))render_checkpoint();int kind=p[0],prio=p[1];u16 lx=rd16(p+2),ly=rd16(p+4);int tl=p[6];p+=8;if(p+tl>end)return;if(((plo==256&&kind>=6)||(plo!=256&&kind<6&&prio>=plo&&prio<=phi))&&tl>0&&tl<113){char b[113];int n=tl;for(int j=0;j<n;j++)b[j]=(char)p[j];b[n]=0;s32 lon4=(s32)t->tx*span*16+map_tile_offset_q4(lx,(u32)span);s32 lat4=(s32)t->ty*span*16+map_tile_offset_q4(ly,(u32)span);s32 lon=q4_to_unit_round(lon4),lat=q4_to_unit_round(lat4);int x,y;world_to_screen_q4(lat4,lon4,viewz,&x,&y);if(kind>=6){if(plo==256)poi_offer_at(x,y,kind,prio,lat,lon,1);}else if(plo!=256){if(!freecam)drive_label_offer_geo_q4(x,y,lat4,lon4,1,kind,prio,b);else{int w=textw(b,1),x0=x-w/2,y0=y-6;if(!label_text_seen(b)&&label_free(x0-2,y0-2,x0+w+2,y0+14)){u16 c=label_color(kind);text(x0+1,y0+1,b,C_BG,1);text(x0,y0,b,c,1);label_text_add(b);}}}}p+=tl;}}

/* CPM5 directional speed/flag pairs and UTF-8 street names. */
struct RoadCtx {int valid,speed,reverse_speed;u8 speed_flags,reverse_flags,cls;char street[113];};static struct RoadCtx roadctx;
/* road-name fallback is longitudinal, not radial.  The normal
 * nearest-road winner still owns speed/flags.  If that exact matched geometry
 * is unnamed, a bounded topology walk follows connected road geometry in both
 * directions and borrows the first confident name encountered.  The result is
 * cached across connected geometry fragments, so tracing runs only when the
 * matched road genuinely changes or continuity is lost. */
struct RoadGeomRef {
  int valid; s32 tx,ty; u16 gi; u8 cls,mi; int seg;
  s32 slat,slon,s2lat,s2lon,elat,elon,e2lat,e2lon;
};
struct RoadNameCache {int key_valid,name_valid;char name[113];struct RoadGeomRef last;};
static struct RoadNameCache roadname_cache;
static struct RoadGeomRef speed_match;
/* Road context must not latch a bad startup GPS fix while stationary.
 * Moving vehicles refresh every service call; below 2 mph we refresh at
 * least every 3 calls, and immediately after a material GPS correction. */
static s32 roadctx_lat=0,roadctx_lon=0;static int roadctx_pos_valid=0,roadctx_slow_age=0;
static int roadctx_position_changed(s32 lat,s32 lon){if(!roadctx_pos_valid)return 1;s32 dy=lat-roadctx_lat,dx=lon-roadctx_lon;int cq=coslat_q15(lat);dx=lon_scale(dx,cq);if(dy<0)dy=-dy;if(dx<0)dx=-dx;return dy>=12||dx>=12;}
static const u8* cpm_meta_start(struct Tile*t,u16*nm){if(!t||t->len<8)return 0;const u8*p=t->data,*end=t?t->data+t->len:0;u16 ng=rd16(p),nl=rd16(p+2);*nm=rd16(p+4);p+=8;for(u16 i=0;i<ng;i++){if(p+4>end)return 0;int np=p[2];p+=4+(unsigned)np*4;if(p>end)return 0;}for(u16 i=0;i<nl;i++){if(p+8>end)return 0;int tl=p[6];p+=8+tl;if(p>end)return 0;}return p;}
static int read_road_meta(struct Tile*t,int idx,struct RoadCtx*out){u16 nm=0;const u8*p=cpm_meta_start(t,&nm),*end=t?t->data+t->len:0;if(!p||idx<0||idx>=nm)return 0;for(int i=0;i<nm;i++){int speed,flags=0,back=0,bflags=0,tl;if(p+5>end)return 0;speed=p[0];flags=p[1];back=p[2];bflags=p[3];tl=p[4];p+=5;if(p+tl>end)return 0;if(i==idx){out->speed=speed;out->speed_flags=(u8)flags;out->reverse_speed=back;out->reverse_flags=(u8)bflags;int n=tl;if(n>112)n=112;for(int j=0;j<n;j++)out->street[j]=(char)p[j];out->street[n]=0;out->valid=1;return 1;}p+=tl;}return 0;}
static int display_imperial(void);
static int display_limit(int value,int flags){if(!value)return 0;if(display_imperial())return flags&2?value:(value*100000+80467)/160934;return flags&2?(value*160934+50000)/100000:value;}
static void append_road_limit(char*b,unsigned cap,const struct RoadCtx*r){if(!r->valid){appendstr(b,cap,"--");return;}if(r->speed_flags&8){appendstr(b,cap,"VAR");return;}if(r->speed_flags&4){appendstr(b,cap,"INF");return;}if(r->speed<=0){appendstr(b,cap,"--");return;}append_int(b,cap,display_limit(r->speed,r->speed_flags));if(r->speed_flags&1)appendstr(b,cap,"?");}

static u32 seg_dist2(s32 ax,s32 ay,s32 bx,s32 by){int shift=0;while(ax>16383||ax< -16383||ay>16383||ay< -16383||bx>16383||bx< -16383||by>16383||by< -16383){ax>>=1;ay>>=1;bx>>=1;by>>=1;shift++;}s32 vx=bx-ax,vy=by-ay;u32 len2=(u32)(vx*vx+vy*vy);s32 dot=-(ax*vx+ay*vy),qx=ax,qy=ay;if(len2&&dot>0){if((u32)dot>=len2){qx=bx;qy=by;}else{u32 den=len2,num=(u32)dot;while(den>0xffffffu){den=(den+1)>>1;num>>=1;}u32 t=udiv32(num<<8,den);qx=ax+((vx*(s32)t)>>8);qy=ay+((vy*(s32)t)>>8);}}u32 d=square_distance(qx,qy);while(shift--){if(d>0x3fffffffu)return 0xffffffffu;d<<=2;}return d;}
static u32 road_seg_m(s32 la0,s32 lo0,s32 la1,s32 lo1){int cq=coslat_q15((la0+la1)/2);u32 dx=(u32)iabs32(lon_scale(lo1-lo0,cq)),dy=(u32)iabs32(la1-la0);u32 hi=dx>dy?dx:dy,lo=dx>dy?dy:dx;u32 q=hi+((lo*3u)>>3);return udiv32(q*111u+50u,100u);}
static void road_raw_point(struct Tile*t,const u8*p,s32*lat,s32*lon){int span=256;int lx=rd16(p),ly=rd16(p+2);*lon=(s32)t->tx*span+map_tile_offset(lx,(u32)span);*lat=(s32)t->ty*span+map_tile_offset(ly,(u32)span);}
static int road_ref_fill(struct Tile*t,u16 gi,int cls,int mi,const u8*p,int np,int seg,struct RoadGeomRef*r){if(!t||!p||np<2||!r)return 0;memzero(r,sizeof(*r));r->valid=1;r->tx=t->tx;r->ty=t->ty;r->gi=gi;r->cls=(u8)cls;r->mi=(u8)mi;r->seg=seg;road_raw_point(t,p,&r->slat,&r->slon);road_raw_point(t,p+4,&r->s2lat,&r->s2lon);road_raw_point(t,p+(np-1)*4,&r->elat,&r->elon);road_raw_point(t,p+(np-2)*4,&r->e2lat,&r->e2lon);return 1;}
static int road_ref_same(const struct RoadGeomRef*a,const struct RoadGeomRef*b){return a&&b&&a->valid&&b->valid&&a->tx==b->tx&&a->ty==b->ty&&a->gi==b->gi;}
static u32 road_join_d2(s32 alat,s32 alon,s32 blat,s32 blon){int cq=coslat_q15((alat+blat)/2);s32 dx=lon_scale(blon-alon,cq),dy=blat-alat;return square_distance(dx,dy);}
/* Straightness score: 1024 is straight, ~768 is about a 45-degree bend.
 * Reverse/U-turn candidates are rejected.  Same road class gets a small
 * preference but geometry remains the primary signal. */
static int road_cont_score(s32 clat,s32 clon,s32 inlat,s32 inlon,s32 outlat,s32 outlon,int same_cls,u32 join_d2){int cq=coslat_q15(clat);s32 ix=lon_scale(clon-inlon,cq),iy=clat-inlat,ox=lon_scale(outlon-clon,cq),oy=outlat-clat;s32 dot=ix*ox+iy*oy;if(dot<=0)return-1;u32 cr=(u32)iabs32(ix*oy-iy*ox),d=(u32)dot,sum=d+cr;if(!sum)return-1;int angle=1024-(int)udiv32(cr*512u,sum);int score=angle+(same_cls?80:0)-(int)(join_d2*8u);return score>=640?score:-1;}
#define ROAD_TRACE_JOIN_D2 16u       /* ~4 m endpoint tolerance after tile quantisation */
#define ROAD_TRACE_MAX_M 200u        /* bounded along-road search in each direction */
#define ROAD_TRACE_MAX_STEPS 12
#define ROAD_TRACE_AMBIG 48
static int road_refs_continuous(const struct RoadGeomRef*a,const struct RoadGeomRef*b){if(road_ref_same(a,b))return 1;if(!a||!b||!a->valid||!b->valid)return 0;int best=-1;u32 d;int s;
  d=road_join_d2(a->slat,a->slon,b->slat,b->slon);if(d<=ROAD_TRACE_JOIN_D2){s=road_cont_score(a->slat,a->slon,a->s2lat,a->s2lon,b->s2lat,b->s2lon,a->cls==b->cls,d);if(s>best)best=s;}
  d=road_join_d2(a->slat,a->slon,b->elat,b->elon);if(d<=ROAD_TRACE_JOIN_D2){s=road_cont_score(a->slat,a->slon,a->s2lat,a->s2lon,b->e2lat,b->e2lon,a->cls==b->cls,d);if(s>best)best=s;}
  d=road_join_d2(a->elat,a->elon,b->slat,b->slon);if(d<=ROAD_TRACE_JOIN_D2){s=road_cont_score(a->elat,a->elon,a->e2lat,a->e2lon,b->s2lat,b->s2lon,a->cls==b->cls,d);if(s>best)best=s;}
  d=road_join_d2(a->elat,a->elon,b->elat,b->elon);if(d<=ROAD_TRACE_JOIN_D2){s=road_cont_score(a->elat,a->elon,a->e2lat,a->e2lon,b->e2lat,b->e2lon,a->cls==b->cls,d);if(s>best)best=s;}
  return best>=700;
}
static const u8* road_feature_points(struct Tile*t,u16 gi,int*cls,int*mi,int*np){if(!t||t->lvl!=6||t->len<8)return 0;const u8*p=t->data,*end=t->data+t->len;u16 ng=rd16(p);p+=8;for(u16 g=0;g<ng&&p+4<=end;g++){int layer=p[0],style=p[1],n=p[2],m=p[3];p+=4;if(p+(unsigned)n*4>end)return 0;if(g==gi){if(layer!=0||m==255||n<2)return 0;if(cls)*cls=style;if(mi)*mi=m;if(np)*np=n;return p;}p+=(unsigned)n*4;}return 0;}
static u32 road_feature_length_m(const struct RoadGeomRef*r){struct Tile*t=r?get_tile(6,r->tx,r->ty):0;int np=0;const u8*p=t?road_feature_points(t,r->gi,0,0,&np):0;if(!p)return 0;u32 m=0;s32 la0,lo0,la1,lo1;road_raw_point(t,p,&la0,&lo0);for(int i=1;i<np;i++){road_raw_point(t,p+i*4,&la1,&lo1);u32 d=road_seg_m(la0,lo0,la1,lo1);if(0xffffffffu-m<d)return 0xffffffffu;m+=d;la0=la1;lo0=lo1;}return m;}
static u32 road_initial_side_m(const struct RoadGeomRef*r,int side){struct Tile*t=r?get_tile(6,r->tx,r->ty):0;int np=0;const u8*p=t?road_feature_points(t,r->gi,0,0,&np):0;if(!p||r->seg<0||r->seg>=np-1)return ROAD_TRACE_MAX_M+1;u32 m=0;s32 la0,lo0,la1,lo1;road_raw_point(t,p,&la0,&lo0);for(int j=0;j<np-1;j++){road_raw_point(t,p+(j+1)*4,&la1,&lo1);u32 d=road_seg_m(la0,lo0,la1,lo1);if((!side&&j<r->seg)||(side&&j>r->seg))m+=d;else if(j==r->seg)m+=d/2;la0=la1;lo0=lo1;}return m;}
static int road_trace_visited(const struct RoadGeomRef*v,int n,const struct RoadGeomRef*r){for(int i=0;i<n;i++)if(road_ref_same(&v[i],r))return 1;return 0;}
/* Pick the single most plausible road continuation at one endpoint.  We do not
 * favour named candidates here: topology is selected first, then metadata is
 * inspected, which prevents the trace from bending merely to obtain a name. */
static int road_trace_pick(const struct RoadGeomRef*cur,int exit_side,const struct RoadGeomRef*visited,int nvis,struct RoadGeomRef*out,int*enter_side,int strict){if(!cur||!cur->valid)return 0;s32 clat=exit_side?cur->elat:cur->slat,clon=exit_side?cur->elon:cur->slon,inlat=exit_side?cur->e2lat:cur->s2lat,inlon=exit_side?cur->e2lon:cur->s2lon;int tx=tile_div(clon,6),ty=tile_div(clat,6),best=-1,second=-1,benter=0;struct RoadGeomRef br;memzero(&br,sizeof(br));for(int y=ty-1;y<=ty+1;y++)for(int x=tx-1;x<=tx+1;x++){struct Tile*t=get_tile(6,x,y);if(!t||t->len<8)continue;const u8*p=t->data,*end=t->data+t->len;u16 ng=rd16(p);p+=8;for(u16 g=0;g<ng&&p+4<=end;g++){int layer=p[0],cls=p[1],np=p[2],mi=p[3];p+=4;if(p+(unsigned)np*4>end)break;if(layer==0&&mi!=255&&np>=2){struct RoadGeomRef cr;road_ref_fill(t,g,cls,mi,p,np,0,&cr);if(!road_ref_same(cur,&cr)&&!road_trace_visited(visited,nvis,&cr)){u32 d=road_join_d2(clat,clon,cr.slat,cr.slon);if(d<=ROAD_TRACE_JOIN_D2){int sc=road_cont_score(clat,clon,inlat,inlon,cr.s2lat,cr.s2lon,cur->cls==cr.cls,d);if(sc>=0){if(sc>best){second=best;best=sc;br=cr;benter=0;}else if(sc>second)second=sc;}}d=road_join_d2(clat,clon,cr.elat,cr.elon);if(d<=ROAD_TRACE_JOIN_D2){int sc=road_cont_score(clat,clon,inlat,inlon,cr.e2lat,cr.e2lon,cur->cls==cr.cls,d);if(sc>=0){if(sc>best){second=best;best=sc;br=cr;benter=1;}else if(sc>second)second=sc;}}}}p+=(unsigned)np*4;}}
  if((strict&&(best<875||second>=0||br.cls!=cur->cls))||best<0||(second>=0&&best-second<ROAD_TRACE_AMBIG))return 0;*out=br;if(enter_side)*enter_side=benter;return 1;}
static int road_trace_dir(const struct RoadGeomRef*start,int side,char*out,unsigned cap,u32*found_m){u32 used=road_initial_side_m(start,side);if(used>ROAD_TRACE_MAX_M)return 0;struct RoadGeomRef cur=*start,visited[ROAD_TRACE_MAX_STEPS+1];int nvis=0;visited[nvis++]=cur;int exit_side=side;for(int step=0;step<ROAD_TRACE_MAX_STEPS&&used<=ROAD_TRACE_MAX_M;step++){struct RoadGeomRef nx;int enter=0;if(!road_trace_pick(&cur,exit_side,visited,nvis,&nx,&enter,0))return 0;struct Tile*t=get_tile(6,nx.tx,nx.ty);struct RoadCtx nr;memzero(&nr,sizeof(nr));if(t&&read_road_meta(t,nx.mi,&nr)&&nr.street[0]){copystr(out,cap,nr.street);if(found_m)*found_m=used;return 1;}u32 add=road_feature_length_m(&nx);if(!add||add==0xffffffffu||used+add>ROAD_TRACE_MAX_M)return 0;used+=add;cur=nx;if(nvis<ROAD_TRACE_MAX_STEPS+1)visited[nvis++]=cur;exit_side=enter?0:1;}return 0;}
static int road_trace_name(const struct RoadGeomRef*r,char*out,unsigned cap){char a[29],b[29];a[0]=b[0]=0;u32 am=0xffffffffu,bm=0xffffffffu;int ha=road_trace_dir(r,0,a,sizeof(a),&am),hb=road_trace_dir(r,1,b,sizeof(b),&bm);if(!ha&&!hb)return 0;if(ha&&hb&&!streq(a,b)){u32 dif=am>bm?am-bm:bm-am;if(dif<30u)return 0;}const char*s=ha&&(!hb||am<=bm)?a:b;copystr(out,cap,s);return out[0]!=0;}
static void scan_road_tile_mode(struct Tile*t,s32 plat,s32 plon,u32*best,struct RoadGeomRef*winner,int use_heading){if(!t||t->lvl!=6||t->len<8)return;const u8*p=t->data,*end=t->data+t->len;u16 ng=rd16(p);p+=8;int span=256,cq=coslat_q15(plat);for(u16 g=0;g<ng&&p+4<=end;g++){int layer=p[0],cls=p[1],np=p[2],mi=p[3];p+=4;if(p+(unsigned)np*4>end)return;if(layer==0&&mi!=255&&np>=2){int lx=rd16(p),ly=rd16(p+2);s32 alon=(s32)t->tx*span+map_tile_offset(lx,(u32)span),alat=(s32)t->ty*span+map_tile_offset(ly,(u32)span);s32 ax=lon_scale(alon-plon,cq),ay=alat-plat;const u8*q=p+4;for(int i=1;i<np;i++,q+=4){lx=rd16(q);ly=rd16(q+2);s32 blon=(s32)t->tx*span+map_tile_offset(lx,(u32)span),blat=(s32)t->ty*span+map_tile_offset(ly,(u32)span);s32 bx=lon_scale(blon-plon,cq),by=blat-plat;u32 d=seg_dist2(ax,ay,bx,by);if(use_heading&&gps.mph10>=20){int k=((shown_course()+5)/10)%36;int hx=SIN36[k],hy=COS36[k];s32 vx=bx-ax,vy=by-ay;u32 norm=(u32)(iabs32(vx)+iabs32(vy));if(norm){s32 dp=vx*hx+vy*hy;u32 ad=(u32)(dp<0?-dp:dp);u32 lo=norm*12000u,mid=norm*22000u;if(ad<lo)d+=900;else if(ad<mid)d+=225;}}if(d<*best){*best=d;road_ref_fill(t,g,cls,mi,p,np,i-1,winner);}ax=bx;ay=by;}}p+=(unsigned)np*4;}}
static void scan_road_tile(struct Tile*t,s32 plat,s32 plon,u32*best,struct RoadGeomRef*winner){scan_road_tile_mode(t,plat,plon,best,winner,1);}
static void roadname_cache_set(const char*s,const struct RoadGeomRef*r){if(!r||!r->valid){roadname_cache.key_valid=roadname_cache.name_valid=0;return;}roadname_cache.key_valid=1;roadname_cache.last=*r;roadname_cache.name_valid=s&&s[0]?1:0;roadname_cache.name[0]=0;if(roadname_cache.name_valid)copystr(roadname_cache.name,sizeof(roadname_cache.name),s);}
static void road_direction_select(struct Tile*t,const struct RoadGeomRef*r){int n=0;const u8*p=road_feature_points(t,r->gi,0,0,&n);if(!p||r->seg<0||r->seg+1>=n)return;s32 la,lo,lb,lob;road_raw_point(t,p+r->seg*4,&la,&lo);road_raw_point(t,p+(r->seg+1)*4,&lb,&lob);int k=((shown_course()+5)/10)%36;long long dot=(long long)lon_scale(lob-lo,coslat_q15(gps.lat))*SIN36[k]+(long long)(lb-la)*COS36[k];if(gps.mph10<30){if(roadctx.speed!=roadctx.reverse_speed||roadctx.speed_flags!=roadctx.reverse_flags){roadctx.speed=0;roadctx.speed_flags=0;}}else if(dot<0){roadctx.speed=roadctx.reverse_speed;roadctx.speed_flags=roadctx.reverse_flags;}}
static void road_estimate_missing(const struct RoadGeomRef*r);
static void update_road_context(void){speed_match.valid=0;if(!gps_display_fix()){roadctx_slow_age=0;return;}s32 plat=gps.fix?gps.lat:car_lat(),plon=gps.fix?gps.lon:car_lon();int moved=roadctx_position_changed(plat,plon);if(gps.mph10<20&&roadctx.valid&&!moved){if(++roadctx_slow_age<3)return;}roadctx_slow_age=0;roadctx.valid=0;roadctx.speed=0;roadctx.speed_flags=0;roadctx.cls=0;roadctx.street[0]=0;if(!mapok||mh.maxlvl<6)return;int tx=tile_div(plon,6),ty=tile_div(plat,6);u32 best=2500;struct RoadGeomRef winner;memzero(&winner,sizeof(winner));for(int y=ty-1;y<=ty+1;y++)for(int x=tx-1;x<=tx+1;x++)scan_road_tile(get_tile(6,x,y),plat,plon,&best,&winner);if(winner.valid){roadctx.cls=winner.cls;struct Tile*t=get_tile(6,winner.tx,winner.ty);if(t&&read_road_meta(t,winner.mi,&roadctx)){road_estimate_missing(&winner);t=get_tile(6,winner.tx,winner.ty);if(t)road_direction_select(t,&winner);if(best<=64)speed_match=winner;if(roadctx.street[0])roadname_cache_set(roadctx.street,&winner);else if(roadname_cache.key_valid&&road_ref_same(&roadname_cache.last,&winner)){if(roadname_cache.name_valid)copystr(roadctx.street,sizeof(roadctx.street),roadname_cache.name);}else if(roadname_cache.key_valid&&roadname_cache.name_valid&&road_refs_continuous(&roadname_cache.last,&winner)){copystr(roadctx.street,sizeof(roadctx.street),roadname_cache.name);roadname_cache.last=winner;}else{char traced[113];traced[0]=0;if(road_trace_name(&winner,traced,sizeof(traced))){copystr(roadctx.street,sizeof(roadctx.street),traced);roadname_cache_set(traced,&winner);}else roadname_cache_set(0,&winner);}}}roadctx_lat=plat;roadctx_lon=plon;roadctx_pos_valid=1;}

#include "global_regions.h"
#include "speed_estimates.h"
static int display_imperial(void){if(pref.units)return pref.units==2;if(region_iso[0])return (region_flags&1)!=0;if(roadctx.valid&&roadctx.speed&&(roadctx.speed_flags&2))return 1;return (region_flags&1)!=0;}
static int display_speed(void){return display_imperial()?(gps.mph10+5)/10:(gps.mph10*160934+500000)/1000000;}

/* CPR2 v5 turn-aware compact contraction-hierarchy runtime.
 * Physical road geometry stays compact. Only OSM turn-restricted junctions
 * gain arrival-context routing states, so CH shortcuts cannot encode an
 * illegal OSM no/only turn manoeuvre. */
struct CprHeader {char magic[4];u16 ver,flags;u32 nodes,phys_nodes,base_edges,route_edges,tiles,tile_refs,ch_arcs,upf_count,upr_count,geom_points,src_refs,tile_off,tref_off,node_off,edge_off,base_off,src_off,arc_off,upf_off,upr_off,geom_off;s32 minlat,minlon,maxlat,maxlon;};
struct CprTile {s32 tx,ty;u32 first,count;};
struct CprNode {s32 lat,lon;u32 first_edge;u16 edge_count,flags;u32 phys,rank,comp,upf_first;u16 upf_count,upr_count;u32 upr_first;};
struct CprBase {u32 cost,geom_first,src_first,to_state;u16 geom_count,src_count;u8 cls,flags;u16 pad;};
struct CprArc {u32 from,to,cost,left,right;u8 cls,flags;u16 pad;};
struct CprPoint {s32 lat,lon;};
/* QAD7 rank-ordered node blocks and direct successor offsets. */
struct QAdj7QueryHeader {char magic[4];u16 ver,entry_size;u32 nodes,ch_arcs,upf_count,upr_count,route_edges,route_bytes,index_off,index_bytes,data_off,data_bytes,rmeta_off,rmeta_bytes,flags,reserved;};
/* QAD7 combines geometry and arithmetic metadata in a packet stream. */
struct QRec7 {u32 from,cost,left,right_geom,to_flags,geom_first,geom_info,packet_off;};
struct QAdj7Header {struct QAdj7QueryHeader q;u32 packet_off,packet_bytes,packet_points,packet_entry_size;};
struct QAdj7Entry {u32 other,cost,arc,next_off;};
#define QAD_RECON_META 2u
#define QAD_LOCAL_ARC_IDS 4u
#define QAD_DIRECT_INDEX 8u
#define QAD_RANK_ORDER 16u
#define QAD7_PACKET_GEOM 64u
#define QAD7_POINT_SIZE 20u
#define CPR_ARC_SHORTCUT 1u
#define CPR_ARC_GEOM_REVERSED 2u
#define CPR_HDR_AVOID_FLAGS 4u
#define CPR_ARC_HAS_MWAY 8u
#define CPR_ARC_HAS_TOLL 16u
#define CPR_ARC_HAS_FERRY 32u
#define CPR_ARC_AVOID_MASK 56u
static u8 route_query_avoid_mask=0u;
static int route_query_avoid_soft=0;
static u8 pref_avoid_mask(void){
 return (u8)((pref.avoid_motorways?CPR_ARC_HAS_MWAY:0u)|(pref.avoid_tolls?CPR_ARC_HAS_TOLL:0u)|(pref.avoid_ferries?CPR_ARC_HAS_FERRY:0u));
}
struct TripState;
struct HudBox;
struct HudCard;
static int ch_use_qadj7(void);
static int rp_active,rp_armed,rp_mode,rp_itinerary_edit;
static void rp_enter(u32 now);
static void rp_open_hub(u32 now);
static void rp_open_itinerary(int selected,u32 now);
static void rp_open_parking(u32 now);
static void rp_open_stop(u32 now);
static void rp_exit_to_driving(u32 now);
static void rp_fold_drawers_for_menu(u32 now);
static void rp_on_sheet_closed(int submitted,int action,int focus_leg,u32 now);
static void rp_route_ready(u32 now);
static void rp_draw_routes(int z);
static int rp_atlas_tail_points(const s32**out_lat,const s32**out_lon,s32 start_lat,s32 start_lon);
static void rp_draw_map_pins(int z);
static void rp_prepare(u32 now);
static void rp_draw_overlay(u32 now);
static int rp_key(int code,u32 now);
static void rp_service(u32 now);
static void rp_request_manual(u32 now);
static void rp_leave_manual(u32 now,int failed);
static void rp_close(void);
static void rp_arm(int reason,int from_phone);
static int rp_overlay_animating(u32 now);
static int render_camera_follow_blocked(u32 now);
#ifdef HOST_TEST
static void rp_settle_for_capture(u32 now);
#endif
enum { TS_NONE=0, TS_SHUTDOWN=1, TS_STANDBY=2, TS_REVIEW=3 };
static int ts_active,ts_mode,ts_focus,ts_scan_paused;
static u32 ts_serial,ts_opened_ms;
static int ts_has_receipt(void);
static int ts_encode_tlv05(u8*out,int cap);
static int ts_open(int mode,u32 now);
static void ts_finalize_receipt(u32 now,int completed);
static int ts_key(int code,u32 now);
static int ts_service(u32 now,int onoff_active);
static void ts_draw(u32 now);
static int lw_valid(u32 now);
static u32 lw_age_minutes(u32 now);
static void lw_reset(void);
static void lw_dismiss_banner(void);
static int lw_temp_c(void);
enum {WX_TEMP_NONE,WX_TEMP_SENSOR,WX_TEMP_FORECAST};
static int forecast_ambient_temperature_at(u32 ms,int*out_dc);
static int forecast_local_condition_at(u32 ms);
static int forecast_local_display_condition_at(u32 ms);
static int native_hud_outlook(char*out,unsigned cap,u32 now);
static u8 lw_cond(void);
static u32 lw_adjust_eta_ds(u32 ds,u32 now);
/* Moon is a rendering variant only. Weather packets keep conditions 0..7. */
enum {LW_ICON_MOON=8};
static void lw_draw_glyph(int x,int y,u8 glyph,int alpha);
static void lw_draw_icon(int x,int y,u8 cond,int alpha);
static void lw_draw_icon_mono(int x,int y,u8 cond,u16 col,int alpha);
static u8 lw_banner_icon_cond(void);
static int lw_trigger_h2_banner(u8 cond,u8 haz_idx,const char*line,u32 now);
static u32 forecast_panel_serial(void);
static int forecast_arrival_at(u32 ms,s32 lat,s32 lon,u32 eta_s,u8*out_cond,int*out_temp_dc);
static int lg_open(void);
static void lg_close(void);
static void lg_hud_refresh(void);
static void lg_hud_prepare(u32 now);
static int lg_hud_animating(u32 now);
static void lg_hud_reset(void);
static void lg_hud_settle(u32 now);
static void lg_draw_hud(u32 now);
static int lg_signboard_prepare(u32 now,struct HudCard*road,int max_w,int*out_w,int*out_h);
static void lg_signboard_reset_hold(void);
static void lg_draw_signboard_glass(struct HudBox b,const struct HudCard*c);
static void lg_draw_signboard_content(struct HudBox b,const struct HudCard*c,int shift);
static void lw_dismiss_banner(void);
static int lw_banner_active(u32 now);
static void lw_apply(u32 packed_a,s32 temp_c,u32 ttl_min,const char*summary,u32 now);
static u32 route_data_generation; /* identity for tentative traversal diagnostics */
static struct CprHeader rh;static struct QAdj7QueryHeader qh7_query;static struct QAdj7Header qh7;static int routefd=-1,qadjfd=-1,routeok=0,qadjok=0,qadjmode=0;
static u8*qadj_map=0;static u32 qadj_map_bytes=0;static int qadj_map_ok=0;
static u8*route_geom_map=0;static u32 route_geom_map_bytes=0,route_geom_map_delta=0,route_geom_map_fileoff=0;static int route_geom_map_ok=0;
/* Routing performs scattered reads from a ~GB-scale CPR2 file.
 * Larger contiguous caches trade only 256 KiB of static RAM for substantially
 * fewer SD-card seeks while CH is active. */
/* Profiling showed the 8 KiB node window was
 * almost never reused (16 hits / 3114 misses), while one global 8 KiB arc
 * window thrashed badly during bidirectional CH (about 60% hits).  Keep the
 * proven 8 KiB windows for base/ref/geometry, read nodes exactly, and retain
 * several small arc pages simultaneously.  No route.cpr format change. */
#define CPR_BASE_CACHE 8192
#define CPR_REF_CACHE 8192
#define CPR_GEOM_PAGE 4096
#define CPR_GEOM_SLOTS 16
#define CPR_TILE_PAGE 4096
#define CPR_TILE_SLOTS 8
#define CPR_ARC_PAGE 2048
#define CPR_ARC_SLOTS 16
static u32 cpr_bcache_w[CPR_BASE_CACHE/4],cpr_rcache_w[4][CPR_REF_CACHE/4];
static u32 cpr_gcache_w[CPR_GEOM_SLOTS][CPR_GEOM_PAGE/4],cpr_tcache_w[CPR_TILE_SLOTS][CPR_TILE_PAGE/4];
static u32 cpr_acache_w[CPR_ARC_SLOTS][CPR_ARC_PAGE/4];
static u32 cpr_bcache_first=0,cpr_bcache_count=0,cpr_rcache_first[4]={0,0,0,0},cpr_rcache_count[4]={0,0,0,0};
static u32 cpr_gcache_first[CPR_GEOM_SLOTS]={0},cpr_gcache_count[CPR_GEOM_SLOTS]={0},cpr_gcache_stamp[CPR_GEOM_SLOTS]={0},cpr_gcache_tick=1;
static u32 cpr_tcache_first[CPR_TILE_SLOTS]={0},cpr_tcache_count[CPR_TILE_SLOTS]={0},cpr_tcache_stamp[CPR_TILE_SLOTS]={0},cpr_tcache_tick=1;
static u32 cpr_acache_first[CPR_ARC_SLOTS]={0},cpr_acache_count[CPR_ARC_SLOTS]={0},cpr_acache_stamp[CPR_ARC_SLOTS]={0},cpr_acache_tick=1;
/* profiling: debug-gated counters only. No per-read logging and no
 * extra clock syscall in the CPR hot path. One route produces compact summary
 * lines in state.log, allowing cache/I/O tuning from measurements rather than
 * assumptions. */
static int route_prof_on=0;
static u32 route_prof_n_hit=0,route_prof_n_miss=0,route_prof_n_bytes=0;
static u32 route_prof_b_hit=0,route_prof_b_miss=0,route_prof_b_bytes=0;
static u32 route_prof_a_hit=0,route_prof_a_miss=0,route_prof_a_bytes=0;
static u32 route_prof_g_hit=0,route_prof_g_miss=0,route_prof_g_bytes=0;
static u32 route_prof_r_hit[4]={0,0,0,0},route_prof_r_miss[4]={0,0,0,0},route_prof_r_bytes[4]={0,0,0,0};
static u32 route_prof_tile_reads=0,route_prof_tile_bytes=0,route_prof_relax=0;
static u32 route_prof_qadj_reads=0,route_prof_qadj_bytes=0,route_prof_qidx_bytes=0,route_prof_strong_stop=0,route_prof_geom_reuse_arcs=0,route_prof_geom_reuse_pts=0;
static u32 route_prof_qrec_hit=0,route_prof_qrec_miss=0,route_prof_qrec_bytes=0;
static u32 route_prof_stall=0,route_prof_qmap_access=0,route_prof_gmap_access=0;
static u32 route_prof_div_fallback=0,route_prof_mfast=0,route_prof_packet_pts=0;
static u32 route_prof_build_phase_steps[16]={0};
static u32 route_prof_start_ms=0,route_prof_query_ms=0,route_prof_build_ms=0,route_prof_cpu_ms=0,route_prof_slice_ms=0;
static u32 route_prof_pre_io=0,route_prof_build_io=0;
#define RPROF_INC(x) do{if(route_prof_on)(x)++;}while(0)
#define RPROF_ADD(x,v) do{if(route_prof_on)(x)+=(u32)(v);}while(0)
static u32 route_prof_io_bytes(void){u32 n=route_prof_n_bytes+route_prof_b_bytes+route_prof_a_bytes+route_prof_g_bytes+route_prof_tile_bytes+route_prof_qadj_bytes+route_prof_qidx_bytes+route_prof_qrec_bytes;for(int i=0;i<4;i++)n+=route_prof_r_bytes[i];return n;}
static void route_prof_reset(void){route_prof_on=pref.debug?1:0;route_prof_n_hit=route_prof_n_miss=route_prof_n_bytes=0;route_prof_b_hit=route_prof_b_miss=route_prof_b_bytes=0;route_prof_a_hit=route_prof_a_miss=route_prof_a_bytes=0;route_prof_g_hit=route_prof_g_miss=route_prof_g_bytes=0;for(int i=0;i<4;i++)route_prof_r_hit[i]=route_prof_r_miss[i]=route_prof_r_bytes[i]=0;route_prof_tile_reads=route_prof_tile_bytes=route_prof_relax=0;route_prof_qadj_reads=route_prof_qadj_bytes=route_prof_qidx_bytes=route_prof_strong_stop=route_prof_geom_reuse_arcs=route_prof_geom_reuse_pts=0;route_prof_qrec_hit=route_prof_qrec_miss=route_prof_qrec_bytes=0;route_prof_stall=route_prof_qmap_access=route_prof_gmap_access=0;route_prof_div_fallback=route_prof_mfast=route_prof_packet_pts=0;memzero(route_prof_build_phase_steps,sizeof(route_prof_build_phase_steps));route_prof_query_ms=route_prof_build_ms=route_prof_cpu_ms=route_prof_slice_ms=0;route_prof_pre_io=route_prof_build_io=0;route_prof_start_ms=route_prof_on?s_now_ms():0;}
static void qadj_reset_caches(void);
static void qadj_unmap(void){qadj_reset_caches();if(qadj_map){s_munmap(qadj_map,qadj_map_bytes);qadj_map=0;}qadj_map_bytes=0;qadj_map_ok=0;}
static int qadj_try_map(u32 bytes){qadj_unmap();if(!bytes)return 0;void*p=s_mmap2(0,bytes,PROT_READ_,MAP_PRIVATE_,qadjfd,0);if(!p)return 0;qadj_map=(u8*)p;qadj_map_bytes=bytes;qadj_map_ok=1;return 1;}
static void route_geom_unmap(void){if(route_geom_map){s_munmap(route_geom_map,route_geom_map_bytes);route_geom_map=0;}route_geom_map_bytes=route_geom_map_delta=route_geom_map_fileoff=0;route_geom_map_ok=0;}
static int route_geom_try_map(void){route_geom_unmap();if(routefd<0||!rh.geom_points)return 0;u32 page=rh.geom_off&~4095u,delta=rh.geom_off-page;u32 gb=rh.geom_points*(u32)sizeof(struct CprPoint);if(gb/sizeof(struct CprPoint)!=rh.geom_points||delta>0xffffffffu-gb)return 0;u32 len=delta+gb;void*p=s_mmap2(0,len,PROT_READ_,MAP_PRIVATE_,routefd,page>>12);if(!p)return 0;route_geom_map=(u8*)p;route_geom_map_bytes=len;route_geom_map_delta=delta;route_geom_map_fileoff=page;route_geom_map_ok=1;return 1;}
static void load_qadj_data(void){
  qadjok=0;qadjmode=0;memzero(&qh7_query,sizeof(qh7_query));memzero(&qh7,sizeof(qh7));
  qadj_unmap();if(qadjfd>=0){s_close(qadjfd);qadjfd=-1;}qadjfd=(int)s_open(atlas_ready?atlas_qadj_path:QADJ_PATH,O_RDONLY_,0);if(qadjfd<0)return;
  char m[4];if(s_read(qadjfd,m,4)!=4)goto bad;s_lseek(qadjfd,0,SEEK_SET_);long rb=s_lseek(routefd,0,SEEK_END_);if(rb<=0)goto bad;
  if(m[0]=='Q'&&m[1]=='A'&&m[2]=='D'&&m[3]=='7'){
    u32 need=QAD_RECON_META|QAD_LOCAL_ARC_IDS|QAD_DIRECT_INDEX|QAD_RANK_ORDER|QAD7_PACKET_GEOM;
    if(s_read(qadjfd,&qh7,sizeof(qh7))!=(long)sizeof(qh7))goto bad;
    if(qh7.q.ver!=7||qh7.q.entry_size!=sizeof(struct QAdj7Entry)||(qh7.q.flags&need)!=need||qh7.q.nodes!=rh.nodes||qh7.q.ch_arcs!=rh.ch_arcs||qh7.q.upf_count!=rh.upf_count||qh7.q.upr_count!=rh.upr_count||qh7.q.route_edges!=rh.route_edges||(u32)rb!=qh7.q.route_bytes)goto bad;
    if(qh7.q.index_off!=sizeof(struct QAdj7Header)||qh7.q.index_bytes!=rh.nodes*4u||qh7.q.data_off!=qh7.q.index_off+qh7.q.index_bytes||qh7.q.rmeta_off!=qh7.q.data_off+qh7.q.data_bytes||qh7.q.rmeta_bytes!=rh.ch_arcs*(u32)sizeof(struct QRec7))goto bad;
    if(qh7.packet_off!=qh7.q.rmeta_off+qh7.q.rmeta_bytes||qh7.packet_entry_size!=QAD7_POINT_SIZE||qh7.packet_bytes!=qh7.packet_points*QAD7_POINT_SIZE)goto bad;
    long qb=s_lseek(qadjfd,0,SEEK_END_);if(qb<=0||(u32)qb!=qh7.packet_off+qh7.packet_bytes)goto bad;qh7_query=qh7.q;qadjmode=7;qadjok=1;qadj_try_map((u32)qb);return;
  }
bad:qadj_unmap();s_close(qadjfd);qadjfd=-1;qadjok=0;qadjmode=0;
}
static int load_route_data(void){route_data_generation++;lg_close();route_geom_unmap();qadj_unmap();if(qadjfd>=0){s_close(qadjfd);qadjfd=-1;}qadjok=0;qadjmode=0;routeok=0;if(routefd>=0)s_close(routefd);routefd=(int)s_open(atlas_ready?atlas_route_path:ROUTE_PATH,O_RDONLY_,0);if(routefd<0)return 0;if(s_read(routefd,&rh,sizeof(rh))!=(long)sizeof(rh)){s_close(routefd);routefd=-1;return 0;}if(rh.magic[0]!='C'||rh.magic[1]!='P'||rh.magic[2]!='R'||rh.magic[3]!='2'||rh.ver!=5||!rh.nodes||!rh.base_edges||!rh.ch_arcs||!rh.geom_points){s_close(routefd);routefd=-1;return 0;}routeok=1;cpr_bcache_count=0;cpr_acache_tick=cpr_gcache_tick=cpr_tcache_tick=1;for(int i=0;i<CPR_ARC_SLOTS;i++){cpr_acache_first[i]=0;cpr_acache_count[i]=0;cpr_acache_stamp[i]=0;}for(int i=0;i<CPR_GEOM_SLOTS;i++){cpr_gcache_first[i]=0;cpr_gcache_count[i]=0;cpr_gcache_stamp[i]=0;}for(int i=0;i<CPR_TILE_SLOTS;i++){cpr_tcache_first[i]=0;cpr_tcache_count[i]=0;cpr_tcache_stamp[i]=0;}for(int i=0;i<4;i++){cpr_rcache_first[i]=0;cpr_rcache_count[i]=0;}route_geom_try_map();load_qadj_data();lg_open();return 1;}
static int route_decode_tile(const u8*b,struct CprTile*out){out->tx=(s32)rd32u(b);out->ty=(s32)rd32u(b+4);u32 k=8;out->first=rd32u(b+k);out->count=rd32u(b+k+4);return 1;}
static int route_read_tile(u32 id,struct CprTile*out){if(!routeok||id>=rh.tiles||!out)return 0;u32 size=16;u32 per=CPR_TILE_PAGE/size,slot=CPR_TILE_SLOTS,old=0,oldst=0xffffffffu;for(u32 i=0;i<CPR_TILE_SLOTS;i++){if(cpr_tcache_count[i]&&id>=cpr_tcache_first[i]&&id<cpr_tcache_first[i]+cpr_tcache_count[i]){cpr_tcache_stamp[i]=++cpr_tcache_tick;return route_decode_tile((const u8*)cpr_tcache_w[i]+(id-cpr_tcache_first[i])*size,out);}if(!cpr_tcache_count[i]&&slot==CPR_TILE_SLOTS)slot=i;if(cpr_tcache_count[i]&&cpr_tcache_stamp[i]<oldst){oldst=cpr_tcache_stamp[i];old=i;}}if(slot==CPR_TILE_SLOTS)slot=old;u32 first=(id/per)*per,count=rh.tiles-first;if(count>per)count=per;s_lseek(routefd,(long)(rh.tile_off+first*size),SEEK_SET_);long n=s_read(routefd,cpr_tcache_w[slot],count*size);if(n<=0)return 0;RPROF_INC(route_prof_tile_reads);RPROF_ADD(route_prof_tile_bytes,n);cpr_tcache_first[slot]=first;cpr_tcache_count[slot]=(u32)n/size;cpr_tcache_stamp[slot]=++cpr_tcache_tick;return route_decode_tile((const u8*)cpr_tcache_w[slot]+(id-first)*size,out);}
static int route_find_tile(s32 tx,s32 ty,struct CprTile*out){u32 lo=0,hi=rh.tiles;while(lo<hi){u32 m=lo+(hi-lo)/2;struct CprTile t;if(!route_read_tile(m,&t))return 0;int c=tx<t.tx?-1:(tx>t.tx?1:(ty<t.ty?-1:(ty>t.ty?1:0)));if(!c){*out=t;return 1;}if(c<0)hi=m;else lo=m+1;}return 0;}
static int route_read_node(u32 id,struct CprNode*out){if(!routeok||id>=rh.nodes)return 0;RPROF_INC(route_prof_n_miss);s_lseek(routefd,(long)(rh.node_off+id*sizeof(struct CprNode)),SEEK_SET_);long n=s_read(routefd,out,sizeof(*out));if(n>0)RPROF_ADD(route_prof_n_bytes,n);return n==(long)sizeof(*out);}
static int route_read_base(u32 id,struct CprBase*out){if(!routeok||id>=rh.base_edges)return 0;u32 per=CPR_BASE_CACHE/(u32)sizeof(struct CprBase);if(!(id>=cpr_bcache_first&&id<cpr_bcache_first+cpr_bcache_count)){RPROF_INC(route_prof_b_miss);u32 first=(id/per)*per,count=rh.base_edges-first;if(count>per)count=per;s_lseek(routefd,(long)(rh.base_off+first*sizeof(struct CprBase)),SEEK_SET_);long n=s_read(routefd,cpr_bcache_w,count*sizeof(struct CprBase));if(n<=0)return 0;RPROF_ADD(route_prof_b_bytes,n);cpr_bcache_first=first;cpr_bcache_count=(u32)n/(u32)sizeof(struct CprBase);}else RPROF_INC(route_prof_b_hit);*out=((struct CprBase*)cpr_bcache_w)[id-cpr_bcache_first];return 1;}
static int route_read_arc(u32 id,struct CprArc*out){if(!routeok||id>=rh.ch_arcs)return 0;u32 per=CPR_ARC_PAGE/(u32)sizeof(struct CprArc),slot=CPR_ARC_SLOTS,oldest=0,oldstamp=0xffffffffu;for(u32 i=0;i<CPR_ARC_SLOTS;i++){if(cpr_acache_count[i]&&id>=cpr_acache_first[i]&&id<cpr_acache_first[i]+cpr_acache_count[i]){RPROF_INC(route_prof_a_hit);cpr_acache_stamp[i]=++cpr_acache_tick;*out=((struct CprArc*)cpr_acache_w[i])[id-cpr_acache_first[i]];return 1;}if(!cpr_acache_count[i]&&slot==CPR_ARC_SLOTS)slot=i;if(cpr_acache_count[i]&&cpr_acache_stamp[i]<oldstamp){oldstamp=cpr_acache_stamp[i];oldest=i;}}if(slot==CPR_ARC_SLOTS)slot=oldest;RPROF_INC(route_prof_a_miss);u32 first=(id/per)*per,count=rh.ch_arcs-first;if(count>per)count=per;s_lseek(routefd,(long)(rh.arc_off+first*sizeof(struct CprArc)),SEEK_SET_);long n=s_read(routefd,cpr_acache_w[slot],count*sizeof(struct CprArc));if(n<=0)return 0;RPROF_ADD(route_prof_a_bytes,n);cpr_acache_first[slot]=first;cpr_acache_count[slot]=(u32)n/(u32)sizeof(struct CprArc);cpr_acache_stamp[slot]=++cpr_acache_tick;*out=((struct CprArc*)cpr_acache_w[slot])[id-first];return 1;}
static int route_read_ref(int dir,u32 id,u32*out){u32 total=dir==3?rh.src_refs:(dir==2?rh.tile_refs:(dir?rh.upr_count:rh.upf_count)),off=dir==3?rh.src_off:(dir==2?rh.tref_off:(dir?rh.upr_off:rh.upf_off));if((unsigned)dir>=4u||id>=total)return 0;u32 per=CPR_REF_CACHE/4u;if(!(id>=cpr_rcache_first[dir]&&id<cpr_rcache_first[dir]+cpr_rcache_count[dir])){RPROF_INC(route_prof_r_miss[dir]);u32 first=(id/per)*per,count=total-first;if(count>per)count=per;s_lseek(routefd,(long)(off+first*4u),SEEK_SET_);long n=s_read(routefd,cpr_rcache_w[dir],count*4u);if(n<=0)return 0;RPROF_ADD(route_prof_r_bytes[dir],n);cpr_rcache_first[dir]=first;cpr_rcache_count[dir]=(u32)n/4u;}else RPROF_INC(route_prof_r_hit[dir]);*out=cpr_rcache_w[dir][id-cpr_rcache_first[dir]];return 1;}
static int route_read_upref(int dir,u32 id,u32*out){return route_read_ref(dir,id,out);}
#define QAD_INDEX_PAGE 4096u
#define QAD_INDEX_SLOTS 4u
#define QAD_BLOCK_BYTES 32768u
static u32 qadj7_buf_w[QAD_BLOCK_BYTES/4u];
static u32 qadj7_idx_w[QAD_INDEX_SLOTS][QAD_INDEX_PAGE/4u];static u32 qadj7_idx_first[QAD_INDEX_SLOTS]={0},qadj7_idx_count[QAD_INDEX_SLOTS]={0},qadj7_idx_stamp[QAD_INDEX_SLOTS]={0},qadj7_idx_tick=1;
/* Seed offsets belong to one regional file, including paged QAD7. */
static void qadj_reset_caches(void){memzero(qadj7_idx_count,sizeof(qadj7_idx_count));qadj7_idx_tick=1;}
static int qadj7_index_get(u32 node,u32*out){if(qadjmode!=7||!out||node>=rh.nodes)return 0;if(qadj_map_ok){u32 at=qh7_query.index_off+node*4u;if(at>qadj_map_bytes-4u)return 0;*out=rd32u(qadj_map+at);RPROF_INC(route_prof_qmap_access);return *out<qh7_query.data_bytes;}
 u32 per=QAD_INDEX_PAGE/4u,first=(node/per)*per,slot=QAD_INDEX_SLOTS,old=0,oldst=0xffffffffu;for(u32 i=0;i<QAD_INDEX_SLOTS;i++){if(qadj7_idx_count[i]&&node>=qadj7_idx_first[i]&&node<qadj7_idx_first[i]+qadj7_idx_count[i]){qadj7_idx_stamp[i]=++qadj7_idx_tick;*out=qadj7_idx_w[i][node-qadj7_idx_first[i]];return *out<qh7_query.data_bytes;}if(!qadj7_idx_count[i]&&slot==QAD_INDEX_SLOTS)slot=i;if(qadj7_idx_count[i]&&qadj7_idx_stamp[i]<oldst){oldst=qadj7_idx_stamp[i];old=i;}}if(slot==QAD_INDEX_SLOTS)slot=old;u32 count=rh.nodes-first;if(count>per)count=per;s_lseek(qadjfd,(long)(qh7_query.index_off+first*4u),SEEK_SET_);long n=s_read(qadjfd,qadj7_idx_w[slot],count*4u);if(n!=(long)(count*4u))return 0;RPROF_ADD(route_prof_qidx_bytes,n);qadj7_idx_first[slot]=first;qadj7_idx_count[slot]=count;qadj7_idx_stamp[slot]=++qadj7_idx_tick;*out=qadj7_idx_w[slot][node-first];return *out<qh7_query.data_bytes;}
static int qadj7_read_block_off(u32 off,u16*fc,u16*rc,struct QAdj7Entry**f,struct QAdj7Entry**r){if(qadjmode!=7||off>=qh7_query.data_bytes||!fc||!rc||!f||!r)return 0;u8*p=0;if(qadj_map_ok){u32 at=qh7_query.data_off+off;if(at>qadj_map_bytes-4u)return 0;p=qadj_map+at;RPROF_INC(route_prof_qmap_access);}else{u8 h[4];s_lseek(qadjfd,(long)(qh7_query.data_off+off),SEEK_SET_);long n=s_read(qadjfd,h,4);if(n!=4)return 0;*fc=rd16(h);*rc=rd16(h+2);u32 bytes=4u+((u32)*fc+(u32)*rc)*(u32)sizeof(struct QAdj7Entry);if(bytes>QAD_BLOCK_BYTES||bytes>qh7_query.data_bytes-off)return 0;s_lseek(qadjfd,(long)(qh7_query.data_off+off),SEEK_SET_);n=s_read(qadjfd,qadj7_buf_w,bytes);if(n!=(long)bytes)return 0;RPROF_INC(route_prof_qadj_reads);RPROF_ADD(route_prof_qadj_bytes,n);p=(u8*)qadj7_buf_w;}
 *fc=rd16(p);*rc=rd16(p+2);u32 bytes=4u+((u32)*fc+(u32)*rc)*(u32)sizeof(struct QAdj7Entry);if(bytes>QAD_BLOCK_BYTES||bytes>qh7_query.data_bytes-off)return 0;*f=(struct QAdj7Entry*)(p+4);*r=*f+*fc;return 1;}
static int qadj7_read_qrec(u32 id,struct QRec7*out){if(qadjmode!=7||!out||id>=rh.ch_arcs)return 0;u32 at=qh7.q.rmeta_off+id*(u32)sizeof(struct QRec7);if(qadj_map_ok){if(at>qadj_map_bytes-(u32)sizeof(struct QRec7))return 0;const u8*p=qadj_map+at;out->from=rd32u(p);out->cost=rd32u(p+4);out->left=rd32u(p+8);out->right_geom=rd32u(p+12);out->to_flags=rd32u(p+16);out->geom_first=rd32u(p+20);out->geom_info=rd32u(p+24);out->packet_off=rd32u(p+28);RPROF_INC(route_prof_qrec_hit);RPROF_INC(route_prof_qmap_access);return 1;}s_lseek(qadjfd,(long)at,SEEK_SET_);long n=s_read(qadjfd,out,sizeof(*out));if(n!=(long)sizeof(*out))return 0;RPROF_INC(route_prof_qrec_miss);RPROF_ADD(route_prof_qrec_bytes,n);return 1;}
static u32 qrec7_to(const struct QRec7*q){return q->to_flags&0x00ffffffu;}static u8 qrec7_flags(const struct QRec7*q){return(u8)(q->to_flags>>24);}static u16 qrec7_geom_count(const struct QRec7*q){return(u16)(q->geom_info&0xffffu);}static u8 qrec7_base_flags(const struct QRec7*q){return(u8)((q->geom_info>>16)&0xffu);}static u8 qrec7_base_cls(const struct QRec7*q){return(u8)(q->geom_info>>24);}
static int qadj7_packet_point(const struct QRec7*q,u32 raw,struct CprPoint*out,u32*qf,u32*qr,u16*mf,u16*mr){if(qadjmode!=7||!q||!out||!qf||!qr||!mf||!mr)return 0;u32 gc=qrec7_geom_count(q);if(raw>=gc||q->packet_off==0xffffffffu)return 0;u32 rel=q->packet_off+raw*QAD7_POINT_SIZE;if(rel>qh7.packet_bytes-QAD7_POINT_SIZE)return 0;u32 at=qh7.packet_off+rel;u8 tmp[QAD7_POINT_SIZE];const u8*p=0;if(qadj_map_ok){if(at>qadj_map_bytes-QAD7_POINT_SIZE)return 0;p=qadj_map+at;RPROF_INC(route_prof_qmap_access);}else{s_lseek(qadjfd,(long)at,SEEK_SET_);long n=s_read(qadjfd,tmp,QAD7_POINT_SIZE);if(n!=(long)QAD7_POINT_SIZE)return 0;p=tmp;RPROF_INC(route_prof_qadj_reads);RPROF_ADD(route_prof_qadj_bytes,QAD7_POINT_SIZE);}out->lat=(s32)rd32u(p);out->lon=(s32)rd32u(p+4);u16 fl=rd16(p+16);*qf=(fl&1u)?65536u:(u32)rd16(p+8);*qr=(fl&2u)?65536u:(u32)rd16(p+10);*mf=rd16(p+12);*mr=rd16(p+14);RPROF_INC(route_prof_packet_pts);return 1;}
static int route_read_srcref(u32 id,u32*out){return route_read_ref(3,id,out);}
/* Optional v5 flag2 extension; read lossless OSM way IDs without changing
 * BASE records or allocating an identity table in device RAM. */
static int route_read_way(u32 base,u32*lo,u32*hi){if(!routeok||!(rh.flags&2)||base>=rh.base_edges)return 0;u32 at=rh.geom_off+rh.geom_points*8u+base*8u;u8 b[8];if(at>0x7ffffff7u||s_lseek(routefd,(long)at,SEEK_SET_)<0||s_read(routefd,b,8)!=8)return 0;*lo=rd32u(b);*hi=rd32u(b+4);return 1;}
static int route_read_point(u32 id,struct CprPoint*out){if(!routeok||id>=rh.geom_points||!out)return 0;if(route_geom_map_ok){u32 at=route_geom_map_delta+id*(u32)sizeof(struct CprPoint);if(at>route_geom_map_bytes-(u32)sizeof(struct CprPoint))return 0;const u8*p=route_geom_map+at;out->lat=(s32)rd32u(p);out->lon=(s32)rd32u(p+4);RPROF_INC(route_prof_gmap_access);return 1;}u32 per=CPR_GEOM_PAGE/(u32)sizeof(struct CprPoint),slot=CPR_GEOM_SLOTS,old=0,oldst=0xffffffffu;for(u32 i=0;i<CPR_GEOM_SLOTS;i++){if(cpr_gcache_count[i]&&id>=cpr_gcache_first[i]&&id<cpr_gcache_first[i]+cpr_gcache_count[i]){RPROF_INC(route_prof_g_hit);cpr_gcache_stamp[i]=++cpr_gcache_tick;*out=((struct CprPoint*)cpr_gcache_w[i])[id-cpr_gcache_first[i]];return 1;}if(!cpr_gcache_count[i]&&slot==CPR_GEOM_SLOTS)slot=i;if(cpr_gcache_count[i]&&cpr_gcache_stamp[i]<oldst){oldst=cpr_gcache_stamp[i];old=i;}}if(slot==CPR_GEOM_SLOTS)slot=old;RPROF_INC(route_prof_g_miss);u32 first=(id/per)*per,count=rh.geom_points-first;if(count>per)count=per;s_lseek(routefd,(long)(rh.geom_off+first*sizeof(struct CprPoint)),SEEK_SET_);long n=s_read(routefd,cpr_gcache_w[slot],count*sizeof(struct CprPoint));if(n<=0)return 0;RPROF_ADD(route_prof_g_bytes,n);cpr_gcache_first[slot]=first;cpr_gcache_count[slot]=(u32)n/(u32)sizeof(struct CprPoint);cpr_gcache_stamp[slot]=++cpr_gcache_tick;*out=((struct CprPoint*)cpr_gcache_w[slot])[id-first];return 1;}
static int route_base_point(const struct CprBase*a,u32 pos,struct CprPoint*out){if(!a||!a->geom_count||pos>=a->geom_count)return 0;u32 raw=(a->flags&CPR_ARC_GEOM_REVERSED)?(a->geom_count-1u-pos):pos;return route_read_point(a->geom_first+raw,out);}
#define ROUTE_SNAP_D2 22500u
#define ROUTE_DEST_SNAP_D2 160000u
#define ROUTE_DEST_CAND_MAX 12
/* exact edge snapping.  CPR2 v5 still stores compact topology, but a
 * snap now retains the exact projected position inside a geometry segment.
 * frac_q16 is 0..65536 along geom_seg -> geom_seg+1 in logical arc order.
 * along_u/total_u are metric-proportional polyline units used for exact
 * partial-edge cost and for distributing ETA cost along compressed geometry. */
struct RouteSnapCandidate {u32 node,arc,d2,score,extra,geom_seg,frac_q16,along_u,total_u;s32 snap_lat,snap_lon;};
/* snapping is geometric first.  Road class must not pull a POI off
 * the physically nearest residential/service access road onto a farther
 * major road.  Access legality is already encoded by which base arcs exist;
 * connectivity is checked separately before a CH query begins. */
static u32 route_snap_class_penalty_base(const struct CprBase*a){(void)a;return 0u;}
static u32 route_ratio_q16(u32 num,u32 den){if(!den||!num)return 0;if(num>=den)return 65536u;while(den>65535u){den=(den+1u)>>1;num=(num+1u)>>1;if(num>=den)return 65536u;}return udiv32(num<<16,den);}
static u32 route_mul_q16(u32 v,u32 q){if(q>=65536u)return v;u32 hi=v>>16,lo=v&65535u;return hi*q+((lo*q+32768u)>>16);}
static s32 route_lerp_q16(s32 a,s32 b,u32 q){if(!q)return a;if(q>=65536u)return b;s32 d=b-a;u32 ad=(u32)(d<0?-d:d),hi=ad>>16,lo=ad&65535u;u32 z=hi*q+((lo*q+32768u)>>16);return d<0?a-(s32)z:a+(s32)z;}
static u32 route_geom_seg_units(const struct CprPoint*a,const struct CprPoint*b){int cq=coslat_q15((a->lat+b->lat)/2);u32 dx=(u32)iabs32(lon_scale(b->lon-a->lon,cq)),dy=(u32)iabs32(b->lat-a->lat);u32 hi=dx>dy?dx:dy,lo=dx>dy?dy:dx;return hi+((lo*3u)>>3);}
static u32 route_project_q16(s32 ax,s32 ay,s32 bx,s32 by,u32*outd){s32 vx=bx-ax,vy=by-ay;s32 dot=-(ax*vx+ay*vy);u32 len2=(u32)(vx*vx+vy*vy),q=0;if(!len2){if(outd)*outd=square_distance(ax,ay);return 0;}if(dot<=0)q=0;else if((u32)dot>=len2)q=65536u;else q=route_ratio_q16((u32)dot,len2);s32 qx=ax+route_lerp_q16(0,vx,q),qy=ay+route_lerp_q16(0,vy,q);if(outd)*outd=(u32)(qx*qx+qy*qy);return q;}
static int route_base_nearest(const struct CprBase*a,s32 lat,s32 lon,struct RouteSnapCandidate*out){if(!a||!out||a->geom_count<2)return 0;int cq=coslat_q15(lat);u32 best=0xffffffffu,bseg=0,bfrac=0,bprefix=0,bseg_u=0,total=0;struct CprPoint p0,p1,bp0,bp1;if(!route_base_point(a,0,&p0))return 0;for(u32 i=1;i<a->geom_count;i++){if(!route_base_point(a,i,&p1))return 0;s32 ax=lon_scale(p0.lon-lon,cq),ay=p0.lat-lat,bx=lon_scale(p1.lon-lon,cq),by=p1.lat-lat;u32 d=0,q=route_project_q16(ax,ay,bx,by,&d),su=route_geom_seg_units(&p0,&p1);if(d<best){best=d;bseg=i-1u;bfrac=q;bprefix=total;bseg_u=su;bp0=p0;bp1=p1;}total=total>0xffffffffu-su?0xffffffffu:total+su;p0=p1;}if(best==0xffffffffu)return 0;u32 within=route_mul_q16(bseg_u,bfrac),along=bprefix>0xffffffffu-within?0xffffffffu:bprefix+within;if(along>total)along=total;out->d2=best;out->geom_seg=bseg;out->frac_q16=bfrac;out->along_u=along;out->total_u=total;out->snap_lat=route_lerp_q16(bp0.lat,bp1.lat,bfrac);out->snap_lon=route_lerp_q16(bp0.lon,bp1.lon,bfrac);return 1;}
static void route_candidate_insert(struct RouteSnapCandidate*out,int cap,int*count,const struct RouteSnapCandidate*c){
    /* The same base arc can be referenced by several spatial tiles, so
     * deduplicate that exact arc.  Do NOT deduplicate by topology node: two
     * different roads can share a junction and are distinct snap choices. */
    int old=-1;for(int i=0;i<*count;i++)if(out[i].arc==c->arc){old=i;break;}
    if(old>=0){if(out[old].score<c->score||(out[old].score==c->score&&out[old].d2<=c->d2))return;for(int i=old;i+1<*count;i++)out[i]=out[i+1];(*count)--;}
    int pos=*count;for(int i=0;i<*count;i++)if(c->score<out[i].score||(c->score==out[i].score&&c->d2<out[i].d2)){pos=i;break;}
    if(pos>=cap)return;int n=*count;if(n<cap)n++;for(int i=n-1;i>pos;i--)out[i]=out[i-1];out[pos]=*c;*count=n;
}
static u32 route_cost_for_units(u32 cost,u32 units,u32 total){return route_mul_q16(cost,route_ratio_q16(units,total));}
static int route_snap_candidates(s32 lat,s32 lon,u32 maxd2,int tile_rad,int dest_mode,struct RouteSnapCandidate*out,int cap){
    if(!routeok||!out||cap<1||lat<rh.minlat-500||lat>rh.maxlat+500||lon<rh.minlon-500||lon>rh.maxlon+500)return 0;
    int tx=tile_div(lon,6),ty=tile_div(lat,6),count=0;u32 nearest_d=0xffffffffu,nearest_arc=0xffffffffu;int have=0;
    for(int y=ty-tile_rad;y<=ty+tile_rad;y++)for(int x=tx-tile_rad;x<=tx+tile_rad;x++){
        struct CprTile t;if(!route_find_tile(x,y,&t))continue;
        for(u32 j=0;j<t.count;j++){
            u32 aid;if(!route_read_ref(2,t.first+j,&aid)||aid>=rh.base_edges)continue;
            struct CprBase a;if(!route_read_base(aid,&a))continue;
            struct RouteSnapCandidate c;memzero(&c,sizeof(c));if(!route_base_nearest(&a,lat,lon,&c)||c.d2>=maxd2)continue;
            c.node=a.to_state;c.arc=aid;c.score=c.d2+route_snap_class_penalty_base(&a);
            u32 units=dest_mode?c.along_u:(c.total_u>c.along_u?c.total_u-c.along_u:0);c.extra=route_cost_for_units(a.cost,units,c.total_u);
            if(c.d2<nearest_d){nearest_d=c.d2;nearest_arc=aid;have=1;}route_candidate_insert(out,cap,&count,&c);
        }
    }
    if(!have)return 0;int at=-1;for(int i=0;i<count;i++)if(out[i].arc==nearest_arc&&out[i].d2==nearest_d){at=i;break;}if(at>0){struct RouteSnapCandidate c=out[at];for(int i=at;i>0;i--)out[i]=out[i-1];out[0]=c;}return count;
}
static int route_find_twin_arc(const struct RouteSnapCandidate*primary,const struct RouteSnapCandidate*cands,int count,struct RouteSnapCandidate*out){
    if(!primary||primary->arc==0xffffffffu||!cands||count<2||!out)return 0;
    struct CprBase pb;if(!route_read_base(primary->arc,&pb))return 0;
    for(int i=0;i<count;i++){
        if(cands[i].arc==0xffffffffu||cands[i].arc==primary->arc)continue;
        if(cands[i].d2>primary->d2+4u)continue;
        struct CprBase b;if(!route_read_base(cands[i].arc,&b))continue;
        if(b.geom_first==pb.geom_first&&((b.flags^pb.flags)&CPR_ARC_GEOM_REVERSED)){*out=cands[i];return 1;}
    }
    return 0;
}
static int route_snap_node_ex(s32 lat,s32 lon,struct RouteSnapCandidate*out,struct RouteSnapCandidate*twin,int*has_twin){struct RouteSnapCandidate c[8];/* the live car should normally lie on a road indexed by its current 256-unit Z6 tile. Avoid a 3x3 scan unless that exact tile cannot produce a legal nearby road. */int n=route_snap_candidates(lat,lon,ROUTE_SNAP_D2,0,0,c,8);if(n<1)n=route_snap_candidates(lat,lon,ROUTE_SNAP_D2,1,0,c,8);if(n<1)return 0;if(out)*out=c[0];if(has_twin)*has_twin=(twin&&route_find_twin_arc(&c[0],c,n,twin));return 1;}

#define ROUTE_PATH_MAX 16384
#define ROUTE_INF 0xffffffffu
#define ROUTE_NOARC 0xffffffffu
#define ROUTE_MEM_RESERVE_KB 12288u
#define ROUTE_MEM_MAX_KB 32768u
#define ROUTE_MEM_FALLBACK_KB 8192u
#define ROUTE_MEM_ALLOC_STEP (1024u*1024u)
struct ChState {u32 node,df,db,pf,pb,hash_next,posf,posb,qoff;u8 sf,sb,seed_flags,pad;};
static struct ChState*chst=0;static u32*chhf=0,*chhb=0,*chbucket=0;
static u32 chst_cap=0,chst_n=0,chhf_n=0,chhb_n=0,chheap_cap=0,chbucket_n=0,chbucket_mask=0,chheap_peak=0;
static void*route_arena=0;static u32 route_arena_bytes=0,route_workspace_bytes=0,route_mem_avail_kb=0;
#ifndef HOST_TEST
static long route_brk_base=0;
#endif
static s32 route_lat[ROUTE_PATH_MAX],route_lon[ROUTE_PATH_MAX];
/* route_seg_arc[i] identifies the CPR2 base road used by the segment
 * route[i-1] -> route[i].  This distinguishes a nearby parallel
 * road from the actual planned road instead of relying on proximity alone. */
static u32 route_node[ROUTE_PATH_MAX],route_seg_cost[ROUTE_PATH_MAX],route_seg_arc[ROUTE_PATH_MAX],route_seg_phys[ROUTE_PATH_MAX],route_seg_m[ROUTE_PATH_MAX];
static u32 route_emit_arc=ROUTE_NOARC,route_emit_phys=ROUTE_NOARC;
static u32 ch_arc_path[ROUTE_PATH_MAX],ch_arc_tmp[ROUTE_PATH_MAX],ch_unpack_stack[ROUTE_PATH_MAX];static int route_n=0,route_head=0;static u32 route_result_m=0;
enum {R_IDLE=0,R_CALC=1,R_READY=2,R_NOFILE=3,R_NOROAD=4,R_UNREACHABLE=5,R_MEMORY=6,R_ERROR=7};
#define ROUTE_CALC_STALE_D2 10000u
#define ROUTE_FINISH_STALE_D2 2500u
#define ROUTE_PROGRESS_D2 3600u
#define ROUTE_OFFROUTE_CHECKS 2
#define ROUTE_PROGRESS_LOOKAHEAD 256
#define ROUTE_DRAW_MAX_SEGMENTS 2048
#define ROUTE_ARC_CHECK_TICKS 3
#define ROUTE_ARC_PROGRESS_D2 900u
#define ROUTE_ADHERE_TIE_D2 64u /* ~8-9 m when nearest snap is on-road: tolerate junction/GPS ambiguity only */
static int route_status=R_IDLE;static u32 route_car_node=0,route_dest_comp=0,route_result_cost=0,route_expanded=0,route_best=ROUTE_INF,route_meet=ROUTE_INF;
static s32 route_query_lat=0,route_query_lon=0,route_target_lat=0,route_target_lon=0;static int route_tick=0,route_offroute_checks=0,route_rerouting=0,route_arc_check_tick=0;static u32 ui_anim_tick=0;
/* compact next-manoeuvre guidance is derived entirely from the
 * reconstructed route already held in RAM. Physical-polyline transitions mark
 * junction candidates; near-straight transitions are suppressed so CPR2 road
 * segmentation does not become visual noise. */
enum {MAN_NONE=0,MAN_SLIGHT_LEFT,MAN_LEFT,MAN_SHARP_LEFT,MAN_SLIGHT_RIGHT,MAN_RIGHT,MAN_SHARP_RIGHT,MAN_UTURN,MAN_ROUNDABOUT};
#define ROUTE_MAN_SCAN_POINTS 4096
#define ROUTE_MAN_RESCAN_POINTS 128
#define ROUTE_MAN_SHOW_M 3000u
#define ROUTE_NEXT_MAN_MIN_M 15u
#define ROUTE_NEXT_MAN_MAX_M 250u
#define ROUTE_NEXT_SHOW_M 1500u
static int nav_man_type=MAN_NONE,nav_man_idx=-1,nav_man_scan_head=0,nav_man_exit=0;static u32 nav_man_m=0;
static int nav_next_type=MAN_NONE,nav_next_exit=0,nav_next_idx=-1;static u32 nav_next_m=0;
enum {FORK_NONE,FORK_KEEP,FORK_EXIT,FORK_SPLIT,FORK_MERGE};
static int nav_fork;
static int lg_fork_turn(u32 in,u32 out,const struct CprBase*a,const struct CprBase*b,int*kind);
static void nav_maneuver_find(void);
static void nav_maneuver_reset(void){nav_fork=0;nav_man_exit=0;nav_man_type=MAN_NONE;nav_man_idx=-1;nav_man_m=0;nav_next_type=MAN_NONE;nav_next_exit=0;nav_next_idx=-1;nav_next_m=0;nav_man_scan_head=route_head;}
static struct RouteSnapCandidate route_start_snap,route_start_twin,route_dest_cand[ROUTE_DEST_CAND_MAX],route_dest_twin;static int route_dest_count=0,route_dest_idx=0,route_start_twin_ok=0,route_start_used_twin=0,route_dest_twin_ok=0,route_dest_used_twin=0;static u32 route_start_pen0=0,route_start_pen1=0;

/* local CH repair.
 *
 * A deviation does not immediately throw away a long route.  Future turn-aware
 * states on the existing route are treated as a virtual destination: each is
 * backward-seeded with its already-known suffix cost (normalised by the cheapest
 * suffix so CH's two queues stay well-scaled).  The winning query therefore
 * minimises:
 *
 *      cost(car -> rejoin) + old_route_cost(rejoin -> real destination)
 *
 * across all sampled future rejoin states in one CH search.  The chosen old
 * suffix is then spliced behind the newly reconstructed repair prefix.  No
 * route.cpr format change is required.
 *
 * Multiple plausible directed start arcs are forward-seeded.  A start arc whose
 * local direction is effectively a U-turn against the live GPS heading gets a
 * soft choice penalty; the penalty influences which route wins but is removed
 * from the displayed ETA.  If local repair is unavailable, exceeds the bounded
 * repair budget, or encounters an error, the existing full CH reroute remains
 * the authoritative fallback. */
#define ROUTE_REPAIR_CAND_MAX 64
#define ROUTE_REPAIR_START_MAX 8
#define ROUTE_REPAIR_WINDOW_DS 18000u       /* 30 min of the old route ahead */
#define ROUTE_REPAIR_MIN_AHEAD_DS 100u      /* do not rejoin the exact miss point */
#define ROUTE_REPAIR_DENSE_UNTIL_DS 3000u   /* dense candidates for first 5 min */
#define ROUTE_REPAIR_DENSE_STEP_DS 200u     /* ~20 s spacing */
#define ROUTE_REPAIR_SPARSE_STEP_DS 600u    /* ~1 min spacing thereafter */
#define ROUTE_REPAIR_MAX_PREFIX_DS 7200u    /* >12 min local detour => full CH */
#define ROUTE_REPAIR_UTURN_PENALTY_DS 1800u /* soft 3 min immediate reversal cost */
#define ROUTE_REPAIR_START_TIE_D2 256u      /* only plausible nearby directed arcs */
/* repair-splice guard.  Fast local repair is allowed to reuse the old
 * route only when the newly reconstructed prefix lands on the exact saved
 * turn-aware state/coordinate.  Around that splice we can safely erase a
 * positive-cost cycle only if it returns to the identical routing state.  A
 * short return to the same physical junction under a different turn-context
 * state is deliberately not guessed away: reject the local splice and let the
 * existing full CH fallback decide the globally legal path. */
#define ROUTE_REPAIR_SPLICE_SCAN_BACK 32
#define ROUTE_REPAIR_SPLICE_SCAN_AHEAD 512
#define ROUTE_REPAIR_SPLICE_EARLY_A 64
#define ROUTE_REPAIR_SPLICE_LOOP_MAX_DS 3000u /* only police short <=5 min join-local loops */

static int route_repair_active=0,route_repair_cand_n=0,route_repair_start_n=0;
static int route_repair_old_n=0,route_repair_old_head=0,route_repair_join_old_idx=-1;
static int route_repair_chosen_start=-1,route_repair_suffix_n=0,route_repair_suffix_copy=0;
static int route_repair_prefix_anchor=-1,route_repair_splice_reject=0;
static u32 route_repair_old_cost=0,route_repair_suffix_base=0,route_repair_chosen_suffix=0;
static u32 route_repair_start_penalty=0,route_repair_prefix_cost=0,route_repair_begin_ms=0;
static u32 route_repair_trim_points=0,route_repair_trim_cost=0;
static u32 route_repair_cand_node[ROUTE_REPAIR_CAND_MAX],route_repair_cand_suffix[ROUTE_REPAIR_CAND_MAX];
static int route_repair_cand_idx[ROUTE_REPAIR_CAND_MAX];
static struct RouteSnapCandidate route_repair_start[ROUTE_REPAIR_START_MAX];
static u32 route_repair_start_seed[ROUTE_REPAIR_START_MAX],route_repair_start_pen[ROUTE_REPAIR_START_MAX];

/* Only the winning suffix is copied, immediately before route reconstruction.
 * Static storage costs <400 KiB and avoids keeping a second 32 MiB CH arena or
 * relying on overwritten route[] memory while the prefix is being emitted. */
static s32 route_repair_lat[ROUTE_PATH_MAX],route_repair_lon[ROUTE_PATH_MAX];
static u32 route_repair_node[ROUTE_PATH_MAX],route_repair_seg_cost[ROUTE_PATH_MAX];
static u32 route_repair_seg_arc[ROUTE_PATH_MAX],route_repair_seg_phys[ROUTE_PATH_MAX],route_repair_seg_m[ROUTE_PATH_MAX];

static int nav_heading10(s32 la0,s32 lo0,s32 la1,s32 lo1);
static void route_repair_reset(void){
  route_repair_active=0;route_repair_cand_n=route_repair_start_n=0;
  route_repair_old_n=route_repair_old_head=0;route_repair_join_old_idx=-1;
  route_repair_chosen_start=-1;route_repair_suffix_n=route_repair_suffix_copy=0;
  route_repair_prefix_anchor=-1;route_repair_splice_reject=0;
  route_repair_old_cost=route_repair_suffix_base=route_repair_chosen_suffix=0;
  route_repair_start_penalty=route_repair_prefix_cost=route_repair_begin_ms=0;
  route_repair_trim_points=route_repair_trim_cost=0;
}

/* Cooperative route finalisation state.  Search, CH parent tracing, shortcut
 * unpacking and base-geometry reconstruction all advance in small steps so
 * none of them owns the UI thread for an entire long-route build. */
enum {RB_IDLE=0,RB_TRACE_F,RB_COPY_F,RB_TRACE_B,RB_START_INIT,RB_START_POINTS,RB_UNPACK,RB_BASE_NEXT,RB_BASE_TOTAL,RB_BASE_OUTPUT,RB_DEST_INIT,RB_DEST_POINTS,RB_REPAIR_SUFFIX,RB_DONE,RB_CLEANUP};
static int route_build_phase=RB_IDLE,route_build_nf=0,route_build_nb=0,route_build_copy=-1,route_build_arc_idx=0,route_build_sp=0,route_build_after_base=RB_UNPACK;
static u32 route_build_u=0,route_build_i=0,route_build_total=0,route_build_cum=0,route_build_prev_cost=0;
static struct QRec7 route_base_meta[ROUTE_PATH_MAX];static int route_base_meta_n=0,route_base_meta_idx=0;
static struct CprArc route_build_arc;static struct CprBase route_build_base;static struct CprPoint route_build_prev_point;
#define ROUTE_GEOM_TMP_MAX 256u
static struct CprPoint route_geom_tmp[ROUTE_GEOM_TMP_MAX];static u32 route_geom_cum_tmp[ROUTE_GEOM_TMP_MAX];static int route_build_geom_cached=0;
/* Routing now consumes only spare deadline budget in <=5 ms chunks. */
#define ROUTE_CLOCK_CHECK_MASK 31u
static u32 route_sched_slices=0,route_sched_yields=0,route_build_steps=0;
static int time_before_u32(u32 a,u32 b){return (s32)(a-b)<0;}
static u32 sat_add32(u32 a,u32 b){return a>ROUTE_INF-b?ROUTE_INF:a+b;}
static u32 next_pow2(u32 v){u32 p=1;if(v<=1)return 1;while(p<v&&p<0x80000000u)p<<=1;return p;}
static u32 meminfo_value_kb(const char*b,const char*key){const char*p=b;unsigned kl=slen(key);while(*p){if(starts(p,key)){p+=kl;while(*p==' '||*p=='\t'||*p==':')p++;return(u32)(atoi0(p)<0?0:atoi0(p));}while(*p&&*p!='\n')p++;if(*p)p++;}return 0;}
static u32 route_memory_budget(void){char b[4096];long fd=s_open("/proc/meminfo",O_RDONLY_,0);u32 total=0,avail=0,fr=0,buf=0,cached=0;if(fd>=0){long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n>0){b[n]=0;total=meminfo_value_kb(b,"MemTotal");avail=meminfo_value_kb(b,"MemAvailable");fr=meminfo_value_kb(b,"MemFree");buf=meminfo_value_kb(b,"Buffers");cached=meminfo_value_kb(b,"Cached");}}if(!avail)avail=fr+buf+((cached>>2)*3u);route_mem_avail_kb=avail;u32 kb=avail>ROUTE_MEM_RESERVE_KB+2048u?avail-ROUTE_MEM_RESERVE_KB:(avail?avail>>1:ROUTE_MEM_FALLBACK_KB);if(total>16384u&&kb>total-16384u)kb=total-16384u;if(kb>ROUTE_MEM_MAX_KB)kb=ROUTE_MEM_MAX_KB;if(kb<1024u)kb=1024u;return kb*1024u;}
static void route_arena_release(void){if(!route_arena)return;
#ifdef HOST_TEST
 free(route_arena);
#else
 if(route_brk_base>0)s_brk(route_brk_base);route_brk_base=0;
#endif
 route_arena=0;route_arena_bytes=route_workspace_bytes=0;chst=0;chhf=chhb=chbucket=0;chst_cap=chst_n=chhf_n=chhb_n=chheap_cap=chbucket_n=chbucket_mask=0;}
static int route_arena_alloc(u32 bytes){bytes=(bytes+4095u)&~4095u;
#ifdef HOST_TEST
 route_arena=malloc(bytes);if(!route_arena)return 0;
#else
 long base=s_brk(0);if(base<=0)return 0;long want=base+(long)bytes;long got=s_brk(want);if(got<want){s_brk(base);return 0;}route_brk_base=base;route_arena=(void*)base;
#endif
 route_arena_bytes=bytes;return 1;}
static int route_partition_arena(void){if(!route_arena||route_arena_bytes<512u*1024u)return 0;u32 mincap=rh.nodes<1024u?rh.nodes:1024u,guess=route_arena_bytes/52u;if(guess>rh.nodes)guess=rh.nodes;if(guess<mincap)guess=mincap;u32 buckets=next_pow2((guess+1u)>>1);if(buckets<1024u)buckets=1024u;u32 cap=0;for(int it=0;it<4;it++){u32 bb=buckets*4u;if(bb+4096u>=route_arena_bytes)return 0;cap=(route_arena_bytes-bb-8u)/(u32)(sizeof(struct ChState)+8u);if(cap>rh.nodes)cap=rh.nodes;if(cap<mincap)return 0;u32 want=next_pow2((cap+1u)>>1);if(want<1024u)want=1024u;if(want==buckets)break;buckets=want;}u32 bb=buckets*4u;cap=(route_arena_bytes-bb-8u)/(u32)(sizeof(struct ChState)+8u);if(cap>rh.nodes)cap=rh.nodes;if(cap<mincap)return 0;u8*p=(u8*)route_arena;chbucket=(u32*)p;p+=bb;chst=(struct ChState*)p;p+=cap*(u32)sizeof(struct ChState);chhf=(u32*)p;p+=(cap+1u)*4u;chhb=(u32*)p;p+=(cap+1u)*4u;chst_cap=chheap_cap=cap;chbucket_n=buckets;chbucket_mask=buckets-1u;route_workspace_bytes=(u32)(p-(u8*)route_arena);return route_workspace_bytes<=route_arena_bytes;}
static int route_arena_prepare(void){route_arena_release();u32 want=route_memory_budget();while(want>=1024u*1024u){if(route_arena_alloc(want)){if(route_partition_arena())return 1;route_arena_release();}if(want<=ROUTE_MEM_ALLOC_STEP)break;want-=ROUTE_MEM_ALLOC_STEP;}return 0;}
static u32 ch_hash(u32 n){return(n*2654435761u)&chbucket_mask;}
static struct ChState*ch_state(u32 node,int create){if(!chst||!chbucket_n)return 0;u32 b=ch_hash(node),x=chbucket[b];while(x){struct ChState*s=&chst[x-1u];if(s->node==node)return s;x=s->hash_next;}if(!create||chst_n>=chst_cap)return 0;struct ChState*s=&chst[chst_n];s->node=node;s->df=s->db=ROUTE_INF;s->pf=s->pb=ROUTE_NOARC;s->posf=s->posb=0;s->qoff=ROUTE_NOARC;s->sf=s->sb=s->seed_flags=s->pad=0;s->hash_next=chbucket[b];chbucket[b]=++chst_n;return s;}
static u32 ch_slot(struct ChState*s){return(u32)(s-chst);}static u32 ch_dist(struct ChState*s,int dir){return dir?s->db:s->df;}static u32*ch_posp(struct ChState*s,int dir){return dir?&s->posb:&s->posf;}static u32*ch_heap(int dir){return dir?chhb:chhf;}static u32*ch_heapnp(int dir){return dir?&chhb_n:&chhf_n;}
static int ch_heap_less(int dir,u32 a,u32 b){return ch_dist(&chst[a],dir)<ch_dist(&chst[b],dir);}static void ch_heap_swap(int dir,u32 a,u32 b){u32*h=ch_heap(dir);u32 x=h[a];h[a]=h[b];h[b]=x;*ch_posp(&chst[h[a]],dir)=a;*ch_posp(&chst[h[b]],dir)=b;}static void ch_heap_up(int dir,u32 p){u32*h=ch_heap(dir);while(p>1){u32 q=p>>1;if(!ch_heap_less(dir,h[p],h[q]))break;ch_heap_swap(dir,p,q);p=q;}}static void ch_heap_down(int dir,u32 p){u32*h=ch_heap(dir),n=*ch_heapnp(dir);for(;;){u32 l=p<<1,r=l+1,b=p;if(l<=n&&ch_heap_less(dir,h[l],h[b]))b=l;if(r<=n&&ch_heap_less(dir,h[r],h[b]))b=r;if(b==p)break;ch_heap_swap(dir,p,b);p=b;}}
static int ch_heap_insert(int dir,struct ChState*s){u32*pos=ch_posp(s,dir),*h=ch_heap(dir),*np=ch_heapnp(dir);if(*pos){ch_heap_up(dir,*pos);return 1;}if(*np>=chheap_cap)return 0;h[++(*np)]=ch_slot(s);*pos=*np;if(*np>chheap_peak)chheap_peak=*np;ch_heap_up(dir,*np);return 1;}static struct ChState*ch_heap_pop(int dir){u32*h=ch_heap(dir),*np=ch_heapnp(dir);if(!*np)return 0;struct ChState*s=&chst[h[1]];*ch_posp(s,dir)=0;if(*np>1){h[1]=h[*np];*ch_posp(&chst[h[1]],dir)=1;}(*np)--;if(*np)ch_heap_down(dir,1);return s;}static u32 ch_heap_min(int dir){u32 n=dir?chhb_n:chhf_n;if(!n)return ROUTE_INF;return ch_dist(&chst[ch_heap(dir)[1]],dir);}

static void ch_reset(void);
static void ch_update_meet(struct ChState*s);
static void route_mark_query_start(void);
static u32 geo_seg_m(s32 la0,s32 lo0,s32 la1,s32 lo1);
static int route_append_coord_cost(s32 lat,s32 lon,u32 node,u32 cost);
static int route_append_coord_cost_m(s32 lat,s32 lon,u32 node,u32 cost,u32 segm);
static int route_start(s32 dest_lat,s32 dest_lon);
static int route_full_reroute(const char*why);

static int route_repair_candidate_for_node(u32 node){
  int best=-1;u32 bc=ROUTE_INF;
  for(int i=0;i<route_repair_cand_n;i++)if(route_repair_cand_node[i]==node&&route_repair_cand_suffix[i]<bc){bc=route_repair_cand_suffix[i];best=i;}
  return best;
}
static int route_repair_start_for_node(u32 node){
  int best=-1;u32 bc=ROUTE_INF;
  for(int i=0;i<route_repair_start_n;i++)if(route_repair_start[i].node==node&&route_repair_start_seed[i]<bc){bc=route_repair_start_seed[i];best=i;}
  return best;
}
static void route_repair_add_candidate(int idx,u32 suffix){
  if(idx<=route_repair_old_head||idx>=route_repair_old_n||route_node[idx]==ROUTE_NOARC)return;
  u32 node=route_node[idx];
  for(int i=0;i<route_repair_cand_n;i++)if(route_repair_cand_node[i]==node){
    if(suffix<route_repair_cand_suffix[i]){route_repair_cand_suffix[i]=suffix;route_repair_cand_idx[i]=idx;}
    return;
  }
  if(route_repair_cand_n>=ROUTE_REPAIR_CAND_MAX)return;
  int k=route_repair_cand_n++;route_repair_cand_node[k]=node;route_repair_cand_suffix[k]=suffix;route_repair_cand_idx[k]=idx;
}
static int route_repair_collect_candidates(void){
  route_repair_old_n=route_n;route_repair_old_head=route_head;route_repair_old_cost=route_result_cost;route_repair_cand_n=0;
  if(route_repair_old_n-route_repair_old_head<3||!route_repair_old_cost)return 0;
  u32 spent=0,next=ROUTE_REPAIR_MIN_AHEAD_DS;int last=-1;
  for(int i=route_repair_old_head+1;i<route_repair_old_n;i++){
    spent=sat_add32(spent,route_seg_cost[i]);if(spent>ROUTE_REPAIR_WINDOW_DS)break;
    if(route_node[i]==ROUTE_NOARC)continue;last=i;
    if(spent<next)continue;
    u32 suffix=route_repair_old_cost>spent?route_repair_old_cost-spent:0;route_repair_add_candidate(i,suffix);
    next=spent+(spent<ROUTE_REPAIR_DENSE_UNTIL_DS?ROUTE_REPAIR_DENSE_STEP_DS:ROUTE_REPAIR_SPARSE_STEP_DS);
  }
  if(last>route_repair_old_head){
    u32 spent2=0;for(int i=route_repair_old_head+1;i<=last;i++)spent2=sat_add32(spent2,route_seg_cost[i]);
    route_repair_add_candidate(last,route_repair_old_cost>spent2?route_repair_old_cost-spent2:0);
  }
  if(!route_repair_cand_n)return 0;route_repair_suffix_base=ROUTE_INF;
  for(int i=0;i<route_repair_cand_n;i++)if(route_repair_cand_suffix[i]<route_repair_suffix_base)route_repair_suffix_base=route_repair_cand_suffix[i];
  return route_repair_suffix_base!=ROUTE_INF;
}
static u32 route_repair_heading_penalty(const struct RouteSnapCandidate*c){
  if(!c||!gps.fix||gps.mph10<50)return 0;struct CprBase b;struct CprPoint p0,p1;
  if(!route_read_base(c->arc,&b)||c->geom_seg+1u>=b.geom_count||!route_base_point(&b,c->geom_seg,&p0)||!route_base_point(&b,c->geom_seg+1u,&p1))return 0;
  int h=nav_heading10(p0.lat,p0.lon,p1.lat,p1.lon),course=shown_course();if(h<0)return 0;int d=h-course;while(d>180)d-=360;while(d<-180)d+=360;if(d<0)d=-d;
  return d>=145?ROUTE_REPAIR_UTURN_PENALTY_DS:0;
}
static int route_repair_collect_starts(u32 comp){
  struct RouteSnapCandidate c[ROUTE_REPAIR_START_MAX];int n=route_snap_candidates(car_lat(),car_lon(),ROUTE_SNAP_D2,1,0,c,ROUTE_REPAIR_START_MAX);route_repair_start_n=0;if(n<1)return 0;u32 nearest=c[0].d2;
  for(int i=0;i<n&&route_repair_start_n<ROUTE_REPAIR_START_MAX;i++){
    if(c[i].d2>nearest+ROUTE_REPAIR_START_TIE_D2)continue;struct CprNode rn;if(!route_read_node(c[i].node,&rn)||rn.comp!=comp)continue;
    u32 pen=route_repair_heading_penalty(&c[i]),seed=sat_add32(c[i].extra,pen);int k=route_repair_start_n++;
    route_repair_start[k]=c[i];route_repair_start_pen[k]=pen;route_repair_start_seed[k]=seed;
  }
  return route_repair_start_n>0;
}
static int route_repair_seed_query(void){
  int seeded_f=0,seeded_b=0;
  for(int i=0;i<route_repair_start_n;i++){struct ChState*x=ch_state(route_repair_start[i].node,1);if(!x)return 0;if(route_repair_start_seed[i]<x->df){x->df=route_repair_start_seed[i];x->pf=ROUTE_NOARC;if(!ch_heap_insert(0,x))return 0;}seeded_f=1;ch_update_meet(x);}
  for(int i=0;i<route_repair_cand_n;i++){struct ChState*x=ch_state(route_repair_cand_node[i],1);if(!x)return 0;u32 d=route_repair_cand_suffix[i]-route_repair_suffix_base;if(d<x->db){x->db=d;x->pb=ROUTE_NOARC;if(!ch_heap_insert(1,x))return 0;}seeded_b=1;ch_update_meet(x);}
  route_mark_query_start();return seeded_f&&seeded_b;
}
static void route_repair_log_start(void){
  if(!pref.debug)return;char b[192];b[0]=0;appendstr(b,sizeof(b),"REPAIR START CAND=");append_int(b,sizeof(b),route_repair_cand_n);appendstr(b,sizeof(b)," STARTS=");append_int(b,sizeof(b),route_repair_start_n);appendstr(b,sizeof(b)," WINDOWMIN=");append_int(b,sizeof(b),(int)udiv32(ROUTE_REPAIR_WINDOW_DS,600u));appendstr(b,sizeof(b)," OLDREM=");append_int(b,sizeof(b),(int)udiv32(route_repair_old_cost,10u));appendstr(b,sizeof(b),"s");debug_log(STATE_LOG,b);
}
static void route_repair_log_fallback(const char*why){
  if(!pref.debug)return;char b[192];b[0]=0;appendstr(b,sizeof(b),"REPAIR FALLBACK ");appendstr(b,sizeof(b),why);appendstr(b,sizeof(b)," EXP=");append_int(b,sizeof(b),(int)route_expanded);appendstr(b,sizeof(b)," WALLMS=");append_int(b,sizeof(b),(int)(s_now_ms()-route_repair_begin_ms));debug_log(STATE_LOG,b);
}
static void route_repair_log_ready(void){
  if(!pref.debug)return;char b[256];u32 ahead=route_repair_old_cost>route_repair_chosen_suffix?route_repair_old_cost-route_repair_chosen_suffix:0;b[0]=0;appendstr(b,sizeof(b),"REPAIR READY JOINAHEAD=");append_int(b,sizeof(b),(int)udiv32(ahead,10u));appendstr(b,sizeof(b),"s PREFIX=");append_int(b,sizeof(b),(int)udiv32(route_repair_prefix_cost,10u));appendstr(b,sizeof(b),"s PEN=");append_int(b,sizeof(b),(int)udiv32(route_repair_start_penalty,10u));appendstr(b,sizeof(b),"s SUFFIXPTS=");append_int(b,sizeof(b),route_repair_suffix_n);appendstr(b,sizeof(b)," TRIMPTS=");append_int(b,sizeof(b),(int)route_repair_trim_points);appendstr(b,sizeof(b)," TRIM=");append_int(b,sizeof(b),(int)udiv32(route_repair_trim_cost,10u));appendstr(b,sizeof(b),"s WALLMS=");append_int(b,sizeof(b),(int)(s_now_ms()-route_repair_begin_ms));debug_log(STATE_LOG,b);
}
static void route_repair_log_splice(const char*kind,int a,int bidx,u32 cost){
  if(!pref.debug)return;char b[224];b[0]=0;appendstr(b,sizeof(b),"REPAIR SPLICE ");appendstr(b,sizeof(b),kind);appendstr(b,sizeof(b)," A=");append_int(b,sizeof(b),a);appendstr(b,sizeof(b)," B=");append_int(b,sizeof(b),bidx);appendstr(b,sizeof(b)," COST=");append_int(b,sizeof(b),(int)udiv32(cost,10u));appendstr(b,sizeof(b),"s");if(a>=0&&a<route_n&&bidx>=0&&bidx<route_n){appendstr(b,sizeof(b)," NA=");append_int(b,sizeof(b),(int)route_node[a]);appendstr(b,sizeof(b)," NB=");append_int(b,sizeof(b),(int)route_node[bidx]);}debug_log(STATE_LOG,b);
}
/* The repair prefix must terminate at exactly the old-route state selected as
 * the virtual destination.  Anything else means the suffix cannot be spliced
 * without inventing geometry, so fail closed into the normal full-CH reroute. */
static int route_repair_validate_anchor(void){
  if(route_n<1||route_repair_suffix_n<1)return 0;int p=route_n-1;
  if(route_repair_node[0]==ROUTE_NOARC||route_node[p]!=route_repair_node[0]||route_lat[p]!=route_repair_lat[0]||route_lon[p]!=route_repair_lon[0]){route_repair_splice_reject=1;route_repair_log_splice("ANCHOR-REJECT",p,0,0);return 0;}
  route_repair_prefix_anchor=p;return 1;
}
static void route_repair_remove_cycle(int a,int bidx,u32 cost){
  int cut=bidx-a;if(cut<=0)return;u32 cutm=0;for(int i=a+1;i<=bidx;i++)cutm=sat_add32(cutm,route_seg_m[i]);for(int d=a+1,sr=bidx+1;sr<route_n;d++,sr++){route_lat[d]=route_lat[sr];route_lon[d]=route_lon[sr];route_node[d]=route_node[sr];route_seg_cost[d]=route_seg_cost[sr];route_seg_arc[d]=route_seg_arc[sr];route_seg_phys[d]=route_seg_phys[sr];route_seg_m[d]=route_seg_m[sr];}route_n-=cut;route_result_m=route_result_m>cutm?route_result_m-cutm:0;route_repair_trim_points=sat_add32(route_repair_trim_points,(u32)cut);route_repair_trim_cost=sat_add32(route_repair_trim_cost,cost);if(route_repair_prefix_anchor>bidx)route_repair_prefix_anchor-=cut;else if(route_repair_prefix_anchor>a)route_repair_prefix_anchor=a;
}
/* Normalise only the repair join neighbourhood.  Returning to the identical
 * routing state is a provably dominated positive-cost cycle and can be erased
 * with no legality trade-off.  Returning to the same coordinates with a
 * different turn-aware state may encode a real restriction; never guess: make
 * this repair fail and let a fresh global CH query arbitrate it. */
static int route_repair_sanitize_splice(void){
  if(route_repair_prefix_anchor<0||route_repair_prefix_anchor>=route_n)return 0;
restart:
  {int anchor=route_repair_prefix_anchor,lo=anchor-ROUTE_REPAIR_SPLICE_SCAN_BACK;if(lo<0)lo=0;int amax=anchor+ROUTE_REPAIR_SPLICE_EARLY_A;if(amax>route_n-2)amax=route_n-2;int hi=anchor+ROUTE_REPAIR_SPLICE_SCAN_AHEAD;if(hi>route_n-1)hi=route_n-1;
   for(int a=lo;a<=amax;a++){if(route_node[a]==ROUTE_NOARC)continue;u32 cost=0;for(int b=a+1;b<=hi;b++){cost=sat_add32(cost,route_seg_cost[b]);if(cost>ROUTE_REPAIR_SPLICE_LOOP_MAX_DS)break;if(route_node[b]==ROUTE_NOARC)continue;if(route_node[a]==route_node[b]){route_repair_log_splice("TRIM-CYCLE",a,b,cost);route_repair_remove_cycle(a,b,cost);goto restart;}if(route_lat[a]==route_lat[b]&&route_lon[a]==route_lon[b]){route_repair_splice_reject=1;route_repair_log_splice("CONTEXT-REJECT",a,b,cost);return 0;}}}}
  if(route_repair_trim_cost){route_result_cost=route_result_cost>route_repair_trim_cost?route_result_cost-route_repair_trim_cost:0;}return 1;
}
static int route_repair_trace_roots(int*start_idx,int*cand_idx){
  u32 u=route_meet;int guard=0,si=-1,ci=-1;
  for(;;){if(++guard>ROUTE_PATH_MAX)return 0;struct ChState*x=ch_state(u,0);if(!x)return 0;if(x->pf==ROUTE_NOARC){si=route_repair_start_for_node(u);break;}if(ch_use_qadj7()){struct QRec7 q;if(!qadj7_read_qrec(x->pf,&q))return 0;u=q.from;}else{struct CprArc a;if(!route_read_arc(x->pf,&a))return 0;u=a.from;}}
  u=route_meet;guard=0;
  for(;;){if(++guard>ROUTE_PATH_MAX)return 0;struct ChState*x=ch_state(u,0);if(!x)return 0;if(x->pb==ROUTE_NOARC){ci=route_repair_candidate_for_node(u);break;}if(ch_use_qadj7()){struct QRec7 q;if(!qadj7_read_qrec(x->pb,&q))return 0;u=qrec7_to(&q);}else{struct CprArc a;if(!route_read_arc(x->pb,&a))return 0;u=a.to;}}
  if(si<0||ci<0)return 0;*start_idx=si;*cand_idx=ci;return 1;
}
static int route_repair_prepare_finish(void){
  int si=-1,ci=-1;if(!route_repair_trace_roots(&si,&ci))return 0;route_repair_chosen_start=si;route_repair_start_penalty=route_repair_start_pen[si];
  route_repair_join_old_idx=route_repair_cand_idx[ci];route_repair_chosen_suffix=route_repair_cand_suffix[ci];
  u32 total=sat_add32(route_best,route_repair_suffix_base);if(total<route_repair_start_penalty)return 0;total-=route_repair_start_penalty;
  route_repair_prefix_cost=total>route_repair_chosen_suffix?total-route_repair_chosen_suffix:0;if(route_repair_prefix_cost>ROUTE_REPAIR_MAX_PREFIX_DS)return 0;
  if(route_repair_join_old_idx<0||route_repair_join_old_idx>=route_repair_old_n)return 0;route_repair_suffix_n=route_repair_old_n-route_repair_join_old_idx;if(route_repair_suffix_n<1||route_repair_suffix_n>ROUTE_PATH_MAX)return 0;
  for(int k=0;k<route_repair_suffix_n;k++){int i=route_repair_join_old_idx+k;route_repair_lat[k]=route_lat[i];route_repair_lon[k]=route_lon[i];route_repair_node[k]=route_node[i];route_repair_seg_cost[k]=route_seg_cost[i];route_repair_seg_arc[k]=route_seg_arc[i];route_repair_seg_phys[k]=route_seg_phys[i];route_repair_seg_m[k]=route_seg_m[i];}
  route_repair_suffix_copy=1;return 1;
}
static int route_repair_suffix_step(void){
  if(route_repair_suffix_copy>=route_repair_suffix_n){u32 total=sat_add32(route_best,route_repair_suffix_base);route_result_cost=total>=route_repair_start_penalty?total-route_repair_start_penalty:total;if(!route_repair_sanitize_splice())return 0;route_build_phase=RB_DONE;return route_n>0?2:0;}
  int k=route_repair_suffix_copy++;route_emit_arc=route_repair_seg_arc[k];route_emit_phys=route_repair_seg_phys[k];
  return route_append_coord_cost_m(route_repair_lat[k],route_repair_lon[k],route_repair_node[k],route_repair_seg_cost[k],route_repair_seg_m[k])?1:0;
}
static int route_repair_reseed_starts(void){
  if(!route_repair_active||route_build_phase!=RB_IDLE||!route_repair_collect_starts(route_dest_comp))return 0;
  chhf_n=0;route_best=route_meet=ROUTE_INF;route_n=0;route_head=0;route_result_cost=0;route_result_m=0;nav_maneuver_reset();route_expanded=0;route_tick=0;chheap_peak=chhb_n;
  route_emit_arc=route_emit_phys=ROUTE_NOARC;route_build_phase=RB_IDLE;route_build_nf=route_build_nb=route_build_arc_idx=route_build_sp=0;route_build_copy=-1;route_build_after_base=RB_UNPACK;route_base_meta_n=route_base_meta_idx=0;route_build_u=route_build_i=route_build_total=route_build_cum=route_build_prev_cost=0;route_build_steps=0;
  for(u32 i=0;i<chst_n;i++){chst[i].df=ROUTE_INF;chst[i].pf=ROUTE_NOARC;chst[i].posf=0;chst[i].sf=0;}
  int ok=0;for(int i=0;i<route_repair_start_n;i++){struct ChState*x=ch_state(route_repair_start[i].node,1);if(!x)return 0;if(route_repair_start_seed[i]<x->df){x->df=route_repair_start_seed[i];x->pf=ROUTE_NOARC;if(!ch_heap_insert(0,x))return 0;}ok=1;ch_update_meet(x);}
  if(ok){route_start_snap=route_repair_start[0];route_mark_query_start();if(pref.debug)debug_log(STATE_LOG,"REPAIR MOVING-START RESEED");}return ok;
}
static void trip_plan_abort_active(void);
static int route_repair_begin(const struct RouteSnapCandidate*nearest){
  trip_plan_abort_active();
  if(!nearest||route_status!=R_READY||route_n-route_head<3)return 0;route_repair_reset();route_prof_reset();route_repair_begin_ms=s_now_ms();
  if(!route_repair_collect_candidates())return 0;if(!route_arena_prepare())return 0;if(!route_repair_collect_starts(route_dest_comp)){route_arena_release();return 0;}
  route_repair_active=1;if(route_prof_on&&!route_prof_query_ms){route_prof_query_ms=s_now_ms();route_prof_pre_io=route_prof_io_bytes();}
  ch_reset();if(!route_repair_seed_query()){route_repair_active=0;route_arena_release();return 0;}
  route_start_snap=*nearest;route_car_node=nearest->node;route_offroute_checks=0;route_arc_check_tick=0;route_rerouting=1;route_status=R_CALC;route_repair_log_start();return 1;
}

static void traffic_invalidate(void);
static void route_cleanup_begin(u32 now);
static int route_cleanup_step(u32 now);
static u32 route_mid_arc=ROUTE_NOARC,route_meet_b=ROUTE_NOARC;
static void ch_reset(void){traffic_invalidate();if(chbucket&&chbucket_n)memzero(chbucket,chbucket_n*4u);chst_n=chhf_n=chhb_n=0;chheap_peak=0;route_expanded=0;route_best=route_meet=ROUTE_INF;route_mid_arc=ROUTE_NOARC;route_meet_b=ROUTE_NOARC;route_n=0;route_head=0;route_result_cost=0;route_result_m=0;route_tick=0;route_arc_check_tick=0;route_offroute_checks=0;route_emit_arc=route_emit_phys=ROUTE_NOARC;route_build_phase=RB_IDLE;route_build_nf=route_build_nb=route_build_arc_idx=route_build_sp=0;route_build_copy=-1;route_build_after_base=RB_UNPACK;route_base_meta_n=route_base_meta_idx=0;route_sched_slices=route_sched_yields=route_build_steps=0;nav_maneuver_reset();}
static void ch_update_meet(struct ChState*s){if(!s||s->df==ROUTE_INF||s->db==ROUTE_INF)return;u32 v=sat_add32(s->df,s->db);if(v<route_best){route_best=v;route_meet=s->node;}}
static u32 route_exact_from=ROUTE_NOARC,route_exact_to=ROUTE_NOARC;
static void route_mark_query_start(void){route_query_lat=route_exact_from==ROUTE_NOARC?(atlas_probe?atlas_origin_lat:car_lat()):route_start_snap.snap_lat;route_query_lon=route_exact_from==ROUTE_NOARC?(atlas_probe?atlas_origin_lon:car_lon()):route_start_snap.snap_lon;}
static int ch_seed_dest_arc(const struct RouteSnapCandidate*cand,u32 comp,int is_twin){
 struct CprBase b;if(!cand||!route_read_base(cand->arc,&b)||!b.src_count)return 0;
 int seeded=0;
 for(u32 i=0;i<b.src_count;i++){
  u32 node;if(!route_read_srcref(b.src_first+i,&node))return 0;
  struct CprNode rn;if(!route_read_node(node,&rn))return 0;
  if(rn.comp!=comp)continue;
  struct ChState*s=ch_state(node,1);if(!s)return 0;
  if(cand->extra<s->db){
   s->db=cand->extra;s->pb=ROUTE_NOARC;
   if(is_twin)s->seed_flags|=2u;else s->seed_flags&=~2u;
   if(!ch_heap_insert(1,s))return 0;
  }
  seeded=1;
 }
 return seeded;
}
static int ch_seed_destination(const struct RouteSnapCandidate*dest,u32 comp){
 route_dest_twin_ok=route_dest_used_twin=0;
 if(dest&&dest->arc==ROUTE_NOARC){
  struct CprNode n;if(!route_read_node(dest->node,&n)||n.comp!=comp)return 0;
  struct ChState*s=ch_state(dest->node,1);if(!s)return 0;
  s->db=0;s->pb=ROUTE_NOARC;s->seed_flags&=~2u;return ch_heap_insert(1,s);
 }
 int seeded=ch_seed_dest_arc(dest,comp,0);
 if(seeded&&route_exact_to==ROUTE_NOARC&&route_find_twin_arc(dest,route_dest_cand,route_dest_count,&route_dest_twin)){
  if(ch_seed_dest_arc(&route_dest_twin,comp,1))route_dest_twin_ok=1;
 }
 return seeded;
}
static int route_dest_has_component(const struct RouteSnapCandidate*dest,u32 comp){if(dest&&dest->arc==ROUTE_NOARC){struct CprNode n;return route_read_node(dest->node,&n)&&n.comp==comp;}struct CprBase b;if(!dest||!route_read_base(dest->arc,&b))return 0;for(u32 i=0;i<b.src_count;i++){u32 node;struct CprNode n;if(!route_read_srcref(b.src_first+i,&node)||!route_read_node(node,&n))return 0;if(n.comp==comp)return 1;}return 0;}
static int ch_seed_start(const struct RouteSnapCandidate*start,u32 comp,int check_comp){
 route_start_used_twin=0;route_start_pen0=route_start_pen1=0;
 int use_twin=route_start_twin_ok&&route_exact_from==ROUTE_NOARC&&start->arc!=ROUTE_NOARC&&route_start_twin.arc!=ROUTE_NOARC;
 if(use_twin){
  struct CprNode tn;
  if(!route_read_node(route_start_twin.node,&tn)||(check_comp&&tn.comp!=comp)||route_start_twin.node==start->node)use_twin=0;
 }
 if(use_twin){
  route_start_pen0=route_repair_heading_penalty(start);
  route_start_pen1=route_repair_heading_penalty(&route_start_twin);
 }
 struct ChState*a=ch_state(start->node,1);if(!a)return 0;
 a->df=sat_add32(start->extra,route_start_pen0);a->seed_flags&=~1u;
 if(!ch_heap_insert(0,a))return 0;
 if(use_twin){
  struct ChState*b=ch_state(route_start_twin.node,1);if(!b)return 0;
  u32 d=sat_add32(route_start_twin.extra,route_start_pen1);
  if(d<b->df){b->df=d;b->pf=ROUTE_NOARC;b->seed_flags|=1u;if(!ch_heap_insert(0,b))return 0;}
 }else route_start_twin_ok=0;
 return 1;
}
static int ch_use_qadj7(void){
 return qadjmode==7&&!(route_query_avoid_mask&&!(rh.flags&CPR_HDR_AVOID_FLAGS)&&(route_query_avoid_mask&CPR_ARC_HAS_MWAY));
}
static int ch_arc_avoid_hit_q7(u32 aid){
 if(!route_query_avoid_mask)return 0;
 if(rh.flags&CPR_HDR_AVOID_FLAGS){
  if(qadj_map_ok){
   u32 at=qh7_query.rmeta_off+aid*(u32)sizeof(struct QRec7)+19u;
   if(at<qadj_map_bytes)return (qadj_map[at]&route_query_avoid_mask)!=0;
  }
  struct QRec7 q;if(!qadj7_read_qrec(aid,&q))return 0;
  return (qrec7_flags(&q)&route_query_avoid_mask)!=0;
 }
 return 0;
}
static int ch_arc_avoid_hit_cpr(const struct CprArc*a){
 if(!route_query_avoid_mask||!a)return 0;
 if(rh.flags&CPR_HDR_AVOID_FLAGS)return (a->flags&route_query_avoid_mask)!=0;
 if((route_query_avoid_mask&CPR_ARC_HAS_MWAY)&&a->cls==1)return 1;
 return 0;
}
static int ch_begin(const struct RouteSnapCandidate*start,const struct RouteSnapCandidate*dest){if(route_prof_on&&!route_prof_query_ms){route_prof_query_ms=s_now_ms();route_prof_pre_io=route_prof_io_bytes();}ch_reset();route_query_avoid_mask=pref_avoid_mask();if(!ch_seed_start(start,route_dest_comp,1)||!ch_seed_destination(dest,route_dest_comp))return 0;route_mark_query_start();ch_update_meet(ch_state(start->node,0));if(route_start_twin_ok)ch_update_meet(ch_state(route_start_twin.node,0));return 1;}
static int ch_retarget_start(const struct RouteSnapCandidate*start){traffic_invalidate();if(!chst||!chbucket)return 0;chhf_n=0;route_best=route_meet=ROUTE_INF;route_n=0;route_head=0;route_result_cost=0;route_result_m=0;nav_maneuver_reset();route_expanded=0;route_tick=0;chheap_peak=chhb_n;route_start_twin_ok=route_start_used_twin=0;route_start_pen0=route_start_pen1=0;/* A completed route leaves the cooperative finaliser in RB_DONE.
     * A start-only CH retarget must reset every start/path-build field just as
     * a fresh CH query would. Leaving RB_DONE set after clearing route_n
     * makes the next routing slice finalise an empty path and raise R_ERROR. */route_emit_arc=route_emit_phys=ROUTE_NOARC;route_build_phase=RB_IDLE;route_build_nf=route_build_nb=route_build_arc_idx=route_build_sp=0;route_build_copy=-1;route_build_after_base=RB_UNPACK;route_base_meta_n=route_base_meta_idx=0;route_build_u=route_build_i=route_build_total=route_build_cum=route_build_prev_cost=0;route_build_steps=0;for(u32 i=0;i<chst_n;i++){chst[i].df=ROUTE_INF;chst[i].pf=ROUTE_NOARC;chst[i].posf=0;chst[i].sf=0;chst[i].seed_flags&=~1u;}struct ChState*a=ch_state(start->node,1);if(!a)return 0;a->df=start->extra;if(!ch_heap_insert(0,a))return 0;route_mark_query_start();ch_update_meet(a);return 1;}
static int ch_qad7_ensure_off(struct ChState*s){if(!s||qadjmode!=7)return 1;if(s->qoff!=ROUTE_NOARC)return s->qoff<qh7_query.data_bytes;u32 off=0;if(!qadj7_index_get(s->node,&off))return 0;s->qoff=off;return 1;}
static int ch_qad7_stall(int dir,u32 du,struct QAdj7Entry*f,u16 fc,struct QAdj7Entry*r,u16 rc){struct QAdj7Entry*e=dir?f:r;u32 n=dir?fc:rc;for(u32 i=0;i<n;i++){if(e[i].other>=rh.nodes)continue;struct ChState*t=ch_state(e[i].other,0);if(!t)continue;u32 d=dir?t->db:t->df;if(d!=ROUTE_INF&&sat_add32(d,e[i].cost)<du)return 1;}return 0;}
static int ch_relax_entries7(int dir,u32 du,struct QAdj7Entry*qe,u32 cnt){for(u32 j=0;j<cnt;j++){u32 v=qe[j].other,aid=qe[j].arc,off=qe[j].next_off;if(v>=rh.nodes||aid>=rh.ch_arcs||off>=qh7_query.data_bytes)return-1;u32 ecost=qe[j].cost;if(route_query_avoid_mask){int hit=ch_arc_avoid_hit_q7(aid);if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}}struct ChState*t=ch_state(v,1);if(!t)return-2;if(t->qoff==ROUTE_NOARC)t->qoff=off;else if(t->qoff!=off)return-1;u32 nd=sat_add32(du,ecost);u32*dist=dir?&t->db:&t->df;if(nd<*dist){*dist=nd;if(dir)t->pb=aid;else t->pf=aid;if(!ch_heap_insert(dir,t))return-2;ch_update_meet(t);}}return 1;}
static u32 route_diag_qad7_expanded=0,route_diag_cpr_expanded=0;
static int ch_expand_one(void){
  u32 mf=ch_heap_min(0),mb=ch_heap_min(1);
  if(route_best!=ROUTE_INF&&mf>=route_best&&mb>=route_best)return 2;
  if(mf==ROUTE_INF&&mb==ROUTE_INF)return route_best==ROUTE_INF?0:2;int dir=(mf>mb);struct ChState*s=ch_heap_pop(dir);if(!s)return 0;if((dir?s->sb:s->sf))return 1;if(dir)s->sb=1;else s->sf=1;ch_update_meet(s);u32 du=dir?s->db:s->df;
  if(ch_use_qadj7()){route_diag_qad7_expanded++;if(!ch_qad7_ensure_off(s))return-1;u16 fc=0,rc=0;struct QAdj7Entry*f=0,*r=0;if(!qadj7_read_block_off(s->qoff,&fc,&rc,&f,&r))return-1;if(!route_query_avoid_mask&&ch_qad7_stall(dir,du,f,fc,r,rc)){RPROF_INC(route_prof_stall);return 1;}route_expanded++;u32 cnt=dir?rc:fc;RPROF_ADD(route_prof_relax,cnt);if(!cnt)return 1;return ch_relax_entries7(dir,du,dir?r:f,cnt);}
  route_expanded++;
  if(!qadjmode)route_diag_cpr_expanded++;struct CprNode n;if(!route_read_node(s->node,&n))return-1;u32 first=dir?n.upr_first:n.upf_first;u32 cnt=dir?n.upr_count:n.upf_count;RPROF_ADD(route_prof_relax,cnt);for(u32 i=0;i<cnt;i++){u32 aid;if(!route_read_upref(dir,first+i,&aid))return-1;struct CprArc a;if(!route_read_arc(aid,&a))return-1;u32 ecost=a.cost;if(route_query_avoid_mask){int hit=ch_arc_avoid_hit_cpr(&a);if(hit){if(!route_query_avoid_soft)continue;ecost=sat_add32(ecost>0x2aaaaaaaU?0xffffffffu:ecost*6u,600u);}}u32 v=dir?a.from:a.to;struct ChState*t=ch_state(v,1);if(!t)return-2;u32 nd=sat_add32(du,ecost);u32*dist=dir?&t->db:&t->df;if(nd<*dist){*dist=nd;if(dir)t->pb=aid;else t->pf=aid;if(!ch_heap_insert(dir,t))return-2;ch_update_meet(t);}}return 1;
}
static int route_append_coord_cost_m(s32 lat,s32 lon,u32 node,u32 cost,u32 segm){if(route_n&&route_lat[route_n-1]==lat&&route_lon[route_n-1]==lon){route_seg_cost[route_n-1]=sat_add32(route_seg_cost[route_n-1],cost);if(route_emit_arc!=ROUTE_NOARC){route_seg_arc[route_n-1]=route_emit_arc;route_seg_phys[route_n-1]=route_emit_phys;}if(node!=ROUTE_NOARC)route_node[route_n-1]=node;return 1;}if(route_n>=ROUTE_PATH_MAX)return 0;route_lat[route_n]=lat;route_lon[route_n]=lon;route_node[route_n]=node;route_seg_cost[route_n]=route_n?cost:0;route_seg_m[route_n]=route_n?segm:0;route_seg_arc[route_n]=route_n?route_emit_arc:ROUTE_NOARC;route_seg_phys[route_n]=route_n?route_emit_phys:ROUTE_NOARC;if(route_n)route_result_m=sat_add32(route_result_m,segm);route_n++;return 1;}
static int route_append_coord_cost(s32 lat,s32 lon,u32 node,u32 cost){u32 m=route_n?geo_seg_m(route_lat[route_n-1],route_lon[route_n-1],lat,lon):0;RPROF_INC(route_prof_div_fallback);return route_append_coord_cost_m(lat,lon,node,cost,m);}
static int route_append_node_cost(u32 node,u32 cost){struct CprNode n;if(!route_read_node(node,&n))return 0;return route_append_coord_cost(n.lat,n.lon,node,cost);}
static int ch_finish_begin(void){if(route_best==ROUTE_INF||route_meet==ROUTE_INF)return 0;if(route_prof_on&&!route_prof_build_ms){route_prof_build_ms=s_now_ms();route_prof_build_io=route_prof_io_bytes();}route_build_phase=RB_TRACE_F;route_build_nf=route_build_nb=route_build_arc_idx=route_build_sp=0;route_build_copy=-1;route_build_after_base=RB_UNPACK;route_base_meta_n=route_base_meta_idx=0;route_build_u=route_meet;route_n=0;route_head=0;route_result_m=0;route_build_steps=0;return 1;}
static int route_build_start_init(const struct RouteSnapCandidate*c){if(c->arc==ROUTE_NOARC){route_n=route_head=0;route_result_m=0;route_emit_arc=route_emit_phys=ROUTE_NOARC;return route_append_node_cost(c->node,0);}if(!route_read_base(c->arc,&route_build_base)||route_build_base.geom_count<2||c->geom_seg+1u>=route_build_base.geom_count)return 0;route_n=0;route_head=0;route_result_m=0;route_emit_arc=route_emit_phys=ROUTE_NOARC;if(!route_append_coord_cost(route_query_lat,route_query_lon,ROUTE_NOARC,0))return 0;if(!route_append_coord_cost(c->snap_lat,c->snap_lon,ROUTE_NOARC,0))return 0;route_emit_arc=c->arc;route_emit_phys=route_build_base.geom_first;route_build_i=c->geom_seg+1u;route_build_total=c->total_u>c->along_u?c->total_u-c->along_u:0;route_build_cum=route_build_prev_cost=0;route_build_prev_point.lat=c->snap_lat;route_build_prev_point.lon=c->snap_lon;return 1;}
static int route_build_start_point(const struct RouteSnapCandidate*c){if(c->arc==ROUTE_NOARC)return 2;if(route_build_i>=route_build_base.geom_count)return 2;struct CprPoint p;if(!route_base_point(&route_build_base,route_build_i,&p))return 0;route_build_cum=sat_add32(route_build_cum,route_geom_seg_units(&route_build_prev_point,&p));u32 cc=(route_build_i+1u==route_build_base.geom_count)?c->extra:route_cost_for_units(c->extra,route_build_cum,route_build_total),cost=cc>=route_build_prev_cost?cc-route_build_prev_cost:0;u32 node=(route_build_i+1u==route_build_base.geom_count)?c->node:ROUTE_NOARC;if(!route_append_coord_cost(p.lat,p.lon,node,cost))return 0;route_build_prev_cost=cc;route_build_prev_point=p;route_build_i++;return route_build_i>=route_build_base.geom_count?2:1;}
static int route_build_base_begin(u32 aid,const struct CprArc*a){(void)aid;if(!a||a->flags&CPR_ARC_SHORTCUT||a->left>=rh.base_edges||!route_read_base(a->left,&route_build_base)||route_build_base.geom_count<2)return 0;route_emit_arc=a->left;route_emit_phys=route_build_base.geom_first;route_build_arc=*a;route_build_i=1;route_build_total=route_build_cum=route_build_prev_cost=0;route_build_geom_cached=route_build_base.geom_count<=ROUTE_GEOM_TMP_MAX;if(!route_base_point(&route_build_base,0,&route_build_prev_point))return 0;if(route_build_geom_cached){route_geom_tmp[0]=route_build_prev_point;route_geom_cum_tmp[0]=0;}route_build_phase=RB_BASE_TOTAL;return 1;}
static struct QRec7 route_build_q7;
static int route_build_base_begin_qrec7(const struct QRec7*q){if(!q||qrec7_flags(q)&CPR_ARC_SHORTCUT||q->left>=rh.base_edges)return 0;u16 gc=qrec7_geom_count(q);if(gc<2||q->packet_off==0xffffffffu)return 0;route_build_q7=*q;memzero(&route_build_base,sizeof(route_build_base));route_build_base.geom_first=q->geom_first;route_build_base.geom_count=gc;route_build_base.flags=qrec7_base_flags(q);route_build_base.cls=qrec7_base_cls(q);route_build_base.to_state=qrec7_to(q);route_emit_arc=q->left;route_emit_phys=q->geom_first;memzero(&route_build_arc,sizeof(route_build_arc));route_build_arc.cost=q->cost;route_build_arc.to=qrec7_to(q);route_build_arc.left=q->left;route_build_i=1;route_build_total=q->right_geom;route_build_cum=route_build_prev_cost=0;route_build_geom_cached=0;u32 raw=(route_build_base.flags&CPR_ARC_GEOM_REVERSED)?gc-1u:0u,qf=0,qr=0;u16 mf=0,mr=0;if(!qadj7_packet_point(q,raw,&route_build_prev_point,&qf,&qr,&mf,&mr))return 0;route_build_phase=RB_BASE_OUTPUT;return 1;}
static int route_build_base_total_step(void){if(route_build_i>=route_build_base.geom_count){route_build_i=1;route_build_cum=route_build_prev_cost=0;if(route_build_geom_cached){route_build_prev_point=route_geom_tmp[0];RPROF_INC(route_prof_geom_reuse_arcs);RPROF_ADD(route_prof_geom_reuse_pts,route_build_base.geom_count);}else if(!route_base_point(&route_build_base,0,&route_build_prev_point))return 0;route_build_phase=RB_BASE_OUTPUT;return 1;}struct CprPoint p;if(!route_base_point(&route_build_base,route_build_i,&p))return 0;route_build_total=sat_add32(route_build_total,route_geom_seg_units(&route_build_prev_point,&p));if(route_build_geom_cached){route_geom_tmp[route_build_i]=p;route_geom_cum_tmp[route_build_i]=route_build_total;}route_build_prev_point=p;route_build_i++;return 1;}
static int route_build_finish_bases(void){if(route_repair_active){if(!route_repair_validate_anchor())return 0;route_repair_suffix_copy=1;route_build_phase=RB_REPAIR_SUFFIX;return 1;}route_build_phase=RB_DEST_INIT;return 1;}
static int route_build_base_output_step(void){if(route_build_i>=route_build_base.geom_count){route_build_phase=route_build_after_base;return 1;}struct CprPoint p;u32 cc=0,segm=0;int fast=0;if(ch_use_qadj7()){u32 raw=(route_build_base.flags&CPR_ARC_GEOM_REVERSED)?(route_build_base.geom_count-1u-route_build_i):route_build_i,qf=0,qr=0;u16 mf=0,mr=0;if(qadj7_packet_point(&route_build_q7,raw,&p,&qf,&qr,&mf,&mr)){u32 q=(route_build_base.flags&CPR_ARC_GEOM_REVERSED)?qr:qf;segm=(route_build_base.flags&CPR_ARC_GEOM_REVERSED)?mr:mf;cc=(route_build_i+1u==route_build_base.geom_count)?route_build_arc.cost:route_mul_q16(route_build_arc.cost,q);fast=1;}}else if(!route_base_point(&route_build_base,route_build_i,&p))return 0;
 if(!fast){if(ch_use_qadj7()){if(!route_base_point(&route_build_base,route_build_i,&p))return 0;}route_build_cum=sat_add32(route_build_cum,route_geom_seg_units(&route_build_prev_point,&p));cc=(route_build_i+1u==route_build_base.geom_count)?route_build_arc.cost:route_cost_for_units(route_build_arc.cost,route_build_cum,route_build_total);segm=geo_seg_m(route_build_prev_point.lat,route_build_prev_point.lon,p.lat,p.lon);RPROF_INC(route_prof_div_fallback);}else{RPROF_INC(route_prof_mfast);}u32 cost=cc>=route_build_prev_cost?cc-route_build_prev_cost:0;u32 node=(route_build_i+1u==route_build_base.geom_count)?route_build_arc.to:ROUTE_NOARC;if(!route_append_coord_cost_m(p.lat,p.lon,node,cost,segm))return 0;route_build_prev_cost=cc;route_build_prev_point=p;route_build_i++;if(route_build_i>=route_build_base.geom_count)route_build_phase=route_build_after_base;return 1;}
static int route_build_dest_init(const struct RouteSnapCandidate*c){if(c->arc==ROUTE_NOARC){route_emit_arc=route_emit_phys=ROUTE_NOARC;return 1;}if(!route_read_base(c->arc,&route_build_base)||route_build_base.geom_count<2||c->geom_seg+1u>=route_build_base.geom_count)return 0;route_emit_arc=c->arc;route_emit_phys=route_build_base.geom_first;route_build_i=1;route_build_total=c->along_u;route_build_cum=route_build_prev_cost=0;if(!route_base_point(&route_build_base,0,&route_build_prev_point))return 0;return 1;}
static int route_build_dest_point(const struct RouteSnapCandidate*c){if(c->arc==ROUTE_NOARC)return route_append_node_cost(c->node,0)?2:0;if(route_build_i<=c->geom_seg&&route_build_i<route_build_base.geom_count){struct CprPoint p;if(!route_base_point(&route_build_base,route_build_i,&p))return 0;route_build_cum=sat_add32(route_build_cum,route_geom_seg_units(&route_build_prev_point,&p));u32 cc=route_cost_for_units(c->extra,route_build_cum,route_build_total),cost=cc>=route_build_prev_cost?cc-route_build_prev_cost:0;if(!route_append_coord_cost(p.lat,p.lon,ROUTE_NOARC,cost))return 0;route_build_prev_cost=cc;route_build_prev_point=p;route_build_i++;return 1;}u32 cost=c->extra>=route_build_prev_cost?c->extra-route_build_prev_cost:0;if(!route_append_coord_cost(c->snap_lat,c->snap_lon,ROUTE_NOARC,cost))return 0;return 2;}
/* One bounded unit of CH path finalisation. Destination-side CH is multi-seeded
 * from every legal arrival-context state that may enter the snapped final road.
 * Therefore backward tracing stops at whichever seed has no parent. */
static int ch_finish_step(const struct RouteSnapCandidate*start,const struct RouteSnapCandidate*dest){route_build_steps++;if(route_prof_on&&route_build_phase>=0&&route_build_phase<15)route_prof_build_phase_steps[route_build_phase]++;switch(route_build_phase){
case RB_TRACE_F:{
  struct ChState*s=ch_state(route_build_u,0);
  if(route_repair_active){
    if(!s)return 0;
    if(s->pf==ROUTE_NOARC){int si=route_repair_start_for_node(route_build_u);if(si<0)return 0;route_repair_chosen_start=si;route_build_copy=route_build_nf-1;route_build_phase=RB_COPY_F;return 1;}
  }else if(s&&s->pf==ROUTE_NOARC&&(route_build_u==start->node||(route_start_twin_ok&&route_build_u==route_start_twin.node))){route_start_used_twin=(s->seed_flags&1u)!=0;route_build_copy=route_build_nf-1;route_build_phase=RB_COPY_F;return 1;}
  if(route_build_nf>=ROUTE_PATH_MAX||!s||s->pf==ROUTE_NOARC)return 0;u32 fr=0;if(ch_use_qadj7()){struct QRec7 q;if(!qadj7_read_qrec(s->pf,&q))return 0;fr=q.from;}else{struct CprArc a;if(!route_read_arc(s->pf,&a))return 0;fr=a.from;}ch_arc_tmp[route_build_nf++]=s->pf;route_build_u=fr;return 1;}
case RB_COPY_F:if(route_build_copy<0){if(route_mid_arc!=ROUTE_NOARC){if(route_build_nb>=ROUTE_PATH_MAX)return 0;ch_arc_path[route_build_nb++]=route_mid_arc;route_build_u=route_meet_b;}else route_build_u=route_meet;route_build_phase=RB_TRACE_B;return 1;}if(route_build_nb>=ROUTE_PATH_MAX)return 0;ch_arc_path[route_build_nb++]=ch_arc_tmp[route_build_copy--];return 1;
case RB_TRACE_B:{struct ChState*s=ch_state(route_build_u,0);if(!s||s->db==ROUTE_INF)return 0;if(s->pb==ROUTE_NOARC){route_dest_used_twin=(s->seed_flags&2u)!=0;route_build_phase=RB_START_INIT;return 1;}if(route_build_nb>=ROUTE_PATH_MAX)return 0;u32 to=0;if(ch_use_qadj7()){struct QRec7 q;if(!qadj7_read_qrec(s->pb,&q))return 0;to=qrec7_to(&q);}else{struct CprArc a;if(!route_read_arc(s->pb,&a))return 0;to=a.to;}ch_arc_path[route_build_nb++]=s->pb;route_build_u=to;}return 1;
case RB_START_INIT:{const struct RouteSnapCandidate*rs=route_repair_active?(route_repair_chosen_start>=0&&route_repair_chosen_start<route_repair_start_n?&route_repair_start[route_repair_chosen_start]:0):(route_start_used_twin?&route_start_twin:start);if(!rs||!route_build_start_init(rs))return 0;route_build_phase=RB_START_POINTS;return 1;}
case RB_START_POINTS:{const struct RouteSnapCandidate*rs=route_repair_active?&route_repair_start[route_repair_chosen_start]:(route_start_used_twin?&route_start_twin:start);int r=route_build_start_point(rs);if(!r)return 0;if(r==2)route_build_phase=RB_UNPACK;return 1;}
case RB_UNPACK:
  if(route_build_sp){u32 x=ch_unpack_stack[--route_build_sp];if(ch_use_qadj7()){struct QRec7 q;if(!qadj7_read_qrec(x,&q))return 0;if(qrec7_flags(&q)&CPR_ARC_SHORTCUT){if(route_build_sp+2>ROUTE_PATH_MAX)return 0;ch_unpack_stack[route_build_sp++]=q.right_geom;ch_unpack_stack[route_build_sp++]=q.left;return 1;}if(route_base_meta_n>=ROUTE_PATH_MAX)return 0;route_base_meta[route_base_meta_n++]=q;return 1;}else{struct CprArc a;if(!route_read_arc(x,&a))return 0;if(a.flags&CPR_ARC_SHORTCUT){if(route_build_sp+2>ROUTE_PATH_MAX)return 0;ch_unpack_stack[route_build_sp++]=a.right;ch_unpack_stack[route_build_sp++]=a.left;return 1;}route_build_after_base=RB_UNPACK;return route_build_base_begin(x,&a)?1:0;}}
  if(route_build_arc_idx<route_build_nb){ch_unpack_stack[route_build_sp++]=ch_arc_path[route_build_arc_idx++];return 1;}
  if(ch_use_qadj7()){route_base_meta_idx=0;route_build_phase=RB_BASE_NEXT;return 1;}
  return route_build_finish_bases();
case RB_BASE_NEXT:if(route_base_meta_idx<route_base_meta_n){route_build_after_base=RB_BASE_NEXT;return route_build_base_begin_qrec7(&route_base_meta[route_base_meta_idx++])?1:0;}return route_build_finish_bases();
case RB_BASE_TOTAL:return route_build_base_total_step()?1:0;
case RB_BASE_OUTPUT:{int n=ch_use_qadj7()?16:1;while(n--){if(!route_build_base_output_step())return 0;if(route_build_phase!=RB_BASE_OUTPUT)break;}return 1;}
case RB_DEST_INIT:{const struct RouteSnapCandidate*rd=(!route_repair_active&&route_dest_used_twin)?&route_dest_twin:dest;if(!route_build_dest_init(rd))return 0;route_build_phase=RB_DEST_POINTS;return 1;}
case RB_DEST_POINTS:{const struct RouteSnapCandidate*rd=(!route_repair_active&&route_dest_used_twin)?&route_dest_twin:dest;int r=route_build_dest_point(rd);if(!r)return 0;if(r==2){u32 spen=route_start_used_twin?route_start_pen1:route_start_pen0;route_result_cost=route_best>spen?route_best-spen:route_best;route_build_phase=RB_DONE;return route_n>0?2:0;}return 1;}
case RB_REPAIR_SUFFIX:return route_repair_suffix_step();
case RB_DONE:return route_n>0?2:0;default:return 0;}}

static u32 route_used_bytes(void){return chbucket_n*4u+chst_n*(u32)sizeof(struct ChState)+(chhf_n+chhb_n+2u)*4u;}
static void route_debug_summary(const char*tag){if(!pref.debug)return;char b[256];b[0]=0;appendstr(b,sizeof(b),tag);appendstr(b,sizeof(b)," ALG=CH4 STATES=");append_int(b,sizeof(b),(int)chst_n);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)chst_cap);appendstr(b,sizeof(b)," EXP=");append_int(b,sizeof(b),(int)route_expanded);appendstr(b,sizeof(b)," HEAP=");append_int(b,sizeof(b),(int)chheap_peak);appendstr(b,sizeof(b)," USEDKB=");append_int(b,sizeof(b),(int)(route_used_bytes()>>10));appendstr(b,sizeof(b)," ARENAKB=");append_int(b,sizeof(b),(int)(route_arena_bytes>>10));appendstr(b,sizeof(b)," AVAILKB=");append_int(b,sizeof(b),(int)route_mem_avail_kb);appendstr(b,sizeof(b)," SLICES=");append_int(b,sizeof(b),(int)route_sched_slices);appendstr(b,sizeof(b)," YIELD=");append_int(b,sizeof(b),(int)route_sched_yields);appendstr(b,sizeof(b)," BUILD=");append_int(b,sizeof(b),(int)route_build_steps);debug_log(STATE_LOG,b);if(!route_prof_on)return;u32 now=s_now_ms(),wall=now-route_prof_start_ms,pre=route_prof_query_ms?route_prof_query_ms-route_prof_start_ms:wall,query=route_prof_query_ms?(route_prof_build_ms?route_prof_build_ms-route_prof_query_ms:now-route_prof_query_ms):0,build=route_prof_build_ms?now-route_prof_build_ms:0,cpu=route_prof_cpu_ms;if(route_prof_slice_ms)cpu+=now-route_prof_slice_ms;u32 io=route_prof_io_bytes(),preio=route_prof_pre_io,qio=route_prof_build_io>=preio?route_prof_build_io-preio:0,bio=io>=route_prof_build_io?io-route_prof_build_io:0;b[0]=0;appendstr(b,sizeof(b),"ROUTE PROF WALLMS=");append_int(b,sizeof(b),(int)wall);appendstr(b,sizeof(b)," PREMS=");append_int(b,sizeof(b),(int)pre);appendstr(b,sizeof(b)," QUERYMS=");append_int(b,sizeof(b),(int)query);appendstr(b,sizeof(b)," BUILDMS=");append_int(b,sizeof(b),(int)build);appendstr(b,sizeof(b)," CPUMS=");append_int(b,sizeof(b),(int)cpu);appendstr(b,sizeof(b)," RELAX=");append_int(b,sizeof(b),(int)route_prof_relax);appendstr(b,sizeof(b)," PATH=");append_int(b,sizeof(b),route_n);appendstr(b,sizeof(b)," PREKB=");append_int(b,sizeof(b),(int)(preio>>10));appendstr(b,sizeof(b)," QKB=");append_int(b,sizeof(b),(int)(qio>>10));appendstr(b,sizeof(b)," BKB=");append_int(b,sizeof(b),(int)(bio>>10));debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"CPR PROF N=");append_int(b,sizeof(b),(int)route_prof_n_hit);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)route_prof_n_miss);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)(route_prof_n_bytes>>10));appendstr(b,sizeof(b)," B=");append_int(b,sizeof(b),(int)route_prof_b_hit);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)route_prof_b_miss);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)(route_prof_b_bytes>>10));appendstr(b,sizeof(b)," A=");append_int(b,sizeof(b),(int)route_prof_a_hit);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)route_prof_a_miss);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)(route_prof_a_bytes>>10));appendstr(b,sizeof(b)," G=");append_int(b,sizeof(b),(int)route_prof_g_hit);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)route_prof_g_miss);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)(route_prof_g_bytes>>10));appendstr(b,sizeof(b)," T=");append_int(b,sizeof(b),(int)route_prof_tile_reads);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)(route_prof_tile_bytes>>10));debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"CPR REF F=");for(int i=0;i<4;i++){if(i)appendstr(b,sizeof(b),i==1?" R=":(i==2?" T=":" S="));append_int(b,sizeof(b),(int)route_prof_r_hit[i]);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)route_prof_r_miss[i]);appendstr(b,sizeof(b),"/");append_int(b,sizeof(b),(int)(route_prof_r_bytes[i]>>10));}debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"QADJ PROF MODE=");append_int(b,sizeof(b),qadjmode);appendstr(b,sizeof(b)," READS=");append_int(b,sizeof(b),(int)route_prof_qadj_reads);appendstr(b,sizeof(b)," KB=");append_int(b,sizeof(b),(int)(route_prof_qadj_bytes>>10));appendstr(b,sizeof(b)," VIDXKB=");append_int(b,sizeof(b),(int)((qadjmode==7?qh7_query.index_bytes:0u)>>10));appendstr(b,sizeof(b)," MMAP=");append_int(b,sizeof(b),qadj_map_ok);appendstr(b,sizeof(b)," STALL=");append_int(b,sizeof(b),(int)route_prof_stall);appendstr(b,sizeof(b)," QMAP=");append_int(b,sizeof(b),(int)route_prof_qmap_access);appendstr(b,sizeof(b)," IDXIOKB=");append_int(b,sizeof(b),(int)(route_prof_qidx_bytes>>10));debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"QREC PROF H=");append_int(b,sizeof(b),(int)route_prof_qrec_hit);appendstr(b,sizeof(b)," M=");append_int(b,sizeof(b),(int)route_prof_qrec_miss);appendstr(b,sizeof(b)," KB=");append_int(b,sizeof(b),(int)(route_prof_qrec_bytes>>10));debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"BUILD PROF TF=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_TRACE_F]);appendstr(b,sizeof(b)," TB=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_TRACE_B]);appendstr(b,sizeof(b)," UNP=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_UNPACK]);appendstr(b,sizeof(b)," BASE=");append_int(b,sizeof(b),route_base_meta_n);appendstr(b,sizeof(b)," GT=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_BASE_TOTAL]);appendstr(b,sizeof(b)," GO=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_BASE_OUTPUT]);appendstr(b,sizeof(b)," SP=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_START_POINTS]);appendstr(b,sizeof(b)," DP=");append_int(b,sizeof(b),(int)route_prof_build_phase_steps[RB_DEST_POINTS]);debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"BUILD IO MMAPG=");append_int(b,sizeof(b),route_geom_map_ok);appendstr(b,sizeof(b)," GMAP=");append_int(b,sizeof(b),(int)route_prof_gmap_access);debug_log(STATE_LOG,b);b[0]=0;appendstr(b,sizeof(b),"BUILD ARITH FASTM=");append_int(b,sizeof(b),(int)route_prof_mfast);appendstr(b,sizeof(b)," FALLBACK=");append_int(b,sizeof(b),(int)route_prof_div_fallback);appendstr(b,sizeof(b)," ROUTEM=");append_int(b,sizeof(b),(int)route_result_m);appendstr(b,sizeof(b)," PKTPTS=");append_int(b,sizeof(b),(int)route_prof_packet_pts);debug_log(STATE_LOG,b);}
static u32 geo_seg_m(s32 la0,s32 lo0,s32 la1,s32 lo1);
static u32 route_point_d2(s32 lat,s32 lon,s32 qlat,s32 qlon){int cq=coslat_q15(lat);s32 dx=lon_scale(qlon-lon,cq),dy=qlat-lat;return square_distance(dx,dy);}
static int route_snap_car_component(u32 comp,struct RouteSnapCandidate*out){struct RouteSnapCandidate c[8];int n=route_snap_candidates(car_lat(),car_lon(),ROUTE_SNAP_D2,1,0,c,8);for(int i=0;i<n;i++){struct CprNode rn;if(route_read_node(c[i].node,&rn)&&rn.comp==comp){if(out)*out=c[i];return 1;}}return 0;}
static u32 route_compute_m(void){u32 m=0;int first=route_head;if(first<0)first=0;for(int i=first+1;i<route_n;i++){u32 d=geo_seg_m(route_lat[i-1],route_lon[i-1],route_lat[i],route_lon[i]);if(0xffffffffu-m<d)return 0xffffffffu;m+=d;}return m;}
static u32 visual_snap_project_q16(s32 ax,s32 ay,s32 bx,s32 by,u32*outd2);
static u32 visual_snap_sin2_q8(s32 vx,s32 vy,int hx,int hy);
static int route_heading_vec(int*hx,int*hy){
 int course=map_course();
 if(course<0||course>=360||gps.mph10<15)return 0;
 int k=((course+5)/10)%36;*hx=SIN36[k];*hy=COS36[k];return 1;
}
static int route_path_index_for_car(u32 snapped){
 if(route_n-route_head<2)return-1;
 s32 clat=car_lat(),clon=car_lon(),clat4=car_lat4(),clon4=car_lon4();
 int cq=coslat_q15(clat);
 int end=route_n-1;
 if(end>route_head+ROUTE_PROGRESS_LOOKAHEAD)end=route_head+ROUTE_PROGRESS_LOOKAHEAD;
 for(int i=route_head;i<=end;i++)if(route_node[i]==snapped){
  s32 dx=lon_scale(route_lon[i]-clon,cq),dy=route_lat[i]-clat;
  u32 d=square_distance(dx,dy);if(d<ROUTE_PROGRESS_D2)return i;
 }
 int hx=0,hy=0,have_h=route_heading_vec(&hx,&hy);
 u32 best=0xffffffffu;int bi=-1;
 for(int i=route_head;i<end;i++){
  if(route_lat[i]==route_lat[i+1]&&route_lon[i]==route_lon[i+1]&&i+1<end)continue;
  s32 ax=(s32)(((long long)lon_delta4(route_lon[i]*16-clon4)*cq)>>15);
  s32 ay=route_lat[i]*16-clat4;
  s32 bx=(s32)(((long long)lon_delta4(route_lon[i+1]*16-clon4)*cq)>>15);
  s32 by=route_lat[i+1]*16-clat4;
  u32 d2=0u;(void)visual_snap_project_q16(ax,ay,bx,by,&d2);
  if(d2>=ROUTE_PROGRESS_D2*256u)continue;
  u32 score=d2;
  if(have_h)score=sat_add32(score,visual_snap_sin2_q8(bx-ax,by-ay,hx,hy)*16u);
  if(score<best){best=score;bi=i;}
 }
 return bi;
}
static void route_trim_prefix(int idx){if(idx>route_head&&idx<route_n){u32 spent=0,spentm=0;for(int i=route_head+1;i<=idx;i++){spent=sat_add32(spent,route_seg_cost[i]);spentm=sat_add32(spentm,route_seg_m[i]);}route_result_cost=route_result_cost>spent?route_result_cost-spent:0;route_result_m=route_result_m>spentm?route_result_m-spentm:0;route_head=idx;if(route_node[route_head]!=ROUTE_NOARC)route_car_node=route_node[route_head];if(nav_man_idx>=0){if(route_head>=nav_man_idx){nav_maneuver_reset();if(route_status==R_READY)nav_maneuver_find();}else nav_man_m=nav_man_m>spentm?nav_man_m-spentm:0;}else if(route_status==R_READY&&route_head-nav_man_scan_head>=ROUTE_MAN_RESCAN_POINTS)nav_maneuver_find();}}
/* stores the physical-polyline key (geom_first) beside each route
 * segment.  Adherence checks are therefore RAM-only over the route window;
 * they no longer perform two CPR2 base-record reads for every segment. */
static int route_path_index_for_snap(const struct RouteSnapCandidate*c){
 if(!c||route_n-route_head<2)return-1;
 struct CprBase cb;if(!route_read_base(c->arc,&cb))return-1;
 u32 phys=cb.geom_first;int cq=coslat_q15(c->snap_lat);
 int end=route_n-1;if(end>route_head+ROUTE_PROGRESS_LOOKAHEAD)end=route_head+ROUTE_PROGRESS_LOOKAHEAD;
 u32 best=ROUTE_ARC_PROGRESS_D2*256u;int bi=-1;
 for(int i=route_head;i<end;i++){
  if(route_seg_phys[i+1]!=phys)continue;
  if(route_lat[i]==route_lat[i+1]&&route_lon[i]==route_lon[i+1]&&i+1<end)continue;
  s32 ax=(s32)(((long long)lon_delta(route_lon[i]-c->snap_lon)*cq)>>15)*16;
  s32 ay=(route_lat[i]-c->snap_lat)*16;
  s32 bx=(s32)(((long long)lon_delta(route_lon[i+1]-c->snap_lon)*cq)>>15)*16;
  s32 by=(route_lat[i+1]-c->snap_lat)*16;
  u32 d=0u;(void)visual_snap_project_q16(ax,ay,bx,by,&d);
  if(d<best){best=d;bi=i;}
 }
 return bi;
}
/* For adherence, do not blindly trust one nearest snap.  At a junction GPS
 * can make a crossing/parallel arc win by a few metres even while the car is
 * still on the planned road.  If a route-matching candidate is essentially
 * tied with the nearest component candidate, keep the route. */
static int route_snap_car_adherence(u32 comp,struct RouteSnapCandidate*out,int*path_idx){
 struct RouteSnapCandidate c[8];
 int n=route_snap_candidates(car_lat(),car_lon(),ROUTE_SNAP_D2,1,0,c,8),have=0;
 struct RouteSnapCandidate nearest;u32 nearest_d=0xffffffffu;
 int match=-1;u32 match_d=0xffffffffu,match_score=0xffffffffu;struct RouteSnapCandidate matchc;
 int hx=0,hy=0,have_h=route_heading_vec(&hx,&hy),cq=coslat_q15(car_lat());
 for(int i=0;i<n;i++){
  struct CprNode rn;if(!route_read_node(c[i].node,&rn)||rn.comp!=comp)continue;
  if(!have||c[i].d2<nearest_d){nearest=c[i];nearest_d=c[i].d2;have=1;}
 }
 if(!have)return 0;
 for(int i=0;i<n;i++){
  struct CprNode rn;if(!route_read_node(c[i].node,&rn)||rn.comp!=comp)continue;
  if(c[i].d2>nearest_d+ROUTE_ADHERE_TIE_D2)continue;
  int idx=route_path_index_for_snap(&c[i]);
  if(idx<0)continue;
  u32 score=c[i].d2;
  if(have_h&&idx+1<route_n){
   s32 vx=(s32)(((long long)lon_delta(route_lon[idx+1]-route_lon[idx])*cq)>>15)*16;
   s32 vy=(route_lat[idx+1]-route_lat[idx])*16;
   score=sat_add32(score,visual_snap_sin2_q8(vx,vy,hx,hy)>>4);
  }
  if(match<0||score<match_score||(score==match_score&&(c[i].d2<match_d||(c[i].d2==match_d&&idx<match)))){
   match=idx;match_d=c[i].d2;match_score=score;matchc=c[i];
  }
 }
 if(match>=0){if(out)*out=matchc;if(path_idx)*path_idx=match;return 1;}
 if(out)*out=nearest;if(path_idx)*path_idx=-1;return 1;
}
static int route_retarget_car(const struct RouteSnapCandidate*c){
  /* Repair the current regional leg in its original state/arc namespace.
   * Its saved suffix still ends at the exact gateway (or final destination),
   * so the remaining atlas plan stays valid. Crossing into another core or
   * failing any repair check falls back to a fresh end-to-end atlas plan. */
  if(atlas_active&&!atlas_probe&&atlas_owner(car_lat(),car_lon())!=atlas_route_region)return route_full_reroute("ATLAS REGION CHANGE");
  int was_ready=route_status==R_READY;struct CprNode n;if(!c||!route_read_node(c->node,&n)||n.comp!=route_dest_comp)return 0;
  if(was_ready){
    if(route_repair_begin(c)){route_exact_from=ROUTE_NOARC;return 1;}
    return route_full_reroute("LOCAL UNAVAILABLE");
  }
  int ok=route_repair_active?route_repair_reseed_starts():ch_retarget_start(c);
  if(!ok){if(route_repair_active)return route_full_reroute("MOVING RESEED");route_status=R_MEMORY;return 0;}
  route_start_snap=*c;route_car_node=c->node;route_offroute_checks=0;route_arc_check_tick=0;route_status=R_CALC;
  if(pref.debug)debug_log(STATE_LOG,route_repair_active?"CH4 REPAIR MOVING-START":"CH4 MOVING-START REQUERY");return 1;
}
static int route_begin_candidate(int idx){if(idx<0||idx>=route_dest_count)return 0;route_dest_idx=idx;struct CprNode car;if(!route_read_node(route_start_snap.node,&car)){route_status=R_ERROR;return 0;}if(!route_dest_has_component(&route_dest_cand[idx],car.comp))return 0;route_dest_comp=car.comp;route_rerouting=0;if(!ch_begin(&route_start_snap,&route_dest_cand[idx])){route_status=R_MEMORY;return 0;}route_status=R_CALC;return 1;}
static int route_retry_destination(void){for(int next=route_dest_idx+1;next<route_dest_count;next++){if(route_begin_candidate(next))return 1;}return 0;}
static int route_exact_snap(u32 node,struct RouteSnapCandidate*c){struct CprNode n;if(node>=rh.phys_nodes||!route_read_node(node,&n))return 0;memzero(c,sizeof(*c));c->node=node;c->arc=ROUTE_NOARC;c->snap_lat=n.lat;c->snap_lon=n.lon;return 1;}
static int route_same_endpoint(const struct RouteSnapCandidate*a,const struct RouteSnapCandidate*b){if(a->extra||a->snap_lat!=b->snap_lat||a->snap_lon!=b->snap_lon)return 0;struct CprNode source,dest;if(!route_read_node(a->node,&source)||source.lat!=a->snap_lat||source.lon!=a->snap_lon)return 0;if(a->arc==b->arc)return 1;struct CprBase base;if(!route_read_base(b->arc,&base))return 0;u32 node=ROUTE_NOARC;if(b->along_u==b->total_u)node=base.to_state;else if(!b->along_u&&!route_read_srcref(base.src_first,&node))return 0;if(node==ROUTE_NOARC||!route_read_node(node,&dest))return 0;return source.phys==dest.phys;}
/* An atlas request freezes both endpoints while it compares gateways. Snap
 * each coordinate once per regional namespace, rather than scanning the same
 * CPR geometry again for every trial. Final legs still snap the live car. */
static struct RouteSnapCandidate atlas_start_snap,atlas_start_twin,atlas_dest_snap[ROUTE_DEST_CAND_MAX];
static int atlas_start_snap_region=-2,atlas_dest_snap_region=-2,atlas_start_snap_ok=0,atlas_start_twin_ok=0,atlas_dest_snap_count=0;
static int route_query_start_snap(struct RouteSnapCandidate*out,struct RouteSnapCandidate*twin,int*has_twin){
 if(!atlas_probe)return route_snap_node_ex(car_lat(),car_lon(),out,twin,has_twin);
 if(atlas_start_snap_region!=atlas_route_region){atlas_start_snap_region=atlas_route_region;atlas_start_snap_ok=route_snap_node_ex(atlas_origin_lat,atlas_origin_lon,&atlas_start_snap,&atlas_start_twin,&atlas_start_twin_ok);}
 if(atlas_start_snap_ok){*out=atlas_start_snap;if(has_twin){*has_twin=atlas_start_twin_ok;if(atlas_start_twin_ok&&twin)*twin=atlas_start_twin;}}return atlas_start_snap_ok;
}
static int route_query_dest_snaps(s32 lat,s32 lon){
 if(!atlas_probe)return route_snap_candidates(lat,lon,ROUTE_DEST_SNAP_D2,1,1,route_dest_cand,ROUTE_DEST_CAND_MAX);
 if(atlas_dest_snap_region!=atlas_route_region){atlas_dest_snap_region=atlas_route_region;atlas_dest_snap_count=route_snap_candidates(lat,lon,ROUTE_DEST_SNAP_D2,1,1,atlas_dest_snap,ROUTE_DEST_CAND_MAX);}
 for(int i=0;i<atlas_dest_snap_count;i++)route_dest_cand[i]=atlas_dest_snap[i];return atlas_dest_snap_count;
}
static int regional_route_start(s32 dest_lat,s32 dest_lon){trip_plan_abort_active();route_repair_reset();route_prof_reset();route_arena_release();route_query_avoid_soft=0;route_dest_count=route_dest_idx=0;route_dest_comp=0;route_start_twin_ok=route_start_used_twin=route_dest_twin_ok=route_dest_used_twin=0;route_start_pen0=route_start_pen1=0;route_offroute_checks=0;route_arc_check_tick=0;route_rerouting=0;route_target_lat=dest_lat;route_target_lon=dest_lon;if(!routeok){route_status=R_NOFILE;return 0;}if(!(route_exact_from!=ROUTE_NOARC?route_exact_snap(route_exact_from,&route_start_snap):route_query_start_snap(&route_start_snap,&route_start_twin,&route_start_twin_ok))){route_status=R_NOROAD;return 0;}route_car_node=route_start_snap.node;/* at Z6 a CPR tile spans 256 coordinate units, larger than the 150-unit destination snap radius. A 3x3 neighbourhood therefore covers every geometrically legal candidate; the old 5x5 sweep only added I/O. */route_dest_count=route_exact_to!=ROUTE_NOARC?route_exact_snap(route_exact_to,&route_dest_cand[0]):route_query_dest_snaps(dest_lat,dest_lon);if(route_dest_count<1){route_status=R_NOROAD;return 0;}if(route_exact_to==ROUTE_NOARC&&route_same_endpoint(&route_start_snap,&route_dest_cand[0])){struct RouteSnapCandidate stop;memzero(&stop,sizeof(stop));stop.arc=ROUTE_NOARC;stop.node=route_start_snap.node;stop.snap_lat=route_start_snap.snap_lat;stop.snap_lon=route_start_snap.snap_lon;route_dest_cand[0]=stop;route_dest_count=1;route_start_twin_ok=0;}if(!route_arena_prepare()){route_status=R_MEMORY;return 0;}if(!route_begin_candidate(0)&&!route_retry_destination()){route_status=R_UNREACHABLE;return 0;}return 1;}
static int route_start(s32 lat,s32 lon){if(atlas_ready)return atlas_request(lat,lon);route_exact_from=route_exact_to=ROUTE_NOARC;return regional_route_start(lat,lon);}
static int route_full_reroute(const char*why){
  if(atlas_active)return atlas_request(atlas_dest_lat,atlas_dest_lon);
  s32 lat=route_target_lat,lon=route_target_lon;if(route_repair_begin_ms)route_repair_log_fallback(why);else if(pref.debug){char b[96];b[0]=0;appendstr(b,sizeof(b),"FULL REROUTE ");appendstr(b,sizeof(b),why);debug_log(STATE_LOG,b);}
  int ok=route_start(lat,lon);if(ok&&route_status==R_CALC)route_rerouting=1;return ok;
}
static int route_recover_reroute_error(void){if(atlas_active)return atlas_request(atlas_dest_lat,atlas_dest_lon);if(!route_rerouting)return 0;s32 lat=route_target_lat,lon=route_target_lon;if(pref.debug)debug_log(STATE_LOG,"CH4 REROUTE RECOVERY: FRESH QUERY");/* A fresh route is known-good and is cheap under CPR2.  If cached-side
     * rerouting ever encounters inconsistent transient state, recover
     * automatically instead of surfacing a trip/routing-data error.
     * Return 1 once recovery was attempted even if route_start selects a
     * meaningful NO ROAD/NO ROUTE/MEMORY state; do not overwrite it with the
     * generic R_ERROR in the caller. */(void)route_start(lat,lon);return 1;}
static int nav_chime_man_idx=-1;
static void route_cancel(void){trip_plan_abort_active();atlas_cancel();route_exact_from=route_exact_to=ROUTE_NOARC;route_repair_reset();ch_reset();route_arena_release();route_dest_count=route_dest_idx=0;route_dest_comp=0;route_offroute_checks=0;route_arc_check_tick=0;route_rerouting=0;route_status=R_IDLE;nav_chime_man_idx=-1;}
static int route_accept_finished_path(void){if(atlas_probe||route_exact_from!=ROUTE_NOARC)return 1;struct RouteSnapCandidate c;int idx=-1;if(!route_snap_car_adherence(route_dest_comp,&c,&idx))return 1;/* Prefer road identity when the car moved during calculation, while allowing only a very small nearest-road tie for junction/GPS ambiguity. */if(idx>=0){route_trim_prefix(idx);route_offroute_checks=0;return 1;}if(route_point_d2(route_query_lat,route_query_lon,car_lat(),car_lon())>=ROUTE_FINISH_STALE_D2){if(route_repair_active)return route_full_reroute("STALE BUILD")?0:-1;return route_retarget_car(&c)?0:-1;}idx=route_path_index_for_car(c.node);if(idx>=0){route_trim_prefix(idx);route_offroute_checks=0;}return 1;}
static int ni_passive_progress(u32 now);
static void route_progress_service(void){
 if(ni_passive_progress(hud_now_ms()))return;
    /* Geometry-tail trimming is deliberately every 100 ms frame.  It is
     * CPU-only and keeps the magenta line attached to the car immediately. */
    int gidx=route_path_index_for_car(0xfffffffeu); /* impossible node => geometry-only */
    if(gidx>=0)route_trim_prefix(gidx);
    /* Road-identity snapping touches CPR2/SD data, so do it at ~3.3 Hz.  A
     * sustained mismatch for two checks (~0.6 s) is enough to reroute now
     * that CH queries are cheap; proximity to a parallel road no longer
     * suppresses recalculation. */
    if(++route_arc_check_tick<ROUTE_ARC_CHECK_TICKS)return;route_arc_check_tick=0;
    struct RouteSnapCandidate c;int idx=-1;if(!route_snap_car_adherence(route_dest_comp,&c,&idx))return;
    if(idx>=0){route_trim_prefix(idx);route_offroute_checks=0;return;}
    if(gps.mph10<20){route_offroute_checks=0;return;}
    if(++route_offroute_checks>=ROUTE_OFFROUTE_CHECKS){route_offroute_checks=0;traffic_note_offroute_avoidance();route_retarget_car(&c);}
}
static void route_calc_moving_start_service(void){if(atlas_probe||route_exact_from!=ROUTE_NOARC)return;/* A parked car cannot meaningfully stale the start. Avoid periodic CPR2 snapping (and cache pollution) while stationary. */if(gps.mph10<20){route_tick=0;return;}/* Once a repair prefix is being reconstructed or post-build cleanup is running, finish it cleanly and let route_accept_finished_path() trim the prefix rather than discarding the completed route. */if((route_repair_active&&route_build_phase!=RB_IDLE)||route_build_phase==RB_CLEANUP)return;if(++route_tick<5)return;route_tick=0;struct RouteSnapCandidate c;if(!route_snap_car_component(route_dest_comp,&c))return;if(c.node==route_start_snap.node&&c.arc==route_start_snap.arc&&c.geom_seg==route_start_snap.geom_seg&&c.frac_q16==route_start_snap.frac_q16)return;if(route_point_d2(route_query_lat,route_query_lon,car_lat(),car_lon())>=ROUTE_CALC_STALE_D2)route_retarget_car(&c);}
static void regional_service_until(u32 deadline_ms){
  if(route_status!=R_CALC&&route_status!=R_READY)return;
  if(route_status==R_READY){if(!atlas_probe&&!rp_active)route_progress_service();return;}
  route_calc_moving_start_service();if(route_status!=R_CALC)return;route_sched_slices++;unsigned ops=0;
  while(route_status==R_CALC){
    if((ops++&(route_build_phase==RB_CLEANUP?0u:ROUTE_CLOCK_CHECK_MASK))==0u&&!time_before_u32(s_now_ms(),deadline_ms)){route_sched_yields++;break;}
    if(route_build_phase!=RB_IDLE){
      int b=route_build_phase==RB_CLEANUP?(route_cleanup_step(s_now_ms())?2:1):ch_finish_step(&route_start_snap,&route_dest_cand[route_dest_idx]);
      if(b==2){
        if(!atlas_probe&&route_build_phase==RB_DONE){
          route_build_phase=RB_CLEANUP;route_cleanup_begin(s_now_ms());continue;
        }
        route_build_phase=RB_DONE;
        int was_repair=route_repair_active,a=route_accept_finished_path();
        if(a>0){
          route_status=R_READY;route_rerouting=0;nav_maneuver_find();
          if(was_repair){route_repair_log_ready();route_debug_summary("ROUTE REPAIRED");route_repair_reset();}else route_debug_summary("ROUTE READY");
          if(!atlas_probe&&!was_repair)rp_route_ready(hud_now_ms());
          route_arena_release();
        }else if(a<0){if(!route_recover_reroute_error()){route_status=R_ERROR;route_arena_release();}}
        break;
      }
      if(!b){
        if(route_repair_active){(void)route_full_reroute("BUILD ERROR");break;}
        if(!route_recover_reroute_error()){route_status=R_ERROR;route_arena_release();}break;
      }
      continue;
    }
    int r=ch_expand_one();
    if(r==2){
      /* Atlas alternatives need an exact CH cost, not a drawable route.
       * Building every trial's geometry defeats QAD7's fast query path.
       * atlas_probe==2 requests distance only for the selected target leg. */
      if(atlas_probe==1){route_result_cost=route_best;route_result_m=0;route_status=R_READY;route_debug_summary("ATLAS COST READY");route_arena_release();break;}
      if(route_repair_active&&!route_repair_prepare_finish()){(void)route_full_reroute("LOCAL TOO COSTLY");break;}
      if(!ch_finish_begin()){
        if(route_repair_active){(void)route_full_reroute("FINISH INIT");break;}
        if(!route_recover_reroute_error()){route_status=R_ERROR;route_arena_release();}break;
      }
      continue;
    }
    if(r==0){
      if(route_repair_active){(void)route_full_reroute("NO LOCAL PATH");break;}
      if(route_query_avoid_mask&&!route_query_avoid_soft){
       route_query_avoid_soft=1;
       if(route_begin_candidate(0)||route_retry_destination())break;
      }
      if(route_retry_destination())break;route_status=R_UNREACHABLE;route_debug_summary("ROUTE UNREACHABLE");route_arena_release();break;
    }
    if(r==-2){
      if(route_repair_active){(void)route_full_reroute("LOCAL MEMORY");break;}
      route_status=R_MEMORY;route_debug_summary("ROUTE MEMORY");route_arena_release();break;
    }
    if(r<0){
      if(route_repair_active){(void)route_full_reroute("LOCAL DATA");break;}
      if(!route_recover_reroute_error()){route_status=R_ERROR;route_arena_release();}break;
    }
  }
}
#include "atlas_router.h"
static void route_service_until(u32 deadline){if(atlas_ready){atlas_service_until(deadline);if(atlas_active||route_status>=R_NOFILE)atlas_report();}else regional_service_until(deadline);}
static u32 geo_seg_m(s32 la0,s32 lo0,s32 la1,s32 lo1){int cq=coslat_q15((la0+la1)/2);u32 dx=(u32)iabs32(lon_scale(lo1-lo0,cq)),dy=(u32)iabs32(la1-la0);u32 hi=dx>dy?dx:dy,lo=dx>dy?dy:dx;u32 q=hi+((lo*3u)>>3);return udiv32(q*111u+50u,100u);}
/* Cheap navigation-only segment length. The route's authoritative remaining
 * distance still uses geo_seg_m(); this approximation is only used while
 * scanning RAM for an upcoming manoeuvre, avoiding thousands of software
 * divisions on ARMv4T. Error is comfortably below what the guidance display
 * rounds away. */
static u32 nav_seg_m(s32 la0,s32 lo0,s32 la1,s32 lo1){int cq=coslat_q15((la0+la1)/2);u32 dx=(u32)iabs32(lon_scale(lo1-lo0,cq)),dy=(u32)iabs32(la1-la0);u32 hi=dx>dy?dx:dy,lo=dx>dy?dy:dx;u32 q=hi+((lo*3u)>>3);return q+(q>>3)-(q>>6);}
static int nav_heading10(s32 la0,s32 lo0,s32 la1,s32 lo1){int cq=coslat_q15((la0+la1)/2);s32 x=lon_scale(lo1-lo0,cq),y=la1-la0;if(!x&&!y)return-1;int bi=0;s32 bd=(s32)0x80000000u;for(int k=0;k<36;k++){s32 d=x*(s32)SIN36[k]+y*(s32)COS36[k];if(d>bd){bd=d;bi=k;}}return bi*10;}
static int nav_turn_delta_from(int i,int min_idx){int a=i-1,b=i+1;if(a<min_idx)a=min_idx;u32 m=nav_seg_m(route_lat[a],route_lon[a],route_lat[i],route_lon[i]);while(a>min_idx&&m<30u){m+=nav_seg_m(route_lat[a-1],route_lon[a-1],route_lat[a],route_lon[a]);a--;}m=nav_seg_m(route_lat[i],route_lon[i],route_lat[b],route_lon[b]);while(b+1<route_n&&m<30u){m+=nav_seg_m(route_lat[b],route_lon[b],route_lat[b+1],route_lon[b+1]);b++;}int h0=nav_heading10(route_lat[a],route_lon[a],route_lat[i],route_lon[i]),h1=nav_heading10(route_lat[i],route_lon[i],route_lat[b],route_lon[b]);if(h0<0||h1<0)return 0;int d=h1-h0;while(d>180)d-=360;while(d<-180)d+=360;return d;}
static int nav_turn_delta(int i){return nav_turn_delta_from(i,route_head);}
static int nav_turn_type(int d){int a=d<0?-d:d;if(a<25)return MAN_NONE;if(a>=160)return MAN_UTURN;if(d<0)return a>=110?MAN_SHARP_LEFT:(a>=45?MAN_LEFT:MAN_SLIGHT_LEFT);return a>=110?MAN_SHARP_RIGHT:(a>=45?MAN_RIGHT:MAN_SLIGHT_RIGHT);}
/* BASE flag 4 identifies roundabout arcs; pad marks an outgoing public exit
 * at the directed arc endpoint. Count junctions, not geometry points/lanes. */
static int nav_round_info(int i,struct CprBase*b){return i>=0&&i<route_n&&route_seg_arc[i]!=ROUTE_NOARC&&route_read_base(route_seg_arc[i],b);}
static int nav_round_exit_legal(int i,const struct CprBase*b){if(i<0||i>=route_n||route_node[i]==ROUTE_NOARC)return b->pad!=0;u32 state=route_node[i];struct CprNode n;struct CprTile tile;if(!route_read_node(state,&n)||!route_find_tile(tile_div(n.lon,6),tile_div(n.lat,6),&tile))return 0;for(u32 j=0;j<tile.count;j++){u32 id;struct CprBase a;if(!route_read_ref(2,tile.first+j,&id)||!route_read_base(id,&a))return 0;if(a.flags&4)continue;for(u32 k=0;k<a.src_count;k++){u32 source;if(!route_read_srcref(a.src_first+k,&source))return 0;if(source==state)return 1;}}return 0;}
static int nav_round_scan_ex(int entry,int joined_midway,int*out_exit,int*out_idx){int exits=0;int end=entry+ROUTE_MAN_SCAN_POINTS;if(end>route_n-1)end=route_n-1;for(int j=entry+1;j<end;j++){if(route_seg_arc[j]==route_seg_arc[j+1])continue;struct CprBase in,out;if(!nav_round_info(j,&in)||!nav_round_info(j+1,&out)||!(in.flags&4))return 0;if(nav_round_exit_legal(j,&in))exits++;if(!(out.flags&4)){if(out_exit)*out_exit=joined_midway?0:(exits?exits:1);if(out_idx)*out_idx=j;return 1;}}return 0;}
static void nav_next_maneuver_find(int after_idx){
 nav_next_idx=-1;nav_next_type=MAN_NONE;nav_next_exit=0;nav_next_m=0;
 if(after_idx<0||after_idx+2>=route_n)return;
 u32 dist=0;int end=after_idx+512;if(end>route_n-1)end=route_n-1;
 for(int k=after_idx+1;k<end;k++){
  dist=sat_add32(dist,nav_seg_m(route_lat[k-1],route_lon[k-1],route_lat[k],route_lon[k]));
  if(dist>ROUTE_NEXT_MAN_MAX_M)return;
  u32 in=route_seg_phys[k],out=route_seg_phys[k+1];
  if(in==ROUTE_NOARC||out==ROUTE_NOARC)continue;
  if(route_seg_arc[k]!=route_seg_arc[k+1]){
   struct CprBase a,b;
   if(nav_round_info(k,&a)&&nav_round_info(k+1,&b)){
    int exits=0,idx=0;
    if(!(a.flags&4)&&(b.flags&4)&&nav_round_scan_ex(k,0,&exits,&idx)){
     nav_next_type=MAN_ROUNDABOUT;nav_next_idx=idx;nav_next_exit=exits;nav_next_m=dist;return;
    }
    if((a.flags|b.flags)&4)continue;
    int kind=0;
    int fork=lg_fork_turn(route_seg_arc[k],route_seg_arc[k+1],&a,&b,&kind);
    if(fork&&dist>=ROUTE_NEXT_MAN_MIN_M){nav_next_type=fork;nav_next_idx=k;nav_next_m=dist;return;}
   }
  }
  if(dist<ROUTE_NEXT_MAN_MIN_M)continue;
  int t=nav_turn_type(nav_turn_delta_from(k,after_idx));
  if(in==out&&t!=MAN_UTURN)continue;
  if(t!=MAN_NONE){nav_next_type=t;nav_next_idx=k;nav_next_exit=0;nav_next_m=dist;return;}
 }
}
static int nav_round_scan(int entry,u32 distance,int joined_midway){int exits=0,idx=0;if(!nav_round_scan_ex(entry,joined_midway,&exits,&idx))return 0;nav_man_type=MAN_ROUNDABOUT;nav_man_exit=exits;nav_man_idx=idx;nav_man_m=distance;nav_next_maneuver_find(idx);return 1;}
static void nav_maneuver_find(void){nav_maneuver_reset();if(route_status!=R_READY||route_n-route_head<3)return;nav_man_scan_head=route_head;u32 dist=0;int end=route_head+ROUTE_MAN_SCAN_POINTS;if(end>route_n-1)end=route_n-1;struct CprBase first;if(nav_round_info(route_head+1,&first)&&(first.flags&4)&&nav_round_scan(route_head,0,1))return;for(int i=route_head+1;i<end;i++){dist=sat_add32(dist,nav_seg_m(route_lat[i-1],route_lon[i-1],route_lat[i],route_lon[i]));u32 in=route_seg_phys[i],out=route_seg_phys[i+1];if(in==ROUTE_NOARC||out==ROUTE_NOARC)continue;if(route_seg_arc[i]!=route_seg_arc[i+1]){struct CprBase a,b;if(nav_round_info(i,&a)&&nav_round_info(i+1,&b)){if(!(a.flags&4)&&(b.flags&4)&&nav_round_scan(i,dist,0))return;if((a.flags|b.flags)&4)continue;
 int fork=lg_fork_turn(route_seg_arc[i],route_seg_arc[i+1],&a,&b,&nav_fork);
 if(fork){nav_man_type=fork;nav_man_idx=i;nav_man_m=dist;nav_next_maneuver_find(i);return;}
 }}int t=nav_turn_type(nav_turn_delta(i));if(in==out&&t!=MAN_UTURN)continue;if(t!=MAN_NONE){nav_man_type=t;nav_man_idx=i;nav_man_m=dist;nav_next_maneuver_find(i);return;}}}
static void qr_privacy_invalidate(void);
static int forecast_habitual_revoke(void);
#include "mobility.h"
static int ml_find_poi_at(s32 lat,s32 lon,int only_kind,u8*out_kind,s32*out_lat,s32*out_lon,char*out_name,unsigned name_cap);
static int ml_unguided_parking_target(struct MobPoint park,struct MobPoint*out);
static int ml_resolve_stop_name(struct MobPoint stop,char*out,unsigned cap);
#include "mobility_ml.h"
#include "driving_profile.h"
#include "traffic.h"
#include "prediction_engine.h"
static const char* nav_man_text(void){static char exit_text[64];
 if(nav_fork==FORK_MERGE)return ui_tr("Merge");
 if(nav_fork==FORK_EXIT)return ui_tr(nav_man_type==MAN_SLIGHT_LEFT?"Exit left":"Exit right");
 if(nav_fork)return ui_tr(nav_man_type==MAN_SLIGHT_LEFT?"Keep left":"Keep right");
 if(nav_man_type==MAN_ROUNDABOUT){if(!nav_man_exit)return ui_tr("Roundabout");copystr(exit_text,sizeof(exit_text),ui_tr("Take exit "));append_int(exit_text,sizeof(exit_text),nav_man_exit);return exit_text;}switch(nav_man_type){case MAN_SLIGHT_LEFT:return ui_tr("Slight left");case MAN_LEFT:return ui_tr("Turn left");case MAN_SHARP_LEFT:return ui_tr("Sharp left");case MAN_SLIGHT_RIGHT:return ui_tr("Slight right");case MAN_RIGHT:return ui_tr("Turn right");case MAN_SHARP_RIGHT:return ui_tr("Sharp right");case MAN_UTURN:return ui_tr("U-turn");default:return"";}}
static void append_nav_distance(char*b,unsigned cap,u32 m){if(!display_imperial()){append_metric_distance(b,cap,m,1);return;}if(m<70u){appendstr(b,cap,ui_tr("Now"));return;}if(m<1000u){u32 yd=udiv32(m*1094u+500u,1000u);yd=udiv32(yd+5u,10u)*10u;append_int(b,cap,(int)yd);appendstr(b,cap," yd");return;}u32 mi10=udiv32(m*10u+804u,1609u);append_int(b,cap,(int)(mi10/10u));appendstr(b,cap,".");char d[2]={(char)('0'+mi10%10u),0};appendstr(b,cap,d);appendstr(b,cap," mi");}
static void nav_arrow_head(int x,int y,int dx,int dy,u16 c){/* Tiny HUD arrow head. */int px=-dy,py=dx;line1(x,y,x-dx*4+px*3,y-dy*4+py*3,c,1);line1(x,y,x-dx*4-px*3,y-dy*4-py*3,c,1);}
#include "nav_roundabout.h"
static void draw_roundabout_icon(int cx,int cy){
 int clockwise=(region_flags&4)!=0;
 for(int y=0;y<23;y++)for(int x=0;x<23;x++){
  int alpha=nav_roundabout_alpha[y*23+(clockwise?x:22-x)];
  if(alpha)blend_pixel(cx+x-11,cy+y-11,C_CYAN,alpha);
 }
 /* A high-contrast count stays upright when the circulation glyph mirrors.
  * No count is invented when entering a roundabout midway. */
 if(nav_man_exit>0&&nav_man_exit<10){char n[2]={(char)('0'+nav_man_exit),0};compact_center(cx,cy-7,13,0,n,C_WHITE);}
 else if(nav_man_exit>=10&&nav_man_exit<100){
  int digits[2]={nav_man_exit/10,nav_man_exit%10};
  for(int i=0;i<2;i++)for(int y=0;y<7;y++)for(int x=0;x<5;x++){
   int a=nav_roundabout_digits[digits[i]][y*5+x];if(a)blend_pixel(cx-5+i*6+x,cy-5+y,C_WHITE,a);
  }
 }
}
static void draw_manoeuvre_icon(int cx,int cy,int t){u16 c=C_CYAN;if(t==MAN_ROUNDABOUT){draw_roundabout_icon(cx,cy);return;}if(t==MAN_UTURN){int side=(region_flags&4)?-1:1;line1(cx+side*4,cy+7,cx+side*4,cy-4,c,2);line1(cx+side*4,cy-4,cx+side,cy-7,c,2);line1(cx+side,cy-7,cx-side*5,cy-7,c,2);line1(cx-side*5,cy-7,cx-side*7,cy-4,c,2);line1(cx-side*7,cy-4,cx-side*7,cy+3,c,2);nav_arrow_head(cx-side*7,cy+3,0,1,c);return;}int left=t==MAN_SLIGHT_LEFT||t==MAN_LEFT||t==MAN_SHARP_LEFT;int slight=t==MAN_SLIGHT_LEFT||t==MAN_SLIGHT_RIGHT;int sharp=t==MAN_SHARP_LEFT||t==MAN_SHARP_RIGHT;line1(cx,cy+8,cx,cy,c,2);if(slight){int ex=cx+(left?-8:8),ey=cy-7;line1(cx,cy,ex,ey,c,2);nav_arrow_head(ex,ey,left?-1:1,-1,c);}else if(sharp){int mx=cx+(left?-4:4),my=cy-1,ex=cx+(left?-8:8),ey=cy+4;line1(cx,cy,mx,my,c,2);line1(mx,my,ex,ey,c,2);nav_arrow_head(ex,ey,left?-1:1,1,c);}else{int ex=cx+(left?-9:9),ey=cy;line1(cx,cy,ex,ey,c,2);nav_arrow_head(ex,ey,left?-1:1,0,c);}}
static u32 route_path_m(void){return sat_add32(route_result_m,atlas_future_m);}
static void append_miles(char*b,unsigned cap,u32 m){if(!display_imperial()){append_metric_distance(b,cap,m,0);return;}u32 mi10=udiv32(m*10u+804u,1609u);append_int(b,cap,(int)(mi10/10u));appendstr(b,cap,".");char d[2]={(char)('0'+mi10%10u),0};appendstr(b,cap,d);appendstr(b,cap," mi");}
static void append_eta(char*b,unsigned cap,u32 ds){u32 min=udiv32(ds+300u,600u);if(min>=60u){append_int(b,cap,(int)(min/60u));appendstr(b,cap,"h ");append_int(b,cap,(int)(min%60u));appendstr(b,cap,"min");}else{append_int(b,cap,(int)min);appendstr(b,cap," min");}}
static void append_arrival_clock(char*b,unsigned cap,u32 ds){int mt=local_clock_minutes();if(mt<0){appendstr(b,cap,"--:--");return;}u32 add=udiv32(ds+300u,600u);mt=(mt+(int)(add%1440u))%1440;char t[6];t[0]=(char)('0'+mt/600);t[1]=(char)('0'+(mt/60)%10);t[2]=':';t[3]=(char)('0'+(mt%60)/10);t[4]=(char)('0'+mt%10);t[5]=0;appendstr(b,cap,t);}
static int route_draw_head(void){
 int head=route_head;
 if(head<=0||route_n<2)return head;
 if(ni_route_branch.active&&ni_route_branch.pending&&head==traffic_begin_idx)return head;
 s32 dlat4=display_car_lat4(),dlon4=display_car_lon4();
 int cq=coslat_q15(q4_to_unit_round(dlat4));
 int lo=head>2?head-2:0;
 int hi=head<route_n-1?head:route_n-2;
 int hx=0,hy=0,have_h=route_heading_vec(&hx,&hy);
 u32 best=0xffffffffu;int best_i=head;
 for(int i=lo;i<=hi;i++){
  if(route_lat[i]==route_lat[i+1]&&route_lon[i]==route_lon[i+1]&&i<hi)continue;
  s32 ax=(s32)(((long long)lon_delta4(route_lon[i]*16-dlon4)*cq)>>15);
  s32 ay=route_lat[i]*16-dlat4;
  s32 bx=(s32)(((long long)lon_delta4(route_lon[i+1]*16-dlon4)*cq)>>15);
  s32 by=route_lat[i+1]*16-dlat4;
  u32 d2=0u;(void)visual_snap_project_q16(ax,ay,bx,by,&d2);
  u32 score=d2;
  if(have_h)score=sat_add32(score,visual_snap_sin2_q8(bx-ax,by-ay,hx,hy)*16u);
  if(score<best){best=score;best_i=i;}
 }
 return best_i;
}
static void route_draw_window_from(int head,int*ps,int*pe){int first=head+1,last=route_n-1;if(first>last){*ps=1;*pe=0;return;}if(last-first+1<=ROUTE_DRAW_MAX_SEGMENTS){*ps=first;*pe=last;return;}if(!freecam){*ps=first;*pe=first+ROUTE_DRAW_MAX_SEGMENTS-1;if(*pe>last)*pe=last;return;}s32 vl=view_lat(),vo=view_lon();int cq=coslat_q15(vl),best=first;u32 bd=0xffffffffu;for(int i=first;i<=last;i+=64){s32 dx=lon_scale(route_lon[i]-vo,cq),dy=route_lat[i]-vl;u32 d=square_distance(dx,dy);if(d<bd){bd=d;best=i;}}{s32 dx=lon_scale(route_lon[last]-vo,cq),dy=route_lat[last]-vl;u32 d=square_distance(dx,dy);if(d<bd)best=last;}int half=ROUTE_DRAW_MAX_SEGMENTS/2,s=best-half;if(s<first)s=first;int e=s+ROUTE_DRAW_MAX_SEGMENTS-1;if(e>last){e=last;s=e-ROUTE_DRAW_MAX_SEGMENTS+1;if(s<first)s=first;}*ps=s;*pe=e;}
static void route_draw_window(int*ps,int*pe){route_draw_window_from(route_head,ps,pe);}
static int route_overlay_slot(int i,int offered){
 if(offered&&ml_offer_kind==0&&i>traffic_begin_idx&&i<=traffic_join_idx&&!traffic_main_shared(i))return 1;
 if(ni_history_enabled()&&pref.diversions&&pref.nav_autonomy!=NI_MANUAL&&ni_slow_revision==traffic_route_revision&&traffic_warn&&i>ni_slow_from&&i<=ni_slow_to)return 1;
 return 0;
}
static u16 route_slot_colour(int slot,int is_cas){
 if(slot==1)return is_cas?C_ROUTE_SKIPPED_CASING:C_ROUTE_SKIPPED;
 return is_cas?C_ROUTE_CASING:C_ROUTE;
}
static int route_width_q4(int z){
 if(z<=5)return 48;  /* 3.0 px */
 if(z==6)return 60;  /* 3.75 px */
 if(z==7)return 84;  /* 5.25 px */
 if(z==8)return 116; /* 7.25 px */
 return 152;         /* 9.5 px at Z9 (nested cleanly inside 16-36 px roads) */
}
static void route_stroke_w4(const int*x,const int*y,int n,u16 col,int wid_q4,int z){
 int pad=(wid_q4>>4)+20,m=pad*256;
 for(int i=1;i<n;i++){
  if(!(i&7))render_checkpoint();
  s32 ax=x[i-1],ay=y[i-1],bx=x[i],by=y[i];
  if(!road_clip_q8(&ax,&ay,&bx,&by,-m,(MAP_TOP-pad)*256,(W+pad)*256,(MAP_BOTTOM+pad)*256))continue;
  int my=((ay+by)>>9);
  int p=road_persp_q8(my,z);
  int w=(wid_q4*p+128)>>8;if(w<32)w=32;
  map_line_q8_w4(ax,ay,bx,by,col,w);
 }
}
static void draw_future_trip_overlay(int z,int rw4,int rcas4,int passes);
static int route_car_on_head_seg(int head){
 if(head<0||head+1>=route_n)return 0;
 s32 dlat4=display_car_lat4(),dlon4=display_car_lon4();
 int cq=coslat_q15(q4_to_unit_round(dlat4));
 s32 ax=(s32)(((long long)lon_delta4(route_lon[head]*16-dlon4)*cq)>>15);
 s32 ay=route_lat[head]*16-dlat4;
 s32 bx=(s32)(((long long)lon_delta4(route_lon[head+1]*16-dlon4)*cq)>>15);
 s32 by=route_lat[head+1]*16-dlat4;
 u32 d2=0u;(void)visual_snap_project_q16(ax,ay,bx,by,&d2);
 if(ni_route_branch.active&&ni_route_branch.pending&&head==traffic_begin_idx){
  if(d2>(24u*24u))return 0;
  int hx=0,hy=0;
  if(route_heading_vec(&hx,&hy)&&visual_snap_sin2_q8(bx-ax,by-ay,hx,hy)>=64u)return 0;
  return 1;
 }
 return d2<=(56u*56u);
}
static void route_project_vertex_from(int idx,int head,int z,int*ox,int*oy){
 if(idx==head&&route_car_on_head_seg(head))map_project_q8_4(display_car_lat4(),display_car_lon4(),z,ox,oy);
 else map_project_q8(route_lat[idx],route_lon[idx],z,ox,oy);
}
static void route_project_vertex(int idx,int z,int*ox,int*oy){
 route_project_vertex_from(idx,route_head,z,ox,oy);
}
static u32 route_screen_len_q8(int x0,int y0,int x1,int y1){
 s32 dx=x1-x0,dy=y1-y0;
 s32 adx=dx<0?-dx:dx,ady=dy<0?-dy:dy;
 if(adx>32768||ady>32768){
  s32 sx=dx>>4,sy=dy>>4;
  return isqrt32((u32)(sx*sx+sy*sy))<<4;
 }
 return isqrt32((u32)(dx*dx+dy*dy));
}
/* Sleek, perspective-faithful white directional chevron strictly centred on the
 * rendered Z7-Z9 magenta route carriageway for every manoeuvre including
 * roundabout exits (v4.0). Samples the exact projected route polyline, applies
 * bounded corner filleting, and draws a symmetric notched 2-triangle automotive
 * arrowhead with subtle perspective foreshortening. */
static void draw_route_turn_chevron(int z,int rw4){
 if(z<7||route_status!=R_READY||nav_man_type==MAN_NONE)return;
 int piv=nav_man_idx;
 if(piv<=route_head||piv+1>=route_n||nav_man_m>380u)return;
 int mx,my;route_project_vertex(piv,z,&mx,&my);
 if(mx<10*256||mx>(W-10)*256||my<(MAP_TOP+10)*256||my>(MAP_BOTTOM-10)*256)return;
 int persp=road_persp_q8(my>>8,z);
 int rw_local4=(rw4*persp+128)>>8;
 if(rw_local4<34)rw_local4=34;
 /* Sleek, crisp white stem (~24% of local route width) so vivid magenta stays
  * visible on both sides of the stem even on narrow Z7/Z8 ribbons, giving a
  * dramatic ~3.5-4x flare into the inset arrowhead without protruding outside
  * the drawn route borders. */
 int sw4=(rw_local4*62+128)>>8;
 if(sw4<20)sw4=20;if(sw4>38)sw4=38;
 /* Perspective-scaled screen-space arc lengths behind & ahead of the pivot. */
 u32 want_back=(u32)rw_local4*(nav_man_type==MAN_ROUNDABOUT?38u:48u);
 u32 want_fwd=(u32)rw_local4*52u;
 if(want_back<19u*256u)want_back=19u*256u;if(want_back>32u*256u)want_back=32u*256u;
 if(want_fwd<20u*256u)want_fwd=20u*256u;if(want_fwd>34u*256u)want_fwd=34u*256u;
 int bx[12],by[12],nb=0;
 u32 acc=0;int cx=mx,cy=my;
 for(int i=piv-1;i>=route_head&&nb<12;i--){
  int nx,ny;route_project_vertex(i,z,&nx,&ny);
  u32 seg=route_screen_len_q8(cx,cy,nx,ny);
  if(!seg)continue;
  if(acc+seg>=want_back){
   int t=map_ratio_q16(want_back-acc,seg);
   bx[nb]=cx+(int)(((long long)(nx-cx)*t+32768)>>16);
   by[nb]=cy+(int)(((long long)(ny-cy)*t+32768)>>16);
   nb++;acc=want_back;break;
  }
  acc+=seg;cx=nx;cy=ny;
  bx[nb]=cx;by[nb]=cy;nb++;
 }
 int sx[28],sy[28],np=0;
 for(int i=nb-1;i>=0;i--){sx[np]=bx[i];sy[np]=by[i];np++;}
 sx[np]=mx;sy[np]=my;np++;
 acc=0;cx=mx;cy=my;
 for(int i=piv+1;i<route_n&&np<26;i++){
  int nx,ny;route_project_vertex(i,z,&nx,&ny);
  u32 seg=route_screen_len_q8(cx,cy,nx,ny);
  if(!seg)continue;
  if(acc+seg>=want_fwd){
   int t=map_ratio_q16(want_fwd-acc,seg);
   sx[np]=cx+(int)(((long long)(nx-cx)*t+32768)>>16);
   sy[np]=cy+(int)(((long long)(ny-cy)*t+32768)>>16);
   np++;acc=want_fwd;break;
  }
  acc+=seg;cx=nx;cy=ny;
  sx[np]=cx;sy[np]=cy;
  np++;
 }
 if(np<3||acc<8u*256u)return;
 int tx=sx[np-1],ty=sy[np-1];
 /* Exact screen-space centreline tangent at the arrowhead tip. */
 int tan_idx=np-2;
 while(tan_idx>0&&route_screen_len_q8(sx[tan_idx],sy[tan_idx],tx,ty)<4u*256u)tan_idx--;
 s32 sdx=tx-sx[tan_idx],sdy=ty-sy[tan_idx];
 s16 sux=0,suy=0;road_unit_vec_q8(sdx,sdy,&sux,&suy);
 if(!sux&&!suy)return;
 /* Seamless single-pass 4x4 SSAA notched arrowhead strictly inside the drawn
  * route borders (magenta fill half-width == tip_rw4 * 8, outer drawn route
  * casing edge == tip_rw4 * 8 + 288):
  * - On narrow Z7/Z8 ribbons, the arrowhead spans up to tip_rw4 * 8 + 184
  *   (still strictly inside the +288 drawn route border!) against a sleek
  *   ~1.3-1.6 px stem for an unmistakable ~3.8x wing flare.
  * - On wide Z9 ribbons, the wings nest cleanly inside the magenta fill. */
 int tip_persp=road_persp_q8(ty>>8,z);
 int tip_rw4=(rw4*tip_persp+128)>>8;
 if(tip_rw4<34)tip_rw4=34;
 /* Outer drawn route border is tip_rw4*8 + 288; keep white wings strictly
  * inside the drawn route with clean margin. */
 u32 route_outer=(u32)tip_rw4*8u+216u;
 u32 hw_q8=(u32)tip_rw4*8u+160u;
 if(tip_rw4>110)hw_q8=((u32)tip_rw4*76u+5u)/10u; /* wide Z9: inset inside magenta */
 else if(tip_rw4>85)hw_q8=(u32)tip_rw4*8u+96u;
 u32 min_hw=((u32)sw4*8u)+460u; /* dramatic >= 1.8 px crisp barb per side */
 if(hw_q8<min_hw)hw_q8=min_hw;
 if(hw_q8>route_outer)hw_q8=route_outer;
 /* Sleek classic automotive arrowhead proportions (~60 deg apex). */
 int tilt_y=map_tilt_q8>0?((iabs32(suy)*map_tilt_q8)>>8):0;
 u32 len_ratio=176u-(u32)((tilt_y*20)>>8);
 u32 head_len=(hw_q8*len_ratio+50u)/100u;
 int lx=(int)(((long long)sux*(s32)head_len+128)>>8);
 int ly=(int)(((long long)suy*(s32)head_len+128)>>8);
 s16 rux=(s16)(-suy),ruy=(s16)sux;
 int wx=(int)(((long long)rux*(s32)hw_q8+128)>>8);
 int wy=(int)(((long long)ruy*(s32)hw_q8+128)>>8);
 /* Four vertices of the crisp swept-notch arrowhead (Q8). */
 int bx1=tx-lx+wx,by1=ty-ly+wy;
 int bx2=tx-lx-wx,by2=ty-ly-wy;
 int nx0=tx-((lx*80+50)/100),ny0=ty-((ly*80+50)/100);
 /* Trim the forward end of the stem cleanly inside the arrowhead body. */
 u32 trim=(head_len*72u)/100u;
 int stx[28],sty[28],sn=np;
 for(int i=0;i<np;i++){stx[i]=sx[i];sty[i]=sy[i];}
 while(sn>2&&trim>0u){
  u32 seg=route_screen_len_q8(stx[sn-2],sty[sn-2],stx[sn-1],sty[sn-1]);
  if(seg>trim){
   int t=map_ratio_q16(seg-trim,seg);
   stx[sn-1]=stx[sn-2]+(int)(((long long)(stx[sn-1]-stx[sn-2])*t+32768)>>16);
   sty[sn-1]=sty[sn-2]+(int)(((long long)(sty[sn-1]-sty[sn-2])*t+32768)>>16);
   trim=0u;break;
  }
  trim-=seg;sn--;
 }
 /* Gentle bounded corner fillet so sharp elbows curve smoothly while remaining
  * strictly centred on the magenta route line. */
 int fx[56],fy[56],fn=0;
 u32 max_pull=(u32)rw_local4*5u;
 fx[fn]=stx[0];fy[fn]=sty[0];fn++;
 for(int i=1;i<sn-1&&fn+2<55;i++){
  u32 d0=route_screen_len_q8(stx[i-1],sty[i-1],stx[i],sty[i]);
  u32 d1=route_screen_len_q8(stx[i],sty[i],stx[i+1],sty[i+1]);
  u32 p0=d0/3u;if(p0>max_pull)p0=max_pull;
  u32 p1=d1/3u;if(p1>max_pull)p1=max_pull;
  if(d0>=256u&&d1>=256u&&p0>=64u&&p1>=64u){
   int t0=map_ratio_q16(p0,d0),t1=map_ratio_q16(p1,d1);
   int qx=stx[i]+(int)(((long long)(stx[i-1]-stx[i])*t0+32768)>>16);
   int qy=sty[i]+(int)(((long long)(sty[i-1]-sty[i])*t0+32768)>>16);
   int rx=stx[i]+(int)(((long long)(stx[i+1]-stx[i])*t1+32768)>>16);
   int ry=sty[i]+(int)(((long long)(sty[i+1]-sty[i])*t1+32768)>>16);
   fx[fn]=qx;fy[fn]=qy;fn++;
   fx[fn]=(qx+stx[i]*2+rx+2)>>2;fy[fn]=(qy+sty[i]*2+ry+2)>>2;fn++;
   fx[fn]=rx;fy[fn]=ry;fn++;
  }else{
   fx[fn]=stx[i];fy[fn]=sty[i];fn++;
  }
 }
 fx[fn]=stx[sn-1];fy[fn]=sty[sn-1];fn++;
 /* Crisp pure-white inset arrow directly on the saturated magenta route ribbon:
  * maximum contrast with zero dark halo bloat inside the route borders. */
 map_mask_begin(2);map_mask_select(4);
 for(int i=1;i<fn;i++)map_line_q8_w4(fx[i-1],fy[i-1],fx[i],fy[i],0xffff,sw4);
 map_arrow_head_q8(tx,ty,bx1,by1,nx0,ny0,bx2,by2,0xffff);
 map_mask_end();
}
static void draw_route_overlay(int z){
 if(rp_active&&(rp_mode==2||rp_mode==3||rp_mode==5)){rp_draw_routes(z);return;}
 if(route_status!=R_READY||route_n-route_head<2)return;
 int head=route_draw_head();
 int s,e;route_draw_window_from(head,&s,&e);if(s>e)return;
 int offered=traffic_offer_valid();
 int rw4=route_width_q4(z),rcas4=z>=6?18:12;
 if(freecam_returning()&&rw4<56)rw4=56;
 int passes=(z>=5||freecam_returning())?2:1;
 const s32*atlas_la=0,*atlas_lo=0;
 int atlas_pts=(z<=3||freecam_returning())?rp_atlas_tail_points(&atlas_la,&atlas_lo,route_lat[e],route_lon[e]):0;
 draw_future_trip_overlay(z,rw4,rcas4,passes);
 for(int pass=0;pass<passes;pass++){
  int is_cas=(passes==2&&pass==0);
  int slot=route_overlay_slot(s,offered);
  int x[255],y[255],n=1;
  route_project_vertex_from(s-1,head,z,&x[0],&y[0]);
  map_mask_begin(is_cas?MAP_MASK_ROUTE_CASING:2);map_mask_select(slot);
  for(int i=s;i<=e;i++){
   if(!(i&31))render_checkpoint();
   int next=route_overlay_slot(i,offered);
   if(next!=slot){
    if(n>1){
     u16 c=route_slot_colour(slot,is_cas);
     route_stroke_w4(x,y,n,c,is_cas?rw4+rcas4*2:rw4,z);
    }
    x[0]=x[n-1];y[0]=y[n-1];n=1;slot=next;map_mask_select(slot);
   }
   map_project_q8(route_lat[i],route_lon[i],z,&x[n],&y[n]);
   if(!is_cas){
    int visible=!((x[n-1]<-20*256&&x[n]<-20*256)||(x[n-1]>(W+20)*256&&x[n]>(W+20)*256)||(y[n-1]<(MAP_TOP-3)*256&&y[n]<(MAP_TOP-3)*256)||(y[n-1]>(MAP_BOTTOM+3)*256&&y[n]>(MAP_BOTTOM+3)*256));
    int label_route=z>6||(!freecam&&
     x[n-1]>-2048*256&&x[n-1]<2048*256&&y[n-1]>-2048*256&&y[n-1]<2048*256&&
     x[n]>-2048*256&&x[n]<2048*256&&y[n]>-2048*256&&y[n]<2048*256);
    if(visible&&label_route&&ndrive_route_segs<DRIVE_ROUTE_SEGS){
     struct DriveRouteSeg*r=&drive_route_segs[ndrive_route_segs++];r->x0=(s16)(x[n-1]>>8);r->y0=(s16)(y[n-1]>>8);r->x1=(s16)(x[n]>>8);r->y1=(s16)(y[n]>>8);
    }
   }
   n++;if(n==255){
    u16 c=route_slot_colour(slot,is_cas);
    route_stroke_w4(x,y,n,c,is_cas?rw4+rcas4*2:rw4,z);
    x[0]=x[n-1];y[0]=y[n-1];n=1;
   }
  }
  if(n>1){
   u16 c=route_slot_colour(slot,is_cas);
   route_stroke_w4(x,y,n,c,is_cas?rw4+rcas4*2:rw4,z);
  }
  if(atlas_pts>=2){
   u16 c=is_cas?C_ROUTE_CASING:C_ROUTE;
   int wid=is_cas?rw4+rcas4*2:rw4;
   int an=0;
   for(int i=0;i<atlas_pts;i++){
    if(!(i&31))render_checkpoint();
    map_project_q8(atlas_la[i],atlas_lo[i],z,&x[an],&y[an]);
    an++;
    if(an==255){route_stroke_w4(x,y,an,c,wid,z);x[0]=x[an-1];y[0]=y[an-1];an=1;}
   }
   if(an>1)route_stroke_w4(x,y,an,c,wid,z);
  }
  if(!is_cas&&offered){
   int phase=0,px,py;map_mask_select(2);
   map_project_q8(traffic_path[0].lat,traffic_path[0].lon,z,&px,&py);
   for(int i=1;i<traffic_offer_n;i++){
    if(!(i&31))render_checkpoint();int nx,ny;
    map_project_q8(traffic_path[i].lat,traffic_path[i].lon,z,&nx,&ny);
    if(!traffic_shared_alt[i])map_dash_segment(px,py,nx,ny,C_ROUTE_DIVERSION,&phase);else phase=0;
    px=nx;py=ny;
   }
  }
  map_mask_end();
 }
 draw_route_turn_chevron(z,rw4);
}
/* Labels remain a *screen-space overlay* over the perspective road drawing;
 * unlike map geometry the bitmap font is never stretched or rotated. */
static int drive_iabs(int x){return x<0?-x:x;}
static int drive_label_eq(const char*a,const char*b){while(*a&&*b&&upc(*a)==upc(*b)){a++;b++;}return *a==*b;}
static int drive_label_cmp(const char*a,const char*b){
  while(*a&&*b){int ca=upc(*a),cb=upc(*b);if(ca!=cb)return ca-cb;a++;b++;}
  return (int)(u8)*a-(int)(u8)*b;
}
static void label_track_reset(void){
  nlabel_tracks=0;label_track_zoom=-1;label_track_freecam=-1;
  label_track_vlat=0;label_track_vlon=0;label_track_now=0;
}
static struct LabelTrack*label_track_find(const char*name){
  for(int i=0;i<nlabel_tracks;i++)if(drive_label_eq(label_tracks[i].name,name))return &label_tracks[i];
  return 0;
}
static int label_track_bonus(const struct LabelTrack*tr,u32 now){
  if(!tr)return 0;
  if(tr->active)return (now-tr->shown_ms<LABEL_MIN_DWELL_MS)?-LABEL_DWELL_BONUS:-LABEL_ACTIVE_BONUS;
  if(now-tr->lost_ms<LABEL_COOLDOWN_MS)return LABEL_COOLDOWN_PENALTY;
  return 0;
}
static void display_car_screen_xy(int z,int*x,int*y);
static void drive_label_prepare(int z){
  ndrive_labels=ndrive_route_segs=0;drive_turn_valid=0;
  u32 now=hud_now_ms();
  s32 vl=view_lat(),vo=view_lon();
  if(z!=label_track_zoom||freecam!=label_track_freecam||
     iabs32(vl-label_track_vlat)>2000||iabs32(vo-label_track_vlon)>2000||
     now<label_track_now||(label_track_now&&now-label_track_now>5000u)){
    nlabel_tracks=0;
  }
  label_track_zoom=z;label_track_freecam=freecam;
  label_track_vlat=vl;label_track_vlon=vo;label_track_now=now;
  /* Prune expired cooldown entries so the bounded table stays clean. */
  int keep=0;
  for(int i=0;i<nlabel_tracks;i++){
    if(label_tracks[i].active||now-label_tracks[i].lost_ms<LABEL_COOLDOWN_MS){
      if(keep!=i)label_tracks[keep]=label_tracks[i];
      keep++;
    }
  }
  nlabel_tracks=keep;
  crop_car_valid=z>6&&gps.fix;
  if(crop_car_valid)display_car_screen_xy(z,&crop_car_x,&crop_car_y);
  if(!freecam&&route_status==R_READY&&nav_man_type!=MAN_NONE&&
     nav_man_idx>=route_head&&nav_man_idx<route_n){
    world_to_screen(route_lat[nav_man_idx],route_lon[nav_man_idx],z,&drive_turn_x,&drive_turn_y);
    drive_turn_valid=drive_turn_x>=0&&drive_turn_x<W&&drive_turn_y>=76&&drive_turn_y<215;
  }
}
static int drive_label_score(int x,int y,int kind,int prio){
  /* A one-step map-priority advantage always beats a position advantage.
   * Within equal priority, favour names nearer the useful driving area. */
  int s=prio*1024 + drive_iabs(y-184)*2 + drive_iabs(x-view_anchor_x());
  if(kind==3)s-=34;else if(kind==4)s-=18;
  if(drive_turn_valid){
    /* Smooth linear ramp avoids a sudden 76-point jump at the turn box rim. */
    int dx=drive_iabs(x-drive_turn_x),dy=drive_iabs(y-drive_turn_y);
    if(dx<96&&dy<44){
      int fx=96-dx,fy=44-dy;
      int bonus=(76*fx*fy)/(96*44);
      s-=bonus;
    }
  }
  return s;
}
static int drive_label_primary(const struct DriveLabel*d){
  /* Already-visible labels keep Pass-0 status so drifting across the far-field
   * band never triggers an abrupt demotion or competition flicker. */
  if(d->was_active)return 1;
  return d->prio<=159 && (d->y>=124||d->prio<=31) &&
         (d->y>=151||d->prio<=79);
}
static void drive_label_add_ex(int x,int y,s32 lat4,s32 lon4,int has_geo,
                               int kind,int prio,const char*name,
                               int cropped,int vertical,int seg_dx,int seg_dy,
                               int pref_side,int force_lock){
  const struct LabelTrack*tr=label_track_find(name);
  /* Hard re-entry debounce: a label that just exited or lost a collision stays
   * quietly off for LABEL_COOLDOWN_MS rather than strobing back on jitter. */
  if(tr&&!tr->active&&label_track_now-tr->lost_ms<LABEL_COOLDOWN_MS)return;
  int was_active=(tr&&tr->active)?1:0;
  int anchor_locked=force_lock;
  if(!cropped&&was_active&&has_geo&&tr->has_geo&&
     iabs32(lat4-tr->lat4)<=256&&iabs32(lon4-tr->lon4)<=256){
    anchor_locked=1;
  }
  int score=drive_label_score(x,y,kind,prio)+label_track_bonus(tr,label_track_now);
  if(anchor_locked)score-=LABEL_ANCHOR_BONUS;

  int at=ndrive_labels;
  /* Keep distant close-zoom anchors (and locked vs fallback anchors) separate
   * so a blocked preferred anchor can cleanly fall back without losing stability. */
  for(int i=0;i<ndrive_labels;i++){
    struct DriveLabel*d=&drive_labels[i];
    if(!drive_label_eq(d->name,name))continue;
    if(anchor_locked!=(int)d->anchor_locked)continue;
    if(cropped&&(drive_iabs(x-d->x)>48||drive_iabs(y-d->y)>32))continue;
    if(score>=d->score)return;
    at=i;break;
  }
  if(at==ndrive_labels){
    if(at<DRIVE_LABEL_CANDIDATES)ndrive_labels++;
    else{
      at=0;
      for(int i=1;i<DRIVE_LABEL_CANDIDATES;i++)if(drive_labels[i].score>drive_labels[at].score)at=i;
      if(score>=drive_labels[at].score)return;
    }
  }
  struct DriveLabel*d=&drive_labels[at];
  copystr(d->name,sizeof(d->name),name);
  d->lat4=lat4;d->lon4=lon4;d->has_geo=(u8)(has_geo!=0);
  d->x=(s16)x;d->y=(s16)y;
  d->seg_dx=(s16)(seg_dx>32767?32767:seg_dx);
  d->seg_dy=(s16)(seg_dy>32767?32767:seg_dy);
  d->pref_side=(signed char)pref_side;
  d->kind=(u8)kind;d->prio=(u8)prio;d->score=score;
  d->vertical=(u8)vertical;
  d->was_active=(u8)was_active;
  d->anchor_locked=(u8)(anchor_locked!=0);
}
static void drive_label_offer_geo_q4(int x,int y,s32 lat4,s32 lon4,int has_geo,int kind,int prio,const char*name){
  if(freecam||!name||!name[0])return;
  if(kind>=6){poi_offer_at(x,y,kind,prio,q4_to_unit_round(lat4),q4_to_unit_round(lon4),has_geo);return;}
  if(roadctx.valid&&roadctx.street[0]&&drive_label_eq(name,roadctx.street))return;
  const struct LabelTrack*tr=label_track_find(name);
  int active=(tr&&tr->active);
  int w=textw(name,1),x0=x-w/2;
  /* Schmitt-trigger bounds: stricter entry margin prevents newly arriving
   * labels from strobing on edge jitter; active labels stay until cleanly clear. */
  int xpad=active?6:12,ytop=active?76:84,ybot=active?204:198;
  if(x0<xpad||x0+w>W-xpad||y<ytop||y>ybot)return;
  int car_x=active?26:33,car_y=active?24:31;
  if(drive_iabs(x-view_anchor_x())<car_x&&y>view_anchor_y()-car_y)return; /* car/near road */
  drive_label_add_ex(x,y,lat4,lon4,has_geo,kind,prio,name,0,0,0,0,0,0);
}
static void drive_label_offer_geo(int x,int y,s32 lat,s32 lon,int has_geo,int kind,int prio,const char*name){
  drive_label_offer_geo_q4(x,y,lat*16,lon*16,has_geo,kind,prio,name);
}
static void drive_label_offer(int x,int y,int kind,int prio,const char*name){
  drive_label_offer_geo(x,y,0,0,0,kind,prio,name);
}
static int map_clip_outside(int x,int y,int left,int top,int right,int bottom){
  return (x<left?1:x>right?2:0)|(y<top?4:y>bottom?8:0);
}
/* Screen-space clipping also handles a crossing with both endpoints offscreen.
 * Projected coordinates are bounded before clipping, so products fit in int. */
static int map_clip_segment(int*x0,int*y0,int*x1,int*y1,int left,int top,int right,int bottom){
  int a=map_clip_outside(*x0,*y0,left,top,right,bottom);
  int b=map_clip_outside(*x1,*y1,left,top,right,bottom);
  while(a|b){
    if(a&b)return 0;
    int x,y,out=a?a:b;
    if(out&12){y=out&4?top:bottom;x=*x0+(*x1-*x0)*(y-*y0)/(*y1-*y0);}
    else{x=out&1?left:right;y=*y0+(*y1-*y0)*(x-*x0)/(*x1-*x0);}
    if(a){*x0=x;*y0=y;a=map_clip_outside(x,y,left,top,right,bottom);}
    else{*x1=x;*y1=y;b=map_clip_outside(x,y,left,top,right,bottom);}
  }
  return 1;
}
static void crop_label_from_path(const int*x,const int*y,int n,int cls,const u8*meta,
                                 const u8*pts,s32 base_lat4,s32 base_lon4,int viewz){
  char name[113];
  for(int i=0;i<meta[4];i++)name[i]=(char)meta[5+i];
  name[meta[4]]=0;
  if(!name[0])return;
  const struct LabelTrack*tr=label_track_find(name);
  int active=(tr&&tr->active);
  int min_len=active?12:20;
  int best=min_len-1,best_i=-1,ax=0,ay=0,seg_dx=0,seg_dy=0,vertical=0;
  int bottom=freecam?MAP_BOTTOM-21:HUD_BOTTOM_Y-17;
  for(int i=1;i<n;i++){
    int x0=x[i-1]>>8,y0=y[i-1]>>8,x1=x[i]>>8,y1=y[i]>>8;
    if(!map_clip_segment(&x0,&y0,&x1,&y1,10,51,W-11,bottom))continue;
    int dx=drive_iabs(x1-x0),dy=drive_iabs(y1-y0);
    int length=dx>dy?dx+dy/2:dy+dx/2;
    if(length>best){best=length;best_i=i;ax=(x0+x1)/2;ay=(y0+y1)/2;seg_dx=dx;seg_dy=dy;vertical=dy>dx;}
  }
  if(best_i<0)return;
  /* Compute the exact Q4 world coordinate on segment best_i projecting to (ax,ay)
   * so once placed, this street name stays bolted to the road across frames. */
  s32 alat4=0,alon4=0;int has_geo=0;
  if(pts){
    u32 lx0=rd16(pts+(best_i-1)*4),ly0=rd16(pts+(best_i-1)*4+2);
    u32 lx1=rd16(pts+best_i*4),ly1=rd16(pts+best_i*4+2);
    s32 la0=base_lat4+(s32)(ly0+(ly0>=2048)),lo0=base_lon4+(s32)(lx0+(lx0>=2048));
    s32 la1=base_lat4+(s32)(ly1+(ly1>=2048)),lo1=base_lon4+(s32)(lx1+(lx1>=2048));
    int sdx=(x[best_i]-x[best_i-1])>>8,sdy=(y[best_i]-y[best_i-1])>>8;
    int t_q12=2048;
    if(map_tilt_q8>0&&(drive_iabs(sdx)>24||drive_iabs(sdy)>24)){
      int lo=0,hi=4096;
      for(int it=0;it<8;it++){
        int mid=(lo+hi)>>1;
        s32 ml=la0+(s32)(((long long)(la1-la0)*mid+2048)>>12);
        s32 mo=lo0+(s32)(((long long)(lo1-lo0)*mid+2048)>>12);
        int qx,qy;map_project_q8_4(ml,mo,viewz,&qx,&qy);
        long long d=(long long)(qx-ax*256)*sdx+(long long)(qy-ay*256)*sdy;
        if(d<0)lo=mid;else hi=mid;
      }
      t_q12=(lo+hi)>>1;
    }else if(drive_iabs(sdx)>=drive_iabs(sdy)&&sdx!=0){
      t_q12=(int)(((long long)(ax-(x[best_i-1]>>8))*4096)/sdx);
    }else if(sdy!=0){
      t_q12=(int)(((long long)(ay-(y[best_i-1]>>8))*4096)/sdy);
    }
    if(t_q12<0)t_q12=0;if(t_q12>4096)t_q12=4096;
    alat4=la0+(s32)(((long long)(la1-la0)*t_q12+2048)>>12);
    alon4=lo0+(s32)(((long long)(lo1-lo0)*t_q12+2048)>>12);
    /* Project back once so Frame 1 already sits on the true perspective road
     * point with zero jump to Frame 2's locked world projection. */
    int qx,qy;map_project_q8_4(alat4,alon4,viewz,&qx,&qy);
    ax=(qx+128)>>8;ay=(qy+128)>>8;
    has_geo=1;
  }
  drive_label_add_ex(ax,ay,alat4,alon4,has_geo,2,24+cls*4,name,1,vertical,seg_dx,seg_dy,
                     active?tr->side:0,0);
}
static int drive_label_hits_route_pad(int x0,int y0,int x1,int y1,int cropped,int pad){
  /* Segment rectangles are recorded while the route is already being drawn,
   * avoiding a second route projection pass or map-data access. */
  for(int i=0;i<ndrive_route_segs;i++){
    const struct DriveRouteSeg*r=&drive_route_segs[i];
    int rx0=r->x0<r->x1?r->x0:r->x1;
    int rx1=r->x0>r->x1?r->x0:r->x1;
    int ry0=r->y0<r->y1?r->y0:r->y1;
    int ry1=r->y0>r->y1?r->y0:r->y1;
    if(x1+pad>=rx0&&x0-pad<=rx1&&y1+pad>=ry0&&y0-pad<=ry1){
      if(!cropped)return 1;
      int ax=r->x0,ay=r->y0,bx=r->x1,by=r->y1;
      if(map_clip_segment(&ax,&ay,&bx,&by,x0-pad,y0-pad,x1+pad,y1+pad))return 1;
    }
  }
  return 0;
}
static int drive_label_hits_route(int x0,int y0,int x1,int y1,int cropped){
  return drive_label_hits_route_pad(x0,y0,x1,y1,cropped,5);
}
static int crop_label_hits_hud(int x0,int y0,int x1,int y1);
static int crop_label_repeats_hud(const char*name);
static int crop_label_covers_point_pad(int x0,int y0,int x1,int y1,int x,int y,int pad){
  return x1>=x-pad&&x0<=x+pad&&y1>=y-pad&&y0<=y+pad;
}
static int crop_label_draw(const struct DriveLabel*d,int z,signed char*out_side){
  if(crop_label_repeats_hud(d->name))return 0;
  int w=textw(d->name,1);
  int xpad=z>=9?18:(z==8?14:10);
  int ypad=z>=9?18:(z==8?15:13);
  int car_pad=d->was_active?13:17;
  int route_pad=d->was_active?3:6;
  int base_extra=d->was_active?0:4;
  int sides[2]={d->pref_side==1?1:-1,d->pref_side==1?-1:1};
  for(int si=0;si<2;si++){
    int side=sides[si];
    /* Flipping away from a locked side requires generous clearance so a label
     * never ping-pongs into a razor-thin gap near a screen edge or neighbour. */
    int extra_pad=(si==1&&d->pref_side!=0)?6:base_extra;
    int x0=d->x-w/2+(d->vertical?side*(w/2+xpad):0);
    if(!d->vertical){if(x0<7)x0=7;if(x0+w>W-7)x0=W-7-w;}
    int y0=d->y-6+(d->vertical?0:side*ypad),x1=x0+w,y1=y0+13;
    if(crop_car_valid&&crop_label_covers_point_pad(x0,y0,x1,y1,crop_car_x,crop_car_y,car_pad))continue;
    if(freecam&&crop_label_covers_point_pad(x0,y0,x1,y1,MAP_ANCHOR_X,FREECAM_ANCHOR_Y,car_pad))continue;
    if(crop_label_hits_hud(x0,y0,x1,y1)||drive_label_hits_route_pad(x0,y0,x1,y1,1,route_pad))continue;
    if(!label_space_free_ex(x0-2,y0-2,x1+2,y1+1,1,extra_pad))continue;
    text(x0+1,y0+1,d->name,C_BG,1);
    text(x0,y0,d->name,map_label_primary(),1);
    if(out_side)*out_side=(signed char)side;
    return 1;
  }
  return 0;
}
/* Re-project each currently active close-zoom label's locked world coordinate
 * so the road name moves smoothly with the asphalt instead of jumping between
 * clipped segment midpoints or street fragments as the vehicle drives. */
static void drive_label_inject_locked(int z){
  int bottom=freecam?MAP_BOTTOM-8:HUD_BOTTOM_Y-4;
  for(int t=0;t<nlabel_tracks;t++){
    const struct LabelTrack*tr=&label_tracks[t];
    if(!tr->active||!tr->cropped||!tr->has_geo)continue;
    int qx,qy;map_project_q8_4(tr->lat4,tr->lon4,z,&qx,&qy);
    int px=(qx+128)>>8,py=(qy+128)>>8;
    if(px<8||px>W-9||py<44||py>bottom)continue;
    /* Confirm this road is still present in the visible tiles and read the
     * local screen tangent from the closest fresh road fragment. */
    int best_f=-1,best_d=0x7fffffff;
    for(int i=0;i<ndrive_labels;i++){
      if(!drive_label_eq(drive_labels[i].name,tr->name))continue;
      int d=drive_iabs(drive_labels[i].x-px)+drive_iabs(drive_labels[i].y-py);
      if(d<best_d){best_d=d;best_f=i;}
    }
    if(best_f<0)continue;
    const struct DriveLabel*f=&drive_labels[best_f];
    /* 22-degree angular deadband around 45 deg prevents horizontal/vertical
     * side-jumping when heading jitters on diagonal roads. */
    int vert=tr->vertical;
    if(f->seg_dx||f->seg_dy){
      if(!vert&&(int)f->seg_dy*2>(int)f->seg_dx*3)vert=1;
      else if(vert&&(int)f->seg_dx*2>(int)f->seg_dy*3)vert=0;
    }
    if(best_d<=64){
      /* Upgrade the nearby fresh candidate in-place to the locked world anchor. */
      struct DriveLabel*d=&drive_labels[best_f];
      int sc=drive_label_score(px,py,d->kind,d->prio)+label_track_bonus(tr,label_track_now)-LABEL_ANCHOR_BONUS;
      d->x=(s16)px;d->y=(s16)py;d->lat4=tr->lat4;d->lon4=tr->lon4;d->has_geo=1;
      d->vertical=(u8)vert;d->pref_side=tr->side;d->was_active=1;d->anchor_locked=1;d->score=sc;
    }else{
      drive_label_add_ex(px,py,tr->lat4,tr->lon4,1,f->kind,f->prio,tr->name,
                         1,vert,f->seg_dx,f->seg_dy,tr->side,1);
    }
  }
}
static int drive_label_before(const struct DriveLabel*a,const struct DriveLabel*b){
  if(a->score!=b->score)return a->score<b->score;
  return drive_label_cmp(a->name,b->name)<0;
}
static void drive_label_render(int z){
  int cropped=z>6;
  if(cropped)drive_label_inject_locked(z);
  int road_count=0,order[DRIVE_LABEL_CANDIDATES];
  for(int i=0;i<ndrive_labels;i++)order[i]=i;
  /* A small, bounded insertion sort with deterministic tie-breaking. */
  for(int i=1;i<ndrive_labels;i++){
    int idx=order[i],j=i;
    while(j>0&&drive_label_before(&drive_labels[idx],&drive_labels[order[j-1]])){
      order[j]=order[j-1];j--;
    }
    order[j]=idx;
  }
  struct {
    char name[113];s32 lat4,lon4;s16 x,y;signed char side;u8 vertical,kind,prio,has_geo;
  } drawn[DRIVE_ROAD_LABELS];
  nltxt=0;
  if(dash_road_visible())label_text_add(roadctx.street);
  for(int pass=0;pass<(cropped?1:2)&&road_count<DRIVE_ROAD_LABELS;pass++){
    /* Pass 0: unobtrusive & already-active names, ordered by priority/hysteresis.
     * Pass 1: only if under six, admit distant/minor names into free space. */
    for(int k=0;k<ndrive_labels&&road_count<DRIVE_ROAD_LABELS;k++){
      struct DriveLabel*d=&drive_labels[order[k]];
      if(label_text_seen(d->name))continue;
      if(cropped){
        signed char used_side=0;
        if(crop_label_draw(d,z,&used_side)){
          label_text_add(d->name);
          copystr(drawn[road_count].name,sizeof(drawn[0].name),d->name);
          drawn[road_count].lat4=d->lat4;drawn[road_count].lon4=d->lon4;
          drawn[road_count].x=d->x;drawn[road_count].y=d->y;
          drawn[road_count].side=used_side;drawn[road_count].vertical=d->vertical;
          drawn[road_count].kind=d->kind;drawn[road_count].prio=d->prio;
          drawn[road_count].has_geo=d->has_geo;
          road_count++;
        }
        continue;
      }
      if(drive_label_primary(d)!=(pass==0))continue;
      int w=textw(d->name,1),x0=d->x-w/2,y0=d->y-6;
      int rpad=d->was_active?3:6;
      int extra_pad=d->was_active?0:4;
      if(drive_label_hits_route_pad(x0,y0,x0+w,y0+12,0,rpad))continue;
      if(label_space_free_ex(x0-2,y0-2,x0+w+2,y0+14,1,extra_pad)){
        u16 c=label_color(d->kind);
        text(x0+1,y0+1,d->name,C_BG,1);
        text(x0,y0,d->name,c,1);
        label_text_add(d->name);
        copystr(drawn[road_count].name,sizeof(drawn[0].name),d->name);
        drawn[road_count].lat4=d->lat4;drawn[road_count].lon4=d->lon4;
        drawn[road_count].x=d->x;drawn[road_count].y=d->y;
        drawn[road_count].side=0;drawn[road_count].vertical=0;
        drawn[road_count].kind=d->kind;drawn[road_count].prio=d->prio;
        drawn[road_count].has_geo=d->has_geo;
        road_count++;
      }
    }
  }
  /* Update cross-frame track table: retain active world anchors and place
   * newly dropped labels into a brief competition cooldown. */
  u32 now=label_track_now;
  u8 matched[DRIVE_ROAD_LABELS];
  memzero(matched,sizeof(matched));
  for(int i=0;i<nlabel_tracks;i++){
    struct LabelTrack*tr=&label_tracks[i];
    int di=-1;
    for(int j=0;j<road_count;j++)if(drive_label_eq(tr->name,drawn[j].name)){di=j;break;}
    if(di>=0){
      matched[di]=1;
      if(!tr->active)tr->shown_ms=now;
      tr->active=1;tr->seen_ms=now;tr->cropped=(u8)cropped;
      tr->lat4=drawn[di].lat4;tr->lon4=drawn[di].lon4;tr->has_geo=drawn[di].has_geo;
      tr->last_x=drawn[di].x;tr->last_y=drawn[di].y;
      tr->side=drawn[di].side;tr->vertical=drawn[di].vertical;
      tr->kind=drawn[di].kind;tr->prio=drawn[di].prio;
    }else if(tr->active){
      tr->active=0;tr->lost_ms=now;
    }
  }
  for(int j=0;j<road_count;j++){
    if(matched[j])continue;
    int slot=nlabel_tracks;
    if(slot<LABEL_TRACK_MAX)nlabel_tracks++;
    else{
      /* Prefer evicting the oldest inactive cooldown entry first. */
      slot=0;
      for(int i=1;i<LABEL_TRACK_MAX;i++){
        int a_act=label_tracks[i].active,b_act=label_tracks[slot].active;
        if(a_act!=b_act){if(!a_act)slot=i;}
        else if(a_act?(label_tracks[i].seen_ms<label_tracks[slot].seen_ms):(label_tracks[i].lost_ms<label_tracks[slot].lost_ms)){
          slot=i;
        }
      }
    }
    struct LabelTrack*tr=&label_tracks[slot];
    memzero(tr,sizeof(*tr));
    copystr(tr->name,sizeof(tr->name),drawn[j].name);
    tr->lat4=drawn[j].lat4;tr->lon4=drawn[j].lon4;tr->has_geo=drawn[j].has_geo;
    tr->last_x=drawn[j].x;tr->last_y=drawn[j].y;
    tr->shown_ms=now;tr->seen_ms=now;
    tr->side=drawn[j].side;tr->vertical=drawn[j].vertical;
    tr->kind=drawn[j].kind;tr->prio=drawn[j].prio;
    tr->active=1;tr->cropped=(u8)cropped;
  }
}
static void append_miles_hud(char*b,unsigned cap,u32 m){if(!display_imperial()){append_metric_distance(b,cap,m,0);return;}u32 mi10=udiv32(m*10u+804u,1609u);if(mi10>=100u){append_int(b,cap,(int)udiv32(mi10+5u,10u));appendstr(b,cap,"mi");}else{append_int(b,cap,(int)(mi10/10u));appendstr(b,cap,".");char d[2]={(char)('0'+mi10%10u),0};appendstr(b,cap,d);appendstr(b,cap,"mi");}}
static int freecam_transition_active(void){return freecam_anim_mode!=FC_ANIM_NONE;}
static void freecam_orientation_anim_update(u32 now);
/* Hard recenter is reserved for programmatic state changes (arrival/trip/etc.).
 * User MAP toggling uses leave_freecam() below so it gets the reverse animation. */
static void recenter_map(void){freecam=freecam_preview_framed=0;map_tilt_q8=256;freecam_course_valid=0;freecam_anim_mode=FC_ANIM_NONE;freecam_anim_at=0;freecam_anim_serial++;freecam_buffered=0;freecam_anim_tilt_from=256;auto_zoom_level=-1;}
static void enter_freecam(void){
 if(freecam||(!gps.fix&&!track_valid))return;
 u32 now=hud_now_ms();
 if(freecam_transition_active()){
  if(!freecam_returning())return;
  freecam_orientation_anim_update(now);
  int c=freecam_course_valid?freecam_course:map_course();if(c<0||c>=360)c=0;
  freecam_preview_framed=0;
  freecam_course=c;freecam_course_valid=1;
  freecam_anim_mode=FC_ANIM_TO_NORTH;freecam_anim_serial++;freecam_buffered=0;
  freecam_anim_from=c;freecam_anim_at=now;freecam_anim_tilt_from=map_tilt_q8;
  freecam=1;freecam_zoom=active_zoom();
  cam_lat=view_lat();cam_lon=view_lon();
  return;
 }
 freecam_preview_framed=0;int z=active_zoom();int c=map_course();if(c<0||c>=360)c=0;freecam_course=c;freecam_course_valid=1;/* Tilt still animates even when already facing north. */freecam_anim_mode=FC_ANIM_TO_NORTH;freecam_anim_serial++;freecam_buffered=0;freecam_anim_from=c;freecam_anim_at=now;freecam_anim_tilt_from=256;map_tilt_q8=256;freecam=1;freecam_zoom=z;/* MAP entry begins at the car's visually displayed position so crosshair and arrow stay aligned. */cam_lat=q4_to_unit_round(display_car_lat4());cam_lon=lon_delta(q4_to_unit_round(display_car_lon4()));
}
static void enter_freecam_at(s32 lat,s32 lon,int z){
 int lo=preview_min_zoom();
 if(z<lo)z=lo;if(z>MAX_EXPLORE_ZOOM)z=MAX_EXPLORE_ZOOM;
 freecam_preview_framed=1;
 if(freecam&&cam_lat==lat&&cam_lon==lon&&freecam_zoom==z)return;
 u32 now=hud_now_ms();
 freecam_orientation_anim_update(now);
 int framing=freecam_framing();
 freecam_frame_from_lat=freecam||framing?view_lat():q4_to_unit_round(display_car_lat4());
 freecam_frame_from_lon=freecam||framing?view_lon():lon_delta(q4_to_unit_round(display_car_lon4()));
 freecam_frame_from_zoom_q8=framing?freecam_frame_zoom_q8:active_zoom()*256;
 int course=freecam_course_valid?freecam_course:map_course();
 freecam_anim_from=course>=0&&course<360?course:0;
 freecam_anim_tilt_from=map_tilt_q8;
 freecam_course=freecam_anim_from;freecam_course_valid=1;
 freecam_frame_lat=freecam_frame_from_lat;freecam_frame_lon=freecam_frame_from_lon;
 freecam_frame_zoom_q8=freecam_frame_from_zoom_q8;
 freecam=1;freecam_zoom=z;
 cam_lat=lat;cam_lon=lon;
 /* A negative atlas level is still a valid point on the zoom path. */
 if(pref.dash_motion==2||
    (freecam_anim_from==0&&freecam_anim_tilt_from==0&&
     freecam_frame_from_lat==lat&&freecam_frame_from_lon==lon&&
     freecam_frame_from_zoom_q8==z*256)){
  freecam_course=0;map_tilt_q8=0;
  freecam_anim_mode=FC_ANIM_NONE;freecam_anim_at=0;freecam_anim_serial++;freecam_buffered=0;
  render_background_dirty=1;
  return;
 }
 freecam_anim_mode=FC_ANIM_FRAME_ROUTE;freecam_anim_at=now;freecam_anim_serial++;freecam_buffered=0;
 render_background_dirty=1;
}

/* Both previews fit their paths with the same north-up camera. The Trips
 * dock reserves more of the viewport than the full-screen diversion view. */
struct PreviewBounds {s32 base_lon,min_lat,max_lat,min_lon,max_lon;};
static void preview_bounds_extend(struct PreviewBounds*b,s32 lat,s32 lon){
 s32 dl=lon_delta(lon-b->base_lon);
 if(lat<b->min_lat)b->min_lat=lat;if(lat>b->max_lat)b->max_lat=lat;
 if(dl<b->min_lon)b->min_lon=dl;if(dl>b->max_lon)b->max_lon=dl;
}
static int preview_fit_zoom(s32 lat_span,s32 lon_span,int width_px,int height_px){
 int lo=preview_min_zoom(),z=MAX_EXPLORE_ZOOM;
 for(;z>lo;z--){
  int sh=14-z;
  if((((long long)lon_span*256)>>sh)<=width_px&&(((long long)lat_span*256)>>sh)<=height_px)break;
 }
 return z;
}
enum { PREVIEW_ZOOM_AUTO = -99 };
static void preview_bounds_camera_at(struct PreviewBounds b,int width_px,int height_px,int centre_x,int centre_y,int fixed_z,int cur_z,s32*out_lat,s32*out_lon,int*out_z){
 s32 lat=b.min_lat+(b.max_lat-b.min_lat)/2;
 s32 lon=lon_delta(b.base_lon+b.min_lon+(b.max_lon-b.min_lon)/2);
 s32 lat_span=b.max_lat-b.min_lat,lon_span=lon_scale(b.max_lon-b.min_lon,coslat_q15(lat));
 int lo=preview_min_zoom(),z;
 if(fixed_z>=MIN_PREVIEW_ZOOM){
  z=fixed_z;if(z<lo)z=lo;if(z>MAX_EXPLORE_ZOOM)z=MAX_EXPLORE_ZOOM;
 }else{
  int fit=preview_fit_zoom(lat_span,lon_span,width_px,height_px);
  if(cur_z>=MIN_PREVIEW_ZOOM){
   if(fit<cur_z)z=fit;
   else if(fit>cur_z){
    int in_z=preview_fit_zoom(lat_span,lon_span,(width_px*7)/8,(height_px*7)/8);
    z=in_z>cur_z?in_z:cur_z;
   }else z=cur_z;
  }else z=fit;
 }
 int dx=MAP_ANCHOR_X-centre_x;
 int cq=coslat_q15(lat);if(cq<1024)cq=1024;
 s32 offset=(s32)(((unsigned long long)iabs32(dx)*(128ull<<(14-z)))/(unsigned long long)cq);
 lon=lon_delta(lon+(dx<0?-offset:offset));
 lat-=(s32)(((long long)(FREECAM_ANCHOR_Y-centre_y)*(1ll<<(14-z))+128ll)>>8);
 if(lat< -8500000)lat=-8500000;if(lat>8500000)lat=8500000;
 *out_lat=lat;*out_lon=lon;*out_z=z;
}
static void preview_frame_bounds_at(struct PreviewBounds b,int width_px,int height_px,int centre_x,int centre_y){
 s32 lat,lon;int z;
 preview_bounds_camera_at(b,width_px,height_px,centre_x,centre_y,PREVIEW_ZOOM_AUTO,PREVIEW_ZOOM_AUTO,&lat,&lon,&z);
 enter_freecam_at(lat,lon,z);
}

static void freecam_stop_framing(void){
 if(freecam_anim_mode!=FC_ANIM_FRAME_ROUTE)return;
 cam_lat=freecam_frame_lat;cam_lon=freecam_frame_lon;
 freecam_zoom=(freecam_frame_zoom_q8+128)>>8;
 freecam_anim_mode=FC_ANIM_TO_NORTH;freecam_anim_at=hud_now_ms();freecam_anim_serial++;freecam_buffered=0;
 freecam_anim_from=freecam_course;freecam_anim_tilt_from=map_tilt_q8;
}
static void leave_freecam(void){
 if(!freecam)return;
 /* Confirmation may arrive before Explore has finished entering. Reverse from
  * the current camera pose instead of snapping to north-up or driving tilt. */
 u32 now=hud_now_ms();freecam_orientation_anim_update(now);
 int framed=freecam_preview_framed;
 if(framed){
  freecam_frame_from_lat=freecam_frame_lat=view_lat();
  freecam_frame_from_lon=freecam_frame_lon=view_lon();
  if(!freecam_framing())freecam_frame_zoom_q8=active_zoom()*256;
  freecam_frame_from_zoom_q8=freecam_frame_zoom_q8;
 }
 freecam=0;freecam_preview_framed=0;
 auto_zoom_level=-1;
 int target_c=map_course();if(target_c<0||target_c>=360)target_c=0;
 int cur_c=freecam_course_valid?freecam_course:target_c;
 int at_car=!framed||(freecam_frame_from_lat==q4_to_unit_round(display_car_lat4())&&
  freecam_frame_from_lon==lon_delta(q4_to_unit_round(display_car_lon4()))&&
  freecam_frame_from_zoom_q8==active_zoom()*256);
 if(map_tilt_q8==256&&cur_c==target_c&&at_car){
  freecam_course_valid=0;freecam_anim_mode=FC_ANIM_NONE;freecam_anim_at=0;
  freecam_anim_serial++;freecam_buffered=0;
  return;
 }
 freecam_course_valid=1;
 freecam_anim_mode=framed?FC_ANIM_FRAME_CAR:FC_ANIM_TO_CAR;
 freecam_anim_from=freecam_course;freecam_anim_tilt_from=map_tilt_q8;
 freecam_anim_at=now;freecam_anim_serial++;freecam_buffered=0;
}
struct FreecamPose {int course,valid,tilt,mode; s32 lat,lon; int zoom_q8;};
static struct FreecamPose freecam_current_pose(void){
 return (struct FreecamPose){freecam_course,freecam_course_valid,map_tilt_q8,freecam_anim_mode,
  freecam_frame_lat,freecam_frame_lon,freecam_frame_zoom_q8};
}
static void freecam_set_pose(struct FreecamPose p){
 freecam_course=p.course;freecam_course_valid=p.valid;map_tilt_q8=p.tilt;freecam_anim_mode=p.mode;
 freecam_frame_lat=p.lat;freecam_frame_lon=p.lon;freecam_frame_zoom_q8=p.zoom_q8;
}
/* Both the live and buffered renderers use the same camera trajectory. */
static struct FreecamPose freecam_sample_pose(u32 elapsed,int heading){
 struct FreecamPose p=freecam_current_pose();
 if(p.mode==FC_ANIM_NONE)return p;
 int returning=freecam_returning();
 int target=returning?heading:0;
 if(target<0||target>=360){target=0;p.valid=0;}
 int d=target-freecam_anim_from;while(d>180)d-=360;while(d<-180)d+=360;
 if(pref.dash_motion==2)elapsed=FREECAM_ORIENT_ANIM_MS;
 else if(pref.dash_motion==1&&elapsed<FREECAM_ORIENT_ANIM_MS)elapsed*=2;
 int q=frame_ease(elapsed,FREECAM_ORIENT_ANIM_MS);
 if(elapsed<FREECAM_ORIENT_ANIM_MS&&q==256)q=255;
 p.course=(freecam_anim_from+(d*q+(d>=0?128:-128))/256+360)%360;
 if(freecam_framing()){
  s32 lat=returning?q4_to_unit_round(display_car_lat4()):cam_lat;
  s32 lon=returning?q4_to_unit_round(display_car_lon4()):cam_lon;
  int z=returning?active_zoom():freecam_zoom;
  p.zoom_q8=freecam_frame_from_zoom_q8+(z*256-freecam_frame_from_zoom_q8)*q/256;
  u32 pan=(u32)q*256u;
  /* Linear geographic interpolation sends the car off screen at close
   * zooms. Interpolate its projected distance from the overview centre.
   * Use the same fractional level scale as world_to_screen_q4. */
  if(freecam_frame_from_zoom_q8!=z*256){
   int inward=z*256>freecam_frame_from_zoom_q8;
   int far_zoom=inward?freecam_frame_from_zoom_q8:z*256;
   int shift=(p.zoom_q8>>8)-(far_zoom>>8);
   if(shift>=0&&p.zoom_q8>=far_zoom){
    u32 away=inward?65536u-pan:pan;
    away=udiv32(away*freecam_level_scale(far_zoom),freecam_level_scale(p.zoom_q8));
    away=shift<17?away>>shift:0;
    pan=inward?65536u-away:away;
   }
  }
  p.lat=route_lerp_q16(freecam_frame_from_lat,lat,pan);
  p.lon=lon_delta(route_lerp_q16(freecam_frame_from_lon,
   freecam_frame_from_lon+lon_delta(lon-freecam_frame_from_lon),pan));
 }
 p.tilt=freecam_anim_tilt_from+(((returning?256:0)-freecam_anim_tilt_from)*q)/256;
 if(q==256){p.course=target;p.tilt=returning?256:0;
  if(returning)p.valid=0;p.mode=FC_ANIM_NONE;}
 return p;
}
static void freecam_orientation_anim_update(u32 now){
 /* Input must reverse from the last pose shown while buffering or playing. */
 if(!freecam_buffered&&freecam_transition_active())freecam_set_pose(freecam_sample_pose(now-freecam_anim_at,map_course()));
}
static int pan_step_for_zoom(int z){if(z<=6)return 80<<(6-z);z-=6;return 80>>z;}
/* During the short north-up transition, arrow presses must remain relative to
 * the screen rather than suddenly becoming world-north/world-east controls. */
static s32 freecam_east_to_lon(s32 east,int cq){if(!east)return 0;if(cq<=0)return east;u32 a=(u32)(east<0?-east:east);u32 q=udiv32((a<<15)+(u32)(cq>>1),(u32)cq);return east<0?-(s32)q:(s32)q;}
static void pan_freecam(int right,int up){
 if(!gps.fix&&!freecam&&!track_valid)return;
 enter_freecam();if(!freecam)return;
 freecam_stop_framing();
 int z=active_zoom(),ss,c;view_trig(&ss,&c);
 s32 east,north;
 if(z==MAX_EXPLORE_ZOOM){
  /* A single stored coordinate step. While rotating to north-up, pick
   * the nearest axis so a tap cannot round to zero or jump several steps. */
  int sin_axis=iabs32(ss)>iabs32(c)?(ss>0?1:-1):0;
  int cos_axis=sin_axis?0:(c>0?1:-1);
  east=right*cos_axis+up*sin_axis;
  north=up*cos_axis-right*sin_axis;
 }else{
  int step=pan_step_for_zoom(z);
  int dx=(step*c)>>15,dy=(step*ss)>>15;
  east=freecam_east_to_lon(right*dx+up*dy,coslat_q15(cam_lat));
  north=up*dx-right*dy;
 }
 cam_lat+=north;
 if(cam_lat>8500000)cam_lat=8500000;
 if(cam_lat< -8500000)cam_lat=-8500000;
 cam_lon=lon_delta(cam_lon+east);
}
#include "vehicle_icon.h"
/* The ground pointer flattens as the camera tilts. Use the camera's live tilt,
 * not the freecam flag: that flag changes at the START of entry/exit. Rotate
 * first, then foreshorten along screen depth, so all headings lie on the map. */
static int vehicle_scale_q8(void){
 int tilt=map_tilt_q8;if(tilt<0)tilt=0;if(tilt>256)tilt=256;
 return 256-((100*tilt+128)>>8);
}
static int vehicle_source_edge(int row,int scale){
 int n=(row-VEHICLE_ICON_SIZE/2)*65536,q=n/scale;
 if(n<0&&n%scale)q--;
 return q+VEHICLE_ICON_SIZE*128;
}
/* Pixel-area row filtering preserves coverage when compressing the footprint.
 * At most three source rows contribute. No image buffer or mask rebuild. */
static unsigned vehicle_row_mask(const u16*coverage,int col,int first,int count,const unsigned*weights){
 unsigned sums[4]={0,0,0,0};
 for(int i=0;i<count;i++){
  int row=first+i;if(row<0||row>=VEHICLE_ICON_SIZE)continue;
  unsigned mask=coverage[row*VEHICLE_ICON_SIZE+col];
  for(int layer=0;layer<4;layer++)sums[layer]+=((mask>>(layer*4))&15)*weights[i];
 }
 unsigned mask=0;for(int layer=0;layer<4;layer++)mask|=((sums[layer]+2048)>>12)<<(layer*4);
 return mask;
}
static void vehicle_icon(int x,int y,int heading){
 int k=((heading%360+360)%360+5)/10%VEHICLE_ICON_HEADINGS;
 const u16*coverage=vehicle_coverage[k];int scale=vehicle_scale_q8();
 u16 rim=theme_resolved?rgb(255,211,156):rgb(255,244,224);
 u16 facet=theme_resolved?rgb(255,203,135):rgb(255,187,106);
 int start=vehicle_source_edge(0,scale);
 for(int row=0;row<VEHICLE_ICON_SIZE;row++){
  int end=vehicle_source_edge(row+1,scale),first=start>>8;
  int count=((end-1)>>8)-first+1;unsigned weights[3]={0,0,0},used=0;
  if(scale!=256){
   for(int i=0;i<count;i++){
    int lo=start>=(first+i)*256?start:(first+i)*256;
    int hi=end<=(first+i+1)*256?end:(first+i+1)*256;
    weights[i]=i==count-1?4096-used:udiv32((u32)(hi-lo)*4096u+(u32)(end-start)/2u,(u32)(end-start));
    used+=weights[i];
   }
  }
  start=end;
  int sy=y+row-VEHICLE_ICON_SIZE/2;if(sy<MAP_TOP||sy>=MAP_BOTTOM)continue;
  if(scale!=256&&(first>=VEHICLE_ICON_SIZE||first+count<=0))continue;
  for(int col=0;col<VEHICLE_ICON_SIZE;col++){
   unsigned mask=scale==256?coverage[row*VEHICLE_ICON_SIZE+col]:vehicle_row_mask(coverage,col,first,count,weights);
   if(!mask)continue;
   int sx=x+col-VEHICLE_ICON_SIZE/2;
   int a=mask&15;if(a)blend_pixel(sx,sy,rgb(8,20,34),a);
   a=(mask>>4)&15;if(a)blend_pixel(sx,sy,rim,a);
   a=(mask>>8)&15;if(a)blend_pixel(sx,sy,C_CAR,a);
   a=(mask>>12)&15;if(a)blend_pixel(sx,sy,facet,a);
  }
 }
}
/* Visual Z6-reference road matching for close views (Z6-Z9). Matches against
 * the exact 1/16-unit Z6 road centrelines using heading alignment, active-route
 * corridor preference, service-road penalty, interior feature hysteresis and
 * smooth per-frame easing. Only the visual camera/marker/route origin shift;
 * raw GPS, routing, roadctx, cameras and ML learning stay completely untouched. */
#define MAP_SNAP_ACQUIRE_Q4 (14*16)
#define MAP_SNAP_RETAIN_Q4 (18*16)
#define MAP_SNAP_ACQUIRE_D2 ((u32)MAP_SNAP_ACQUIRE_Q4*MAP_SNAP_ACQUIRE_Q4)
#define MAP_SNAP_RETAIN_D2 ((u32)MAP_SNAP_RETAIN_Q4*MAP_SNAP_RETAIN_Q4)
#define MAP_SNAP_SERVICE_PEN 6400u
#define MAP_SNAP_OFF_ROUTE_PEN 16000u
#define MAP_SNAP_SWITCH_PEN 9000u
#define MAP_SNAP_ROUTE_DIST_Q4 64
#define MAP_SNAP_ROUTE_DIST_D2 ((u32)MAP_SNAP_ROUTE_DIST_Q4*MAP_SNAP_ROUTE_DIST_Q4)
static u32 visual_snap_project_q16(s32 ax,s32 ay,s32 bx,s32 by,u32*outd2){
 long long vx=(long long)bx-ax,vy=(long long)by-ay;
 long long len2=vx*vx+vy*vy;
 if(len2<=0){
  long long d2=(long long)ax*ax+(long long)ay*ay;
  if(outd2)*outd2=d2>0xffffffffLL?0xffffffffu:(u32)d2;
  return 0u;
 }
 long long dot=-((long long)ax*vx+(long long)ay*vy);
 u32 q=0u;
 if(dot<=0)q=0u;
 else if(dot>=len2)q=65536u;
 else{
  unsigned long long num=(unsigned long long)dot,den=(unsigned long long)len2;
  while(den>65535ULL){den=(den+1ULL)>>1;num=(num+1ULL)>>1;}
  q=num>=den?65536u:udiv32((u32)(num<<16),(u32)den);
 }
 s32 qx=route_lerp_q16(ax,bx,q),qy=route_lerp_q16(ay,by,q);
 long long d2=(long long)qx*qx+(long long)qy*qy;
 if(outd2)*outd2=d2>0xffffffffLL?0xffffffffu:(u32)d2;
 return q;
}
static u32 visual_snap_sin2_q8(s32 vx,s32 vy,int hx,int hy){
 long long len2=(long long)vx*vx+(long long)vy*vy;
 if(len2<16LL)return 0u;
 long long raw_dp=(long long)vx*hx+(long long)vy*hy;
 unsigned long long adp=(unsigned long long)(raw_dp<0?-raw_dp:raw_dp);
 unsigned long long dot=adp>>15;
 unsigned long long dot2=dot*dot,den=(unsigned long long)len2;
 while(den>65535ULL){den=(den+1ULL)>>1;dot2=(dot2+1ULL)>>1;}
 u32 cos2_q16=dot2>=den?65536u:udiv32((u32)(dot2<<16),(u32)den);
 return (65536u-cos2_q16)>>8;
}
static int visual_snap_seg_on_route(s32 lat4,s32 lon4,s32 vx,s32 vy,int cq,int i0,int i1){
 int lr=(int)udiv32((u32)MAP_SNAP_ROUTE_DIST_Q4*32768u,(u32)cq)+2;
 long long vlen2=(long long)vx*vx+(long long)vy*vy;
 for(int i=i0;i<=i1;i++){
  s32 ralat4=route_lat[i]*16,ralon4=route_lon[i]*16;
  s32 rblat4=route_lat[i+1]*16,rblon4=route_lon[i+1]*16;
  s32 ray=ralat4-lat4,rby=rblat4-lat4;
  if((ray< -MAP_SNAP_ROUTE_DIST_Q4&&rby< -MAP_SNAP_ROUTE_DIST_Q4)||
     (ray>MAP_SNAP_ROUTE_DIST_Q4&&rby>MAP_SNAP_ROUTE_DIST_Q4))continue;
  s32 rda=lon_delta4(ralon4-lon4),rdb=lon_delta4(rblon4-lon4);
  if((rda< -lr&&rdb< -lr)||(rda>lr&&rdb>lr))continue;
  s32 rax=(s32)(((long long)rda*cq)>>15),rbx=(s32)(((long long)rdb*cq)>>15);
  u32 rd2=0u;(void)visual_snap_project_q16(rax,ray,rbx,rby,&rd2);
  if(rd2>MAP_SNAP_ROUTE_DIST_D2)continue;
  s32 ux=rbx-rax,uy=rby-ray;
  while(ux>4096||ux< -4096||uy>4096||uy< -4096){ux/=2;uy/=2;}
  long long ulen2=(long long)ux*ux+(long long)uy*uy;
  if(vlen2<16LL||ulen2<16LL)return 1;
  long long raw_dp=(long long)vx*ux+(long long)vy*uy;
  unsigned long long dp=(unsigned long long)(raw_dp<0?-raw_dp:raw_dp);
  if(2ULL*dp*dp>=(unsigned long long)vlen2*(unsigned long long)ulen2)return 1;
 }
 return 0;
}
struct VisualSnapBest {
 int valid,on_route,cls;
 s32 lat4,lon4,tx,ty;
 u16 gi;
 u32 score;
};
static void visual_snap_scan_tile(struct Tile*t,s32 rawlat4,s32 rawlon4,int cq,int lon_r,
                                  int have_heading,int hx,int hy,u32 hweight,
                                  int route_near,int ri0,int ri1,struct VisualSnapBest*best){
 if(!t||t->lvl!=6||t->len<8)return;
 const u8*p=t->data,*end=t->data+t->len;
 u16 ng=rd16(p);p+=8;
 s32 base_lon4=(s32)t->tx*4096,base_lat4=(s32)t->ty*4096;
 for(u16 g=0;g<ng&&p+4<=end;g++){
  int layer=p[0],style=p[1],np=p[2];p+=4;
  if(p+(unsigned)np*4>end)return;
  if(layer==0&&!(style&128)&&np>=2){
   int same_lock=visual_snap.lock_valid&&t->tx==visual_snap.lock_tx&&t->ty==visual_snap.lock_ty&&g==visual_snap.lock_gi;
   u32 lx=rd16(p),ly=rd16(p+2);
   s32 alon4=base_lon4+(s32)(lx+(lx>=2048));
   s32 alat4=base_lat4+(s32)(ly+(ly>=2048));
   const u8*q=p+4;
   for(int i=1;i<np;i++,q+=4){
    lx=rd16(q);ly=rd16(q+2);
    s32 blon4=base_lon4+(s32)(lx+(lx>=2048));
    s32 blat4=base_lat4+(s32)(ly+(ly>=2048));
    s32 ay=alat4-rawlat4,by=blat4-rawlat4;
    if(!((ay< -MAP_SNAP_RETAIN_Q4&&by< -MAP_SNAP_RETAIN_Q4)||(ay>MAP_SNAP_RETAIN_Q4&&by>MAP_SNAP_RETAIN_Q4))){
     s32 da=lon_delta4(alon4-rawlon4),db=lon_delta4(blon4-rawlon4);
     if(!((da< -lon_r&&db< -lon_r)||(da>lon_r&&db>lon_r))){
      s32 ax=(s32)(((long long)da*cq)>>15),bx=(s32)(((long long)db*cq)>>15);
      u32 d2=0u,frac=visual_snap_project_q16(ax,ay,bx,by,&d2);
      int clamped_end=(i==1&&frac==0u)||(i==np-1&&frac==65536u);
      int lock_active=same_lock&&!clamped_end;
      u32 max_d2=lock_active?MAP_SNAP_RETAIN_D2:MAP_SNAP_ACQUIRE_D2;
      if(d2<=max_d2){
       s32 cand_lat4=route_lerp_q16(alat4,blat4,frac);
       s32 cand_lon4=lon_delta4(alon4+route_lerp_q16(0,lon_delta4(blon4-alon4),frac));
       s32 vx=bx-ax,vy=by-ay;
       u32 score=d2;
       if(have_heading)score+=visual_snap_sin2_q8(vx,vy,hx,hy)*hweight;
       if(style>=7)score+=MAP_SNAP_SERVICE_PEN;
       int on_route=0;
       if(route_near){
        on_route=visual_snap_seg_on_route(cand_lat4,cand_lon4,vx,vy,cq,ri0,ri1);
        if(!on_route)score+=MAP_SNAP_OFF_ROUTE_PEN;
       }
       if(visual_snap.lock_valid&&!lock_active)score+=MAP_SNAP_SWITCH_PEN;
       if(!best->valid||score<best->score){
        best->valid=1;best->score=score;best->on_route=on_route;best->cls=style;
        best->lat4=cand_lat4;best->lon4=cand_lon4;best->tx=t->tx;best->ty=t->ty;best->gi=g;
       }
      }
     }
    }
    alat4=blat4;alon4=blon4;
   }
  }
  p+=(unsigned)np*4;
 }
}
static void visual_snap_miss(int immediate){
 visual_snap.matched=0;visual_snap.on_route=0;
 if(visual_snap.lock_valid&&!immediate&&++visual_snap.off_ticks<3)return;
 visual_snap.lock_valid=0;visual_snap.target_dlat4=0;visual_snap.target_dlon4=0;
}
static int visual_snap_settling(void){
 return visual_snap.init&&((!visual_snap.matched&&visual_snap.lock_valid)||
  visual_snap.dlat4!=visual_snap.target_dlat4||visual_snap.dlon4!=visual_snap.target_dlon4);
}
static void visual_snap_ease(int immediate){
 if(immediate){
  visual_snap.dlat4=visual_snap.target_dlat4;
  visual_snap.dlon4=visual_snap.target_dlon4;
  return;
 }
 s32 elat=visual_snap.target_dlat4-visual_snap.dlat4;
 s32 elon=lon_delta4(visual_snap.target_dlon4-visual_snap.dlon4);
 if(elat){s32 q=elat/3;if(!q)q=elat>0?1:-1;visual_snap.dlat4+=q;}
 if(elon){s32 q=elon/3;if(!q)q=elon>0?1:-1;visual_snap.dlon4=lon_delta4(visual_snap.dlon4+q);}
}
static void update_visual_snap(int z,int immediate){
 if(visual_snap_frozen)return;
 s32 rawlat4=car_lat4(),rawlon4=car_lon4();
 s32 rlat=q4_to_unit_round(rawlat4),rlon=lon_delta(q4_to_unit_round(rawlon4));
 if(!gps.fix||!mapok||mh.maxlvl<6||!map_view_covered(rlat,rlon)){
  if(visual_snap.init)visual_snap_reset();
  return;
 }
 int course=map_course();
 int want_z6=z>=6;
 int jumped=!visual_snap.init||iabs32(rlat-visual_snap.raw_lat)>100||iabs32(lon_delta(rlon-visual_snap.raw_lon))>100;
 if(jumped){visual_snap.lock_valid=0;visual_snap.off_ticks=0;immediate=1;}
 if(!want_z6){
  visual_snap.lock_valid=0;visual_snap.matched=0;visual_snap.on_route=0;visual_snap.off_ticks=0;
  visual_snap.active_z6=0;visual_snap.target_dlat4=0;visual_snap.target_dlon4=0;
  visual_snap_ease(immediate||gps.mph10<5);
  visual_snap.init=1;visual_snap.raw_lat=rlat;visual_snap.raw_lon=rlon;
  visual_snap.synced_valid=1;visual_snap.synced_z6=0;visual_snap.synced_lat4=rawlat4;visual_snap.synced_lon4=rawlon4;
  visual_snap.synced_course=course;visual_snap.synced_route_status=route_status;visual_snap.synced_route_head=route_head;
  return;
 }
 if(!visual_snap.active_z6&&gps.mph10<5)immediate=1;
 if(!jumped&&visual_snap.synced_valid&&visual_snap.synced_z6&&
    visual_snap.synced_lat4==rawlat4&&visual_snap.synced_lon4==rawlon4&&
    visual_snap.synced_course==course&&
    visual_snap.synced_route_status==route_status&&
    visual_snap.synced_route_head==route_head){
  /* A cached miss still ages the retained lock while the vehicle is parked. */
  if(!visual_snap.matched&&visual_snap.lock_valid)visual_snap_miss(immediate);
  visual_snap_ease(immediate);
  return;
 }
 int cq=coslat_q15(rlat);if(cq<1)cq=1;
 int lon_r=(int)udiv32((u32)MAP_SNAP_RETAIN_Q4*32768u,(u32)cq)+2;
 int lat_pad=19,lon_pad=(int)udiv32(19u*32768u,(u32)cq)+2;
 int have_heading=(course>=0&&course<360)&&(gps.mph10>=15||display_course_valid);
 int hx=0,hy=0;u32 hweight=0u;
 if(have_heading){
  int k=((course+5)/10)%36;hx=SIN36[k];hy=COS36[k];
  hweight=gps.mph10>=15?180u:120u;
 }
 int route_near=0,ri0=0,ri1=-1;
 if(route_status==R_READY&&route_n>=2){
  ri0=route_head>2?route_head-2:0;
  ri1=route_head+24;if(ri1>route_n-2)ri1=route_n-2;
  int rlr=(int)udiv32((u32)MAP_SNAP_ACQUIRE_Q4*32768u,(u32)cq)+2;
  for(int i=ri0;i<=ri1;i++){
   s32 ralat4=route_lat[i]*16,ralon4=route_lon[i]*16;
   s32 rblat4=route_lat[i+1]*16,rblon4=route_lon[i+1]*16;
   s32 ray=ralat4-rawlat4,rby=rblat4-rawlat4;
   if((ray< -MAP_SNAP_ACQUIRE_Q4&&rby< -MAP_SNAP_ACQUIRE_Q4)||
      (ray>MAP_SNAP_ACQUIRE_Q4&&rby>MAP_SNAP_ACQUIRE_Q4))continue;
   s32 rda=lon_delta4(ralon4-rawlon4),rdb=lon_delta4(rblon4-rawlon4);
   if((rda< -rlr&&rdb< -rlr)||(rda>rlr&&rdb>rlr))continue;
   s32 rax=(s32)(((long long)rda*cq)>>15),rbx=(s32)(((long long)rdb*cq)>>15);
   u32 rd2=0u;(void)visual_snap_project_q16(rax,ray,rbx,rby,&rd2);
   if(rd2<=MAP_SNAP_ACQUIRE_D2){route_near=1;break;}
  }
 }
 struct VisualSnapBest best;memzero(&best,sizeof(best));
 int tx0=tile_div(rlon-lon_pad,6),tx1=tile_div(rlon+lon_pad,6);
 int ty0=tile_div(rlat-lat_pad,6),ty1=tile_div(rlat+lat_pad,6);
 for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++)
  if(map_tile_in_pack(6,tx,ty))
   visual_snap_scan_tile(get_tile(6,tx,ty),rawlat4,rawlon4,cq,lon_r,
                         have_heading,hx,hy,hweight,route_near,ri0,ri1,&best);
 if(best.valid){
  visual_snap.matched=1;visual_snap.on_route=best.on_route;visual_snap.off_ticks=0;
  visual_snap.lock_valid=1;visual_snap.lock_tx=best.tx;visual_snap.lock_ty=best.ty;
  visual_snap.lock_gi=best.gi;visual_snap.lock_cls=(u8)best.cls;
  visual_snap.target_dlat4=best.lat4-rawlat4;
  visual_snap.target_dlon4=lon_delta4(best.lon4-rawlon4);
 }else visual_snap_miss(immediate);
 visual_snap_ease(immediate);
 visual_snap.init=1;visual_snap.active_z6=1;visual_snap.raw_lat=rlat;visual_snap.raw_lon=rlon;
 visual_snap.synced_valid=1;visual_snap.synced_z6=1;visual_snap.synced_lat4=rawlat4;visual_snap.synced_lon4=rawlon4;
 visual_snap.synced_course=course;visual_snap.synced_route_status=route_status;visual_snap.synced_route_head=route_head;
}
static void visual_snap_for_draw(int z){
 if(visual_snap_frozen)return;
 if(!gps.fix||!mapok||mh.maxlvl<6){if(visual_snap.init)visual_snap_reset();return;}
 int want_z6=z>=6;
 if(visual_snap.synced_valid&&visual_snap.synced_z6==want_z6&&
    visual_snap.synced_lat4==car_lat4()&&visual_snap.synced_lon4==car_lon4()&&
    visual_snap.synced_course==map_course()&&
    visual_snap.synced_route_status==route_status&&
    visual_snap.synced_route_head==route_head)return;
 update_visual_snap(z,1);
}
static void display_car_screen_xy(int z,int*x,int*y){
 if(!freecam&&!freecam_framing()){*x=view_anchor_x();*y=view_anchor_y();return;}
 int qx,qy;map_project_q8_4(display_car_lat4(),display_car_lon4(),z,&qx,&qy);
 *x=(qx+128)>>8;*y=(qy+128)>>8;
}
static void draw_car_marker(int z){
 if(!gps_display_fix())return;
 int cx,cy;display_car_screen_xy(z,&cx,&cy);
 if(cx< -VEHICLE_ICON_SIZE/2||cx>W+VEHICLE_ICON_SIZE/2||cy<MAP_TOP-VEHICLE_ICON_SIZE/2||cy>MAP_BOTTOM+VEHICLE_ICON_SIZE/2)return;
 int rel=map_course();if(view_rotates())rel-=view_course();
 vehicle_icon(cx,cy,rel);
}
static void draw_explore_crosshair(void){if(!freecam||rp_active)return;int x=240,y=160;map_line(x-12,y,x-4,y,C_DIM,1);map_line(x+4,y,x+12,y,C_DIM,1);map_line(x,y-12,x,y-4,C_DIM,1);map_line(x,y+4,x,y+12,C_DIM,1);rect(x-2,y-2,5,5,C_DIM);}
/* Region-grouped streaming vector overview for negative preview zoom levels
 * (z = -1..-6): renders ocean coastlines, major highways, and primary city
 * labels across every visible pack without evicting the driving tile cache. */
static struct Tile overview_scratch_tile;
static int overview_read_tile_raw(u8 l,s32 x,s32 y,u8 page,struct Tile*out){
 struct CpmIndex e;
 if(!find_index(l,x,y,page,&e)||e.len>TILE_MAX)return 0;
 s_lseek(mapfd,(long)(mh.data_off+e.off),SEEK_SET_);
 if(s_read(mapfd,out->data,e.len)!=(long)e.len)return 0;
 out->valid=1;out->lvl=l;out->page=page;out->tx=x;out->ty=y;out->len=e.len;
 return 1;
}
static int find_index_ge(u8 l,s32 x,s32 y,struct CpmIndex*out){u32 lo=0,hi=mh.count,size=24;while(lo<hi){u32 mid=lo+(hi-lo)/2;u8 b[24];s_lseek(mapfd,(long)(mh.index_off+mid*size),SEEK_SET_);if(s_read(mapfd,b,size)!=(long)size)return 0;struct CpmIndex e;e.lvl=b[0];e.flags=b[1];e.tx=(s32)rd32u(b+4);e.ty=(s32)rd32u(b+8);int c=keycmp(l,x,y,&e);if(c<=0)hi=mid;else lo=mid+1;}if(lo>=mh.count)return 0;u8 b[24];s_lseek(mapfd,(long)(mh.index_off+lo*size),SEEK_SET_);if(s_read(mapfd,b,size)!=(long)size)return 0;out->lvl=b[0];out->flags=b[1];out->tx=(s32)rd32u(b+4);out->ty=(s32)rd32u(b+8);out->off=rd32u(b+12);out->len=rd32u(b+16);out->features=rd16(b+20);out->pad=rd16(b+22);return 1;}
static int overview_cell_has_land(s32 tx,s32 ty){
 struct CpmIndex e;
 if(find_index(0,tx,ty,0,&e))return 1;
 s32 x0=tx<<3,y0=ty<<3,y1=y0+8;
 for(int dx=0;dx<8;dx++){
  if(find_index_ge(3,x0+dx,y0,&e)&&e.lvl==3&&e.tx==x0+dx&&e.ty<y1)return 1;
 }
 return 0;
}
/* Fill one Z0 land cell as its exact projected quadrilateral so rotated and
 * 3D-tilted transition frames never produce axis-aligned ocean checkerboards. */
static void draw_overview_land_quad(s32 blat,s32 blon,int z){
 int px[4],py[4];
 map_project_q8(blat,blon,z,&px[0],&py[0]);
 map_project_q8(blat,blon+16384,z,&px[1],&py[1]);
 map_project_q8(blat+16384,blon+16384,z,&px[2],&py[2]);
 map_project_q8(blat+16384,blon,z,&px[3],&py[3]);
 struct MapAreaEdge edges[4];
 int ne=0,lo=MAP_BOTTOM,hi=MAP_TOP;
 for(int i=0;i<4;i++){
  int j=(i+1)&3;
  if(py[i]==py[j])continue;
  int ax=px[i],ay=py[i],bx=px[j],by=py[j];
  if(ay>by){int t=ax;ax=bx;bx=t;t=ay;ay=by;by=t;}
  int first=(ay+127)>>8,last=(by+127)>>8;
  if(first<MAP_TOP)first=MAP_TOP;
  if(last>MAP_BOTTOM)last=MAP_BOTTOM;
  if(first>=last)continue;
  long long dy=(long long)by-ay,dx=(long long)bx-ax;
  long long yc=(long long)first*256+128;
  long long x_q12=(long long)ax*16+(dx*16*(yc-ay))/dy;
  long long step_q12=(dx*4096)/dy;
  if(x_q12>268435456LL)x_q12=268435456LL;
  if(x_q12<-268435456LL)x_q12=-268435456LL;
  if(step_q12>268435456LL)step_q12=268435456LL;
  if(step_q12<-268435456LL)step_q12=-268435456LL;
  edges[ne].first=first;edges[ne].last=last;
  edges[ne].x=(int)x_q12;edges[ne].step=(int)step_q12;
  ne++;
  if(first<lo)lo=first;
  if(last>hi)hi=last;
 }
 for(int y=lo;y<hi;y++){
  int cuts[4],n=0;
  for(int i=0;i<ne;i++)if(y>=edges[i].first&&y<edges[i].last){
   int x=edges[i].x,k=n;
   while(k&&cuts[k-1]>x){cuts[k]=cuts[k-1];k--;}
   cuts[k]=x;n++;
   if(y+1<edges[i].last)edges[i].x+=edges[i].step;
  }
  for(int i=0;i+1<n;i+=2){
   int left=(cuts[i]+2047)>>12,right=(cuts[i+1]+2047)>>12;
   if(left<0)left=0;if(right>W)right=W;
   if(left<right)fill(left,y,right-left,1,C_MAP_BG);
  }
 }
}
static void draw_overview_pack(int z,int tx0,int tx1,int ty0,int ty1,int pass,int max_road_cls,int max_prio,int ocean_bg){
 int rx0=tile_div(mh.minlon,0)-1,rx1=tile_div(mh.maxlon,0)+1;
 int ry0=tile_div(mh.minlat,0)-1,ry1=tile_div(mh.maxlat,0)+1;
 if(rx0>tx0)tx0=rx0;if(rx1<tx1)tx1=rx1;
 if(ry0>ty0)ty0=ry0;if(ry1<ty1)ty1=ry1;
 if(tx0>tx1||ty0>ty1)return;
 if(pass<=0){
  if(!MAP_AREA_FILLS||!(mh.flags&4))return;
  /* At national scale (z <= -4), skip tiny offshore packs (<300 total tiles,
   * e.g. stray offshore buoys or sub-pixel outer islets) that would otherwise
   * leave 2-3 px dark blocks in open water. */
  if(ocean_bg&&z<=-4&&mh.count<2000u)return;
  for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
   if(pass<0){
    if(!ocean_bg||!overview_cell_has_land(tx,ty))continue;
    if(z<=-4){
     struct CpmIndex e8;
     if(find_index(8,tx,ty,0,&e8)){
      /* Drop isolated 1-cell offshore specks that have no adjacent land cell. */
      int nbr=overview_cell_has_land(tx-1,ty)+overview_cell_has_land(tx+1,ty)+
              overview_cell_has_land(tx,ty-1)+overview_cell_has_land(tx,ty+1);
      if(!nbr)continue;
     }
    }
    draw_overview_land_quad((s32)ty*16384,(s32)tx*16384,z);
   }else{
    for(int page=0;page<256;page++){
     if(!overview_read_tile_raw(8,tx,ty,(u8)page,&overview_scratch_tile))break;
     draw_tile_geometry_lod(&overview_scratch_tile,z,MAP_DRAW_OCEAN,0);
    }
   }
  }
 }else if(pass==1){
  if(ocean_bg&&z<=-4&&mh.count<2000u)return;
  for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
   if(overview_read_tile_raw(0,tx,ty,0,&overview_scratch_tile))
    draw_tile_geometry_lod(&overview_scratch_tile,z,MAP_DRAW_ROADS,max_road_cls);
  }
 }else{
  if(ocean_bg&&z<=-4&&mh.count<2000u)return;
  for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++){
   if(overview_read_tile_raw(0,tx,ty,0,&overview_scratch_tile))
    draw_tile_labels(&overview_scratch_tile,z,0,max_prio);
  }
 }
}
static void draw_map_overview_passes(int z,int p0,int p1){
 int tx0,tx1,ty0,ty1;
 map_visible_tile_bounds(z,0,&tx0,&tx1,&ty0,&ty1);
 s32 minlon=(s32)tx0*16384,maxlon=(s32)(tx1+1)*16384;
 s32 minlat=(s32)ty0*16384,maxlat=(s32)(ty1+1)*16384;
 int max_road_cls=(z==-1)?4:(z==-2)?3:2;
 int max_prio=(z<=-3)?15:31;
 if(!atlas_ready){
  for(int pass=p0;pass<=p1;pass++){
   if(pass==1)road_pass_begin(z);
   draw_overview_pack(z,tx0,tx1,ty0,ty1,pass,max_road_cls,max_prio,0);
   if(pass==1)road_pass_end();
  }
  return;
 }
 int ocean_bg=(MAP_AREA_FILLS&&(mh.flags&4))?1:0;
 if(p0==0&&ocean_bg)fill(0,MAP_TOP,W,MAP_BOTTOM-MAP_TOP,C_WATER);
 int first_pass=(p0==0&&ocean_bg)?-1:p0;
 int savefd=mapfd;struct CpmHeader save=mh;
 for(int pass=first_pass;pass<=p1;pass++){
  if(pass==1)road_pass_begin(z);
  for(u32 r=0;r<atlas_nr;r++){
   const struct AtlasRegion*rg=&atlas_regions[r];
   if(rg->east<minlon||rg->west>maxlon||rg->north<minlat||rg->south>maxlat)continue;
   int rtx0=tile_div(rg->west,0),rtx1=tile_div(rg->east-1,0);
   int rty0=tile_div(rg->south,0),rty1=tile_div(rg->north-1,0);
   if(rtx0<tx0)rtx0=tx0;if(rtx1>tx1)rtx1=tx1;
   if(rty0<ty0)rty0=ty0;if(rty1>ty1)rty1=ty1;
   if(rtx0>rtx1||rty0>rty1)continue;
   int tempfd=-1;
   if(savefd>=0&&(int)r==map_atlas_region){
    mapfd=savefd;mh=save;
   }else{
    char path[160];atlas_path(path,sizeof(path),r,"map.cpm");
    tempfd=(int)s_open(path,O_RDONLY_,0);
    if(tempfd<0)continue;
    struct CpmHeader h;
    if(s_read(tempfd,&h,sizeof(h))!=(long)sizeof(h)||h.magic[0]!='C'||h.magic[1]!='P'||h.magic[2]!='M'||h.magic[3]!='5'||h.ver!=5){
     s_close(tempfd);continue;
    }
    mapfd=tempfd;mh=h;
   }
   draw_overview_pack(z,rtx0,rtx1,rty0,rty1,pass,max_road_cls,max_prio,ocean_bg);
   if(tempfd>=0)s_close(tempfd);
  }
  if(pass==1)road_pass_end();
 }
 mapfd=savefd;mh=save;
}
static void draw_map_overview(int z){draw_map_overview_passes(z,0,1);}
static void draw_map_geometry(int z){npoi=poi_visible=0;nlbox=nltxt=0;fill(0,MAP_TOP,W,MAP_BOTTOM-MAP_TOP,C_MAP_BG);if(!mapok||(!gps.fix&&!freecam&&!track_valid))return;if(z<0){draw_map_overview(z);return;}s32 vl=view_lat(),vo=view_lon();if(!map_view_covered(vl,vo))return;int sourcez=z>6?6:clamp_map_zoom(z),tx0,tx1,ty0,ty1;
  map_visible_tile_bounds(z,sourcez,&tx0,&tx1,&ty0,&ty1);
  /* Ocean polygons retain close-zoom precision in shared Z0..Z3 tiles.
   * Reuse Z3 at closer zooms to avoid millions of redundant offshore tiles.
   * Finish the ocean before all local areas, strokes and roads. */
  if(MAP_AREA_FILLS&&(mh.flags&4)){
    int oz=sourcez<3?sourcez:3,a,b,c,d;
    map_visible_tile_bounds(z,oz,&a,&b,&c,&d);
    for(int ty=c;ty<=d;ty++)for(int tx=a;tx<=b;tx++)
      if(map_tile_in_pack(oz,tx,ty))for(int page=0;page<256;page++){
        struct Tile*t=get_tile_page((u8)(oz+8),tx,ty,(u8)page);
        if(!t)break;draw_tile_geometry(t,z,MAP_DRAW_OCEAN);
      }
  }
  /* Finish each layer across ALL tiles before moving to the next: fills,
   * context strokes (including river/coast outlines), then roads. A later
   * tile's water stroke must never paint over an earlier tile's bridge. */
  int first=MAP_AREA_FILLS?0:1;
  for(int phase=first;phase<3;phase++){
    if(phase==1)map_mask_begin(0);
    else if(phase==2)road_pass_begin(z);
    for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++)
      if(map_tile_in_pack(sourcez,tx,ty))draw_tile_geometry(get_tile((u8)sourcez,tx,ty),z,
        phase==0?MAP_DRAW_AREAS:(phase==1?MAP_DRAW_CONTEXT:MAP_DRAW_ROADS));
    if(phase==1)map_mask_end();
    else if(phase==2)road_pass_end();
  }
}
/* Render road and place text AFTER draw_route_overlay() so map labels always
 * remain legible on top of active and future route lines. */
static void draw_map_labels(int z){
  if(!mapok||(!gps.fix&&!freecam&&!track_valid))return;
  if(z<0){draw_map_overview_passes(z,2,2);return;}
  s32 vl=view_lat(),vo=view_lon();if(!map_view_covered(vl,vo))return;
  int sourcez=z>6?6:clamp_map_zoom(z),tx0,tx1,ty0,ty1;
  map_visible_tile_bounds(z,sourcez,&tx0,&tx1,&ty0,&ty1);
  for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++)
    if(map_tile_in_pack(sourcez,tx,ty))draw_tile_labels(get_tile((u8)sourcez,tx,ty),z,256,256);
  poi_reserve();
  if(z>6)return; /* Close views place road names from projected geometry. */
  static const int cuts[5]={0,16,32,48,256};
  for(int b=0;b<4;b++)for(int ty=ty0;ty<=ty1;ty++)for(int tx=tx0;tx<=tx1;tx++)
    if(map_tile_in_pack(sourcez,tx,ty))draw_tile_labels(get_tile((u8)sourcez,tx,ty),z,cuts[b],cuts[b+1]-1);
}

#include "global_cameras.h"
#include "camera_icons.h"

/* Naming and coordinate entry share the existing remote controls and renderer;
 * on-device routing needs no search database or network service. */
static int coordinates_active=0;
static const char*coordinates_title(void);
static void coordinates_name_done(void);
static char kbd_text[161];static int kbd_focus=0;
static void add_fave_place(const char*name,s32 lat,s32 lon);
static void rename_fave(int idx,const char*name);
enum {KBD_NAME_FAVE=0,KBD_RENAME_FAVE=1,KBD_NAME_COORDINATES=2};static int kbd_action=KBD_NAME_FAVE;
static s32 kbd_place_lat=0,kbd_place_lon=0;static int kbd_fave_idx=-1;
#define K_ESC 1
#define K_BACK 13
#define K_SR 14
#define K_ENTER 28
#define K_UP 103
#define K_LEFT 105
#define K_RIGHT 106
#define K_DOWN 108
#define K_MAP 67
#define K_MENU 68
#define K_ROTCW 191
#define K_ROTCCW 192
/* A list or row keeps its sole choice selected and wraps in either direction. */
static int wrap_focus(int focus,int delta,int count){
 if(count<=0)return 0;
 int next=(focus+delta)%count;
 return next<0?next+count:next;
}
static int menu_blocks_phone(void);
static void menu_reset(u32 now);
#include "keyboard.h"

/* Trip navigation workspace. The Trip page is a
 * split workspace: left = destination sources, right = ordered itinerary. The router
 * calculates one active leg at a time. For multiple stops this means
 * CAR->STOP1 first; only after arrival/continue do we calculate STOP1->STOP2,
 * then the next leg, until the final destination is reached. */
#define RECENT_MAX 25
#define FAVE_MAX 25
#define TRIP_MAX_TARGETS 24
#define TRIP_TGT_VIA 1u
#define ARRIVAL_RADIUS_M 55u
#define VIA_ADVANCE_RADIUS_M 120u
#define ARRIVAL_TICKS 20
struct SavedPlace {s32 lat,lon;char name[161];};
struct TripTarget {s32 lat,lon;char name[161];u8 flags;};
struct TripState {u8 active,count,active_idx,paused;struct TripTarget target[TRIP_MAX_TARGETS];};
struct TripTargetV4 {s32 lat,lon;char name[161];};
struct TripStateV4 {u8 active,count,active_idx,paused;struct TripTargetV4 target[10];};
static struct SavedPlace recents[RECENT_MAX],faves[FAVE_MAX];static int nrecents=0,nfaves=0;
static struct TripState trip;
/* Session-only inferred destination identity; never part of CTR5. */
static int ni_inferred,ni_inferred_ready;
static struct MobPoint ni_inferred_point;
static u32 ni_inferred_session,ni_destination_cancel_session,ni_inferred_notice_at;
static int ni_is_inferred(void){return ni_inferred&&trip.active&&trip.count==1&&trip.active_idx==0&&
 trip.target[0].lat==ni_inferred_point.lat&&trip.target[0].lon==ni_inferred_point.lon;}
static void ni_promote_trip(void){ni_inferred=ni_inferred_ready=0;}
static struct {
 int valid,kind,a,join,n,region;
 u32 session,revision,at,saving;
 s32 display_minutes;
 struct MobPoint target;
 struct TrafficPoint original[TRAFFIC_PATH_MAX];
} ni_undo;
static u32 ni_action_serial,ni_action_drawn,ni_action_presented;
static int ni_action_drawn_kind,ni_action_presented_kind;
static int ni_undo_live(u32 now){return ni_undo.valid&&ni_undo.session==mob_session_generation&&ni_undo.revision==traffic_route_revision&&ni_undo.region==atlas_route_region&&now-ni_undo.at<30000u&&trip.active&&trip.count&&trip.active_idx<trip.count&&route_status==R_READY&&trip.target[trip.active_idx].lat==ni_undo.target.lat&&trip.target[trip.active_idx].lon==ni_undo.target.lon;}
static int ni_action_live(u32 now){return ni_undo_live(now)||(ni_is_inferred()&&ni_inferred_ready&&!trip.paused&&now-ni_inferred_notice_at<30000u);}

/* Optional CTR5 extension. The endpoints and map fingerprint prevent an
 * itinerary or map change from applying a choice to a different leg. */
struct TripLegChoice {s32 from_lat,from_lon,to_lat,to_lon;u32 path,map;};
static struct TripLegChoice trip_leg_choices[TRIP_MAX_TARGETS];

static struct TripLegChoice trip_leg_identity(int leg){
 const struct TripTarget*to=&trip.target[leg];
 const struct TripTarget*from=leg?&trip.target[leg-1]:0;
 return (struct TripLegChoice){from?from->lat:0,from?from->lon:0,to->lat,to->lon,0,
  mob_hash(mob_hash(2166136261u,&rh,sizeof(rh)),&qadjmode,sizeof(qadjmode))};
}
static int trip_leg_choice_matches(const struct TripLegChoice*a,const struct TripLegChoice*b){
 return a->path&&a->from_lat==b->from_lat&&a->from_lon==b->from_lon&&
  a->to_lat==b->to_lat&&a->to_lon==b->to_lon&&a->map==b->map;
}
static u32 trip_leg_choice(int leg){
 struct TripLegChoice key=trip_leg_identity(leg);
 if(trip_leg_choice_matches(&trip_leg_choices[leg],&key))return trip_leg_choices[leg].path;
 for(int i=0;i<TRIP_MAX_TARGETS;i++)
  if(trip_leg_choice_matches(&trip_leg_choices[i],&key))return trip_leg_choices[i].path;
 return 0;
}
static void trip_set_leg_choice(int leg,u32 path){
 trip_leg_choices[leg]=trip_leg_identity(leg);
 trip_leg_choices[leg].path=path;
}
struct RoutePathKey {u32 hash,last;};
static void route_path_key_add(struct RoutePathKey*k,u32 arc){
 if(arc==ROUTE_NOARC||arc==k->last)return;
 k->hash=((k->hash?k->hash:2166136261u)^arc)*16777619u;
 k->last=arc;
}
static int trip_need_route=0,trip_route_defer=0,arrival_ticks=0;
static struct TripState trip_draft;
static int trip_draft_valid,trip_draft_start,trip_preview_failed;
enum { TRIP_PREVIEW_NONE,TRIP_PREVIEW_WAITING,TRIP_PREVIEW_ROUTING };
static int trip_manual_preview,trip_preview_replaced_route;
static int trip_start_pending,trip_start_calculating;
static int trip_point_start_pending; /* one-shot new single-leg destination, not a resume or reroute */
static const struct TripState*trip_itinerary(void){
 return trip_draft_valid?&trip_draft:&trip;
}
static void trip_discard_draft(void){
 trip_draft_valid=trip_draft_start=trip_preview_failed=trip_start_pending=0;
}
#include "route_recovery.h"
static const char*trip_preview_status(void){
 if(trip_retry.waiting)return gps.fix?"Retrying route":"Acquiring GPS";
 if(trip_start_pending)return gps.fix?"Calculating route":"Acquiring GPS";
 if(trip_manual_preview==TRIP_PREVIEW_WAITING)return "Acquiring GPS";
 if(trip_manual_preview==TRIP_PREVIEW_ROUTING)return gps.fix?"Calculating route":"Acquiring GPS";
 if(trip_preview_failed)return "Route unavailable";
 if(trip_draft_valid)return "Pending changes";
 if(trip_need_route)return gps.fix?"Calculating route":"Acquiring GPS";
 if(route_status==R_CALC)return "Calculating route";
 if(route_status>=R_NOFILE)return "Route unavailable";
 return 0;
}

/* All Yes/No confirmations share the established popup font face. */
enum {CONFIRMATION_FACE=1};
enum {MOD_NONE=0,MOD_INTELLIGENCE_NOTICE=11};
static int modal=MOD_NONE;
enum {DEST_PICK_NONE=0,DEST_PICK_ADD_STOP=1,DEST_PICK_CHANGE_DEST=2};

struct PhoneDestination {
 int valid;
 u8 ver;
 char action,sub;
 u16 seq;
 s32 lat,lon,b;
 u32 a,c;
 char hex[AP_HEX+1];
 char name[161];
};
static struct PhoneDestination phone_dest;static int phone_seq_seen_valid=0;static u16 phone_seq_seen=0;
struct TripStage {
 u8 active,batch,total,received;
 u32 mask;
 u32 updated_ms;
 struct TripTarget target[TRIP_MAX_TARGETS];
};
static struct TripStage trip_stage;
static struct TripState phone_undo_trip;
static struct TripTarget phone_undo_target;
static int phone_undo_valid=0,phone_undo_can_add=0;
static u32 phone_undo_until=0,phone_undo_serial=0,phone_link_seen_ms=0;
static int phone_undo_active(u32 now){return phone_undo_valid&&time_before_u32(now,phone_undo_until);}
static void phone_undo_clear(void){phone_undo_valid=0;phone_undo_can_add=0;}
static void trip_stage_clear(void){memzero(&trip_stage,sizeof(trip_stage));}
static int phone_qr_command(char sub,u32 arg);
static int phone_qr_start(u32 now);
static int qr_pill_presenting(void);
static void qr_pill_dismiss(void);
static void qr_pill_service(u32 now);
#define NOTICE_MS 1800u
static char notice_text[96]; /* Latest action, also used by native checks. */

static int suggested_place(struct SavedPlace*out);
static int frequent_current(struct MobPoint p,u32 now);
static int ni_favourite_valid;
static u32 ni_favourite_serial;
static struct MobPoint ni_favourite_point;
#include "trip_plan.h"
#include "route_prediction.h"
#include "call_ui.h"
static int dash_playing(void);
static int dash_player_visible(void);
struct HudBox;
static void dash_glass(struct HudBox b,int alert);
static void dash_card_glass(struct HudBox b,int alert,int role);
static int dash_notice_blocked(void);
static int dash_menu_docked(void);
static int dash_panel_width(void);
static int dash_corner_room(void);
static struct HudBox dash_clock_box(void);
static int dash_call_interrupt(u32 now);
static void dash_sug_reset(void);
static void dash_sug_settle(void);
#include "hud.h"
static void dash_clock(struct HudBox b);
static int dash_call_key(int code,u32 now);
static int dash_suggest_key(int code,u32 now);
static int dash_key(int code,u32 now);
static void messages_poll(u32 now){
 static u32 seen;
 struct MsgStatus s;
 int valid=hw_bluetooth_enabled&&btui.connected&&msg_peer[0]&&streq(msg_peer,btui.device_addr)&&
  call_read(MSG_STATUS,&s,sizeof(s))&&!s.peer[17]&&streq(s.peer,msg_peer)&&now-s.stamp<3000;
 int ready=valid&&s.ready;
 if(ready!=messages_ready){messages_ready=ready;call_serial++;}
 if(!valid){hud_clear_messages();return;}
 if(s.event&&s.event!=seen&&now-s.event<5000){
  seen=s.event;
  s.sender[55]=s.number[23]=s.text[95]=0;
  const char*name=s.sender;
  if(call_number(s.number)){
   const char*match=phone_lookup(s.number);
   if(!*name||!streq(match,s.number))name=match;
  }
  hud_queue_notice(*name?name:ui_tr("New message"),HUD_INFO,s.text);
 }
}
static int crop_label_hits_hud(int x0,int y0,int x1,int y1){
  if(map_label_right)return dash_label_blocked(x0,y0,x1,y1);
  static const u8 cards[]={HC_CLOCK,HC_SPEED,HC_ROAD,HC_TURN,HC_TURN_NEXT};
  u32 now=hud_now_ms();
  for(unsigned i=0;i<sizeof(cards);i++){
    const struct HudTween*t=&hud_tween[cards[i]];
    if(!t->seen)continue;
    struct HudBox b=hud_pose(t,now);
    if(b.a>0&&x1>=b.x-3&&x0<=b.x+b.w+3&&y1>=b.y-3&&y0<=b.y+b.h+3)return 1;
  }
  return 0;
}
static int crop_road_hud_shown(u32 now){
  if(dash_label_margin())return dash_road_visible();
  return !freecam&&hud_road_live&&roadctx.valid&&now-hud_road_at<HUD_ROAD_NAME_MS;
}
static int crop_label_repeats_hud(const char*name){
  return crop_road_hud_shown(hud_now_ms())&&drive_label_eq(name,roadctx.street);
}

/* Mark the exact diversion fork and rejoin points on the map; the saving text
 * and distance countdown live in the top status pill (and Route Intel). */
static void draw_diversion_markers(int z){
 if(!traffic_offer_valid())return;
 for(int k=0;k<2;k++){
  int i=k?traffic_offer_n-1:0,x,y;
  map_project_q8(traffic_path[i].lat,traffic_path[i].lon,z,&x,&y);
  if(x>=6*256&&x<=(W-6)*256&&y>=6*256&&y<=(H-6)*256){
   map_dot_q8(x,y,C_ROUTE_DIVERSION,5);map_dot_q8(x,y,C_MAP_BG,3);
  }
 }
}
static int trip_matches_poi(s32 lat,s32 lon){
 if(!trip.active||trip.count<1)return 0;
 for(int i=trip.active_idx;i<trip.count;i++){
  if(geo_seg_m(lat,lon,trip.target[i].lat,trip.target[i].lon)<=35u)return 1;
 }
 return 0;
}
static int poi_find_for_trip_target(int i,int ex,int ey){
 if(!trip.active||i<trip.active_idx||i>=trip.count)return -1;
 int best=-1;u32 best_d=0xffffffffu;
 for(int p=0;p<poi_visible;p++){
  u32 d=0;int hit=0;
  if(poi_labels[p].has_geo){
   d=geo_seg_m(trip.target[i].lat,trip.target[i].lon,poi_labels[p].lat,poi_labels[p].lon);
   if(d<=35u)hit=1;
   else if(iabs32(ex-poi_labels[p].x)<=9&&iabs32(ey-poi_labels[p].y)<=9&&d<=80u)hit=1;
  }else if(iabs32(ex-poi_labels[p].x)<=9&&iabs32(ey-poi_labels[p].y)<=9){
   d=(u32)(iabs32(ex-poi_labels[p].x)+iabs32(ey-poi_labels[p].y));hit=1;
  }
  if(hit&&d<best_d){best_d=d;best=p;}
 }
 return best;
}
static void trip_target_endpoint(int i,s32*lat,s32*lon){
 *lat=trip.target[i].lat;*lon=trip.target[i].lon;
 if(i==trip.active_idx&&route_status==R_READY&&route_n>=2&&!atlas_future_cost){
  *lat=route_lat[route_n-1];*lon=route_lon[route_n-1];
 }
}
static void poi_trip_prepare(int z){
 memzero(poi_trip_tinted,sizeof(poi_trip_tinted));
 if((rp_active&&(rp_mode==2||rp_mode==5))||!trip.active||trip.count<1)return;
 for(int i=trip.active_idx;i<trip.count;i++){
  s32 lat,lon;trip_target_endpoint(i,&lat,&lon);
  int x,y;map_project_q8(lat,lon,z,&x,&y);
  int p=poi_find_for_trip_target(i,x>>8,y>>8);
  if(p>=0)poi_trip_tinted[p]=1;
 }
}
static void draw_trip_markers(int z){
 if((rp_active&&(rp_mode==2||rp_mode==5))||!trip.active||trip.count<1)return;
 for(int i=trip.active_idx;i<trip.count;i++){
  s32 lat,lon;trip_target_endpoint(i,&lat,&lon);
  int x,y;map_project_q8(lat,lon,z,&x,&y);
  if(poi_find_for_trip_target(i,x>>8,y>>8)>=0)continue;
  if(x<6*256||x>(W-6)*256||y<6*256||y>(H-6)*256)continue;
  u16 mc=(i==trip.active_idx||i==trip.count-1)?C_ROUTE:C_ROUTE_FUTURE;
  if((trip.target[i].flags&TRIP_TGT_VIA)&&i!=trip.count-1){
   map_dot_q8(x,y,mc,3);
  }else{
   map_dot_q8(x,y,mc,5);map_dot_q8(x,y,C_MAP_BG,3);
   if(i==trip.count-1)map_dot_q8(x,y,C_ROUTE,1);
  }
 }
}
static int camera_marker_active(void){
 return camera_visible&&gps.fix&&pref.cameras&&(region_flags&2)&&
        camera_current.kind>=1&&camera_current.kind<=3&&
        camera_current.iso[0]==region_iso[0]&&camera_current.iso[1]==region_iso[1];
}
static void draw_camera_marker(int z){
 if(!camera_marker_active())return;
 s32 lat=camera_average?camera_current.endlat:camera_current.lat;
 s32 lon=camera_average?camera_current.endlon:camera_current.lon;
 int xq,yq;map_project_q8(lat,lon,z,&xq,&yq);
 int x=(xq+128)>>8,y=(yq+128)>>8;
 if(x<10||x>W-10||y<10||y>H-10)return;
 int icon=camera_current.kind-1;
 int over=camera_is_overspeed();
 u16 backing=over?(theme_resolved?rgb(38,16,20):rgb(255,238,240)):(theme_resolved?rgb(13,26,41):rgb(237,245,253));
 u16 rim=over?(theme_resolved?rgb(245,98,108):rgb(198,42,56)):(theme_resolved?map_label_accent():rgb(0,118,200));
 u16 ink=over?rim:(theme_resolved?rgb(236,244,252):rgb(18,34,52));
 u16 red=theme_resolved?rgb(255,96,96):rgb(212,40,52);
 int rim_scale=over?15:14;
 for(int j=0;j<18;j++)for(int i=0;i<18;i++){
  int at=j*18+i,sx=x+i-9,sy=y+j-9;
  blend_pixel(sx,sy,backing,(cam_badge_coverage[0][at]*14+7)/15);
  blend_pixel(sx,sy,rim,(cam_badge_coverage[1][at]*rim_scale+7)/15);
  blend_pixel(sx,sy,ink,cam_badge_coverage[2+icon][at]);
  if(icon==1)blend_pixel(sx,sy,over?ink:red,cam_badge_coverage[5][at]);
 }
}
static void draw_map_at_zoom(int z){
 int side=dash_label_margin();
 map_label_left=side>0?side+4:4;map_label_right=side?(side<0?W+side-4:W-4):0;
 map_label_top=dash_label_top(side);
 z=freecam_render_zoom(z);
 perspective_scale_update();
 visual_snap_for_draw(z);
 if(!freecam||z>6)drive_label_prepare(z);
 draw_map_geometry(z);draw_route_overlay(z);draw_map_labels(z);if(!freecam||z>6)drive_label_render(z);poi_trip_prepare(z);poi_render();draw_diversion_markers(z);draw_trip_markers(z);rp_draw_map_pins(z);draw_camera_marker(z);
 draw_car_marker(z);draw_explore_crosshair();map_label_right=0;
}
static void draw_map_background(void){draw_map_at_zoom(active_zoom());}

/* CLP2 is the only saved-place layout. Reject unsupported or truncated files. */
static int read_places(const char*path,struct SavedPlace*a,int cap){
 long fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;u32 magic=0,count=0;int got=0;
 if(s_read((int)fd,&magic,4)==4&&magic==0x32504c43u&&s_read((int)fd,&count,4)==4&&count<=(u32)cap){
  for(u32 i=0;i<count;i++){
   if(s_read((int)fd,&a[i],sizeof(a[i]))!=(long)sizeof(a[i])){got=0;break;}
   a[i].name[160]=0;char n[161];copystr(n,sizeof(n),a[i].name);copystr(a[i].name,sizeof(a[i].name),n);got++;
  }
 }
 s_close((int)fd);return got;
}
static void write_places(const char*path,const struct SavedPlace*a,int n){long fd=s_open(path,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);if(fd<0)return;u32 magic=0x32504c43u,count=(u32)n;s_write((int)fd,&magic,4);s_write((int)fd,&count,4);if(n>0)s_write((int)fd,a,(unsigned)n*sizeof(*a));s_close((int)fd);}
static int same_place(const struct SavedPlace*a,s32 lat,s32 lon){return iabs32(a->lat-lat)<=8&&iabs32(a->lon-lon)<=8;}
static void add_recent(const char*name,s32 lat,s32 lon){int found=-1;for(int i=0;i<nrecents;i++)if(same_place(&recents[i],lat,lon)){found=i;break;}struct SavedPlace p;p.lat=lat;p.lon=lon;copystr(p.name,sizeof(p.name),name&&name[0]?name:"MAP POINT");if(found>=0){for(int i=found;i>0;i--)recents[i]=recents[i-1];recents[0]=p;}else{if(nrecents<RECENT_MAX)nrecents++;for(int i=nrecents-1;i>0;i--)recents[i]=recents[i-1];recents[0]=p;}write_places(RECENT_PATH,recents,nrecents);}
static int fave_contains(s32 lat,s32 lon){for(int i=0;i<nfaves;i++)if(same_place(&faves[i],lat,lon))return i;return-1;}
static void notice_success(const char*s);
static void add_fave_place(const char*name,s32 lat,s32 lon){struct SavedPlace p;p.lat=lat;p.lon=lon;copystr(p.name,sizeof(p.name),name&&name[0]?name:"MAP POINT");if(fave_contains(lat,lon)>=0)return;if(nfaves<FAVE_MAX)faves[nfaves++]=p;else{for(int i=1;i<FAVE_MAX;i++)faves[i-1]=faves[i];faves[FAVE_MAX-1]=p;}write_places(FAVES_PATH,faves,nfaves);notice_success(ui_tr("Favourite saved"));}
static int fave_needs_name(const char*name){return !name||!name[0]||streq(name,"MAP POINT")||streq(name,"FUEL")||streq(name,"PARKING")||streq(name,"HOSPITAL");}
static void add_fave_or_name(const char*name,s32 lat,s32 lon){if(fave_needs_name(name)){keyboard_open_fave_name(lat,lon);screen=SCR_KEY;}else add_fave_place(name,lat,lon);}
static void add_fave(const struct SavedPlace*p){if(p)add_fave_or_name(p->name,p->lat,p->lon);}
static void remove_fave(int idx){if(idx<0||idx>=nfaves)return;for(int i=idx+1;i<nfaves;i++)faves[i-1]=faves[i];nfaves--;write_places(FAVES_PATH,faves,nfaves);notice_success(ui_tr("Favourite removed"));}
static void rename_fave(int idx,const char*name){if(idx<0||idx>=nfaves||!name||!name[0])return;char next[sizeof(faves[0].name)];copystr_limit(next,sizeof(next),name,40);if(streq(faves[idx].name,next))return;copystr(faves[idx].name,sizeof(faves[idx].name),next);write_places(FAVES_PATH,faves,nfaves);notice_success(ui_tr("Favourite renamed"));}
static void keyboard_open_fave_rename(int idx){if(idx<0||idx>=nfaves)return;kbd_action=KBD_RENAME_FAVE;kbd_fave_idx=idx;kbd_place_lat=faves[idx].lat;kbd_place_lon=faves[idx].lon;copystr_limit(kbd_text,sizeof(kbd_text),faves[idx].name,40);keyboard_begin();}

/* clioa2dp publishes validated CLP2 packets here. The packet carries a default
 * action (N = route as new, S = add as stop). If the user explicitly entered
 * ADD STOP / CHANGE DESTINATION -> SEND FROM PHONE on the Carminat, that local
 * action takes precedence for the next received destination. */
static void notice_set(const char*s,int is_error){
 copystr(notice_text,sizeof(notice_text),s&&s[0]?s:ui_tr("Done"));
 hud_status_notice(notice_text,is_error?HUD_ERROR:HUD_SUCCESS);
}
static void notice_success(const char*s){notice_set(s,0);}
static void notice_fail(const char*s){notice_set(s,1);}
static int hex_nibble(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return-1;}
static void nav_chime_emit(u32 id,u32 kind){
 if(!hw_bluetooth_enabled||!bt_source_selected())return;
 if(kind==3u&&pref.nav_chimes<1)return;
 if((kind==4u||kind==5u)&&pref.nav_chimes<2)return;
 camera_sound_request(0x80000000u|(id&0x7fffffffu),kind);
}
static void phone_ack_write(u16 seq,int ok,int chime){
 int eff_chime=(chime==3&&(!hw_bluetooth_enabled||pref.nav_chimes<1))?0:chime;
 char b[96];b[0]=0;
 appendstr(b,sizeof(b),"SEQ=");append_int(b,sizeof(b),(int)seq);appendstr(b,sizeof(b),"\nRES=");
 appendstr(b,sizeof(b),ok?"OK":"NACK");appendstr(b,sizeof(b),"\nCHIME=");
 append_int(b,sizeof(b),eff_chime);appendstr(b,sizeof(b),"\n");
 long fd=s_open(BT_NAV_ACK_TMP_PATH,O_WRONLY_|O_CREAT_|O_TRUNC_,0666);
 if(fd>=0){
  long w=s_write((int)fd,b,slen(b));s_close((int)fd);
  if(w==(long)slen(b)){if(s_rename(BT_NAV_ACK_TMP_PATH,BT_NAV_ACK_PATH)<0)s_unlink(BT_NAV_ACK_TMP_PATH);}
  else s_unlink(BT_NAV_ACK_TMP_PATH);
 }
}
/* 12-byte packed prefs.ini profile shared identically with ClioPlay Link v3.0–v4.0.
 * out[5] bit 0 = gps_hud (v3.0+); bits 1..7 carry v4.0 booleans transparently! */
static void clio_prefs_pack(u8 out[12]){
 int tz=pref.hoff*60+pref.moff;
 if(tz<-720)tz=-720;if(tz>840)tz=840;
 out[0]=1u;
 out[1]=(u8)(pref.bright<10?10:pref.bright>100?100:pref.bright);
 out[2]=(u8)((pref.theme&3)|((pref.units&3)<<2)|((pref.cameras&3)<<4)|((pref.nav_chimes&3)<<6));
 out[3]=(u8)(1|(pref.clock_auto?2:0)|(pref.top_swap?4:0)|(pref.bottom_swap?8:0)|
  (pref.learn_history?16:0)|(pref.destination_predictions?32:0)|(pref.diversions?64:0)|(pref.debug?128:0));
 out[4]=(u8)(pref.language>=0&&pref.language<UI_LANGUAGE_COUNT?pref.language:0);
 out[5]=(u8)((pref.gps_hud?1:0)|(pref.auto_solar?2:0)|(pref.auto_lights?4:0)|
  (pref.avoid_motorways?8:0)|(pref.avoid_tolls?16:0)|(pref.avoid_ferries?32:0)|
  (pref.trip_summary?64:0)|(pref.lane_guidance?128:0));
 out[6]=(u8)(pref.day_start&0xff);out[7]=(u8)((pref.day_start>>8)&0xff);
 out[8]=(u8)(pref.night_start&0xff);out[9]=(u8)((pref.night_start>>8)&0xff);
 u16 tz_u=(u16)(s16)tz;
 out[10]=(u8)(tz_u&0xff);out[11]=(u8)((tz_u>>8)&0xff);
}
static void trip_schedule_route(void);
static int clio_prefs_unpack_ex(const u8 in[12],int has_v4){
 if(in[0]!=1u)return 0;
 int bright=(int)in[1];
 int theme=in[2]&3,units=(in[2]>>2)&3,cameras=(in[2]>>4)&3,chimes=(in[2]>>6)&3;
 int lang=(int)in[4],gps_hud=in[5]&1;
 int day_s=(int)in[6]|((int)in[7]<<8),night_s=(int)in[8]|((int)in[9]<<8);
 s16 tz=(s16)((u16)in[10]|((u16)in[11]<<8));
 if(bright<10||bright>100||theme>2||units>2||cameras>3||chimes>2||lang>=UI_LANGUAGE_COUNT)return 0;
 if(!clio_theme_schedule_valid(day_s,night_s)||tz<-720||tz>840)return 0;
 int old_learn=pref.learn_history,old_pred=pref.destination_predictions,old_div=pref.diversions;
 int old_avoid=(pref.avoid_motorways?1:0)|(pref.avoid_tolls?2:0)|(pref.avoid_ferries?4:0);
 int old_bright=pref.bright;pref.theme=theme;pref.units=units;
 pref.cameras=hw_bluetooth_enabled?cameras:(cameras?1:0);
 pref.nav_chimes=hw_bluetooth_enabled?chimes:0;
 pref.autozoom=1;pref.clock_auto=(in[3]&2)?1:0;
 pref.top_swap=(in[3]&4)?1:0;pref.bottom_swap=(in[3]&8)?1:0;
 pref.learn_history=(in[3]&16)?1:0;pref.destination_predictions=(in[3]&32)?1:0;
 pref.diversions=(in[3]&64)?1:0;pref.debug=(in[3]&128)?1:0;
 pref.language=lang;pref.gps_hud=gps_hud;
 if(has_v4||(in[5]&0xfeu)){
  pref.auto_solar=(in[5]&2)?1:0;
  pref.auto_lights=(in[5]&4)?1:0;
  pref.avoid_motorways=(in[5]&8)?1:0;
  pref.avoid_tolls=(in[5]&16)?1:0;
  pref.avoid_ferries=(in[5]&32)?1:0;
  pref.trip_summary=(in[5]&64)?1:0;
  pref.lane_guidance=(in[5]&128)?1:0;
 }
 pref.day_start=day_s;pref.night_start=night_s;
 pref.hoff=tz/60;pref.moff=tz%60;
 if(old_learn&&!pref.learn_history){(void)forecast_habitual_revoke();mob_stop_recording();traffic_invalidate();traffic_learning_reset();ml_park_valid=ml_stop_valid=0;ml_route_var_ds=0;ml_offer_kind=0;}
 if(old_pred&&!pref.destination_predictions){mob_suggest_valid=0;ml_park_valid=ml_stop_valid=0;mob_predict_ms=0;}
 if(old_div!=pref.diversions)traffic_invalidate();
 int new_avoid=(pref.avoid_motorways?1:0)|(pref.avoid_tolls?2:0)|(pref.avoid_ferries?4:0);
 if(new_avoid!=old_avoid&&trip.active&&route_status==R_READY)trip_schedule_route();
 refresh_theme();
 if(bright!=old_bright){pref.bright=bright;display_brightness[theme_resolved?1:0]=bright;}
 apply_brightness();debug_state_write();
 if(!pref.debug)remove_stale_logs();
 clock_next_ms=0;prefs_mark_dirty();render_background_dirty=1;
 return 1;
}
static int clio_prefs_unpack(const u8 in[12]){
 return clio_prefs_unpack_ex(in,(in[5]&0xfeu)!=0);
}
static int parse_u32_str(const char*s,u32*out){
 if(!s||*s<'0'||*s>'9')return 0;u32 v=0;
 while(*s>='0'&&*s<='9'){u32 d=(u32)(*s-'0');if(v>(0xffffffffu-d)/10u)return 0;v=v*10u+d;s++;}
 if(*s)return 0;*out=v;return 1;
}
static void poll_phone_destination(void){
 if(!hw_bluetooth_enabled)return;
 char b[448];long fd=s_open(BT_NAV_PATH,O_RDONLY_,0);if(fd<0)return;
 long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return;b[n]=0;
 int have_seq=0,have_action=0,have_lat=0,have_lon=0;
 int seqi=0;u8 ver=2;char action=0,sub=0;s32 lat=0,lon=0,bv=0;u32 av=0,cv=0;
 char hex[AP_HEX+1]="",name[161];copystr(name,sizeof(name),"PHONE DESTINATION");
 char*ln=b;
 for(long i=0;i<=n;i++){
  if(b[i]=='\r'||b[i]=='\n'||b[i]==0){
   char save=b[i];b[i]=0;
   if(starts(ln,"VER=")){int v=atoi0(ln+4);if(v==2||v==3)ver=(u8)v;}
   else if(starts(ln,"SEQ=")){seqi=atoi0(ln+4);have_seq=seqi>=0&&seqi<=65535;}
   else if(starts(ln,"ACTION=")){action=ln[7];have_action=(action=='N'||action=='S'||action=='T'||action=='F'||action=='P'||action=='C'||action=='Q'||action=='H'||action=='W'||action=='A'||action=='V')&&ln[8]==0;}
   else if(starts(ln,"SUB=")){if(ln[4]&&!ln[5])sub=ln[4];}
   else if(starts(ln,"LAT=")){lat=(s32)atoi0(ln+4);have_lat=lat>=-9000000&&lat<=9000000;}
   else if(starts(ln,"LON=")){lon=(s32)atoi0(ln+4);have_lon=lon>=-18000000&&lon<=18000000;}
   else if(starts(ln,"A=")){(void)parse_u32_str(ln+2,&av);}
   else if(starts(ln,"B=")){bv=(s32)atoi0(ln+2);}
   else if(starts(ln,"C=")){(void)parse_u32_str(ln+2,&cv);}
   else if(starts(ln,"HEX=")){copystr(hex,sizeof(hex),ln+4);}
   else if(starts(ln,"NAME=")){copystr_limit(name,sizeof(name),ln+5,40);}
   if(!save)break;ln=b+i+1;
  }
 }
 if(!have_seq||!have_action)return;
 if((action=='N'||action=='S'||action=='T'||action=='F')&&(!have_lat||!have_lon))return;
 u16 seq=(u16)seqi;
 if(phone_seq_seen_valid&&phone_seq_seen==seq)return;
 phone_seq_seen=seq;phone_seq_seen_valid=1;
 phone_dest.valid=1;phone_dest.ver=ver;phone_dest.seq=seq;phone_dest.action=action;phone_dest.sub=sub;
 phone_dest.lat=lat;phone_dest.lon=lon;phone_dest.a=av;phone_dest.b=bv;phone_dest.c=cv;
 copystr(phone_dest.hex,sizeof(phone_dest.hex),hex);
 copystr(phone_dest.name,sizeof(phone_dest.name),name[0]?name:"PHONE DESTINATION");
}
static void phone_destination_clear(void){phone_dest.valid=0;}

static struct TripTarget* trip_current(void){if(!trip.active||trip.count<1||trip.active_idx>=trip.count)return 0;return &trip.target[trip.active_idx];}
static int trip_current_is_destination(void){return trip.active&&trip.count&&trip.active_idx==trip.count-1;}
/* Older CTR5 readers can still load the itinerary before the optional
 * route preferences. Publish the itinerary and preferences together. */
#define TRIP_CHOICE_MAGIC 0x31525043u /* CPR1 */
static void save_trip(void){
 if(trip_preview_replaced_route||ni_is_inferred())return;
 long fd=s_open(TRIP_PATH ".tmp",O_WRONLY_|O_CREAT_|O_TRUNC_,0666);
 if(fd<0)return;
 u32 magic=0x35525443u,choices=TRIP_CHOICE_MAGIC;
 int ok=s_write((int)fd,&magic,4)==4&&s_write((int)fd,&trip,sizeof(trip))==(long)sizeof(trip)&&
  s_write((int)fd,&choices,4)==4&&
  s_write((int)fd,trip_leg_choices,sizeof(trip_leg_choices))==(long)sizeof(trip_leg_choices);
 s_close((int)fd);
 if(!ok||s_rename(TRIP_PATH ".tmp",TRIP_PATH)<0)s_unlink(TRIP_PATH ".tmp");
}
static void load_trip(void){
 ni_promote_trip();
 memzero(trip_leg_choices,sizeof(trip_leg_choices));
 memzero(&trip,sizeof(trip));long fd=s_open(TRIP_PATH,O_RDONLY_,0);if(fd<0)return;
 u32 magic=0;
 if(s_read((int)fd,&magic,4)!=4){s_close((int)fd);return;}
 if(magic==0x35525443u){
  struct TripState saved;
  int ok=s_read((int)fd,&saved,sizeof(saved))==(long)sizeof(saved);
  if(ok&&s_read((int)fd,&magic,4)==4&&magic==TRIP_CHOICE_MAGIC&&
     s_read((int)fd,trip_leg_choices,sizeof(trip_leg_choices))!=(long)sizeof(trip_leg_choices))
   memzero(trip_leg_choices,sizeof(trip_leg_choices));
  s_close((int)fd);
  if(!ok||saved.count>TRIP_MAX_TARGETS||saved.active>1||saved.paused>1||(!saved.count&&saved.active)||(saved.count&&saved.active_idx>=saved.count))return;
  trip=saved;for(int i=0;i<trip.count;i++)trip.target[i].name[160]=0;
 }else if(magic==0x34525443u){
  struct TripStateV4 saved;
  int ok=s_read((int)fd,&saved,sizeof(saved))==(long)sizeof(saved);
  s_close((int)fd);
  if(!ok||saved.count>10||saved.active>1||saved.paused>1||(!saved.count&&saved.active)||(saved.count&&saved.active_idx>=saved.count))return;
  trip.active=saved.active;trip.count=saved.count;trip.active_idx=saved.active_idx;trip.paused=0;
  for(int i=0;i<trip.count;i++){
   trip.target[i].lat=saved.target[i].lat;trip.target[i].lon=saved.target[i].lon;
   copystr(trip.target[i].name,sizeof(trip.target[i].name),saved.target[i].name);
   trip.target[i].flags=0;
  }
 }else{
  s_close((int)fd);
 }
}
static void trip_schedule_route(void){trip_retry_clear();trip_point_start_pending=0;arrival_ticks=0;trip_need_route=1;trip_route_defer=1;route_cancel();}
static void trip_request_route(void){
 const struct TripTarget*t=trip_start_calculating?&trip_draft.target[trip_draft.active_idx]:trip_current();
 arrival_ticks=0;
 if(!t||(!trip_start_calculating&&trip.paused)){trip_need_route=trip_route_defer=0;return;}
 if(!gps.fix){trip_need_route=1;route_cancel();return;}
 trip_need_route=trip_route_defer=0;
 route_start(t->lat,t->lon);
}
static void set_destination(const char*name,s32 lat,s32 lon){
 ni_promote_trip();ni_learning_influenced();
 trip_discard_draft();
 memzero(trip_leg_choices,sizeof(trip_leg_choices));
 memzero(&trip,sizeof(trip));trip.active=1;trip.count=1;trip.active_idx=0;trip.target[0].lat=lat;trip.target[0].lon=lon;
 copystr(trip.target[0].name,sizeof(trip.target[0].name),name&&name[0]?name:"MAP POINT");
 save_trip();add_recent(trip.target[0].name,lat,lon);trip_schedule_route();trip_point_start_pending=1;
 ml_slowdown_seen_n=0;ml_congestion_seen_n=0;ml_check_parking_offer(lat,lon);
 if(mob_origin_valid||gps.fix){
  struct MobPoint org=mob_origin_valid?mob_live.origin:(struct MobPoint){car_lat(),car_lon()};
  ml_check_stop_offer(org,(struct MobPoint){lat,lon},mob_time(hud_now_ms()));
 }else ml_stop_valid=0;
 notice_success(ui_tr(gps.fix?"Route started":"Queued - waiting for GPS"));
}
static void mobility_append_coord(char*b,unsigned cap,s32 value){
 if(value<0){appendstr(b,cap,"-");value=-value;}append_int(b,cap,value/100000);appendstr(b,cap,".");
 char digits[6];for(int i=4;i>=0;i--){digits[i]=(char)('0'+value%10);value/=10;}digits[5]=0;appendstr(b,cap,digits);
}
/* Cache the bounded remote tile lookup per destination. Do not change the
 * car's road context, course, map centre, or any persistent data. */
static void suggested_settlement_tile(struct Tile*t,struct MobPoint p,u32*best,char*out,unsigned cap){
 if(!t||t->len<8)return;
 const u8*q=t->data,*end=q+t->len;unsigned ng=rd16(q),nl=rd16(q+2);q+=8;
 for(unsigned i=0;i<ng;i++){if(end-q<4)return;unsigned n=q[2];q+=4;if((unsigned)(end-q)<n*4u)return;q+=n*4u;}
 int span=span_for_level(t->lvl);
 for(unsigned i=0;i<nl;i++){
  if(end-q<8)return;unsigned kind=q[0],n=q[6];
  struct MobPoint loc={(s32)t->ty*span+map_tile_offset(rd16(q+4),(u32)span),(s32)t->tx*span+map_tile_offset(rd16(q+2),(u32)span)};
  q+=8;if((unsigned)(end-q)<n)return;
  if(kind>=3&&kind<=5&&n&&n<113){
   u32 d=mob_dist(p,loc);if(d<*best&&d<=(kind==5?1000u:1500u)){
    *best=d;char text[113];for(unsigned k=0;k<n;k++)text[k]=(char)q[k];text[n]=0;copystr(out,cap,text);
   }
  }
  q+=n;
 }
}
static int suggested_road_name(struct MobPoint p,char*out,unsigned cap){
 static u32 serial;static struct MobPoint last;static int had_map=-1;static char name[113];
 if(serial!=mob_suggest_serial||last.lat!=p.lat||last.lon!=p.lon||had_map!=mapok){
  serial=mob_suggest_serial;last=p;had_map=mapok;name[0]=0;
  if(mapok&&mh.maxlvl>=6&&map_view_covered(p.lat,p.lon)){
   int tx=tile_div(p.lon,6),ty=tile_div(p.lat,6);u32 best=1600;struct RoadGeomRef winner={0};
   for(int y=ty-1;y<=ty+1;y++)for(int x=tx-1;x<=tx+1;x++)
    if(map_tile_in_pack(6,x,y))scan_road_tile_mode(get_tile(6,x,y),p.lat,p.lon,&best,&winner,0);
   if(winner.valid){struct RoadCtx ctx={0};if(read_road_meta(get_tile(6,winner.tx,winner.ty),winner.mi,&ctx))copystr(name,sizeof(name),ctx.street);}
  }
  if(!name[0]&&mapok&&map_view_covered(p.lat,p.lon)){
   int z=mh.maxlvl>=5?5:mh.maxlvl;if(z>=mh.minlvl){
    int tx=tile_div(p.lon,z),ty=tile_div(p.lat,z);u32 best=1501u;
    /* Bounded nearby labels, never a remote or invented settlement. */
    for(int y=ty-2;y<=ty+2;y++)for(int x=tx-2;x<=tx+2;x++)if(map_tile_in_pack(z,x,y))
     suggested_settlement_tile(get_tile((u8)z,x,y),p,&best,name,sizeof(name));
   }
  }
 }
 copystr(out,cap,name);return name[0]!=0;
}
static int ml_poi_is_generic(const char*s);
static int suggested_place(struct SavedPlace*out){
 if(!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL||!pref.destination_predictions||!mob_suggest_valid||trip.active||trip.count||mob_declined_destination(mob_suggest_point))return 0;
 struct MobPoint p=mob_suggest_point;
 if(mapok&&!map_view_covered(p.lat,p.lon))return 0;
 u32 best=101;const struct SavedPlace*chosen=0;
 for(int i=0;i<nfaves;i++){u32 d=mob_dist(p,(struct MobPoint){faves[i].lat,faves[i].lon});if(d<best&&faves[i].name[0]&&!streq(faves[i].name,"MAP POINT")&&!streq(faves[i].name,"PHONE DESTINATION")){best=d;chosen=&faves[i];}}
 if(!chosen)for(int i=0;i<nrecents;i++){u32 d=mob_dist(p,(struct MobPoint){recents[i].lat,recents[i].lon});if(d<best&&recents[i].name[0]&&!streq(recents[i].name,"MAP POINT")&&!streq(recents[i].name,"PHONE DESTINATION")){best=d;chosen=&recents[i];}}
 if(chosen&&(!mapok||map_view_covered(chosen->lat,chosen->lon)))*out=*chosen;
 else{
  memzero(out,sizeof(*out));out->lat=p.lat;out->lon=p.lon;
  u8 pk=0;s32 plat=0,plon=0;char pname[113];
  if(ml_find_poi_at(p.lat,p.lon,0,&pk,&plat,&plon,pname,sizeof(pname))&&!ml_poi_is_generic(pname)){
   copystr(out->name,sizeof(out->name),pname);
  }else if(!suggested_road_name(p,out->name,sizeof(out->name))){mobility_append_coord(out->name,sizeof(out->name),p.lat);appendstr(out->name,sizeof(out->name),", ");mobility_append_coord(out->name,sizeof(out->name),p.lon);}
 }
 return !mob_declined_destination((struct MobPoint){out->lat,out->lon});
}
/* Startup prompt is deliberately separate from route prediction. One prompt
 * per boot, only on live stationary GPS before any journey has started. */
static u32 frequent_boot_session,frequent_still_at,frequent_last_at;
static struct MobPoint frequent_still_point;
static int frequent_still,frequent_boot_pending;
static void frequent_arm_startup(void){ni_favourite_valid=0;frequent_boot_session=mob_session_generation;frequent_boot_pending=1;frequent_still=0;}
static int frequent_fave_near(struct MobPoint p){
 for(int i=0;i<nfaves;i++)if(mob_dist(p,(struct MobPoint){faves[i].lat,faves[i].lon})<=MOB_DEST_RADIUS)return 1;
 return 0;
}
static int frequent_current(struct MobPoint p,u32 now){
 return ni_history_enabled()&&pref.nav_autonomy!=NI_MANUAL&&pref.destination_predictions&&mob_recording&&mob_session_generation==frequent_boot_session&&
  !mob_started&&!trip.active&&!trip.count&&nfaves<FAVE_MAX&&!frequent_fave_near(p)&&gps.fix&&mob_rmc_fix&&now-mob_rmc_ms<=2500u&&mob_rmc_speed<=10&&mob_dist(p,mob_rmc_point)<=MOB_DEST_RADIUS;
}
static int frequent_named_place(struct MobPoint p,struct SavedPlace*out){
 memzero(out,sizeof(*out));out->lat=p.lat;out->lon=p.lon;
 u32 best=MOB_DEST_RADIUS+1u;const struct SavedPlace*chosen=0;
 for(int i=0;i<nrecents;i++){u32 d=mob_dist(p,(struct MobPoint){recents[i].lat,recents[i].lon});if(d<best&&recents[i].name[0]&&!streq(recents[i].name,"MAP POINT")&&!streq(recents[i].name,"PHONE DESTINATION")){best=d;chosen=&recents[i];}}
 if(chosen){copystr(out->name,sizeof(out->name),chosen->name);return 1;}
 u8 pk=0;s32 plat=0,plon=0;char pname[113];
 if(ml_find_poi_at(p.lat,p.lon,0,&pk,&plat,&plon,pname,sizeof(pname))&&!ml_poi_is_generic(pname)){
  copystr(out->name,sizeof(out->name),pname);return 1;
 }
 if(suggested_road_name(p,out->name,sizeof(out->name)))return 1;
 return 0;
}
static int ml_poi_is_generic(const char*s){
 return !s||!s[0]||streq(s,"FUEL")||streq(s,"PARKING")||streq(s,"HOSPITAL");
}
static void ml_scan_poi_tile(struct Tile*t,s32 lat,s32 lon,int only_kind,int*found,u32*best_d,u8*bk,s32*blat,s32*blon,char*bname,unsigned name_cap){
 if(!t||t->len<8u)return;
 const u8*p=t->data,*end=t->data+t->len;
 u16 ng=rd16(p),nl=rd16(p+2);p+=8;
 for(u16 f=0;f<ng&&p+4<=end;f++){int np=p[2];p+=4+(unsigned)np*4u;if(p>end)return;}
 int span=span_for_level((int)t->lvl);
 for(u16 i=0;i<nl&&p+8<=end;i++){
  int kind=p[0];u16 lx=rd16(p+2),ly=rd16(p+4);int tl=p[6];p+=8;
  if(p+tl>end)return;
  if(kind>=6&&kind<=8&&(!only_kind||kind==only_kind)&&tl>0&&tl<113){
   s32 plon=(s32)t->tx*span+map_tile_offset(lx,(u32)span);
   s32 plat=(s32)t->ty*span+map_tile_offset(ly,(u32)span);
   u32 max_d=kind==6?55u:(kind==7?75u:100u);
   u32 d=geo_seg_m(lat,lon,plat,plon);
   if(d<=max_d){
    char b[113];for(int j=0;j<tl;j++)b[j]=(char)p[j];b[tl]=0;
    int better=!*found||d<*best_d||(d<=*best_d+20u&&ml_poi_is_generic(bname)&&!ml_poi_is_generic(b));
    if(better){
     *found=1;*best_d=d;*bk=(u8)kind;*blat=plat;*blon=plon;
     if(bname&&name_cap)copystr(bname,name_cap,b);
    }
   }
  }
  p+=tl;
 }
}
static int ml_find_poi_at(s32 lat,s32 lon,int only_kind,u8*out_kind,s32*out_lat,s32*out_lon,char*out_name,unsigned name_cap){
 if(out_name&&name_cap)out_name[0]=0;
 if(!mapok)return 0;
 int found=0;u32 best_d=0xffffffffu;u8 bk=0;s32 blat=0,blon=0;
 char bname[113];bname[0]=0;
 int lvls[2]={5,3};
 for(int li=0;li<2&&!found;li++){
  int lvl=lvls[li];
  if(lvl<(int)mh.minlvl||lvl>(int)mh.maxlvl)continue;
  int cx=tile_div(lon,lvl),cy=tile_div(lat,lvl);
  for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
   if(map_tile_in_pack(lvl,cx+dx,cy+dy))
    ml_scan_poi_tile(get_tile((u8)lvl,cx+dx,cy+dy),lat,lon,only_kind,&found,&best_d,&bk,&blat,&blon,bname,sizeof(bname));
  }
 }
 if(!found)return 0;
 if(out_kind)*out_kind=bk;
 if(out_lat)*out_lat=blat;
 if(out_lon)*out_lon=blon;
 if(out_name&&name_cap)copystr(out_name,name_cap,bname);
 return 1;
}
/* Match an unguided car-park arrival (100-600 m away) to a unique saved
 * Favourite (or Recent when no Favourite applies), never linking if another
 * saved place sits closer than 100 m to the parking spot itself. */
static int ml_unguided_parking_target(struct MobPoint park,struct MobPoint*out){
 for(int i=0;i<nfaves;i++){
  if(mob_dist(park,(struct MobPoint){faves[i].lat,faves[i].lon})<100u)return 0;
 }
 int hits=0,best=-1;
 for(int i=0;i<nfaves;i++){
  u32 d=mob_dist(park,(struct MobPoint){faves[i].lat,faves[i].lon});
  if(d>=100u&&d<=600u){hits++;best=i;}
 }
 if(hits==1){
  if(out)*out=(struct MobPoint){faves[best].lat,faves[best].lon};
  return 1;
 }
 if(hits>1)return 0;
 for(int i=0;i<nrecents;i++){
  if(mob_dist(park,(struct MobPoint){recents[i].lat,recents[i].lon})<100u)return 0;
 }
 hits=0;best=-1;
 for(int i=0;i<nrecents;i++){
  u32 d=mob_dist(park,(struct MobPoint){recents[i].lat,recents[i].lon});
  if(d>=100u&&d<=600u){hits++;best=i;}
 }
 if(hits==1){
  if(out)*out=(struct MobPoint){recents[best].lat,recents[best].lon};
  return 1;
 }
 return 0;
}
/* Resolve a human-readable label for an unguided recurring intermediate stop:
 * saved Favourite -> mapped Fuel/Parking/Hospital POI -> saved Recent. */
static int ml_resolve_stop_name(struct MobPoint stop,char*out,unsigned cap){
 if(!out||!cap)return 0;
 out[0]=0;
 u32 best=121u;const struct SavedPlace*chosen=0;
 for(int i=0;i<nfaves;i++){
  u32 d=mob_dist(stop,(struct MobPoint){faves[i].lat,faves[i].lon});
  if(d<best&&faves[i].name[0]){best=d;chosen=&faves[i];}
 }
 if(chosen){copystr(out,cap,chosen->name);return 1;}
 u8 pk=0;s32 plat=0,plon=0;char pname[113];
 if(ml_find_poi_at(stop.lat,stop.lon,0,&pk,&plat,&plon,pname,sizeof(pname))&&pname[0]){
  copystr(out,cap,pname);return 1;
 }
 best=121u;chosen=0;
 for(int i=0;i<nrecents;i++){
  u32 d=mob_dist(stop,(struct MobPoint){recents[i].lat,recents[i].lon});
  if(d<best&&recents[i].name[0]&&!streq(recents[i].name,"MAP POINT")&&!streq(recents[i].name,"PHONE DESTINATION")){best=d;chosen=&recents[i];}
 }
 if(chosen){copystr(out,cap,chosen->name);return 1;}
 return 0;
}
static void frequent_startup_service(u32 now,int fresh);
static void ni_service(u32 now,int fresh);
#include "history_archive.h"
/* Road-class and endpoint-context policy for live arrival confirmation (read-only).
 * - Active intermediate waypoint (<= 150 m): 5 min + ask user ("Still on this trip?").
 * - Final guided target, Favourite, >= 2-visit historical destination, learned parking,
 *   mapped Parking POI (kind == 7) or service/car-park road (cls == 7): 3 min silent commit.
 * - Motorway / trunk (cls 1-2): 8 min + ask user (never silently split a highway standstill).
 * - Other unfamiliar road (cls 3-6 or unknown): 5 min + ask user. */
static u8 mob_road_class_at(struct MobPoint p){
 if(roadctx.cls&&roadctx_pos_valid&&mob_dist(p,(struct MobPoint){roadctx_lat,roadctx_lon})<=40u)return roadctx.cls;
 if(visual_snap.lock_valid&&visual_snap.matched&&visual_snap.lock_cls&&
    mob_dist(p,(struct MobPoint){visual_snap.raw_lat,visual_snap.raw_lon})<=40u)return visual_snap.lock_cls;
 if(!mapok||mh.maxlvl<6)return 0;
 int tx=tile_div(p.lon,6),ty=tile_div(p.lat,6);
 u32 best=2500;struct RoadGeomRef winner;memzero(&winner,sizeof(winner));
 for(int y=ty-1;y<=ty+1;y++)for(int x=tx-1;x<=tx+1;x++)scan_road_tile(get_tile(6,x,y),p.lat,p.lon,&best,&winner);
 return winner.valid?winner.cls:0;
}
static int mob_near_parking_poi(struct MobPoint p){
 if(!mapok||mh.maxlvl<6)return 0;
 int tx=tile_div(p.lon,6),ty=tile_div(p.lat,6),span=span_for_level(6);
 for(int y=ty-1;y<=ty+1;y++)for(int x=tx-1;x<=tx+1;x++){
  struct Tile*t=get_tile(6,x,y);if(!t||t->len<8)continue;
  const u8*q=t->data,*end=t->data+t->len;u16 ng=rd16(q),nl=rd16(q+2);q+=8;
  for(u16 f=0;f<ng&&q+4<=end;f++){int np=q[2];q+=4+(unsigned)np*4;if(q>end)break;}
  if(q>end)continue;
  for(u16 i=0;i<nl&&q+8<=end;i++){
   int kind=q[0];u16 lx=rd16(q+2),ly=rd16(q+4);int tl=q[6];q+=8;
   if(q+tl>end)break;
   if(kind==7){
    s32 lon=q4_to_unit_round((s32)t->tx*span*16+map_tile_offset_q4(lx,(u32)span));
    s32 lat=q4_to_unit_round((s32)t->ty*span*16+map_tile_offset_q4(ly,(u32)span));
    if(mob_dist(p,(struct MobPoint){lat,lon})<=100u)return 1;
   }
   q+=tl;
  }
 }
 return 0;
}
static void mob_arrival_policy(struct MobPoint p,u32*out_need_ms,int*out_prompt){
 if(trip.active&&trip.count>0){
  if(trip.active_idx+1<trip.count){
   struct MobPoint wp={trip.target[trip.active_idx].lat,trip.target[trip.active_idx].lon};
   if(mob_dist(p,wp)<=150u){*out_need_ms=MOB_STOP_CONFIRM_MS;*out_prompt=1;return;}
  }else{
   struct MobPoint fin={trip.target[trip.count-1].lat,trip.target[trip.count-1].lon};
   if(mob_dist(p,fin)<=100u){*out_need_ms=MOB_STOP_CONFIRM_FAMILIAR_MS;*out_prompt=0;return;}
  }
 }
 for(int i=0;i<nfaves;i++){
  if(mob_dist(p,(struct MobPoint){faves[i].lat,faves[i].lon})<=100u){*out_need_ms=MOB_STOP_CONFIRM_FAMILIAR_MS;*out_prompt=0;return;}
 }
 unsigned visits=0;
 for(unsigned i=0;i<mob.n&&i<MOB_JOURNEYS;i++){
  if(mob_dist(p,mob.journey[i].dest)<=100u&&++visits>=2u){*out_need_ms=MOB_STOP_CONFIRM_FAMILIAR_MS;*out_prompt=0;return;}
 }
 for(int i=0;i<MOB_ML_PARKING;i++){
  if(mob_ml.parking[i].count>=2u&&mob_dist(p,mob_ml.parking[i].park)<=100u){*out_need_ms=MOB_STOP_CONFIRM_FAMILIAR_MS;*out_prompt=0;return;}
 }
 u8 cls=mob_road_class_at(p);
 if(cls==7||mob_near_parking_poi(p)){*out_need_ms=MOB_STOP_CONFIRM_FAMILIAR_MS;*out_prompt=0;return;}
 if(cls==1||cls==2){*out_need_ms=MOB_STOP_CONFIRM_HIGHWAY_MS;*out_prompt=1;return;}
 *out_need_ms=MOB_STOP_CONFIRM_MS;*out_prompt=1;
}
static void mobility_service(u32 now){
 /* Shutdown already ended the drive. Keep history.dat closed until the
  * countdown is cancelled or navigation resumes. */
 if(ts_mode==TS_SHUTDOWN)return;
 if(!ni_history_enabled()){a6_runtime_clear();g8_runtime_reset();ni_service(now,0);if(mob_recording){mob_stop_recording();traffic_learning_reset();}return;}
 if(!mob_recording){mob_session_begin(now,lastfix_valid,lastfix_lat,lastfix_lon);traffic_learning_reset();if(ni_notice_startup_arm){frequent_arm_startup();ni_notice_startup_arm=0;}}
 if(!mob_recording)return;
 if(ni_route_branch_session!=mob_session_generation){ni_route_branch_session=mob_session_generation;ni_route_influenced=0;ni_route_branch.active=0;}
 if(trip.active||trip.count||trip_draft_valid)ni_learning_influenced();
 int prev_prompt=mob_stop_prompt_active();
 int fresh=mob_sample(now);
 (void)mob_stop_prompt_service(now);
 if(prev_prompt!=mob_stop_prompt_active())render_background_dirty=1;
 if(fresh&&mob_started){
  if(atlas_ready&&!atlas_active&&route_status==R_IDLE&&atlas_owner(mob_rmc_point.lat,mob_rmc_point.lon)!=atlas_route_region){
   int region=atlas_owner(mob_rmc_point.lat,mob_rmc_point.lon);if(region>=0){ld_inc(LD_graph_open_attempt);if(!atlas_open_route(region))ld_inc(LD_graph_open_failed);}
  }
  traffic_learn_sample();
 }
 if(pref.destination_predictions&&!trip.active&&!trip.count&&mob_prediction_context_valid(now)){
  u32 epoch=mob_time(now);
  static u32 last_minute=MOB_UNKNOWN,last_session;static int last_origin,last_started;
  u32 minute=epoch==MOB_UNKNOWN?MOB_UNKNOWN:epoch/60u;
  if(!mob_predict_ms||last_session!=mob_session_generation||last_origin!=mob_origin_valid||last_started!=mob_started||(!mob_started&&minute!=last_minute)||(mob_started&&now-mob_predict_ms>=5000u)){
   last_session=mob_session_generation;last_origin=mob_origin_valid;last_started=mob_started;
   int old=mob_suggest_valid;struct MobPoint oldp=mob_suggest_point;
   mob_predict_ms=now;last_minute=minute;(void)mob_predict(now);
   /* Resolve a new endpoint outside UI presentation, warming the bounded
    * name cache before a framebuffer is built. */
   if(mob_suggest_valid){struct SavedPlace p;(void)suggested_place(&p);}
   if(old!=mob_suggest_valid||oldp.lat!=mob_suggest_point.lat||oldp.lon!=mob_suggest_point.lon)render_background_dirty=1;
  }
 }else{mob_suggest_valid=0;mob_predict_ms=0;}
 int prev_offer=traffic_offer_valid(),prev_warn=traffic_warn;u32 prev_saving=traffic_saving;
 traffic_service(now);
 ni_service(now,fresh);
 frequent_startup_service(now,fresh);
 ml_dirty_service(now);
 if(prev_offer!=traffic_offer_valid()||prev_warn!=traffic_warn||prev_saving!=traffic_saving)render_background_dirty=1;
}
static void clear_trip(void){trip_retry_clear();trip_point_start_pending=0;if(ni_is_inferred())ni_destination_cancel_session=mob_session_generation;ni_promote_trip();trip_discard_draft();memzero(trip_leg_choices,sizeof(trip_leg_choices));memzero(&trip,sizeof(trip));save_trip();arrival_ticks=0;trip_need_route=trip_route_defer=0;ml_guided_target_valid=0;ml_park_valid=0;ml_stop_valid=0;ml_slowdown_seen_n=0;ml_congestion_seen_n=0;route_cancel();}
static void trip_target_set(struct TripTarget*t,const char*name,s32 lat,s32 lon){
 t->lat=lat;t->lon=lon;t->flags=0;
 copystr(t->name,sizeof(t->name),name&&name[0]?name:"MAP POINT");
}
static int trip_insert_stop(struct TripState*t,int ins,const char*name,s32 lat,s32 lon){
 if(!t->active||!t->count||t->count>=TRIP_MAX_TARGETS)return -1;
 if(ins<t->active_idx)ins=t->active_idx;
 if(ins>t->count-1)ins=t->count-1;
 for(int i=t->count;i>ins;i--)t->target[i]=t->target[i-1];
 trip_target_set(&t->target[ins],name,lat,lon);
 t->count++;
 return ins;
}
static int trip_itinerary_target_changed(const struct TripState*a,const struct TripState*b){
 if(!b->active||!b->count||a->active_idx!=b->active_idx)return 1;
 const struct TripTarget*x=&a->target[a->active_idx],*y=&b->target[b->active_idx];
 return x->lat!=y->lat||x->lon!=y->lon||x->flags!=y->flags;
}
static void trip_itinerary_apply(const struct TripState*edit,int new_trip){
 ni_learning_influenced();
 trip_preview_failed=0;
 if(new_trip||trip_draft_valid||trip_itinerary_target_changed(edit,&trip)){
  trip_draft=*edit;trip_draft_valid=trip_start_pending=1;
  if(new_trip)trip_draft_start=1;
 }else{
  ni_promote_trip();trip=*edit;
  save_trip();trip_plan_sync();
 }
 render_background_dirty=1;
}
static void trip_itinerary_new(const char*name,s32 lat,s32 lon){
 struct TripState edit;
 memzero(&edit,sizeof(edit));edit.active=1;edit.count=1;
 trip_target_set(&edit.target[0],name,lat,lon);
 trip_itinerary_apply(&edit,1);
}
static int trip_itinerary_add(int index,const char*name,s32 lat,s32 lon){
 struct TripState edit=*trip_itinerary();
 int added=trip_insert_stop(&edit,index,name,lat,lon);
 if(added<0)return -1;
 trip_itinerary_apply(&edit,0);
 add_recent(name,lat,lon);
 if(!trip_draft_valid)notice_success(ui_tr("Stop added"));
 return added;
}
static void trip_itinerary_destination(const char*name,s32 lat,s32 lon){
 struct TripState edit=*trip_itinerary();
 if(!edit.count)return;
 trip_target_set(&edit.target[edit.count-1],name,lat,lon);
 trip_itinerary_apply(&edit,0);
 add_recent(name,lat,lon);
 if(!trip_draft_valid)notice_success(ui_tr("Destination changed"));
}

static int trip_add_stop_at(int ins,const char*name,s32 lat,s32 lon){ins=trip_insert_stop(&trip,ins,name,lat,lon);if(ins<0)return 0;ni_promote_trip();ni_learning_influenced();for(int i=trip.count-1;i>ins;i--)trip_leg_choices[i]=trip_leg_choices[i-1];trip_set_leg_choice(ins,0);if(ins+1<trip.count)trip_set_leg_choice(ins+1,0);if(ins==trip.active_idx)trip_schedule_route();else trip_plan_sync();ml_stop_valid=0;if(ni_history_enabled()&&(mob_origin_valid||gps.fix)){struct MobPoint org=mob_origin_valid?mob_live.origin:(struct MobPoint){car_lat(),car_lon()};struct MobPoint dst={trip.target[trip.count-1].lat,trip.target[trip.count-1].lon};ml_record_stop_habit(org,(struct MobPoint){lat,lon},dst,mob_time(hud_now_ms()),trip.target[ins].name);ml_mark_dirty(hud_now_ms());}save_trip();notice_success(ui_tr("Stop added"));return 1;}
static int trip_add_stop(const char*name,s32 lat,s32 lon){return trip_add_stop_at(trip.count-1,name,lat,lon);}
static void trip_change_destination_notice(const char*name,s32 lat,s32 lon,const char*notice){if(!trip.active||!trip.count){set_destination(name,lat,lon);return;}ni_promote_trip();ni_learning_influenced();int i=trip.count-1;int changed=trip.target[i].lat!=lat||trip.target[i].lon!=lon||!streq(trip.target[i].name,name);trip.target[i].lat=lat;trip.target[i].lon=lon;copystr(trip.target[i].name,sizeof(trip.target[i].name),name&&name[0]?name:"MAP POINT");trip_set_leg_choice(i,0);add_recent(trip.target[i].name,lat,lon);save_trip();if(i==trip.active_idx)trip_schedule_route();else trip_plan_sync();if(changed&&notice&&notice[0])notice_success(notice);}
static void trip_change_destination(const char*name,s32 lat,s32 lon){trip_change_destination_notice(name,lat,lon,ui_tr("Destination changed"));}
static void trip_continue_after_stop(void);
static void phone_fave_apply(u32 op,const char*name,s32 lat,s32 lon){
 if(op==4u){nfaves=0;write_places(FAVES_PATH,faves,nfaves);return;}
 int idx=fave_contains(lat,lon);
 if(op==3u){
  if(idx>=0){for(int i=idx+1;i<nfaves;i++)faves[i-1]=faves[i];nfaves--;write_places(FAVES_PATH,faves,nfaves);}
  return;
 }
 char clean[161];copystr_limit(clean,sizeof(clean),name&&name[0]?name:"MAP POINT",40);
 if(idx>=0){
  if(!streq(faves[idx].name,clean)){copystr(faves[idx].name,sizeof(faves[idx].name),clean);write_places(FAVES_PATH,faves,nfaves);}
  return;
 }
 struct SavedPlace p;p.lat=lat;p.lon=lon;copystr(p.name,sizeof(p.name),clean);
 if(nfaves<FAVE_MAX)faves[nfaves++]=p;
 else{for(int i=1;i<FAVE_MAX;i++)faves[i-1]=faves[i];faves[FAVE_MAX-1]=p;}
 write_places(FAVES_PATH,faves,nfaves);
}
static void phone_undo_snapshot(int can_add,const char*name,s32 lat,s32 lon){
 if(ni_is_inferred()||!trip.active||trip.count<1){phone_undo_clear();return;}
 phone_undo_trip=trip;
 phone_undo_target.lat=lat;phone_undo_target.lon=lon;
 copystr(phone_undo_target.name,sizeof(phone_undo_target.name),name&&name[0]?name:"PHONE DESTINATION");
 phone_undo_can_add=can_add&&(trip.count<TRIP_MAX_TARGETS);
 phone_undo_valid=1;phone_undo_until=hud_now_ms()+6500u;phone_undo_serial++;
}
#include "forecast_runtime.h"
#include "native_intelligence_ui.h"
static int phone_appearance(struct Appearance*p,const char*wire){
 if(slen(wire)!=122)return ap_from_hex(p,wire);
 u8 bytes[AP_EXT_BYTES];
 return wx_b64decode(wire,80,bytes)==60&&wx_b64decode(wire+80,42,bytes+60)==31&&
  ap_unpack(p,bytes,sizeof(bytes));
}
static void phone_destination_apply(void){
 if(!phone_dest.valid)return;
 u32 now=hud_now_ms();
 if(phone_dest.ver>=3)phone_link_seen_ms=now;
 char act=phone_dest.action;
 /* Non-modal / background CLP3 control packets run immediately regardless of open sheets. */
 if(act=='V'){
  u32 ms=0;int mono=forecast_monotonic_ms(&ms);
  int ok=phone_dest.ver>=3&&(mono||phone_dest.sub=='Q'||phone_dest.sub=='S'||phone_dest.sub=='Z'||phone_dest.sub=='x')&&forecast_dispatch(phone_dest.sub,phone_dest.a,phone_dest.c,phone_dest.hex,ms);
  if(ok&&phone_dest.sub=='x'){lw_reset();lw_dismiss_banner();}
  if(!mono)forecast_reset_session();
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,ok,0);
  phone_destination_clear();return;
 }
 if(act=='H'){
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,1,0);
  phone_destination_clear();return;
 }
 if(act=='A'){
  appearance_init();struct Appearance incoming,previous=appearance;
  int ok=phone_dest.ver>=3&&gps.mph10<50&&phone_appearance(&incoming,phone_dest.hex)&&ap_accept(&appearance,&incoming);
  if(ok&&(!ap_equal(&previous,&appearance)||prefs_dirty)){
   struct Appearance previous_custom=appearance_custom;
   appearance_remember();
   save_prefs();
   if(!prefs_last_write_ok){appearance=previous;appearance_custom=previous_custom;ok=0;}
   else{apply_palette(theme_resolved);render_background_dirty=1;}
  }
  if(ok)notice_success(ui_tr("Settings updated"));
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,ok,ok?3:0);
  phone_destination_clear();return;
 }
 if(act=='P'){
  u8 raw[24];unsigned hlen=slen(phone_dest.hex);
  int nbytes=hlen==24u?12:hlen==26u?13:hlen==38u?19:hlen==48u?24:0,ok=nbytes>0;
  for(int i=0;ok&&i<nbytes;i++){
   int hi=hex_nibble(phone_dest.hex[i*2]),lo=hex_nibble(phone_dest.hex[i*2+1]);
   if(hi<0||lo<0)ok=0;else raw[i]=(u8)((hi<<4)|lo);
  }
  if(ok&&nbytes>=13&&(raw[12]&3)>2)ok=0;
  if(ok&&nbytes>=19){
   u16 st=(u16)raw[17]|((u16)raw[18]<<8);
   if(raw[13]<10||raw[13]>100||raw[14]<10||raw[14]>100||raw[15]>100||raw[16]>100||st<SLEEP_TIMEOUT_MIN_M||st>SLEEP_TIMEOUT_MAX_M)ok=0;
  }
  if(ok&&nbytes==24){
   int non_phone_mask=DASH_LINK_MASK&~DASH_PHONE_BITS;
   if(((raw[19]>>6)&3)>2||((raw[21]>>3)&3)>2||(raw[21]&128)||raw[22]||raw[23])ok=0;
   if((raw[20]&non_phone_mask)==non_phone_mask)ok=0;
  }
  ok=ok&&clio_prefs_unpack_ex(raw,streq(phone_dest.name,"Settings v4")||streq(phone_dest.name,"Settings v5")||streq(phone_dest.name,"Settings v6"));
  if(ok&&nbytes>=13){
   pref.nav_autonomy=raw[12]&3;
   pref.nav_auto_dest=(raw[12]&4)?1:0;
   pref.nav_auto_traffic=(raw[12]&8)?1:0;
   pref.nav_auto_usual=(raw[12]&16)?1:0;
   if(nbytes>=19){
    pref.fast_wake=(raw[12]&32)?1:0;
    display_brightness[0]=display_brightness_clamp((int)raw[13]);
    display_brightness[1]=display_brightness_clamp((int)raw[14]);
    display_contrast[0]=display_contrast_clamp((int)raw[15]);
    display_contrast[1]=display_contrast_clamp((int)raw[16]);
    pref.bright=display_brightness[theme_resolved?1:0];
    pref.sleep_timeout=sleep_timeout_clamp((int)((u16)raw[17]|((u16)raw[18]<<8)));
    apply_brightness();
   }
   if(nbytes==24){
    int woff=raw[20]|(pref.dash_widgets_off&~DASH_LINK_MASK);
    if((woff&DASH_PHONE_BITS)!=DASH_PHONE_BITS)woff&=~DASH_PHONE_BITS;
    pref.map_right=(raw[19]&1)?1:0;
    pref.wide_map=(raw[19]&2)?1:0;
    pref.dash_arrival=(raw[19]&4)?1:0;
    pref.dash_media_status=(raw[19]&8)?1:0;
    pref.glass=(raw[19]>>4)&3;
    pref.dash_motion=(raw[19]>>6)&3;
    pref.dash_widgets_off=woff;
    pref.signs_off=(raw[21]&1)?1:0;
    pref.passive_off=(raw[21]&2)?1:0;
    pref.brief_signs=(raw[21]&4)?1:0;
    pref.advance=(raw[21]>>3)&3;
    pref.calls=(raw[21]&32)?1:0;
    pref.reverse_knob=(raw[21]&64)?1:0;
   }
   traffic_invalidate();
   prefs_mark_dirty();
   render_background_dirty=1;
  }
  if(ok)notice_success(ui_tr("Settings updated"));
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,ok,ok?3:0);
  phone_destination_clear();return;
 }
 if(act=='F'){
  phone_fave_apply(phone_dest.a,phone_dest.name,phone_dest.lat,phone_dest.lon);
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,1,0);
  phone_destination_clear();return;
 }
 if(act=='C'){
  if((trip_manual_preview||trip_start_pending)&&(phone_dest.sub=='X'||phone_dest.sub=='K'))return;
  int ok=0,chime=0;
  if(phone_dest.sub=='X'){
   if(trip.active){clear_trip();notice_success(ui_tr("Route cancelled"));}
   phone_undo_clear();trip_stage_clear();ok=1;chime=3;
  }else if(phone_dest.sub=='K'){
   if(trip.active&&trip.active_idx+1<trip.count){trip_continue_after_stop();notice_success(ui_tr("Stop skipped"));ok=1;chime=3;}
   else ok=0;
  }else if(phone_dest.sub=='T'){
   if(phone_dest.b>=-720&&phone_dest.b<=840){
    if(phone_dest.a){phone_clock_valid=1;phone_clock_utc=phone_dest.a;phone_clock_ms=s_now_ms();forecast_date_offer(phone_dest.a);}
    if(!clock_valid||!pref.clock_auto){
     int oldm=pref.hoff*60+pref.moff;
     if(oldm!=phone_dest.b){pref.hoff=(int)(phone_dest.b/60);pref.moff=(int)(phone_dest.b%60);prefs_mark_dirty();}
    }
    refresh_theme();render_background_dirty=1;ok=1;
   }
  }
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,ok,chime);
  phone_destination_clear();return;
 }
 if(act=='Q'){
  int ok=phone_dest.sub=='S'?phone_qr_start(now):phone_qr_command(phone_dest.sub,phone_dest.a);
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,ok,(ok&&phone_dest.sub=='D')?3:0);
  phone_destination_clear();return;
 }
 if(act=='W'){
  if(!pref.weather_off)lw_apply(phone_dest.a,phone_dest.b,phone_dest.c,phone_dest.name,now);
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,!pref.weather_off,0);
  phone_destination_clear();return;
 }
 /* Route-mutating actions (N, S, T) still defer while local edit dialogs own focus. */
 if(ts_active||trip_manual_preview||trip_start_pending||(trip_draft_valid&&(screen!=SCR_MAP||rp_itinerary_edit))||menu_blocks_phone())return;
 if(coordinates_active&&screen!=SCR_COORDINATES&&!(screen==SCR_KEY&&kbd_action==KBD_NAME_COORDINATES))coordinates_active=0;
 if(coordinates_active||modal!=MOD_NONE)return;
 int out_of_map=(phone_dest.ver>=3&&mapok&&!map_view_covered(phone_dest.lat,phone_dest.lon));
 if(out_of_map){
  notice_fail(ui_tr("Outside map area"));
  phone_ack_write(phone_dest.seq,0,0);
  phone_destination_clear();return;
 }
 if(act=='T'){
  u32 idx=phone_dest.a,tot=(u32)phone_dest.b,batch=phone_dest.c&0xffu;
  u8 via=(phone_dest.c&0x100u)?TRIP_TGT_VIA:0u;
  if(tot<1u||tot>TRIP_MAX_TARGETS||idx>=tot){
   if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,0,0);
   phone_destination_clear();return;
  }
  if(!trip_stage.active||trip_stage.batch!=batch||trip_stage.total!=tot||(s32)(now-trip_stage.updated_ms)>8000){
   trip_stage_clear();trip_stage.active=1;trip_stage.batch=(u8)batch;trip_stage.total=(u8)tot;
  }
  trip_stage.target[idx].lat=phone_dest.lat;trip_stage.target[idx].lon=phone_dest.lon;
  trip_stage.target[idx].flags=(idx+1u<tot)?via:0u;
  copystr(trip_stage.target[idx].name,sizeof(trip_stage.target[idx].name),phone_dest.name[0]?phone_dest.name:"PHONE DESTINATION");
  if(!(trip_stage.mask&(1u<<idx))){trip_stage.mask|=(1u<<idx);trip_stage.received++;}
  trip_stage.updated_ms=now;
  u32 full_mask=(tot>=32u)?0xffffffffu:((1u<<tot)-1u);
  int done=(trip_stage.mask==full_mask);
  if(done){
   trip_discard_draft();
   phone_undo_snapshot(0,"",0,0);
   ni_promote_trip();ni_learning_influenced();
   memzero(trip_leg_choices,sizeof(trip_leg_choices));
   memzero(&trip,sizeof(trip));trip.active=1;trip.count=(u8)tot;trip.active_idx=0;trip.paused=0;
   for(u32 i=0;i<tot;i++)trip.target[i]=trip_stage.target[i];
   trip_stage_clear();
   save_trip();add_recent(trip.target[tot-1].name,trip.target[tot-1].lat,trip.target[tot-1].lon);
   trip_schedule_route();trip_point_start_pending=tot==1;
   ml_slowdown_seen_n=0;ml_congestion_seen_n=0;ml_park_valid=0;ml_stop_valid=0;
   screen=SCR_MAP;recenter_map();
   notice_success(ui_tr(gps.fix?"Trip ready":"Queued - waiting for GPS"));
  }
  if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,1,done?3:0);
  phone_destination_clear();return;
 }
 int action=act=='S'?DEST_PICK_ADD_STOP:DEST_PICK_NONE;
 int ok=0;
 if(action==DEST_PICK_ADD_STOP){
  if(!trip.active||!trip.count)notice_fail(ui_tr("No active route"));
  else if(trip.count>=TRIP_MAX_TARGETS)notice_fail(ui_tr("Trip full - stop not added"));
  else{
   if(trip_add_stop(phone_dest.name,phone_dest.lat,phone_dest.lon)){trip_discard_draft();add_recent(phone_dest.name,phone_dest.lat,phone_dest.lon);ok=1;}
   else notice_fail(ui_tr("Stop not added"));
  }
 }else{
  phone_undo_snapshot(1,phone_dest.name,phone_dest.lat,phone_dest.lon);
  set_destination(phone_dest.name,phone_dest.lat,phone_dest.lon);
  screen=SCR_MAP;recenter_map();ok=1;
 }
 if(phone_dest.ver>=3)phone_ack_write(phone_dest.seq,ok,ok?3:0);
 phone_destination_clear();
}
static void trip_remove_stop(int idx){
 struct TripState edit=*trip_itinerary();
 if(!edit.active||idx<edit.active_idx||idx>=edit.count-1)return;
 for(int i=idx+1;i<edit.count;i++)edit.target[i-1]=edit.target[i];
 edit.count--;
 trip_itinerary_apply(&edit,0);
 if(!trip_draft_valid)notice_success(ui_tr("Stop removed"));
}
static void trip_move_stop(int idx,int dir){
 struct TripState edit=*trip_itinerary();
 int next=idx+dir;
 if(!edit.active||idx<edit.active_idx||idx>=edit.count||next<edit.active_idx||next>=edit.count)return;
 struct TripTarget stop=edit.target[idx];edit.target[idx]=edit.target[next];edit.target[next]=stop;
 edit.target[edit.count-1].flags&=~TRIP_TGT_VIA;
 trip_itinerary_apply(&edit,0);
 if(!trip_draft_valid)notice_success(ui_tr("Stop moved"));
}
static void trip_promote_destination(int idx){
 struct TripState edit=*trip_itinerary();
 if(!edit.active||idx<edit.active_idx||idx>=edit.count-1)return;
 struct TripTarget stop=edit.target[idx];
 for(int i=idx+1;i<edit.count;i++)edit.target[i-1]=edit.target[i];
 stop.flags&=~TRIP_TGT_VIA;
 edit.target[edit.count-1]=stop;
 trip_itinerary_apply(&edit,0);
 if(!trip_draft_valid)notice_success(ui_tr("Stop moved"));
}
static void trip_continue_after_stop(void){if(!trip.active||trip.active_idx+1>=trip.count)return;trip_discard_draft();trip.active_idx++;trip.paused=0;arrival_ticks=0;save_trip();trip_schedule_route();}
/* Resume committed guidance on every startup. The RTC controls the
 * sleep alarm, never the lifetime of a trip. A paused CTR5 leg has
 * already reached its stop, so continue to the next unvisited target. */
static void trip_resume_driving(void){
 modal=MOD_NONE;
 if(!trip.active)return;
 if(trip.paused){
  if(trip_current_is_destination())clear_trip();
  else trip_continue_after_stop();
 }else if(route_status!=R_READY)trip_schedule_route();
}
#include "predictive_receipt.h"
static void trip_service(void){
 u32 now=hud_now_ms();
 if(trip_stage.active&&(s32)(now-trip_stage.updated_ms)>10000)trip_stage_clear();
 if(phone_undo_valid&&!time_before_u32(now,phone_undo_until))phone_undo_clear();
 trip_plan_sync();
 if(trip_need_route&&gps.fix&&(trip_start_calculating||!trip.paused)){if(trip_route_defer>0)trip_route_defer--;else if(!route_transition_pending(now))trip_request_route();}
 if(rp_active||trip_preview_replaced_route)return;
 if(trip.active&&!trip.paused&&route_status==R_READY&&nav_man_type!=MAN_NONE&&nav_man_idx>=0&&nav_man_idx!=nav_chime_man_idx&&nav_man_m<=160u&&nav_man_m>=25u&&gps.mph10>=80){
  nav_chime_man_idx=nav_man_idx;nav_chime_emit((u32)nav_man_idx+1u,4u);
 }
 if(atlas_active&&(atlas_phase!=AP_LEG||route_exact_to!=ROUTE_NOARC)){arrival_ticks=0;return;}
 if(!trip.active||trip.paused||!gps.fix)return;
 struct TripTarget*t=trip_current();if(!t)return;
 u32 d=geo_seg_m(car_lat(),car_lon(),t->lat,t->lon);/* the drivable route ends at the exact road-access snap, not at a fabricated straight connector to the POI centroid.  Count reaching that access point as arrival too. */
 if(route_status==R_READY&&!atlas_future_cost&&route_exact_to==ROUTE_NOARC&&route_dest_idx>=0&&route_dest_idx<route_dest_count){u32 sd=geo_seg_m(car_lat(),car_lon(),route_dest_cand[route_dest_idx].snap_lat,route_dest_cand[route_dest_idx].snap_lon);if(sd<d)d=sd;}
 if((t->flags&TRIP_TGT_VIA)&&!trip_current_is_destination()){
  int pass=(d<=VIA_ADVANCE_RADIUS_M);
  if(!pass&&trip.active_idx+1<trip.count&&geo_seg_m(car_lat(),car_lon(),trip.target[trip.active_idx+1].lat,trip.target[trip.active_idx+1].lon)<=80u)pass=1;
  if(pass){trip_continue_after_stop();return;}
 }
 if(d<=ARRIVAL_RADIUS_M&&gps.mph10<=100){if(arrival_ticks<ARRIVAL_TICKS)arrival_ticks++;}else arrival_ticks=0;
 if(arrival_ticks>=ARRIVAL_TICKS){
  predictive_receipt_arrival(now);arrival_ticks=0;route_cancel();
  nav_chime_emit(0x10000u+(u32)trip.active_idx,5u);
  if(trip_current_is_destination()){
   ts_finalize_receipt(s_now_ms(),1);
   clear_trip();screen=SCR_MAP;recenter_map();
   notice_success(ui_tr("Destination reached"));
  }else{
   trip_continue_after_stop();screen=SCR_MAP;recenter_map();
   notice_success(ui_tr("Arrived at stop"));
  }
 }
}


#include "coordinates.h"

static const char* bt_display_name(int idx);
static const char* bt_display_name(int idx){if(idx<0||idx>=nbtdev)return ui_tr("Unknown phone");if(bt_name_unknown(btdev[idx].name)){const char*cn=bt_name_cache_get(btdev[idx].addr);if(cn)return cn;if(btdev[idx].connected&&bt_meta_matches(btdev[idx].addr))return btui.device;return ui_tr("Unknown phone");}return btdev[idx].name;}
static const char*bt_status_text(void){if(pref.debug&&reading_present(btui.status))return btui.status;if(starts(btui.status,"BT DAEMON")||starts(btui.status,"BT L2CAP")||starts(btui.status,"BT AUDIO ERR"))return bt_unavailable_label();if(starts(btui.status,"BT PAIR"))return ui_tr("Pairing phone");if(starts(btui.status,"BT WAIT"))return ui_tr("Waiting for phone");return ui_tr("Ready to connect");}

enum {AP_DAY_ROW=26,AP_NIGHT_ROW=32,SETTING_COUNT=33};
static int theme_time_part;
static const char* setting_names[]={"Brightness","Theme","Units","Reverse knob","Camera alerts","Clock","Debug log","Language","Day starts","Night starts","","","Learn driving history","Destination suggestions","Intelligent diversions","Clear driving history","Navigation chimes","Auto schedule","Headlight night","Avoid motorways","Avoid tolls","Avoid ferries","Trip summary","Lane guidance","Fast wake","Sleep timeout","Day","Edit palette","Colour role","Red","Green","Blue","Night"};
static const char* units_value(void){return pref.units==1?ui_tr("Metric"):pref.units==2?ui_tr("Imperial"):ui_tr("Auto");}
#include "appearance-settings.h"
#include "map_editor.h"

/* Four explicit local calibration settings. The original ordinary ID 0 is
 * retained as the historical row identifier; the sheet owns selection. */
enum {DISPLAY_DAY_BRIGHT=AP_SLOT_DELETE+1,DISPLAY_NIGHT_BRIGHT,
      DISPLAY_DAY_CONTRAST,DISPLAY_NIGHT_CONTRAST,NI_SET_MODE,NI_SET_DEST,NI_SET_TRAFFIC,NI_SET_USUAL,DATE_OFFSET_ROW};
static const char*date_offset_value(char b[96]){
 if(!pref.date_offset_days)return ui_tr("Off");
 if(pref.date_offset_days==CLIO_DATE_ROLLOVER_DAYS){copystr(b,96,"+1024 ");appendstr(b,96,ui_tr("weeks"));return b;}
 b[0]=0;if(pref.date_offset_days>0)appendstr(b,96,"+");
 append_int(b,96,pref.date_offset_days);appendstr(b,96," ");appendstr(b,96,ui_tr("days"));return b;
}
static void date_offset_adjust(int code){
 if(code!=K_ENTER&&code!=K_LEFT&&code!=K_RIGHT)return;
 int next=pref.date_offset_days;
 /* OK is the 1024-week correction shortcut. Arrows permit exact manual days. */
 if(code==K_ENTER)next=next?0:CLIO_DATE_ROLLOVER_DAYS;
 else next+=code==K_RIGHT?1:-1;
 if(!clio_date_offset_valid(next)||next==pref.date_offset_days)return;
 pref.date_offset_days=next;forecast_reset_session();clock_next_ms=0;clock_valid=0;solar_cache.valid=0;
 clock_service();refresh_theme();prefs_mark_dirty();render_background_dirty=1;
}
static const char*ni_setting_name(int row){return ui_tr(row==NI_SET_MODE?"Navigation autonomy":row==NI_SET_DEST?"Automatic destinations":row==NI_SET_TRAFFIC?"Automatic diversions":"Automatic usual routes");}
static const char*ni_setting_value(int row){
 if(row==NI_SET_MODE)return ui_tr(pref.nav_autonomy==NI_MANUAL?"Manual":pref.nav_autonomy==NI_INTELLIGENT?"Intelligent":"Assisted");
 return ui_tr((row==NI_SET_DEST?pref.nav_auto_dest:row==NI_SET_TRAFFIC?pref.nav_auto_traffic:pref.nav_auto_usual)?"On":"Off");
}
static void ni_settings_adjust(int row,int code){
 if(code!=K_LEFT&&code!=K_RIGHT&&code!=K_ENTER)return;
 if(row==NI_SET_MODE){pref.nav_autonomy=(pref.nav_autonomy+(code==K_LEFT?2:1))%3;traffic_invalidate();}
 else if(row==NI_SET_DEST)pref.nav_auto_dest=!pref.nav_auto_dest;
 else if(row==NI_SET_TRAFFIC)pref.nav_auto_traffic=!pref.nav_auto_traffic;
 else if(row==NI_SET_USUAL)pref.nav_auto_usual=!pref.nav_auto_usual;
 prefs_mark_dirty();render_background_dirty=1;
}
static int display_calibration_row(int row){
 return row>=DISPLAY_DAY_BRIGHT&&row<=DISPLAY_NIGHT_CONTRAST;
}
static int display_calibration_mode(int row){return (row-DISPLAY_DAY_BRIGHT)&1;}
static int display_calibration_is_contrast(int row){return row>=DISPLAY_DAY_CONTRAST;}
static int display_calibration_min(int row){return display_calibration_is_contrast(row)?0:10;}
static int display_calibration_level(int row){
 int mode=display_calibration_mode(row);
 return display_calibration_is_contrast(row)?display_contrast_clamp(display_contrast[mode]):
  display_brightness_clamp(mode==theme_resolved?pref.bright:display_brightness[mode]);
}
static const char*display_calibration_label(int row){
 switch(row){
 case DISPLAY_DAY_BRIGHT:return ui_tr("Day brightness");
 case DISPLAY_NIGHT_BRIGHT:return ui_tr("Night brightness");
 case DISPLAY_DAY_CONTRAST:return ui_tr("Day contrast");
 default:return ui_tr("Night contrast");
 }
}
static const char*display_calibration_value(int row,char b[96]){
 b[0]=0;append_int(b,96,display_calibration_level(row));appendstr(b,96,"%");return b;
}
static void display_calibration_adjust(int row,int code){
 if(!display_calibration_row(row))return;
 int contrast=display_calibration_is_contrast(row),mode=display_calibration_mode(row);
 if(code!=K_LEFT&&code!=K_RIGHT&&!(contrast&&code==K_ENTER))return;
 if(contrast&&gps.mph10>=50){notice_fail(ui_tr("Park to edit colours"));return;}
 int old=display_calibration_level(row);
 int next=code==K_ENTER?0:old+(code==K_RIGHT?DISPLAY_CALIBRATION_STEP:-DISPLAY_CALIBRATION_STEP);
 next=contrast?display_contrast_clamp(next):display_brightness_clamp(next);
 if(next==old)return;
 if(contrast)display_contrast[mode]=next;
 else{
  display_brightness[mode]=next;
  if(mode==theme_resolved){pref.bright=next;apply_brightness();}
 }
 /* Redraw the selected value even if editing the inactive mode; only the
  * active display receives a changed backlight or shadow correction. */
 render_background_dirty=1;prefs_mark_dirty();
}
static const char* setting_value(int row,char b[96]){
 if(row>=26&&row<SETTING_COUNT)return appearance_setting_value(row,b);
 switch(row){
 case 0:
  copystr(b,96,ui_tr(theme_resolved?"Night":"Day"));appendstr(b,96," ");append_int(b,96,pref.bright);appendstr(b,96,"%");return b;
 case 1:return pref.theme==THEME_DAY?ui_tr("Day"):pref.theme==THEME_NIGHT?ui_tr("Night"):ui_tr("Auto");
 case 2:return units_value();
 case 3:return ui_tr(pref.reverse_knob?"On":"Off");
 case 4:return hw_bluetooth_enabled&&pref.cameras==3?ui_tr("Overspeed audio"):hw_bluetooth_enabled&&pref.cameras==2?ui_tr("Phone audio"):pref.cameras?ui_tr("Visual"):ui_tr("Off");
 case 5:{
  copystr(b,96,pref.clock_auto?ui_tr("Auto"):"UTC");appendstr(b,96," ");
  if(ui_language_rtl())appendstr(b,96,"\xe2\x81\xa6");
  int mins=pref.hoff*60+pref.moff;
  appendstr(b,96,mins<0?"-":"+");if(mins<0)mins=-mins;
  append_int(b,96,mins/60);appendstr(b,96,":");if(mins%60<10)appendstr(b,96,"0");
  append_int(b,96,mins%60);if(ui_language_rtl())appendstr(b,96,"\xe2\x81\xa9");return b;
 }
 case 6:return ui_tr(pref.debug?"On":"Off");
  case 12:return ui_tr(pref.learn_history?"On":"Off");
  case 13:return ui_tr(pref.destination_predictions?"On":"Off");
  case 14:return ui_tr(pref.diversions?"On":"Off");
  case 15:copystr(b,96,ui_tr("Journeys: "));append_int(b,96,(int)mob.n);return b;
  case 16:return !hw_bluetooth_enabled||pref.nav_chimes==0?ui_tr("Off"):pref.nav_chimes==1?ui_tr("Link only"):ui_tr("All cues");
  case 17:return ui_tr(pref.auto_solar?"Solar":"Custom");
  case 18:return ui_tr(pref.auto_lights?"On":"Off");
  case 19:return ui_tr(pref.avoid_motorways?"On":"Off");
  case 20:return ui_tr(pref.avoid_tolls?"On":"Off");
  case 21:return ui_tr(pref.avoid_ferries?"On":"Off");
  case 22:return ui_tr(pref.trip_summary?"On":"Off");
  case 23:return ui_tr(pref.lane_guidance?"On":"Off");
  case 24:return ui_tr(pref.fast_wake?"On":"Off");
  case 25:return sleep_timeout_format(pref.sleep_timeout,b,96);
 case 8:case 9:{
  int minute=row==8?pref.day_start:pref.night_start;
  if(pref.auto_solar){
   int dawn=-1,dusk=-1;
   int st=solar_theme_resolve(&dawn,&dusk);
   if(st==SOLAR_ALWAYS_DAY)return ui_tr("Always day");
   if(st==SOLAR_ALWAYS_NIGHT)return ui_tr("Always night");
   if(st==SOLAR_OK)minute=row==8?dawn:dusk;
  }
  b[0]='0'+minute/60/10;b[1]='0'+minute/60%10;b[2]=':';
  b[3]='0'+minute%60/10;b[4]='0'+minute%60%10;b[5]=0;
  return b;
 }
 default:return ui_language_name();
 }
}
static void settings_key(int row,int code){
 if(row>=26&&row<SETTING_COUNT&&code!=K_UP&&code!=K_DOWN){appearance_settings_key(row,code);return;}
 if(code==K_UP||code==K_DOWN)return;
 if(code==K_ENTER&&(row==8||row==9)){if(!pref.auto_solar)theme_time_part=!theme_time_part;return;}
 if(code==K_ENTER&&row==5){
  pref.clock_auto=!pref.clock_auto;clock_next_ms=0;clock_service();
 }else if(code==K_ENTER&&row==7)pref.language=(pref.language+1)%UI_LANGUAGE_COUNT;
 else if(code==K_ENTER&&row==25)pref.sleep_timeout=sleep_timeout_cycle_preset(pref.sleep_timeout);
 else if(code==K_LEFT||code==K_RIGHT){
  int d=code==K_RIGHT?1:-1;
  switch(row){
  case 0:{
   int next=pref.bright+d*10;if(next<10)next=10;if(next>100)next=100;
   if(next==pref.bright)return;
   pref.bright=next;display_brightness[theme_resolved?1:0]=next;apply_brightness();break;
  }
  case 1:
   pref.theme+=d;if(pref.theme<THEME_DAY)pref.theme=THEME_AUTO;if(pref.theme>THEME_AUTO)pref.theme=THEME_DAY;
   refresh_theme();break;
  case 2:pref.units=(pref.units+d+3)%3;break;
  case 3:pref.reverse_knob=!pref.reverse_knob;break;
  case 4:{int n=hw_bluetooth_enabled?4:2;if(pref.cameras>=n)pref.cameras=1;pref.cameras=(pref.cameras+d+n)%n;break;}
  case 5:{
   pref.clock_auto=0;int m=pref.hoff*60+pref.moff+d*15;
   if(m< -720)m=840;if(m>840)m=-720;pref.hoff=m/60;pref.moff=m%60;break;
  }
  case 6:pref.debug=!pref.debug;debug_state_write();if(!pref.debug)remove_stale_logs();break;
  case 7:pref.language=(pref.language+d+UI_LANGUAGE_COUNT)%UI_LANGUAGE_COUNT;break;
   case 12:pref.learn_history=!pref.learn_history;if(!pref.learn_history){(void)forecast_habitual_revoke();mob_stop_recording();traffic_invalidate();traffic_learning_reset();ml_park_valid=ml_stop_valid=0;ml_route_var_ds=0;ml_offer_kind=0;}break;
   case 13:pref.destination_predictions=!pref.destination_predictions;if(!pref.destination_predictions){mob_suggest_valid=0;ml_park_valid=ml_stop_valid=0;}mob_predict_ms=0;break;
   case 14:pref.diversions=!pref.diversions;traffic_invalidate();break;
   case 15:return;
   case 16:{int n=hw_bluetooth_enabled?3:1;if(pref.nav_chimes>=n)pref.nav_chimes=0;pref.nav_chimes=(pref.nav_chimes+d+n)%n;break;}
   case 17:pref.auto_solar=!pref.auto_solar;theme_time_part=0;refresh_theme();break;
   case 18:pref.auto_lights=!pref.auto_lights;refresh_theme();break;
   case 19:pref.avoid_motorways=!pref.avoid_motorways;if(trip.active&&route_status==R_READY)trip_schedule_route();break;
   case 20:pref.avoid_tolls=!pref.avoid_tolls;if(trip.active&&route_status==R_READY)trip_schedule_route();break;
   case 21:pref.avoid_ferries=!pref.avoid_ferries;if(trip.active&&route_status==R_READY)trip_schedule_route();break;
   case 22:pref.trip_summary=!pref.trip_summary;break;
   case 23:pref.lane_guidance=!pref.lane_guidance;break;
   case 24:pref.fast_wake=!pref.fast_wake;break;
   case 25:{
    int next=sleep_timeout_step(pref.sleep_timeout,d);
    if(next==pref.sleep_timeout)return;
    pref.sleep_timeout=next;break;
   }
  case 8:case 9:{
   if(pref.auto_solar){
    int dawn=-1,dusk=-1;
    if(solar_theme_resolve(&dawn,&dusk)==SOLAR_OK&&clio_theme_schedule_valid(dawn,dusk)){
     pref.day_start=dawn;pref.night_start=dusk;
    }
    pref.auto_solar=0;
   }
   int*value=row==8?&pref.day_start:&pref.night_start;
   int other=row==8?pref.night_start:pref.day_start;
   int step=theme_time_part?1:60;
   int next=(*value+d*step+1440)%1440;
   if(next==other)next=(next+d*step+1440)%1440;
   *value=next;refresh_theme();break;
  }
  }
 }else return;
 prefs_mark_dirty();
}

#include "nearby_pois.h"
#include "popups.h"
#include "menu_keyboard.h"
#include "menu_layout.h"
#include "qr_encode.h"
#include "qr_sync.h"
enum UpdateState {
 UPD_CANCEL=-1,UPD_OFF,UPD_ARM,UPD_READY,UPD_RECEIVING,UPD_VERIFY,
 UPD_SAVED,UPD_FAILED,UPD_CONFIRM,UPD_INSTALL,UPD_WAIT
};
static enum UpdateState update_state;
#include "menu_sheet.h"
#include "route_preview.h"
#include "trip_summary.h"
#include "live_weather.h"
#include "lane_guidance.h"
#include "gps_panel.h"
#include "call_widget.h"
#include "nav_actions.h"
#include "dashboard.h"
#include "nearby_detour.h"

/* A stationary RMC observation window, independent of mobility recording.
 * Do not infer a stopped vehicle from a saved position or missing GPS. */
static u32 ni_notice_still_at,ni_notice_last_fix,ni_notice_seen,ni_notice_deferred_at;
static int ni_notice_still,ni_notice_deferred,ni_notice_presented;
static struct MobPoint ni_notice_still_point;
static int gps_stationary_now(u32 now){return gps.fix&&mob_rmc_fix&&mob_rmc_generation&&now-mob_rmc_ms<=2500u&&mob_rmc_speed<=10&&gps.mph10<=10;}
static void ni_notice_defer(u32 now){
 if(modal==MOD_INTELLIGENCE_NOTICE){modal=MOD_NONE;render_background_dirty=1;}
 ni_notice_still=0;ni_notice_presented=0;ni_notice_deferred=1;ni_notice_deferred_at=now;
}
static void ni_notice_service(u32 now){
 if(!ni_notice_pending){ni_notice_still=ni_notice_deferred=0;return;}
 if(!gps_stationary_now(now)){
  if(modal==MOD_INTELLIGENCE_NOTICE)ni_notice_defer(now);
  ni_notice_still=0;return;
 }
 if(mob_rmc_generation!=ni_notice_seen){
  ni_notice_seen=mob_rmc_generation;
  if(!ni_notice_still||mob_rmc_ms-ni_notice_last_fix>2500u||mob_dist(ni_notice_still_point,mob_rmc_point)>20u){ni_notice_still=1;ni_notice_still_at=mob_rmc_ms;ni_notice_still_point=mob_rmc_point;}
  ni_notice_last_fix=mob_rmc_ms;
 }
 if(!ni_notice_still||ni_notice_last_fix-ni_notice_still_at<3000u)return;
 if(ni_notice_deferred&&now-ni_notice_deferred_at<30000u)return;
 if(!ni_ui_idle()||trip.active||trip.count||boot_fade.image||popup_pose(now).a||menu_pose(now).a)return;
 ni_notice_deferred=0;ni_notice_presented=0;modal=MOD_INTELLIGENCE_NOTICE;hud_inv_disarm();render_background_dirty=1;
}
/* Arm acknowledgement only after a fully visible notice frame is presented. */
static void ni_notice_note_presented(u32 at){
 if(modal==MOD_INTELLIGENCE_NOTICE&&popup.key==MOD_INTELLIGENCE_NOTICE&&popup_pose(at).a>=224&&at-popup.content_at>=320u)ni_notice_presented=1;
}
static int ni_notice_key(int code,u32 now){
 if(modal!=MOD_INTELLIGENCE_NOTICE)return 0;
 if(!gps_stationary_now(now)){ni_notice_defer(now);return 1;}
 if(code==K_BACK||code==K_MAP||code==K_ESC){ni_notice_defer(now);return 1;}
 if(code==K_LEFT||code==K_RIGHT||code==K_UP||code==K_DOWN||code==K_ROTCW||code==K_ROTCCW)return 1;
 if(code!=K_ENTER||!ni_notice_presented)return 1;
 /* Acknowledgement must be durable before history collection can begin. */
 ni_notice_pending=0;save_prefs();
 if(!prefs_last_write_ok){ni_notice_pending=1;prefs_mark_dirty();notice_fail(ui_tr("Could not save settings"));return 1;}
 ni_notice_startup_arm=pref.learn_history;ni_notice_presented=0;modal=MOD_NONE;render_background_dirty=1;return 1;
}

static int phone_qr_start(u32 now){
 if(!phone_qr_command('S',0))return 0;
 if(ts_active){ts_synced_at=0;return 1;}
 if(sheet_page)menu_close(now);
 rp_fold_drawers_for_menu(now);
 if(rp_active&&rp_mode==RP_MODE_EXPLORE&&rp_explore_confirm)rp_key(K_BACK,now);
 screen=SCR_MAP;
 popup_prepare(now);
 qr_pill_started_ms=now;
 render_background_dirty=1;
 return 1;
}

static void draw(void){
 u32 now=hud_now_ms();freecam_orientation_anim_update(now);clock_service();region_service();camera_service();refresh_theme();
 hud_prepare(active_zoom(),now,1);hud_driver_prepare(now);menu_prepare(now);rp_prepare(now);dash_sample_camera(now,1);dash_sug_sample(now);draw_map_background();
 hud_glass_background_changed();
 hud_glass_frame_begin();menu_draw(hud_now_ms());draw_modal();ts_draw(hud_now_ms());hud_glass_frame_end();boot_fade_apply(hud_now_ms());if(fb_flush())ni_notice_note_presented(hud_now_ms());hud_inv_note_presented(hud_now_ms());
}

struct input_event16 {s32 sec,usec;u16 type,code;s32 value;};
#define EV_KEY 1
#define INPUT_MAX 8
#define EAGAIN_NEG (-11)
static int infd[INPUT_MAX]={-1,-1,-1,-1,-1,-1,-1,-1};
static int input_lock=-1;
static int known_remote_key(int code){return code==K_ESC||code==K_BACK||code==K_SR||code==K_ENTER||code==K_UP||code==K_LEFT||code==K_RIGHT||code==K_DOWN||code==K_MAP||code==K_MENU||code==K_ROTCW||code==K_ROTCCW;}
static void input_log2(const char*tag,int ev,int code){if(!pref.debug)return;char b[72];b[0]=0;appendstr(b,sizeof(b),tag);appendstr(b,sizeof(b)," event");append_int(b,sizeof(b),ev);if(code>=0){appendstr(b,sizeof(b)," code=");append_int(b,sizeof(b),code);}log_append(KEY_LOG,b);}
#ifdef HOST_TEST
#define INPUT_EVENT_PATH CLIO_HOST_ROOT "event0"
#else
#define INPUT_EVENT_PATH "/dev/input/event0"
#endif
static void scan_inputs(void){char p[]=INPUT_EVENT_PATH;for(int i=0;i<INPUT_MAX;i++){if(infd[i]>=0)continue;p[sizeof(p)-2]=(char)('0'+i);long fd=s_open(p,O_RDONLY_|O_NONBLOCK_,0);if(fd>=0){infd[i]=(int)fd;input_log2("INPUT OPEN",i,-1);}}}
static void open_inputs(void){for(int i=0;i<INPUT_MAX;i++)infd[i]=-1;input_lock=-1;if(pref.debug)log_append(KEY_LOG,"--- CLIOPLAY GLOBAL " CLIOPLAY_VERSION " MEDIA INPUT ---");scan_inputs();}
static void keydiag(int code){if(!pref.debug)return;char b[48]="KEY code=";append_int(b,sizeof(b),code);log_append(KEY_LOG,b);}
static void key_handle_state(int code){render_background_dirty=1;keydiag(code);
if(code==K_MAP&&screen!=SCR_MAP){coordinates_active=0;modal=MOD_NONE;screen=SCR_MAP;recenter_map();return;}
if(modal!=MOD_NONE)return;
/* All non-map input is dispatched by menu_dispatch before reaching here.
 * Modal actions above may still transition through a shared sheet import. */
if(screen!=SCR_MAP)return;
if(code==K_BACK)return;
if(screen==SCR_MAP){
  if(code==K_MAP){
    if(!freecam){rp_open_hub(hud_now_ms());return;}
    leave_freecam();return;
  }
  if(freecam){
    /* A standalone camera can outlive its preview. Re-enter Explore at
     * the same coordinates and use the normal point action dock. */
    if(code==K_ENTER){
      u32 now=hud_now_ms();rp_open_explore_direct(now);rp_key(code,now);return;
    }
    if(code==K_ESC||code==K_SR){
      freecam_stop_framing();
      int z=active_zoom(),up=code==K_SR,lo=mapok?(int)mh.minlvl:0;
      int next=z+(up?1:-1);
      if(next>=lo&&next<=MAX_EXPLORE_ZOOM)freecam_zoom=next;
      return;
    }
    return;
  }
  return;
 }
}

/* Popup-only input changes presentation, not the underlying map/menu image. */
static int control_key(int code){
 if(code!=K_ROTCW&&code!=K_ROTCCW)return code;
 int forward=code==K_ROTCW;
 /* Non-modal menu and route hub rotary input is consumed upstream. */
 if(freecam)return forward?K_SR:K_ESC;
 return 0;
}
static void key_handle(int code){
 if(code!=K_BACK||screen!=SCR_MAP||modal!=MOD_NONE||sheet_page||rp_active||
    freecam||ts_active||qr_pill_presenting()||update_state||dash_phone_overlay()||
    dash_nearby_pick||phone_undo_active(hud_now_ms())||ni_undo_shortcut_ready(hud_now_ms())||
    ni_cancel_shortcut_ready(hud_now_ms())||dash_suggest_visible())deck_view.armed=0;
 if(update_state){
  if(code==K_BACK)update_state=UPD_CANCEL;
  else if(code==K_ENTER&&update_state==UPD_CONFIRM)update_state=UPD_INSTALL;
  return;
 }
 if(startup_timing.active&&!startup_timing.input_used){
  startup_timing.input_used=1;
  startup_timing_mark("FIRST_INPUT",s_now_ms());
 }
 overlay_input_serial++;
 boot_fade_cancel();
 lw_dismiss_banner();
 if(ts_active&&ts_key(code,hud_now_ms()))return;
 if(qr_pill_presenting()){
  if(code==K_BACK){qr_pill_dismiss();return;}
  if(code==K_MENU||code==K_MAP)qr_pill_dismiss();
  else return;
 }
 if(ni_notice_key(code,hud_now_ms()))return;
 if(trip_start_calculating&&modal==MOD_NONE){
  if(code==K_BACK&&(!trip_draft_start||trip_retry.waiting))rp_abort_start(hud_now_ms(),0);
  else if((code==K_BACK||code==K_MAP)&&sheet_page)menu_close(hud_now_ms());
  return;
 }
 if(trip_manual_preview&&!rp_active&&modal==MOD_NONE){
  if(code==K_BACK||code==K_MAP){
   u32 now=hud_now_ms();
   if(trip_draft_start){
    if(trip_manual_preview==TRIP_PREVIEW_ROUTING&&trip_preview_replaced_route){
     rp_continue_start(now);
    }else{
     rp_restore_manual();trip_start_pending=1;
    }
    if(sheet_page)menu_close(now);
   }else rp_leave_manual(now,0);
  }else if(code==K_MENU){
   u32 now=hud_now_ms();
   rp_leave_manual(now,0);
   menu_open(P_SETTINGS,0,now);
  }
  return;
 }
 dash_call_interrupt(hud_now_ms());
 menu_sync(hud_now_ms());
 if(sheet_page!=P_CLOSED&&modal==MOD_NONE){
  if(sheet_page==P_LAYOUT)dash_expanded=0;
  keydiag(code);menu_dispatch(code,hud_now_ms());return;
 }
 if(rp_active&&modal==MOD_NONE){
  if(rp_key(code,hud_now_ms()))return;
 }
 if(screen==SCR_MAP&&modal==MOD_NONE&&!freecam&&!rp_active&&hw_bluetooth_enabled&&handset.state==CALL_RING){
  if(dash_call_key(code,hud_now_ms()))return;
 }
 if(modal==MOD_NONE&&(code==K_MENU||screen!=SCR_MAP)){
  keydiag(code);if(code==K_MENU&&screen==SCR_MAP){menu_open(P_SETTINGS,0,hud_now_ms());}else menu_dispatch(code,hud_now_ms());return;
 }
 if(screen==SCR_MAP&&modal==MOD_NONE&&!freecam&&!rp_active){
  if(dash_call_key(code,hud_now_ms()))return;
 }
 if(screen==SCR_MAP&&modal==MOD_NONE&&!freecam&&phone_undo_active(hud_now_ms())){
  if(code==K_BACK){
   trip=phone_undo_trip;phone_undo_clear();
   save_trip();trip_schedule_route();notice_success(ui_tr("Previous route restored"));return;
  }
  if(code==K_ENTER&&phone_undo_can_add){
   struct TripTarget added=phone_undo_target;
   trip=phone_undo_trip;phone_undo_clear();
   if(trip_add_stop(added.name,added.lat,added.lon))add_recent(added.name,added.lat,added.lon);
   else{save_trip();trip_schedule_route();notice_fail(ui_tr("Trip full - stop not added"));}
   return;
  }
 }
 if(code==K_BACK&&ni_undo_shortcut_ready(hud_now_ms())){ni_undo_route(hud_now_ms());return;}
 if(code==K_BACK&&ni_cancel_shortcut_ready(hud_now_ms())){ni_cancel_active();return;}
 if(screen==SCR_MAP&&!rp_active&&!freecam&&modal==MOD_NONE){
  if(dash_suggest_key(code,hud_now_ms()))return;
  if(dash_key(code,hud_now_ms()))return;
 }
 code=control_key(code);if(!code)return;
 key_handle_state(code);
}


static int csw_live(void);
static void console_key_handle(int code){key_handle(code);}
static void poll_keys(void){for(int i=0;i<INPUT_MAX;i++){if(infd[i]<0)continue;for(;;){struct input_event16 e;long n=control_read(infd[i],&e,sizeof(e));if(n==(long)sizeof(e)){if(e.type==EV_KEY&&e.value==1&&known_remote_key(e.code)){if(e.code==K_ROTCW||e.code==K_ROTCCW){if(!csw_live()){key_handle(e.code);}continue;}if(input_lock<0){input_lock=i;input_log2("INPUT LOCK",i,e.code);}if(input_lock==i){key_handle(e.code);}}continue;}if(n==0||(n<0&&n!=EAGAIN_NEG)){s_close(infd[i]);infd[i]=-1;if(input_lock==i){input_log2("INPUT LOST",i,-1);input_lock=-1;}}break;}}}

/* Console protocol/mapping adapted from bobczan/Renatka (MIT), PR #2,
 * d7701fbe60566d3afa8c556ebf7fe7da3a2fcf6e; checked against Navcore's
 * CswParser. No helper process or injected evdev events are involved. */
#define CSW_RECORD 28
#define CSW_QUEUE 32
#define CSW_PUSH_GUARD_MS 250u
static struct {
 int fd,verbose,active;u8 partial[CSW_RECORD],used,head,queued,seen[9],pressed,dir;
 u16 map[17];struct {u16 key;u8 count;}queue[CSW_QUEUE];
 u32 button_at[9],direction_at,press_at,retry_at,config_at,config_hash,records,invalid,dropped;
} csw={.fd=-1};
/* An open idle FIFO is not evidence of a console. Only valid received records
 * take precedence over a duplicate evdev knob path. */
static int csw_live(void){return csw.fd>=0&&csw.active;}
static u32 control_u32(const u8*b){return (u32)b[0]|(u32)b[1]<<8|(u32)b[2]<<16|(u32)b[3]<<24;}
static void control_number(char*b,unsigned cap,int value){
 if(value==(s32)0x80000000u)appendstr(b,cap,"-2147483648");else append_int(b,cap,value);
}
static void control_log(const char*tag,int source,int value){
 if(!pref.debug)return;
 long fd=s_open(CSW_LOG_PATH,O_WRONLY_|O_CREAT_|O_APPEND_,0666);if(fd<0)return;
 if(s_lseek((int)fd,0,SEEK_END_)<98304){
  char b[128];b[0]=0;appendstr(b,sizeof(b),tag);appendstr(b,sizeof(b)," src=");control_number(b,sizeof(b),source);
  appendstr(b,sizeof(b)," value=");control_number(b,sizeof(b),value);
  appendstr(b,sizeof(b)," ms=");control_number(b,sizeof(b),(int)s_now_ms());
  appendstr(b,sizeof(b),"\n");s_write((int)fd,b,slen(b));
 }s_close((int)fd);
}
static void csw_defaults(u16*map){
 const u16 defaults[17]={K_ESC,K_BACK,K_SR,0,K_MENU,0,0,0,K_MAP,
  K_UP,K_DOWN,K_RIGHT,K_LEFT,K_ROTCCW,K_ROTCW,K_ENTER,0};
 for(int i=0;i<17;i++)map[i]=defaults[i];
}
static int csw_action(const char*name){
 static const char*names[]={"UP","DOWN","LEFT","RIGHT","OK","ENTER","BACK","ESC","ZOOMOUT","ZOOMIN","SR","MAP","MENU","ROTNEXT","ROTPREV","KNOB+","KNOB-","INFO","TRIP","EXPLORE","THEME","GPS","BT","BTCTRL","NONE","IGNORE"};
 static const u16 codes[]={K_UP,K_DOWN,K_LEFT,K_RIGHT,K_ENTER,K_ENTER,K_BACK,K_ESC,K_ESC,K_SR,K_SR,K_MAP,K_MENU,K_ROTCW,K_ROTCCW,K_ROTCW,K_ROTCCW,0,0,0,0,0,0,0,0,0};
 for(unsigned i=0;i<sizeof(codes)/sizeof(codes[0]);i++)if(streq(name,names[i]))return codes[i];return -1;
}
/* Parse into a temporary map. A bad/truncated edit cannot half-apply bindings. */
static int csw_parse_config(char*b,u16*map,int*verbose){
 csw_defaults(map);*verbose=0;char*line=b;
 while(*line){
  char*end=line;while(*end&&*end!='\n'&&*end!='\r')end++;char saved=*end;*end=0;
  char*p=line;while(*p==' '||*p=='\t')p++;
  if(*p&&*p!='#'&&*p!=';'&&*p!='['){
   char name[24],value[24];unsigned n=0;
   while(*p&&*p!='='&&*p!=' '&&*p!='\t'){if(n+1>=sizeof(name))return 0;name[n++]=upc(*p++);}name[n]=0;
   while(*p==' '||*p=='\t')p++;if(*p++!='=')return 0;while(*p==' '||*p=='\t')p++;
   n=0;while(*p&&*p!=' '&&*p!='\t'&&*p!='#'&&*p!=';'){if(n+1>=sizeof(value))return 0;value[n++]=upc(*p++);}value[n]=0;
   while(*p==' '||*p=='\t')p++;if(*p&&*p!='#'&&*p!=';')return 0;
   int slot=-1;
   if(starts(name,"BTN")&&name[3]>='1'&&name[3]<='9'&&!name[4])slot=name[3]-'1';
   else if(starts(name,"DIR")&&name[3]>='1'&&name[3]<='4'&&!name[4])slot=9+name[3]-'1';
   else if(streq(name,"ROT1"))slot=13;else if(streq(name,"ROT2"))slot=14;
   else if(streq(name,"PUSH"))slot=15;else if(streq(name,"LONGPUSH"))slot=16;
   else if(streq(name,"VERBOSE")){if(!streq(value,"0")&&!streq(value,"1"))return 0;*verbose=value[0]=='1';}
   else return 0;
   if(slot>=0){int key=csw_action(value);if(key<0)return 0;map[slot]=(u16)key;}
  }
  if(!saved)break;line=end+1;
 }return 1;
}
static void csw_config_load(void){
 char b[2049];int fd=(int)s_open(CSW_MAP_PATH,O_RDONLY_|O_NONBLOCK_,0);
 if(fd<0)fd=(int)s_open(CSW_MAP_ALT,O_RDONLY_|O_NONBLOCK_,0);
 long n=0;if(fd>=0){n=control_read(fd,b,sizeof(b));s_close(fd);if(n<0||n>2048){control_log("CSW CONFIG TOO LARGE/UNREADABLE",0,(int)n);return;}}
 u32 hash=2166136261u;for(long i=0;i<n;i++){if(!b[i]){control_log("CSW CONFIG CONTAINS NUL",0,0);return;}hash=(hash^(u8)b[i])*16777619u;}
 if(hash==csw.config_hash)return;
 b[n]=0;u16 map[17];int verbose;
 if(!csw_parse_config(b,map,&verbose)){control_log("CSW CONFIG INVALID; KEEPING BINDINGS",0,0);return;}
 for(int i=0;i<17;i++)csw.map[i]=map[i];csw.verbose=verbose;csw.config_hash=hash;
 csw.head=csw.queued=0;control_log("CSW CONFIG LOADED",0,0);
}
static void csw_enqueue(int key,unsigned count){
 if(key<=0||!count)return;
 if(csw.queued==CSW_QUEUE){csw.dropped++;return;}
 unsigned at=(csw.head+csw.queued)%CSW_QUEUE;csw.queue[at].key=(u16)key;csw.queue[at].count=(u8)count;csw.queued++;
}
static int csw_next(void){
 if(!csw.queued)return 0;int key=csw.queue[csw.head].key;
 if(!--csw.queue[csw.head].count){csw.head=(csw.head+1)%CSW_QUEUE;csw.queued--;}return key;
}
static void csw_record(const u8*b,u32 now){
 u32 src=control_u32(b);csw.records++;
 if(csw.verbose){
  control_log("CSW SOURCE",(int)src,0);
  if(!src){for(int i=1;i<6;i++)control_log("CSW FIELD",i,(int)control_u32(b+i*4));control_log("CSW STEPS",0,b[24]);}
 }
 if(src>=1&&src<=9){
  /* No unrelated button fields are initialized reliably by the producer. */
  csw.active=1;
  unsigned i=src-1;int duplicate=csw.seen[i]&&now-csw.button_at[i]<250u;csw.button_at[i]=now;csw.seen[i]=1;if(duplicate)return;csw_enqueue(csw.map[i],1);return;
 }
 if(src){csw.invalid++;control_log("CSW UNKNOWN SOURCE",(int)src,0);return;}
 u32 direction=control_u32(b+4),rotation=control_u32(b+8),pressed=control_u32(b+16);
 if(direction<1||direction>5||rotation<1||rotation>3||pressed>1){csw.invalid++;return;}
 csw.active=1;
 if(direction>=1&&direction<=4){
  if(direction!=csw.dir||now-csw.direction_at>=150u){csw_enqueue(csw.map[9+direction-1],1);csw.direction_at=now;}
  csw.dir=(u8)direction;
 }else if(direction==5)csw.dir=0;
 if(rotation==1||rotation==2){
  /* Swap only armrest detents, after loading the user's bindings. */
  unsigned count=b[24],slot=12+(pref.reverse_knob?3-rotation:rotation);
  if(count>=1&&count<=14)csw_enqueue(csw.map[slot],count);else csw.invalid++;
 }
 /* Neutral direction/rotation is NOT an OK press; only pressed==1 is.
  * The Scenic III vehicledaemon sends ONE pressed==1 record per push and no
  * release record (verified from csw.log on the car), so waiting for a
  * pressed 0->1 edge swallowed every push until a rotation/direction record
  * happened to carry pressed==0. Each push record is therefore a click; a
  * sliding guard like the hard buttons' suppresses duplicate/held records,
  * and a real release (if a producer sends one) re-arms immediately. */
 if(pressed==1){
  int repeat=csw.pressed&&now-csw.press_at<CSW_PUSH_GUARD_MS;
  if(!repeat){
   int key=csw.map[15];if(control_u32(b+20)==2&&csw.map[16])key=csw.map[16];
   csw_enqueue(key,1);
  }
  csw.pressed=1;csw.press_at=now;
 }else csw.pressed=0;
}
static void csw_feed(const u8*b,unsigned n,u32 now){
 for(unsigned i=0;i<n;i++){csw.partial[csw.used++]=b[i];if(csw.used==CSW_RECORD){csw_record(csw.partial,now);csw.used=0;}}
}
static void csw_init(void){
 csw.active=0;csw_defaults(csw.map);
 csw.fd=control_fifo(CSW_FIFO_PATH);csw.retry_at=s_now_ms();csw.config_at=csw.retry_at;csw_config_load();
}
static void poll_csw(void){
 u32 now=s_now_ms();
 if(now-csw.config_at>=5000u){csw.config_at=now;csw_config_load();}
 if(csw.fd<0){if(now-csw.retry_at<1000u)return;csw.retry_at=now;csw.fd=control_fifo(CSW_FIFO_PATH);if(csw.fd<0){control_log("CSW FIFO UNAVAILABLE",0,0);return;}}
 /* At most 16 input actions and two bounded reads per slice. Backpressure
  * keeps detents queued in the FIFO instead of dropping a rapid rotation. */
 unsigned budget=16;int key;
 while(budget&&((key=csw_next())!=0)){console_key_handle(key);budget--;}
 for(unsigned attempt=0;attempt<2&&csw.queued<=8;attempt++){
  u8 b[CSW_RECORD*8];long n=control_read(csw.fd,b,sizeof(b));
  if(n>0)csw_feed(b,(unsigned)n,now);else{if(n==0)csw.used=0;break;}
 }
 while(budget&&((key=csw_next())!=0)){console_key_handle(key);budget--;}
}

/* A sleeping HID remote reconnects as a new input device. Discovery must
 * keep running even when the full-screen updater suspends the map model. */
static void poll_controls(u32 now,u32 *next_scan){
 if(frame_due(now,*next_scan)){
  scan_inputs();
  *next_scan=now+500u;
 }
 poll_csw();
 poll_keys();
}

/* VehicleStatus alternative to Focus. Endpoint facts from Renatka PR #2;
 * fixed storage, nonblocking sequenced packets, no replies or raw/VIN logs.
 * Available hardware supplies records at runtime; no SD-card marker is needed. */
static const unsigned short vehicle_ports[9]={3400,3401,3700,3800,4000,4001,5600,5700,5800};
static struct {int enabled,listen[9],client[16];u8 port[16];u32 retry_at;} vehicle;
static void vehicle_path(int port,char*out){
 copystr(out,108,VSTAT_SOCKET_PREFIX);char digits[6];for(int i=4;i>=0;i--){digits[i]=(char)('0'+port%10);port/=10;}digits[5]=0;appendstr(out,108,digits);
}
static int vehicle_listener(int port){
 char path[108];vehicle_path(port,path);int fd=control_socket();if(fd<0)return -1;
 int rc=control_address(fd,path,0);
 if(rc==-98||rc==-48){
  /* Never remove a live endpoint owned by another service. Reclaim only a
   * socket that refuses a connection (a prior crashed instance). */
  int probe=control_socket();int status=probe<0?0:control_address(probe,path,1);if(probe>=0)s_close(probe);
  if(status==-111||status==-61){s_unlink(path);rc=control_address(fd,path,0);}
 }
 if(rc<0||control_listen(fd)<0){s_close(fd);return -1;}return fd;
}
static void vehicle_disconnect(void){
 temperature.vehicle_connected=temperature.vehicle_valid=0;temperature_select();
 memzero(&vehicle_can,sizeof(vehicle_can));
}
static void vehicle_packet(const u8*b,unsigned n){
 if(n!=11||b[0]!=37||b[1]!=0||b[2]!=1)return;
 u32 item=control_u32(b+3),uval=control_u32(b+7);
 if(item==4u){
  int value=(s32)uval;temperature.vehicle_connected=1;
  temperature.vehicle_valid=car_temp_valid(value);if(temperature.vehicle_valid)temperature.vehicle=value;
  temperature_select();return;
 }
 if(item==2u){
  if(uval>1u)return;
  int on=(int)uval;
  if(!vehicle_can.lights_valid||vehicle_can.lights_on!=on){
   vehicle_can.lights_valid=1;vehicle_can.lights_on=on;
   control_log("CAN HEADLIGHTS",on,0);
   refresh_theme();
  }
  return;
 }
 if(item==1u){
  if(uval>2u)return;
  if(vehicle_can.user_valid&&vehicle_can.user_state==1&&uval!=1u)vehicle_can.user_off_edge=1;
  vehicle_can.user_valid=1;vehicle_can.user_state=(int)uval;
  control_log("CAN USERSTATE",(int)uval,vehicle_can.user_off_edge);
  return;
 }
 if(item==3u){
  if(uval>1u)return;
  if(uval){
   screen_return.yielded=1;
   screen_return.remaining=screen_return.select_source=screen_return.report=0;
  }else if(screen_return.yielded){
   screen_return.yielded=0;screen_return.remaining=3;screen_return.select_source=1;
  }
  vehicle_can.screen_valid=1;vehicle_can.screen_state=(int)uval;
  control_log("CAN SCREEN",(int)uval,screen_return.remaining);
  return;
 }
}
static void vehicle_init(void){
 vehicle.enabled=1;
 for(int i=0;i<9;i++)vehicle.listen[i]=-1;
 for(int i=0;i<16;i++)vehicle.client[i]=-1;
 for(int i=0;i<9;i++)vehicle.listen[i]=vehicle_listener(vehicle_ports[i]);
 vehicle.retry_at=s_now_ms();
}
static void poll_vehicle(void){
 if(!vehicle.enabled)return;u32 now=s_now_ms();
 if(now-vehicle.retry_at>=5000u){vehicle.retry_at=now;for(int i=0;i<9;i++)if(vehicle.listen[i]<0)vehicle.listen[i]=vehicle_listener(vehicle_ports[i]);}
 struct ControlPoll p[25];int map[25];unsigned count=0;
 for(int i=0;i<9;i++)if(vehicle.listen[i]>=0){p[count]=(struct ControlPoll){vehicle.listen[i],1,0};map[count++]=i;}
 for(int i=0;i<16;i++)if(vehicle.client[i]>=0){p[count]=(struct ControlPoll){vehicle.client[i],1,0};map[count++]=9+i;}
 if(!count||control_poll(p,count)<=0)return;
 unsigned budget=16;
 for(unsigned k=0;k<count&&budget;k++)if(p[k].revents){
  if(map[k]<9){
   int port=map[k],fd=control_accept(p[k].fd);if(fd<0)continue;
   int slot=-1;
   /* One current VehicleStatus producer: replacing a connection resets the
    * old sample until the new producer publishes a complete valid update. */
   if(vehicle_ports[port]==3700)for(int j=0;j<16;j++)if(vehicle.client[j]>=0&&vehicle.port[j]==port){s_close(vehicle.client[j]);vehicle.client[j]=-1;vehicle_disconnect();}
   for(int j=0;j<16;j++)if(vehicle.client[j]<0){slot=j;break;}
   if(slot<0&&vehicle_ports[port]==3700){
    for(int j=0;j<16;j++)if(vehicle.port[j]!=port){s_close(vehicle.client[j]);vehicle.client[j]=-1;slot=j;break;}
   }
   if(slot<0)s_close(fd);else{vehicle.client[slot]=fd;vehicle.port[slot]=(u8)port;if(vehicle_ports[port]==3700)vehicle_disconnect();}
  }else{
   int slot=map[k]-9;if(vehicle.client[slot]!=p[k].fd)continue;u8 b[512];long n=control_read(p[k].fd,b,sizeof(b));
   if(n>0&&vehicle_ports[vehicle.port[slot]]==3700)vehicle_packet(b,(unsigned)n);
   else if(n==0||(n<0&&n!=-11&&n!=-4)){
    s_close(vehicle.client[slot]);vehicle.client[slot]=-1;
    if(vehicle_ports[vehicle.port[slot]]==3700)vehicle_disconnect();
   }
  }budget--;
 }
}
/* The normal listener consumes one datagram per client per poll. A rapid
 * re-entry can already be queued behind a release. Defer the source switch
 * until the status stream has caught up, keeping the per-loop budget. */
static int vehicle_status_pending(void){
 if(!vehicle.enabled)return 0;
 for(int i=0;i<16;i++)if(vehicle.client[i]>=0&&vehicle_ports[vehicle.port[i]]==3700){
  struct ControlPoll p={vehicle.client[i],1,0};
  if(control_poll(&p,1)!=0)return 1;
 }
 return 0;
}
static void vehicle_close(void){
 if(!vehicle.enabled)return;
 for(int i=0;i<16;i++)if(vehicle.client[i]>=0){s_close(vehicle.client[i]);vehicle.client[i]=-1;}
 for(int i=0;i<9;i++)if(vehicle.listen[i]>=0){char path[108];s_close(vehicle.listen[i]);vehicle.listen[i]=-1;vehicle_path(vehicle_ports[i],path);s_unlink(path);}
 vehicle_disconnect();vehicle.enabled=0;
}

#include "frame_renderer.h"

static int startup_present_map(int region,int require_map){
 int loaded=region>=0?load_map_for_region(region):load_map();
 if(!loaded&&require_map)return 0;
 seed_boot_map_view();
 startup_timing_mark(loaded?"MAP_OPEN":"MAP_UNAVAILABLE",s_now_ms());
 u32 now=s_now_ms();
 render_runtime_reset(now);
 render_runtime_step(now,1);
 return 1;
}
#ifndef HOST_TEST
static void startup_load_navigation(void){
 int ready=load_route_data();
 startup_timing_mark(ready?"ROUTING_DATA_READY":"ROUTING_DATA_UNAVAILABLE",s_now_ms());
 load_timezones();
 load_regions();
 load_cameras();
 render_runtime_step(s_now_ms(),0);
}
#endif

static int power_onoff_peek(void){char b[24];long fd=s_open(POWER_PATH,O_RDONLY_,0);if(fd<0)return 0;long n=s_read((int)fd,b,sizeof(b)-1);s_close((int)fd);if(n<=0)return 0;b[n]=0;return (atoi0(b)&1)!=0;}
static void power_clear_onoff(void){long fd=s_open(POWER_PATH,O_RDWR_,0);if(fd<0)return;s_write((int)fd,"0",1);s_close((int)fd);}
static int power_requested(void){if(!power_onoff_peek())return 0;power_clear_onoff();return 1;}
/* Discard session weather and pending phone data on shutdown or standby. */
static void live_info_clear_stale(void){
 u32 ms;
 if(forecast_monotonic_ms(&ms))forecast_checkpoint(ms);
 forecast_reset_session();
 forecast_resume_load();
 lw_reset();
 hud_events[HUD_EVENT_WEATHER].left=0;
 phone_destination_clear();
 s_unlink(BT_NAV_PATH);
}
static void shutdown_flush_all(u32 now){
 if(ni_history_enabled()){if(mob_finish(now))ts_commit_mobility_receipt(&mob_live);if(ml_dirty)(void)ml_save();}
 ts_finalize_receipt(now,0);
 live_info_clear_stale();
 if(prefs_dirty)save_prefs();
 save_last_audio();
 if(gps.fix)remember_live_fix();
 save_last_fix();
 save_trip();
 s_sync();
}
static int path_exists(const char*path){long fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;s_close((int)fd);return 1;}
static void shutdown_wait_boot_locks(int wdfd){
 for(int i=0;i<50;i++){
  if(!path_exists(BT_INIT_LOCK_PATH)&&!path_exists(VEHICLE_INIT_LOCK_PATH)&&!path_exists(AUX_INIT_LOCK_PATH))break;
  if(wdfd>=0&&(i%10)==0)s_write(wdfd,"W",1);
  s_nanosleep(0,50000000);
 }
}
#ifndef HOST_TEST
static int sleep_finish_resume_services(int wdfd);
#endif
static void shutdown_finish(int wdfd){
 bt_write_small(SHUTDOWN_PATH,"1\n");bt_write_small(BT_ACTIVE_PATH,"0\n");
#ifndef HOST_TEST
 sleep_finish_resume_services(wdfd);
#endif
 shutdown_wait_boot_locks(wdfd);
 live_info_clear_stale();
 if(prefs_dirty)save_prefs();
 save_trip();ts_save();s_sync();
 s_nanosleep(0,400000000);
 vehicle_close();
 frame_fb_restore_first_page();
 if(frame_fb_fd>=0){s_close(frame_fb_fd);frame_fb_fd=-1;}
 if(wdfd>=0)s_close(wdfd);
 for(int i=0;i<INPUT_MAX;i++)if(infd[i]>=0)s_close(infd[i]);
 if(gpsfd>=0)s_close(gpsfd);if(audiofd>=0)s_close(audiofd);if(mapfd>=0)s_close(mapfd);
 if(qadjfd>=0)s_close(qadjfd);if(routefd>=0)s_close(routefd);
}
#define POWER_SLEEP_RUNTIME 1
#include "power_sleep.h"

/* Shared application service phases. Hardware polling, power transitions,
 * watchdog feeding and cooperative route deadlines remain adapter-owned. */
static void runtime_track_gps(u32 now){
 ts_track_gps(now);update_smooth_track();update_display_course();update_visual_snap(active_zoom(),0);
}
static void runtime_route_interactions(u32 now){
 phone_destination_apply();qr_pill_service(now);rp_service(now);trip_service();lg_passive_service(now);
}
/* The same ordering is used by the physical loop and the host laboratory.
 * Refresh context before applying a destination or servicing the route hub. */
static void runtime_route_context(u32 tick){
 poll_phone_destination();
 int have_fix=gps_display_fix();
 int refresh=(tick%10)==0||(have_fix&&!roadctx_pos_valid&&mapok&&mh.maxlvl>=6);
 if(!have_fix){roadctx_pos_valid=0;speed_match.valid=roadctx.valid=0;roadctx.cls=0;}
 if(refresh)update_road_context();
 runtime_route_interactions(s_now_ms());
 speed_look_service(refresh);
}
static void runtime_prepare_services(u32 tick){
 if(bt_transport_press.kind&&(screen!=SCR_MAP||modal!=MOD_NONE||freecam||rp_active||!bt_controls_available()))bt_transport_press.kind=0;
 prefs_service();ui_anim_tick=tick;
}
#include "diagnostic_state.h"
/* Keep speed hysteresis independent of the temporary junction override.
 * Do not zoom past the approach, or chase noisy distance samples. */
static void junction_zoom_service(void){
 int next=0;
 if(gps.fix&&trip.active&&!trip.paused&&!trip_draft_valid&&!trip_preview_replaced_route&&
    !freecam&&!rp_active&&route_status==R_READY&&nav_man_idx>=0&&nav_man_type!=MAN_NONE){
  int complex=nav_fork||nav_man_type==MAN_ROUNDABOUT||nav_man_type==MAN_UTURN||
   nav_man_type==MAN_SHARP_LEFT||nav_man_type==MAN_SHARP_RIGHT||
   (nav_next_type!=MAN_NONE&&nav_next_m<=150u);
  int base=speed_auto_zoom();
  if(base<8&&(complex||!(nav_man_type==MAN_SLIGHT_LEFT||nav_man_type==MAN_SLIGHT_RIGHT))){
   unsigned lead=30u+udiv32((u32)gps.mph10*(complex?6u:4u),10u);
   unsigned limit=base==7?75u:base==6?150u:base==5?300u:450u;
   if(lead>limit)lead=limit;
   next=nav_man_m<=lead+(junction_zoom?40u:0u);
  }
 }
 if(next!=junction_zoom){junction_zoom=next;render_background_dirty=1;}
}
static void runtime_model_services(u32 now){
 junction_zoom_service();
 a6_runtime_prepare(route_data_generation,atlas_route_region);
 forecast_date_service();forecast_habitual_service(now);forecast_query_service();clock_service();region_service();camera_service();refresh_theme();dash_call_interrupt(now);ni_notice_service(now);prediction_engine_service(now);predictive_receipt_service(now);mobility_service(now);dash_arrival_interrupt(now);diagnostic_state_service(now);
}

#ifndef HOST_TEST
#include "update/screen.h"
static void history_first_boot(void){
 history_locked=!history_archive_start();
 if(history_locked){
  notice_fail(ui_tr("History paused"));
  debug_log(STATE_LOG,"HISTORY ARCHIVE INCOMPLETE OR DESKTOP MIGRATION PENDING");
  return;
 }
 ts_load();mob_load();ni_learning_load();mob_fave_load();ml_load();dp_load();
 if(ni_history_enabled()){
  mob_session_begin(s_now_ms(),lastfix_valid,lastfix_lat,lastfix_lon);
  frequent_arm_startup();
 }
}
static void run(void){
  history_locked=1;
  int boot=update_marker(UPDATE_BOOT);
  if(boot)s_exit(update_apply(boot)?0:1);
  /* The SD verifier also enters run(). Only the selected UI owns the helper. */
  sleep_helper_ready=path_exists(CLIO_RAMRUN_PATH)&&sleep_install_helper();
  s_unlink(UPDATE_ARM);s_unlink(UPDATE_REQUEST);
  u32 started=s_now_ms();
  startup_timing_begin(started,0);
  boot_fade_load();
  csw_init();
  vehicle_init();
  memzero(&gps,sizeof(gps));gps.hour=-1;gps.min=0;
  memzero(&car,sizeof(car));memzero(&af,sizeof(af));memzero(&roadctx,sizeof(roadctx));
  hardware_load_bluetooth();load_prefs();call_configure();directory_request(0,started);
  load_last_fix();
  gps_arm_startup_hold(started);
  (void)forecast_load();
  seed_boot_theme();
  apply_brightness();
  load_font();
#if CLIO_UNICODE
  cliou_load("./clio843/maps/fonts.cpf");
#endif
  debug_state_write();
  int wdfd=(int)s_open(WD_PATH,O_WRONLY_,0);
  if(wdfd>=0)s_write(wdfd,"W",1);
  debug_log(STATE_LOG,"CLIOPLAY GLOBAL " CLIOPLAY_VERSION " START");
  startup_timing_mark("UI_ENTER",started);
  load_last_audio();
  load_trip();
  trip_resume_driving();
  startup_timing.route_pending=trip.active;
  startup_present_map(-1,0);
  startup_load_navigation();

  if(!pref.debug)remove_stale_logs();
  forecast_query_service();
  bt_name_cache_load();
  s_unlink(BT_CMD_PATH);s_unlink(BT_NAV_PATH);
  bt_write_small(BT_ACTIVE_PATH,"0\n");bt_active_written=0;
  nrecents=read_places(RECENT_PATH,recents,RECENT_MAX);
  nfaves=read_places(FAVES_PATH,faves,FAVE_MAX);
  render_runtime_step(s_now_ms(),1);
  /* A failed Bluetooth trial must leave the previous runtime's data intact. */
  if(!update_marker(UPDATE_TRIAL))history_first_boot();
  open_inputs();
  startup_timing_mark("INPUT_LOOP_READY",s_now_ms());
  control_log("CONSOLE READER",0,csw.fd);
  if(vehicle.enabled)for(int i=0;i<9;i++)control_log("VEHICLE STATUS LISTENER",vehicle_ports[i],vehicle.listen[i]);
  debug_log(STATE_LOG,qadjmode==7?(qadj_map_ok?"QAD7 PACKET+MMAP QUERY ENABLED":"QAD7 PACKET+PAGED QUERY ENABLED"):"QADJ FAST QUERY FALLBACK CPR2");
  if(pref.debug){
   char line[48]="MMAP QAD=";
   append_int(line,sizeof(line),qadj_map_ok);
   appendstr(line,sizeof(line)," GEOM=");
   append_int(line,sizeof(line),route_geom_map_ok);
   debug_log(STATE_LOG,line);
  }
  u32 tick=0,next_model=s_now_ms(),next_input=next_model,next_scan=next_model;
  for(;;){
    u32 now=s_now_ms();int model_due=frame_due(now,next_model);
    int power_edge=0;
    int request=ts_mode!=TS_SHUTDOWN&&power_requested();
    int summary=pref.trip_summary&&(ts_active||ts_live_meaningful());
    int power_mode=TS_NONE;
    if(request&&(!summary||update_state||ts_active))power_mode=TS_SHUTDOWN;
    else if(request||model_due)power_mode=ts_power_sample(now,request,vehicle_can.user_off_edge&&summary&&!ts_standby_shown&&!ts_active);
    if(request||model_due)vehicle_can.user_off_edge=0;
    if(power_mode==TS_STANDBY&&!ts_active&&summary){
      shutdown_flush_all(now);(void)ts_open(TS_STANDBY,now);
    }
    if(power_mode==TS_SHUTDOWN){
      if(update_state)update_end(UPD_OFF);
      power_edge=1;
      boot_fade_cancel();debug_log(STATE_LOG,"POWER REQUEST");
      shutdown_flush_all(now);
      if(!pref.trip_summary||!ts_begin_shutdown(now)){
        if(!update_marker(UPDATE_PENDING)&&sleep_enter_and_resume(wdfd)){next_model=s_now_ms();next_input=next_model;continue;}
        shutdown_finish(wdfd);return;
      }
    }
    if(frame_due(now,next_input)){
      poll_controls(now,&next_scan);
      if(!update_state){poll_phone_destination();if(phone_dest.valid&&(phone_dest.action=='V'||phone_dest.action=='H'||phone_dest.action=='Q'))phone_destination_apply();}
      next_input=frame_after(next_input,now,33u);
    }
    if(!update_state&&model_due&&tick%5==0)update_listen();
    if(update_state==UPD_CANCEL)update_end(UPD_OFF);
    if(update_state){
      poll_gps(now);update_step(now,wdfd);s_nanosleep(0,30000000);continue;
    }
    // A candidate must survive initialisation and run both UI and Bluetooth.
    if(sleep_helper_ready&&model_due&&tick>=150&&tick<=600&&tick%50==0&&update_marker("/tmp/clupd.trial")&&
       update_marker("/tmp/clupd.audio")&&update_marker("/tmp/clupd.trial")==update_marker(UPDATE_TRIAL)){
      if(s_rename(UPDATE_TRIAL,UPDATE_ACTIVE)==0){
        s_sync();s_unlink("/tmp/clupd.trial");
        update_watchdog=wdfd;update_sync_splash();update_sync_launcher();
        history_first_boot();notice_success("ClioPlay " CLIOPLAY_VERSION);
      }
    }
    if(model_due&&tick==200&&update_marker(UPDATE_ACTIVE)){
      update_watchdog=wdfd;update_sync_splash();update_sync_launcher();
    }
    if(model_due){
      next_model=frame_after(next_model,now,FRAME_MODEL_MS);
      sleep_poll_resume_services();
      int had_fix=gps.fix;poll_gps(now);if(gps.fix){if(!had_fix){track_valid=0;track_q4_valid=0;track_was_moving=0;track_settling=0;track_course=-1;visual_snap_reset();}remember_live_fix();}
      runtime_track_gps(now);
      if((tick%2)==0){poll_audio();poll_car();poll_vehicle();bt_source_service();}
      if((tick%5)==0){bt_poll_status();call_poll(now);directory_poll(now);recent_service(now);messages_poll(now);}
      runtime_route_context(tick);
      if(ts_active){
        int onoff_now=power_edge;
        if(ts_mode==TS_SHUTDOWN&&!onoff_now){onoff_now=power_onoff_peek();if(onoff_now)power_clear_onoff();}
        if(ts_service(s_now_ms(),onoff_now)){
          if(!update_marker(UPDATE_PENDING)&&sleep_enter_and_resume(wdfd)){next_model=s_now_ms();next_input=next_model;continue;}
          shutdown_finish(wdfd);return;
        }
      }
      runtime_prepare_services(tick);if((tick%10)==0&&wdfd>=0)s_write(wdfd,"W",1);
      runtime_model_services(now);
      tick++;
    }
    render_runtime_step(s_now_ms(),model_due);
    if(startup_timing.route_pending){
      if(!trip.active)startup_timing.route_pending=0;
      else if(route_status==R_READY){
        startup_timing.route_pending=0;
        startup_timing_mark("ROUTE_READY",s_now_ms());
      }
    }
    now=s_now_ms();u32 wake=frame_earlier(next_model,next_input);
    wake=frame_earlier(wake,render_runtime_deadline(now));
    u32 budget=frame_route_budget(now,wake);
    if(route_transition_pending(now))budget=0;
    if(route_status==R_CALC&&budget){
      route_prof_slice_ms=route_prof_on?now:0;route_service_until(now+budget);
      u32 elapsed=s_now_ms()-now;render_stats.route_ms+=elapsed;
      if(route_prof_on){route_prof_cpu_ms+=elapsed;route_prof_slice_ms=0;}
      continue;
    }
    if(model_due&&route_status==R_READY&&!route_transition_pending(now))route_service_until(now);
    if(route_status==R_READY&&trip_plan_pending()&&budget){
      trip_plan_service_until(now+budget);
      continue;
    }
    if(budget)nearby_detour_service(now+(budget>4?4:budget));
    render_profile_service(s_now_ms());
    now=s_now_ms();if(!frame_due(now,wake)){u32 wait=wake-now;if(wait>FRAME_MODEL_MS)wait=FRAME_MODEL_MS;s_nanosleep((long)(wait/1000u),(long)(wait%1000u)*1000000L);}
  }
}
__attribute__((noreturn))void _start(void){run();s_exit(0);}
#else
int main(void){memzero(&gps,sizeof(gps));gps.fix=1;gps.sats=8;gps.lat=5498200;gps.lon=-165638;gps.mph10=380;gps.course=70;gps.hour=13;gps.min=8;gps.day=15;gps.mon=9;gps.year=2026;copystr(car.source,sizeof(car.source),"FM BBC R1");copystr(car.volume,sizeof(car.volume),"VOL 12");car.temp=18;car.tempok=1;load_font();hardware_load_bluetooth();load_prefs();load_last_fix();
#ifdef PREVIEW_FORCE_DAY
 pref.theme=THEME_DAY;apply_palette(0);
#elif defined(PREVIEW_FORCE_NIGHT)
 pref.theme=THEME_NIGHT;apply_palette(1);
#else
 seed_boot_theme();
#endif
 load_map();nrecents=read_places(RECENT_PATH,recents,RECENT_MAX);nfaves=read_places(FAVES_PATH,faves,FAVE_MAX);load_trip();load_route_data();update_smooth_track();update_visual_snap(active_zoom(),1);update_road_context();trip_resume_driving();copystr(af.band,sizeof(af.band),"FM");copystr(af.station,sizeof(af.station),"BBC R1");copystr(af.freq,sizeof(af.freq),"98.8");
#ifdef PREVIEW_DEMO
 nrecents=10;recents[0].lat=5496810;recents[0].lon=-161770;copystr(recents[0].name,sizeof(recents[0].name),"NEWCASTLE CENTRAL");recents[1].lat=5501450;recents[1].lon=-169420;copystr(recents[1].name,sizeof(recents[1].name),"KINGSTON PARK");recents[2].lat=5499000;recents[2].lon=-160000;copystr(recents[2].name,sizeof(recents[2].name),"HOME");recents[3].lat=5497700;recents[3].lon=-161100;copystr(recents[3].name,sizeof(recents[3].name),"QUAYSIDE");recents[4].lat=5497400;recents[4].lon=-162900;copystr(recents[4].name,sizeof(recents[4].name),"ELDON SQUARE");recents[5].lat=5499500;recents[5].lon=-159500;copystr(recents[5].name,sizeof(recents[5].name),"JESMOND");recents[6].lat=5500200;recents[6].lon=-165000;copystr(recents[6].name,sizeof(recents[6].name),"GOSFORTH");recents[7].lat=5496400;recents[7].lon=-158400;copystr(recents[7].name,sizeof(recents[7].name),"GATESHEAD");recents[8].lat=5497200;recents[8].lon=-157900;copystr(recents[8].name,sizeof(recents[8].name),"BALTIC CENTRE");recents[9].lat=5498300;recents[9].lon=-163500;copystr(recents[9].name,sizeof(recents[9].name),"LEAZES PARK");
 nfaves=8;faves[0]=recents[2];faves[1]=recents[0];faves[2]=recents[1];faves[3]=recents[5];faves[4]=recents[3];faves[5]=recents[6];faves[6]=recents[4];faves[7]=recents[9];
 memzero(&trip,sizeof(trip));trip.active=1;trip.count=2;trip.active_idx=0;trip.target[0].lat=5501450;trip.target[0].lon=-169420;copystr(trip.target[0].name,sizeof(trip.target[0].name),"KINGSTON PARK");trip.target[1].lat=5496810;trip.target[1].lon=-161770;copystr(trip.target[1].name,sizeof(trip.target[1].name),"NEWCASTLE CENTRAL");trip_need_route=1;route_status=R_IDLE;modal=MOD_NONE;
#ifdef PREVIEW_ROUTE_READY
 trip_need_route=0;route_status=R_READY;
#endif
#endif
#ifdef PREVIEW_BT
copystr(af.band,sizeof(af.band),"CD");copystr(btui.title,sizeof(btui.title),"Hotel California");copystr(btui.artist,sizeof(btui.artist),"Eagles");copystr(btui.album,sizeof(btui.album),"Hotel California (2013 Remaster)");copystr(btui.device,sizeof(btui.device),"JOHN'S IPHONE");btui.connected=1;btui.paired=1;btui.playing=1;btui.pos=151;btui.dur=390;nbtdev=10;copystr(btdev[0].name,sizeof(btdev[0].name),"JOHN'S IPHONE");copystr(btdev[0].addr,sizeof(btdev[0].addr),"00:11:22:33:44:55");btdev[0].connected=1;copystr(btdev[1].name,sizeof(btdev[1].name),"PIXEL 10");copystr(btdev[1].addr,sizeof(btdev[1].addr),"00:11:22:33:44:66");copystr(btdev[2].name,sizeof(btdev[2].name),"MUM'S IPHONE");copystr(btdev[2].addr,sizeof(btdev[2].addr),"00:11:22:33:44:77");copystr(btdev[3].name,sizeof(btdev[3].name),"WORK PHONE");copystr(btdev[3].addr,sizeof(btdev[3].addr),"00:11:22:33:44:88");copystr(btdev[4].name,sizeof(btdev[4].name),"PIXEL 8");copystr(btdev[4].addr,sizeof(btdev[4].addr),"00:11:22:33:44:99");copystr(btdev[5].name,sizeof(btdev[5].name),"SARAH'S IPHONE");copystr(btdev[5].addr,sizeof(btdev[5].addr),"00:11:22:33:44:AA");copystr(btdev[6].name,sizeof(btdev[6].name),"GALAXY S25");copystr(btdev[6].addr,sizeof(btdev[6].addr),"00:11:22:33:44:BB");copystr(btdev[7].name,sizeof(btdev[7].name),"OLD IPHONE");copystr(btdev[7].addr,sizeof(btdev[7].addr),"00:11:22:33:44:CC");copystr(btdev[8].name,sizeof(btdev[8].name),"TABLET");copystr(btdev[8].addr,sizeof(btdev[8].addr),"00:11:22:33:44:DD");copystr(btdev[9].name,sizeof(btdev[9].name),"SPARE PHONE");copystr(btdev[9].addr,sizeof(btdev[9].addr),"00:11:22:33:44:EE");
#endif
#ifdef PREVIEW_BT_EMPTY
copystr(af.band,sizeof(af.band),"CD");btui.connected=1;btui.paired=1;btui.playing=1;copystr(btui.device,sizeof(btui.device),"JOHN'S IPHONE");
#endif
#ifdef PREVIEW_BTCTRL
#endif

#ifdef PREVIEW_PHONE_DEST
screen=SCR_SHEET;notice_success(ui_tr("Stop added"));
#endif
#ifdef PREVIEW_SOURCE_PICK
source_action=flow_action=DEST_PICK_CHANGE_DEST;menu_open(P_SOURCE,0,hud_now_ms());
#endif
#ifdef PREVIEW_TRIP_FAVES
places_tab=1;menu_open(P_PLACES,0,hud_now_ms());
#endif
#ifdef PREVIEW_TRIP_SCROLL
places_tab=0;menu_open(P_PLACES,8,hud_now_ms());
#endif
#ifdef PREVIEW_NAV_IDLE
memzero(&trip,sizeof(trip));route_status=R_IDLE;nav_maneuver_reset();
#endif
#ifdef PREVIEW_MAP_NOTICE_ERROR
screen=SCR_MAP;modal=MOD_NONE;notice_fail(ui_tr("No active route"));
#endif
#ifdef PREVIEW_MAP_NOTICE_SUCCESS
screen=SCR_MAP;modal=MOD_NONE;notice_success(ui_tr("Stop added"));
#endif
#ifdef PREVIEW_KEYBOARD
kbd_action=KBD_NAME_FAVE;copystr(kbd_text,sizeof(kbd_text),"HOME");kbd_focus=7;
#endif
#ifdef PREVIEW_MENU
menu_open(P_HOME,0,hud_now_ms());
#elif defined(PREVIEW_BLUETOOTH) || defined(PREVIEW_MEDIA_BT)
menu_open(P_PHONE,
#ifdef PREVIEW_BT_SCROLL
 nbtdev,
#else
 0,
#endif
 hud_now_ms());
#elif defined(PREVIEW_SETTINGS)
menu_open(P_SETTINGS,0,hud_now_ms());
#elif defined(PREVIEW_KEYBOARD)
screen=SCR_KEY;
#elif defined(PREVIEW_TRIP)
screen=SCR_SHEET;
#else
screen=SCR_MAP;
#endif
draw();return 0;}
#endif
#include "arm_runtime.h"
