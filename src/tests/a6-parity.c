#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "../clio843/src/a6_estimator.h"
int main(void){
 struct A6Model m,saved;struct A6Journey j;struct A6Moment v;uint32_t ds;
 uint8_t graph[32]={1},other[32]={2},bytes[A6_BYTES];unsigned kind=0;char cmd;
 assert(a6_init(&m,graph,kind));a6_begin(&m,&j);
 while(scanf(" %c",&cmd)==1){
  if(cmd=='F'){assert(scanf("%u",&kind)==1);assert(a6_init(&m,graph,kind));a6_begin(&m,&j);}
  else if(cmd=='O'){struct A6Observation o;assert(scanf("%u%u%u%u%u%u%u%u%u",&o.cls,&o.base,&o.actual,&o.covered,&o.total,&o.moving,&o.slow,&o.stop,&o.unknown)==9);a6_stage(&m,&j,graph,&o);}
  else if(cmd=='C'){assert(a6_commit(&m,&j,graph));for(unsigned i=0;i<A6_NODES;i++){v=m.nodes[i];printf("N %u %u %u %u\n",v.ratio,v.event,v.delay,v.count);}a6_begin(&m,&j);}
  else if(cmd=='A'){a6_begin(&m,&j);}
  else if(cmd=='P'){unsigned cls,base;assert(scanf("%u%u",&cls,&base)==2);assert(a6_predict(&m,graph,cls,base,&v,&ds));printf("P %u %u %u %u %u\n",v.ratio,v.event,v.delay,v.count,ds);}
  else if(cmd=='S'){assert(a6_encode(&m,bytes,sizeof bytes));saved=m;assert(!a6_decode(&m,other,kind,bytes,sizeof bytes));assert(!memcmp(&m,&saved,sizeof m));assert(!a6_decode(&m,graph,kind,bytes,sizeof bytes-1));bytes[44]^=1;assert(!a6_decode(&m,graph,kind,bytes,sizeof bytes));bytes[44]^=1;assert(a6_decode(&m,graph,kind,bytes,sizeof bytes));assert(!memcmp(&m,&saved,sizeof m));for(unsigned i=0;i<sizeof bytes;i++)printf("%02x",bytes[i]);puts("");}
  else return 1;
 }
 return 0;
}
