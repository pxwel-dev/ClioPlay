/* Native rotary editor: all nine roles, independent day/night RGB565 channels. */
static const char*const ap_role_names[]={"HUD glass","Menu glass","Primary text","Secondary text","Selection box","Selected text","Accent","Selection line","Border"};
static const char*const ap_preset_names[]={"Factory default","Glacier","Amber","Amethyst","Custom"};
static const char*appearance_setting_value(int row,char b[96]){
 appearance_init();
 if(row==26)return ui_tr(ap_preset_names[appearance_preset_index()]);
 if(row==27)return ui_tr(appearance_edit_mode?"Night":"Day");
 if(row==28)return ui_tr(ap_role_names[appearance_edit_role]);
 b[0]=0;append_int(b,96,(int)ap_chan(appearance.color[appearance_edit_mode][appearance_edit_role],row-29));return b;
}
static void appearance_settings_key(int row,int code){
 int d=code==K_LEFT?-1:1;
 if(code!=K_LEFT&&code!=K_RIGHT&&code!=K_ENTER)return;
 if(row==27){appearance_edit_mode^=1;return;}
 if(row==28){appearance_edit_role=(appearance_edit_role+d+AP_ROLES)%AP_ROLES;return;}
 if(gps.mph10>=50)return; /* Colour editing is a parked-car action. */
 appearance_init();struct Appearance p=appearance;
 if(row==26){int i=appearance_preset_index();i=(i+d+4)%4;ap_preset(&p,i);}
 else if(row>=29&&row<=31){
  int k=row-29,shift=k==0?11:k==1?5:0,mask=k==1?63:31;
  u16*color=&p.color[appearance_edit_mode][appearance_edit_role];u16 old=*color;
  int n=(old>>shift)&mask;p.enabled=1;
  /* Step over invalid values, preserving contrast without dead-end controls. */
  int found=0;for(int i=1;i<=mask;i++){int next=n+d*i;if(next<0||next>mask)break;*color=(u16)((old&~(mask<<shift))|(next<<shift));if(ap_valid(&p)){found=1;break;}}
  if(!found)return;
 }else return;
 if(ap_equal(&appearance,&p)||!ap_accept(&appearance,&p))return;
 apply_palette(theme_resolved);prefs_mark_dirty();render_background_dirty=1;
}
