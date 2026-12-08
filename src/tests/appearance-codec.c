#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../clio843/src/appearance.h"
int main(void){struct Appearance p,q,r;ap_reset(&p);assert(ap_valid(&p));
 for(int i=0;i<4;i++){ap_preset(&p,i);assert(ap_valid(&p));p.revision=0x12345678u;char hex[AP_HEX+1];ap_to_hex(&p,hex);assert(ap_from_hex(&q,hex)&&q.revision==p.revision&&ap_equal(&p,&q));puts(hex);}
 ap_reset(&p);q=p;ap_preset(&q,2);assert(ap_accept(&p,&q)&&p.revision==1);assert(ap_accept(&p,&q)&&p.revision==1);r=q;ap_preset(&r,3);assert(!ap_accept(&p,&r));q=p;q.color[0][AP_TEXT]=q.color[0][AP_HUD];assert(!ap_accept(&p,&q));assert(p.revision==1);assert(!ap_from_hex(&p,"01"));return 0;}
