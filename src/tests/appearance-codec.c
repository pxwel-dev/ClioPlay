#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../clio843/src/appearance.h"
int main(void){struct Appearance p,q,r;ap_reset(&p);assert(ap_valid(&p));
 for(int i=0;i<AP_CUSTOM;i++){ap_preset(&p,i);assert(ap_valid(&p));p.revision=0x12345678u;char hex[AP_HEX+1];ap_to_hex(&p,hex);assert(ap_from_hex(&q,hex)&&q.revision==p.revision&&ap_equal(&p,&q));puts(hex);}
 for(int i=0;i<AP_CUSTOM;i++){
  ap_preset(&p,i);mp_start_custom(&p);assert(ap_valid(&p)&&ap_present(&p));
  u8 buf[AP_EXT_BYTES];int size=i?AP_V3_BYTES:AP_LEGACY_EXT_BYTES;assert(ap_pack(&p,buf)==size);
  assert(ap_unpack(&q,buf,size)&&ap_equal(&q,&p)&&ap_match_preset(&q)==i);
  assert(!ap_unpack(&q,buf,AP_BYTES));
  for(int m=0;m<2;m++){assert(q.map.color[m][MP_FUTURE]!=q.map.color[m][MP_ROUTE]);assert((q.map.color[m][MP_FUTURE]==mp_future_default(m))==!i);}
  p.map.color[0][MP_FUTURE]=0x001f;p.map.color[1][MP_FUTURE]=0xffe0;
  for(int m=0;m<2;m++)for(int k=MP_ALTERNATE;k<MP_ROLES;k++){u16*c=p.map.color[m];c[k]=mp_overlay_default(c,m,k);}
  assert(ap_pack(&p,buf)==AP_V3_BYTES&&buf[0]==3);
  assert(ap_unpack(&q,buf,AP_V3_BYTES)&&ap_equal(&p,&q));
  assert(!ap_unpack(&q,buf,AP_V3_BYTES-1));
  buf[42]=3;assert(!ap_unpack(&q,buf,AP_V3_BYTES));
  q.map.color[0][MP_FUTURE]=q.map.color[0][MP_LAND];assert(!ap_valid(&q));q=p;
  q.map.color[1][MP_ROUTE]=q.map.color[1][MP_LAND];assert(!ap_valid(&q));
 }
 ap_preset(&p,0);mp_start_custom(&p);p.map.color[0][MP_ALTERNATE]=31;p.map.color[1][MP_TRAFFIC]=63488;
 u8 raw[AP_EXT_BYTES];assert(ap_valid(&p)&&ap_pack(&p,raw)==91&&raw[0]==4);
 assert(ap_unpack(&q,raw,91)&&ap_equal(&p,&q)&&!ap_unpack(&q,raw,90));
 p.map.color[0][MP_TRAFFIC]=31;assert(!ap_valid(&p));
 for(int i=0;i<AP_CUSTOM;i++)for(int j=0;j<AP_CUSTOM;j++){
  ap_reset(&p);ap_select(&p,0,ap_palette(i,0));ap_select(&p,1,ap_palette(j,1));
  char hex[AP_HEX+1];ap_to_hex(&p,hex);assert(ap_from_hex(&q,hex));
  assert(ap_mode_id(&q,0)==i&&ap_mode_id(&q,1)==j);
  for(int m=0;m<2;m++){
   u16 c[MP_ROLES];mp_resolve(&q,m,c);assert(mp_valid(c,m));
   for(int k=0;k<MP_ROLES;k++)assert(c[k]==mp_presets[m?j:i][m][k]);
  }
 }
 struct AppearanceLibrary library;ap_library_reset(&library);
 ap_preset(&p,AP_SCENIC);p.revision=17;assert(ap_library_save(&library,0,&p));
 ap_preset(&p,AP_MEGANE);assert(ap_library_save(&library,1,&p));
 assert(!ap_library_save(&library,0,&p));
 assert(ap_library_load(&library,0,51,&q)&&q.revision==51&&ap_match_preset(&q)==AP_SCENIC);
 assert(ap_library_delete(&library,0)&&!ap_library_load(&library,0,51,&q));
 assert(ap_library_load(&library,1,52,&q)&&q.revision==52&&ap_match_preset(&q)==AP_MEGANE);
 /* Retired v5.3.2 presets reset cleanly to Factory while preserving revision,
  * whereas all current presets and user-edited custom palettes stay intact. */
 static const char*const retired_hex[]={
  "010178563412DFEFDFF7A30867195CAEA3088B096880D263A408C408FFFF5EE7CA19FFFFFF8EDAFCD77C",
  "010178563412BCFFDDFFA3086719D4F6A30821598069A993A118C220FFFF5EE72159FFFF6EFEEBFDCDBC",
  "0101785634127FFFBFFFA30867193FDEA308AC38EE50748B64188518FFFF5EE7EC38FFFF1FDE7FE558A4",
  "010178563412BFF77EEFC410093AB8ADC310E93146218F6BC3100521DFF77BC68B4AFFFF1DDFBFF77384",
  "0101785634129EFFDEFF8228A759F7F56228C58884684EB342208228BEFF5AEEA460FFFFF5FCF8FD4EB3",
  "010178563412DDEFDEF743116632D6C6431145122322CD7C02094311DDF719CF6622FFFF55AF72D7CF74",
  "010178563412DEEFDFF766096A32DAA666098C020902935CE4004609FFEF3CBF8B12FFFF3B67DD9F765D",
  "010178563412DCF7FDFF2121444231CF4121A0422032E884E2102321FCF737DF623AFFFFEAD7F2EF2A95",
  "010178563412BFEFDFF7E7100B323FAE08113212E091366CA6080811BFF7FED6EF19FFFF3F9ECEFD576C"
 };
 for(unsigned i=0;i<sizeof(retired_hex)/sizeof(retired_hex[0]);i++){
  assert(ap_from_hex(&r,retired_hex[i]));
  assert(ap_reset_retired(&r)==1&&!r.enabled&&r.revision==0x12345678u&&ap_match_preset(&r)==AP_FACTORY);
  assert(ap_reset_retired(&r)==0);
 }
 for(int i=0;i<AP_CUSTOM;i++){ap_preset(&r,i);assert(ap_reset_retired(&r)==0&&ap_match_preset(&r)==i);}
 /* Saved v5.3.3 built-in cabin palettes upgrade cleanly to their refreshed v5.3.4 counterparts. */
 static const char*const v533_hex[]={
  "010178563412BDFFDEFF8118E549AEFD6018C0A92081EBA3200861107BFF73C50149BCFF25FCA3FBA68A",
  "010178563412BDF7FEFFC218064266FE6108E0592031EA8B400881107AFFD3C5804196FF66FEE3FD868B",
  "010178563412DFE7FFF7E4002922FC6EE4004A028801313C410062009FB71A76E901FFDFBE36FF46D213",
  "0101785634129FEFDFFFC5100B327EC6C51085806470B36B420083085FE79BA5AB29DFF72FFB8FFB335B"
 };
 for(int i=0;i<AP_CUSTOM-1;i++){
  assert(ap_from_hex(&r,v533_hex[i]));
  assert(ap_reset_retired(&r)==1&&r.enabled&&r.revision==0x12345678u&&ap_match_preset(&r)==i+1);
  assert(ap_reset_retired(&r)==0);
 }
 ap_preset(&r,AP_CLIO_ORANGE);r.color[1][AP_ACCENT]^=1;assert(ap_valid(&r)&&ap_reset_retired(&r)==0&&ap_mode_id(&r,1)==AP_CUSTOM);
 /* Already deployed factory bytes still load. */
 assert(ap_from_hex(&r,"010178563412FFFFFFFFA30867195CAEA3088B096880906383088308FFFF5EE7CA19FFFFFF8EDAFCD77C"));
 r.color[0][AP_FOCUS]=r.color[0][AP_MENU];
 r.color[0][AP_FOCUS_TEXT]=r.color[0][AP_TEXT];
 assert(ap_valid(&r)); /* Legacy palettes remain valid without a marker. */
 ap_reset(&p);q=p;ap_preset(&q,2);assert(ap_accept(&p,&q)&&p.revision==1);assert(ap_accept(&p,&q)&&p.revision==1);r=q;ap_preset(&r,3);assert(!ap_accept(&p,&r));q=p;q.color[0][AP_TEXT]=q.color[0][AP_HUD];assert(!ap_accept(&p,&q));assert(p.revision==1);assert(!ap_from_hex(&p,"01"));return 0;}
