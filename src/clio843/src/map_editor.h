/* Carminat map editor. Back discards the entire draft including mode. */
enum {MAP_OPEN=110,MAP_STYLE,MAP_PERIOD,MAP_ELEMENT,MAP_RED,MAP_GREEN,MAP_BLUE,MAP_RESET,MAP_KEEP};
static const char*const mp_styles[]={"Match theme","Match theme","Custom"};
static const char*const mp_elements[]={"Map background","Minor roads","Major roads","Motorways","Road outlines","Water","Green spaces","Navigation route","Vehicle marker","Future route","Alternate route","Heavy traffic"};
static const char*const mp_fields[]={"Map colours","Palette","Colour","Red","Green","Blue","Reset this palette","Keep colours"};
static const char*mp_value(int i,char*value){
 if(i==MAP_STYLE)return ui_tr(appearance_draft.map.mode==MP_CUSTOM?"Custom":"Match theme");
 if(i==MAP_PERIOD)return ui_tr(appearance_edit_mode?"Night":"Day");
 if(i==MAP_ELEMENT)return ui_tr(mp_elements[appearance_edit_role]);
 if(i<MAP_RED||i>MAP_BLUE)return "";
 u16 colours[MP_ROLES];mp_resolve(&appearance_draft,appearance_edit_mode,colours);
 value[0]=0;append_int(value,96,ap_chan(colours[appearance_edit_role],i-MAP_RED));return value;
}
static void mp_adjust(int i,int code){
 int d=code==K_LEFT?-1:1;
 if(i==MAP_PERIOD){appearance_edit_mode^=1;return;}
 if(i==MAP_ELEMENT){appearance_edit_role=(appearance_edit_role+MP_ROLES+d)%MP_ROLES;return;}
 if(gps.mph10>=50){notice_fail(ui_tr("Park to edit colours"));return;}
 if(i==MAP_STYLE){
  if(appearance_draft.map.mode==MP_CUSTOM)appearance_draft.map.mode=MP_MATCH;
  else mp_start_custom(&appearance_draft);
  return;
 }
 if(i==MAP_RESET){
  mp_start_custom(&appearance_draft);
  struct Appearance source=appearance_draft;source.map.mode=MP_MATCH;
  mp_resolve(&source,appearance_edit_mode,appearance_draft.map.color[appearance_edit_mode]);return;
 }
 if(i<MAP_RED||i>MAP_BLUE)return;
 struct Appearance next=appearance_draft;mp_start_custom(&next);
 int shift=i==MAP_RED?11:i==MAP_GREEN?5:0,mask=i==MAP_GREEN?63:31;
 u16*col=&next.map.color[appearance_edit_mode][appearance_edit_role];
 int level=((*col>>shift)&mask)+d;
 if(level<0||level>mask)return;
 *col=(*col&~(mask<<shift))|(level<<shift);
 if(ap_valid(&next))appearance_draft=next;else notice_fail(ui_tr("Low map contrast"));
}
/* The preview is a small street grid with a river, park, junction and route.
 * Draw directly into the clipped menu to avoid touching navigation state. */
static void mp_preview(struct HudBox b,int opacity){
 int left=b.x+10,w=b.w-20,top=b.y+b.h-52;
 u16 c[MP_ROLES];mp_resolve(&appearance_draft,appearance_edit_mode,c);
 hud_ink_alpha=opacity;
 round_rect(left,top,w,44,5,c[MP_LAND],15);
 for(int x=2;x<w-2;x++){
  int u=x*320/w;
  int river=39-u/6,major=10+u/14,highway=48-u/4;
  for(int y=2;y<42;y++){
   u16 ink=c[MP_LAND];
   if((u>188&&u<268&&y<22)||(u<64&&y>23))ink=c[MP_GREEN];
   if(y>=river-5&&y<=river+5)ink=c[MP_WATER];
   int street=(u+y/2)%37;
   if(street<4||y==6||y==36)ink=street==0||street==3?c[MP_OUTLINE]:c[MP_MINOR];
   if(y>=major-4&&y<=major+4)ink=y==major-4||y==major+4?c[MP_OUTLINE]:c[MP_MAJOR];
   if(y>=highway-5&&y<=highway+5)ink=y==highway-5||y==highway+5?c[MP_OUTLINE]:c[MP_MOTORWAY];
   int route=u<96?highway:major;
   if(u>40&&u<290&&y>=route-2&&y<=route+2)ink=c[u<175?MP_ROUTE:MP_FUTURE];
   if(u>54&&u<137){
    if(y>=route-2&&y<=route+2)ink=c[MP_TRAFFIC];
    if((u%16)<10&&y>=7&&y<=10)ink=c[MP_ALTERNATE];
   }
   int dx=x-w/2;if(dx<0)dx=-dx;
   if(y>=11&&y<=31&&dx*2<=y-10&&y<28+dx/2)ink=dx*2>=y-14||y>=26+dx/2?0xffff:c[MP_CAR];
   blend_pixel(left+x,top+y,ink,15);
  }
 }
}
