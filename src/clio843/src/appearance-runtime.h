/* Included after factory palette variables, before apply_palette(). */
#include "appearance.h"
static struct Appearance appearance;
static int appearance_initialized;
static int appearance_edit_mode,appearance_edit_role;
static void appearance_init(void){if(!appearance_initialized){ap_reset(&appearance);appearance_initialized=1;}}
static u16 appearance_role(int role,u16 fallback){return appearance.enabled?appearance.color[theme_resolved][role]:fallback;}
static void appearance_apply_roles(void){
 appearance_init();if(!appearance.enabled)return;
 const u16*c=appearance.color[theme_resolved];
 C_PANEL=c[AP_MENU];C_PANEL2=ap_mix(c[AP_MENU],c[AP_TEXT],15);C_HEADER=C_PANEL2;C_BORDER=c[AP_BORDER];
 C_WHITE=c[AP_TEXT];C_MUTED=c[AP_MUTED];C_ACTIVE=c[AP_FOCUS];C_ACTIVE_TEXT=c[AP_FOCUS_TEXT];C_CYAN=C_ACCENT=c[AP_ACCENT];
}
/* Cartography and road semantics must never use editable UI roles. */
static u16 map_label_primary(void){return theme_resolved?0xf7bf:0x1146;}
static u16 map_label_muted(void){return theme_resolved?0x9d76:0x534e;}
static u16 map_label_accent(void){return theme_resolved?0x64ff:0x039b;}
static int appearance_preset_index(void){struct Appearance p;ap_reset(&p);for(int i=0;i<4;i++){ap_preset(&p,i);if(ap_equal(&appearance,&p))return i;}return 4;}
