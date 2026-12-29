
"""Controlled native capture sequences for the intelligent navigation preview GIFs."""

DESTINATION_EVENTS = (
    (0, 'preview_prediction_seed();dash_expanded=0;'),
    (1400, 'settle();assert(hud_suggestion_shortcut_ready()&&streq(hud_tween[HC_STATUS].target.traffic_hint,"OK to review"));'),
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
