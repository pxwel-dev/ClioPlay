/* Animated map-based menu sheet. All mutations use the canonical persisted
 * trip, saved-place, coordinate and Bluetooth models below. */
enum {P_CLOSED,P_HOME,P_SETTINGS,P_PLACES,P_NEARBY,P_NEARBY_LIST,P_PLACE,
 P_NAME,P_COORD,P_REVIEW,P_LANG,P_PHONE,P_PHONE_ACTIONS,P_PAIR,P_CONFIRM,P_SOURCE,P_SET_DISPLAY,P_SET_HUD,P_SET_NAV,P_SET_HISTORY,P_SET_SYSTEM,P_LAYOUT,P_SET_COLOURS,P_SET_THEMES,P_SET_MAP,P_GUIDANCE,P_SET_BRIGHT,P_SET_AUTO_THEME,P_SET_ROUTE_OPTS,P_SET_WIDGETS,
 P_TELEPHONE,P_DIRECTORY,P_CALL_LOG,P_SPEED_DIAL,P_PHONE_ENTRY};
static int phone_page(int p){return p>=P_TELEPHONE&&p<=P_PHONE_ENTRY;}
static int phone_menu_count(int p);
enum {LG_OPEN=130,LG_SIGNS,LG_FREE,LG_DURATION,LG_ADVANCE,GLASS_LEVEL,LAYOUT_SIDE,LAYOUT_SIZE,LAYOUT_ARRIVAL,LAYOUT_MOTION,LAYOUT_RESET,BRIGHT_OPEN,AUTO_THEME_OPEN,COLOURS_OPEN,ROUTE_OPTS_OPEN,NI_OPEN,LAYOUT_WIDGETS,WIDGET_GPS,WIDGET_WEATHER,WIDGET_NAV,WIDGET_INTEL,WIDGET_TRIP,WIDGET_NEARBY,WIDGET_PHONE,LAYOUT_MEDIA};
/* Settings IDs remain stable; categories only control navigation and presentation. */
static const struct {const char*title;int count,rows[10];} settings_groups[]={
 {"Display",6,{1,AP_DAY_ROW,AP_NIGHT_ROW,BRIGHT_OPEN,AUTO_THEME_OPEN,COLOURS_OPEN}}, {"Personalisation",3,{AP_EDIT_COLOURS,MAP_OPEN,AP_SAVED_THEMES}}, {"Navigation",7,{2,4,16,22,LG_OPEN,ROUTE_OPTS_OPEN,NI_OPEN}},
 {"Intelligent Navigation",8,{12,NI_SET_MODE,13,14,NI_SET_DEST,NI_SET_TRAFFIC,NI_SET_USUAL,15}}, {"System",7,{7,5,24,25,3,DATE_OFFSET_ROW,6}},
 {"Dashboard",8,{LAYOUT_SIDE,LAYOUT_SIZE,LAYOUT_ARRIVAL,GLASS_LEVEL,LAYOUT_MOTION,LAYOUT_WIDGETS,LAYOUT_MEDIA,LAYOUT_RESET}},
 {"HUD Colours",7,{27,28,29,30,31,AP_RESET_PALETTE,AP_KEEP_COLOURS}},
 {"Saved themes",4,{AP_SLOT,AP_SLOT_SAVE,AP_SLOT_LOAD,AP_SLOT_DELETE}},
 {"Map colours",8,{MAP_STYLE,MAP_PERIOD,MAP_ELEMENT,MAP_RED,MAP_GREEN,MAP_BLUE,MAP_RESET,MAP_KEEP}},
 {"Road guidance",5,{LG_SIGNS,23,LG_FREE,LG_DURATION,LG_ADVANCE}},
 {"Brightness & contrast",4,{DISPLAY_DAY_BRIGHT,DISPLAY_NIGHT_BRIGHT,DISPLAY_DAY_CONTRAST,DISPLAY_NIGHT_CONTRAST}},
 {"Auto theme",4,{17,18,8,9}},
 {"Route options",3,{19,20,21}},
 {"Widgets",7,{WIDGET_GPS,WIDGET_WEATHER,WIDGET_NAV,WIDGET_INTEL,WIDGET_TRIP,WIDGET_NEARBY,WIDGET_PHONE}}
};
/* Presentation order is independent of the persistent setting IDs and
 * the page table used by nested editors. */
static const int settings_root[]={P_SET_DISPLAY,P_LAYOUT,P_SET_NAV,P_SET_SYSTEM};
enum {SETTINGS_GROUP_COUNT=sizeof(settings_root)/sizeof(settings_root[0])};
static int settings_has_bt(void){return hw_bluetooth_enabled!=0;}
static int settings_first_group(void){return settings_has_bt()?2:0;}
static int settings_root_focus(int page){
 for(int i=0;i<SETTINGS_GROUP_COUNT;i++)if(settings_root[i]==page)return settings_first_group()+i;
 return settings_first_group();
}
static int settings_group(int p){return p>=P_SET_DISPLAY&&p<=P_SET_WIDGETS?p-P_SET_DISPLAY:-1;}
static int settings_group_count(int group){
 if(group<0)return 0;
 return settings_groups[group].count-(!settings_has_bt()&&group==settings_group(P_LAYOUT));
}
static int settings_row(int page,int focus){
 int g=settings_group(page);
 if(focus<0||focus>=settings_group_count(g))return -1;
 if(page==P_SET_WIDGETS)return WIDGET_GPS+dash_order[focus]-'0';
 int row=settings_groups[g].rows[focus];
 return row==LAYOUT_MEDIA&&!settings_has_bt()?LAYOUT_RESET:row;
}
static int sheet_page,sheet_focus,sheet_old_page,sheet_old_focus,sheet_stack_page[12],sheet_stack_focus[12],sheet_depth;
static int places_tab,place_index,place_from_nearby,flow_action,language_keyboard,trip_tab_focus[3];
static int keyboard_origin,confirm_kind;
static struct SavedPlace confirm_suggestion;
static struct MobPoint confirm_frequent;
static u32 confirm_parking_serial,confirm_stop_serial;
static struct MobPoint confirm_parking_point;
static char confirm_parking_name[113];
static struct MobStopHabit confirm_stop;
/* Menu-only origin: the keyboard still uses the normal Favourite save action. */
enum {KBD_NAME_FREQUENT=3};
static u32 confirm_suggestion_serial;
static int menu_suggestion_current(void){
 struct SavedPlace p;return confirm_suggestion_serial==mob_suggest_serial&&suggested_place(&p)&&suggestion_same(&p,&confirm_suggestion);
}
static int menu_parking_current(void){
 return trip.active&&route_status==R_READY&&ml_park_valid&&confirm_parking_serial&&confirm_parking_serial==ml_park_serial;
}
static int menu_stop_current(void){
 return trip.active&&trip.count==1&&route_status==R_READY&&ml_stop_valid&&confirm_stop_serial&&confirm_stop_serial==ml_stop_serial;
}
static char phone_addr[18];
static int places_picker,review_from_place,source_action;
static struct CoordinateDraft coord_before_edit;
static char context_name[161];
enum {MENU_FOCUS_MS=125};
static int menu_focus_from,menu_focus_live;
/* Q8 list positions. Inputs act immediately, and another detent samples
 * the current position rather than waiting for an animation to finish. */
static int focus_start(int pose,int old,int target){
 if(iabs32(target-old)>1)return target*256;
 int d=pose-target*256;
 return target*256+(d< -512?-512:d>512?512:d);
}
static int focus_light(int pose,int index){
 int d=iabs32(pose-index*256);
 return d>=256?0:16-(d+8)/16;
}
static int menu_pending;
static u32 menu_at,focus_at,bottom_at,menu_presented_at,menu_interaction_at;
static u32 menu_paint_at;
static int sheet_old_tab,menu_pair_waited,menu_pair_before,menu_pair_connected;
static u32 menu_pair_link_seen;
static char menu_pair_name[33];
static int menu_screen(int p){return p==P_CLOSED?SCR_MAP:p==P_HOME?SCR_MENU:(p==P_SETTINGS||phone_page(p)||settings_group(p)>=0)||(p==P_LANG&&!language_keyboard)?SCR_SET:p==P_PHONE||p==P_PHONE_ACTIONS||p==P_PAIR?SCR_BT:p==P_NAME||p==P_LANG?SCR_KEY:p==P_COORD||p==P_REVIEW?SCR_COORDINATES:SCR_SHEET;}
static int bottom_from=256,bottom_to=256;
/* Only the actual typing grid can borrow the lower HUD area.  The language
 * picker, including the picker opened from the keyboard, is an ordinary
 * compact sheet and must leave both persistent HUD pill rows unobstructed. */
static int compact_page(int p){return p!=P_NAME;}
static int bottom_pose(u32 now){int q=frame_ease(now-bottom_at,320);return q==256?bottom_to:q?hud_lerp(bottom_from,bottom_to,q):bottom_from;}
static struct HudBox sheet_from_box,sheet_to_box;

enum {MENU_TOP=44,MENU_PILL_GAP=8,MENU_MIN_BODY=76};

static int menu_top(struct HudBox status,struct HudBox clock){
 (void)status;(void)clock;return DASH_MARGIN+DASH_TOP_H+DASH_GAP;
}
static int menu_bottom(int p){return (compact_page(p)?HUD_BOTTOM_Y:H)-MENU_PILL_GAP;}
static int menu_fit_top(int p,int top){
 int limit=menu_bottom(p)-MENU_MIN_BODY;
 return top<limit?top:limit;
}
/* The renderer and the size calculation share the same header, gutter
 * and row pitch. Round the viewport down to whole rows between the pills. */
static int phone_top(int page,int count,int room){
 if(!count)return 29;
 if(page==P_PHONE_ENTRY)return room>=103?70:43;
 if(page==P_SPEED_DIAL&&room>=81)return 48;
 return 29;
}
static int phone_pitch(int page){return page==P_TELEPHONE?22:26;}
static int phone_height(int page,int room){
 int count=phone_menu_count(page);
 if(!count)return MENU_MIN_BODY;
 if(count>6)count=6;
 int top=phone_top(page,count,room),pitch=phone_pitch(page);
 while(count>1&&top+7+count*pitch>room)count--;
 return top+7+count*pitch;
}
static int menu_text_width(int page,int original);
static u32 menu_width_at;
static int menu_width_from;
static struct HudBox menu_geometry(int p,int top,int cached_width){
 int bottom=menu_bottom(p),w=280,h=154;
 top=menu_fit_top(p,top);
 if(p==P_PLACES||p==P_NEARBY||p==P_NEARBY_LIST){w=456;h=220;}
 if(phone_page(p)){
  w=!phone_menu_count(p)?280:p==P_PHONE_ENTRY?308:p==P_TELEPHONE?344:360;
  h=phone_height(p,bottom-top);
 }
 if(p==P_PHONE){w=372;h=210;}
 if(p==P_SETTINGS){int rows=SETTINGS_GROUP_COUNT+settings_first_group(),pitch=settings_has_bt()?18:22;w=372;h=38+rows*pitch;}
 int group=settings_group(p);if(group>=0){w=372;h=38+settings_group_count(group)*(p==P_SET_COLOURS?25:26);}
 if(p==P_NAME){w=456;h=220;}
 if(p==P_COORD){w=432;h=220;}
 if(p==P_REVIEW){w=416;h=220;}
 if(p==P_LANG){w=364;h=220;}
 if(p==P_PLACE){w=356;h=p==P_PLACE?174:154;}
 if(p==P_PHONE_ACTIONS){int idx=-1;for(int i=0;i<nbtdev;i++)if(streq(btdev[i].addr,phone_addr)){idx=i;break;}if(idx>=0&&btdev[idx].connected){w=384;h=166;}else{w=324;h=136;}}
 if(p==P_PAIR){w=384;h=166;}
 if(p==P_CONFIRM){w=280;h=92;
  if(confirm_kind==4&&width(place_display_name(confirm_suggestion.name),0)>252){w=356;h=106;}
  if(confirm_kind==6||confirm_kind==7){w=312;h=96;}
 }
 if(p==P_SOURCE){w=356;h=174;}
 {
  if(p==P_COORD||p==P_REVIEW||p==P_NAME||p==P_PLACES||p==P_NEARBY||p==P_NEARBY_LIST)w=W-12;
  if(p==P_SET_MAP||p==P_SET_COLOURS)w=418;
  if(p==P_CONFIRM)h=118;
 }
 w=cached_width?cached_width:menu_text_width(p,w);
 if(h>bottom-top)h=bottom-top;
 int y=p==P_CONFIRM?MENU_TOP+(bottom-MENU_TOP-h)/2:top+(bottom-top-h)/2;
 if(y<top)y=top;
 return (struct HudBox){(W-w)/2,y,w,h,p?256:0};
}
static struct HudBox menu_box_at_top(int p,int top){return menu_geometry(p,top,0);}
static struct HudBox menu_box(int p){
 return menu_box_at_top(p,menu_top(hud_tween[HC_STATUS].target.box,hud_tween[HC_CLOCK].target.box));
}
static struct HudBox menu_pose(u32 now){
 /* The sheet follows the pill's actual frame, including prepared frames.
  * Geometry never resets the independent page/content transition. */
 int top=menu_top(hud_status_pose(now),hud_pose(&hud_tween[HC_CLOCK],now));
 struct HudBox to=sheet_page?menu_geometry(sheet_page,top,sheet_to_box.w):sheet_to_box;
 struct HudBox b=popup_lerp_box(sheet_from_box,to,frame_ease(now-menu_at,320));
 if(sheet_page&&menu_width_at!=menu_at){
  b.w=hud_lerp(menu_width_from,to.w,frame_ease(now-menu_width_at,320));b.x=(W-b.w)/2;
 }
 top=menu_fit_top(sheet_page,top);
 if(b.a&&b.y<top){
  b.h-=top-b.y;b.y=top;
  if(b.h<=0)b.a=0;
 }
 return b;
}
static void menu_change(int next,int selected,u32 now){
 menu_focus_live=0;
 sheet_from_box=menu_pose(now);sheet_old_page=sheet_page;sheet_old_focus=sheet_focus;sheet_old_tab=places_tab;
 bottom_from=bottom_pose(now);bottom_to=compact_page(next)?256:0;bottom_at=now;
 if(sheet_page==P_PLACES)trip_tab_focus[places_tab]=sheet_focus;if(sheet_page==P_NEARBY&&!places_picker)trip_tab_focus[2]=sheet_focus;
 sheet_page=next;sheet_focus=selected;sheet_to_box=menu_box(next);menu_width_at=menu_at=focus_at=menu_interaction_at=now;screen=menu_screen(next);
 if(next==P_PLACES){place_from_nearby=0;int count=places_tab?nfaves:nrecents;if(sheet_focus>=count)sheet_focus=count?count-1:0;}
 if(next==P_NEARBY_LIST){if(sheet_focus>=nearby_count)sheet_focus=nearby_count?nearby_count-1:0;}
 if(next==P_HOME||next==P_CLOSED){places_picker=review_from_place=place_from_nearby=0;flow_action=DEST_PICK_NONE;}
 if(!sheet_old_page){sheet_from_box=sheet_to_box;sheet_from_box.x+=6;sheet_from_box.y+=6;sheet_from_box.w-=12;sheet_from_box.h-=12;sheet_from_box.a=0;}
 if(!next){sheet_to_box=sheet_from_box;sheet_to_box.x+=6;sheet_to_box.y+=6;sheet_to_box.w-=12;sheet_to_box.h-=12;sheet_to_box.a=0;}
}
static void menu_push(int next,int selected,u32 now){if(sheet_depth>=12)return;sheet_stack_page[sheet_depth]=sheet_page;sheet_stack_focus[sheet_depth++]=sheet_focus;menu_change(next,selected,now);}
static void menu_back(u32 now){if(sheet_depth){sheet_depth--;menu_change(sheet_stack_page[sheet_depth],sheet_stack_focus[sheet_depth],now);}else{menu_change(P_CLOSED,0,now);if(rp_active)rp_on_sheet_closed(0,0,0,now);}}
static void menu_open_suggestion(u32 now){
 if(!suggested_place(&confirm_suggestion))return;
 confirm_suggestion_serial=mob_suggest_serial;confirm_kind=4;sheet_depth=0;menu_change(P_CONFIRM,0,now);menu_pending=1;
}
static void ml_resolve_point_name(struct MobPoint p,const char*hint,char*out,unsigned cap){
 out[0]=0;
 if(hint&&hint[0]){copystr(out,cap,hint);return;}
 u32 best=151u;const struct SavedPlace*chosen=0;
 for(int i=0;i<nfaves;i++){u32 d=mob_dist(p,(struct MobPoint){faves[i].lat,faves[i].lon});if(d<best&&faves[i].name[0]&&!fave_needs_name(faves[i].name)){best=d;chosen=&faves[i];}}
 if(!chosen)for(int i=0;i<nrecents;i++){u32 d=mob_dist(p,(struct MobPoint){recents[i].lat,recents[i].lon});if(d<best&&recents[i].name[0]&&!fave_needs_name(recents[i].name)&&!streq(recents[i].name,"PHONE DESTINATION")){best=d;chosen=&recents[i];}}
 if(chosen){copystr(out,cap,chosen->name);return;}
 (void)suggested_road_name(p,out,cap);
}
static void menu_open_parking(u32 now){
 rp_open_parking(now);
}
static void menu_open_stop(u32 now){
 rp_open_stop(now);
}
static void menu_open_frequent(u32 now){
 if(!ni_favourite_valid||!frequent_current(ni_favourite_point,now)||!mob_fave_mark(ni_favourite_point))return;
 confirm_frequent=ni_favourite_point;ni_favourite_valid=0;confirm_kind=5;sheet_depth=0;menu_change(P_CONFIRM,1,now);menu_pending=1;
}
static void frequent_startup_service(u32 now,int fresh){
 if(ni_favourite_valid&&(!frequent_current(ni_favourite_point,now)||!hud_inv_remaining(HUD_INV_FAVOURITE,now))){ni_favourite_valid=0;render_background_dirty=1;}
 if(!frequent_boot_pending)return;
 if(!ni_history_enabled()||pref.nav_autonomy==NI_MANUAL||!pref.destination_predictions||mob_session_generation!=frequent_boot_session||mob_started||now-mob_begin_ms>180000u||trip.active||trip.count){frequent_boot_pending=0;return;}
 if(!fresh){if(!mob_rmc_fix||now-mob_rmc_ms>2500u)frequent_still=0;return;}
 if(mob_rmc_speed>10){frequent_still=0;return;}
 if(!frequent_still||now-frequent_last_at>2500u||mob_dist(frequent_still_point,mob_rmc_point)>20u){frequent_still=1;frequent_still_at=now;frequent_still_point=mob_rmc_point;frequent_last_at=now;return;}
 frequent_last_at=now;
 if(now-frequent_still_at<3000u||ts_active||qr_pill_presenting()||screen!=SCR_MAP||sheet_page!=P_CLOSED||modal!=MOD_NONE||freecam||boot_fade.image||!gps.fix||mob_time(now)==MOB_UNKNOWN)return;
 struct MobPoint p;frequent_boot_pending=0;
 if(!mob_frequent_destination(mob_time(now),mob_rmc_point,&p)||!frequent_current(p,now)||mob_fave_prompted(p))return;
 ni_favourite_point=p;ni_favourite_valid=1;if(!++ni_favourite_serial)ni_favourite_serial++;render_background_dirty=1;
}
static int place_count(void){return places_tab?nfaves:nrecents;}
static int menu_count(int p){
 if(phone_page(p))return phone_menu_count(p);
 return p==P_HOME?(hw_bluetooth_enabled?3:2):p==P_SOURCE?4:p==P_SETTINGS?(SETTINGS_GROUP_COUNT+settings_first_group()):settings_group(p)>=0?settings_group_count(settings_group(p)):p==P_PLACES?place_count():p==P_NEARBY?NEARBY_CAT_COUNT:p==P_NEARBY_LIST?nearby_count:
 p==P_PLACE?((!place_from_nearby&&places_tab)?4:3):p==P_PHONE?nbtdev+1:
 p==P_PHONE_ACTIONS?2:p==P_PAIR?(menu_pair_connected?1:0):p==P_REVIEW?4:p==P_CONFIRM?2:0;
}
static int menu_focus_pose(u32 now){
 if(!menu_focus_live)return sheet_focus*256;
 return hud_lerp(menu_focus_from,sheet_focus*256,frame_ease(now-focus_at,MENU_FOCUS_MS));
}
static void selected_focus(int next,u32 now){
 if(next==sheet_focus)return;
 menu_focus_from=focus_start(menu_focus_pose(now),sheet_focus,next);
 menu_focus_live=menu_focus_from!=next*256;
 sheet_old_focus=sheet_focus;sheet_focus=next;focus_at=menu_interaction_at=now;
}
static void trip_tab_move(int delta,u32 now){
 int tab=sheet_page==P_NEARBY?2:places_tab,next=wrap_focus(tab,delta,3);
 int wanted=trip_tab_focus[next];
 /* Save the departing tab before changing the source used by Places. */
 int page=next==2?P_NEARBY:P_PLACES;
 menu_change(page,wanted,now);
 if(page==P_PLACES){places_tab=next;int count=place_count();sheet_focus=count?(wanted<count?wanted:count-1):0;}
}
static void menu_close(u32 now){coordinates_active=0;kbd_picker=0;sheet_depth=0;menu_change(P_CLOSED,0,now);}
static void start_name(int origin,u32 now){
 keyboard_origin=origin;
 if(origin==KBD_RENAME_FAVE)keyboard_open_fave_rename(place_index);
 else if(origin==KBD_NAME_FAVE){
  s32 lat=(place_from_nearby?nearby_pois[place_index].lat:(places_tab?faves[place_index].lat:recents[place_index].lat));
  s32 lon=(place_from_nearby?nearby_pois[place_index].lon:(places_tab?faves[place_index].lon:recents[place_index].lon));
  const char*name=(place_from_nearby?nearby_pois[place_index].name:(places_tab?faves[place_index].name:recents[place_index].name));
  char draft[161];copystr(draft,sizeof(draft),fave_needs_name(name)?"":name);keyboard_open_fave_name(lat,lon);copystr(kbd_text,sizeof(kbd_text),draft);
 }else coordinates_open_name();
 pk_reset();pk_prepare();menu_push(P_NAME,0,now);
}
static int menu_phone_index(void){for(int i=0;i<nbtdev;i++)if(streq(btdev[i].addr,phone_addr))return i;return -1;}
static void menu_pair(u32 now){
 if(!bt_command("PAIR")){notice_fail(ui_tr("Bluetooth unavailable"));return;}
 menu_pair_before=btui.connected;menu_pair_waited=0;menu_pair_connected=0;menu_pair_link_seen=phone_link_seen_ms;
 copystr(menu_pair_name,sizeof(menu_pair_name),btui.device);menu_push(P_PAIR,0,now);
}
/* One authoritative OK policy for all visible settings. Keep legacy IDs stable.
 * The same action drives the key handler and the contextual footer. */
enum {SET_OK_NONE,SET_OK_GUIDANCE,SET_OK_BRIGHT,SET_OK_AUTO_THEME,SET_OK_HUD_MENU,SET_OK_ROUTE_OPTS,SET_OK_SMART,SET_OK_WIDGETS,SET_OK_TOGGLE,SET_OK_NEXT,SET_OK_CLOCK,SET_OK_TIME,
 SET_OK_CONTRAST,SET_OK_SLEEP,SET_OK_DATE,SET_OK_LANGUAGE,SET_OK_COLOURS,
 SET_OK_THEMES,SET_OK_SLOT,SET_OK_SAVE,SET_OK_LOAD,SET_OK_DELETE,
 SET_OK_MAP,SET_OK_RESET,SET_OK_KEEP,SET_OK_CLEAR,SET_OK_INCREASE};
static int settings_ok_action(int row){
 switch(row){
 case LAYOUT_MEDIA:case LAYOUT_SIZE:case LAYOUT_SIDE:case LAYOUT_MOTION:case LAYOUT_ARRIVAL:return SET_OK_NEXT;
 case LAYOUT_WIDGETS:return SET_OK_WIDGETS;
 case LAYOUT_RESET:return SET_OK_CLEAR;
 case WIDGET_GPS:case WIDGET_WEATHER:case WIDGET_NAV:case WIDGET_INTEL:case WIDGET_TRIP:
 case WIDGET_NEARBY:case WIDGET_PHONE:return SET_OK_TOGGLE;
 case LG_OPEN:return SET_OK_GUIDANCE;
 case BRIGHT_OPEN:return SET_OK_BRIGHT;
 case AUTO_THEME_OPEN:return SET_OK_AUTO_THEME;
 case COLOURS_OPEN:return SET_OK_HUD_MENU;
 case ROUTE_OPTS_OPEN:return SET_OK_ROUTE_OPTS;
 case NI_OPEN:return SET_OK_SMART;
 case LG_SIGNS:case LG_FREE:case LG_DURATION:return SET_OK_TOGGLE;
 case GLASS_LEVEL:case LG_ADVANCE:return SET_OK_NEXT;
 case 3:case 6:case 10:case 11:case 12:case 13:case 14:case 17:case 18:
 case 19:case 20:case 21:case 22:case 23:case 24:case 27:
 case NI_SET_DEST:case NI_SET_TRAFFIC:case NI_SET_USUAL:return SET_OK_TOGGLE;
 case 1:case 2:case 4:case 16:case AP_DAY_ROW:case AP_NIGHT_ROW:case 28:case NI_SET_MODE:return SET_OK_NEXT;
 case 5:return SET_OK_CLOCK;
 case 7:return SET_OK_LANGUAGE;
 case 8:case 9:return SET_OK_TIME;
 case 15:return SET_OK_CLEAR;
 case 25:return SET_OK_SLEEP;
 case 29:case 30:case 31:return SET_OK_INCREASE;
 case DISPLAY_DAY_CONTRAST:case DISPLAY_NIGHT_CONTRAST:return SET_OK_CONTRAST;
 case DATE_OFFSET_ROW:return SET_OK_DATE;
 case MAP_OPEN:return SET_OK_MAP;
 case MAP_STYLE:case MAP_ELEMENT:return SET_OK_NEXT;
 case MAP_PERIOD:return SET_OK_TOGGLE;
 case MAP_RED:case MAP_GREEN:case MAP_BLUE:return SET_OK_INCREASE;
 case MAP_KEEP:return SET_OK_KEEP;
 case MAP_RESET:return SET_OK_RESET;
 case AP_EDIT_COLOURS:return SET_OK_COLOURS;
 case AP_SAVED_THEMES:return SET_OK_THEMES;
 case AP_SLOT:return SET_OK_SLOT;
 case AP_SLOT_SAVE:return SET_OK_SAVE;
 case AP_SLOT_LOAD:return SET_OK_LOAD;
 case AP_SLOT_DELETE:return SET_OK_DELETE;
 case AP_RESET_PALETTE:return SET_OK_RESET;
 case AP_KEEP_COLOURS:return SET_OK_KEEP;
 default:return SET_OK_NONE;
 }
}
static const char*settings_ok_hint(int row){
 switch(settings_ok_action(row)){
 case SET_OK_TOGGLE:return ui_tr("Toggle");
 case SET_OK_NEXT:return ui_tr((row==AP_DAY_ROW||row==AP_NIGHT_ROW)?"Next preset":"Next option");
 case SET_OK_CLOCK:return ui_tr("Switch mode");
 case SET_OK_TIME:return pref.auto_solar?"":ui_tr("Hours / minutes");
 case SET_OK_CONTRAST:return ui_tr("Reset");
 case SET_OK_SLEEP:return ui_tr("Next preset");
 case SET_OK_DATE:return ui_tr(pref.date_offset_days?"Clear date offset":"Fix GPS rollover");
 case SET_OK_LANGUAGE:return ui_tr("Choose language");
 case SET_OK_GUIDANCE:case SET_OK_BRIGHT:case SET_OK_AUTO_THEME:case SET_OK_HUD_MENU:case SET_OK_ROUTE_OPTS:case SET_OK_SMART:case SET_OK_WIDGETS:case SET_OK_MAP:case SET_OK_COLOURS:case SET_OK_THEMES:return ui_tr("Open");
 case SET_OK_SLOT:return ui_tr("Next option");
 case SET_OK_SAVE:return ui_tr("Save palette");
 case SET_OK_LOAD:return ui_tr("Load theme");
 case SET_OK_DELETE:case SET_OK_CLEAR:return ui_tr("Confirm");
 case SET_OK_RESET:return ui_tr("Reset this palette");
 case SET_OK_KEEP:return ui_tr("Keep colours");
 case SET_OK_INCREASE:return ui_tr("Increase");
 default:return "";
 }
}
static const char*settings_lr_hint(int row){
 switch(settings_ok_action(row)){
 case SET_OK_GUIDANCE:case SET_OK_BRIGHT:case SET_OK_AUTO_THEME:case SET_OK_HUD_MENU:case SET_OK_ROUTE_OPTS:case SET_OK_SMART:case SET_OK_WIDGETS:
 case SET_OK_COLOURS:case SET_OK_THEMES:case SET_OK_SAVE:case SET_OK_LOAD:
 case SET_OK_DELETE:case SET_OK_RESET:case SET_OK_KEEP:case SET_OK_CLEAR:return "";
 case SET_OK_DATE:return ui_tr("Adjust days");
 case SET_OK_TIME:return ui_tr(pref.auto_solar?"Set custom time":"Adjust");
 case SET_OK_NONE:return display_calibration_row(row)||row==0?ui_tr("Adjust"):"";
 default:return ui_tr("Adjust");
 }
}
static int widget_setting_card(int row){
 return (row>=WIDGET_GPS&&row<=WIDGET_PHONE)?dash_widget_ids[row-WIDGET_GPS]:-1;
}
static void setting_adjust(int code,u32 now){
 (void)now;int row=settings_row(sheet_page,sheet_focus);if(sheet_page==P_SET_MAP){
  if(row>=MAP_STYLE&&row<=MAP_BLUE)mp_adjust(row,code);
  return;
 }
 if(row>=WIDGET_GPS&&row<=WIDGET_PHONE){
  int card=widget_setting_card(row);
  if(card>=0){
   int next_off=pref.dash_widgets_off^(card==DASH_CARD_PHONE?DASH_PHONE_BITS:1<<card);
   int non_phone_mask=((1<<DASH_CARD_COUNT)-1)&~DASH_PHONE_BITS;
   if((next_off&non_phone_mask)!=non_phone_mask){
    pref.dash_widgets_off=next_off;
    prefs_mark_dirty();render_background_dirty=1;
   }
  }
  return;
 }
 if(row==GLASS_LEVEL){
  pref.glass=(pref.glass+(code==K_LEFT?3:1))%4;
  prefs_mark_dirty();render_background_dirty=1;return;
 }
 if(row>=LG_OPEN&&row<=LG_ADVANCE){
  if(row==LG_OPEN)return;
  if(row==LG_SIGNS)pref.signs_off=!pref.signs_off;
  if(row==LG_FREE)pref.passive_off=!pref.passive_off;
  if(row==LG_DURATION)pref.brief_signs=!pref.brief_signs;
  if(row==LG_ADVANCE)pref.advance=(pref.advance+(code==K_LEFT?2:1))%3;
  prefs_mark_dirty();render_background_dirty=1;return;
 }
 if(row==MAP_OPEN){
  if(gps.mph10>=50){notice_fail(ui_tr("Park to edit colours"));return;}
  appearance_begin_edit();mp_adjust(MAP_STYLE,code);appearance_commit_local(&appearance_draft);return;
 }
 if(row==DATE_OFFSET_ROW){date_offset_adjust(code);return;}if(row>=NI_SET_MODE&&row<=NI_SET_USUAL){ni_settings_adjust(row,code);return;}if(display_calibration_row(row)){display_calibration_adjust(row,code);return;}if(row==AP_SLOT){appearance_slot_move(code);return;}if(row>=0&&row<SETTING_COUNT)settings_key(row,code);
}
static int menu_itinerary_index(void){
 const struct TripState*itinerary=trip_itinerary();
 int index=itinerary->count-1;
 if(!trip_draft_valid&&itinerary->active&&place_from_nearby&&place_index>=0&&place_index<nearby_count&&nearby_scope==NEARBY_SCOPE_ROUTE){
  index=nearby_insert_index(&nearby_pois[place_index]);
 }
 return index;
}
#include "phone_menu.h"
static void menu_key(int code,u32 now){
 const struct TripState*itinerary=trip_itinerary();
 if(code==K_ROTCW||code==K_ROTCCW){
  int d=code==K_ROTCW?1:-1;
  if(sheet_page==P_NAME){pk_prepare();pk_rotate(d);return;}
  if(sheet_page==P_COORD){coordinate_move(code);return;}
  code=d>0?K_DOWN:K_UP;
 }
 if(code==K_MAP){
  int keep=sheet_page==P_CONFIRM&&(confirm_kind==4||confirm_kind==6||confirm_kind==7);
  menu_close(now);
  if(rp_active)rp_exit_to_driving(now);
  else if(!keep)recenter_map();
  return;
 }
 if(code==K_MENU){
  if(sheet_page==P_SETTINGS&&sheet_depth==0){menu_close(now);if(rp_itinerary_edit)rp_on_sheet_closed(0,0,0,now);return;}
  coordinates_active=0;kbd_picker=0;sheet_depth=0;menu_change(P_SETTINGS,0,now);return;
 }
 if(sheet_page==P_NAME){
  pk_prepare();
  if(code==K_BACK){
   if(kbd_language==13&&!pk_symbols&&pk_stage){if(pk_stage==2){pk_stage=1;pk_page=pk_syllable/pk_page_size();pk_focus=pk_syllable%pk_page_size();}else{pk_stage=pk_page=pk_focus=0;}return;}
   if(keyboard_origin==KBD_NAME_COORDINATES){coordinates_save_name();coordinates.step=COORD_LON;menu_change(P_COORD,0,now);}
   else menu_back(now);return;
  }
  if(code==K_UP||code==K_DOWN||code==K_LEFT||code==K_RIGHT){pk_move(code);return;}
  int save=code==K_ENTER&&pk_focus==PK_SAVE;
  if(code==K_ENTER)pk_press();else keyboard_handle(code);
  if(kbd_picker){language_keyboard=1;menu_push(P_LANG,kbd_pick,now);}
  else if(save&&keyboard_origin==KBD_NAME_COORDINATES&&coordinates.step==COORD_REVIEW){
   if(sheet_depth&&sheet_stack_page[sheet_depth-1]==P_REVIEW)sheet_depth--;
   review_from_place=0;menu_change(P_REVIEW,0,now);
  }
  else if(keyboard_origin==KBD_NAME_FREQUENT){if(save&&screen==SCR_SHEET)menu_close(now);}
  else if(save&&keyboard_origin!=KBD_NAME_COORDINATES&&kbd_text[0]){
   if(rp_active){menu_close(now);rp_on_sheet_closed(1,0,0,now);}
   else{sheet_depth=0;places_tab=1;place_index=fave_contains(kbd_place_lat,kbd_place_lon);menu_change(P_PLACES,place_index>=0?place_index:0,now);}
  }
  screen=menu_screen(sheet_page);return;
 }
 if(sheet_page==P_LANG){
  if(code==K_BACK){kbd_picker=0;menu_back(now);return;}
  if(code==K_ESC||code==K_SR)return;
  int delta=code==K_UP?-1:code==K_DOWN?1:0;
  if(language_keyboard){
   if(code==K_LEFT||code==K_RIGHT)delta=code==K_LEFT?-6:6;
   if(delta){kbd_pick=wrap_focus(kbd_pick,delta,UI_LANGUAGE_COUNT);selected_focus(kbd_pick,now);return;}
   keyboard_handle(code);sheet_focus=kbd_pick;
   if(!kbd_picker)menu_back(now);
  }else{
   if(delta)selected_focus(wrap_focus(sheet_focus,delta,UI_LANGUAGE_COUNT),now);
   if(code==K_ENTER){pref.language=sheet_focus;prefs_mark_dirty();menu_back(now);}
  }
  return;
 }
 if(sheet_page==P_COORD){
  if(code==K_BACK){
   if(sheet_depth&&sheet_stack_page[sheet_depth-1]==P_REVIEW){coordinates=coord_before_edit;menu_back(now);}
   else{coordinates_active=0;menu_back(now);}
   return;
  }
  screen=SCR_COORDINATES;coordinates_handle(code);
  if(screen==SCR_KEY){keyboard_origin=KBD_NAME_COORDINATES;pk_reset();pk_prepare();menu_change(P_NAME,0,now);}
  screen=menu_screen(sheet_page);return;
 }
 if(sheet_page==P_REVIEW&&code==K_BACK){
  if(review_from_place){coordinates_active=0;menu_back(now);}
  else{coordinates_open_name();keyboard_origin=KBD_NAME_COORDINATES;pk_reset();pk_prepare();menu_change(P_NAME,0,now);screen=menu_screen(sheet_page);}return;
 }
 if(sheet_page==P_SET_WIDGETS&&(code==K_ESC||code==K_SR)){
  int next=sheet_focus+(code==K_ESC?-1:1);
  if(next>=0&&next<DASH_WIDGETS){
   char id=dash_order[sheet_focus];dash_order[sheet_focus]=dash_order[next];dash_order[next]=id;
   selected_focus(next,now);prefs_mark_dirty();render_background_dirty=1;
  }
  return;
 }
 int horizontal=code==K_LEFT||code==K_RIGHT,vertical=code==K_UP||code==K_DOWN;
 int delta=code==K_LEFT||code==K_UP?-1:1;
 if((sheet_page==P_PLACES||sheet_page==P_NEARBY)&&!places_picker&&horizontal){trip_tab_move(delta,now);return;}
 if(sheet_page==P_CONFIRM&&horizontal){
  selected_focus(wrap_focus(sheet_focus,delta,2),now);return;
 }
 if(code==K_BACK){if(sheet_page==P_SOURCE&&sheet_depth==0&&rp_active){rp_open_itinerary(trip_itinerary()->active_idx,now);return;}menu_back(now);return;}
 if(phone_page(sheet_page)&&(horizontal||code==K_ENTER)){phone_menu_key(code,delta,now);return;}
 if(sheet_page==P_LAYOUT&&(horizontal||code==K_ENTER)){
  int row=settings_row(sheet_page,sheet_focus);
  if(row==LAYOUT_WIDGETS){
   if(code==K_ENTER)menu_push(P_SET_WIDGETS,0,now);
   return;
  }
  if(row==LAYOUT_RESET){
   if(code==K_ENTER){confirm_kind=10;menu_push(P_CONFIRM,1,now);}
   return;
  }
  if(row==LAYOUT_SIDE)pref.map_right=!pref.map_right;
  else if(row==LAYOUT_SIZE)pref.wide_map=!pref.wide_map;
  else if(row==LAYOUT_MEDIA)pref.dash_media_status=!pref.dash_media_status;
  else if(row==LAYOUT_ARRIVAL)pref.dash_arrival=!pref.dash_arrival;
  else if(row==GLASS_LEVEL)pref.glass=(pref.glass+(code==K_LEFT?3:1))%4;
  else if(row==LAYOUT_MOTION)pref.dash_motion=wrap_focus(pref.dash_motion,delta,3);
  prefs_mark_dirty();render_background_dirty=1;
  return;
 }
 if(settings_group(sheet_page)>=0&&horizontal){setting_adjust(code,now);return;}
 if(vertical){
  if(settings_group(sheet_page)>=0)theme_time_part=0;
  selected_focus(wrap_focus(sheet_focus,delta,menu_count(sheet_page)),now);
  return;
 }
 if(code!=K_ENTER)return;
 if(sheet_page==P_HOME){if(sheet_focus==0)rp_open_itinerary(trip_itinerary()->active_idx,now);else menu_push(hw_bluetooth_enabled&&sheet_focus==1?P_PHONE:P_SETTINGS,0,now);return;}
 if(sheet_page==P_SETTINGS){
  if(settings_has_bt()&&sheet_focus==0){menu_push(P_PHONE,0,now);return;}
  if(settings_has_bt()&&sheet_focus==1){menu_push(P_TELEPHONE,0,now);return;}
  int i=sheet_focus-settings_first_group();
  if(i>=0&&i<SETTINGS_GROUP_COUNT){theme_time_part=0;menu_push(settings_root[i],0,now);}
  return;
 }
 if(settings_group(sheet_page)>=0){
  int row=settings_row(sheet_page,sheet_focus);
  switch(settings_ok_action(row)){
  case SET_OK_GUIDANCE:menu_push(P_GUIDANCE,0,now);break;
  case SET_OK_BRIGHT:menu_push(P_SET_BRIGHT,0,now);break;
  case SET_OK_AUTO_THEME:theme_time_part=0;menu_push(P_SET_AUTO_THEME,0,now);break;
  case SET_OK_HUD_MENU:menu_push(P_SET_HUD,0,now);break;
  case SET_OK_ROUTE_OPTS:menu_push(P_SET_ROUTE_OPTS,0,now);break;
  case SET_OK_SMART:menu_push(P_SET_HISTORY,0,now);break;
  case SET_OK_WIDGETS:menu_push(P_SET_WIDGETS,0,now);break;
  case SET_OK_LANGUAGE:language_keyboard=0;menu_push(P_LANG,pref.language,now);break;
  case SET_OK_THEMES:menu_push(P_SET_THEMES,0,now);break;
  case SET_OK_SLOT:appearance_slot_move(K_RIGHT);break;
  case SET_OK_SAVE:appearance_slot_save();break;
  case SET_OK_LOAD:appearance_slot_load();break;
  case SET_OK_DELETE:
   if(gps.mph10>=50)notice_fail(ui_tr("Park to edit colours"));
   else if(ap_present(&appearance_library.slot[appearance_slot])){confirm_kind=8;menu_push(P_CONFIRM,1,now);}
   break;
  case SET_OK_MAP:
   if(gps.mph10>=50)notice_fail(ui_tr("Park to edit colours"));
   else{appearance_begin_edit();appearance_edit_role=MP_LAND;menu_push(P_SET_MAP,0,now);}
   break;
  case SET_OK_COLOURS:
   if(gps.mph10>=50)notice_fail(ui_tr("Park to edit colours"));
   else{appearance_begin_edit();menu_push(P_SET_COLOURS,0,now);}
   break;
  case SET_OK_RESET:
   if(row==MAP_RESET){mp_adjust(row,code);break;}
   if(gps.mph10>=50)notice_fail(ui_tr("Park to edit colours"));
   else{
    struct Appearance defaults={0};ap_reset(&defaults);
    for(int role=0;role<AP_ROLES;role++)appearance_draft.color[appearance_edit_mode][role]=defaults.color[appearance_edit_mode][role];
    appearance_draft.enabled=ap_active(&appearance_draft,0)||ap_active(&appearance_draft,1);
   }
   break;
  case SET_OK_KEEP:
   if(gps.mph10>=50)notice_fail(ui_tr("Park to edit colours"));
   else if(appearance_draft.revision!=appearance.revision){
    notice_fail(ui_tr("Appearance changed. Reopen to edit."));
   }else{appearance_commit_local(&appearance_draft);menu_back(now);}
   break;
  case SET_OK_CLEAR:if(history_locked){notice_fail(ui_tr("History paused"));break;}confirm_kind=2;menu_push(P_CONFIRM,1,now);break;
  case SET_OK_CLOCK:case SET_OK_TIME:case SET_OK_CONTRAST:case SET_OK_SLEEP:case SET_OK_DATE:
   setting_adjust(K_ENTER,now);break;
  case SET_OK_TOGGLE:case SET_OK_NEXT:case SET_OK_INCREASE:
   setting_adjust(K_RIGHT,now);break;
  default:break;
  }
  return;
 }
 if(sheet_page==P_SOURCE){
  flow_action=source_action;review_from_place=0;
  if(sheet_focus==3){coordinates_open(flow_action);menu_push(P_COORD,0,now);}
  else if(sheet_focus==2){places_picker=1;menu_push(P_NEARBY,0,now);}
  else{places_tab=sheet_focus;places_picker=1;menu_push(P_PLACES,0,now);}return;
 }
 if(sheet_page==P_PLACES){
  if(!place_count()||sheet_focus>=place_count())return;
  place_index=sheet_focus;place_from_nearby=0;const struct SavedPlace*point=places_tab?&faves[sheet_focus]:&recents[sheet_focus];
  copystr(context_name,sizeof(context_name),point->name);
  if(places_picker){
   coordinates_open(flow_action);coordinates.lat=point->lat;coordinates.lon=point->lon;coordinates.step=COORD_REVIEW;
   coordinate_format(coordinates.value[0],sizeof(coordinates.value[0]),point->lat);coordinate_format(coordinates.value[1],sizeof(coordinates.value[1]),point->lon);
   copystr(coordinates.name,sizeof(coordinates.name),point->name);review_from_place=1;menu_push(P_REVIEW,0,now);
  }else menu_push(P_PLACE,0,now);return;
 }
 if(sheet_page==P_NEARBY){
  nearby_scan(sheet_focus);menu_push(P_NEARBY_LIST,0,now);return;
 }
 if(sheet_page==P_NEARBY_LIST){
  if(!nearby_count||sheet_focus>=nearby_count)return;
  place_index=sheet_focus;place_from_nearby=1;const struct NearbyPoi*poi=&nearby_pois[sheet_focus];
  copystr(context_name,sizeof(context_name),poi->name);
  if(places_picker){
   coordinates_open(flow_action);coordinates.lat=poi->lat;coordinates.lon=poi->lon;coordinates.step=COORD_REVIEW;
   coordinate_format(coordinates.value[0],sizeof(coordinates.value[0]),poi->lat);coordinate_format(coordinates.value[1],sizeof(coordinates.value[1]),poi->lon);
   copystr(coordinates.name,sizeof(coordinates.name),poi->name);review_from_place=1;menu_push(P_REVIEW,0,now);
  }else menu_push(P_PLACE,0,now);return;
 }
 if(sheet_page==P_PLACE){
  int total=place_from_nearby?nearby_count:place_count();
  if(place_index<0||place_index>=total){menu_back(now);return;}
  if(sheet_focus==2){start_name((!place_from_nearby&&places_tab)?KBD_RENAME_FAVE:KBD_NAME_FAVE,now);return;}
  if(sheet_focus==3&&!place_from_nearby&&places_tab){remove_fave(place_index);menu_back(now);return;}
  struct SavedPlace point;
  if(place_from_nearby){point.lat=nearby_pois[place_index].lat;point.lon=nearby_pois[place_index].lon;copystr(point.name,sizeof(point.name),nearby_pois[place_index].name);}
  else point=places_tab?faves[place_index]:recents[place_index];
  if(sheet_focus==0){
   if(place_from_nearby)ml_record_poi_use(nearby_pois[place_index].kind,nearby_pois[place_index].lat,nearby_pois[place_index].lon,nearby_pois[place_index].name);
   trip_itinerary_new(point.name,point.lat,point.lon);
   rp_open_itinerary(0,now);
  }else if(sheet_focus==1){
   int index=trip_itinerary_add(menu_itinerary_index(),point.name,point.lat,point.lon);
   if(index>=0){
    if(place_from_nearby)ml_record_poi_use(nearby_pois[place_index].kind,point.lat,point.lon,point.name);
    rp_open_itinerary(index,now);
   }else notice_fail(ui_tr(itinerary->active?"Trip full - stop not added":"No active route"));
  }return;
 }
 if(sheet_page==P_REVIEW){
  if(sheet_focus==1){if(sheet_depth>=12)return;coord_before_edit=coordinates;coordinates.step=COORD_LAT;coordinates.focus=0;coordinates.error=0;menu_push(P_COORD,0,now);}
  else if(sheet_focus==2){review_from_place=0;coordinates_open_name();keyboard_origin=KBD_NAME_COORDINATES;pk_reset();pk_prepare();menu_change(P_NAME,0,now);}
  else if(sheet_focus==3){
   coordinates_active=0;
   if(rp_active){menu_close(now);rp_on_sheet_closed(0,0,0,now);}
   else rp_open_itinerary(0,now);
  }
  else{int action=coordinates.action,index=action==DEST_PICK_ADD_STOP?menu_itinerary_index():itinerary->count-1;
   if(place_from_nearby&&place_index>=0&&place_index<nearby_count){
    ml_record_poi_use(nearby_pois[place_index].kind,nearby_pois[place_index].lat,nearby_pois[place_index].lon,nearby_pois[place_index].name);
   }
   coordinates_submit_at(index);
   if(!coordinates_active){
    int changed=action==DEST_PICK_ADD_STOP?index:trip_itinerary()->count-1;
    if(rp_active){menu_close(now);rp_on_sheet_closed(1,action,changed,now);}
    else rp_open_itinerary(changed,now);
   }
  }return;
 }
 if(sheet_page==P_PHONE){if(sheet_focus==0)menu_pair(now);else if(sheet_focus<=nbtdev){copystr(phone_addr,sizeof(phone_addr),btdev[sheet_focus-1].addr);menu_push(P_PHONE_ACTIONS,0,now);}return;}
 if(sheet_page==P_PAIR){if(menu_pair_connected){menu_back(now);sheet_focus=bt_connected_idx()+1;}return;}
 if(sheet_page==P_PHONE_ACTIONS){
  int index=menu_phone_index();if(index<0){menu_back(now);return;}
  if(sheet_focus==0)bt_command_arg(btdev[index].connected?"DISCONNECT":"CONNECT",phone_addr);
  else {if(streq(book_peer,phone_addr)){book_peer[0]=0;directory_request(0,now);prefs_mark_dirty();}bt_forget_device(phone_addr);}
  menu_back(now);return;
 }
 if(sheet_page==P_CONFIRM){
  if(confirm_kind==10){
   if(!sheet_focus){
    dash_order_load("0123456");
    pref.map_right=pref.wide_map=pref.dash_card=pref.dash_motion=pref.dash_widgets_off=pref.dash_media_status=0;pref.dash_arrival=1;
    prefs_mark_dirty();render_background_dirty=1;notice_success(ui_tr("Layout restored"));
   }
   menu_back(now);return;
  }
  if(confirm_kind==8){if(sheet_focus==0)appearance_slot_delete(appearance_slot);menu_back(now);return;}
  if(confirm_kind==9){
   if(sheet_focus==0){
    if(history_delete_archive())notice_success(ui_tr("History cleared"));
    else notice_fail(ui_tr("Cannot delete archive"));
   }
   menu_back(now);return;
  }
  if(confirm_kind==2){
   if(sheet_focus==0&&!history_locked){
    mob_clear();traffic_invalidate();traffic_learning_reset();
    if(history_has_archive()){confirm_kind=9;menu_change(P_CONFIRM,1,now);return;}
    notice_success(ui_tr("History cleared"));
   }
   menu_back(now);return;
  }
  if(confirm_kind==7){
   if(menu_stop_current()){
    if(sheet_focus==0){
     const char*nm=confirm_stop.name[0]?confirm_stop.name:"MAP POINT";
     ml_stop_valid=0;
     if(trip_add_stop(nm,confirm_stop.stop.lat,confirm_stop.stop.lon))add_recent(nm,confirm_stop.stop.lat,confirm_stop.stop.lon);
    }else ml_decline_stop_offer();
   }
   menu_close(now);return;
  }
  if(confirm_kind==6){
   if(menu_parking_current()){
    if(sheet_focus==0){
     const char*nm=confirm_parking_name[0]?confirm_parking_name:"PARKING";
     ml_guided_target_valid=0;ml_park_valid=0;
     trip_change_destination_notice(nm,confirm_parking_point.lat,confirm_parking_point.lon,ui_tr("Usual parking selected"));
    }else ml_decline_parking_offer();
   }
   menu_close(now);return;
  }
  if(confirm_kind==5){
   struct MobPoint p=confirm_frequent;
   if(sheet_focus==0&&frequent_current(p,now)){
    struct SavedPlace draft;
    /* Defer naming until the driver agrees to edit; never save an inferred name. */
    frequent_named_place(p,&draft);
    keyboard_open_fave_name(p.lat,p.lon);copystr_limit(kbd_text,sizeof(kbd_text),draft.name,KBD_TEXT_LIMIT);
    keyboard_origin=KBD_NAME_FREQUENT;sheet_depth=0;pk_reset();pk_prepare();menu_change(P_NAME,0,now);return;
   }
   menu_close(now);return;
  }
  if(confirm_kind==4){
   if(menu_suggestion_current()){
    if(sheet_focus==0){set_destination(confirm_suggestion.name,confirm_suggestion.lat,confirm_suggestion.lon);mob_suggest_valid=0;}
    else{mob_reject_destination((struct MobPoint){confirm_suggestion.lat,confirm_suggestion.lon});mob_reject_suggestion();}
   }
   menu_close(now);return;
  }
  /* Unknown confirmation kinds must never mutate a trip. */
  menu_back(now);return;
 }
}
static void menu_tile(int x,int y,int w,int h,int chosen,int opacity){
 int old=hud_ink_alpha;hud_ink_alpha=opacity;
 round_rect(x,y,w,h,8,chosen?C_ACTIVE:C_PANEL2,chosen?15:3);
 hud_ink_alpha=old;
}
static void text_value(int x,int y,int w,const char*s,int opacity){hud_ink_alpha=opacity;box_text(x,y,w,15,0,s,C_MUTED);}
static const char*menu_title(int p){return p==P_HOME?"Menu":p==P_SETTINGS?"Settings":p==P_PLACES?"Trip":p==P_NEARBY?"Nearby":p==P_NEARBY_LIST?(nearby_category==0?"Fuel":nearby_category==1?"Parking":"Hospital"):p==P_PLACE?"Saved place":p==P_NAME?"Rename":p==P_COORD?"Coordinates":p==P_REVIEW?"Review":p==P_LANG?(language_keyboard?"Keyboard language":"Language"):p==P_CONFIRM?(confirm_kind==10?"Reset dashboard?":confirm_kind==9?"Delete archive too?":confirm_kind==8?"Delete saved theme?":confirm_kind==7?"Add usual stop?":confirm_kind==6?"Route to usual parking?":confirm_kind==5?"Add to favourites?":confirm_kind==4?"Start suggested trip?":confirm_kind==2?"Clear driving history?":"Confirm"):p==P_PHONE_ACTIONS?"Device":p==P_PAIR?"Pair new phone":p==P_SOURCE?(source_action==DEST_PICK_ADD_STOP?"Add stop":source_action==DEST_PICK_CHANGE_DEST?"Change destination":"Choose source"):"Bluetooth";}
/* Scroll by screen pixels so a one-pixel resize cannot move the list
 * by a whole row. The viewport clips rows as they enter or leave it. */
struct MenuRows {int first,end,offset,top,height,previous_top,previous_bottom;};
static int menu_list_pose(int selected){
 int delta=selected-sheet_focus;
 if(!sheet_page||!(delta==0||(sheet_page==P_PHONE&&delta==-1)))return selected*256;
 return menu_focus_pose(menu_paint_at)+delta*256;
}
static struct MenuRows menu_rows_at(int top,int height,int pitch,int count,int pose){
 if(height<0)height=0;
 int total=count*pitch,offset=((pose+256)*pitch+128)/256-height;
 if(offset>total-height)offset=total-height;
 if(offset<0)offset=0;
 int end=(offset+height+pitch-1)/pitch;
 struct MenuRows rows={offset/pitch,end<count?end:count,offset,top,height,clip_y,clip_bottom};
 if(top>clip_y)clip_y=top;
 if(top+height<clip_bottom)clip_bottom=top+height;
 return rows;
}
static struct MenuRows menu_rows(int top,int height,int pitch,int count,int selected){
 return menu_rows_at(top,height,pitch,count,menu_list_pose(selected));
}
static int menu_row_opacity(struct MenuRows rows,int y,int pitch,int opacity){
 int top=y>rows.top?y:rows.top;
 int bottom=rows.top+rows.height;
 if(y+pitch<bottom)bottom=y+pitch;
 int visible=bottom-top;
 return visible>=pitch?opacity:visible>0?(opacity*visible+pitch/2)/pitch:0;
}
static void menu_rows_end(struct MenuRows rows,int scrollbar_x,int pitch,int count,int opacity){
 hud_ink_alpha=opacity;ui_scrollbar(scrollbar_x,rows.top,rows.height,rows.offset,rows.height,count*pitch);
 clip_y=rows.previous_top;clip_bottom=rows.previous_bottom;
}
static void row_selection(struct HudBox b,int y,int index,int selected,int opacity,int height,int pitch){
 if(index!=selected)return;
 int dy=hud_lerp(0,pitch,menu_list_pose(selected)-selected*256);
 menu_tile(b.x+9,y+dy,b.w-18,height,1,opacity);
}
static void row_text(struct HudBox b,int y,int index,int selected,const char*name,const char*value,int opacity,int face,int height){
 int pitch=height+((sheet_page==P_PLACES||sheet_page==P_NEARBY_LIST||sheet_page==P_LANG||sheet_page==P_REVIEW)?1:2);
 row_selection(b,y-2,index,selected,opacity,height,pitch);
 hud_ink_alpha=opacity;
 struct RowPair pair=pair_layout_inset(b,face,name,value,0,20);
 int light=focus_light(menu_list_pose(selected),index);
 pair_draw(&pair,y-2,height,face,hud_mix16(C_WHITE,C_ACTIVE_TEXT,light),hud_mix16(C_MUTED,C_ACTIVE_TEXT,light),1,1);
}
static void trip_header(struct HudBox b,int p,int opacity){
 hud_ink_alpha=opacity;title_draw(b,"Trip");
 int w=(b.w-36)/3,total=w*3+12,x=b.x+(b.w-total)/2,tab=p==P_NEARBY?2:places_tab;
 const char*names[]={"Recents","Favourites","Nearby"};
 int old=sheet_old_page==P_NEARBY?2:sheet_old_page==P_PLACES?sheet_old_tab:tab;
 int pose=hud_lerp(focus_start(old*256,old,tab),tab*256,frame_ease(menu_paint_at-menu_at,MENU_FOCUS_MS));
 for(int i=0;i<3;i++)menu_tile(x+i*(w+6),b.y+27,w,20,0,opacity);
 menu_tile(x+(pose*(w+6)+128)/256,b.y+27,w,20,1,opacity);
 for(int i=0;i<3;i++)box_text(x+i*(w+6),b.y+27,w,20,0,ui_tr(names[i]),hud_mix16(C_MUTED,C_ACTIVE_TEXT,focus_light(pose,i)));
}

static void trip_draw_stop_indicator(int x,int cy,int step,int last,int next,int selected,int connects){
 if(connects)round_rect(x,cy+5,1,step-9,0,C_BORDER,10);
 round_rect(x-4,cy-4,9,9,last?2:4,selected?C_ACTIVE_TEXT:next?C_CYAN:C_MUTED,15);
 if(selected&&next)round_rect(x-1,cy-1,3,3,last?0:1,C_ACTIVE,15);
}

static void places_content(struct HudBox b,int selected,int opacity){
 trip_header(b,P_PLACES,opacity);int count=place_count();
 struct MenuRows rows=menu_rows(b.y+52,b.h-67,22,count,selected);
 for(int i=rows.first;i<rows.end;i++){
  int y=rows.top+i*22-rows.offset,alpha=menu_row_opacity(rows,y,22,opacity);
  if(alpha)row_text(b,y+2,i,selected,place_display_name(places_tab?faves[i].name:recents[i].name),"",alpha,1,21);
 }
 menu_rows_end(rows,b.x+b.w-6,22,count,opacity);
 if(!count)text_value(b.x+18,b.y+75,b.w-36,ui_tr(places_tab?"No favourites yet":"No recent places yet"),opacity);
}
static void nearby_content(struct HudBox b,int selected,int opacity){
 hud_ink_alpha=opacity;
 int top;
 if(places_picker){title_draw(b,"Nearby");top=b.y+34;}
 else{trip_header(b,P_NEARBY,opacity);top=b.y+54;}
 int space=b.y+b.h-10-top,step=space/NEARBY_CAT_COUNT;
 if(step<24)step=24;if(step>36)step=36;
 int start=top+(space-step*NEARBY_CAT_COUNT)/2;
 if(start<top)start=top;
 for(int i=0;i<NEARBY_CAT_COUNT;i++){
  int y=start+i*step,row_h=step-3,active=i==selected;
  row_selection(b,y,i,selected,opacity,row_h,step);
  hud_ink_alpha=opacity;
  poi_icon(nearby_kind_for_cat(i),b.x+25,y+row_h/2);
  pair_text(b,y,row_h,1,ui_tr(nearby_cat_title(i)),"",active?C_ACTIVE_TEXT:C_WHITE,active?C_ACTIVE_TEXT:C_MUTED);
 }
}
static void nearby_star_icon(int cx,int cy,u16 col){
 static const u8 m[7][7]={
  { 0, 0, 0,14, 0, 0, 0},
  { 0, 0, 7,15, 7, 0, 0},
  { 0, 7,15,15,15, 7, 0},
  {14,15,15,15,15,15,14},
  { 0, 7,15,15,15, 7, 0},
  { 0, 0, 7,15, 7, 0, 0},
  { 0, 0, 0,14, 0, 0, 0},
 };
 for(int j=0;j<7;j++)for(int i=0;i<7;i++)if(m[j][i])blend_pixel(cx+i-3,cy+j-3,col,m[j][i]);
}
static void nearby_list_content(struct HudBox b,int selected,int opacity){
 hud_ink_alpha=opacity;title_draw(b,nearby_cat_title(nearby_category));
 poi_icon(nearby_kind_for_cat(nearby_category),b.x+25,b.y+15);
 int list_top=b.y+32,list_h=b.h-40;
 struct MenuRows rows=menu_rows(list_top,list_h,22,nearby_count,selected);
 for(int i=rows.first;i<rows.end;i++){
  int y=rows.top+i*22-rows.offset,alpha=menu_row_opacity(rows,y,22,opacity);
  if(!alpha)continue;
  int active=i==selected,preferred=nearby_pois[i].preferred;
  char dist[40]="";append_nearby_route_label(dist,sizeof(dist),&nearby_pois[i]);
  row_selection(b,y,i,selected,alpha,21,22);
  hud_ink_alpha=alpha;
  int on_road=nearby_scope==NEARBY_SCOPE_ROUTE&&nearby_pois[i].off_m<=120u;
  int cy=pair_text(b,y,21,1,place_display_name(nearby_pois[i].name),dist,active?C_ACTIVE_TEXT:C_WHITE,active?C_ACTIVE_TEXT:((preferred||on_road)?C_CYAN:C_MUTED));
  if(preferred)nearby_star_icon(b.x+23,cy,active?C_ACTIVE_TEXT:C_CYAN);
 }
 menu_rows_end(rows,b.x+b.w-6,22,nearby_count,opacity);
 if(!nearby_count){
  const char*msg=nearby_status==1?"Map data missing":nearby_status==2?"Acquiring GPS":"No nearby places found";
  text_value(b.x+18,list_top+30,b.w-36,ui_tr(msg),opacity);
 }
}
static const char*entry_tail(char*out,unsigned cap,const char*text,int available){
 const char*p=text;while(*p&&width(p,1)>available)p+=utf8_span(p);copystr(out,cap,p);return out;
}
static void name_content(struct HudBox b,int opacity,u32 now){
 (void)now;pk_prepare();hud_ink_alpha=opacity;title_draw(b,menu_title(P_NAME));
 menu_tile(b.x+12,b.y+57,b.w-24,28,0,opacity);char text[193];entry_tail(text,sizeof(text),kbd_text,b.w-58);
 box_text(b.x+22,b.y+57,b.w-44,28,1,text[0]?text:ui_tr("Enter a name"),text[0]?C_WHITE:C_MUTED);
 struct Ink m=*ink_bounds(text,1);int caret=b.x+b.w/2+m.w/2+3;
 if(caret>b.x+b.w-25)caret=b.x+b.w-25;if(text[0])round_rect(caret,b.y+64,1,14,0,C_CYAN,14);
 int widths[]={112,56,28,42,28,60};int total=112+56+28+42+28+60+5*6,x=b.x+(b.w-total)/2;
 int ids[]={PK_LANGUAGE,PK_MODE,PK_PREV,-1,PK_NEXT,PK_SAVE};char pages[20]="";append_int(pages,sizeof(pages),pk_page+1);appendstr(pages,sizeof(pages)," / ");append_int(pages,sizeof(pages),pk_pages());
 const char*mode=pk_symbols?pk_native_names[kbd_language]:kbd_language==13?(pk_stage==1?"123":"音节"):kbd_language==14?(!pk_kana?"カナ":"123"):"123";
 const char*names[]={kbd_layouts[kbd_language].name,mode,"‹",pages,"›",keyboard_origin==KBD_NAME_COORDINATES?"Next":"Save"};
 int previous_x=x+112+6+56+6,counter_x=previous_x+28+6;
 struct Ink page_ink=*ink_bounds(pages,0);int counter_left=counter_x+(42-page_ink.w)/2;
 int left_arrow=previous_x+13,right_arrow=2*counter_left+page_ink.w-1-left_arrow;
 int arrow_y=body_centre(box_text_origin(b.y+28,23,0,pages),0);
 for(int i=0;i<6;i++){
  int valid=ids[i]>=0&&pk_valid(ids[i]);if(valid)menu_tile(x,b.y+28,widths[i],23,pk_focus==ids[i],opacity);hud_ink_alpha=opacity;
  u16 colour=valid?(pk_focus==ids[i]?C_ACTIVE_TEXT:C_WHITE):C_MUTED;
  if(i==2||i==4)menu_chevron(i==2?left_arrow:right_arrow,arrow_y,i==2?-1:1,colour);
  else box_text(x,b.y+28,widths[i],23,0,i==5?ui_tr(names[i]):names[i],colour);
  x+=widths[i]+6;
 }
 int count=pk_grid_rows(),height=b.h-100,step=height/count;
 int min_step=pk_ink_h[kbd_language]+8;
 if(step<min_step)step=min_step;if(step>40)step=40;
 int spare=height-count*step,start=b.y+92+(spare>0?spare/2:0),cw=(b.w-26)/pk_columns();
 struct MenuRows rows=menu_rows(start,height,step,count,pk_focus<100?pk_key_row(pk_focus):-1);
 for(int row=rows.first;row<rows.end;row++){
  int y=start+row*step-rows.offset,alpha=menu_row_opacity(rows,y,step,opacity);
  if(!alpha)continue;
  int n=pk_row_count(row),left=b.x+(b.w-n*cw+4)/2;
  for(int col=0;col<n;col++){int i=pk_row_start(row)+col,x=left+((kbd_language==12||kbd_language==17)?n-1-col:col)*cw;menu_tile(x,y,cw-4,step-4,pk_focus==i,alpha);
   char label_text[16];hud_ink_alpha=alpha;key_text(x,y,cw-4,step-4,2,pk_label(i,label_text),pk_focus==i?C_ACTIVE_TEXT:C_WHITE);
  }
 }
 menu_rows_end(rows,b.x+b.w-6,step,count,opacity);
}
static void coord_content(struct HudBox b,int opacity){
 hud_ink_alpha=opacity;title_draw(b,"Coordinates");
 int fw=(b.w-38)/2,field_y=b.y+27,field_h=32;
 for(int i=0;i<2;i++){
  int x=b.x+14+i*(fw+10),selected=i==coordinates.step;
  menu_tile(x,field_y,fw,field_h,selected,opacity);
  char title[193],value[193];
  fitted_text(title,ui_tr(i?"Longitude":"Latitude"),0,fw-16);
  fitted_text(value,coordinates.value[i][0]?coordinates.value[i]:"0.00000",1,fw-16);
  struct Ink title_ink=*ink_bounds(title,0),value_ink=*ink_bounds(value,1);
  const int gap=3;
  int top=field_y+(field_h-title_ink.h-gap-value_ink.h)/2;
  hud_ink_alpha=opacity;
  label(x+(fw-title_ink.w)/2-title_ink.l,top-title_ink.t,0,title,selected?C_ACTIVE_TEXT:C_MUTED,0);
  label(x+(fw-value_ink.w)/2-value_ink.l,top+title_ink.h+gap-value_ink.t,1,value,selected?C_ACTIVE_TEXT:C_WHITE,0);
 }
 /* Reserve a dedicated warning row ABOVE the keypad; in a compact sheet
  * putting the message at b.y+b.h used to clip it below the glass. */
 if(coordinates.error){
  hud_ink_alpha=opacity;
  box_text(b.x+14,b.y+61,b.w-28,13,0,
   ui_tr(coordinates.step==COORD_LAT?"Enter a valid latitude":"Enter a valid longitude"),C_WARN);
 }
 int start=b.y+76,step=(b.h-83)/4,cw=(b.w-28)/3;
 if(step<14)step=14;
 for(int i=0;i<COORD_KEY_COUNT;i++){
  int x,w,y=start+(i<COORD_SIGN?i/3:3)*step;
  coordinate_key_bounds(i,cw,5,&x,&w);x+=b.x+14;
  menu_tile(x,y,w,step-3,coordinates.focus==i,opacity);
  char t[2];hud_ink_alpha=opacity;
  box_text(x,y,w,step-3,1,coordinate_key_label(i,t),coordinates.focus==i?C_ACTIVE_TEXT:C_WHITE);
 }
}
static void review_content(struct HudBox b,int selected,int opacity){
 hud_ink_alpha=opacity;title_draw(b,"Review");
 const char*name=coordinates.name[0]?coordinates.name:ui_tr("Coordinates");box_text(b.x+15,b.y+29,b.w-30,18,1,name,C_CYAN);
 char pos[64]="";coordinate_format(pos,sizeof(pos),coordinates.lat);appendstr(pos,sizeof(pos),"   ");char lon[20];coordinate_format(lon,sizeof(lon),coordinates.lon);appendstr(pos,sizeof(pos),lon);text_value(b.x+15,b.y+49,b.w-30,pos,opacity);
 const char*actions[]={coordinates.action==DEST_PICK_ADD_STOP?"Add stop":coordinates.action==DEST_PICK_CHANGE_DEST?"Change destination":"Route as new","Edit coordinates","Rename","Cancel"};
 int step=(b.h-74)/4;
 for(int i=0;i<4;i++)row_text(b,b.y+70+i*step,i,selected,ui_tr(actions[i]),"",opacity,0,step-1);
}
enum {SETTINGS_FOOTER_SHIFT=0,SETTINGS_PREVIEW_MIN_H=120};
static void menu_appearance_sample(struct HudBox b,const struct Appearance *profile,int mode,int opacity){
 const u16 *c=appearance_preview_colours(profile,mode);
 int y=b.y+b.h-34-SETTINGS_FOOTER_SHIFT,x=b.x+10,w=b.w-20;
 /* Apply the sheet fade once through the ink opacity. Shape alpha tops out at 15. */
 hud_ink_alpha=opacity;
 round_rect(x,y,w,24,6,map_canvas[mode],15);
 int clock_x=x+4,clock_w=72,clock_y=y+3;
 round_rect(clock_x,clock_y,clock_w,18,4,c[AP_HUD],15);
 round_rect(clock_x,clock_y,clock_w,18,4,c[AP_BORDER],3);
 round_rect(clock_x+1,clock_y+1,clock_w-2,16,4,c[AP_HUD],15);
 box_text(clock_x,clock_y,clock_w,18,0,"13:35",c[AP_TEXT]);
 int dock_x=clock_x+clock_w+6,dock_w=w-clock_w-14;
 round_rect(dock_x,clock_y,dock_w,18,4,c[AP_MENU],15);
 int tab=dock_w/3;
 box_text(dock_x,clock_y,tab,18,0,ui_tr("Trip"),c[AP_TEXT]);
 round_rect(dock_x+9,clock_y+16,tab-18,1,0,c[AP_LINE],15);
 round_rect(dock_x+tab,clock_y+1,tab,16,4,c[AP_FOCUS],15);
 box_text(dock_x+tab,clock_y,tab,18,0,ui_tr("Options"),c[AP_FOCUS_TEXT]);
 box_text(dock_x+2*tab,clock_y,dock_w-2*tab,18,0,ui_tr("More"),c[AP_ACCENT]);
}
static int menu_options(int p,const char**options){
 int count=0;
 if(p==P_SOURCE){options[0]="Recents";options[1]="Favourites";options[2]="Nearby";options[3]="Coordinates";count=4;}
 if(p==P_HOME){options[0]="Trip";options[1]=hw_bluetooth_enabled?"Bluetooth":"Settings";
  if(hw_bluetooth_enabled)options[2]="Settings";
  count=hw_bluetooth_enabled?3:2;}
 if(p==P_PLACE){options[0]="Route as new";options[1]="Add as stop";options[2]=(!place_from_nearby&&places_tab)?"Rename":"Save favourite";options[3]="Remove favourite";count=(!place_from_nearby&&places_tab)?4:3;}
 if(p==P_PHONE_ACTIONS){int index=menu_phone_index();if(index<0)return 0;options[0]=btdev[index].connected?"Disconnect":"Connect";options[1]="Forget";count=2;}
 return count;
}
static void phone_row_text(int page,int i,char num[96],const char**name,const char**val);
#include "menu_width.h"
static void settings_content(int page,struct HudBox b,int selected,int opacity,u32 now){
 (void)now;hud_ink_alpha=opacity;int group=settings_group(page),count=menu_count(page);
 title_draw(b,group<0?"Settings":settings_groups[group].title);
 int editing=page==P_SET_COLOURS,map_edit=page==P_SET_MAP,preview=(editing||map_edit)&&b.h>=SETTINGS_PREVIEW_MIN_H;
 int pitch=group<0?(settings_has_bt()?18:22):map_edit?20:editing?25:26;
 struct MenuRows rows=menu_rows(b.y+29,b.h-(preview?(map_edit?85:68):38),pitch,count,selected);
 for(int focus=rows.first;focus<rows.end;focus++){
  int y=rows.top+focus*pitch-rows.offset,active=focus==selected;
  int alpha=menu_row_opacity(rows,y,pitch,opacity);
  if(!alpha)continue;
  int i=settings_row(page,focus),row_h=pitch-2;
  const char*name,*v="";char buf[96]={0};
  if(group<0)name=menu_group_label(focus);
  else v=menu_setting_text(i,&name,buf);
  int adjust=i!=15&&i!=MAP_KEEP&&i!=MAP_RESET;
  int left=1,right=1;
  if(display_calibration_row(i)){
   int level=display_calibration_level(i);left=level>display_calibration_min(i);right=level<100;
  }else if(i==DATE_OFFSET_ROW){left=pref.date_offset_days> -CLIO_DATE_OFFSET_LIMIT;right=pref.date_offset_days<CLIO_DATE_OFFSET_LIMIT;}
  y+=group<0?0:2;
  row_selection(b,y,focus,selected,alpha,row_h,pitch);hud_ink_alpha=alpha;
  struct RowPair p=pair_layout_inset(b,1,name,v,adjust,18);
  pair_draw(&p,y,row_h,1,active?C_ACTIVE_TEXT:C_WHITE,active?C_ACTIVE_TEXT:C_MUTED,left,right);
  /* Hours/minutes retain a focused-part underline in Custom mode; Solar displays live sun times. */
  if(active&&(i==8||i==9)&&!pref.auto_solar&&v[0]&&v[1]&&v[2]==':'&&v[3]&&v[4]){char part[3]={v[theme_time_part?3:0],v[theme_time_part?4:1],0};int x=p.vx+(theme_time_part?width("00:",1):0);
   round_rect(x,pair_origin(&p,y,row_h)+16,width(part,1),1,0,C_ACTIVE_TEXT,15);}
 }
 menu_rows_end(rows,b.x+b.w-6,pitch,count,opacity);
 if(preview&&map_edit)mp_preview(b,opacity);
 else if(preview)menu_appearance_sample(b,&appearance_draft,appearance_edit_mode,opacity);

}
#include "phone_menu_draw.h"
static void phone_content(struct HudBox b,int selected,int opacity){
 hud_ink_alpha=opacity;title_draw(b,"Bluetooth");
 menu_tile(b.x+10,b.y+31,b.w-20,24,selected==0,opacity);hud_ink_alpha=opacity;
 box_text(b.x+10,b.y+31,b.w-20,24,1,ui_tr("Pair new phone"),selected==0?C_ACTIVE_TEXT:C_CYAN);
 struct MenuRows rows=menu_rows(b.y+63,b.h-72,31,nbtdev,selected-1);
 for(int i=rows.first;i<rows.end;i++){
  int y=rows.top+i*31-rows.offset,active=i+1==selected;
  int alpha=menu_row_opacity(rows,y,31,opacity);
  if(!alpha)continue;
  row_selection(b,y,i+1,selected,alpha,29,31);hud_ink_alpha=alpha;
  box_text(b.x+34,y+1,b.w-68,15,1,bt_display_name(i),active?C_ACTIVE_TEXT:C_WHITE);
  const char*state=ui_tr(btdev[i].connected?"Connected":"Saved");
  box_text(b.x+34,y+17,b.w-68,10,0,state,active?C_ACTIVE_TEXT:C_MUTED);
 }
 menu_rows_end(rows,b.x+b.w-6,31,nbtdev,opacity);
 if(!nbtdev)text_value(b.x+16,b.y+115,b.w-32,ui_tr("No saved phones"),opacity);
}
static void menu_confirmation_detail(char detail[193]){
  if(confirm_kind==10)copystr(detail,193,ui_tr("Map left, GPS, arrival time, smooth motion"));
  else if(confirm_kind==8)appearance_slot_value(detail,appearance_slot);
  else if(confirm_kind==7)copystr(detail,193,menu_stop_current()?(confirm_stop.name[0]?place_display_name(confirm_stop.name):ui_tr("Map point")):ui_tr("Suggestion unavailable"));
  else if(confirm_kind==6)copystr(detail,193,menu_parking_current()?(confirm_parking_name[0]?place_display_name(confirm_parking_name):ui_tr("Usual parking available")):ui_tr("Suggestion unavailable"));
  else if(confirm_kind==5)copystr(detail,193,ui_tr("You come here often"));
  else if(confirm_kind==4)copystr(detail,193,menu_suggestion_current()?place_display_name(confirm_suggestion.name):ui_tr("Suggestion unavailable"));
  else if(confirm_kind==9)copystr(detail,193,ui_tr("Erase pre-update drives"));
  else if(confirm_kind==2)copystr(detail,193,ui_tr("Delete learned journeys and traffic"));
  else detail[0]=0;
}
static void menu_contents(int p,int selected,struct HudBox b,int opacity,u32 now){
 if(!p||opacity<=0)return;hud_ink_alpha=opacity;
 if(p==P_PLACES){places_content(b,selected,opacity);return;}
 if(p==P_NEARBY){nearby_content(b,selected,opacity);return;}
 if(p==P_NEARBY_LIST){nearby_list_content(b,selected,opacity);return;}
 if(p==P_NAME){name_content(b,opacity,now);return;}
 if(p==P_COORD){coord_content(b,opacity);return;}
 if(p==P_REVIEW){review_content(b,selected,opacity);return;}
 if(p==P_SETTINGS||settings_group(p)>=0){settings_content(p,b,selected,opacity,now);return;}
 if(phone_page(p)){phone_menu_draw(p,b,selected,opacity);return;}
 if(p==P_PHONE){phone_content(b,selected,opacity);return;}
 if(p==P_PAIR){
  int lw=b.w-156;
  hud_ink_alpha=opacity;
  if(menu_pair_connected){
   box_text(b.x+14,b.y+10,lw-14,22,title_face,ui_tr("Connected"),C_CYAN);
   box_text(b.x+14,b.y+38,lw-14,18,1,btui.device[0]?btui.device:ui_tr("Phone"),C_WHITE);
   box_text(b.x+14,b.y+66,lw-14,16,0,ui_tr("Scan for ClioPlay Link"),C_MUTED);
   int bx=b.x+16,by=b.y+b.h-40,bw=lw-20,bh=26;
   menu_tile(bx,by,bw,bh,1,opacity);hud_ink_alpha=opacity;
   box_text(bx,by,bw,bh,1,ui_tr("Done"),C_ACTIVE_TEXT);
  }else{
   box_text(b.x+14,b.y+10,lw-14,22,title_face,ui_tr("Pair new phone"),C_WHITE);
   text_value(b.x+14,b.y+44,lw-14,bt_status_text(),opacity);
   text_value(b.x+14,b.y+68,lw-14,ui_tr("Waiting for phone"),opacity);
   box_text(b.x+14,b.y+102,lw-14,16,0,ui_tr("Scan for ClioPlay Link"),C_CYAN);
  }
  if(qr_connect_ensure())qr_draw_matrix(&qr_connect_mat,b.x+lw+(b.w-lw)/2,b.y+b.h/2,b.h-24,opacity);
  return;
 }
 if(p==P_PHONE_ACTIONS){
  int index=menu_phone_index();if(index<0)return;
  if(btdev[index].connected){
   int lw=b.w-156;
   hud_ink_alpha=opacity;
   box_text(b.x+14,b.y+10,lw-14,22,title_face,ui_tr("Phone"),C_WHITE);
   text_value(b.x+14,b.y+36,lw-14,bt_display_name(index),opacity);
   const char*acts[2]={"Disconnect","Forget"};
   for(int i=0;i<2;i++){
    int ry=b.y+62+i*32;
    menu_tile(b.x+16,ry,lw-20,26,selected==i,opacity);hud_ink_alpha=opacity;
    box_text(b.x+16,ry,lw-20,26,1,ui_tr(acts[i]),selected==i?C_ACTIVE_TEXT:C_WHITE);
   }
   box_text(b.x+14,b.y+b.h-24,lw-14,14,0,ui_tr("Scan for ClioPlay Link"),C_MUTED);
   if(qr_connect_ensure())qr_draw_matrix(&qr_connect_mat,b.x+lw+(b.w-lw)/2,b.y+b.h/2,b.h-24,opacity);
   return;
  }
 }
 if(p==P_CONFIRM)box_text(b.x+14,b.y+4,b.w-28,22,CONFIRMATION_FACE,ui_tr(menu_title(p)),C_WHITE);
 else title_draw(b,menu_title(p));
 const char*options[6]={0};int count=menu_options(p,options);
 if(p==P_PHONE_ACTIONS){int index=menu_phone_index();if(index<0)return;text_value(b.x+18,b.y+31,b.w-36,bt_display_name(index),opacity);}
 if(p==P_CONFIRM){
  char detail[193]="";
  menu_confirmation_detail(detail);
  int detail_y=b.y+29;
  if(confirm_kind==4&&b.h>=106&&width(detail,0)>b.w-28){
   char first[193],second[193];
   if(hud_split_title(detail,0,b.w-28,first,second)){
    box_text(b.x+14,detail_y,b.w-28,14,0,first,C_MUTED);detail_y+=14;
    copystr(detail,sizeof(detail),second);
   }
  }
  box_text(b.x+14,detail_y,b.w-28,14,0,detail,C_MUTED);
  if(b.h>=92&&((confirm_kind==4&&menu_suggestion_current())||
     (confirm_kind==6&&menu_parking_current())||(confirm_kind==7&&menu_stop_current()))){
   const char*sub=ui_tr("Based on driving history");
   box_text(b.x+14,detail_y+14,b.w-28,14,0,sub,C_MUTED);
  }
  int w=(b.w-40)/2,row1_y=b.y+b.h-34;const char*choices[]={"Yes","No"};
  for(int i=0;i<2;i++){int x=b.x+14+i*(w+12);menu_tile(x,row1_y,w,24,selected==i,opacity);hud_ink_alpha=opacity;box_text(x,row1_y,w,24,CONFIRMATION_FACE,ui_tr(choices[i]),selected==i?C_ACTIVE_TEXT:C_WHITE);}
  return;
 }
 if(p==P_LANG){
  int selected_lang=language_keyboard?kbd_pick:selected;
  struct MenuRows rows=menu_rows(b.y+32,b.h-36,24,UI_LANGUAGE_COUNT,selected_lang);
  for(int i=rows.first;i<rows.end;i++){
   int y=rows.top+i*24-rows.offset,alpha=menu_row_opacity(rows,y,24,opacity);
   if(alpha)row_text(b,y+2,i,selected_lang,kbd_layouts[i].name,"",alpha,1,23);
  }
  menu_rows_end(rows,b.x+b.w-6,24,UI_LANGUAGE_COUNT,opacity);return;
 }
 int start=p==P_PHONE_ACTIONS?60:34;
 if(p==P_PLACE){text_value(b.x+18,b.y+30,b.w-36,place_display_name(context_name),opacity);start=56;}
 int step=(b.h-start-9)/(count?count:1);
 for(int i=0;i<count;i++){
  row_text(b,b.y+start+i*step,i,selected,ui_tr(options[i]),"",opacity,1,step-2);
 }
}

static int menu_blocks_phone(void){return screen!=SCR_MAP&&(sheet_page==P_SOURCE||sheet_page==P_PLACE||sheet_page==P_CONFIRM||sheet_page==P_NAME||sheet_page==P_COORD||sheet_page==P_REVIEW||(sheet_page==P_LANG&&language_keyboard));}
static void menu_reset(u32 now){
 menu_focus_live=0;
 sheet_page=sheet_old_page=P_CLOSED;sheet_focus=sheet_old_focus=sheet_depth=0;places_picker=review_from_place=place_from_nearby=0;
 sheet_from_box=sheet_to_box=(struct HudBox){0};bottom_from=bottom_to=256;bottom_at=menu_at=focus_at=now-320u;
 menu_interaction_at=menu_presented_at=now-320u;menu_pending=0;memzero(trip_tab_focus,sizeof(trip_tab_focus));pk_reset();
}
static void menu_open(int p,int selected,u32 now){
 if(!hw_bluetooth_enabled&&(phone_page(p)||p==P_PHONE||p==P_PHONE_ACTIONS||p==P_PAIR))p=P_SETTINGS;
 if(p!=P_COORD&&p!=P_REVIEW)coordinates_active=0;
 sheet_depth=0;
 if(p==P_NAME){keyboard_origin=kbd_action;pk_reset();pk_prepare();}
 if(p==P_TELEPHONE){sheet_stack_page[0]=P_SETTINGS;sheet_stack_focus[0]=1;sheet_depth=1;}
 else if(p==P_PHONE){sheet_stack_page[0]=P_SETTINGS;sheet_stack_focus[0]=0;sheet_depth=1;}
 else if(settings_group(p)>=0){sheet_stack_page[0]=P_SETTINGS;sheet_stack_focus[0]=settings_root_focus(p);sheet_depth=1;}
 menu_change(p,selected,now);menu_pending=1;
}
#ifdef HOST_TEST
/* Native fixtures enter the same category/row used by physical input. */
static void menu_open_setting(int row,u32 now){
 if(row==0)row=theme_resolved?DISPLAY_NIGHT_BRIGHT:DISPLAY_DAY_BRIGHT;
 static const struct {int page,opener;} nested[]={
  {P_SET_BRIGHT,BRIGHT_OPEN},{P_SET_AUTO_THEME,AUTO_THEME_OPEN},
  {P_SET_HUD,COLOURS_OPEN},{P_GUIDANCE,LG_OPEN},
  {P_SET_ROUTE_OPTS,ROUTE_OPTS_OPEN},{P_SET_HISTORY,NI_OPEN},
  {P_SET_WIDGETS,LAYOUT_WIDGETS}
 };
 for(unsigned n=0;n<sizeof(nested)/sizeof(nested[0]);n++){
  for(int i=0;i<menu_count(nested[n].page);i++)if(settings_row(nested[n].page,i)==row){
   menu_open_setting(nested[n].opener,now);menu_push(nested[n].page,i,now);theme_time_part=0;return;
  }
 }
 menu_open(P_SETTINGS,0,now);
 for(int g=0;g<SETTINGS_GROUP_COUNT;g++){
  int page=settings_root[g];
  for(int i=0;i<menu_count(page);i++)if(settings_row(page,i)==row){
   sheet_focus=g+settings_first_group();menu_push(page,i,now);theme_time_part=0;return;
  }
 }
}
#endif
static void menu_sync(u32 now){
 if(dash_call_interrupt(now))return;
 if(((sheet_page==P_CONFIRM&&confirm_kind==5)||
     (keyboard_origin==KBD_NAME_FREQUENT&&(sheet_page==P_NAME||(sheet_page==P_LANG&&language_keyboard))))
    &&!frequent_current(confirm_frequent,now)){menu_close(now);return;}
 if(!hw_bluetooth_enabled&&(phone_page(sheet_page)||sheet_page==P_PHONE||sheet_page==P_PHONE_ACTIONS||sheet_page==P_PAIR||screen==SCR_BT)){
  sheet_depth=0;menu_change(P_SETTINGS,0,now);return;
 }
 if(screen==SCR_MAP){if(sheet_page)menu_close(now);return;}
 if(sheet_page&&menu_screen(sheet_page)==screen){
  if(sheet_page==P_PHONE_ACTIONS&&menu_phone_index()<0){menu_back(now);return;}
  if(sheet_page==P_PAIR){
   if(!btui.connected||starts(btui.status,"BT PAIR")||starts(btui.status,"BT WAIT")){menu_pair_waited=1;menu_pair_connected=0;}
   if(btui.connected&&(menu_pair_waited||!menu_pair_before||!streq(menu_pair_name,btui.device))){
    menu_pair_connected=1;
    if(phone_link_seen_ms!=menu_pair_link_seen){menu_back(now);sheet_focus=bt_connected_idx()+1;}
   }
  }
  if(sheet_page==P_PHONE_ENTRY&&!phone_choice_valid){menu_back(now);return;}
  int count=menu_count(sheet_page);
  if(count&&sheet_focus>=count)sheet_focus=count-1;
  return;
 }
 /* Imports are used by startup/phone/coordinate services and native captures;
  * physical input normally enters through menu_open/menu_change. */
 if(screen==SCR_SHEET){rp_open_itinerary(trip_itinerary()->active_idx,now);return;}
 int p=screen==SCR_MENU?P_HOME:screen==SCR_BT?P_PHONE:screen==SCR_SET?P_SETTINGS:screen==SCR_KEY?(kbd_picker?P_LANG:P_NAME):coordinates.step==COORD_REVIEW?P_REVIEW:P_COORD;
 if(p==P_NAME||p==P_LANG){keyboard_origin=kbd_action;pk_reset();pk_prepare();language_keyboard=p==P_LANG;}
 sheet_depth=p==P_HOME?0:1;sheet_stack_page[0]=P_HOME;sheet_stack_focus[0]=0;
 menu_change(p,0,now);
}
static void menu_prepare(u32 now){
 menu_sync(now);
 if(sheet_page==P_NAME||sheet_old_page==P_NAME)pk_prepare();
 if(sheet_page){
  struct HudBox target=menu_box(sheet_page);
  if(target.w!=sheet_to_box.w){menu_width_from=menu_pose(now).w;menu_width_at=now;}
  sheet_to_box=target;
 }
 int visible=compact_page(sheet_page)?256:0;
 if(visible!=bottom_to){bottom_from=bottom_pose(now);bottom_to=visible;bottom_at=now;}
}
static int menu_animating(u32 now){
 return (sheet_page||sheet_from_box.a)&&((sheet_page&&now-menu_width_at<320u)||(now-menu_at<320u||(s32)(menu_presented_at-menu_at)<320)||
  now-bottom_at<320u||(s32)(menu_presented_at-bottom_at)<320||
  now-menu_interaction_at<MENU_FOCUS_MS||(s32)(menu_presented_at-menu_interaction_at)<MENU_FOCUS_MS);
}
static void menu_settle(u32 now){menu_focus_live=0;menu_width_at=menu_at=focus_at=bottom_at=now-320u;menu_interaction_at=menu_presented_at=now-320u;sheet_from_box=sheet_to_box;bottom_from=bottom_to;}
static void menu_dispatch(int code,u32 now){
 menu_sync(now);int previous_key=pk_focus,previous_page=pk_page,previous_symbols=pk_symbols,previous_stage=pk_stage,previous_language=kbd_language;
 int page=sheet_page;
 menu_key(code,now);screen=menu_screen(sheet_page);menu_pending=1;
 if(page==sheet_page)menu_interaction_at=now;
 if(pk_focus!=previous_key||pk_page!=previous_page||pk_symbols!=previous_symbols||pk_stage!=previous_stage||kbd_language!=previous_language)menu_interaction_at=now;
}
static void dashboard_paint(u32 now);
static void menu_paint(u32 now){
 menu_paint_at=now;
 dashboard_paint(now);
}
static void menu_note_presented(u32 now){
 menu_presented_at=now;
 if(!sheet_page&&!menu_pose(now).a)sheet_old_page=P_CLOSED;
}
static void menu_draw(u32 now){
 menu_prepare(now);menu_paint(now);menu_note_presented(now);
}
