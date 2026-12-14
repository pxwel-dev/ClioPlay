#include <stdio.h>
#include <string.h>
#include "../clio843/src/driving_estimator.h"
int main(void){
 struct DeState s[8];struct DeStage t[8];unsigned f=0,c,b,a,cov,total,k,u;char cmd;
 memset(t,0,sizeof t);for(c=0;c<8;c++)de_init(&s[c]);
 while(scanf(" %c",&cmd)==1){
  if(cmd=='F'){if(scanf("%u",&f)!=1||f>7)return 1;memset(t,0,sizeof t);for(c=0;c<8;c++)de_init(&s[c]);}
  else if(cmd=='O'){if(scanf("%u%u%u%u%u%u%u",&c,&b,&a,&cov,&total,&k,&u)!=7||c>=8)return 2;de_stage(&s[c],&t[c],f,b,a,de_quality(cov,total,k,u));}
  else if(cmd=='C'){for(c=0;c<8;c++){de_commit(&s[c],&t[c],f);printf("%u %u %u %u\n",s[c].ratio,s[c].mass,s[c].count,de_factor(&s[c]));}memset(t,0,sizeof t);}
  else return 3;
 }
 return 0;
}
