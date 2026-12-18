#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../clio843/src/appearance.h"
int main(void){struct Appearance p,q,r;ap_reset(&p);assert(ap_valid(&p));
 for(int i=0;i<AP_CUSTOM;i++){ap_preset(&p,i);assert(ap_valid(&p));p.revision=0x12345678u;char hex[AP_HEX+1];ap_to_hex(&p,hex);assert(ap_from_hex(&q,hex)&&q.revision==p.revision&&ap_equal(&p,&q));puts(hex);}
 for(int i=0;i<AP_CUSTOM;i++){
  ap_preset(&p,i);mp_start_custom(&p);assert(ap_valid(&p)&&ap_present(&p));
  u8 buf[AP_EXT_BYTES];int size=i?AP_EXT_BYTES:AP_LEGACY_EXT_BYTES;assert(ap_pack(&p,buf)==size);
  assert(ap_unpack(&q,buf,size)&&ap_equal(&q,&p)&&ap_match_preset(&q)==i);
  assert(!ap_unpack(&q,buf,AP_BYTES));
  for(int m=0;m<2;m++){assert(q.map.color[m][MP_FUTURE]!=q.map.color[m][MP_ROUTE]);assert((q.map.color[m][MP_FUTURE]==mp_future_default(m))==!i);}
  p.map.color[0][MP_FUTURE]=0x001f;p.map.color[1][MP_FUTURE]=0xffe0;
  assert(ap_pack(&p,buf)==AP_EXT_BYTES&&buf[0]==3);
  assert(ap_unpack(&q,buf,AP_EXT_BYTES)&&ap_equal(&p,&q));
  assert(!ap_unpack(&q,buf,AP_EXT_BYTES-1));
  buf[42]=3;assert(!ap_unpack(&q,buf,AP_EXT_BYTES));
  q.map.color[0][MP_FUTURE]=q.map.color[0][MP_LAND];assert(!ap_valid(&q));q=p;
  q.map.color[1][MP_ROUTE]=q.map.color[1][MP_LAND];assert(!ap_valid(&q));
 }
 struct AppearanceLibrary library;ap_library_reset(&library);
 ap_preset(&p,AP_GRAPHITE);p.revision=17;assert(ap_library_save(&library,0,&p));
 ap_preset(&p,AP_APEX);assert(ap_library_save(&library,1,&p));
 assert(!ap_library_save(&library,0,&p));
 assert(ap_library_load(&library,0,51,&q)&&q.revision==51&&ap_match_preset(&q)==AP_GRAPHITE);
 assert(ap_library_delete(&library,0)&&!ap_library_load(&library,0,51,&q));
 assert(ap_library_load(&library,1,52,&q)&&q.revision==52&&ap_match_preset(&q)==AP_APEX);
 /* Already deployed factory and Glacier-profile bytes still load. */
 assert(ap_from_hex(&r,"010178563412FFFFFFFFA30867195CAEA3088B096880906383088308FFFF5EE7CA19FFFFFF8EDAFCD77C"));
 r.color[0][AP_FOCUS]=r.color[0][AP_MENU];
 r.color[0][AP_FOCUS_TEXT]=r.color[0][AP_TEXT];
 assert(ap_valid(&r)); /* Legacy palettes remain valid without a marker. */
 ap_reset(&p);q=p;ap_preset(&q,2);assert(ap_accept(&p,&q)&&p.revision==1);assert(ap_accept(&p,&q)&&p.revision==1);r=q;ap_preset(&r,3);assert(!ap_accept(&p,&r));q=p;q.color[0][AP_TEXT]=q.color[0][AP_HUD];assert(!ap_accept(&p,&q));assert(p.revision==1);assert(!ap_from_hex(&p,"01"));return 0;}
