/* Actual mailbox dispatcher + host filesystem, with synthetic GPS and UTC. */
#define HOST_TEST 1
#define main clio040_host_main
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const u32 UTC=1800000000u;
static u16 seq=200;
static struct Wfc3Cache input;
static u8 wire[WX_SNAPSHOT_MAX];
static void raw_fix(u32 ms,u32 utc,int days){mob_rmc_generation++;mob_rmc_fix=gps.fix=1;mob_rmc_ms=ms;mob_rmc_epoch=utc-946684800u-(u32)days*86400u;pref.date_offset_days=days;}
static int command(char sub,u32 a,u32 c,const char*text){
 FILE*f=fopen(BT_NAV_PATH,"wb");assert(f);fprintf(f,"VER=3\nSEQ=%u\nACTION=V\nSUB=%c\nA=%u\nC=%u\nHEX=%s\n",(unsigned)++seq,sub,a,c,text?text:"");assert(!fclose(f));
 poll_phone_destination();assert(phone_dest.valid&&phone_dest.action=='V');phone_destination_apply();assert(!phone_dest.valid);
 f=fopen(BT_NAV_ACK_PATH,"rb");assert(f);char b[96];size_t n=fread(b,1,sizeof(b)-1,f);fclose(f);b[n]=0;char want[32];snprintf(want,sizeof(want),"SEQ=%u\n",(unsigned)seq);assert(strstr(b,want));assert(strstr(b,"CHIME=0"));return strstr(b,"RES=OK\n")!=NULL;
}
static u32 retired_snapshot(u32 id,u32 fetched,u8 bank){
 memset(wire,0,108);memcpy(wire,"WFC2",4);wire[4]=2;wire[5]=1;wfc_put32(wire+8,WX_RECORD);u8*p=wire+16;
 wfc_put32(p,id);wfc_put32(p+4,id);wfc_put32(p+12,fetched);wfc_put32(p+20,fetched-fetched%3600u);p[24]=bank;p[25]=1;
 for(u32 i=0;i<8;i++){memset(p+28+i*8,255,7);p[35+i*8]=64;}p[28]=100;wfc_put32(wire+12,wfc_crc(wire,108));return 108;
}
static void b64(const u8*p,u32 n,char*out){const char*alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";u32 acc=0,bits=0,k=0;for(u32 i=0;i<n;i++){acc=(acc<<8)|p[i];bits+=8;while(bits>=6){bits-=6;out[k++]=alphabet[(acc>>bits)&63];}acc&=(1u<<bits)-1u;}if(bits)out[k++]=alphabet[(acc<<(6-bits))&63];out[k]=0;}
static void stage_mode(char sub,u32 batch,u32 n){assert(command(sub,batch,n,0));for(u32 i=0;i<n;i+=60){char b[81];b64(wire+i,n-i<60?n-i:60,b);assert(command('d',batch,i/60,b));}}
static void stage(u32 batch,u32 n){stage_mode('b',batch,n);}
static u32 h2_snapshot(u32 id,u32 fetched,u8 bank){input=(struct Wfc3Cache){0};input.count=1;u8 meta[28]={0},codes[80];wfc_put32(meta,id);wfc_put32(meta+4,id);wfc_put32(meta+12,fetched);wfc_put32(meta+20,fetched-fetched%3600u);meta[24]=bank;meta[25]=1;u32 pos=0;for(u32 j=0;j<8;j++)for(u32 k=0;k<h2_count[j];k++)codes[pos++]=j==7?64:(u8)((1u<<h2_width[j])-1u);codes[0]=120;assert(h2_pack(input.records[0],meta,codes,80));return wfc3_encode(&input,wire,sizeof(wire));}
static u32 snapshot(u32 id,u32 fetched,u8 bank){h2_snapshot(id,fetched,bank);input.records[0][28]=100;return wfc3_encode(&input,wire,sizeof(wire));}
static void stage_h2_mode(char sub,u32 batch,u32 n){assert(command(sub,batch,n,0));for(u32 i=0;i<n;i+=60){char b[81];b64(wire+i,n-i<60?n-i:60,b);assert(!command('D',batch,i/60,b));assert(command('d',batch,i/60,b));}}
static void stage_h2(u32 batch,u32 n){stage_h2_mode('b',batch,n);}
static void h2_runtime_tests(void){
 struct WxqResult q;assert(!pref.weather_off);assert(command('P',3,0,0));assert(!command('P',2,0,0));assert(command('x',0,0,0));raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 u32 n=h2_snapshot(1,UTC,1);stage_h2(21,n);assert(!command('E',21,0,0));assert(!command('B',21,n,0));assert(command('e',21,0,0));assert(forecast_live.count==1);assert(command('i',wfc_get32(wire+12),n,0));assert(!command('I',wfc_get32(wire+12),n,0));assert(!command('B',22,n,0));assert(forecast_query_at(s_now_ms(),0,10,0,&q)&&q.value[0]==100);
 u8 old[1488];memcpy(old,wire,n);assert(forecast_load()&&forecast_live.count==1);assert(command('i',wfc_get32(old+12),n,0));assert(forecast_query_at(s_now_ms(),0,10,0,&q)&&q.value[0]==100&&forecast_readonly&&!command('b',22,n,0));raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 n=h2_snapshot(2,UTC,2);stage_h2(22,n);assert(!command('e',22,0,0));assert(forecast_live.count==1);
 n=h2_snapshot(2,UTC,1);stage_h2(23,n);assert(!mkdir(WX_CACHE_TMP,0700));assert(!command('e',23,0,0));assert(!rmdir(WX_CACHE_TMP));assert(command('i',wfc_get32(old+12),108,0));
 stage_h2(24,n);assert(command('e',24,0,0));assert(forecast_live.count==2);u32 full=wfc3_encode(&forecast_live,wire,sizeof(wire));assert(full==200&&command('i',wfc_get32(wire+12),full,0));
 assert(command('S',2,0,0));assert(!forecast_query_at(s_now_ms(),0,10,0,&q));assert(!command('i',wfc_get32(wire+12),full,0));assert(command('x',0,0,0));assert(forecast_load()&&!forecast_live.count);assert(command('S',1,0,0));raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));n=retired_snapshot(1,UTC,1);FILE*old_file=fopen(WX_CACHE_PATH,"wb");assert(old_file&&fwrite(wire,1,n,old_file)==n&&!fclose(old_file));
 assert(!mkdir(WX_CACHE_TMP,0700));assert(!forecast_load()&&!forecast_store_ready);assert(!rmdir(WX_CACHE_TMP));old_file=fopen(WX_CACHE_PATH,"rb");u8 still_old[WX_SNAPSHOT_MAX];assert(old_file&&fread(still_old,1,sizeof(still_old),old_file)==n&&!fclose(old_file));assert(!memcmp(still_old,wire,n));
 assert(forecast_load()&&forecast_store_ready&&!forecast_live.count);old_file=fopen(WX_CACHE_PATH,"rb");assert(old_file&&fread(still_old,1,sizeof(still_old),old_file)==16&&!fclose(old_file));assert(wfc3_snapshot_valid(still_old,16));assert(!command('X',0,0,0));
 /* Actual dispatcher: reverse input order, canonical sorted output, no
  * implicit valid dynamic eviction, explicitly authorised capacity recovery. */
 raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 n=h2_snapshot(16,UTC,1);struct Wfc3Cache all={0};assert(wfc3_load(wire,n,&all));all.count=16;for(u32 k=1;k<16;k++){memcpy(all.records[k],all.records[0],92);wfc_put32(all.records[k],16-k);wfc_put32(all.records[k]+4,16-k);}n=wfc3_encode(&all,wire,sizeof(wire));stage_h2(27,n);assert(command('e',27,0,0));assert(forecast_live.count==16);for(u32 k=0;k<16;k++)assert(wfc_get32(forecast_live.records[k])==k+1);
 n=h2_snapshot(99,UTC,1);stage_h2(28,n);assert(!command('e',28,0,0));assert(forecast_live.count==16);stage_h2_mode('r',29,n);assert(command('e',29,0,0));assert(forecast_live.count==1&&wfc_get32(forecast_live.records[0])==99);
 /* Fresh corroborated time after a new session, then empty merge prunes
  * expired data without any incoming forecast or implicit valid eviction. */
 forecast_reset_session();raw_fix(s_now_ms(),UTC+90000,7168);assert(command('T',UTC+90000,0,0));all.count=0;n=wfc3_encode(&all,wire,sizeof(wire));assert(n==16);stage_h2(30,n);assert(command('e',30,0,0));assert(forecast_live.count==0);assert(command('i',wfc_get32(wire+12),n,0));assert(forecast_load()&&!forecast_live.count);assert(command('x',0,0,0));
 puts("H2 mailbox, version isolation, persisted reload, rollback, denied habits, clear, sorted capacity/expiry lifecycle and retired WFC2 cache migration PASS");
}
/* Normal foreground habitual lifecycle, no external network or private data. */
static void habitual_runtime_tests(void){
 pref.learn_history=1;ni_notice_pending=0;pref.weather_off=0;assert(command('x',0,0,0));
 char legacy_optin[]="habitualweather=1";parse_pref_line(legacy_optin);
 assert(!forecast_habitual_allowed()&&!command('H',1,0,0));
 gps.mph10=200;pref.learn_history=0;assert(!command('L',0,0,0));
 pref.learn_history=1;pref.weather_off=1;assert(!command('L',0,0,0));
 pref.weather_off=0;assert(command('L',0,0,0));u32 epoch=(u32)pref.habitual_epoch;assert(epoch&&forecast_habitual_allowed());
 assert(command('L',0,0,0)&&pref.habitual_epoch==(int)epoch); /* Lost ACK retry */
 /* Even an enabled receiver with completed journeys exports no habitual areas. */
 mob.n=mob.head=3;for(unsigned i=0;i<3;i++){mob.journey[i].serial=i+1;mob.journey[i].origin=(struct MobPoint){5000000,100};mob.journey[i].dest=(struct MobPoint){5000100,100};}
 assert(qr_sync_build()>0);
 for(int p=29;p+3<=qr_sync_len-2;){unsigned tag=qr_sync_buf[p],len=qr_sync_buf[p+1]|((unsigned)qr_sync_buf[p+2]<<8);assert(tag!=12);p+=3+len;}
 forecast_reset_session();
 raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));u32 n=h2_snapshot(1,UTC,1);stage_h2(51,n);assert(command('e',51,0,0));u8 dynamic[108];memcpy(dynamic,wire,108);
 n=h2_snapshot(500000,UTC,2);stage_h2(52,n);assert(!command('e',52,0,0));assert(!command('H',epoch+1,0,0));assert(command('L',0,0,0));u32 habit_crc=wfc_get32(wire+12);stage_h2(53,n);assert(command('e',53,0,0));assert(forecast_live.count==2&&forecast_live.records[1][24]==2);
 assert(command('j',53,habit_crc,0));assert(!command('j',52,habit_crc,0));assert(!command('j',53,habit_crc^1,0));assert(command('k',0,0,0));
 u8 inv[12];forecast_inventory_summary(inv,s_now_ms());assert(inv[0]==1&&inv[1]==3&&(inv[2]&11)==11&&inv[3]==1&&inv[4]==1&&inv[5]==1&&inv[6]==1);
 /* An explicit recovery preserves a valid habitual bank and never erases
  * the old dynamic bank on an invalid or failed replacement. */
 n=h2_snapshot(3,UTC,1);u32 replacement=wfc_get32(wire+12);stage_h2_mode('u',100,n);assert(!mkdir(WX_CACHE_TMP,0700));assert(!command('e',100,0,0));assert(!rmdir(WX_CACHE_TMP));assert(command('i',wfc_get32(dynamic+12),108,0));
 n=h2_snapshot(3,UTC,1);stage_h2_mode('u',101,n);assert(command('e',101,0,0));assert(forecast_live.count==2&&wfc_get32(forecast_live.records[0])==3&&forecast_live.records[1][24]==2);assert(command('i',replacement,108,0));assert(!command('j',53,habit_crc,0));
 memcpy(wire,dynamic,108);stage_h2_mode('u',102,108);assert(command('e',102,0,0));assert(forecast_live.count==2&&forecast_live.records[1][24]==2);
 struct Wfc3Cache empty={0};n=wfc3_encode(&empty,wire,sizeof(wire));stage_h2_mode('u',103,n);assert(!command('e',103,0,0));assert(forecast_live.count==2);
 assert(command('i',wfc_get32(dynamic+12),108,0));struct WxqResult q;assert(forecast_query_at(s_now_ms(),0,5000000,0,&q)&&q.value[0]==100);
 load_prefs();
 assert(pref.habitual_weather&&pref.habitual_epoch==(int)epoch);
 assert(forecast_load()&&forecast_live.count==2&&forecast_habitual_allowed());assert(!habitual_grant);assert(command('i',wfc_get32(dynamic+12),108,0));
 raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));assert(!mkdir(WX_CACHE_TMP,0700));assert(!command('Z',0,0,0));assert(state_marker(WXH_REVOKE)&&!forecast_habitual_allowed()&&habitual_purge_pending);assert(!forecast_query_at(s_now_ms(),0,5000000,0,&q));assert(!forecast_habitual_set(1));assert(!rmdir(WX_CACHE_TMP));
 load_prefs();assert(!pref.habitual_weather&&pref.habitual_epoch==(int)epoch);assert(forecast_load()&&habitual_purge_pending);assert(command('Z',0,0,0));assert(!state_marker(WXH_REVOKE)&&forecast_live.count==1&&forecast_live.records[0][24]==1&&command('i',wfc_get32(dynamic+12),108,0));
 assert(command('L',0,0,0)&&pref.habitual_epoch==(int)epoch+1);assert(!command('H',epoch,0,0));
 raw_fix(s_now_ms(),UTC+1,7168);assert(command('T',UTC+1,0,0));
 assert(command('L',0,0,0));n=h2_snapshot(500000,UTC+1,2);stage_h2(54,n);assert(command('e',54,0,0));
 /* Ordinary forecast uploads keep unexpired habitual records and age them out without a revoke. */
 n=h2_snapshot(1,UTC+1,1);stage_h2(55,n);assert(command('e',55,0,0)&&forecast_live.count==2);
 forecast_reset_session();raw_fix(s_now_ms(),UTC+90000,7168);assert(command('T',UTC+90000,0,0));
 n=h2_snapshot(1,UTC+90000,1);stage_h2(56,n);assert(command('e',56,0,0)&&forecast_live.count==1&&forecast_live.records[0][24]==1);
 /* Clearing history disables the independent permission even with no clock. */
 forecast_reset_session();mob_clear();assert(!forecast_habitual_allowed()&&!pref.habitual_weather&&!command('H',epoch+1,0,0));
 gps.mph10=0;
 puts("Habitual one-sync grant, QR privacy, ordinary replacement, restart and legacy revoke recovery PASS");
}
static void ordinary_clock(u32 utc){
 FILE*f=fopen(BT_NAV_PATH,"wb");assert(f);fprintf(f,"VER=3\nSEQ=%u\nACTION=C\nSUB=T\nA=%u\nB=0\n",(unsigned)++seq,utc);assert(!fclose(f));
 poll_phone_destination();assert(phone_dest.valid);phone_destination_apply();assert(!phone_dest.valid);
}
static void weather_preference_tests(void){
 pref.weather_off=0;assert(command('Q',1,0,0));assert(!command('Q',0,0,0));assert(!command('Q',2,0,0));
 assert(command('S',2,0,0));assert(pref.weather_off&&command('Q',0,0,0));assert(!command('Q',1,0,0));
 load_prefs();assert(pref.weather_off);assert(command('S',2,0,0)); /* Idempotent lost ACK retry. */
 assert(!command('S',3,0,0));assert(command('S',1,0,0));assert(!pref.weather_off);load_prefs();assert(!pref.weather_off);
 assert(!command('S',4,0,0));assert(command('S',2,0,0));assert(command('Q',0,0,0));assert(command('S',1,0,0));assert(command('Q',1,0,0));
 assert(command('S',2,0,0));assert(!mkdir(PREF_TMP_PATH,0700));assert(!command('S',1,0,0));assert(pref.weather_off);assert(!rmdir(PREF_TMP_PATH));assert(command('S',1,0,0));assert(!pref.weather_off);
 assert(qr_sync_build()>0);assert(qr_sync_buf[29]==10&&qr_sync_buf[30]==2&&qr_sync_buf[31]==0&&qr_sync_buf[32]==1&&qr_sync_buf[33]==1);
 assert(command('S',2,0,0));assert(qr_sync_build()>0&&qr_sync_buf[33]==0);assert(command('S',1,0,0));s_unlink(PREF_PATH);
 puts("Weather preference sync, idempotent update, failed-save fail-closed, QR readback PASS");
}
static void auto_date_tests(void){
 assert(strlen("wx2.dat")<=8&&strlen("wx2.tmp")<=8);
 assert(!strcmp(strrchr(WX_CACHE_PATH,'/')+1,"wx2.dat"));assert(!strcmp(strrchr(WX_CACHE_TMP,'/')+1,"wx2.tmp"));
 assert(!strcmp(strrchr(WX_CLOCK_PATH,'/')+1,"wx2.clk"));assert(!strcmp(strrchr(WX_CLOCK_TMP,'/')+1,"wxc.tmp"));
 forecast_reset_session();raw_fix(s_now_ms(),UTC,7168);pref.date_offset_days=0;
 u32 raw=mob_rmc_epoch;ordinary_clock(UTC);assert(pref.date_offset_days==7168&&forecast_clock.valid&&mob_rmc_epoch==raw);
 ordinary_clock(UTC);assert(pref.date_offset_days==7168&&mob_rmc_epoch==raw);
 save_prefs();assert(prefs_last_write_ok);pref.date_offset_days=0;load_prefs();assert(pref.date_offset_days==7168);
 forecast_reset_session();raw_fix(s_now_ms(),UTC,0);pref.date_offset_days=7168;assert(command('T',UTC,0,0));assert(pref.date_offset_days==0);
 forecast_reset_session();raw_fix(s_now_ms(),UTC,-7168);pref.date_offset_days=0;assert(command('T',UTC,0,0));assert(pref.date_offset_days==-7168);
 forecast_reset_session();raw_fix(s_now_ms(),3000000000u,14336);pref.date_offset_days=0;assert(command('T',3000000000u,0,0));assert(pref.date_offset_days==14336);
 forecast_reset_session();raw_fix(s_now_ms(),UTC,7168);pref.date_offset_days=0;assert(!command('T',UTC+3600,0,0));assert(pref.date_offset_days==0);
 forecast_reset_session();raw_fix(s_now_ms(),UTC,42);assert(command('T',UTC,0,0));assert(pref.date_offset_days==42); /* Matching custom offset preserved. */
 forecast_reset_session();raw_fix(s_now_ms(),UTC,42);pref.date_offset_days=0;assert(!command('T',UTC,0,0));assert(pref.date_offset_days==0); /* No arbitrary day inference. */
 forecast_reset_session();raw_fix(s_now_ms()-3000u,UTC,7168);pref.date_offset_days=0;assert(!command('T',UTC,0,0));assert(pref.date_offset_days==0);
 forecast_reset_session();gps.fix=mob_rmc_fix=0;ordinary_clock(UTC);assert(pref.date_offset_days==0&&forecast_date_ref==UTC);
 raw_fix(s_now_ms(),UTC,7168);pref.date_offset_days=0;forecast_date_service();assert(pref.date_offset_days==7168&&!forecast_date_ref);
 forecast_reset_session();gps.fix=mob_rmc_fix=0;pref.date_offset_days=0;ordinary_clock(UTC);u32 late=forecast_date_ms+WFC_CLOCK_MAX_MS+1;raw_fix(late,UTC+601,7168);pref.date_offset_days=0;forecast_date_service_at(late);assert(pref.date_offset_days==0&&!forecast_date_ref);
 forecast_reset_session();gps.fix=mob_rmc_fix=0;ordinary_clock(UTC);assert(forecast_date_ref);forecast_reset_session();assert(!forecast_date_ref);
 s_unlink(PREF_PATH);puts("Short WFC2 filenames and ordinary/forecast UTC automatic rollover, persistence, delayed fix, expiry, mismatch and custom offsets PASS");
}
static void region_tests(void){
 struct WxRegion r[16],a=wx_region(0,18000000),b=wx_region(0,-18000000);assert(wx_region_equal(a,b));
 assert(wx_region_equal(wx_region(100,200),wx_region(1000,1500)));
 assert(wx_region(9000000,12000000).lon==0&&wx_region(-9000000,-12000000).lon==0);
 /* Actual bent path: central sample must come from the off-chord geometry. */
 pref.weather_off=0;trip.active=1;route_status=R_READY;route_head=0;route_n=3;
 route_lat[0]=0;route_lon[0]=0;route_lat[1]=100000;route_lon[1]=100000;route_lat[2]=0;route_lon[2]=200000;
 route_seg_m[1]=route_seg_m[2]=150000;unsigned n=wx_route_regions(r);assert(n==3);int found=0;for(unsigned i=0;i<n;i++)if(wx_region_equal(r[i],wx_region(100000,100000)))found=1;assert(found);
 for(unsigned i=1;i<n;i++)assert(wx_region_less(r[i-1],r[i]));
 assert(qr_sync_build()>0);int seen=0;
 for(int p=29;p+3<=qr_sync_len-2;){unsigned tag=qr_sync_buf[p],len=qr_sync_buf[p+1]|((unsigned)qr_sync_buf[p+2]<<8);assert(p+3+(int)len<=qr_sync_len-2);if(tag==9){assert(len==2+4*n&&qr_sync_buf[p+3]==1&&qr_sync_buf[p+4]==n);for(unsigned k=0;k<n;k++){unsigned at=p+5+k*4;assert((s16)(qr_sync_buf[at]|((u16)qr_sync_buf[at+1]<<8))==r[k].lat);assert((s16)(qr_sync_buf[at+2]|((u16)qr_sync_buf[at+3]<<8))==r[k].lon);}seen++;}p+=3+len;}
 assert(seen==1);
 pref.weather_off=1;assert(!wx_route_regions(r));pref.weather_off=0;route_status=R_IDLE;assert(!wx_route_regions(r));route_n=0;trip.active=0;
 puts("Public region grid and actual bent route samples PASS");
}
static void query_clock_tests(void){
 struct WxqResult q;u32 base=0xffff0000u;
 pref.weather_off=0;forecast_reset_session();raw_fix(base,UTC,7168);assert(forecast_clock_bind(UTC,base));
 snapshot(1,UTC,1);forecast_live=input;forecast_store_ready=1;gps.lat=0;gps.lon=0;
 assert(forecast_query_at(base,0,0,0,&q)&&q.value[0]==0);forecast_query_service_at(base);assert(forecast_local_valid&&forecast_local_sampled);
 int dc=123;car.tempok=0;assert(forecast_ambient_temperature_at(base,&dc)==WX_TEMP_FORECAST&&dc==0&&!car.tempok);car.tempok=1;car.temp=7;assert(forecast_ambient_temperature_at(base,&dc)==WX_TEMP_SENSOR&&dc==70);car.tempok=0;
 /* Actual clock HUD uses the same slot, source distinction and selected units. */
 gps.hour=12;gps.min=30;pref.units=1;lw_reset();hud_clock_prepare(base);assert(streq(hud_tween[HC_CLOCK].target.detail,"~0°C"));
 forecast_local.value[0]=-75;hud_clock_prepare(base);assert(streq(hud_tween[HC_CLOCK].target.detail,"~-8°C"));
 pref.units=2;hud_clock_prepare(base);assert(streq(hud_tween[HC_CLOCK].target.detail,"~19°F"));
 car.tempok=1;car.temp=7;hud_clock_prepare(base);assert(streq(hud_tween[HC_CLOCK].target.detail,"44°F"));assert(car.temp==7&&car.tempok);car.tempok=0;pref.units=1;
 forecast_local.value[0]=0;
 forecast_local.stale|=1;hud_clock_prepare(base);assert(streq(hud_tween[HC_CLOCK].target.detail,"~0°C"));assert(!wxq_ui_field(&forecast_local,0));forecast_local.stale&=~1u;
 pref.weather_off=1;assert(forecast_ambient_temperature_at(base,&dc)==WX_TEMP_NONE);car.tempok=1;assert(forecast_ambient_temperature_at(base,&dc)==WX_TEMP_SENSOR);car.tempok=0;pref.weather_off=0;
 route_status=R_READY;route_head=0;route_n=2;route_lat[0]=route_lat[1]=0;route_lon[0]=0;route_lon[1]=100;route_seg_cost[1]=10;struct WxrSummary exposure;assert(forecast_route_summary_at(base,16,&exposure)&&exposure.total_ds==10&&exposure.samples==10);route_n=0;route_status=R_IDLE;
 forecast_query_service_at(base+3000);assert(!forecast_local_valid); /* stale GPS */
 for(u32 k=300000;k<=3*3600000u;k+=300000){raw_fix(base+k,UTC+k/1000,7168);assert(forecast_clock_current(base+k));assert(forecast_clock.utc==UTC+k/1000);}
 raw_fix(base+3*3600000u+300000,UTC+3*3600+300+20,7168);assert(forecast_clock_current(base+3*3600000u+300000));assert(forecast_clock.utc==UTC+3*3600); /* weak agreement does not renew */
 raw_fix(base+3*3600000u+300001,UTC+3*3600+301+200,7168);assert(!forecast_clock_current(base+3*3600000u+300001));assert(!forecast_clock.valid);
 forecast_reset_session();raw_fix(base,UTC,7168);assert(forecast_clock_bind(UTC,base));raw_fix(base+600001,UTC+600,7168);assert(!forecast_clock_current(base+600001)); /* no resurrection */
 forecast_reset_session();raw_fix(base,UTC,7168);assert(forecast_clock_bind(UTC,base));
 for(u32 k=300000;k<=WX_TRUST_MAX_MS;k+=300000){raw_fix(base+k,UTC+k/1000,7168);assert(forecast_clock_current(base+k));}
 raw_fix(base+WX_TRUST_MAX_MS+1,UTC+86400,7168);assert(!forecast_clock_current(base+WX_TRUST_MAX_MS+1));
 forecast_reset_session();raw_fix(base,UTC,7168);assert(forecast_clock_bind(UTC,base));assert(forecast_query_at(base,0,0,0,&q));pref.weather_off=1;assert(!forecast_query_at(base,0,0,0,&q)&&!q.valid);forecast_query_service_at(base);assert(!forecast_local_valid);pref.weather_off=0;
 forecast_reset_session();forecast_live.count=0;forecast_store_ready=0;
 puts("Query gate, sampled current weather, monotonic wrap, 3h renewal, weak agreement, mismatch, 10min gap, 24h trust ceiling and opt-out PASS");
}
static void route_shadow_tests(void){
 u32 ms=0xffff0000u;pref.weather_off=0;forecast_reset_session();forecast_route_state.attempted=0;raw_fix(ms,UTC,7168);assert(forecast_clock_bind(UTC,ms));snapshot(1,UTC,1);forecast_live=input;forecast_store_ready=1;
 route_status=R_READY;route_head=0;route_n=3;for(int i=0;i<3;i++){route_lat[i]=0;route_lon[i]=i*100;route_seg_cost[i]=600;}
 assert(forecast_route_state_service_at(ms,32));assert(forecast_route_state.summary.samples==32&&forecast_route_state.summary.total_ds==1200);assert(forecast_route_state.attempt_ms==ms);
 raw_fix(ms+1000,UTC+1,7168);assert(forecast_route_state_service_at(ms+1000,32));assert(forecast_route_state.attempt_ms==ms);
 route_head=1;assert(!forecast_route_state_service_at(ms+1000,32));assert(!forecast_route_state.valid);raw_fix(ms+15000,UTC+15,7168);assert(forecast_route_state_service_at(ms+15000,32));assert(forecast_route_state.summary.total_ds==600);
 traffic_route_revision++;raw_fix(ms+16000,UTC+16,7168);assert(!forecast_route_state_service_at(ms+16000,32));raw_fix(ms+30000,UTC+30,7168);assert(forecast_route_state_service_at(ms+30000,16));assert(forecast_route_state.summary.samples==16);
 raw_fix(ms+60000,UTC+60,7168);assert(forecast_route_state_service_at(ms+60000,16));assert(forecast_route_state.attempt_ms==ms+30000);raw_fix(ms+90000,UTC+90,7168);assert(forecast_route_state_service_at(ms+90000,16));assert(forecast_route_state.attempt_ms==ms+90000);
 assert(!forecast_route_state_service_at(ms+93000,16));raw_fix(ms+105000,UTC+105,7168);assert(forecast_route_state_service_at(ms+105000,32));forecast_reset_clock();assert(!forecast_route_state.valid);
 route_status=R_IDLE;route_n=0;forecast_live.count=0;forecast_store_ready=0;forecast_reset_session();puts("Route shadow: 16/32 budget, bounded refresh, head/revision change, stale GPS, reset and monotonic wrap PASS");
}
static void resume_tests(void){
 /* Anchor RTC in year 2000 (matching real Carminat S3C2443 hardware RTC). */
 u32 rtc0=946771200u; /* 2000-01-02 00:00:00 */
 forecast_rtc_override=1;forecast_rtc_unavailable=0;forecast_rtc_override_sec=rtc0;
 pref.weather_off=0;hw_bluetooth_enabled=1;gps.lat=10;gps.lon=0;car.tempok=0;
 lastfix_valid=1;lastfix_lat=10;lastfix_lon=0;
 assert(command('x',0,0,0));
 raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 /* Two distinct locations so we can verify immediate lastfix -> live GPS transition. */
 h2_snapshot(1,UTC,1);
 u8 v_home[80]={0},v_away[80]={0};
 v_home[32]=31;for(int i=0;i<6;i++)v_home[i]=120; /* 10.0 C at home (10, 0) */
 v_away[32]=31;for(int i=0;i<6;i++)v_away[i]=160; /* 30.0 C at away (200000, 0) */
 assert(h2_pack(input.records[0],wire+16,v_home,80));
 input.count=2;u8 meta2[28];memcpy(meta2,input.records[0],28);
 wfc_put32(meta2,2);wfc_put32(meta2+4,20000);wfc_put32(meta2+8,0);
 assert(h2_pack(input.records[1],meta2,v_away,80));
 u32 n=wfc3_encode(&input,wire,sizeof(wire));
 stage_h2(32,n);assert(command('e',32,0,0));
 assert(state_marker(WX_CLOCK_PATH));

 /* 1. Cold boot 8 hours later (no GPS fix yet): immediately shows forecast at
  * last saved GPS location, including hourly slots and clock pill readout. */
 live_info_clear_stale();
 forecast_rtc_override_sec=rtc0+28800u;
 gps.fix=0;mob_rmc_fix=0;gps.lat=0;gps.lon=0;
 assert(forecast_load());
 u32 t=s_now_ms();
 forecast_query_service_at(t);
 assert(forecast_local_valid&&!forecast_local_live&&forecast_readonly&&forecast_resume.rtc_provisional);
 assert(forecast_trust_utc==UTC);
 assert(forecast_panel_snapshot(t)->state==WX_PANEL_OK&&forecast_panel.slot[5].valid);
 assert(forecast_panel.has_age&&forecast_panel.age_min==480&&forecast_panel.aged);
 assert(forecast_panel.temp_dc==100);
 /* Read-only provisional clock still rejects incoming forecast writes until C:T. */
 assert(!forecast_dispatch('b',42,n,0,t));

 /* 2. Live GPS locks at a different location (with +180 s RTC drift):
  * immediately switches display to live GPS coords, then corroborates clock on 2nd fix. */
 gps.lat=200000;gps.lon=0;
 raw_fix(t+500,UTC+28620,7168);forecast_query_service_at(t+500);
 assert(forecast_local_valid&&forecast_local_live);
 assert(forecast_panel_snapshot(t+500)->temp_dc==300);
 raw_fix(t+1500,UTC+28621,7168);forecast_query_service_at(t+1500);
 assert(forecast_local_valid&&forecast_local_live&&!forecast_resume.rtc_provisional&&!forecast_resume.origin);
 assert(forecast_clock.utc==UTC+28621&&forecast_trust_utc==UTC);

 /* 3. Fast wake with consecutive sleeps without GPS must NEVER reset the 24h clock. */
 live_info_clear_stale(); /* checkpoints at +28621 s, rtc0+28800 */
 forecast_rtc_override_sec=rtc0+28800u+36000u; /* +10 h more (~18 h total): still valid */
 gps.fix=0;mob_rmc_fix=0;
 live_info_clear_stale(); /* wake #1 */
 u32 t2=s_now_ms();
 forecast_query_service_at(t2);
 assert(forecast_local_valid&&forecast_resume.rtc_provisional&&forecast_panel_snapshot(t2)->state==WX_PANEL_OK);
 /* Sleep #2 without ever getting GPS, wake another 10 h later (~28 h total > 24 h):
  * must show WX_PANEL_EXPIRED from the very first frame! */
 forecast_rtc_override_sec=rtc0+28800u+72000u;
 live_info_clear_stale(); /* wake #2 */
 u32 t3=s_now_ms();
 forecast_query_service_at(t3);
 assert(!forecast_clock.valid&&!forecast_local_valid&&!forecast_resume.origin);
 assert(forecast_panel_snapshot(t3)->state==WX_PANEL_EXPIRED);

 /* 4. Cold boot directly > 24 h later shows WX_PANEL_EXPIRED from the get-go. */
 forecast_rtc_override_sec=rtc0+28800u+86401u;
 assert(forecast_load());
 u32 t4=s_now_ms();
 forecast_query_service_at(t4);
 assert(!forecast_clock.valid&&!forecast_resume.origin&&forecast_panel_snapshot(t4)->state==WX_PANEL_EXPIRED);

 /* 5. Fallback when hardware RTC was reset / unavailable: waits for 2 live GPS fixes,
  * rejects GPS rollback, honours 24h expiry, and validates offset/CRC corruption. */
 forecast_rtc_unavailable=1;
 gps.lat=10;gps.lon=0;lastfix_valid=0;
 live_info_clear_stale();assert(forecast_load());
 u32 t6=s_now_ms();
 forecast_query_service_at(t6);
 assert(!forecast_clock.valid&&forecast_resume.origin&&!forecast_resume.rtc_provisional);
 assert(forecast_panel_snapshot(t6)->state==WX_PANEL_GPS);
 raw_fix(t6+1000,UTC+10,7168);forecast_query_service_at(t6+1000);
 raw_fix(t6+2000,UTC+11,7168);forecast_query_service_at(t6+2000);
 assert(!forecast_clock.valid); /* clock rollback rejected */
 live_info_clear_stale();
 raw_fix(t6+3000,UTC+82800,7168);forecast_query_service_at(t6+3000);
 raw_fix(t6+4000,UTC+82801,7168);forecast_query_service_at(t6+4000);
 assert(forecast_local_valid&&forecast_panel_snapshot(t6+4000)->state==WX_PANEL_OK&&!forecast_panel.slot[0].valid);
 assert(forecast_load());
 raw_fix(t6+5000,UTC+86401,7168);forecast_query_service_at(t6+5000);
 raw_fix(t6+6000,UTC+86402,7168);forecast_query_service_at(t6+6000);
 assert(!forecast_clock.valid&&forecast_panel_snapshot(t6+6000)->state==WX_PANEL_EXPIRED);

 /* 6. Provisional RTC clock allows a fresh Link C:T sync even if RTC drifted ahead. */
 forecast_rtc_unavailable=0;
 forecast_rtc_override_sec=rtc0+28800u;
 u32 t5=s_now_ms();
 raw_fix(t5,UTC+28621,7168);assert(command('T',UTC+28621,0,0));
 forecast_rtc_override_sec=rtc0+28800u+600u; /* RTC +10 min ahead of checkpoint */
 assert(forecast_load()&&forecast_resume.rtc_provisional);
 raw_fix(s_now_ms(),UTC+28621+120,7168); /* real GPS is 8 min behind provisional RTC */
 assert(command('T',UTC+28621+120,0,0));
 assert(!forecast_resume.rtc_provisional&&!forecast_readonly&&forecast_clock.utc==UTC+28621+120);

 pref.date_offset_days=0;assert(forecast_load()&&!forecast_resume.origin);
 pref.date_offset_days=7168;
 FILE*f=fopen(WX_CLOCK_PATH,"r+b");assert(f);fputc('X',f);fclose(f);
 assert(forecast_load()&&!forecast_resume.origin&&forecast_live.count==2);
 assert(command('x',0,0,0)&&!state_marker(WX_CLOCK_PATH));
 forecast_rtc_override=0;forecast_rtc_unavailable=0;lastfix_valid=0;
 puts("Forecast restore: instant RTC+lastfix boot, live GPS transition, 24h expiry, Fast wake, rollback and checksum PASS");
}
int main(void){
 route_shadow_tests();query_clock_tests();region_tests();hw_bluetooth_enabled=1;weather_preference_tests();auto_date_tests();s_unlink(WX_CACHE_PATH);s_unlink(WX_CACHE_TMP);assert(forecast_load());assert(!command('P',2,0,0));assert(!command('P',1,0,0));assert(!command('b',1,108,0));assert(!command('T',UTC,0,0));
 raw_fix(s_now_ms(),UTC,7168);assert(!command('T',UTC+3600,0,0));assert(command('T',UTC,0,0));u32 n=snapshot(1,UTC,1);stage(1,n);assert(command('e',1,0,0));assert(forecast_live.count==1);assert(command('i',wfc_get32(wire+12),n,0));assert(!command('i',wfc_get32(wire+12)^1,n,0));
 /* New inventory abandons incomplete staging but preserves committed cache. */
 assert(command('b',101,n,0));char part[81];b64(wire,60,part);assert(command('d',101,0,part));
 u32 checksum=wfc_get32(wire+12);assert(command('i',checksum,n,0));assert(!forecast_rx.batch&&forecast_live.count==1);
 assert(!command('d',101,1,part));assert(!command('e',101,0,0));assert(forecast_live.count==1);
 /* A stale commit cannot destroy a new batch. */
 assert(command('b',102,n,0));assert(!command('e',101,0,0));assert(forecast_rx.batch==102);
 assert(command('i',checksum,n,0));
 /* Verify persisted bytes, then cold reload; no implicit trusted clock. */
 FILE*f=fopen(WX_CACHE_PATH,"rb");assert(f);u8 persisted[WX_SNAPSHOT_MAX];assert(fread(persisted,1,sizeof(persisted),f)==n);assert(!fclose(f));assert(!memcmp(persisted,wire,n));assert(forecast_load());assert(command('i',wfc_get32(wire+12),n,0));assert(!command('b',2,n,0));assert(!command('T',UTC,0,0));raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 /* Reject habitual, older, and corrupt records without changing disk/live. */
 n=snapshot(2,UTC,2);stage(2,n);assert(!command('e',2,0,0));n=snapshot(1,UTC-3600,1);stage(3,n);assert(!command('e',3,0,0));n=snapshot(2,UTC,1);wire[30]^=1;stage(4,n);assert(!command('e',4,0,0));assert(forecast_live.count==1);
 /* Simulate write failure (tmp path is a directory); must NACK and preserve. */
 assert(!mkdir(WX_CACHE_TMP,0700));n=snapshot(2,UTC,1);stage(5,n);assert(!command('e',5,0,0));assert(forecast_live.count==1);assert(!rmdir(WX_CACHE_TMP));assert(command('i',wfc_get32(persisted+12),108,0));
 /* Successful merge + inventory order, reset without losing data. */
 stage(6,n);assert(command('e',6,0,0));assert(forecast_live.count==2);u32 full=wfc3_encode(&forecast_live,wire,sizeof(wire));assert(full==200);assert(command('i',wfc_get32(wire+12),full,0));live_info_clear_stale();assert(!command('b',7,108,0));assert(forecast_live.count==2);assert(!command('T',UTC,0,0));raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 /* Explicit replacement is atomic, and cannot be switched to merge mid-batch. */
 n=snapshot(3,UTC,1);stage_mode('r',8,n);assert(!command('b',8,n,0));assert(forecast_live.count==2);
 assert(!mkdir(WX_CACHE_TMP,0700));assert(!command('e',8,0,0));assert(forecast_live.count==2);assert(!rmdir(WX_CACHE_TMP));
 n=snapshot(1,UTC-3600,1);stage_mode('r',9,n);assert(!command('e',9,0,0));assert(forecast_live.count==2);
 n=snapshot(3,UTC,2);stage_mode('r',10,n);assert(!command('e',10,0,0));assert(forecast_live.count==2);
 input.count=0;n=wfc3_encode(&input,wire,sizeof(wire));stage_mode('r',11,n);assert(!command('e',11,0,0));assert(forecast_live.count==2);
 n=snapshot(3,UTC,1);stage_mode('r',12,n);assert(command('e',12,0,0));assert(forecast_live.count==3); /* H2 capacity replacement preserves valid unrelated rows below cap. */
 stage_mode('u',120,n);assert(command('e',120,0,0));assert(forecast_live.count==1);assert(command('i',wfc_get32(wire+12),n,0));
 assert(forecast_load());assert(forecast_live.count==1);assert(command('i',wfc_get32(wire+12),n,0));raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));
 /* Fill capacity, prove append fails and explicit replacement succeeds. */
 n=snapshot(3,UTC,1);for(u32 i=1;i<16;i++){memcpy(input.records[i],input.records[0],WX_RECORD);wfc_put32(input.records[i],i+3);wfc_put32(input.records[i]+4,i+3);}input.count=16;n=wfc3_encode(&input,wire,sizeof(wire));stage_mode('r',13,n);assert(command('e',13,0,0));assert(forecast_live.count==16);
 n=snapshot(99,UTC,1);stage(14,n);assert(!command('e',14,0,0));assert(forecast_live.count==16);stage_mode('r',15,n);assert(command('e',15,0,0));assert(forecast_live.count==1);assert(command('i',wfc_get32(wire+12),n,0));
 /* Link opt-out persists, gates forecast receive and clears old legacy weather in RAM. */
 assert(!pref.weather_off);lw_apply(0,10,60,"Clear",s_now_ms());assert(lw_valid(s_now_ms()));
 assert(command('S',2,0,0));assert(pref.weather_off&&!lw_valid(s_now_ms()));assert(prefs_last_write_ok);
 pref.weather_off=0;load_prefs();assert(pref.weather_off);
 FILE*wf=fopen(BT_NAV_PATH,"wb");assert(wf);fprintf(wf,"VER=3\nSEQ=%u\nACTION=W\nA=0\nB=10\nC=60\nNAME=Clear\n",(unsigned)++seq);assert(!fclose(wf));poll_phone_destination();assert(phone_dest.valid);phone_destination_apply();assert(!lw_valid(s_now_ms())&&!lw_state.valid);
 assert(!command('P',2,0,0));assert(!command('i',wfc_get32(wire+12),n,0));
 raw_fix(s_now_ms(),UTC,7168);assert(command('T',UTC,0,0));assert(!command('b',16,108,0));
 assert(command('x',0,0,0));assert(!forecast_live.count);assert(command('S',1,0,0));assert(!pref.weather_off);
 /* Discontinuity and stale clock fail closed, then explicit durable clear. */
 pref.date_offset_days=0;assert(!command('b',7,108,0));assert(command('x',0,0,0));assert(forecast_live.count==0);assert(forecast_load());assert(forecast_live.count==0);assert(!lw_valid(s_now_ms()));
 /* Corrupt on-disk snapshot is not interpreted as confirmed empty. */
 f=fopen(WX_CACHE_PATH,"wb");assert(f);fputs("bad",f);fclose(f);assert(!forecast_load());assert(!command('i',0,16,0));assert(command('x',0,0,0));assert(forecast_load());assert(forecast_live.count==0);h2_runtime_tests();habitual_runtime_tests();resume_tests();s_unlink(WX_CACHE_PATH);s_unlink(BT_NAV_PATH);s_unlink(BT_NAV_ACK_PATH);puts("Live H2 mailbox, GPS clock, durable file, merge, failures, inventory, reset and clear PASS");return 0;
}
