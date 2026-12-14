/* Select actual eligible directed-road groups, never extrapolate weather to an
 * unqueried group. <=32 groups are exact; longer routes retain a representative
 * nearest the midpoint of each nominal-time stratum (from destination). */
#ifndef CLIO_PREDICTIVE_WEATHER_SAMPLE_H
#define CLIO_PREDICTIVE_WEATHER_SAMPLE_H
#define PW_CAP 32u
struct PwGroup {u32 suffix,part,pred; s32 lat,lon;u32 cls;};
struct PwSample {struct PwGroup groups[PW_CAP];u32 total,n,mask;int stratified;};
static void pw_begin(struct PwSample*s,u32 total){s->total=total;s->n=s->mask=0;s->stratified=0;}
static u32 pw_bin(const struct PwSample*s,const struct PwGroup*g){return (u32)(((unsigned long long)g->suffix*2u+g->part)*PW_CAP/(2ull*s->total));}
static unsigned long long pw_distance(const struct PwSample*s,const struct PwGroup*g,u32 bin){
 unsigned long long x=((unsigned long long)g->suffix*2u+g->part)*PW_CAP,y=(2ull*bin+1u)*s->total;return x>y?x-y:y-x;
}
static void pw_stratum(struct PwSample*s,const struct PwGroup*g){
 u32 bin=pw_bin(s,g);if(bin>=PW_CAP)return;u32 bit=1u<<bin;
 if(!(s->mask&bit)){s->mask|=bit;s->n++;s->groups[bin]=*g;}
 else if(pw_distance(s,g,bin)<pw_distance(s,&s->groups[bin],bin))s->groups[bin]=*g;
}
static int pw_add(struct PwSample*s,const struct PwGroup*g){
 if(!s->total||!g->part||g->suffix>s->total||g->part>s->total-g->suffix||g->cls>=8)return 0;
 if(!s->stratified&&s->n<PW_CAP){s->groups[s->n++]=*g;return 1;}
 if(!s->stratified){struct PwGroup old[PW_CAP];for(unsigned i=0;i<PW_CAP;i++)old[i]=s->groups[i];s->n=0;s->mask=0;s->stratified=1;for(unsigned i=0;i<PW_CAP;i++)pw_stratum(s,&old[i]);}
 pw_stratum(s,g);return 1;
}
static const struct PwGroup*pw_at(const struct PwSample*s,unsigned i){return i<PW_CAP&&(s->stratified?(s->mask&(1u<<i))!=0:i<s->n)?&s->groups[i]:0;}
#endif
