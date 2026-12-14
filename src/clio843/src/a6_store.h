/* Unified CPR2-v5 learning model. Two small checksummed alternating slots
 * per independent aggregate. No MOB1 binding, graph fingerprint, or old
 * experimental format decoder. Only committed journey aggregates are saved.
 * The previous valid slot is never overwritten while publishing a candidate. */
#ifndef CLIO_A6_STORE_H
#define CLIO_A6_STORE_H
#include "a6_estimator.h"
#include "predictive_residual.h"
#include "a6_revoke.h"
#define A6_STORE_BYTES (12u+A6_BYTES+4u)
#define A7_STORE_BYTES (12u+32u+8u*4u*8u+4u)
#define A6_STORE_MAGIC 0x31553641u /* A6U1 */
#define A7_STORE_MAGIC 0x31553741u /* A7U1 */
struct A6Slot {u32 generation;int index;};
static int a6_wire_read(const char*path,u8*b,unsigned n){
 long fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;
 long got=s_read((int)fd,b,n);u8 extra;long tail=s_read((int)fd,&extra,1),closed=s_close((int)fd);
 return got==(long)n&&tail==0&&!closed&&a6_get(b+4)!=0&&a6_get(b+8)==n&&a6_get(b+n-4)==a6_crc(b,n-4);
}
static int a6_wire_write(const char*path,const u8*b,unsigned n){
 return state_write_file(path,b,n)==1&&state_sync_dir();
}
static int a6_slot_read(const char*path,struct A6Model*m,u32*gen){
 u8 b[A6_STORE_BYTES];if(!a6_wire_read(path,b,sizeof b)||a6_get(b)!=A6_STORE_MAGIC||!a6_decode(m,a6_compat,A6_TOTAL,b+12,A6_BYTES))return 0;
 *gen=a6_get(b+4);return 1;
}
/* Choose newest valid generation. Equal generations cannot result from the
 * normal writer; conflicting copies fail closed (-1, explicit clear needed). */
static int a6_store_load(struct A6Model*m,struct A6Slot*s){
 *s=(struct A6Slot){0,-1};if(a6_purge_pending||a6_revoked())return 0;
 struct A6Model a,b;u32 ga=0,gb=0;int va=a6_slot_read(A6_FILE,&a,&ga),vb=a6_slot_read(A6_BACKUP,&b,&gb);
 if(!va&&!vb)return 0;
 if(va&&vb&&ga==gb){u8 wa[A6_BYTES],wb[A6_BYTES];a6_encode(&a,wa,sizeof wa);a6_encode(&b,wb,sizeof wb);for(unsigned i=0;i<sizeof wa;i++)if(wa[i]!=wb[i])return -1;}
 if(va&&(!vb||ga>=gb)){*m=a;*s=(struct A6Slot){ga,0};}else{*m=b;*s=(struct A6Slot){gb,1};}return 1;
}
static int a6_store_save(const struct A6Model*m,struct A6Slot*s){
 if(a6_purge_pending||a6_revoked()||s->generation==UINT32_MAX||!a6_graph_equal(m->graph,a6_compat)||m->kind!=A6_TOTAL)return 0;
 u8 b[A6_STORE_BYTES];if(!a6_encode(m,b+12,A6_BYTES))return 0;
 u32 gen=s->generation+1;int slot=s->index==0?1:0;
 a6_put(b,A6_STORE_MAGIC);a6_put(b+4,gen);a6_put(b+8,sizeof b);a6_put(b+sizeof b-4,a6_crc(b,sizeof b-4));
 if(!a6_wire_write(slot?A6_BACKUP:A6_FILE,b,sizeof b))return 0;
 *s=(struct A6Slot){gen,slot};return 1;
}
static int a7_moments_valid(const struct PrMoment w[8][4]){
 for(unsigned c=0;c<8;c++)for(unsigned k=0;k<4;k++){
  const struct PrMoment*m=&w[c][k];if(m->count?(m->ratio<PR_MIN||m->ratio>PR_MAX):m->ratio!=0)return 0;
  if(k<3&&m->count>w[c][3].count)return 0;
 }return 1;
}
static int a7_slot_read(const char*path,struct PrMoment w[8][4],u32*gen){
 u8 b[A7_STORE_BYTES];if(!a6_wire_read(path,b,sizeof b)||a6_get(b)!=A7_STORE_MAGIC||!a6_graph_equal(b+12,a6_compat))return 0;
 for(unsigned c=0;c<8;c++)for(unsigned k=0;k<4;k++){const u8*p=b+44+(c*4+k)*8;w[c][k]=(struct PrMoment){a6_get(p),a6_get(p+4)};}
 if(!a7_moments_valid(w))return 0;*gen=a6_get(b+4);return 1;
}
static int a7_store_load(struct PrMoment w[8][4],struct A6Slot*s){
 *s=(struct A6Slot){0,-1};if(pref.weather_off||a6_purge_pending||a7_purge_pending||a7_revoked())return 0;
 struct PrMoment a[8][4],b[8][4];u32 ga=0,gb=0;int va=a7_slot_read(A7_FILE,a,&ga),vb=a7_slot_read(A7_BACKUP,b,&gb);
 if(!va&&!vb)return 0;
 if(va&&vb&&ga==gb)for(unsigned c=0;c<8;c++)for(unsigned k=0;k<4;k++)if(a[c][k].ratio!=b[c][k].ratio||a[c][k].count!=b[c][k].count)return -1;
 int slot=va&&(!vb||ga>=gb)?0:1;for(unsigned c=0;c<8;c++)for(unsigned k=0;k<4;k++)w[c][k]=slot?b[c][k]:a[c][k];*s=(struct A6Slot){slot?gb:ga,slot};return 1;
}
static int a7_store_save(const struct PrMoment w[8][4],struct A6Slot*s){
 if(pref.weather_off||a6_purge_pending||a7_purge_pending||a7_revoked()||s->generation==UINT32_MAX||!a7_moments_valid(w))return 0;
 u8 b[A7_STORE_BYTES];u32 gen=s->generation+1;int slot=s->index==0?1:0;
 a6_put(b,A7_STORE_MAGIC);a6_put(b+4,gen);a6_put(b+8,sizeof b);for(unsigned i=0;i<32;i++)b[12+i]=a6_compat[i];
 for(unsigned c=0;c<8;c++)for(unsigned k=0;k<4;k++){u8*p=b+44+(c*4+k)*8;a6_put(p,w[c][k].ratio);a6_put(p+4,w[c][k].count);}
 a6_put(b+sizeof b-4,a6_crc(b,sizeof b-4));if(!a6_wire_write(slot?A7_BACKUP:A7_FILE,b,sizeof b))return 0;
 *s=(struct A6Slot){gen,slot};return 1;
}
#endif
