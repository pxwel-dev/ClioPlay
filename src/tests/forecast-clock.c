/* Clock contract shared by H2 and ordinary phone-assisted date correction. */
#include <assert.h>
#include <stdio.h>
typedef unsigned char u8;
typedef unsigned int u32;
typedef signed int s32;
#include "../clio843/src/forecast_wire.h"
#define NOW 1796868000u
int main(void){
 struct WfcClock clock={0};u32 now=0,raw=NOW-946684800u-7168u*86400u;
 assert(!wfc_clock_now(&clock,0,&now));
 assert(!wfc_clock_bind(&clock,raw,0,NOW,100,1,1));
 assert(!wfc_clock_bind(&clock,raw,7168,NOW,100,1,0));
 assert(!wfc_clock_bind(&clock,raw,7168,NOW,100,0,1));
 assert(!wfc_clock_bind(&clock,raw,7168,NOW+121,100,1,1));
 assert(wfc_clock_bind(&clock,raw,7168,NOW,0xfffffff0u,1,1));
 assert(wfc_clock_now(&clock,0x000003d8u,&now)&&now==NOW+1);
 assert(!wfc_clock_now(&clock,0xffffffe0u,&now));
 assert(!wfc_clock_now(&clock,0xfffffff0u+600001u,&now));
 assert(!wfc_clock_bind(&clock,raw,7168,NOW,0x000003d8u,1,1)); /* regressed */
 assert(!wfc_clock_now(&clock,0,&now));
 assert(wfc_clock_bind(&clock,raw,7168,NOW,100,1,1));
 assert(wfc_clock_now(&clock,600100u,&now)&&now==NOW+600);
 assert(!wfc_clock_now(&clock,600101u,&now));
 wfc_clock_reset(&clock);assert(!wfc_clock_now(&clock,100,&now));
 assert(wfc_clock_bind(&clock,raw+86400u,7168,NOW+86400u,100,1,1));
 assert(wfc_clock_now(&clock,1100,&now)&&now==NOW+86401u);
 puts("Forecast clock: independent reference, rollover, regression, wrap and lease PASS");return 0;
}
