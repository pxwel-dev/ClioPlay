#pragma once
/* Opt-in OEM Highway Signboards & Lane Guidance (guidance.cpg / CPG1).
 * Zero impact when guidance.cpg is absent. Pure 32-bit freestanding C, zero heap.
 * Country signboard colour profiles ported from Carminat signpost_li.txt. */

#define LG_FLAG_LANES 1u
#define LG_FLAG_SIGN  2u

#define LG_TIER_MWAY    0u
#define LG_TIER_PRIMARY 1u
#define LG_TIER_URBAN   2u

#define LG_SYM_AIRPORT  1u
#define LG_SYM_FERRY    2u
#define LG_SYM_SERVICES 4u
#define LG_SYM_MOTORWAY 8u

#define LG_LANE_LEFT   0x01u
#define LG_LANE_SLEFT  0x02u
#define LG_LANE_THRU   0x04u
#define LG_LANE_SRIGHT 0x08u
#define LG_LANE_RIGHT  0x10u
#define LG_LANE_UTURN  0x20u

#define LG_CACHE_SLOTS 16

struct CpgHdr {
 char magic[4];
 u16 ver,flags;
 u32 route_base_edges,route_geom_points,index_count,index_off,data_off;
};
struct CpgIdx { u32 base_arc,rec_off; };

struct LgRecord {
 u8 valid;
 u8 flags;       /* LG_FLAG_LANES | LG_FLAG_SIGN */
 u8 tier;        /* 0=Motorway, 1=Primary, 2=Urban */
 u8 symbols;     /* LG_SYM_* */
 u8 lane_count;  /* 0..8 */
 u8 lanes[8];
 char exit_ref[16];
 char shield_ref[20];
 char dest[64];
};

struct LgCacheEntry {
 u32 base_arc;
 u32 stamp;
 struct LgRecord rec;
};

static int lg_fd=-1,lg_ok=0;
static const u8*lg_index;
static u32 lg_index_bytes,lg_data_bytes;
static struct CpgHdr lg_hdr;
static struct LgCacheEntry lg_cache[LG_CACHE_SLOTS];
static u32 lg_cache_tick=1;
static struct LgRecord lg_active;
static int lg_active_man_idx=-1;
static u32 lg_active_in_arc=ROUTE_NOARC,lg_active_out_arc=ROUTE_NOARC;
static u8 lg_active_rec_mask=0;
static u32 lg_sign_at=0,lg_sign_sig=0;
static int lg_sign_live=0;

static int lg_saved_type,lg_saved_fork;
static void lg_passive_clear(void);
static void lg_signboard_reset_hold(void){
 lg_sign_at=0;lg_sign_sig=0;lg_sign_live=0;
}

static void lg_close(void){
 lg_passive_clear();
 if(lg_index){s_munmap((void*)lg_index,lg_index_bytes);lg_index=0;}
 if(lg_fd>=0){s_close(lg_fd);lg_fd=-1;}
 lg_ok=0;
 memzero(&lg_hdr,sizeof(lg_hdr));
 memzero(lg_cache,sizeof(lg_cache));
 lg_cache_tick=1;
 memzero(&lg_active,sizeof(lg_active));
 lg_active_man_idx=-1;
 lg_active_in_arc=lg_active_out_arc=ROUTE_NOARC;
 lg_signboard_reset_hold();
}

static void lg_build_path(char*out,u32 cap){
 const char*rp=atlas_ready?atlas_route_path:ROUTE_PATH;
 int slash=-1;
 for(int i=0;rp[i];i++)if(rp[i]=='/')slash=i;
 if(slash>=0&&(u32)(slash+14)<cap){
  for(int i=0;i<=slash;i++)out[i]=rp[i];
  out[slash+1]=0;
  appendstr(out,cap,"guidance.cpg");
 }else{
  copystr(out,cap,GUIDANCE_PATH);
 }
}

static int lg_open(void){
 lg_close();
 if(!routeok)return 0;
 char path[160];lg_build_path(path,sizeof(path));
 lg_fd=(int)s_open(path,O_RDONLY_,0);
 if(lg_fd<0)return 0;
 if(s_read(lg_fd,&lg_hdr,sizeof(lg_hdr))!=(long)sizeof(lg_hdr)){lg_close();return 0;}
 if(lg_hdr.magic[0]!='C'||lg_hdr.magic[1]!='P'||lg_hdr.magic[2]!='G'||lg_hdr.magic[3]!='1'||
    lg_hdr.ver!=1u||lg_hdr.route_base_edges!=rh.base_edges||lg_hdr.route_geom_points!=rh.geom_points||
    lg_hdr.index_count==0u){
  lg_close();return 0;
 }
 /* Map the compact sorted index once per region. A failed mapping falls
  * back to bounded reads, never to geometry offsets. */
 long size=s_lseek(lg_fd,0,SEEK_END_);
 if(size<0||lg_hdr.index_count>rh.base_edges||lg_hdr.index_off!=sizeof(lg_hdr)||
    lg_hdr.data_off>=(u32)size||lg_hdr.data_off<lg_hdr.index_off||
    lg_hdr.index_count>(lg_hdr.data_off-lg_hdr.index_off)/sizeof(struct CpgIdx)){
  lg_close();return 0;
 }
 lg_data_bytes=(u32)size-lg_hdr.data_off;
 lg_index_bytes=lg_hdr.data_off;
 lg_index=s_mmap2(0,lg_index_bytes,PROT_READ_,MAP_PRIVATE_,lg_fd,0);
 lg_ok=1;
 return 1;
}

static int lg_read_at(u32 off,void*buf,u32 len){
 if(lg_fd<0)return 0;
 if(s_lseek(lg_fd,(long)off,0)<0)return 0;
 return s_read(lg_fd,buf,len)==(long)len;
}

static int lg_fetch_arc(u32 base_arc,struct LgRecord*out){
 memzero(out,sizeof(*out));
 if(!lg_ok||base_arc>=lg_hdr.route_base_edges)return 0;
 for(int i=0;i<LG_CACHE_SLOTS;i++){
  if(lg_cache[i].stamp&&lg_cache[i].base_arc==base_arc){
   lg_cache[i].stamp=++lg_cache_tick;
   *out=lg_cache[i].rec;
   return out->valid;
  }
 }
 /* Binary search sorted CpgIdx table */
 u32 lo=0,hi=lg_hdr.index_count;
 int found=0;
 u32 rec_off=0;
 while(lo<hi){
  u32 mid=lo+((hi-lo)>>1);
  struct CpgIdx idx;
  if(lg_index)idx=((const struct CpgIdx*)(lg_index+lg_hdr.index_off))[mid];
  else if(!lg_read_at(lg_hdr.index_off+mid*(u32)sizeof(idx),&idx,(u32)sizeof(idx)))break;
  if(idx.base_arc==base_arc){found=1;rec_off=idx.rec_off;break;}
  if(idx.base_arc<base_arc)lo=mid+1u;else hi=mid;
 }
 if(found&&rec_off<lg_data_bytes){
  u8 raw[128];
  u32 pos=lg_hdr.data_off+rec_off;
  if(s_lseek(lg_fd,(long)pos,0)>=0){
   long n=s_read(lg_fd,raw,sizeof(raw));
   if(n>=2){
    u8 fl=raw[0],lc=raw[1];
    u32 p=2;
    out->flags=fl&(LG_FLAG_LANES|LG_FLAG_SIGN);
    out->tier=(fl>>2)&3u;
    out->symbols=(fl>>4)&15u;
    if((fl&LG_FLAG_LANES)&&lc>=2&&lc<=8&&p+lc<=(u32)n){
     out->lane_count=lc;
     for(u8 i=0;i<lc;i++)out->lanes[i]=raw[p++];
    }else{
     out->flags&=(u8)~LG_FLAG_LANES;
     p+=lc;
    }
    if((fl&LG_FLAG_SIGN)&&p<(u32)n){
     u8 el=raw[p++];
     if(p+el<=(u32)n){
      u8 cp=el<sizeof(out->exit_ref)-1u?el:(u8)(sizeof(out->exit_ref)-1u);
      for(u8 i=0;i<cp;i++)out->exit_ref[i]=(char)raw[p+i];
      out->exit_ref[cp]=0;p+=el;
     }
     if(p<(u32)n){
      u8 sl=raw[p++];
      if(p+sl<=(u32)n){
       u8 cp=sl<sizeof(out->shield_ref)-1u?sl:(u8)(sizeof(out->shield_ref)-1u);
       for(u8 i=0;i<cp;i++)out->shield_ref[i]=(char)raw[p+i];
       out->shield_ref[cp]=0;p+=sl;
      }
     }
     if(p<(u32)n){
      u8 dl=raw[p++];
      if(p+dl<=(u32)n){
       u8 cp=dl<sizeof(out->dest)-1u?dl:(u8)(sizeof(out->dest)-1u);
       for(u8 i=0;i<cp;i++)out->dest[i]=(char)raw[p+i];
       out->dest[cp]=0;p+=dl;
      }
     }
     if(!out->dest[0]&&!out->shield_ref[0])out->flags&=(u8)~LG_FLAG_SIGN;
    }
    if(out->flags)out->valid=1;
   }
  }
 }
 /* Insert into LRU slot (caches misses too so we never re-seek on untagged arcs) */
 int slot=0;
 u32 oldest=0xffffffffu;
 for(int i=0;i<LG_CACHE_SLOTS;i++){
  if(!lg_cache[i].stamp){slot=i;break;}
  if(lg_cache[i].stamp<oldest){oldest=lg_cache[i].stamp;slot=i;}
 }
 lg_cache[slot].base_arc=base_arc;
 lg_cache[slot].stamp=++lg_cache_tick;
 lg_cache[slot].rec=*out;
 return out->valid;
}

#include "road_guidance.h"
static u8 lg_recommended_mask(int man_type,int exit_num,int lht,const struct LgRecord*r){
 u8 primary=0,fallback=0;
 switch(man_type){
 case MAN_LEFT:case MAN_SHARP_LEFT: primary=LG_LANE_LEFT; fallback=LG_LANE_SLEFT; break;
 case MAN_SLIGHT_LEFT: primary=LG_LANE_SLEFT; fallback=LG_LANE_LEFT; break;
 case MAN_RIGHT:case MAN_SHARP_RIGHT: primary=LG_LANE_RIGHT; fallback=LG_LANE_SRIGHT; break;
 case MAN_SLIGHT_RIGHT: primary=LG_LANE_SRIGHT; fallback=LG_LANE_RIGHT; break;
 case MAN_UTURN: primary=LG_LANE_UTURN; fallback=LG_LANE_LEFT; break;
 case MAN_ROUNDABOUT:
  if(exit_num==1){primary=lht?LG_LANE_LEFT:LG_LANE_RIGHT;fallback=lht?LG_LANE_SLEFT:LG_LANE_SRIGHT;}
  else if(exit_num>=3){primary=lht?LG_LANE_RIGHT:LG_LANE_LEFT;fallback=LG_LANE_THRU;}
  else{primary=LG_LANE_THRU;fallback=LG_LANE_SLEFT|LG_LANE_SRIGHT;}
  break;
 default: primary=LG_LANE_THRU; fallback=LG_LANE_THRU; break;
 }
 if(!r||!(r->flags&LG_FLAG_LANES))return primary;
 for(u8 i=0;i<r->lane_count;i++)if(r->lanes[i]&primary)return primary;
 for(u8 i=0;i<r->lane_count;i++)if(r->lanes[i]&fallback)return fallback;
 return 0;
}

static int lg_passive(void){return !trip.active&&lg_free.valid&&!pref.passive_off&&!pref.signs_off&&gps.fix;}
static u32 lg_distance(void){return lg_passive()?lg_free.remaining+lg_free.dist:nav_man_m;}
/* Strip a leading road shield prefix (e.g. "A560 Altrincham Road" -> "Altrincham Road")
 * so we never repeat the shield badge as the destination line. */
static const char* lg_strip_shield_prefix(const char*name,const char*shield){
 if(!name||!name[0])return "";
 if(!shield||!shield[0])return name;
 const char*n=name,*s=shield;
 while(*n&&*s){
  unsigned char cn=(unsigned char)*n,cs=(unsigned char)*s;
  if(cn>='a'&&cn<='z')cn=(unsigned char)(cn-'a'+'A');
  if(cs>='a'&&cs<='z')cs=(unsigned char)(cs-'a'+'A');
  if(cn!=cs)return name;
  n++;s++;
 }
 if(*s)return name;
 if(*n==0)return "";
 if(*n==' '||*n=='-'||*n=='/'||*n==','){
  while(*n==' '||*n=='-'||*n=='/'||*n==',')n++;
  return n;
 }
 return name;
}
static void lg_fill_missing_dest(struct LgRecord*out,const struct LgRecord*rin,int hin){
 if(!(out->flags&LG_FLAG_SIGN)||out->dest[0])return;
 u32 dist=0;
 for(int k=nav_man_idx+2;k<route_n&&k<=nav_man_idx+5&&dist<=600u;k++){
  dist+=route_seg_m[k-1];
  struct LgRecord rnext;
  if(!lg_fetch_arc(route_seg_arc[k],&rnext))continue;
  if(!(rnext.flags&LG_FLAG_SIGN)||!rnext.dest[0])continue;
  int match=!out->shield_ref[0]||!rnext.shield_ref[0]||
            streq(rnext.shield_ref,out->shield_ref)||
            (out->exit_ref[0]&&streq(rnext.exit_ref,out->exit_ref));
  if(match){copystr(out->dest,sizeof(out->dest),rnext.dest);return;}
 }
 if(hin&&(rin->flags&LG_FLAG_SIGN)&&rin->dest[0]&&
    out->shield_ref[0]&&streq(rin->shield_ref,out->shield_ref)){
  copystr(out->dest,sizeof(out->dest),rin->dest);
  return;
 }
 if(!mapok||mh.maxlvl<6)return;
 u32 walk=0;
 for(int k=nav_man_idx+1;k<route_n&&k<=nav_man_idx+4&&walk<=450u;k++){
  if(k>nav_man_idx+1)walk+=route_seg_m[k-1];
  s32 plat=route_lat[k],plon=route_lon[k];
  if(k+1<route_n){plat=(plat+route_lat[k+1])/2;plon=(plon+route_lon[k+1])/2;}
  int tx=tile_div(plon,6),ty=tile_div(plat,6);
  u32 best=900;struct RoadGeomRef winner;memzero(&winner,sizeof(winner));
  for(int y=ty-1;y<=ty+1;y++)for(int x=tx-1;x<=tx+1;x++){
   if(map_tile_in_pack(6,x,y))scan_road_tile_mode(get_tile(6,x,y),plat,plon,&best,&winner,0);
  }
  if(!winner.valid)continue;
  struct Tile*t=get_tile(6,winner.tx,winner.ty);
  struct RoadCtx tmp;memzero(&tmp,sizeof(tmp));
  if(t&&read_road_meta(t,winner.mi,&tmp)&&tmp.street[0]){
   const char*clean=lg_strip_shield_prefix(tmp.street,out->shield_ref);
   if(clean[0]){copystr(out->dest,sizeof(out->dest),clean);return;}
  }
 }
}
static void lg_update_active(void){
 if(lg_passive()){lg_active=lg_free.sign;lg_active_man_idx=-2;lg_active_rec_mask=0;return;}
 if(!lg_ok||route_status!=R_READY||nav_man_type==MAN_NONE||nav_man_idx<1||nav_man_idx+1>=route_n){
  lg_active.valid=0;lg_active_man_idx=-1;return;
 }
 u32 in_p=route_seg_arc[nav_man_idx];
 u32 out_p=route_seg_arc[nav_man_idx+1];
 if(nav_man_idx==lg_active_man_idx&&in_p==lg_active_in_arc&&out_p==lg_active_out_arc&&lg_saved_type==nav_man_type&&lg_saved_fork==nav_fork)return;
 lg_saved_type=nav_man_type;lg_saved_fork=nav_fork;
 lg_active_man_idx=nav_man_idx;lg_active_in_arc=in_p;lg_active_out_arc=out_p;
 memzero(&lg_active,sizeof(lg_active));

 struct LgRecord rin,rout;
 int hin=lg_fetch_arc(in_p,&rin);
 int hout=lg_fetch_arc(out_p,&rout);
 /* Lanes come from incoming approach arc; signboard prefers outgoing exit arc then approach arc */
 if(hin&&(rin.flags&LG_FLAG_LANES)){
  lg_active.flags|=LG_FLAG_LANES;
  lg_active.lane_count=rin.lane_count;
  for(u8 i=0;i<rin.lane_count;i++)lg_active.lanes[i]=rin.lanes[i];
  lg_active.tier=rin.tier;
 }
 const struct LgRecord*sg=(hout&&(rout.flags&LG_FLAG_SIGN))?&rout:((!nav_fork&&hin&&(rin.flags&LG_FLAG_SIGN))?&rin:0);
 /* A through lane is not an instruction to take the adjacent exit. */
 if(sg){
  lg_active.flags|=LG_FLAG_SIGN;
  lg_active.tier=sg->tier;
  lg_active.symbols=sg->symbols;
  if(nav_fork!=FORK_KEEP||!hin||!rin.shield_ref[0])copystr(lg_active.exit_ref,sizeof(lg_active.exit_ref),sg->exit_ref);
  copystr(lg_active.shield_ref,sizeof(lg_active.shield_ref),sg->shield_ref);
  copystr(lg_active.dest,sizeof(lg_active.dest),sg->dest);
  lg_fill_missing_dest(&lg_active,&rin,hin);
 }
 if(lg_active.flags){
  lg_active.valid=1;
  lg_active_rec_mask=nav_fork==FORK_KEEP?LG_LANE_THRU:nav_fork==FORK_MERGE?0:lg_recommended_mask(nav_man_type,nav_man_exit,(region_flags&4)!=0,&lg_active);
 }
}

/* 24-Country Authentic OEM Signboard Colour Theme Table (Carminat signpost_li.txt) */
struct LgTheme {
 u16 board;
 u16 rim;
 u16 text;
 u16 shield_bg;
 u16 shield_fg;
 u16 shield_rim;
 u8 uppercase;
};

static int lg_iso(const char a,const char b){return region_iso[0]==a&&region_iso[1]==b;}

static struct LgTheme lg_country_theme(u8 tier,int night){
 struct LgTheme t;
 int green_mway=lg_iso('I','T')||lg_iso('C','H')||lg_iso('S','E')||lg_iso('G','R')||
                lg_iso('C','Z')||lg_iso('S','K')||lg_iso('F','I')||lg_iso('T','R')||
                lg_iso('R','U')||lg_iso('U','S')||lg_iso('C','A')||lg_iso('A','U')||lg_iso('J','P');
 t.uppercase=(u8)(lg_iso('I','T')||lg_iso('G','R')||lg_iso('I','E')||lg_iso('C','Z')||lg_iso('S','K'));

 if(tier==LG_TIER_URBAN){
  t.board=night?rgb(20,33,46):rgb(242,246,250);
  t.rim=night?rgb(120,150,176):rgb(46,66,86);
  t.text=night?rgb(245,250,255):rgb(16,32,44);
  t.shield_bg=night?rgb(38,62,86):rgb(32,54,74);
  t.shield_fg=rgb(255,255,255);
  t.shield_rim=t.rim;
  return t;
 }

 /* Primary trunk overrides: UK/IE green A-roads, DE/LU yellow Bundesstrasse, FR green RN */
 if(tier==LG_TIER_PRIMARY&&(lg_iso('G','B')||lg_iso('I','E'))){
  t.board=night?rgb(10,64,46):rgb(0,104,71);
  t.rim=rgb(245,250,250);
  t.text=rgb(255,255,255);
  t.shield_bg=night?rgb(6,44,31):rgb(0,78,53);
  t.shield_fg=rgb(255,214,56); /* Authentic UK primary yellow A-road number */
  t.shield_rim=rgb(255,214,56);
  return t;
 }
 if(tier==LG_TIER_PRIMARY&&(lg_iso('D','E')||lg_iso('L','U'))){
  t.board=night?rgb(168,128,16):rgb(242,190,20);
  t.rim=rgb(24,28,32);
  t.text=rgb(18,22,26);
  t.shield_bg=night?rgb(132,98,10):rgb(218,165,12);
  t.shield_fg=rgb(18,22,26);
  t.shield_rim=rgb(24,28,32);
  return t;
 }
 if(tier==LG_TIER_PRIMARY&&lg_iso('F','R')){
  t.board=night?rgb(10,66,44):rgb(0,107,63);
  t.rim=rgb(248,252,250);
  t.text=rgb(255,255,255);
  t.shield_bg=rgb(208,34,42); /* French red N-road cartouche */
  t.shield_fg=rgb(255,255,255);
  t.shield_rim=rgb(255,255,255);
  return t;
 }

 /* Motorway & default highway board (Blue vs Green per signpost_li.txt) */
 if(green_mway){
  t.board=night?rgb(10,66,44):rgb(0,107,63);
  t.shield_bg=night?rgb(6,46,30):rgb(0,82,48);
 }else{
  t.board=night?rgb(11,53,99):rgb(0,82,155);
  t.shield_bg=night?rgb(7,36,72):rgb(0,60,120);
 }
 t.rim=rgb(245,250,255);
 t.text=rgb(255,255,255);
 t.shield_fg=rgb(255,255,255);
 t.shield_rim=rgb(235,244,255);

 /* Country-specific road number shield overrides from signpost_li.txt */
 if(lg_iso('C','H')){t.shield_bg=rgb(208,24,36);t.shield_fg=rgb(255,255,255);}
 else if(lg_iso('D','K')){t.shield_bg=rgb(255,255,255);t.shield_fg=rgb(208,20,32);}
 else if(lg_iso('P','T')){t.shield_bg=rgb(255,255,255);t.shield_fg=rgb(16,20,24);}
 else if(lg_iso('N','O')){t.shield_bg=rgb(0,112,60);t.shield_fg=rgb(255,255,255);}
 else if(lg_iso('S','E')){t.shield_bg=rgb(0,82,155);t.shield_fg=rgb(255,255,255);}
 else if(lg_iso('F','R')&&tier==LG_TIER_MWAY){t.shield_bg=rgb(208,34,42);t.shield_fg=rgb(255,255,255);}
 return t;
}

static void lg_px(int x,int y,u16 col,int a){
 if(a<0)a=0;if(a>15)a=15;
 blend_pixel(x,y,col,a);
}

static void lg_rect(int x,int y,int w,int h,u16 col,int a){
 if(a<0)a=0;if(a>15)a=15;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++)blend_pixel(x+i,y+j,col,a);
}

static void lg_draw_lane_branch(int cx,int cy,u8 bit,u16 col,int a){
 if(bit==LG_LANE_THRU){
  lg_rect(cx-1,cy-5,2,13,col,a);
  /* Crisp upward arrowhead */
  lg_rect(cx-1,cy-8,2,1,col,a);
  lg_rect(cx-2,cy-7,4,1,col,a);
  lg_rect(cx-3,cy-6,6,1,col,a);
  lg_rect(cx-4,cy-5,8,1,col,a);
 }else if(bit==LG_LANE_LEFT||bit==LG_LANE_RIGHT){
  int s=(bit==LG_LANE_RIGHT)?1:-1;
  lg_rect(cx-1,cy-1,2,9,col,a);
  /* 90-degree elbow + horizontal arm */
  lg_rect(s>0?cx-1:cx-5,cy-3,6,2,col,a);
  int tip=cx+s*7;
  lg_px(tip,cy-2,col,a);lg_px(tip,cy-3,col,a);
  lg_rect(tip-s,cy-4,1,4,col,a);
  lg_rect(tip-s*2,cy-5,1,6,col,a);
  lg_rect(tip-s*3,cy-6,1,8,col,a);
 }else if(bit==LG_LANE_SLEFT||bit==LG_LANE_SRIGHT){
  int s=(bit==LG_LANE_SRIGHT)?1:-1;
  lg_rect(cx-1,cy+1,2,7,col,a);
  /* Smooth 45-degree diagonal branch */
  for(int k=0;k<5;k++){
   int dx=cx+s*k,dy=cy-k;
   lg_rect(dx-1,dy,2,2,col,a);
  }
  /* Crisp 45-degree triangular arrowhead */
  int tx=cx+s*6,ty=cy-6;
  lg_px(tx,ty,col,a);
  lg_px(tx-s,ty,col,a);lg_px(tx,ty+1,col,a);
  lg_px(tx-s*2,ty,col,a);lg_px(tx-s,ty+1,col,a);lg_px(tx,ty+2,col,a);
  lg_px(tx-s*3,ty,col,a);lg_px(tx-s*2,ty+1,col,a);lg_px(tx-s,ty+2,col,a);lg_px(tx,ty+3,col,a);
  lg_px(tx-s*4,ty,col,a);lg_px(tx-s*3,ty+1,col,a);lg_px(tx-s*2,ty+2,col,a);lg_px(tx-s,ty+3,col,a);lg_px(tx,ty+4,col,a);
 }else if(bit==LG_LANE_UTURN){
  lg_rect(cx+1,cy-3,2,11,col,a);
  lg_rect(cx-3,cy-5,5,2,col,a);
  lg_rect(cx-4,cy-3,2,6,col,a);
  /* Downward head */
  lg_rect(cx-6,cy+1,6,1,col,a);
  lg_rect(cx-5,cy+2,4,1,col,a);
  lg_rect(cx-4,cy+3,2,1,col,a);
 }
}

static void lg_draw_lane_cell(int cx,int cy,u8 mask,u8 rec_mask,int active,int alpha){
 u16 dim=theme_resolved?rgb(112,130,148):rgb(122,138,154);
 u16 hi=theme_resolved?map_label_primary():rgb(16,32,46);
 const u8 order[6]={LG_LANE_UTURN,LG_LANE_LEFT,LG_LANE_SLEFT,LG_LANE_THRU,LG_LANE_SRIGHT,LG_LANE_RIGHT};
 /* Pass 1: non-recommended branches dimmed */
 for(int i=0;i<6;i++){
  u8 b=order[i];
  if((mask&b)&&(!active||!(rec_mask&b)))lg_draw_lane_branch(cx,cy,b,rec_mask?dim:C_MUTED,((rec_mask?10:15)*alpha+128)/256);
 }
 /* Pass 2: recommended branches crisp bright on top */
 if(active){
  for(int i=0;i<6;i++){
   u8 b=order[i];
   if((mask&b)&&(rec_mask&b))lg_draw_lane_branch(cx,cy,b,hi,(15*alpha+128)/256);
  }
 }
}

static void lg_format_dest(char*out,u32 cap,const char*in,int upper){
 u32 j=0;
 for(u32 i=0;in[i]&&j+1<cap;i++){
  unsigned char c=(unsigned char)in[i];
  if(upper&&c>='a'&&c<='z')c=(unsigned char)(c-'a'+'A');
  out[j++]=(char)c;
 }
 out[j]=0;
}

static void lg_draw_symbol(int left,int top,u8 sym,u16 col){
 int x=left+3,y=top+3;
 if(sym&LG_SYM_AIRPORT){
  /* 9x9 crisp mini aircraft silhouette */
  lg_rect(x+4,y+1,1,7,col,15);
  lg_rect(x+1,y+4,7,1,col,15);
  lg_rect(x+2,y+3,5,1,col,13);
  lg_rect(x+3,y+7,3,1,col,14);
 }else if(sym&LG_SYM_FERRY){
  lg_rect(x+2,y+2,5,2,col,14);
  lg_rect(x+1,y+4,7,2,col,15);
  lg_rect(x+2,y+7,5,1,col,12);
 }else if(sym&LG_SYM_SERVICES){
  /* Reuse the map fuel silhouette at its native size with signboard ink. */
  const u8*fuel=poi_coverage[2];
  for(int row=0;row<16;row++)for(int col_px=0;col_px<16;col_px++){
   blend_pixel(left+col_px,top+row,col,fuel[row*16+col_px]);
  }
 }
}

static u32 lg_record_sig(const struct LgRecord*r){
 u32 h=2166136261u;
 h=(h^(u32)r->tier)*16777619u;
 h=(h^(u32)r->symbols)*16777619u;
 for(int i=0;r->exit_ref[i];i++)h=(h^(u8)r->exit_ref[i])*16777619u;
 h=(h^0xffu)*16777619u;
 for(int i=0;r->shield_ref[i];i++)h=(h^(u8)r->shield_ref[i])*16777619u;
 h=(h^0xfeu)*16777619u;
 for(int i=0;r->dest[i];i++)h=(h^(u8)r->dest[i])*16777619u;
 return h?h:1u;
}

static struct LgTheme lg_country_theme_for_iso(u8 tier,int night,char c0,char c1){
 char o0=region_iso[0],o1=region_iso[1];
 if(c0&&c1){region_iso[0]=c0;region_iso[1]=c1;}
 struct LgTheme t=lg_country_theme(tier,night);
 region_iso[0]=o0;region_iso[1]=o1;
 return t;
}

static int lg_signboard_prepare(u32 now,struct HudCard*road,int max_w,int*out_w,int*out_h){
 if(pref.signs_off||!lg_ok||screen!=SCR_MAP||freecam||modal!=MOD_NONE||rp_active||ts_active){
  lg_signboard_reset_hold();return 0;
 }
 if(!lg_passive()&&(!trip.active||trip.paused||!gps.fix||route_status!=R_READY||nav_man_type==MAN_NONE||nav_man_idx<0)){
  lg_signboard_reset_hold();return 0;
 }
 lg_update_active();
 int major=lg_active.tier<=LG_TIER_PRIMARY;
 u32 sign_max_m=lg_range(0,major);
 if(!lg_active.valid||!(lg_active.flags&LG_FLAG_SIGN)||lg_distance()>sign_max_m){
  lg_signboard_reset_hold();return 0;
 }
 /* Consecutive exits can have identical captions. Restart a brief hold
  * for a new junction without restarting on each distance update. */
 u32 sig=lg_record_sig(&lg_active)^(lg_passive()?lg_free.walk:lg_active_out_arc);
 if(sig!=lg_sign_sig){
  lg_sign_sig=sig;lg_sign_at=now;lg_sign_live=1;
 }
 if(!pref.brief_signs&&major)lg_sign_live=1;
 else if(now-lg_sign_at>=HUD_ROAD_NAME_MS)lg_sign_live=0;
 if(!lg_sign_live)return 0;

 struct LgTheme th=lg_country_theme(lg_active.tier,theme_resolved);
 char dest_buf[64];
 lg_format_dest(dest_buf,sizeof(dest_buf),lg_active.dest,th.uppercase);

 road->kind=HUD_ROAD_SIGNBOARD;
 road->flags=(int)((lg_active.tier&3u)|((lg_active.symbols&15u)<<4));
 road->value=(int)(((u32)(u8)region_iso[0]<<8)|(u32)(u8)region_iso[1]);
 copystr(road->tag,sizeof(road->tag),lg_active.shield_ref);
 copystr(road->badge,sizeof(road->badge),lg_active.exit_ref);
 copystr(road->title,sizeof(road->title),dest_buf);

 int sh_w=road->tag[0]?(ink_bounds(road->tag,0)->w+12):0;
 if(sh_w&&sh_w<28)sh_w=28;
 int ex_w=road->badge[0]?(ink_bounds(road->badge,0)->w+12):0;
 if(ex_w&&ex_w<24)ex_w=24;
 int sym_w=lg_active.symbols?16:0;
 int top_w=sh_w+(sh_w&&sym_w?5:0)+sym_w+((sh_w||sym_w)&&ex_w?8:0)+ex_w+18;
 if(major){
  append_nav_distance(road->detail,sizeof(road->detail),lg_distance());
  int need=ink_bounds(road->detail,0)->w+14;
  if(top_w+need<=max_w)top_w+=need;else road->detail[0]=0;
 }
 int dst_w=dest_buf[0]?(ink_bounds(dest_buf,1)->w+20):0;
 int w=top_w>dst_w?top_w:dst_w;
 if(w<126)w=126;
 if(w>max_w)w=max_w;
 *out_w=w;
 *out_h=dest_buf[0]?43:29;
 return 1;
}

enum { LG_SIGNBOARD_RADIUS=10, LG_SIGNBOARD_INSET=4 };

/* Draw the same ClioPlay frosted-glass backdrop tinted gently with the country's
 * authentic signboard hue so it blends seamlessly in both Light and Dark modes. */
static void lg_draw_signboard_glass(struct HudBox b,const struct HudCard*c){
 if(b.a>0)overlay_mark_rows(b.y,b.y+b.h);
 u8 tier=(u8)(c->flags&3u);
 char c0=(char)((c->value>>8)&0xff),c1=(char)(c->value&0xff);
 struct LgTheme th=lg_country_theme_for_iso(tier,theme_resolved,c0,c1);
 u16 base_tint=theme_resolved?rgb(13,21,33):rgb(247,251,255);
 u16 base_edge=theme_resolved?rgb(125,152,184):rgb(128,151,174);
 {base_tint=appearance_role(AP_HUD,base_tint);base_edge=C_BORDER;}
 u16 tint=base_tint,edge=base_edge;
 if(tier!=LG_TIER_URBAN){
  /* Subtle country hue tint into ClioPlay's frosted glass (strong enough for
   * immediate motorway blue / UK green / DE yellow recognition, restrained enough
   * to keep high legibility and native glass harmony in both Light & Dark). */
  tint=hud_mix16(base_tint,th.board,theme_resolved?6u:4u);
  u16 accent_edge=theme_resolved?hud_mix16(th.board,rgb(220,236,250),7u):th.board;
  edge=hud_mix16(base_edge,accent_edge,9u);
 }
 hud_glass_pill_shadow(b,edge,LG_SIGNBOARD_RADIUS,theme_resolved);
 hud_glass_surface_round(b,tint,edge,theme_resolved?12u:11u,0,1,LG_SIGNBOARD_RADIUS);
 hud_glass_top_bevel(b,edge,LG_SIGNBOARD_RADIUS,theme_resolved);
}

/* Ink-centred text inside any pill/row: guarantees zero characters touch edges. */
static void lg_center_ink(int x,int y,int w,int h,int face,const char*txt,u16 col){
 if(!txt||!txt[0]||w<4||h<4)return;
 char fit[193];fitted_text(fit,txt,face,w);
 struct Ink m=*ink_bounds(fit,face);
 int tx=x+(w-m.w)/2-m.l;
 int ty=y+(h-m.h)/2-m.t;
 label(tx,ty,face,fit,col,0);
}

static void lg_draw_signboard_content(struct HudBox b,const struct HudCard*c,int shift){
 u8 tier=(u8)(c->flags&3u);
 u8 syms=(u8)((c->flags>>4)&15u);
 char c0=(char)((c->value>>8)&0xff),c1=(char)(c->value&0xff);
 struct LgTheme th=lg_country_theme_for_iso(tier,theme_resolved,c0,c1);
 int a=hud_ink_alpha;if(a>15)a=15;if(a<=0)return;
 int has_dest=c->title[0]!=0;
 int pill_h=16;
 int ry=b.y+(has_dest?LG_SIGNBOARD_INSET+shift:(b.h-pill_h)/2);
 int rtl=ui_language_rtl();

 int sh_w=c->tag[0]?(ink_bounds(c->tag,0)->w+12):0;
 if(sh_w&&sh_w<28)sh_w=28;
 int ex_w=c->badge[0]?(ink_bounds(c->badge,0)->w+12):0;
 if(ex_w&&ex_w<24)ex_w=24;
 int sym_w=syms?16:0;
 int max_row=b.w-16;
 if(sh_w+ex_w+sym_w+8>max_row&&ex_w){
  int room=max_row-sh_w-sym_w-8;
  if(room<22)ex_w=0;else if(ex_w>room)ex_w=room;
 }

 int rx=b.x+8;
 /* 1. Authentic country-coloured road shield pill (M60, A57(M), A1, B9) */
 if(c->tag[0]&&sh_w>0){
  int bx=rtl?(b.x+b.w-8-sh_w):rx;
  u16 sbg=(tier==LG_TIER_PRIMARY&&(c0=='G'&&c1=='B'))?(theme_resolved?rgb(10,74,50):rgb(0,96,64)):th.shield_bg;
  hud_glass_surface_round((struct HudBox){bx,ry,sh_w,pill_h,a*17},sbg,th.shield_rim,12u,0,1,LG_SIGNBOARD_RADIUS-LG_SIGNBOARD_INSET);
  lg_center_ink(bx+2,ry+1,sh_w-4,pill_h-2,0,c->tag,th.shield_fg);
  if(!rtl)rx+=sh_w+5;
 }
 /* 2. Optional facility symbol (Airport / Ferry / Services) */
 if(syms){
  int ix=rtl?(b.x+b.w-8-(sh_w?sh_w+5:0)-sym_w):rx;
  hud_glass_surface_round((struct HudBox){ix,ry,sym_w,pill_h,a*17},theme_resolved?0x10e4:0xf7be,th.shield_rim,8u,0,1,LG_SIGNBOARD_RADIUS-LG_SIGNBOARD_INSET);
  lg_draw_symbol(ix,ry,syms,map_label_primary());
 }
 if(c->detail[0]){
  int start=b.x+8+(rtl?ex_w:sh_w+sym_w+(sym_w?5:0));
  int end=b.x+b.w-8-(rtl?sh_w+sym_w+(sym_w?5:0):ex_w);
  if(end-start>=ink_bounds(c->detail,0)->w+4)lg_center_ink(start,ry,end-start,pill_h,0,c->detail,th.text);
 }
 /* 3. Exit badge pill on opposite corner (J12, J68) */
 if(c->badge[0]&&ex_w>0){
  int ex=rtl?(b.x+8):(b.x+b.w-8-ex_w);
  u16 ebg=theme_resolved?hud_mix16(rgb(26,38,54),th.board,5u):hud_mix16(rgb(232,240,248),th.board,4u);
  u16 erim=theme_resolved?hud_mix16(rgb(138,162,188),th.board,6u):hud_mix16(rgb(112,136,160),th.board,7u);
  hud_glass_surface_round((struct HudBox){ex,ry,ex_w,pill_h,a*17},ebg,erim,8u,0,1,LG_SIGNBOARD_RADIUS-LG_SIGNBOARD_INSET);
  lg_center_ink(ex+2,ry+1,ex_w-4,pill_h-2,0,c->badge,map_label_primary());
 }
 /* 4. Ink-centred destination line cleanly inside bottom half of card */
 if(has_dest){
  int dy=b.y+21+shift,dh=17,avail=b.w-16;
  int face=(width(c->title,1)<=avail)?1:0;
  lg_center_ink(b.x+8,dy,avail,dh,face,c->title,map_label_primary());
 }
}

/* Lookahead-safe 320 ms fade/slide tween for the frosted-glass Lane Guidance
 * Strip stacked cleanly above HC_TURN, mirrored automatically with
 * pref.bottom_swap. Caches the last visible lane geometry so exiting Nav Mode
 * into Explore, MAP Hub, Diversion, or Settings smoothly fades out with zero
 * hard cut, and returning to Nav Mode smoothly fades back in. */
enum { LG_HUD_FADE_MS = 320 };
struct LgHudCache {
 u8 valid, count, rec_mask, lanes[8];
 int lx, ly, lw, lh;
};
static struct LgHudCache lg_hud_cache;
static int lg_hud_from = 0, lg_hud_to = 0;
static u32 lg_hud_at = 0;
static u16 lg_hud_delay = 0;

static int lg_hud_alpha_raw(u32 now){
 u32 age = now - lg_hud_at;
 if(age <= lg_hud_delay)return lg_hud_from;
 u32 dur = lg_hud_delay && lg_hud_delay < LG_HUD_FADE_MS ? (LG_HUD_FADE_MS - lg_hud_delay) : LG_HUD_FADE_MS;
 int q = hud_ease(age - lg_hud_delay, dur);
 return q == 256 ? lg_hud_to : hud_lerp(lg_hud_from, lg_hud_to, q);
}

static int lg_hud_animating(u32 now){
 if(lg_hud_from == lg_hud_to)return 0;
 return now - lg_hud_at < LG_HUD_FADE_MS || (s32)(menu_presented_at - lg_hud_at) < LG_HUD_FADE_MS;
}

static void lg_hud_reset(void){
 memzero(&lg_hud_cache, sizeof(lg_hud_cache));
 lg_hud_from = lg_hud_to = 0;
 lg_hud_at = 0;
 lg_hud_delay = 0;
}

static void lg_hud_settle(u32 now){
 lg_hud_from = lg_hud_to;
 lg_hud_at = now - LG_HUD_FADE_MS;
 lg_hud_delay = 0;
 if(!lg_hud_to)lg_hud_cache.valid = 0;
}

enum {LG_HUD_GAP=6,LG_HUD_H=26};

static int lg_hud_eligible(void){
 return !ts_active && pref.lane_guidance && lg_ok &&
            screen == SCR_MAP && !sheet_page && !freecam && modal == MOD_NONE && !rp_active &&
            (lg_passive()||(trip.active && !trip.paused && gps.fix && route_status == R_READY &&
            nav_man_type != MAN_NONE && nav_man_idx >= 0));
}

static void lg_hud_refresh(void){
 if(lg_hud_eligible())lg_update_active();
}

/* The requested lane position is independent of the space occupied by GPS. */
static int lg_hud_lane_y(void){
 if(!lg_hud_eligible()||lg_active_man_idx!=(lg_passive()?-2:nav_man_idx)||!lg_active.valid||
    !(lg_active.flags&LG_FLAG_LANES)||lg_active.lane_count<2)return 0;
 u32 lane_max_m=lg_range(1,lg_active.tier<=LG_TIER_PRIMARY);
 if(lg_distance()>lane_max_m)return 0;
 int next_h=hud_next_turn_height();
 return HUD_BOTTOM_Y-(next_h?next_h+HUD_TURN_NEXT_GAP:0)-LG_HUD_GAP-LG_HUD_H;
}

static void lg_hud_prepare(u32 now){
 lg_hud_refresh();
 int ly=lg_hud_lane_y();
 int want=ly!=0;
 if(want){
  int left_side = pref.map_right;
  int top_clear = 42;
  int top_card_id = HC_STATUS;
  if(hud_tween[top_card_id].seen && hud_tween[top_card_id].target.box.a > 0){
   int bot = hud_tween[top_card_id].target.box.y + hud_tween[top_card_id].target.box.h + LG_HUD_GAP;
   if(bot > top_clear)top_clear = bot;
  }
  int n = (int)lg_active.lane_count;
  if(n > 8)n = 8;
  int cw = 21;
  int lw = n * cw + 10;
  if(lw < 56)lw = 56;
  if(lw > 184)lw = 184;
  if(ly >= top_clear){
   int lx = left_side ? HUD_BOTTOM_MARGIN : (W - HUD_BOTTOM_MARGIN - lw);
   lg_hud_cache.valid = 1;
   lg_hud_cache.count = (u8)n;
   lg_hud_cache.rec_mask = lg_active_rec_mask;
   for(int i = 0; i < n; i++)lg_hud_cache.lanes[i] = lg_active.lanes[i];
   lg_hud_cache.lx = lx; lg_hud_cache.ly = ly; lg_hud_cache.lw = lw; lg_hud_cache.lh = LG_HUD_H;
  }else want = 0;
 }
 int target = want ? 256 : 0;
 if(target != lg_hud_to){
  lg_hud_from = lg_hud_alpha_raw(now);
  lg_hud_to = target;
  lg_hud_at = now;
  lg_hud_delay = 0;
 }
 if(!want && lg_hud_alpha_raw(now) == 0)lg_hud_cache.valid = 0;
}

static struct HudBox lg_hud_pose(u32 now){
 int raw = lg_hud_alpha_raw(now);
 if(!raw || !lg_hud_cache.valid)return (struct HudBox){0};
 int ts_a = ts_active ? 256 - hud_ease(now - ts_opened_ms, 320u) : 256;
 struct HudBox b={lg_hud_cache.lx,lg_hud_cache.ly+hud_lerp(4,0,raw),
  lg_hud_cache.lw,lg_hud_cache.lh,(raw*ts_a+128)>>8};
 struct HudBox next=hud_pose(&hud_tween[HC_TURN_NEXT],now);
 if(next.a&&b.y+b.h+LG_HUD_GAP>next.y)b.y=next.y-b.h-LG_HUD_GAP;
 /* Keep clearance against the animated cards, including while GPS grows
  * back to full height and the outgoing lane strip is still fading. */
 const struct HudTween*clock=&hud_tween[HC_CLOCK];
 struct HudBox top[]={hud_pose(clock,now),hud_status_pose(now)};
 for(int i=0;i<2;i++){
  struct HudBox t=top[i];
  if(!t.a||t.x>=b.x+b.w||b.x>=t.x+t.w)continue;
  int space=b.y-t.y-t.h-LG_HUD_GAP;
  if(space<0){b.a=0;break;}
  if(i==0&&space<LG_HUD_GAP&&clock->from.h!=clock->target.box.h&&now-clock->position_at<320u)
   b.a=b.a*space/LG_HUD_GAP;
 }
 return b;
}

static void lg_draw_strip(struct HudBox b){
 int alpha=b.a;
 if(!alpha)return;
 int n = (int)lg_hud_cache.count;
 int cw = 21;
 int lx=b.x,ly=b.y,lw=b.w,lh=b.h;
 dash_glass(b,0);
 int start_x = lx + (lw - n * cw) / 2;
 for(int i = 0; i < n; i++){
  int cx = start_x + i * cw + cw / 2;
  int act = (lg_hud_cache.lanes[i] & lg_hud_cache.rec_mask) != 0;
  lg_draw_lane_cell(cx, ly + 12, lg_hud_cache.lanes[i], lg_hud_cache.rec_mask, act, alpha);
  if(act)lg_rect(start_x + i * cw + 3, ly + lh - 3, cw - 6, 2, C_CYAN, (15 * alpha + 128) / 256);
  if(i + 1 < n){
   int sx = start_x + (i + 1) * cw;
   lg_rect(sx, ly + 5, 1, lh - 10, C_BORDER, (9 * alpha + 128) / 256);
  }
 }
}
static void lg_draw_hud(u32 now){lg_draw_strip(lg_hud_pose(now));}

#ifdef HOST_TEST
static void lg_set_test_record(const struct LgRecord*r,u8 rec_mask){
 if(!r){lg_active.valid=0;lg_ok=0;lg_signboard_reset_hold();lg_hud_reset();return;}
 lg_ok=1;
 lg_saved_type=nav_man_type;lg_saved_fork=nav_fork;lg_active=*r;
 lg_active.valid=1;
 lg_active_man_idx=nav_man_idx;
 lg_active_in_arc=(nav_man_idx>=0&&nav_man_idx<route_n)?route_seg_arc[nav_man_idx]:ROUTE_NOARC;
 lg_active_out_arc=(nav_man_idx>=0&&nav_man_idx+1<route_n)?route_seg_arc[nav_man_idx+1]:ROUTE_NOARC;
 lg_active_rec_mask=rec_mask?rec_mask:lg_recommended_mask(nav_man_type,nav_man_exit,(region_flags&4)!=0,&lg_active);
 lg_sign_sig=0; /* Trigger a fresh HUD_ROAD_NAME_MS hold window on next prepare */
}
#endif
