/* Host bridge only; callbacks model an already validated restriction graph. */
#include <stddef.h>
#include "../clio843/src/g8e_recovery.h"
#define FIX_MAX 300u
struct G8Fixture {uint32_t nstate,narc,nedge,nsrc;int32_t lat[FIX_MAX];uint32_t src[FIX_MAX],length[FIX_MAX],cost[FIX_MAX],from[FIX_MAX],to[FIX_MAX],arc[FIX_MAX];int32_t endlat;uint32_t invalid;};
static int sources(void*v,uint32_t arc,uint32_t*out,uint32_t*n){struct G8Fixture*f=v;if(arc>=f->narc||f->nsrc>*n)return 0;*n=f->nsrc;for(uint32_t i=0;i<*n;i++)out[i]=f->src[i];return 1;}
static int lat(void*v,uint32_t id,int32_t*out){struct G8Fixture*f=v;if(id>=f->nstate)return 0;*out=f->lat[id];return 1;}
static int incoming_count(void*v,uint32_t id,uint32_t*out){struct G8Fixture*f=v;if(id>=f->nstate)return 0;*out=0;for(uint32_t i=0;i<f->nedge;i++)if(f->to[i]==id)(*out)++;return 1;}
static int incoming(void*v,uint32_t id,uint32_t idx,uint32_t*fr,uint32_t*arc){struct G8Fixture*f=v;for(uint32_t i=0;i<f->nedge;i++)if(f->to[i]==id){if(idx){idx--;continue;}*fr=f->from[i];*arc=f->arc[i];return *fr<f->nstate&&*arc<f->narc&&!f->invalid;}return 0;}
static int length(void*v,uint32_t id,uint32_t*out){struct G8Fixture*f=v;if(id>=f->narc)return 0;*out=f->length[id];return 1;}
static int end_lat(void*v,uint32_t id,int32_t*out){struct G8Fixture*f=v;if(id>=f->narc)return 0;*out=f->endlat;return 1;}
static int cost(void*v,uint32_t id,uint32_t*out){struct G8Fixture*f=v;if(id>=f->narc)return 0;*out=f->cost[id];return 1;}
static int turn(void*v,uint32_t a,uint32_t b,uint32_t*out){struct G8Fixture*f=v;if(a>=f->narc||b>=f->narc)return 0;*out=(a*7u+b*3u)%3u;return 1;}
int fixture_recover(struct G8Fixture*f,const struct G8Fix*a,const struct G8Fix*b,const struct G8Fix*p,const struct G8Fix*n,struct G8Workspace*w){if(f->nstate>FIX_MAX||f->narc>FIX_MAX||f->nedge>FIX_MAX||f->nsrc>FIX_MAX)return G8_INVALID;struct G8Graph g={f,sources,lat,incoming_count,incoming,length,end_lat,cost,turn};return g8_recover(&g,a,b,p,n,w);}
int fixture_motion(const struct G8Fix*a,const struct G8Fix*b,const struct G8Fix*p,const struct G8Fix*n,struct G8Motion*m){return g8_motion(a,b,p,n,m);}
uint32_t fixture_occ(const struct G8Workspace*w,uint32_t arc){return g8_occupancy(w,arc);}
uint32_t fixture_exp(uint64_t x){return g8_exp(x);}
