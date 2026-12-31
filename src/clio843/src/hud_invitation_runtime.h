/* Included by hud.h after HUD_INV_* and rendered serial declarations. */
#include "nav_invitation.h"
static struct NiInviteBook hud_inv_book;
static int hud_inv_equal(const struct NiInviteKey*a,const struct NiInviteKey*b){
 if(a->kind!=b->kind)return 0;
 if(mob_dist((struct MobPoint){a->lat,a->lon},(struct MobPoint){b->lat,b->lon})>MOB_DEST_RADIUS)return 0;
 if(a->kind==HUD_INV_SUGGESTION)return 1;
 return mob_dist((struct MobPoint){a->target_lat,a->target_lon},(struct MobPoint){b->target_lat,b->target_lon})<=MOB_DEST_RADIUS;
}
static int hud_inv_key(int kind,struct NiInviteKey*k){
 *k=(struct NiInviteKey){(unsigned)kind,0,0,0,0};
 if(kind==HUD_INV_SUGGESTION&&mob_suggest_valid){k->lat=mob_suggest_point.lat;k->lon=mob_suggest_point.lon;return 1;}
 if(kind==HUD_INV_PARKING&&ml_park_valid){k->lat=ml_park_point.lat;k->lon=ml_park_point.lon;k->target_lat=ml_park_for_target.lat;k->target_lon=ml_park_for_target.lon;return 1;}
 if(kind==HUD_INV_FAVOURITE&&ni_favourite_valid){k->lat=ni_favourite_point.lat;k->lon=ni_favourite_point.lon;return 1;}
 if(kind==HUD_INV_STOP&&ml_stop_valid){k->lat=ml_stop_habit.stop.lat;k->lon=ml_stop_habit.stop.lon;k->target_lat=ml_stop_habit.dest.lat;k->target_lon=ml_stop_habit.dest.lon;return 1;}
 return 0;
}
static void hud_inv_service(u32 now){
 if(hud_inv_book.session!=mob_session_generation)ni_inv_reset(&hud_inv_book,mob_session_generation);
 ni_inv_tick(&hud_inv_book,now);
}
/* Defer the first presentation only. A review that already owns the
 * controls keeps its focus and its original on-screen deadline. */
static int hud_busy_approach(void){
 if(!gps.fix)return 0;
 if(camera_visible)return 1;
 if(!trip.active||trip.paused||route_status!=R_READY||nav_man_idx<0||nav_man_type==MAN_NONE)return 0;
 return nav_man_m<=35u+udiv32((u32)gps.mph10*4u,10u);
}
static u32 hud_inv_remaining(int kind,u32 now){
 if(kind==HUD_INV_ARRIVAL)return mob_stop_prompt_remaining(now);
 struct NiInviteKey k;
 if(!hud_inv_key(kind,&k))return 0;
 if(hud_busy_approach()&&(hud_inv_book.session!=mob_session_generation||
    ni_inv_index(&hud_inv_book,&k,hud_inv_equal)<0))return 0;
 if(hud_inv_book.session!=mob_session_generation)return NI_INV_DURATION_MS;
 return ni_inv_remaining(&hud_inv_book,&k,hud_inv_equal,now);
}
static void hud_inv_expire(int kind,u32 now){
 if(kind==HUD_INV_ARRIVAL){(void)mob_stop_choose_temp_stop(now);return;}
 struct NiInviteKey k;
 hud_inv_service(now);
 if(hud_inv_key(kind,&k))ni_inv_expire(&hud_inv_book,&k,hud_inv_equal,now);
}
static void hud_inv_extend(int kind,u32 now,u32 min_remaining_ms){
 if(kind==HUD_INV_ARRIVAL){mob_stop_prompt_extend(now,min_remaining_ms);return;}
 struct NiInviteKey k;
 hud_inv_service(now);
 if(hud_inv_key(kind,&k))ni_inv_extend(&hud_inv_book,&k,hud_inv_equal,now,min_remaining_ms);
}
static int hud_inv_timed_card(const struct HudCard*c){return c->suggestion_serial||c->parking_serial||c->stop_serial||c->favourite_serial;}
static const char*hud_inv_hint(void){return ui_tr("BACK to review");}
static void hud_inv_disarm(void){hud_suggestion_invited=hud_parking_invited=hud_stop_invited=hud_favourite_invited=0;}
/* Reviews live in Dashboard mode; Full Map shows a non-blocking heads-up pill
 * with BACK to open Dashboard while OK remains dedicated to BT playback. */
static int hud_inv_review_key(int code){
 (void)code;
 return 0;
}
/* Called on successful framebuffer presentation, never while preparing a
 * speculative overlay frame. The existing rendered serials are the proof
 * that the actionable line was actually drawn. */
static void hud_inv_note_presented(u32 now){
 ni_action_presented=ni_action_drawn;ni_action_presented_kind=ni_action_drawn_kind;
 struct NiInviteKey k;int kind=-1;
 hud_inv_service(now);
 if(hud_suggestion_invited&&hud_suggestion_invited==mob_suggest_serial)kind=HUD_INV_SUGGESTION;
 else if(hud_parking_invited&&hud_parking_invited==ml_park_serial)kind=HUD_INV_PARKING;
 else if(hud_stop_invited&&hud_stop_invited==ml_stop_serial)kind=HUD_INV_STOP;
 else if(hud_favourite_invited&&hud_favourite_invited==ni_favourite_serial)kind=HUD_INV_FAVOURITE;
 if(kind>=0&&hud_inv_key(kind,&k)&&!ni_inv_present(&hud_inv_book,&k,hud_inv_equal,now))hud_inv_disarm();
}
