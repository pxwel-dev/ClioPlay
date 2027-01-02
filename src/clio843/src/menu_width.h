#pragma once
/* Measurement and painting use the same localised labels and values. */
static const char*menu_group_label(int i){
 if(settings_has_bt()&&i<2)return ui_tr(i?"Phone":"Bluetooth");
 return ui_tr(settings_groups[settings_group(settings_root[i-settings_first_group()])].title);
}
static const char*menu_setting_text(int i,const char**name,char buf[96]){
 *name="";
 if(i==LAYOUT_MEDIA){*name=ui_tr("Now Playing");return ui_tr(pref.dash_media_status?"Status":"Widget");}
 if(i==LAYOUT_MOTION){*name=ui_tr("Motion");return ui_tr(pref.dash_motion==1?"Quick":pref.dash_motion==2?"Reduced":"Smooth");}
 if(i==LAYOUT_ARRIVAL){*name=ui_tr("Journey");return ui_tr(pref.dash_arrival?"Arrival time":"Time left");}
 if(i==LAYOUT_WIDGETS){*name=ui_tr("Widgets");return "";}
 if(i>=WIDGET_GPS&&i<=WIDGET_DYNAMICS){
  static const char*const wnames[]={"GPS","Weather","Quick Go","Drive Intel","Trip computer","Nearby","Phone","Dynamics"};
  int card=widget_setting_card(i);
  *name=ui_tr(wnames[i-WIDGET_GPS]);
  return ui_tr(card>=0&&!(pref.dash_widgets_off&(1<<card))?"On":"Off");
 }
 if(i==LAYOUT_RESET){*name=ui_tr("Reset dashboard");return "";}
 if(i==LAYOUT_SIDE){*name=ui_tr("Map side");return ui_tr(pref.map_right?"Right":"Left");}
 if(i==LAYOUT_SIZE){*name=ui_tr("Map width");return ui_tr(pref.wide_map?"Wide":"Balanced");}
 if(i==GLASS_LEVEL){
  *name=ui_tr("Frosted glass");
  return ui_tr(pref.glass==1?"Strong":pref.glass==2?"Off":pref.glass==3?"Subtle":"Standard");
 }
 if(i==DISPLAY_NUMERALS){
  *name=ui_tr("Numerals");
  return ui_tr(pref.sport_numerals?"R.S. Sport":"Standard");
 }
 if(i==LG_OPEN){*name=ui_tr("Road guidance");return "";}
 if(i==BRIGHT_OPEN){*name=ui_tr("Brightness & contrast");return "";}
 if(i==AUTO_THEME_OPEN){*name=ui_tr("Auto theme");return "";}
 if(i==COLOURS_OPEN){*name=ui_tr("Personalisation");return "";}
 if(i==ROUTE_OPTS_OPEN){*name=ui_tr("Route options");return "";}
 if(i==NI_OPEN){*name=ui_tr("Intelligent Navigation");return "";}
 if(i>=LG_SIGNS&&i<=LG_ADVANCE){
  const char*names[]={"Motorway signs","Free-driving signs","Sign duration","Advance warning"};
  *name=ui_tr(names[i-LG_SIGNS]);
  return ui_tr(i==LG_DURATION?(pref.brief_signs?"4 seconds":"Until junction"):
    i==LG_ADVANCE?(pref.advance==1?"Short":pref.advance==2?"Early":"Automatic"):
    (i==LG_SIGNS?pref.signs_off:pref.passive_off)?"Off":"On");
 }
 if(i==MAP_OPEN){*name=ui_tr("Map colours");return ui_tr(appearance.map.mode==MP_CUSTOM?"Custom":"Match theme");}
 if(i>=MAP_STYLE&&i<=MAP_KEEP){*name=ui_tr(mp_fields[i-MAP_STYLE]);return mp_value(i,buf);}
 if(display_calibration_row(i)){*name=display_calibration_label(i);return display_calibration_value(i,buf);}
 if(i>=NI_SET_MODE&&i<=NI_SET_USUAL){*name=ni_setting_name(i);return ni_setting_value(i);}
 if(i==DATE_OFFSET_ROW){*name=ui_tr("GPS date offset");return date_offset_value(buf);}
 if(i==AP_SLOT){*name=ui_tr("Saved theme");appearance_slot_value(buf,appearance_slot);return buf;}
 if(i>=AP_EDIT_COLOURS&&i<=AP_SLOT_DELETE){
  const char*actions[]={"HUD Colours","Reset this palette","Keep colours","Saved themes","Saved theme","Save palette","Load theme","Delete"};
  *name=ui_tr(actions[i-AP_EDIT_COLOURS]);return "";
 }
 if(i<0||i>=SETTING_COUNT)return "";
 *name=ui_tr(setting_names[i]);return setting_value(i,buf);
}
static int menu_row_width(const char*name,const char*value,int arrows){
 int n=ink_bounds(name,1)->w;
 if(!value||!*value)return n+48;
 int v=ink_bounds(value,1)->w+(arrows?28:0);
 int row=n+16+v;
 return 44+(row>2*v?row:2*v);
}
static int menu_text_width(int page,int original){
 if(!page)return original;
 int g=settings_group(page),w=page==P_HOME?160:188;
 /* Editors, QR panels and multi-column pickers reserve working space. */
 if(page==P_SET_MAP||page==P_SET_COLOURS)return original;
 if(page==P_PHONE_ACTIONS){
  int idx=menu_phone_index();
  if(idx>=0&&btdev[idx].connected)return original;
 }
 const char*title=g>=0?settings_groups[g].title:phone_page(page)?phone_menu_title(page):menu_title(page);
 int tw=ink_bounds(ui_tr(title),title_face)->w+48;if(tw>w)w=tw;
 if(g>=0||page==P_SETTINGS){
  for(int j=0;j<menu_count(page);j++){
   const char*label,*value="";char b[96]={0};
   if(g<0)label=menu_group_label(j);
   else value=menu_setting_text(settings_row(page,j),&label,b);
   int need=menu_row_width(label,value,1);if(need>w)w=need;
  }
 }else if(phone_page(page)){
  int count=phone_menu_count(page);
  if(count>32)return original;
  if(!count)w=original;
  if(page==P_PHONE_ENTRY){
   int need=width(phone_choice.name,1)+36;if(need>w)w=need;
   need=width(phone_choice.number,0)+36;if(need>w)w=need;
  }
  if(page==P_SPEED_DIAL){int need=width(ui_tr("Left / Right to reorder"),0)+40;if(need>w)w=need;}
  for(int j=0;j<count;j++){
   char b[96]={0};const char*label,*value;
   phone_row_text(page,j,b,&label,&value);
   int need=menu_row_width(label,value,phone_adjustable(page,j));if(need>w)w=need;
  }
 }else if(page==P_PHONE){
  int need=width(ui_tr("Pair new phone"),1)+48;if(need>w)w=need;
  for(int j=0;j<nbtdev;j++){need=width(bt_display_name(j),1)+74;if(need>w)w=need;}
 }else if(page==P_HOME||page==P_SOURCE||page==P_PLACE||page==P_PHONE_ACTIONS){
  const char*options[6]={0};int count=menu_options(page,options);
  for(int j=0;j<count;j++){int need=menu_row_width(ui_tr(options[j]),"",0);if(need>w)w=need;}
  int idx=menu_phone_index();
  const char*extra=page==P_PLACE?place_display_name(context_name):page==P_PHONE_ACTIONS&&idx>=0?bt_display_name(idx):"";
  int need=width(extra,1)+48;if(need>w)w=need;
 }else if(page==P_PLACES||page==P_NEARBY){
  if(page==P_PLACES||!places_picker){
   const char*tabs[]={"Recents","Favourites","Nearby"};
   for(int i=0;i<3;i++){int need=36+3*(width(ui_tr(tabs[i]),0)+16);if(need>w)w=need;}
  }
  if(page==P_PLACES){
   int n=place_count();
   if(!n){int need=width(ui_tr(places_tab?"No favourites yet":"No recent places yet"),1)+44;if(need>w)w=need;}
   for(int j=0;j<n&&w<456;j++){
    int need=menu_row_width(place_display_name(places_tab?faves[j].name:recents[j].name),"",0);
    if(need>w)w=need;
   }
  }else for(int j=0;j<NEARBY_CAT_COUNT;j++){
   int need=width(ui_tr(nearby_cat_title(j)),1)+84;if(need>w)w=need;
  }
 }else if(page==P_NEARBY_LIST){
  int need=width(ui_tr(nearby_cat_title(nearby_category)),title_face)+80;
  if(need>w)w=need;
  if(!nearby_count)w=300;
  for(int j=0;j<nearby_count&&w<456;j++){
   char dist[40]="";append_nearby_route_label(dist,sizeof(dist),&nearby_pois[j]);
   need=menu_row_width(place_display_name(nearby_pois[j].name),dist,0)+40;
   if(need>w)w=need;
  }
 }else if(page==P_LANG){
  for(int i=0;i<UI_LANGUAGE_COUNT;i++){int need=width(kbd_layouts[i].name,1)+48;if(need>w)w=need;}
 }else return original;
 /* Round outwards to keep both edges integral and small changes stable. */
 w=(w+7)&~7;return w>456?456:w;
}
