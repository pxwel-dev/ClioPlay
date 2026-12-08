/* Native rotary editor for the two RGB565 palettes. */
enum {AP_EDIT_COLOURS=32,AP_RESET_PALETTE,AP_KEEP_COLOURS};
static const char*const ap_role_names[]={"HUD glass","Menu glass","Primary text","Secondary text","Selection box","Selected text","Accent","Selection line","Border"};
static const char*const ap_preset_names[]={"Factory default","Glacier","Amber","Amethyst","Custom"};

static const char*appearance_setting_value(int row,char b[96]){
 appearance_init();
 if(row==26)return ui_tr(ap_preset_names[appearance_preset_index()]);
 if(row==27)return ui_tr(appearance_edit_mode?"Night":"Day");
 if(row==28)return ui_tr(ap_role_names[appearance_edit_role]);
 b[0]=0;
 append_int(b,96,(int)ap_chan(appearance_draft.color[appearance_edit_mode][appearance_edit_role],row-29));
 return b;
}

static void appearance_begin_edit(void){
 appearance_init();
 appearance_draft=appearance;
 appearance_edit_mode=theme_resolved;
 appearance_edit_role=AP_HUD;
}

static void appearance_commit_local(const struct Appearance *profile){
 if(ap_equal(&appearance,profile)||!ap_accept(&appearance,profile))return;
 if(appearance_preset_index()==AP_CUSTOM)appearance_custom=appearance;
 apply_palette(theme_resolved);
 prefs_mark_dirty();
 render_background_dirty=1;
}

static void appearance_settings_key(int row,int code){
 if(code!=K_LEFT&&code!=K_RIGHT&&code!=K_ENTER)return;
 int d=code==K_LEFT?-1:1;
 if(row==27){appearance_edit_mode^=1;return;}
 if(row==28){appearance_edit_role=(appearance_edit_role+d+AP_ROLES)%AP_ROLES;return;}
 if(gps.mph10>=50){notice_fail(ui_tr("Park to edit colours"));return;}
 appearance_init();
 if(row==26){
  int count=appearance_custom.enabled?AP_PRESET_COUNT:AP_CUSTOM;
  int index=(appearance_preset_index()+d+count)%count;
  struct Appearance profile=appearance;
  if(index==AP_CUSTOM){
   profile=appearance_custom;
   profile.revision=appearance.revision;
  }else ap_preset(&profile,index);
  appearance_commit_local(&profile);
  return;
 }
 if(row<29||row>31)return;
 int channel=row-29,shift=channel==0?11:channel==1?5:0,mask=channel==1?63:31;
 u16 *colour=&appearance_draft.color[appearance_edit_mode][appearance_edit_role];
 u16 old=*colour;
 for(int next=((old>>shift)&mask)+d;next>=0&&next<=mask;next+=d){
  *colour=(u16)((old&~(mask<<shift))|(next<<shift));
  if(ap_valid(&appearance_draft)){appearance_draft.enabled=1;return;}
 }
 *colour=old;
}
