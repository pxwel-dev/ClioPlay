/* ClioPlay 4.3 shared appearance codec, RGB565, no libc or heap. */
#ifndef CLIO_APPEARANCE_H
#define CLIO_APPEARANCE_H
#define AP_ROLES 9
#define AP_BYTES 42
#define AP_LEGACY_EXT_BYTES 79
#define AP_V3_BYTES 83
#define AP_EXT_BYTES 91
#define AP_HEX (AP_EXT_BYTES*2)
enum {MP_MATCH,MP_ORIGINAL,MP_CUSTOM};
enum {MP_LAND,MP_MINOR,MP_MAJOR,MP_MOTORWAY,MP_OUTLINE,MP_WATER,MP_GREEN,MP_ROUTE,MP_CAR,MP_FUTURE,MP_ALTERNATE,MP_TRAFFIC,MP_ROLES};
struct MapPalette {u8 mode,saved;u16 color[2][MP_ROLES];};
enum {AP_HUD,AP_MENU,AP_TEXT,AP_MUTED,AP_FOCUS,AP_FOCUS_TEXT,AP_ACCENT,AP_LINE,AP_BORDER};
struct Appearance {u32 revision;u8 enabled;u16 color[2][AP_ROLES];struct MapPalette map;};
#define AP_RGB(r,g,b) ((u16)(((r)>>3)<<11|((g)>>2)<<5|((b)>>3)))
static const u16 ap_defaults[2][AP_ROLES]={
 {AP_RGB(248,252,255),AP_RGB(248,252,255),AP_RGB(8,20,30),AP_RGB(28,44,58),AP_RGB(170,200,230),AP_RGB(8,20,30),AP_RGB(14,48,88),AP_RGB(128,14,68),AP_RGB(96,112,128)},
 {AP_RGB(8,16,24),AP_RGB(8,16,24),AP_RGB(255,255,255),AP_RGB(224,232,240),AP_RGB(24,58,84),AP_RGB(255,255,255),AP_RGB(140,220,255),AP_RGB(255,155,210),AP_RGB(125,152,184)}
};
static void ap_reset(struct Appearance*p){p->map=(struct MapPalette){0};p->revision=0;p->enabled=0;for(int m=0;m<2;m++)for(int r=0;r<AP_ROLES;r++)p->color[m][r]=ap_defaults[m][r];}
static int ap_ui_equal(const struct Appearance*a,const struct Appearance*b){if(a->enabled!=b->enabled)return 0;for(int m=0;m<2;m++)for(int r=0;r<AP_ROLES;r++)if(a->color[m][r]!=b->color[m][r])return 0;return 1;}
static int ap_present(const struct Appearance*p){return p->enabled||p->map.mode||p->map.saved;}
static int ap_equal(const struct Appearance*a,const struct Appearance*b){
 if(!ap_ui_equal(a,b)||a->map.mode!=b->map.mode||a->map.saved!=b->map.saved)return 0;
 if(a->map.saved)for(int m=0;m<2;m++)for(int i=0;i<MP_ROLES;i++)if(a->map.color[m][i]!=b->map.color[m][i])return 0;
 return 1;
}
static unsigned ap_chan(u16 c,int k){unsigned v=k==0?(c>>11)&31u:k==1?(c>>5)&63u:c&31u;return k==1?(v<<2)|(v>>4):(v<<3)|(v>>2);}
static u16 ap_mix(u16 a,u16 b,unsigned q){unsigned r=(ap_chan(a,0)*q+ap_chan(b,0)*(16-q)+8)>>4,g=(ap_chan(a,1)*q+ap_chan(b,1)*(16-q)+8)>>4,bl=(ap_chan(a,2)*q+ap_chan(b,2)*(16-q)+8)>>4;return AP_RGB(r,g,bl);}
/* sRGB relative luminance, scaled by 10000. */
static const u16 ap_linear[256]={
0,3,6,9,12,15,18,21,24,27,30,33,37,40,44,48,
52,56,60,65,70,75,80,86,91,97,103,110,116,123,130,137,
144,152,160,168,176,185,194,203,212,222,232,242,252,262,273,284,
296,307,319,331,343,356,369,382,395,409,423,437,452,467,482,497,
513,529,545,561,578,595,612,630,648,666,685,704,723,742,762,782,
802,823,844,865,887,908,931,953,976,999,1022,1046,1070,1095,1119,1144,
1170,1195,1221,1248,1274,1301,1329,1356,1384,1413,1441,1470,1500,1529,1559,1590,
1620,1651,1683,1714,1746,1779,1812,1845,1878,1912,1946,1981,2016,2051,2086,2122,
2159,2195,2232,2270,2307,2346,2384,2423,2462,2502,2542,2582,2623,2664,2705,2747,
2789,2831,2874,2918,2961,3005,3050,3095,3140,3185,3231,3278,3325,3372,3419,3467,
3515,3564,3613,3663,3712,3763,3813,3864,3916,3968,4020,4072,4125,4179,4233,4287,
4342,4397,4452,4508,4564,4621,4678,4735,4793,4851,4910,4969,5029,5089,5149,5210,
5271,5333,5395,5457,5520,5583,5647,5711,5776,5841,5906,5972,6038,6105,6172,6240,
6308,6376,6445,6514,6584,6654,6724,6795,6867,6939,7011,7084,7157,7231,7305,7379,
7454,7529,7605,7682,7758,7835,7913,7991,8070,8148,8228,8308,8388,8469,8550,8632,
8714,8796,8879,8963,9047,9131,9216,9301,9387,9473,9560,9647,9734,9823,9911,10000
};
static unsigned ap_lum(u16 c){return (2126u*ap_linear[ap_chan(c,0)]+7152u*ap_linear[ap_chan(c,1)]+722u*ap_linear[ap_chan(c,2)]+5000u)/10000u;}
static int ap_contrast(u16 a,u16 b,unsigned ratio10){unsigned x=ap_lum(a)+500,y=ap_lum(b)+500;return (x>y?x:y)*10u >= (x>y?y:x)*ratio10;}
static u16 mp_future_default(int m){return m?0xa3bf:0x7afa;}
/* Dash pattern and contrasting casing remain independent of colour.
 * Old maps derive two distinct inks from their actual road colours. */
static int mp_distinct(u16 a,u16 b){
 for(int i=0;i<3;i++){
  int d=(int)ap_chan(a,i)-(int)ap_chan(b,i);
  if(d>=72||d<=-72)return 1;
 }
 return 0;
}
static int mp_overlay_ok(const u16*c,int role,u16 ink){
 return ap_contrast(c[MP_LAND],ink,30)&&mp_distinct(c[MP_ROUTE],ink)&&
  mp_distinct(c[MP_FUTURE],ink)&&(role==MP_ALTERNATE||mp_distinct(c[MP_ALTERNATE],ink));
}
static u16 mp_overlay_default(const u16*c,int m,int role){
 static const u16 choices[2][8]={
  {0x046b,0x11dc,0x7215,0x0181,0xa300,0xb02a,0x581e,0x0000},
  {0x4ff0,0x365f,0xfd82,0xfbf8,0xfcac,0xff44,0xf3ff,0xffff}
 };
 int start=role==MP_ALTERNATE?0:m?2:4;
 for(int i=0;i<8;i++){
  u16 ink=choices[m][(start+i)%8];
  if(mp_overlay_ok(c,role,ink))return ink;
 }
 return m?65535:0;
}
static int mp_valid(const u16*c,int night){
 unsigned light=ap_lum(c[MP_LAND]);
 return mp_overlay_ok(c,MP_ALTERNATE,c[MP_ALTERNATE])&&mp_overlay_ok(c,MP_TRAFFIC,c[MP_TRAFFIC])
  &&(night?light<=1200:light>=5800)&&ap_contrast(c[MP_ROUTE],c[MP_LAND],30)
  &&(c[MP_FUTURE]==mp_future_default(night)||ap_contrast(c[MP_FUTURE],c[MP_LAND],30))
  &&ap_contrast(c[MP_CAR],c[MP_LAND],15)&&ap_contrast(c[MP_MINOR],c[MP_OUTLINE],12)
  &&ap_contrast(c[MP_MOTORWAY],c[MP_LAND],14);
}
static int ap_valid(const struct Appearance*p){
 if(p->enabled>1||p->map.mode>MP_CUSTOM||p->map.saved>1||(p->map.mode==MP_CUSTOM&&!p->map.saved))return 0;
 if(p->map.saved)for(int m=0;m<2;m++)if(!mp_valid(p->map.color[m],m))return 0;
 for(int m=0;m<2;m++){
  const u16*c=p->color[m];
  /* Preserve factory warning contrast polarity on day/night UI surfaces. */
  for(int s=0;s<2;s++)if(m?ap_lum(c[s])>1600u:ap_lum(c[s])<7000u)return 0;
  if(!ap_contrast(c[AP_FOCUS],c[AP_FOCUS_TEXT],45)||!ap_contrast(c[AP_FOCUS],c[AP_LINE],30))return 0;
  for(int s=AP_HUD;s<=AP_MENU;s++)for(int b=0;b<2;b++){
   u16 bg=ap_mix(c[s],b?65535:0,14);
   if(!ap_contrast(bg,c[AP_TEXT],45)||!ap_contrast(bg,c[AP_MUTED],45)||!ap_contrast(bg,c[AP_ACCENT],45)||!ap_contrast(bg,c[AP_LINE],30))return 0;
  }
 }
 return 1;
}

static int ap_pack(const struct Appearance*p,u8*out){
 int extended=p->map.mode||p->map.saved;
 int future=p->map.saved&&(p->map.color[0][MP_FUTURE]!=mp_future_default(0)||p->map.color[1][MP_FUTURE]!=mp_future_default(1));
 int overlays=0;
 if(p->map.saved)for(int m=0;m<2;m++)for(int r=MP_ALTERNATE;r<MP_ROLES;r++){
  const u16*c=p->map.color[m];if(c[r]!=mp_overlay_default(c,m,r))overlays=1;
 }
 out[0]=overlays?4:future?3:extended?2:1;out[1]=p->enabled;
 for(int i=0;i<4;i++)out[2+i]=(u8)(p->revision>>(8*i));
 int n=6;
 for(int m=0;m<2;m++)for(int r=0;r<AP_ROLES;r++){
  u16 c=p->color[m][r];out[n++]=(u8)c;out[n++]=(u8)(c>>8);
 }
 if(extended){
  out[n++]=p->map.mode|(p->map.saved?128:0);
  for(int m=0;m<2;m++)for(int r=0;r<MP_FUTURE;r++){
   u16 c=p->map.saved?p->map.color[m][r]:0;
   out[n++]=(u8)c;out[n++]=(u8)(c>>8);
  }
  if(overlays||future)for(int m=0;m<2;m++){u16 c=p->map.color[m][MP_FUTURE];out[n++]=(u8)c;out[n++]=(u8)(c>>8);}
  if(overlays)for(int m=0;m<2;m++)for(int r=MP_ALTERNATE;r<MP_ROLES;r++){
   u16 c=p->map.color[m][r];out[n++]=(u8)c;out[n++]=(u8)(c>>8);
  }
 }
 return n;
}
static int ap_unpack(struct Appearance*out,const u8*in,int n){
 if(!((n==AP_BYTES&&in[0]==1)||(n==AP_LEGACY_EXT_BYTES&&in[0]==2)||(n==AP_V3_BYTES&&in[0]==3)||(n==AP_EXT_BYTES&&in[0]==4))||in[1]>1)return 0;
 struct Appearance p={0};p.enabled=in[1];
 for(int i=0;i<4;i++)p.revision|=(u32)in[2+i]<<(8*i);
 int at=6;
 for(int m=0;m<2;m++)for(int r=0;r<AP_ROLES;r++){p.color[m][r]=(u16)(in[at]|((u16)in[at+1]<<8));at+=2;}
 if(n!=AP_BYTES){
  p.map.mode=in[at]&127;p.map.saved=in[at++]>>7;
  for(int m=0;m<2;m++)for(int r=0;r<MP_FUTURE;r++){
   p.map.color[m][r]=(u16)(in[at]|((u16)in[at+1]<<8));at+=2;
   if(!p.map.saved&&p.map.color[m][r])return 0;
  }
  if(n>=AP_V3_BYTES&&!p.map.saved)return 0;
  if(p.map.saved)for(int m=0;m<2;m++){
   p.map.color[m][MP_FUTURE]=n>=AP_V3_BYTES?(u16)(in[at]|((u16)in[at+1]<<8)):mp_future_default(m);
   if(n>=AP_V3_BYTES)at+=2;
  }
  if(p.map.saved)for(int m=0;m<2;m++)for(int r=MP_ALTERNATE;r<MP_ROLES;r++){
   p.map.color[m][r]=n==AP_EXT_BYTES?(u16)(in[at]|((u16)in[at+1]<<8)):mp_overlay_default(p.map.color[m],m,r);
   if(n==AP_EXT_BYTES)at+=2;
  }
 }
 if(!ap_valid(&p))return 0;*out=p;return 1;
}
static int ap_nibble(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
static int ap_from_hex(struct Appearance*p,const char*s){
 u8 raw[AP_EXT_BYTES];int n=0;
 while(*s&&n<AP_EXT_BYTES){
  int h=ap_nibble(s[0]),l=ap_nibble(s[1]);if(h<0||l<0)return 0;
  raw[n++]=(u8)((h<<4)|l);s+=2;
 }
 return !*s&&ap_unpack(p,raw,n);
}
static void ap_to_hex(const struct Appearance*p,char out[AP_HEX+1]){
 static const char h[]="0123456789ABCDEF";u8 raw[AP_EXT_BYTES];int n=ap_pack(p,raw);
 for(int i=0;i<n;i++){out[2*i]=h[raw[i]>>4];out[2*i+1]=h[raw[i]&15];}out[n*2]=0;
}
static int ap_accept(struct Appearance*current,const struct Appearance*incoming){if(!ap_valid(incoming))return 0;if(ap_equal(current,incoming))return incoming->revision==current->revision||(incoming->revision!=0xffffffffu&&incoming->revision+1==current->revision);if(incoming->revision!=current->revision||current->revision==0xffffffffu)return 0;u32 next=current->revision+1;*current=*incoming;current->revision=next;return 1;}
/* The wire format stores colours, so each period can be identified
 * independently, including a factory half paired with a custom half. */
enum {AP_FACTORY,AP_CLIO_ORANGE,AP_MEGANE,AP_SCENIC,AP_LAGUNA,AP_CUSTOM,AP_PRESET_COUNT};
static const u16 ap_cabin[AP_CUSTOM-1][2][AP_ROLES]={
  /* Clio Orange: warm copper-espresso glass, pearl text and fiery amber-orange accents. */
  {{AP_RGB(252,246,238),AP_RGB(255,250,244),AP_RGB(28,18,12),AP_RGB(86,62,46),AP_RGB(248,192,142),AP_RGB(26,12,4),AP_RGB(168,50,0),AP_RGB(144,38,0),AP_RGB(174,126,90)},
   {AP_RGB(14,8,5),AP_RGB(22,13,8),AP_RGB(254,244,234),AP_RGB(198,172,150),AP_RGB(84,36,10),AP_RGB(255,248,240),AP_RGB(255,126,34),AP_RGB(255,108,20),AP_RGB(152,88,46)}},
  /* Megane Ivory: matte carbon surround, champagne-ivory text and Renault Sport yellow marks. */
  {{AP_RGB(250,249,240),AP_RGB(255,254,247),AP_RGB(20,20,18),AP_RGB(74,72,58),AP_RGB(244,218,112),AP_RGB(16,16,12),AP_RGB(102,76,0),AP_RGB(82,60,0),AP_RGB(148,138,98)},
   {AP_RGB(10,10,10),AP_RGB(18,18,17),AP_RGB(252,248,232),AP_RGB(194,190,170),AP_RGB(64,56,16),AP_RGB(255,255,244),AP_RGB(255,222,52),AP_RGB(255,212,32),AP_RGB(138,124,62)}},
  /* Scenic Aqua: serene glacier-aqua glass, crisp white TFT text and luminous cyan accents. */
  {{AP_RGB(236,248,250),AP_RGB(246,252,253),AP_RGB(8,28,36),AP_RGB(48,76,86),AP_RGB(164,224,232),AP_RGB(4,26,34),AP_RGB(0,82,98),AP_RGB(0,64,78),AP_RGB(86,144,154)},
   {AP_RGB(4,12,17),AP_RGB(8,19,26),AP_RGB(238,250,252),AP_RGB(156,204,214),AP_RGB(8,60,74),AP_RGB(244,254,255),AP_RGB(44,220,242),AP_RGB(64,228,248),AP_RGB(32,128,148)}},
  /* Laguna III: brushed satin silver, deep graphite glass and crimson needles. */
  {{AP_RGB(238,241,244),AP_RGB(246,248,250),AP_RGB(20,24,32),AP_RGB(68,74,84),AP_RGB(202,208,216),AP_RGB(16,20,26),AP_RGB(54,62,74),AP_RGB(172,22,28),AP_RGB(130,138,148)},
   {AP_RGB(10,12,16),AP_RGB(17,20,25),AP_RGB(242,245,249),AP_RGB(172,180,192),AP_RGB(56,60,66),AP_RGB(255,255,255),AP_RGB(212,220,232),AP_RGB(244,76,72),AP_RGB(116,124,136)}}
};
static const u16 *ap_palette(int id,int m){
 return id>AP_FACTORY&&id<AP_CUSTOM?ap_cabin[id-1][m]:ap_defaults[m];
}
static int ap_mode_id(const struct Appearance*p,int m){
 if(!p->enabled)return AP_FACTORY;
 for(int id=0;id<AP_CUSTOM;id++){
  const u16 *c=ap_palette(id,m);int r=0;
  while(r<AP_ROLES&&p->color[m][r]==c[r])r++;
  if(r==AP_ROLES)return id;
 }
 return AP_CUSTOM;
}
static int ap_active(const struct Appearance*p,int m){
 if(!p->enabled)return 0;
 for(int r=0;r<AP_ROLES;r++)if(p->color[m][r]!=ap_defaults[m][r])return 1;
 return 0;
}
static void ap_select(struct Appearance*p,int m,const u16*c){
 if(!p->enabled)for(int r=0;r<AP_ROLES;r++)p->color[!m][r]=ap_defaults[!m][r];
 for(int r=0;r<AP_ROLES;r++)p->color[m][r]=c[r];
 p->enabled=1;
 p->enabled=ap_active(p,0)||ap_active(p,1);
}
static void ap_preset(struct Appearance*p,int id){
 u32 rev=p->revision;ap_reset(p);p->revision=rev;
 for(int m=0;m<2;m++)ap_select(p,m,ap_palette(id,m));
}
static int ap_match_preset(const struct Appearance*p){
 int day=ap_mode_id(p,0);
 return day==ap_mode_id(p,1)?day:AP_CUSTOM;
}
static int ap_is_retired_mode(const u16 *c,int m){
 /* Retired pre-v5.3.3 presets: Glacier, Amber, Amethyst, Graphite, Apex, Viridian, Petrol, Voltage, Rally. */
 static const u16 tints[3][2][6]={
  {{AP_RGB(236,248,255),AP_RGB(243,249,255),AP_RGB(170,200,230),AP_RGB(14,48,88),AP_RGB(128,14,68),AP_RGB(96,123,150)},
   {AP_RGB(8,22,34),AP_RGB(10,24,36),AP_RGB(24,58,84),AP_RGB(140,220,255),AP_RGB(255,155,210),AP_RGB(125,152,184)}},
  {{AP_RGB(255,246,224),AP_RGB(255,249,235),AP_RGB(245,216,162),AP_RGB(88,38,8),AP_RGB(110,48,0),AP_RGB(150,118,73)},
   {AP_RGB(30,20,13),AP_RGB(34,24,17),AP_RGB(88,38,8),AP_RGB(255,204,112),AP_RGB(255,190,90),AP_RGB(184,152,108)}},
  {{AP_RGB(248,239,255),AP_RGB(252,245,255),AP_RGB(222,198,248),AP_RGB(56,22,98),AP_RGB(82,30,112),AP_RGB(142,110,166)},
   {AP_RGB(24,15,37),AP_RGB(28,18,43),AP_RGB(60,28,102),AP_RGB(222,192,255),AP_RGB(228,175,255),AP_RGB(167,137,192)}}
 };
 static const u8 tint_roles[6]={AP_HUD,AP_MENU,AP_FOCUS,AP_ACCENT,AP_LINE,AP_BORDER};
 static const u16 full[6][2][AP_ROLES]={
  {{AP_RGB(246,247,248),AP_RGB(236,238,241),AP_RGB(22,27,34),AP_RGB(60,67,77),AP_RGB(174,183,193),AP_RGB(20,25,31),AP_RGB(52,62,75),AP_RGB(32,40,50),AP_RGB(104,113,125)},
   {AP_RGB(22,25,30),AP_RGB(32,35,40),AP_RGB(247,249,252),AP_RGB(199,206,216),AP_RGB(72,81,93),AP_RGB(255,255,255),AP_RGB(217,226,237),AP_RGB(244,247,250),AP_RGB(129,140,153)}},
  {{AP_RGB(255,243,241),AP_RGB(255,248,246),AP_RGB(45,16,21),AP_RGB(91,52,56),AP_RGB(241,189,186),AP_RGB(46,14,20),AP_RGB(136,26,44),AP_RGB(106,16,33),AP_RGB(179,106,112)},
   {AP_RGB(37,11,18),AP_RGB(46,16,23),AP_RGB(255,244,244),AP_RGB(237,203,208),AP_RGB(101,20,39),AP_RGB(255,255,255),AP_RGB(255,157,168),AP_RGB(255,191,198),AP_RGB(176,104,118)}},
  {{AP_RGB(237,248,237),AP_RGB(243,250,240),AP_RGB(17,43,29),AP_RGB(52,77,55),AP_RGB(193,216,183),AP_RGB(20,40,28),AP_RGB(22,74,40),AP_RGB(38,71,29),AP_RGB(124,152,111)},
   {AP_RGB(11,33,22),AP_RGB(17,41,28),AP_RGB(242,249,235),AP_RGB(204,225,203),AP_RGB(34,79,49),AP_RGB(255,255,255),AP_RGB(169,232,172),AP_RGB(213,237,146),AP_RGB(114,155,121)}},
  {{AP_RGB(234,249,247),AP_RGB(240,249,250),AP_RGB(8,45,51),AP_RGB(48,77,83),AP_RGB(164,216,213),AP_RGB(9,45,50),AP_RGB(0,82,96),AP_RGB(0,67,78),AP_RGB(91,146,152)},
   {AP_RGB(7,31,38),AP_RGB(13,41,48),AP_RGB(239,253,255),AP_RGB(189,228,229),AP_RGB(18,80,93),AP_RGB(255,255,255),AP_RGB(101,229,218),AP_RGB(155,248,235),AP_RGB(95,173,176)}},
  {{AP_RGB(247,250,231),AP_RGB(251,252,239),AP_RGB(32,39,12),AP_RGB(65,75,32),AP_RGB(203,229,140),AP_RGB(32,43,9),AP_RGB(67,87,6),AP_RGB(55,71,1),AP_RGB(135,157,70)},
   {AP_RGB(23,28,16),AP_RGB(33,38,25),AP_RGB(246,252,230),AP_RGB(216,229,186),AP_RGB(57,76,19),AP_RGB(255,255,255),AP_RGB(208,255,84),AP_RGB(234,255,148),AP_RGB(144,167,85)}},
  {{AP_RGB(239,245,255),AP_RGB(246,248,255),AP_RGB(16,29,56),AP_RGB(53,67,93),AP_RGB(169,199,250),AP_RGB(17,35,64),AP_RGB(21,69,148),AP_RGB(148,61,6),AP_RGB(104,135,180)},
   {AP_RGB(12,23,48),AP_RGB(20,35,65),AP_RGB(242,246,255),AP_RGB(208,222,246),AP_RGB(25,62,121),AP_RGB(255,255,255),AP_RGB(154,199,255),AP_RGB(255,187,119),AP_RGB(110,139,184)}}
 };
 for(int i=0;i<3;i++){
  u16 row[AP_ROLES];for(int r=0;r<AP_ROLES;r++)row[r]=ap_defaults[m][r];
  for(int k=0;k<6;k++)row[tint_roles[k]]=tints[i][m][k];
  int r=0;while(r<AP_ROLES&&c[r]==row[r])r++;
  if(r==AP_ROLES)return 1;
 }
 for(int i=0;i<6;i++){
  int r=0;while(r<AP_ROLES&&c[r]==full[i][m][r])r++;
  if(r==AP_ROLES)return 1;
 }
 return 0;
}
static int ap_legacy_cabin_id(const u16 *c,int m){
 /* Previous v5.3.3 built-in cabin palettes upgrade cleanly to v5.3.4 palettes. */
 static const u16 v533[AP_CUSTOM-1][2][AP_ROLES]={
  {{AP_RGB(252,246,238),AP_RGB(255,251,245),AP_RGB(24,18,12),AP_RGB(78,60,46),AP_RGB(255,182,118),AP_RGB(24,12,4),AP_RGB(168,56,0),AP_RGB(128,38,0),AP_RGB(166,124,92)},
   {AP_RGB(10,7,5),AP_RGB(18,13,9),AP_RGB(252,238,222),AP_RGB(198,174,152),AP_RGB(78,34,8),AP_RGB(255,244,228),AP_RGB(255,132,42),AP_RGB(255,118,28),AP_RGB(138,86,52)}},
  {{AP_RGB(247,245,234),AP_RGB(255,253,242),AP_RGB(24,24,21),AP_RGB(69,65,52),AP_RGB(255,207,48),AP_RGB(15,15,10),AP_RGB(94,60,0),AP_RGB(51,37,0),AP_RGB(137,124,84)},
   {AP_RGB(8,8,7),AP_RGB(16,16,13),AP_RGB(249,239,210),AP_RGB(194,184,156),AP_RGB(67,51,4),AP_RGB(255,240,180),AP_RGB(255,207,48),AP_RGB(255,190,30),AP_RGB(136,112,48)}},
  {{AP_RGB(231,248,249),AP_RGB(245,253,253),AP_RGB(5,31,39),AP_RGB(36,69,78),AP_RGB(111,221,226),AP_RGB(0,28,37),AP_RGB(0,72,84),AP_RGB(0,50,64),AP_RGB(61,132,142)},
   {AP_RGB(0,8,14),AP_RGB(0,15,22),AP_RGB(178,242,250),AP_RGB(118,193,209),AP_RGB(0,60,75),AP_RGB(222,255,255),AP_RGB(48,215,244),AP_RGB(69,221,251),AP_RGB(20,121,147)}},
  {{AP_RGB(238,241,250),AP_RGB(249,249,255),AP_RGB(19,26,47),AP_RGB(52,64,92),AP_RGB(193,206,241),AP_RGB(17,25,44),AP_RGB(133,17,43),AP_RGB(113,13,39),AP_RGB(109,119,152)},
   {AP_RGB(7,8,18),AP_RGB(12,16,31),AP_RGB(229,232,251),AP_RGB(162,177,221),AP_RGB(43,53,93),AP_RGB(245,248,255),AP_RGB(255,103,120),AP_RGB(255,115,127),AP_RGB(89,101,153)}}
 };
 for(int i=0;i<AP_CUSTOM-1;i++){
  int r=0;while(r<AP_ROLES&&c[r]==v533[i][m][r])r++;
  if(r==AP_ROLES)return i+1;
 }
 return 0;
}
static int ap_reset_retired(struct Appearance *p){
 int changed=0;
 if(!p->enabled)return 0;
 for(int m=0;m<2;m++){
  int legacy_id=ap_legacy_cabin_id(p->color[m],m);
  if(ap_is_retired_mode(p->color[m],m)){
   ap_select(p,m,ap_defaults[m]);changed=1;
  }else if(legacy_id){
   ap_select(p,m,ap_palette(legacy_id,m));changed=1;
  }
 }
 return changed;
}
static const u16 mp_presets[AP_CUSTOM][2][MP_ROLES]={
 {{0xffff,0xefbf,0x6556,0x4c78,0xbe5a,0xa6bc,0x9e55,0xe150,0xeb83,0x7afa,0x046b,0xa300},
  {0x08a3,0x2a2b,0x43f2,0x4c57,0x0042,0x1a4c,0x2b4a,0xfb36,0xf4e8,0xa3bf,0x4ff0,0xfd82}},
 {{0xffff,0xffde,0xd5d3,0xa347,0xbd32,0x9e3b,0xbeb3,0xca00,0x4922,0x4b12,0x046b,0xb02a},
  {0x1040,0x3944,0x6a66,0xab89,0x0820,0x1146,0x1923,0xfb22,0xff9b,0x7d5d,0x4ff0,0xfd82}},
 {{0xffff,0xffde,0xb593,0x7b66,0xbdb4,0x9e3c,0xb6b4,0x9b40,0x2124,0x4b6c,0x046b,0xb02a},
  {0x0841,0x31a6,0x630a,0x9cb0,0x0000,0x1146,0x1923,0xff06,0xffdc,0x9e3d,0x4ff0,0xfbf8}},
 {{0xffff,0xf7df,0x7db8,0x2bd1,0x9db7,0x8e1c,0xaed6,0x0350,0x09a8,0x2ab2,0x11dc,0xa300},
  {0x0062,0x19c8,0x2b2e,0x4c94,0x0020,0x0968,0x0964,0x2f1f,0xefff,0x75bf,0x4ff0,0xfd82}},
 {{0xffff,0xef9e,0x9d15,0x5b2e,0xb5f8,0xae3b,0xbeb8,0xb8c4,0x2167,0x5b50,0x046b,0xa300},
  {0x0862,0x29a7,0x52ed,0x8494,0x0021,0x10e5,0x10e3,0xf207,0xef9f,0xa598,0x4ff0,0xfd82}}

};
static void mp_resolve(const struct Appearance*p,int m,u16*out){
 int preset=p->map.mode==MP_ORIGINAL?AP_FACTORY:ap_mode_id(p,m);
 const u16*base=mp_presets[preset==AP_CUSTOM?AP_FACTORY:preset][m];
 for(int i=0;i<MP_ROLES;i++)out[i]=p->map.mode==MP_CUSTOM?p->map.color[m][i]:base[i];
 if(p->map.mode!=MP_CUSTOM&&preset==AP_CUSTOM){
  for(int i=0;i<=MP_GREEN;i++){
   u16 tint=p->color[m][i==MP_LAND?AP_HUD:AP_ACCENT];
   out[i]=ap_mix(base[i],tint,i==MP_LAND?7:i==MP_MAJOR||i==MP_MOTORWAY?11:14);
  }
  if(!mp_valid(out,m))for(int i=0;i<MP_ROLES;i++)out[i]=base[i];
 }
}
static void mp_start_custom(struct Appearance*p){
 if(!p->map.saved){for(int m=0;m<2;m++)mp_resolve(p,m,p->map.color[m]);p->map.saved=1;}
 p->map.mode=MP_CUSTOM;
}
/* Saved palettes are snapshots, never active revision tokens. */
#define AP_LIBRARY_MAX 8
struct AppearanceLibrary {struct Appearance slot[AP_LIBRARY_MAX];};
static void ap_library_reset(struct AppearanceLibrary *lib){
 for(int i=0;i<AP_LIBRARY_MAX;i++)ap_reset(&lib->slot[i]);
}
static int ap_library_save(struct AppearanceLibrary *lib,int i,const struct Appearance *profile){
 if(i<0||i>=AP_LIBRARY_MAX||ap_present(&lib->slot[i])||!ap_present(profile)||!ap_valid(profile))return 0;
 lib->slot[i]=*profile;lib->slot[i].revision=0;return 1;
}
static int ap_library_load(const struct AppearanceLibrary *lib,int i,u32 revision,struct Appearance *out){
 if(i<0||i>=AP_LIBRARY_MAX||!ap_present(&lib->slot[i])||!ap_valid(&lib->slot[i]))return 0;
 *out=lib->slot[i];out->revision=revision;return 1;
}
static int ap_library_delete(struct AppearanceLibrary *lib,int i){
 if(i<0||i>=AP_LIBRARY_MAX||!ap_present(&lib->slot[i]))return 0;
 ap_reset(&lib->slot[i]);return 1;
}
#endif
