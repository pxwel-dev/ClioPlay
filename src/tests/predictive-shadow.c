/* Real file/recorder and route-shadow fixture; synthetic, no private data. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include "intelligence-fixture.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
static FILE *graph(void){
 FILE*f=tmpfile();assert(f);struct CprBase b={0};b.cost=100;b.cls=3;assert(fwrite(&b,sizeof(b),1,f)==1);for(unsigned i=0;i<20000;i++)assert(fputc(i%251,f)!=EOF);assert(!fflush(f));return f;
}
static void identity(FILE*f){routefd=fileno(f);route_data_generation++;routeok=1;rh.ver=5;assert(s_lseek(routefd,7,SEEK_SET_)==7);}
static void eligible(u32 start){
 u32 epoch=mob_epoch(2026,1,1,12,0,0);mob_session_begin(start,1,5000000,100000);
 for(unsigned i=1;i<=70;i++){mob_rmc(start+i*1000u,epoch+i,1,5000000+(s32)i*10,100000,250,0);mob_sample(start+i*1000u);}
 assert(mob_started&&mob_live.duration>=60&&mob_live.distance>=150);
 a6_runtime_context(route_data_generation,atlas_route_region,mob_session_generation,1);
 assert(a6_runtime.active);fixture_a6_add(3,100,200,100,100,18000,0,0,2000);
 assert(a6_runtime.journey.nodes[0].count==1);
}
static void point_contract(u32 now){
 struct PeResult r={0};struct PePoint p={0};struct PrFactors f={0};
 f.n[3]=3;f.q[3]=6144;u32 base,j2;int supported,exact;
 assert(pe_point_group(&r,&a6_runtime.model,a6_compat,3,100,100,&f,&base,&j2,&supported,&exact)&&supported&&exact&&j2==pr_scale(base,6144));
 assert(pe_point_add(&p,100,j2,supported));assert(pe_point_weather(&p,100,base,pr_scale(base,5120),supported)&&p.ds==j2&&!p.a7_support);
 /* Independently weather-supported group with no J2, and unsupported chunk. */
 f.n[3]=0;assert(pe_point_group(&r,&a6_runtime.model,a6_compat,3,100,100,&f,&base,&j2,&supported,&exact)&&!supported&&exact&&j2==base);
 assert(pe_point_add(&p,100,base,0));u32 before=p.ds;assert(pe_point_weather(&p,100,base,pr_scale(base,5120),0)&&p.ds==before-base+pr_scale(base,5120));
 assert(pe_point_group(&r,&a6_runtime.model,a6_compat,8,0,20,&f,&base,&j2,&supported,&exact)&&!supported&&!exact&&base==20);
 assert(pe_point_add(&p,20,base,0)&&pe_finish(&r,220)&&pe_point_valid(&p,&r)&&p.j2_support==100&&p.a7_support==100);
 struct RpEstimate e={0};struct RouteAlt a={0};rp_point_begin(&e,now,100);assert(e.point_ok);rh.base_edges=1;rh.base_off=0;cpr_bcache_count=0;rp_point_arc(&e,0,100,0,0,0);rp_point_finish(&a,&e,100);assert(a.point_valid&&a.point_support==100&&a.point_a6==a.point_j2);
 rp_point_finish(&a,&e,101);assert(!a.point_valid);rp_point_arc(&e,ROUTE_NOARC,100,0,0,0);rp_point_finish(&a,&e,200);assert(!a.point_valid);
 static struct RouteOptions opts;memzero(&opts,sizeof(opts));opts.count=2;opts.selected=1;opts.alt[0].point_valid=opts.alt[1].point_valid=1;opts.alt[0].point_j2=1000;opts.alt[1].point_j2=701;assert(rp_point_choice(&opts)==0);opts.alt[1].point_j2=700;assert(rp_point_choice(&opts)==1&&opts.selected==1);opts.alt[1].point_valid=0;assert(rp_point_choice(&opts)==0);opts.alt[0].point_valid=0;assert(rp_point_choice(&opts)==-1);
 puts("Point contract: disjoint J2/A7, neutral fallback, route support and 30s margin PASS");
}
static void route_test(u32 now){
 atlas_ready=atlas_probe=0;route_status=R_READY;gps.fix=mob_rmc_fix=1;mob_rmc_ms=now;route_query_avoid_soft=0;route_n=4;route_head=0;route_result_cost=100;
 rh.base_edges=1;rh.base_off=0;cpr_bcache_count=0;route_seg_arc[1]=route_seg_arc[2]=0;route_seg_arc[3]=ROUTE_NOARC;route_seg_cost[1]=20;route_seg_cost[2]=60;route_seg_cost[3]=20;
 prediction_engine_service(now);assert(pe_runtime.valid&&pe_runtime.result.nominal==100&&pe_runtime.result.learned==80&&pe_runtime.result.context==80&&pe_runtime.result.unknown==20);
 struct A6Moment m;u32 full;assert(a6_predict(&a6_runtime.model,a6_compat,3,100,&m,&full));assert(pe_runtime.result.expected==a6_round((uint64_t)full*80,100)+20);
 route_head=1;prediction_engine_service(now+1);assert(!pe_runtime.valid);
 route_head=0;route_result_cost=101;mob_rmc_ms=now+16000;prediction_engine_service(now+16000);assert(!pe_runtime.valid);
 pref.debug=1;route_result_cost=100;mob_rmc_ms=now+32000;prediction_engine_service(now+32000);assert(pe_runtime.valid);
 /* First prospective issue; progress is not a new receipt. */
 pref.debug=1;trip.active=1;trip.paused=0;trip.count=1;trip.active_idx=0;trip.target[0].lat=5000000;trip.target[0].lon=100000;
 predictive_receipt_service(now+32000);assert(pe_receipt.active&&pe_receipt.predicted==pe_runtime.result.expected);
 predictive_receipt_service(now+32001);assert(pe_receipt.at==now+32000);
 mob_rmc_ms=now+33000;predictive_receipt_arrival(now+33000);assert(!pe_receipt.active);
 FILE*log=fopen(STATE_LOG,"r");assert(log);char line[300];int found=0;while(fgets(line,sizeof(line),log))if(strstr(line,"PE RECEIPT v5")&&strstr(line,"elapsed_ds=10"))found++;fclose(log);assert(found==1);
 predictive_receipt_service(now+33000);assert(!pe_receipt.active);traffic_route_revision++;predictive_receipt_service(now+33000);assert(!pe_receipt.active);
 pref.debug=0;trip.active=0;gps.fix=0;prediction_engine_service(now+33001);assert(!pe_runtime.valid);
 /* Long route scan tolerates advancing through its unscanned prefix. */
 gps.fix=1;route_n=140;route_head=0;route_result_cost=1390;
 for(int i=1;i<140;i++){route_seg_arc[i]=ROUTE_NOARC;route_seg_cost[i]=10;}
 mob_rmc_ms=now+50000;prediction_engine_service(now+50000);assert(pe_runtime.running&&pe_runtime.index==75);
 route_head=8;route_result_cost=1310;mob_rmc_ms++;prediction_engine_service(now+50001);assert(pe_runtime.running&&pe_runtime.index==11);
 route_head=10;route_result_cost=1290;mob_rmc_ms++;prediction_engine_service(now+50002);assert(pe_runtime.valid&&pe_runtime.result.expected==1290);
 predictive_receipt_clear();assert(!pe_runtime.valid&&!pe_receipt.seen);
}
/* Real MOB1 lifecycle with map switch, restart, and a journey with no A6. */
static void unified(void){
 pref.learn_history=1;ni_notice_pending=0;pref.debug=0;atlas_route_region=0;mob_clear();
 FILE*a=graph(),*b=graph();assert(fseek(b,100,SEEK_SET)==0&&fputc(42,b)!=EOF&&!fflush(b));
 identity(a);eligible(1000);assert(mob_finish(72000));assert(a6_runtime.model.nodes[0].count==1&&a6_slot.generation==1);
 identity(b);atlas_route_region=1;eligible(100000);assert(a6_runtime.model.nodes[0].count==1&&mob_finish(171000));assert(a6_runtime.model.nodes[0].count==2&&a6_slot.generation==2);
 a6_runtime_clear();mob_load();identity(a);atlas_route_region=0;eligible(200000);assert(a6_runtime.model.nodes[0].count==2&&mob_finish(271000));assert(a6_runtime.model.nodes[0].count==3);
 eligible(300000);a6_runtime_abort();assert(mob_finish(371000));struct A6Model model;struct A6Slot slot;assert(a6_store_load(&model,&slot)&&model.nodes[0].count==3&&slot.generation==4&&slot.progress.complete==4);
 /* A MOB1 write without A6 and a changed graph cannot invalidate the model. */
 assert(mob.serial==4);a6_runtime_clear();mob_load();identity(b);eligible(400000);assert(a6_runtime.model.nodes[0].count==3);route_data_generation++;a6_runtime_context(route_data_generation,1,mob_session_generation,1);assert(a6_runtime.blocked&&!a6_runtime.active&&a6_runtime.model.nodes[0].count==3);assert(mob_finish(471000));
 assert(a6_store_load(&model,&slot)&&model.nodes[0].count==3);mob_clear();fclose(a);fclose(b);routefd=-1;routeok=0;
 puts("Unified A6: distinct graphs, restart, independent MOB1, in-flight switch PASS");
}
static void storage(void){
 pref.learn_history=1;pref.weather_off=0;ni_notice_pending=0;mob_clear();
 struct A6Model m,r;struct A6Slot slot={0,-1},got;assert(a6_init(&m,a6_compat,A6_TOTAL));
 struct A6Journey j;struct A6Observation o={3,100,200,100,100,18000,0,0,2000};
 for(unsigned i=0;i<2;i++){a6_begin(&m,&j);assert(a6_stage(&m,&j,a6_compat,&o)&&a6_commit(&m,&j,a6_compat)&&a6_store_save(&m,&slot));}
 assert(slot.index==1&&slot.generation==2&&a6_store_load(&r,&got)&&r.nodes[0].count==2);
 /* Torn inactive slot after a partial write: recover prior generation. */
 int fd=(int)s_open(A6_BACKUP,O_WRONLY_|O_TRUNC_,0);assert(fd>=0&&s_write(fd,"A6U1",4)==4&&!s_close(fd));
 assert(a6_store_load(&r,&got)&&got.generation==1&&r.nodes[0].count==1);
 assert(a6_store_save(&m,&got)&&got.generation==2);
 /* Valid outer checksum cannot bypass semantic identity / inner CRC. */
 u8 wire[A6_STORE_BYTES];fd=(int)s_open(A6_BACKUP,O_RDWR_,0);assert(fd>=0&&s_read(fd,wire,sizeof wire)==sizeof wire);wire[20]^=1;a6_put(wire+sizeof(wire)-4,a6_crc(wire,sizeof(wire)-4));assert(s_lseek(fd,0,SEEK_SET_)==0&&s_write(fd,wire,sizeof wire)==sizeof wire&&!s_close(fd));assert(a6_store_load(&r,&got)&&got.generation==1);
 /* An inaccessible candidate path leaves active slot intact. */
 assert(!s_unlink(A6_BACKUP)&&!mkdir(A6_BACKUP,0700));assert(!a6_store_save(&m,&got)&&got.generation==1);assert(a6_store_load(&r,&got)&&r.nodes[0].count==1);assert(!rmdir(A6_BACKUP));
 /* Equal generation but different validated records must not select one. */
 struct A6Slot other={0,0};assert(a6_store_save(&m,&other)&&other.generation==1);assert(a6_store_load(&r,&got)==-1);a6_runtime_clear();a6_runtime_context(1,0,1,1);assert(a6_store_fault&&!a6_runtime.ready);assert(a6_request_purge());a6_store_fault=0;slot=(struct A6Slot){0,-1};assert(a6_store_save(&m,&slot));
 /* Crash after durable history marker: neither model can be restored. */
 struct PrMoment w[8][4]={0},out[8][4]={0};struct A6Slot ws={0,-1};w[3][0]=w[3][3]=(struct PrMoment){PR_ONE,1};assert(a7_store_save(w,&ws));assert(state_mark(A6_REVOKE));assert(!a6_store_load(&r,&got)&&!a7_store_load(out,&ws)&&!a6_store_save(&m,&got));
 assert(a6_request_purge()&&!a6_revoked()&&!a7_revoked()&&!a6_store_load(&r,&got)&&!a7_store_load(out,&ws));
 puts("A6 slots: torn write, invalid identity, failed publication, revocation PASS");
}
int main(void){
 unified();storage();pref.learn_history=1;ni_notice_pending=0;pref.debug=0;atlas_route_region=0;mob_clear();FILE*f=graph();identity(f);
 eligible(1000);assert(mob_finish(72000));eligible(100000);assert(mob_finish(171000));assert(a6_runtime.model.nodes[0].count==2);point_contract(200000);route_test(200000);
 /* Actual MOB1 advances despite A6 write failure; previous knowledge remains. */
 eligible(300000);const char*next=a6_slot.index==0?A6_BACKUP:A6_FILE;assert(!s_unlink(next)&&!mkdir(next,0700));assert(mob_finish(371000));assert(!a6_runtime.ready&&a6_store_fault);assert(!rmdir(next));struct A6Model copy;struct A6Slot got;assert(a6_store_load(&copy,&got)&&copy.nodes[0].count==2);
 mob_clear();fclose(f);routefd=-1;routeok=0;puts("Predictive A6 unified persistence, route scan and receipts PASS");return 0;
}
