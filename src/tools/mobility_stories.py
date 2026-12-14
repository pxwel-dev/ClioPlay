
"""Controlled native capture sequences for the intelligent navigation preview GIFs."""

DESTINATION_EVENTS = (
    (0, 'preview_prediction_seed();bt_control_mode=0;key_handle(K_ESC);assert(bt_control_mode);'),
    (1400, 'settle();assert(bt_control_mode&&hud_suggestion_shortcut_ready()&&streq(hud_tween[HC_STATUS].target.traffic_hint,"OK to review"));'),
    (2600, 'settle();assert(hud_suggestion_shortcut_ready());console_key_handle(K_ENTER);assert(sheet_page==P_CONFIRM&&confirm_kind==4&&sheet_focus==0);'),
    (4400, 'key_handle(K_ENTER);assert(trip.active&&streq(trip.target[0].name,"Work")&&!mob_suggest_valid);'),
)

# Controlled stationary startup; a named Recent supplies the editable draft.
# No waiting for the three-second stationary gate in the published playback.
FREQUENT_PLACE_EVENTS = (
    (0, 'preview_frequent_seed();settle();'),
    (900, 'preview_frequent_refresh();settle();assert(hud_favourite_shortcut_ready());key_handle(K_ENTER);assert(sheet_page==P_CONFIRM&&confirm_kind==5);key_handle(K_LEFT);assert(sheet_focus==0);'),
    (1600, 'preview_frequent_refresh();key_handle(K_ENTER);assert(sheet_page==P_NAME&&keyboard_origin==KBD_NAME_FREQUENT&&streq(kbd_text,"Work 2")&&!nfaves);'),
    (2600, 'preview_frequent_refresh();key_handle(K_ESC);assert(streq(kbd_text,"Work "));'),
    (3000, 'key_handle(K_ESC);assert(streq(kbd_text,"Work"));'),
    (3500, 'preview_frequent_refresh();key_handle(K_UP);for(int i=0;i<5&&pk_focus!=PK_SAVE;i++)key_handle(K_RIGHT);assert(pk_focus==PK_SAVE);'),
    (4200, 'key_handle(K_ENTER);assert(screen==SCR_MAP&&nfaves==1&&streq(faves[0].name,"Work")&&!trip.active&&streq(notice_text,ui_tr("Favourite saved")));'),
)

# Retained gallery demonstration: passive map-backed diversion.
MAP_DIVERSION_EVENTS = (
    (0, 'preview_v450_route_seed(0);settle();'),
    (1400, 'preview_v450_approach(5,10);'),
    (2600, 'preview_v450_approach(10,10);'),
    (3400, 'preview_v450_branch(1,0);'),
    (4400, 'preview_v450_branch(1,1);'),
    (5400, 'preview_v450_branch(1,2);'),
)

# v4.5.0 stories use the production renderer and actions. For passive route
# playback, the GPS/directed-road matcher observations are controlled inputs.
# Reset to the identical approach for the second outcome; never press OK.
def passive_events(kind):
    events = []
    for start, alternative in ((0, 0), (7000, 1)):
        events.append((start, f'preview_v450_route_seed({kind});settle();'))
        for i in range(1, 11):
            events.append((start + i * 250, f'preview_v450_approach({i},10);'))
        for i in range(3):
            events.append((start + 3000 + i * 1000,
                           f'preview_v450_branch({alternative},{i});'))
    return tuple(events)

V450_TRAFFIC_EVENTS = passive_events(0)
V450_USUAL_EVENTS = passive_events(1)
V450_DEST_EVENTS = (
    (0, 'preview_v450_onboarding();'),
    (2500, 'mob_rmc(hud_now_ms(),mob_epoch(2026,10,21,8,30,3),1,gps.lat,gps.lon,0,gps.course);assert(modal==MOD_INTELLIGENCE_NOTICE&&modal_choice==0);'),
    (3300, 'preview_v450_onboarding_accept();preview_v450_destination_seed();settle();'),
    (4200, 'preview_v450_destination_depart();assert(!trip.active);'),
    (5600, 'preview_v450_destination_predict();assert(ni_is_inferred()&&trip.active);'),
    (6800, 'preview_ml_finish_route();ni_destination_service(hud_now_ms());assert(ni_inferred_ready&&ni_is_inferred());settle();'),
    (9300, 'settle();assert(ni_cancel_shortcut_ready(hud_now_ms()));console_key_handle(K_BACK);assert(!trip.active&&!ni_is_inferred());'),
)
V450_STOPS_EVENTS = (
    (0, 'preview_ml_parking_pois_seed();settle();assert(hud_parking_shortcut_ready());'),
    (900, 'key_handle(K_ENTER);assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_PARKING);'),
    (2300, 'key_handle(K_BACK);assert(!rp_active&&ml_park_valid);'),
    # Simulated elapsed time, compressed to fit the publication's 15 s cap.
    (3000, 'hud_capture_ms+=6000u;'),
    (3800, 'hud_capture_ms+=6000u;'),
    (4600, 'hud_capture_ms+=6000u;'),
    (5400, 'hud_capture_ms+=7000u;assert(!hud_inv_remaining(HUD_INV_PARKING,hud_now_ms()));'),
    (6400, 'key_handle(K_ESC);assert(bt_control_mode);settle();assert(hud_stop_shortcut_ready()&&streq(hud_tween[HC_STATUS].target.traffic_hint,"OK to review"));'),
    (7400, 'console_key_handle(K_ENTER);assert(rp_active&&rp_mode==RP_MODE_SUGGEST&&rp_sug_kind==RP_SUG_STOP);'),
    (8800, 'key_handle(K_ENTER);preview_ml_finish_route();assert(!rp_active&&trip.count==2&&streq(trip.target[0].name,"Coffee Stop"));'),
    (10100, 'key_handle(K_MAP);assert(rp_active&&rp_mode==RP_MODE_ROUTE);for(int i=0;i<12&&!(rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);i++)key_handle(K_RIGHT);assert(rp_focus_zone==RP_ZONE_ACTIONS&&rp_action_focus==RP_ACT_TRIP);key_handle(K_ENTER);assert(rp_drawer_open&&rp_drawer==RP_DRAWER_TRIP);'),
    (11300, 'key_handle(K_UP);key_handle(K_ENTER);assert(rp_mode==RP_MODE_IDLE&&rp_pick_mode==RP_PICK_ADD_STOP);'),
    (12400, 'for(int i=0;i<6&&rp_drawer!=RP_DRAWER_NEARBY;i++)key_handle(K_RIGHT);assert(rp_drawer==RP_DRAWER_NEARBY&&!rp_nearby_in_list);'),
    (13300, 'key_handle(K_ENTER);assert(rp_drawer==RP_DRAWER_NEARBY&&rp_nearby_in_list&&nearby_category==NEARBY_CAT_FUEL&&nearby_count>0);'),
)
