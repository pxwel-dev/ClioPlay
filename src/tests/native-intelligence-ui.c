#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <stdio.h>
static const u32 UTC=1800000000u;
static void fix_at(u32 ms,u32 utc){mob_rmc_generation++;gps.fix=mob_rmc_fix=1;mob_rmc_ms=ms;mob_rmc_epoch=utc-946684800u;pref.date_offset_days=0;}
static void record(u8*r,u32 id,u32 now,u8 temp,u8 condition,u8 rain,u8 hazard){
 u8 meta[28]={0},codes[80];wfc_put32(meta,id);wfc_put32(meta+4,id);wfc_put32(meta+12,now);wfc_put32(meta+20,now-now%3600u);meta[24]=meta[25]=1;
 const u8 v[]={temp,10,20,26,rain,10,condition,hazard};u32 pos=0;
 for(u32 j=0;j<8;j++)for(u32 k=0;k<h2_count[j];k++)codes[pos++]=(j==4&&!k)?31:v[j];
 assert(pos==80&&h2_pack(r,meta,codes,pos));
}
int main(void){
 u32 now=100000u,ds;char b[193];struct WxrSummary w;
 hud_capture_clock=1;hud_capture_ms=now;pref.learn_history=1;ni_notice_pending=0;pref.weather_off=0;pref.units=1;pref.language=0;
 forecast_reset_session();fix_at(now,UTC);assert(forecast_clock_bind(UTC,now));
 forecast_store_ready=1;forecast_live.count=1;record(forecast_live.records[0],1,UTC,114,3,8,0);
 gps.lat=gps.lon=0;gps.hour=12;gps.min=30;car.tempok=0;lw_reset();forecast_query_service_at(now);
 assert(forecast_local_condition_at(now)==3);hud_clock_prepare(now);assert(hud_tween[HC_CLOCK].target.kind==4&&streq(hud_tween[HC_CLOCK].target.detail,"~7°C"));
 car.tempok=1;car.temp=8;hud_clock_prepare(now);assert(hud_tween[HC_CLOCK].target.kind==4&&streq(hud_tween[HC_CLOCK].target.detail,"8°C"));
 pref.units=2;hud_clock_prepare(now);assert(streq(hud_tween[HC_CLOCK].target.detail,"46°F"));pref.units=1;car.tempok=0;
 /* Unsupported or contradictory conditions never masquerade as fresh H2. */
 forecast_local.spread[6]=1;assert(forecast_local_condition_at(now)==-1);forecast_local.spread[6]=0;
 forecast_local.stale|=64;assert(forecast_local_condition_at(now)==-1);forecast_local.stale&=~64u;
 forecast_local.support_q8[6]=63;assert(forecast_local_condition_at(now)==-1);forecast_local.support_q8[6]=255;
 forecast_local.valid&=~1u;hud_clock_prepare(now);assert(hud_tween[HC_CLOCK].target.kind==4&&!hud_tween[HC_CLOCK].target.detail[0]);forecast_local.valid|=1u;
 pref.weather_off=1;hud_clock_prepare(now);assert(!hud_tween[HC_CLOCK].target.kind&&!hud_tween[HC_CLOCK].target.detail[0]);pref.weather_off=0;
 /* Current H2 takes precedence over previous CLP3:W condition, then legacy
  * fallback when H2 is unavailable. The previous temperature fallback stays. */
 lw_apply(1,5,60,"Cloud",now);hud_clock_prepare(now);assert(hud_tween[HC_CLOCK].target.kind==4);forecast_local.valid&=~64u;hud_clock_prepare(now);assert(hud_tween[HC_CLOCK].target.kind==2);forecast_local.valid|=64u;lw_reset();
 routeok=1;route_status=R_READY;route_head=0;route_n=3;route_result_cost=18000;trip.active=1;trip.count=1;trip.active_idx=0;
 for(int i=0;i<3;i++){route_lat[i]=0;route_lon[i]=i*100;route_seg_cost[i]=i?9000:0;}
 assert(forecast_route_state_service_at(now,32));assert(forecast_route_outlook_at(now,&w)&&w.samples==32&&w.outlook_kind==WXR_RAIN&&w.rain_support_ds==18000&&w.outlook_lon>0);
 assert(native_hud_outlook(b,sizeof(b),now)&&strstr(b,"Rain")&&!strstr(b,"Forecast sample"));
 /* Persistent slim ETA pill stays 1-row (no 2nd-line weather clutter); Weather Panel + H2 alerts carry weather. */
 struct HudCard c={0};hud_nav_text(&c,5,HUD_JOURNEY,1);assert(!c.detail[0]);
 const struct ForecastPanelSnapshot*snap=forecast_panel_snapshot(now);
 assert(snap->state==WX_PANEL_OK&&snap->cond==LW_COND_RAIN&&snap->has_route&&snap->outlook_kind==WXR_RAIN&&snap->slot[0].valid&&snap->has_dest);
 /* Proactive H2 alert formatting uses bitmap-safe ASCII punctuation (no '?' glyphs). */
 forecast_format_alert(b,sizeof(b),WXR_FOG,4800u,40u,0,0);assert(strstr(b,"Dense fog - ")&&!strchr(b,'?')&&!strstr(b,"\xc2\xb7"));
 forecast_format_alert(b,sizeof(b),WXR_RAIN,9000u,200u,0,0);assert(streq(b,"Rain ahead ~15m")&&!strchr(b,'?'));
 forecast_format_alert(b,sizeof(b),WXR_WIND,0,200u,70u,0);assert(strstr(b,"High crosswinds - ")&&!strchr(b,'?'));
 /* Multi-stop fallback: when final leg is not yet planned, Dest uses active leg target;
  * once the final leg becomes ready, panel refreshes immediately on state-key change. */
 trip.count=2;trip.active_idx=0;trip.target[0].lat=0;trip.target[0].lon=200;trip.target[1].lat=0;trip.target[1].lon=200;
 trip_legs[1].status=TLEG_CALC;
 snap=forecast_panel_snapshot(now);
 assert(snap->state==WX_PANEL_OK&&snap->has_route&&snap->has_dest&&snap->dest_cond==LW_COND_RAIN);
 trip_legs[1].status=TLEG_READY;trip_legs[1].cost_ds=6000;
 snap=forecast_panel_snapshot(now);
 assert(snap->state==WX_PANEL_OK&&snap->has_dest&&snap->dest_cond==LW_COND_RAIN);
 trip.count=1;
 /* Distant destination H2 (no local origin anchor) still renders Dest weather without expiring. */
 gps.lat=2000000;gps.lon=2000000; /* far from anchor (0,0) */
 forecast_invalidate_local();forecast_query_service_at(now);
 assert(!forecast_local_current(now));
 trip.target[0].lat=0;trip.target[0].lon=0;
 snap=forecast_panel_snapshot(now);
 assert(snap->state==WX_PANEL_OK&&snap->has_route&&snap->has_dest&&snap->dest_cond==LW_COND_RAIN&&!snap->slot[0].valid);
 gps.lat=0;gps.lon=0;forecast_invalidate_local();forecast_query_service_at(now);
 /* Proactive H2 alert fires once for approaching hazard and respects 20-min cooldown. */
 screen=SCR_MAP;freecam=0;rp_active=0;modal=MOD_NONE;ts_active=0;
 forecast_alert_service_at(now);
 assert(lw_banner_active(now)&&hud_events[HUD_EVENT_WEATHER].left==LW_BANNER_MS);
 lw_dismiss_banner();
 forecast_alert_service_at(now+1000u);
 assert(!lw_banner_active(now+1000u));
 /* Existing hazard order is WFC, not legacy LW; fresh positive only. */
 struct WxqResult q={0};q.hazard_present=q.hazard_known=4;assert(wxr_adverse_sample(&q)==WXR_ICE);q.hazard_stale=4;assert(!wxr_adverse_sample(&q));q.hazard_stale=0;q.hazard_disagree=4;assert(!wxr_adverse_sample(&q));q.hazard_present=0;q.hazard_possible=4;assert(!wxr_adverse_sample(&q));
 route_head=1;assert(!forecast_route_outlook_at(now,&w));route_head=0;traffic_route_revision++;assert(!forecast_route_outlook_at(now,&w));traffic_route_revision--;
 route_result_cost++;assert(!forecast_route_outlook_at(now,&w));route_result_cost--;trip_draft_valid=1;assert(!forecast_route_outlook_at(now,&w));trip_draft_valid=0;trip.paused=1;assert(!forecast_route_outlook_at(now,&w));trip.paused=0;
 pref.weather_off=1;assert(!native_hud_outlook(b,sizeof(b),now));pref.weather_off=0;
 assert(!forecast_route_outlook_at(now+3000,&w));fix_at(now+60000,UTC+60);assert(!forecast_route_outlook_at(now+60000,&w));
 /* Dry supported samples yield coverage, never a clear/safe guarantee. */
 record(forecast_live.records[0],1,UTC,114,0,0,0);forecast_invalidate_route();assert(forecast_route_state_service_at(now+60000,32));assert(!native_hud_outlook(b,sizeof(b),now+60000));
 u8 inventory[12];forecast_inventory_summary(inventory,now+60000);assert(inventory[0]==1&&inventory[1]==3&&(inventory[2]&7)==7&&inventory[3]==1&&inventory[5]==1&&inventory[7]==100&&inventory[8]==1);
 hw_bluetooth_enabled=1;hud_capture_ms=now+60000;assert(qr_sync_build()>0);FILE*qf=fopen(CLIO_HOST_ROOT "weather-inventory.cs1","wb");assert(qf&&fwrite(qr_sync_buf,1,qr_sync_len,qf)==(size_t)qr_sync_len&&!fclose(qf));
 /* Learning display and active duration share the actual active gate. */
 now+=60000;hud_capture_ms=now;a6_runtime.ready=1;a6_runtime.generation=route_data_generation;a6_runtime.region=atlas_route_region;a6_runtime.model.nodes[0].count=34;
 pe_runtime.valid=1;pe_runtime.graph=route_data_generation;pe_runtime.revision=traffic_route_revision;pe_runtime.session=mob_session_generation;pe_runtime.model_count=34;pe_runtime.head=0;pe_runtime.count=3;pe_runtime.nominal=18000;pe_runtime.attempt_ms=now;pe_runtime.result=(struct PeResult){18000,21600,18000,14400,0};pe_runtime.robust=25200;pe_runtime.robust_support=14400;pe_runtime.point=(struct PePoint){25200,14400,0};
 assert(route_prediction(now).personal&&route_prediction(now).regional_ds==25200);
 int personal=0;assert(route_prediction_stop_cost(0,now,&personal)==25200&&personal);
 pref.units=2;route_result_m=2500;
 rp_trip_totals_text(b,sizeof(b),&trip,now);assert(streq(b,"1.6 mi  ETA+ 42 min"));
 pref.units=1;rp_trip_totals_text(b,sizeof(b),&trip,now);assert(streq(b,"2.5 km  ETA+ 42 min"));
 struct HudBox dock={RP_MARGIN,RP_DOCK_Y,W-2*RP_MARGIN,RP_DOCK_HEIGHT,256};
 for(int n=1;n<=TRIP_MAX_TARGETS;n++){trip.count=n;struct HudBox box=rp_drawer_target_box(RP_DRAWER_TRIP,dock,now);assert(box.h<=RP_DRAWER_MAX_H);assert(box.h-RP_DRAWER_HEADER-RP_TRIP_FOOTER_H-9>=RP_DRAWER_ROW-1);}
 trip.count=2;assert(route_prediction_stop_cost(0,now,&personal)!=ROUTE_INF&&!personal);rp_trip_totals_text(b,sizeof(b),&trip,now);assert(strstr(b," ETA ")&&!strchr(b,'?')&&!strchr(b,'~'));trip.count=1;
 assert(streq(setting_value(12,b),"On"));
 /* Preview, privacy, missing support and model fault all suppress active readout. */
 trip_draft_valid=1;assert(!route_prediction(now).personal);trip_draft_valid=0;pref.learn_history=0;
 assert(streq(setting_value(12,b),"Off"));pref.learn_history=1;
 a6_store_fault=1;assert(streq(setting_value(12,b),"On"));a6_store_fault=0;
 pe_runtime.result.context=14399;assert(!route_prediction(now).personal);
 assert(streq(setting_value(12,b),"On"));pe_runtime.result.context=14400;
 /* Render the legacy trip sheet AND the real Maps > Trip drawer, including all
  * locales, both day/night and clock order choices. No buffer/UB failures. */
 copystr(trip.target[0].name,sizeof(trip.target[0].name),"Destination");screen=SCR_MAP;modal=MOD_NONE;
 for(int theme=0;theme<2;theme++){theme_resolved=theme;
  for(int l=0;l<UI_LANGUAGE_COUNT;l++){pref.language=l;
   rp_active=1;rp_mode=RP_MODE_ROUTE;rp_drawer_open=1;rp_drawer=RP_DRAWER_TRIP;rp_drawer_last=RP_DRAWER_TRIP;rp_drawer_from=256;rp_drawer_at=now-RP_DRAWER_MS;rp_drawer_rect_seen=0;rp_dock_seen=0;rp_draw_drawer(dock,now);}
  pref.language=0;forecast_query_service_at(now);
  for(int pane=0;pane<2;pane++)for(int mode=0;mode<2;mode++)for(int side=0;side<2;side++){pref.dash_card=pane;pref.gps_hud=mode;pref.top_swap=side;hud_clock_prepare(now);hud_settle_for_capture(now);dash_clock_view(dash_clock_box(),0,now,0);}
 }
 /* Blank/expired/empty/off Weather Panel states render cleanly without stale data. */
 pref.dash_card=0;pref.gps_hud=1;pref.top_swap=0;
 forecast_reset_clock();assert(forecast_panel_snapshot(now)->state==WX_PANEL_EXPIRED);
 hud_clock_prepare(now);hud_settle_for_capture(now);dash_clock_view(dash_clock_box(),0,now,0);
 forecast_live.count=0;forecast_invalidate_local();assert(forecast_panel_snapshot(now)->state==WX_PANEL_EMPTY);
 hud_clock_prepare(now);hud_settle_for_capture(now);dash_clock_view(dash_clock_box(),0,now,0);
 pref.weather_off=1;forecast_invalidate_local();assert(forecast_panel_snapshot(now)->state==WX_PANEL_OFF);
 hud_clock_prepare(now);hud_settle_for_capture(now);dash_clock_view(dash_clock_box(),0,now,0);
 puts("Native H2 icon, sensor/units, legacy fallback, forecast sample/coverage, snapshot invalidation, learning status and Maps > Trip drawer rendering PASS");return 0;
}
