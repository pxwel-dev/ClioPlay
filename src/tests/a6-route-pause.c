/* Deterministic recorder + real CPR matching and storage; no wall clock,
 * generated GPS, rendering, live services or private traces. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#include "learning-road-fixture.h"
static unsigned stored_count(void){struct A6Model m;struct A6Slot s={0,-1};int r=a6_store_load(&m,&s);assert(r>=0);return r?m.nodes[0].count:0;}
int main(void){
 pref.learn_history=1;ni_notice_pending=0;mob_clear();FILE*f=fixture();route_data_generation=1;
 start(1000);traversal(73000);assert(a6_runtime.journey.nodes[0].count==1&&ld_counts[LD_a6_observations]==1);
 route_status=R_CALC;sample(89000,lat+200,1);
 printf("same-graph calculation: staged=%u blocked=%d aborted=%u\n",a6_runtime.journey.nodes[0].count,a6_runtime.blocked,ld_counts[LD_a6_aborted]);fflush(stdout);
 assert(a6_runtime.active&&!a6_runtime.blocked&&a6_runtime.journey.nodes[0].count==1);
 assert(!g2c.valid&&direct_traversal.arc==ROUTE_NOARC); /* no traversal crosses the pause */
 route_status=R_IDLE;sample(91000,lat+200,1);assert(ld_counts[LD_a6_observations]==1);assert(mob_finish(92000)&&stored_count()==1);
 /* After a restart, a parked owner can plan a route or sync Link without
  * first recording a moving sample. Refreshing the model never starts a drive. */
 a6_runtime_clear();
 ni_notice_pending=1;
 a6_runtime_prepare(route_data_generation,atlas_route_region);
 assert(!a6_runtime.ready&&!a6_runtime.active);
 ni_notice_pending=0;
 a6_runtime_prepare(route_data_generation,atlas_route_region);
 assert(a6_runtime.ready&&!a6_runtime.active&&a6_runtime.model.nodes[0].count==1);
 u8 snapshot[IQ_BYTES];
 assert(intelligence_sync_encode(snapshot,92000)==IQ_BYTES&&a6_get(snapshot+2)==1);
 /* Calculation before the first observation cannot poison the journey. */
 start(100000);route_status=R_CALC;sample(171000,lat,1);route_status=R_IDLE;traversal(173000);assert(ld_counts[LD_a6_observations]==1);assert(mob_finish(189000)&&stored_count()==2);
 /* Genuine graph change during suspension must still discard staging. */
 start(200000);traversal(272000);assert(a6_runtime.journey.nodes[0].count==1);route_status=R_CALC;route_data_generation++;sample(288000,lat+200,1);assert(a6_runtime.blocked&&!a6_runtime.active);route_status=R_IDLE;sample(290000,lat+200,1);assert(mob_finish(291000)&&stored_count()==2);
 /* Missing graph remains a hard invalidation. */
 start(300000);traversal(372000);routeok=0;sample(388000,lat+200,1);assert(a6_runtime.blocked&&!a6_runtime.active);assert(mob_finish(389000)&&stored_count()==2);
 fclose(f);routefd=-1;mob_clear();puts("PASS: same-graph calculation, durable commit, first observation, graph change and missing graph");return 0;
}
