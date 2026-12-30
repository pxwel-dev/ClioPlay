/* Included after factory palette variables, before apply_palette(). */
#include "appearance.h"
static struct Appearance appearance;
static int appearance_initialized;
static int appearance_edit_mode,appearance_edit_role;
static struct Appearance appearance_draft,appearance_custom;
static struct AppearanceLibrary appearance_library;
static int appearance_slot,appearance_catalog_seen;
static void appearance_init(void){if(!appearance_initialized){ap_reset(&appearance);appearance_initialized=1;}}
static u16 appearance_role(int role,u16 fallback){return ap_active(&appearance,theme_resolved)?appearance.color[theme_resolved][role]:fallback;}
static void appearance_apply_roles(void){
 appearance_init();
 if(!ap_active(&appearance,theme_resolved))return;
 const u16*c=appearance.color[theme_resolved];
 C_PANEL=c[AP_MENU];C_PANEL2=ap_mix(c[AP_MENU],c[AP_TEXT],15);C_HEADER=C_PANEL2;C_BORDER=c[AP_BORDER];
 C_WHITE=c[AP_TEXT];C_MUTED=c[AP_MUTED];C_ACTIVE=c[AP_FOCUS];C_ACTIVE_TEXT=c[AP_FOCUS_TEXT];C_CYAN=C_ACCENT=c[AP_ACCENT];
}
/* Disabled customisation uses the original runtime palette, including its
 * original selection colours. The editable starting values stay separate. */
static const u16 *appearance_preview_colours(const struct Appearance *profile,int night){
 static const u16 factory[2][AP_ROLES]={
  {AP_RGB(247,251,255),AP_RGB(247,251,255),0x1146,0x534e,0x039b,0xffff,0x039b,0xe150,AP_RGB(128,151,174)},
  {AP_RGB(13,21,33),AP_RGB(13,21,33),0xf7bf,0x9d76,0x1a2b,0xffff,0x64ff,0xfb36,AP_RGB(125,152,184)}
 };
 return ap_active(profile,night)?profile->color[night]:factory[night];
}
/* Cartography and road semantics must never use editable UI roles. */
static u16 map_label_primary(void){return theme_resolved?0xf7bf:0x1146;}
static u16 map_label_muted(void){return theme_resolved?0x9d76:0x534e;}
static u16 map_label_accent(void){return theme_resolved?0x64ff:0x039b;}
static int appearance_preset_index(void){return ap_mode_id(&appearance,theme_resolved);}

/* Resolve once when applying a profile. The six existing coverage planes,
 * zoom thresholds, route alternatives and warning colours stay independent. */
static void map_apply_palette(void){
 int m=theme_resolved;
 u16 v[MP_ROLES];mp_resolve(&appearance,m,v);
 C_ROUTE_DIVERSION=v[MP_ALTERNATE];C_ROUTE_SKIPPED=v[MP_TRAFFIC];
 C_ROUTE_DIVERSION_CASING=ap_lum(C_ROUTE_DIVERSION)>3000?AP_RGB(22,24,35):AP_RGB(255,250,241);
 C_ROUTE_SKIPPED_CASING=ap_lum(C_ROUTE_SKIPPED)>3000?AP_RGB(22,24,35):AP_RGB(255,250,241);
 if(appearance.map.mode==MP_ORIGINAL||(!ap_active(&appearance,theme_resolved)&&appearance.map.mode!=MP_CUSTOM))return;
 C_MAP_BG=v[MP_LAND];C_WATER=v[MP_WATER];C_GREEN=v[MP_GREEN];
 C_CAR=v[MP_CAR];C_ROUTE=v[MP_ROUTE];
 C_ROUTE_CASING=ap_lum(C_ROUTE)>3000?AP_RGB(22,24,35):AP_RGB(255,250,241);
 C_ROUTE_FUTURE=v[MP_FUTURE];
 if(C_ROUTE_FUTURE!=mp_future_default(m))C_ROUTE_FUTURE_CASING=ap_lum(C_ROUTE_FUTURE)>3000?AP_RGB(22,24,35):AP_RGB(255,250,241);
 for(int i=0;i<6;i++){
  road_colours[i]=i==5?v[MP_MOTORWAY]:i==4?v[MP_MAJOR]:
   ap_mix(v[MP_MINOR],m?v[MP_MAJOR]:65535,16-i*3);
  road_casing_colours[i]=i<4?v[MP_OUTLINE]:ap_mix(v[MP_OUTLINE],road_colours[i],12);
 }
 C_ROAD=road_colours[0];
}

/* Keep the last user edit for each period across mixed preset changes. */
static void appearance_remember(void){
 for(int m=0;m<2;m++)if(ap_mode_id(&appearance,m)==AP_CUSTOM)
  ap_select(&appearance_custom,m,appearance.color[m]);
}
