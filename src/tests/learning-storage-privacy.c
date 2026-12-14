/* Ordinary firmware must honour learned-sidecar deletion even with no estimator compiled in. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
static void put(const char*p){int fd=(int)s_open(p,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);assert(fd>=0&&s_write(fd,"fixture",7)==7&&!s_close(fd));}
static int exists(const char*p){long fd=s_open(p,O_RDONLY_,0);if(fd<0)return !state_missing(fd);s_close((int)fd);return 1;}
int main(void){
 pref.learn_history=1;ni_notice_pending=0;pref.weather_off=0;
 put(A6_FILE);put(A6_BACKUP);put(A7_FILE);put(A7_BACKUP);
 assert(forecast_set_enabled(0));assert(exists(A6_FILE)&&exists(A6_BACKUP)&&!exists(A7_FILE)&&!exists(A7_BACKUP));
 assert(forecast_set_enabled(1));put(A7_FILE);put(A7_BACKUP);assert(state_mark(A7_REVOKE));
 a6_privacy_service(1000);assert(!exists(A7_FILE)&&!exists(A7_BACKUP)&&!a7_revoked()&&exists(A6_FILE));
 assert(!mkdir(A7_FILE,0700));put(A7_BACKUP);assert(!forecast_set_enabled(0)&&pref.weather_off&&a7_purge_pending&&a7_revoked());
 assert(!forecast_set_enabled(1)&&pref.weather_off);assert(!rmdir(A7_FILE));a6_privacy_service(7000);assert(!a7_purge_pending&&!a7_revoked()&&!exists(A7_BACKUP));assert(forecast_set_enabled(1));
 put(A7_FILE);put(A7_BACKUP);put(A6_TEMP);mob_clear();assert(!exists(A6_FILE)&&!exists(A6_BACKUP)&&!exists(A6_TEMP)&&!exists(A7_FILE)&&!exists(A7_BACKUP)&&!a6_revoked());
 put(A6_FILE);put(A7_FILE);pref.learn_history=0;a6_privacy_service(13000);assert(!exists(A6_FILE)&&!exists(A7_FILE));
 puts("Ordinary build: weather-only purge, pending marker recovery, failed opt-out, history clear PASS");return 0;
}
