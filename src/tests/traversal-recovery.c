/* Synthetic only, tests the actual native shadow state; does not stage data. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
int main(void){
 struct TgFix a={1,30,500,4,1000,250,1000},b={1,100,500,9,7000,250,1006};
 assert(tg_budget(&a,&b)==137u);assert(tg_same_arc(&a,&b));
 struct TgMotion m;assert(tg_motion(&a,&b,&m));assert(m.centre==60&&m.tolerance==35);
 struct TgFix bad=b;bad.along=29;assert(!tg_same_arc(&a,&bad));
 bad=b;bad.ms=14000;assert(!tg_same_arc(&a,&bad));
 bad=b;bad.d2=101;assert(!tg_same_arc(&a,&bad));
 bad=b;bad.epoch=999;assert(!tg_same_arc(&a,&bad));
 bad=b;bad.speed=0;assert(!tg_same_arc(&a,&bad));
 bad=b;bad.along=350;assert(!tg_same_arc(&a,&bad));
 bad=b;bad.total=110;struct TgFix short_a=a;short_a.total=110;short_a.along=90;assert(!tg_same_arc(&short_a,&bad));
 ld_reset();tg_reset();
 struct TgFix pre=a;pre.ms=1;pre.along=20;pre.epoch=999;
 tg_observe(1,2,&pre,1);tg_observe(1,2,&a,1);tg_missed(1,2,3000);tg_observe(1,2,&b,1);
 assert(ld_counts[LD_gap_shadow_pending]==1&&ld_counts[LD_gap_shadow_attempt]==1&&ld_counts[LD_gap_shadow_same_arc]==1);
 assert(ld_counts[LD_gap_motion_g3]==1&&ld_counts[LD_gap_motion_g4]==1);
 assert(!ld_counts[LD_road_stage]&&!ld_counts[LD_class_stage]);
 tg_reset();tg_observe(1,2,&pre,1);tg_observe(1,2,&a,1);tg_observe(2,2,&b,1);assert(ld_counts[LD_gap_shadow_attempt]==1);
 tg_reset();tg_observe(1,2,&pre,1);tg_observe(1,2,&a,1);tg_observe(1,3,&b,1);assert(ld_counts[LD_gap_shadow_attempt]==1);
 tg_reset();tg_observe(1,2,&pre,1);tg_observe(1,2,&a,1);tg_observe(1,2,&b,0);assert(ld_counts[LD_gap_shadow_attempt]==1);
 tg_reset();tg_observe(1,2,&pre,1);tg_observe(1,2,&a,1);tg_missed(1,2,14000);tg_observe(1,2,&b,1);assert(ld_counts[LD_gap_shadow_attempt]==1);
 tg_reset();tg_observe(1,2,&pre,1);tg_observe(1,2,&a,1);bad=b;bad.arc=2;tg_observe(1,2,&bad,1);assert(ld_counts[LD_gap_shadow_turn]==1);
 traffic_learning_reset();assert(!tg_shadow.stable);
 puts("Traversal recovery shadow: same arc, rejection, expiry, region, graph, reset; no stages.");return 0;
}
