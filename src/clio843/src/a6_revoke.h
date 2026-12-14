/* Persistent learning revocation shared by ordinary and predictive builds.
 * A durable marker precedes deletion; unreadable marker status is fail-closed. */
#ifndef CLIO_A6_REVOKE_H
#define CLIO_A6_REVOKE_H
#include "state_io.h"
#define A6_DIR STATE_DIR
#define A6_FILE A6_DIR "/a6.dat"
#define A6_BACKUP A6_DIR "/a6.bak"
#define A6_TEMP A6_DIR "/a6.tmp"
#define A6_REVOKE A6_DIR "/a6.rev"
#define A7_FILE A6_DIR "/a7.dat"
#define A7_BACKUP A6_DIR "/a7.bak"
#define A7_REVOKE A6_DIR "/a7.rev"
static int a6_revoked(void){return state_marker(A6_REVOKE);}
static int a7_revoked(void){return a6_revoked()||state_marker(A7_REVOKE);}
static int a7_store_purge(void){
 if(!state_mark(A7_REVOKE))return 0;
 int a=state_unlink_ok(A7_FILE),b=state_unlink_ok(A7_BACKUP);
 if(!a||!b||!state_sync_dir())return 0;
 return state_unlink_ok(A7_REVOKE)&&state_sync_dir();
}
static int a6_store_purge(void){
 if(!state_mark(A6_REVOKE))return 0;
 int a=state_unlink_ok(A6_FILE),b=state_unlink_ok(A6_BACKUP),c=state_unlink_ok(A6_TEMP),d=state_unlink_ok(A7_FILE),e=state_unlink_ok(A7_BACKUP);
 if(!a||!b||!c||!d||!e||!state_sync_dir())return 0;
 if(!state_unlink_ok(A7_REVOKE)||!state_sync_dir())return 0;
 return state_unlink_ok(A6_REVOKE)&&state_sync_dir();
}
static int a6_purge_pending,a7_purge_pending;
static int a6_request_purge(void){a6_purge_pending=!a6_store_purge();if(!a6_purge_pending)a7_purge_pending=0;return !a6_purge_pending;}
static int a7_request_purge(void){a7_purge_pending=!a7_store_purge();return !a7_purge_pending;}
/* Ordinary builds also honour outstanding markers and saved opt-outs. Retry
 * failed deletion at a bounded cadence even if learning remains disabled. */
static void a6_privacy_service(u32 now){
 static int checked,history_off,weather_off,attempted;static u32 last;
 if(!checked){checked=1;a6_purge_pending|=a6_revoked();a7_purge_pending|=state_marker(A7_REVOKE);}
 if(!pref.learn_history&&!history_off)a6_purge_pending=1;
 if(pref.weather_off&&!weather_off)a7_purge_pending=1;
 history_off=!pref.learn_history;weather_off=pref.weather_off;
 if(!a6_purge_pending&&!a7_purge_pending){attempted=0;return;}
 if(attempted&&now-last<5000u)return;attempted=1;last=now;
 if(a6_purge_pending)(void)a6_request_purge();else if(a7_purge_pending)(void)a7_request_purge();
}
#endif
