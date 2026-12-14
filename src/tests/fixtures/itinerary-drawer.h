/* Test entry helpers for the canonical route hub. No legacy page adapter. */
static int itinerary_drawer_visible(void){return rp_active&&rp_drawer_open&&rp_drawer==RP_DRAWER_TRIP&&!sheet_page;}
static void itinerary_open_row(int index){rp_open_itinerary(index,hud_now_ms());assert(itinerary_drawer_visible());}
static void itinerary_footer(int action){
 const struct TripState*t=trip_itinerary();itinerary_open_row(t->count);
 rp_trip_footer_focus=action;key_handle(K_ENTER);
}
static void itinerary_select_action(int action){
 assert(rp_sub_open&&rp_sub==RP_SUB_STOP);struct RpSubMenu m;rp_build_sub_menu(rp_sub,&m);
 int i=0;while(i<m.count&&m.id[i]!=action)i++;assert(i<m.count);
 while(rp_sub_focus!=i)key_handle(K_DOWN);key_handle(K_ENTER);
}
