/* Integrated intelligence state and persistence regression, using a synthetic
 * exact-state route and injected unique directed-road matches. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
static u32 epoch;
static void fix(u32 now,s32 lat,s32 lon){hud_capture_ms=now;gps.fix=1;gps.mph10=100;gps.lat=track_lat=lat;gps.lon=track_lon=lon;track_valid=1;mob_rmc(now,epoch+now/1000u,1,lat,lon,100,0);}
static void session(u32 now){
 hud_capture_clock=1;hud_capture_ms=now;screen=SCR_MAP;freecam=0;modal=MOD_NONE;sheet_page=P_CLOSED;rp_active=0;
 pref.learn_history=pref.destination_predictions=pref.diversions=1;pref.nav_autonomy=NI_INTELLIGENT;pref.nav_auto_dest=pref.nav_auto_traffic=pref.nav_auto_usual=1;
 mob_session_begin(now,1,5497000,-161000);mob_started=mob_origin_confirmed=1;mob_live.origin=(struct MobPoint){5497000,-161000};mob_live.depart=epoch;fix(now,5497000,-161000);
}
static void fixture(u32 now){
 routeok=0;atlas_ready=atlas_probe=0;atlas_route_region=0;session(now);traffic_invalidate();ni_undo.valid=0;
 ni_promote_trip();memzero(&trip,sizeof(trip));trip.active=trip.count=1;trip_target_set(&trip.target[0],"Target",5497800,-161000);
 route_status=R_READY;route_head=0;route_n=5;route_result_cost=route_result_m=0;nav_maneuver_reset();
 for(int i=0;i<5;i++){route_lat[i]=5497000+i*200;route_lon[i]=-161000;route_node[i]=i+1;route_seg_arc[i]=route_seg_phys[i]=i;route_seg_cost[i]=i==1?600:i?3000:0;route_seg_m[i]=i?222:0;route_result_cost+=route_seg_cost[i];route_result_m+=route_seg_m[i];}
 traffic_begin_idx=1;traffic_join_idx=3;traffic_offer_n=3;traffic_offer_revision=traffic_route_revision;traffic_region=atlas_route_region;ml_offer_kind=0;traffic_warn=1;traffic_saving=5400;
 traffic_path[0]=(struct TrafficPoint){5497200,-161000,2,0,0,0,0};
 traffic_path[1]=(struct TrafficPoint){5497400,-160800,99,300,10,10,257};
 traffic_path[2]=(struct TrafficPoint){5497600,-161000,4,300,11,11,257};
 assert(traffic_prepare_offer()&&traffic_offer_valid());
}
static void observe(u32 now,s32 lat,s32 lon,u32 arc,int unique){fix(now,lat,lon);direct_traversal.arc=arc;direct_traversal.last_ms=mob_rmc_ms;ni_route_match_unique=unique;ni_route_match_sample=mob_rmc_generation;}
static void branches(void){
 fixture(100000);ni_offer_set_costs(3000,1600);ni_offer_set_costs(3000,1500);assert(ni_offer_display_minutes()==2);observe(101000,5497250,-160950,10,1);assert(ni_passive_progress(101000));assert(route_node[2]==3);
 assert(ni_passive_progress(101500));assert(route_node[2]==3); /* duplicate fix */
 observe(102000,5497300,-160900,10,1);assert(ni_passive_progress(102000));
 observe(103000,5497350,-160850,10,1);assert(ni_passive_progress(103000));assert(!traffic_offer_valid()&&route_node[2]==99&&route_head==1);
 assert(!ni_offer_view_current()&&ni_passive_notice_live(103000)&&ni_passive_notice.saving==1500&&ni_passive_notice.display_minutes==2&&!ni_passive_notice_live(106000));
 fixture(200000);observe(201000,5497250,-161000,2,1);assert(ni_passive_progress(201000));
 observe(202000,5497300,-161000,2,1);assert(ni_passive_progress(202000));observe(203000,5497350,-161000,2,1);assert(!ni_passive_progress(203000));
 assert(!traffic_offer_valid()&&route_node[2]==3&&route_overlay_slot(2,0)==1);assert(!ni_offer_view_current()&&!ni_passive_notice_live(203000));
 fixture(300000);observe(301000,5497250,-160950,10,1);assert(ni_passive_progress(301000));observe(302000,5497300,-160900,10,0);assert(ni_passive_progress(302000));
 observe(303000,5497350,-160850,10,1);assert(ni_passive_progress(303000));assert(route_node[2]==3);
 observe(307000,5497350,-160850,10,0);assert(!ni_passive_progress(307000));assert(!traffic_offer_valid()&&route_node[2]==3);assert(!ni_passive_notice_live(307000));
}
/* The retired navigation strip must never be drawn below the distance. */
static unsigned passive_bar_pixels(struct HudBox b){
 unsigned n=0;for(int x=b.x+10;x<b.x+b.w-10;x++)if(fb[(b.y+b.h-4)*W+x]==C_ROUTE_DIVERSION)n++;return n;
}
static struct HudCard*passive_draw(u32 now){
 hud_capture_ms=now;hud_prepare(5,now,1);hud_settle_for_capture(now);fill(0,0,W,H,0x1234);hud_draw_guidance(now);return &hud_tween[HC_STATUS].target;
}
static void passive_pill(void){
 fixture(900000);pref.language=0;pref.units=1;pref.nav_autonomy=NI_ASSISTED;
 assert(ni_offer_view_current()&&ni_offer_view.initial_m==222&&ni_offer_view.remaining_m==222&&ni_offer_fraction_q16()==65536u);
 char text[112];hud_passive_benefit(text,sizeof(text),0);assert(streq(text,"Alternative saves ~9 min"));
 hud_passive_distance(text,sizeof(text),350);assert(streq(text,"350 m"));pref.units=2;hud_passive_distance(text,sizeof(text),350);assert(streq(text,"380 yd"));pref.units=1;
 hud_passive_distance(text,sizeof(text),0);assert(streq(text,"Now"));hud_passive_distance(text,sizeof(text),30);assert(streq(text,"30 m"));
 mapok=1;mh.flags=0;mh.minlat=mh.minlon=-90000000;mh.maxlat=mh.maxlon=90000000;
 hud_observed_route=R_READY;hud_audio.kind=hud_source.kind=hud_navigation.kind=hud_connection.kind=hud_bt_feedback.kind=HUD_NONE;
 hud_reset_animations();apply_palette(1);
 struct HudCard*c=passive_draw(900000);assert(c->traffic_serial==traffic_offer_serial&&streq(c->title,"Likely traffic ahead")&&streq(c->traffic_detail,"Alternative saves ~9 min")&&!c->traffic_hint[0]);
 assert(!passive_bar_pixels(c->box));int height=c->box.h;u32 serial=traffic_offer_serial,content_at=hud_tween[HC_STATUS].content_at;
 fix(901000,5497100,-161000);ni_offer_update_distance();assert(ni_offer_view.remaining_m==111&&ni_offer_fraction_q16()==32768u&&traffic_offer_serial==serial);
 c=passive_draw(901000);assert(!passive_bar_pixels(c->box)&&c->box.h==height);
 /* Advancing the clock alone does not consume geographical progress. */
 ni_offer_update_distance();content_at=hud_tween[HC_STATUS].content_at;hud_capture_ms=941000;hud_prepare(5,941000,1);assert(hud_tween[HC_STATUS].content_at==content_at);
 c=passive_draw(941000);assert(ni_offer_fraction_q16()==32768u&&!passive_bar_pixels(c->box));
 /* BT transport remains independent and the geographic row has no shortcut. */
 hw_bluetooth_enabled=btui.connected=1;set_band("CD");btui.playing=0;btui.pos=30;btui.dur=120;copystr(btui.title,sizeof(btui.title),"Track");
 c=passive_draw(942000);assert(hud_playback.valid&&dash_metadata()&&c->traffic_serial==serial&&!c->traffic_hint[0]);
 assert(streq(c->traffic_title[0]?c->traffic_title:c->title,"Likely traffic ahead")&&!passive_bar_pixels(c->box)&&hud_playback_fraction(942320)==16384u);
 fix(943000,5497150,-161000);ni_offer_update_distance();assert(ni_offer_view.remaining_m>=55&&ni_offer_view.remaining_m<=56&&ni_offer_view.initial_m==222);
 c=passive_draw(943000);assert(hud_playback_fraction(943320)==16384u);
 /* Both labels use the same estimate and rounding, including the reported 2:30 case. */
 char badge[112];ni_offer_set_costs(3000,1500);hud_passive_benefit(text,sizeof(text),0);diversion_saving_text(badge,sizeof(badge));
 assert(streq(text,"Alternative saves ~3 min")&&streq(badge,"Save ~3 min"));
 struct RenderMapScene before=render_map_scene();
 render_background_dirty=0;ni_offer_set_costs(3000,1600);struct RenderMapScene after=render_map_scene();assert(!render_same_scene(&before,&after)&&!render_same_comparison(&before,&after));
 assert(render_background_dirty);diversion_saving_text(badge,sizeof(badge));assert(streq(badge,"Save ~2 min"));
 /* Stay in the current minute bucket around the 2:30 boundary, then
  * transition together at +/-5 seconds. Raw costs retain full precision. */
 ni_offer_set_costs(3000,1500);assert(ni_offer_view.delta_ds==1500&&traffic_saving==1500&&ni_offer_display_minutes()==2);
 hud_passive_benefit(text,sizeof(text),0);diversion_saving_text(badge,sizeof(badge));assert(streq(text,"Alternative saves ~2 min")&&streq(badge,"Save ~2 min"));
 ni_offer_set_costs(3000,1450);assert(ni_offer_display_minutes()==3);
 ni_offer_set_costs(3000,1510);assert(ni_offer_display_minutes()==3);
 ni_offer_set_costs(3000,1550);assert(ni_offer_display_minutes()==2);
 assert(ni_rounded_minutes(300,0)==0&&ni_rounded_minutes(-300,0)==0&&ni_rounded_minutes(301,0)==1&&ni_rounded_minutes(-301,0)==-1);
 assert(ni_rounded_minutes(1500,0)==3&&ni_rounded_minutes(-1500,0)==-3&&ni_rounded_minutes(-1500,3)==-3);
 assert(ni_rounded_minutes(-1500,-2)==-2&&ni_rounded_minutes(-1550,-2)==-3&&ni_rounded_minutes(-1450,-3)==-2);
 assert(ni_rounded_minutes(0,3)==0&&ni_rounded_minutes(300,-1)==0&&ni_rounded_minutes(0x7fffffff,0)>0);
 /* Signed habitual comparisons in minutes and a neutral band. */
 ml_offer_kind=1;ni_offer_set_costs(2000,2400);hud_passive_benefit(text,sizeof(text),0);assert(streq(text,"~1 min longer")&&!traffic_saving);diversion_saving_text(badge,sizeof(badge));assert(streq(badge,text));
 before=render_map_scene();render_background_dirty=0;ni_offer_set_costs(2000,2450);after=render_map_scene();assert(render_background_dirty&&!render_same_scene(&before,&after)&&!traffic_saving);
 ni_offer_set_costs(2400,2000);hud_passive_benefit(text,sizeof(text),0);assert(streq(text,"~1 min faster")&&traffic_saving==400);diversion_saving_text(badge,sizeof(badge));assert(streq(badge,"Save ~1 min"));
 ni_offer_set_costs(2000,2100);hud_passive_benefit(text,sizeof(text),0);assert(streq(text,"Similar journey time"));diversion_saving_text(badge,sizeof(badge));assert(streq(badge,text));
 c=passive_draw(944000);assert(streq(c->traffic_title[0]?c->traffic_title:c->title,"Usual route available")&&streq(c->traffic_detail,"Similar journey time"));
 /* New offer gets a new denominator; changing the route revision invalidates it. */
 fixture(950000);traffic_begin_idx=2;traffic_join_idx=4;traffic_offer_n=3;
 traffic_path[0]=(struct TrafficPoint){route_lat[2],route_lon[2],route_node[2],0,0,0,0};
 traffic_path[1]=(struct TrafficPoint){route_lat[3],route_lon[3]+200,99,300,10,10,257};
 traffic_path[2]=(struct TrafficPoint){route_lat[4],route_lon[4],route_node[4],300,11,11,257};
 assert(traffic_prepare_offer()&&ni_offer_view.initial_m==444);
 route_trim_prefix(1);fix(951000,5497300,-161000);ni_offer_update_distance();assert(ni_offer_view.initial_m==444&&ni_offer_view.remaining_m==111&&ni_offer_fraction_q16()==16384u);
 traffic_route_revision++;assert(!ni_offer_view_current()&&!traffic_offer_valid()&&!ni_offer_fraction_q16());
 /* An offer that becomes slower is removed by the existing comparison policy. */
 fixture(960000);route_seg_cost[2]=route_seg_cost[3]=100;ni_route_service(960000);assert(!traffic_offer_valid()&&!ni_offer_view_current()&&!ni_passive_notice_live(960000));
 /* Confirmed alternative at the fork: zero distance while pending, then
  * no comparison and a short, non-actionable selection notification. */
 fixture(970000);observe(971000,5497250,-160950,10,1);assert(ni_passive_progress(971000)&&ni_offer_view.remaining_m==0);
 observe(972000,5497300,-160900,10,1);assert(ni_passive_progress(972000));observe(973000,5497350,-160850,10,1);assert(ni_passive_progress(973000));
 c=passive_draw(973000);assert(!c->traffic_serial&&(c->flags&HUD_PASSIVE_NOTICE)&&streq(c->traffic_title[0]?c->traffic_title:c->title,"Alternative selected")&&streq(c->traffic_detail,"Estimated saving: ~9 min")&&!c->traffic_hint[0]);
 assert(!passive_bar_pixels(c->box));c=passive_draw(976000);assert(!ni_passive_notice_live(976000)&&!c->box.a&&!c->traffic_serial);
 fixture(980000);ml_offer_kind=1;observe(981000,5497250,-160950,10,1);assert(ni_passive_progress(981000));observe(982000,5497300,-160900,10,1);assert(ni_passive_progress(982000));observe(983000,5497350,-160850,10,1);assert(ni_passive_progress(983000));
 c=passive_draw(983000);assert((c->flags&HUD_PASSIVE_NOTICE)&&streq(c->traffic_title[0]?c->traffic_title:c->title,"Usual route selected")&&!c->traffic_detail[0]&&!c->traffic_hint[0]);
 btui.connected=0;hud_reset_animations();
}
static void trip_drawers(void){
 fixture(990000);u32 serial=traffic_offer_serial,revision=traffic_route_revision;
 /* The route drawer retains the actual stop row and pinned normal footer.
  * Opening a destination submenu must not accept or decline the offer. */
 rp_active=1;rp_mode=RP_MODE_ROUTE;rp_drawer=RP_DRAWER_TRIP;rp_drawer_open=1;rp_drawer_focus=0;
 assert(rp_key_drawer(K_ENTER,990000)&&rp_sub==RP_SUB_STOP&&rp_sub_leg==trip.active_idx);
 assert(traffic_offer_valid()&&traffic_offer_serial==serial&&traffic_route_revision==revision&&route_node[2]==3);
 rp_sub=RP_SUB_NONE;rp_sub_open=0;rp_drawer_focus=0;
 assert(rp_key_drawer(K_DOWN,990100)&&rp_drawer_focus==1);
 assert(rp_key_drawer(K_DOWN,990200)&&rp_drawer_focus==0);
 assert(traffic_offer_valid()&&route_node[2]==3);rp_close();
}
static void undo(void){
 fixture(400000);ni_offer_set_costs(3000,1600);ni_offer_set_costs(3000,1500);assert(ni_execute_route(400000));assert(route_node[2]==99&&ni_undo_live(400001)&&ni_undo.saving==1500&&ni_undo.display_minutes==2);ni_undo_route(401000);assert(route_node[2]==3&&!ni_undo.valid);
 fixture(500000);assert(ni_execute_route(500000));route_head=2;ni_undo_route(501000);assert(!ni_undo.valid&&trip.active&&trip.count==1&&trip_need_route);
 fixture(600000);assert(ni_execute_route(600000));traffic_route_revision++;ni_undo_route(601000);assert(route_node[2]==99&&!ni_undo_live(601000));
}
static void destination(void){
 clear_trip();s_unlink(TRIP_PATH);session(700000);routeok=1;mapok=0;nfaves=1;nrecents=0;
 faves[0].lat=5497800;faves[0].lon=-161000;copystr(faves[0].name,sizeof(faves[0].name),"Target");
 ni_model.dest[3]=(struct NiCalBin){60,60,mob.serial};ni_mob_evidence=(struct NiEvidence){10000,10000,200,0,10000000ull,10,8};
 mob_suggest_valid=1;mob_suggest_score=100;mob_suggest_point=(struct MobPoint){5497800,-161000};mob_suggest_serial++;mob_predict_ms=700000;
 ni_destination_service(700000);assert(!trip.active);fix(705000,5497100,-161000);mob_predict_ms=705000;ni_destination_service(705000);
 assert(ni_is_inferred()&&trip.active&&nrecents==0);routeok=0;save_trip();assert(s_open(TRIP_PATH,O_RDONLY_,0)<0);
 route_status=R_READY;ni_destination_service(705000);assert(ni_inferred_ready);
 hud_reset_animations();hud_prepare(5,705000,1);hud_settle_for_capture(705000);
 dash_sample_camera(705000,1);dashboard_paint(705000);hud_inv_note_presented(705000);
 assert(ni_action_presented==ni_action_serial&&ni_action_presented_kind==1);
 assert(ni_cancel_shortcut_ready(705000));console_key_handle(K_BACK);assert(!trip.active&&!ni_inferred&&ni_destination_cancel_session==mob_session_generation);
}
static void learning(void){
 mob_clear();session(800000);mob.serial=1;mob_live.dest=(struct MobPoint){5497800,-161000};
 ni_learning_forecast(mob_live.dest,100);ni_stage_choice(1,2);ni_stage_choice(1,2);ni_stage_road_cal(10,epoch,1000,1100,1);ni_stage_road_cal(10,epoch,1000,1100,1);ni_learning_finish();
 assert(ni_model.dest[3].evaluated==1&&ni_model.dest[3].correct==1);struct NiRoadCal*r=ni_road_find(10,ni_road_slot(epoch),0);assert(r&&r->visits==1&&r->within==1);
 struct NiEvidence e=ni_choice_evidence(1,2,mob_live.origin,mob_live.dest,epoch);assert(e.visits==1);
 ni_learning_load();assert(ni_model.dest[3].correct==1);mob.serial=2;ni_learning_forecast(mob_live.dest,100);ni_learning_automatic(mob_live.dest);ni_stage_choice(1,2);ni_learning_finish();assert(ni_model.dest[3].evaluated==1&&ni_model.guided_auto_correct==1);
 long fd=s_open(NI_MODEL,O_WRONLY_|O_TRUNC_,0600);assert(fd>=0);s_write((int)fd,"BAD",3);s_close((int)fd);ni_learning_load();assert(ni_model.dest[3].evaluated==0&&ni_model.magic==NI_MAGIC);mob_clear();assert(s_open(NI_MODEL,O_RDONLY_,0)<0);
}
int main(void){(void)load_font();epoch=mob_epoch(2026,10,19,7,30,0);mob_clear();branches();passive_pill();trip_drawers();undo();destination();learning();puts("Intelligent navigation branch adoption, undo, inferred destination and persistence passed.");return 0;}
