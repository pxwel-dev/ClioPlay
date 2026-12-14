#include "../a6_sha256.h"
#include "monocypher-ed25519.h"
#include "puff.h"

#define UPDATE_MAX 1572864u
#define UPDATE_RAW 3145728u
static const u8 update_key[32]={
#include "public.inc"
};
static int update_hash(const u8 *data,u32 size,const u8 *expected){
 struct A6Hash h;
 u8 digest[32];
 a6_hash_init(&h);
 while(size){
  u32 n=size>32768?32768:size;
  a6_hash_update(&h,data,n);
  data+=n;size-=n;update_feed();
 }
 a6_hash_final(&h,digest);
 return !crypto_verify32(digest,expected);
}
static u32 update_version(void){
 u32 v=0,part=0;
 for(const char *s=CLIOPLAY_VERSION;*s;s++){
  if(*s=='.'){v=(v<<8)|part;part=0;}
  else part=part*10+*s-'0';
 }
 return (v<<8)|part;
}
#define UPDATE_FULL 0x31555043u /* CPU1 */
#define UPDATE_DIFF 0x31445043u /* CPD1 */
#define UPDATE_TABLE (UPDATE_RAW/16u)

// Both wire formats bind the target layout, version, wire hash and final
// runtime hash. On disk a delta retains this signed header plus the complete
// verified output. No previous slot or chain of patches is needed at boot.
static u32 update_layout(const u8 *p,u32 bytes){
 if(bytes<152||p[7]!=!MAP_ANTIALIAS)return 0;
 if(rd32u(p)!=UPDATE_FULL&&rd32u(p)!=UPDATE_DIFF)return 0;
 u32 version=((u32)p[4]<<16)|(p[5]<<8)|p[6];
 if(version<=update_version()||crypto_ed25519_check(p+88,update_key,p,88))return 0;
 u32 total=0;
 for(int i=0;i<3;i++){
  u32 n=rd32u(p+12+4*i);
  if(!n||n>UPDATE_RAW-total)return 0;
  total+=n;
 }
 return total;
}
static int update_inflate(const u8 *src,u32 size,u8 *dst,u32 expected){
 unsigned long packed=size,raw=expected;
 return !puff(dst,&raw,src,&packed)&&raw==expected&&packed==size;
}
