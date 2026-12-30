/* High-impact contextual dashboard widgets: Quick Go / Active Journey,
 * Trip Computer, Nearby / Pit Stop, and Quick Controls.
 * Pure freestanding integer C, zero heap allocation, 18-language Unicode. */
#pragma once
#include "dashboard_intel.h"

enum { DASH_GO_MAX=12, DASH_TURN_MAX=6 };
static struct {
 int valid, cat, route;
 s32 lat, lon;
 u32 rev,scan;
} dash_nearby_cache;

struct DashGoItem {
 char name[113];
 s32 lat, lon;
 u8 kind; /* 0=suggested, 1=favourite, 2=recent */
};
static int dash_go_items(struct DashGoItem out[DASH_GO_MAX]){
 int n=0;
 struct SavedPlace sug;
 if(suggested_place(&sug)&&sug.name[0]){
  copystr(out[n].name,sizeof(out[n].name),sug.name);
  out[n].lat=sug.lat;out[n].lon=sug.lon;out[n].kind=0;n++;
 }
 for(int i=0;i<nfaves&&n<DASH_GO_MAX;i++){
  int dup=0;
  for(int j=0;j<n;j++)if(iabs32(out[j].lat-faves[i].lat)<80&&iabs32(out[j].lon-faves[i].lon)<120){dup=1;break;}
  if(dup)continue;
  copystr(out[n].name,sizeof(out[n].name),faves[i].name);
  out[n].lat=faves[i].lat;out[n].lon=faves[i].lon;out[n].kind=1;n++;
 }
 for(int i=0;i<nrecents&&n<DASH_GO_MAX;i++){
  int dup=0;
  for(int j=0;j<n;j++)if(iabs32(out[j].lat-recents[i].lat)<80&&iabs32(out[j].lon-recents[i].lon)<120){dup=1;break;}
  if(dup)continue;
  copystr(out[n].name,sizeof(out[n].name),recents[i].name);
  out[n].lat=recents[i].lat;out[n].lon=recents[i].lon;out[n].kind=2;n++;
 }
 return n;
}

/* Cached upcoming turn scanner for the active Journey widget.
 * Recomputed only when route_head, route_n, or route revision changes. */
struct DashTurnItem {
 u8 type, exit, fork;
 u32 dist_m;
};
static struct {
 int valid, head, n, count, after;
 u32 rev;
 struct DashTurnItem item[DASH_TURN_MAX];
} dash_turns;

static const char* dash_turn_label(const struct DashTurnItem*t,char buf[64]){
 if(t->fork==FORK_MERGE)return ui_tr("Merge");
 if(t->fork==FORK_EXIT)return ui_tr(t->type==MAN_SLIGHT_LEFT?"Exit left":"Exit right");
 if(t->fork)return ui_tr(t->type==MAN_SLIGHT_LEFT?"Keep left":"Keep right");
 if(t->type==MAN_ROUNDABOUT){
  if(!t->exit)return ui_tr("Roundabout");
  copystr(buf,64,ui_tr("Take exit "));append_int(buf,64,t->exit);return buf;
 }
 switch(t->type){
 case MAN_SLIGHT_LEFT:return ui_tr("Slight left");
 case MAN_LEFT:return ui_tr("Turn left");
 case MAN_SHARP_LEFT:return ui_tr("Sharp left");
 case MAN_SLIGHT_RIGHT:return ui_tr("Slight right");
 case MAN_RIGHT:return ui_tr("Turn right");
 case MAN_SHARP_RIGHT:return ui_tr("Sharp right");
 case MAN_UTURN:return ui_tr("U-turn");
 default:return ui_tr("Arrive");
 }
}
static void dash_turns_refresh(void){
 if(!dash_journey()){dash_turns.valid=0;dash_turns.count=0;return;}
 /* Anchor the lookahead to the last instruction actually on screen.
  * Distances alone cannot distinguish close turns or roundabout exits. */
 int after=route_head;
 if(dash_card(HC_TURN)->box.a&&nav_man_idx>after&&nav_man_idx<route_n){
  after=nav_man_idx;
  if(dash_card(HC_TURN_NEXT)->box.a&&nav_next_idx>after&&nav_next_idx<route_n)after=nav_next_idx;
 }
 if(dash_turns.valid&&dash_turns.after==after&&dash_turns.head==route_head&&dash_turns.n==route_n&&dash_turns.rev==traffic_route_revision)return;
 dash_turns.valid=1;dash_turns.after=after;dash_turns.head=route_head;dash_turns.n=route_n;dash_turns.rev=traffic_route_revision;
 dash_turns.count=0;
 if(route_n-route_head<3)return;
 int pos=after,has_last=0;
 u32 cum=0,last_cum=0;
 u8 last_type=MAN_NONE;
 int limit=route_head+2048;
 if(limit>route_n-1)limit=route_n-1;
 struct CprBase first;
 if(after==route_head&&nav_round_info(route_head+1,&first)&&(first.flags&4)){
  int exits=0,idx=0;
  if(nav_round_scan_ex(route_head,1,&exits,&idx)){
   dash_turns.item[dash_turns.count++]=(struct DashTurnItem){MAN_ROUNDABOUT,(u8)exits,0,0};
   has_last=1;last_cum=0;last_type=MAN_ROUNDABOUT;
   pos=idx;
  }
 }
 for(int i=route_head+1;i<=pos&&i<limit;i++)
  cum=sat_add32(cum,nav_seg_m(route_lat[i-1],route_lon[i-1],route_lat[i],route_lon[i]));
 for(int i=pos+1;i<limit&&dash_turns.count<DASH_TURN_MAX-1;i++){
  cum=sat_add32(cum,nav_seg_m(route_lat[i-1],route_lon[i-1],route_lat[i],route_lon[i]));
  u32 in=route_seg_phys[i],out=route_seg_phys[i+1];
  if(in==ROUTE_NOARC||out==ROUTE_NOARC)continue;
  if(route_seg_arc[i]!=route_seg_arc[i+1]){
   struct CprBase a,b;
   if(nav_round_info(i,&a)&&nav_round_info(i+1,&b)){
    int exits=0,idx=0;
    if(!(a.flags&4)&&(b.flags&4)&&nav_round_scan_ex(i,0,&exits,&idx)){
     dash_turns.item[dash_turns.count++]=(struct DashTurnItem){MAN_ROUNDABOUT,(u8)exits,0,cum};
     for(int j=i+1;j<=idx&&j<route_n;j++)cum=sat_add32(cum,nav_seg_m(route_lat[j-1],route_lon[j-1],route_lat[j],route_lon[j]));
     has_last=1;last_cum=cum;last_type=MAN_ROUNDABOUT;
     i=idx;pos=idx;continue;
    }
    if((a.flags|b.flags)&4)continue;
    int fk=0,ft=lg_fork_turn(route_seg_arc[i],route_seg_arc[i+1],&a,&b,&fk);
    if(ft){
     u32 gap=has_last?cum-last_cum:1000u;
     if(!has_last||(gap>=30u&&(ft!=last_type||gap>=80u))){
      dash_turns.item[dash_turns.count++]=(struct DashTurnItem){(u8)ft,0,(u8)fk,cum};
      has_last=1;last_cum=cum;last_type=(u8)ft;
     }
     pos=i;continue;
    }
   }
  }
  int t=nav_turn_type(nav_turn_delta_from(i,pos));
  if(in==out&&t!=MAN_UTURN)continue;
  if(t!=MAN_NONE){
   u32 gap=has_last?cum-last_cum:1000u;
   if(!has_last||(gap>=30u&&(t!=last_type||gap>=80u))){
    dash_turns.item[dash_turns.count++]=(struct DashTurnItem){(u8)t,0,0,cum};
    has_last=1;last_cum=cum;last_type=(u8)t;
   }
   pos=i;
  }
 }
 if(dash_turns.count<DASH_TURN_MAX){
  dash_turns.item[dash_turns.count++]=(struct DashTurnItem){MAN_NONE,0,0,route_path_m()};
 }
}

static void dash_nearby_ensure(void){
 int route=dash_journey();
 s32 lat=0,lon=0;
 int has=nearby_origin(&lat,&lon);
 if(!has){dash_nearby_cache.valid=0;return;}
 /* Re-scan only when category, route state, or position bucket (~110m) changes. */
 if(dash_nearby_cache.valid&&dash_nearby_cache.scan==nearby_scan_id&&dash_nearby_cache.cat==dash_nearby_cat&&
    dash_nearby_cache.route==route&&dash_nearby_cache.rev==traffic_route_revision&&
    iabs32(lat-dash_nearby_cache.lat)<110&&iabs32(lon-dash_nearby_cache.lon)<160&&
    nearby_category==dash_nearby_cat)return;
 dash_nearby_cache.valid=1;
 dash_nearby_cache.cat=dash_nearby_cat;
 dash_nearby_cache.route=route;
 dash_nearby_cache.lat=lat;
 dash_nearby_cache.lon=lon;
 dash_nearby_cache.rev=traffic_route_revision;
 nearby_scan(dash_nearby_cat);dash_nearby_cache.scan=nearby_scan_id;
}
static int dash_nearby_row_count(void){
 dash_nearby_ensure();
 return dash_nearby_cache.valid?nearby_count:0;
}

static void dash_format_clock_hm(char out[8],int mins){
 if(mins<0)mins=0;
 mins%=1440;
 out[0]=(char)('0'+mins/60/10);out[1]=(char)('0'+mins/60%10);
 out[2]=':';
 out[3]=(char)('0'+mins%60/10);out[4]=(char)('0'+mins%60%10);
 out[5]=0;
}
static void dash_solar_strip(struct HudBox b,int y,int h,int right_pad){
 int dawn=-1,dusk=-1;
 if(solar_theme_resolve(&dawn,&dusk)!=SOLAR_OK)return;
 char sr[8],ss[8];
 dash_format_clock_hm(sr,dawn);
 dash_format_clock_hm(ss,dusk);
 int half=(b.w-12-right_pad)/2;
 if(y>b.y+4)dash_rule(b,y);
 dash_divider(b.x+6+half,y+6,h-12);
 dash_metric(b.x+6,y,half,h,ui_tr("Sunrise"),sr,dash_accent());
 dash_metric(b.x+6+half,y,half,h,ui_tr("Sunset"),ss,C_WHITE);
}

/* --- Widget Renderers --- */
static void dash_card_go(struct HudBox b,u32 now){
 int x=b.x+8,y=b.y,w=b.w-16;
 int header=b.h>=140?30:21;
 dash_line(x+2,y,w-4,header,dash_fit(ui_tr("Quick Go"),w-4,header>26?3:1),ui_tr("Quick Go"),dash_accent());
 dash_rule(b,y+header);
 struct DashGoItem items[DASH_GO_MAX];
 int total=dash_go_items(items);
 if(!total){
  call_text(x,y+header,w,b.h-header-24,1,ui_tr("No saved places"),C_MUTED);
  call_text(x,y+b.h-24,w,18,0,ui_tr("MAP: Trips"),dash_accent());
  return;
 }
 if(dash_go_sel>=total)dash_go_sel=total-1;
 if(dash_go_sel<0)dash_go_sel=0;
 int span=b.h-header-4,capacity=span/(b.h<140?21:26);
 if(capacity<1)capacity=1;
 int visible=total>capacity?capacity:total;
 struct DashScroll list=dash_scroll_begin(DASH_CARD_NAV,dash_go_sel,total,visible,y+header+2,span,now);
 int tw=w-(total>visible?6:0);
 for(int i=0;i<list.end;i++){
  int idx=list.first+i,sel=idx==dash_go_sel;
  int ty=y+header+2+span*i/visible-list.shift;
  int rh=span*(i+1)/visible-span*i/visible-2;
  int light=dash_row_light(idx,dash_go_sel,now);
  if(light)round_rect(x,ty,tw,rh,6,C_ACTIVE,(15*light+8)/16);
  else if(i>0&&idx-1!=dash_go_sel)round_rect(x+8,ty-2,tw-16,1,0,C_BORDER,6);
  u16 ink=hud_mix16(C_WHITE,C_ACTIVE_TEXT,light);
  u16 tag_col=sel?ink:(items[idx].kind==0?dash_accent():C_MUTED);
  const char*nm=place_display_name(items[idx].name);
  const char*tag=items[idx].kind==0?ui_tr("Suggested"):items[idx].kind==1?ui_tr("Favourites"):ui_tr("Recents");
  if(rh>=34){
   dash_line(x+8,ty+2,tw-16,17,1,nm,ink);
   dash_line(x+8,ty+18,tw-16,13,0,tag,tag_col);
  }else{
   int hpad=tw<170?5:8;
   int badge_w=items[idx].kind==0?width(tag,0)+(tw<170?4:8):0;
   if(badge_w>tw/2)badge_w=0;
   dash_line(x+hpad,ty,tw-2*hpad-badge_w,rh,1,nm,ink);
   if(badge_w)dash_line(x+tw-badge_w-(tw<170?3:2),ty,badge_w,rh,0,tag,tag_col);
  }
 }
 dash_scroll_end(list);
 if(total>visible){
  int thumb=span*visible/total;if(thumb<6)thumb=6;
  int off=(span-thumb)*list.offset/((total-visible)*256);
  round_rect(b.x+b.w-8,y+header+2,2,span,1,C_BORDER,6);
  round_rect(b.x+b.w-8,y+header+2+off,2,thumb,1,dash_accent(),15);
 }
}

static void dash_card_journey(struct HudBox b){
 int x=b.x+8,y=b.y,w=b.w-16;
 const struct TripTarget*cur=trip_current();
 const char*dest=cur&&cur->name[0]?place_display_name(cur->name):ui_tr("Destination");
 /* Live Upcoming Turns List */
 dash_turns_refresh();
 int header=b.h>=136?28:b.h>=96?22:18;
 char stop_tag[16]="";
 if(trip.count>1){append_int(stop_tag,sizeof(stop_tag),trip.active_idx+1);appendstr(stop_tag,sizeof(stop_tag),"/");append_int(stop_tag,sizeof(stop_tag),trip.count);}
 int sw=stop_tag[0]?width(stop_tag,0)+6:0;
 dash_line(x+2,y,w-4-sw,header,dash_fit(ui_tr("Upcoming turns"),w-4-sw,header>24?3:header>20?1:0),ui_tr("Upcoming turns"),dash_accent());
 if(sw)dash_line(x+w-sw,y,sw,header,0,stop_tag,C_MUTED);
 dash_rule(b,y+header);
 int total=dash_turns.count;
 if(!total){
  call_text(x,y+header,w,b.h-header,1,dest,C_WHITE);return;
 }
 int span=b.h-header-4,cap=span/(b.h<140?20:22);
 if(cap<1)cap=1;
 int visible=total>cap?cap:total;
 for(int i=0;i<visible;i++){
  int ty=y+header+2+span*i/visible;
  int rh=y+header+2+span*(i+1)/visible-ty-2;
  if(i>0)round_rect(x+28,ty-1,w-32,1,0,C_BORDER,6);
  const struct DashTurnItem*t=&dash_turns.item[i];
  char lb[64]="",db[32]="";
  const char*txt=t->type==MAN_NONE?dest:dash_turn_label(t,lb);
  if(t->type==MAN_NONE)append_miles_hud(db,sizeof(db),t->dist_m);
  else append_nav_distance(db,sizeof(db),t->dist_m);
  int cy=ty+rh/2;
  if(t->type!=MAN_NONE){
   struct HudCard stub={0};
   stub.kind=t->type;stub.value=t->exit;stub.flags=(region_flags&4)?1:0;
   hud_draw_turn_small(x+12,cy,&stub);
  }else{
   gps_ring((x+12)*8,cy*8,44,20,dash_accent(),15);
   gps_ring((x+12)*8,cy*8,16,0,C_WHITE,15);
  }
  int dw=width(db,0)+4;
  dash_line(x+26,ty,w-28-dw,rh,1,txt,i==0?C_WHITE:C_MUTED);
  dash_line(x+w-dw,ty,dw,rh,0,db,i==0?dash_accent():C_MUTED);
 }
}

static void dash_card_trip(struct HudBox b,int page,int pages){
 int right_pad=pages>1?8:0;
 int x=b.x+6,y=b.y,w=b.w-12-right_pad;
 if(page){
  /* Page 2: Altitude + Last Trip Summary */
  int header=b.h>=136?28:20;
  dash_line(x+4,y,w-8,header,dash_fit(ui_tr("Last trip"),w-8,header>24?3:1),ui_tr("Last trip"),dash_accent());
  dash_rule(b,y+header);
  char alt[24]="--",mov[24]="--";
  if(gps.fix&&gps.alt_valid)gps_altitude_text(alt,sizeof(alt),gps.alt_dm);
  ts_format_duration(mov,sizeof(mov),ts_live.cur.moving_s);
  int avail=b.h-header;
  int top_h=avail>=120?48:avail>=105?42:37,half=w/2;
  dash_divider(x+half,y+header+6,top_h-12);
  dash_metric(x,y+header,half,top_h,ui_tr("Altitude"),alt,dash_accent());
  dash_metric(x+half,y+header,w-half,top_h,ui_tr("Moving"),mov,C_WHITE);
  int ly=y+header+top_h;
  dash_rule(b,ly);
  if(!ts_last.valid){
   call_text(x+4,ly,w-8,b.y+b.h-ly,1,ui_tr("No previous trip"),C_MUTED);
   return;
  }
  int rem_h=b.y+b.h-ly;
  const char*dn=ts_last.dest_name[0]?place_display_name(ts_last.dest_name):ui_tr("Last trip");
  int nh=rem_h>=54?(rem_h>=82?24:19):0;
  if(nh){dash_line(x+4,ly+(rem_h>=82?4:1),w-8,nh,1,dn,C_WHITE);ly+=nh+(rem_h>=82?4:1);rem_h=b.y+b.h-ly;}
  char ld[24]="",lt[24]="";
  append_miles_hud(ld,sizeof(ld),ts_last.dist_m);
  ts_format_duration(lt,sizeof(lt),ts_last.dur_s);
  dash_divider(x+half,ly+5,rem_h-10);
  dash_metric(x,ly,half,rem_h,ui_tr("Distance"),ld,C_WHITE);
  dash_metric(x+half,ly,w-half,rem_h,ui_tr("Duration"),lt,C_WHITE);
  return;
 }
 /* Page 1: Live Trip Computer 2x2 Grid (+ Moving/Stopped strip when tall) */
 int header=b.h>=140?28:b.h>=96?22:17;
 int moving=gps.fix&&gps.mph10>=15;
 dash_line(x+4,y,w-20,header,dash_fit(ui_tr("Trip computer"),w-20,header>24?3:header>20?1:0),ui_tr("Trip computer"),dash_accent());
 gps_ring((x+w-8)*8,(y+header/2)*8,24,0,moving?dash_green():C_MUTED,moving?15:7);
 dash_rule(b,y+header);
 int foot_h=b.h-header>=100?22:0;
 int grid_h=b.h-header-foot_h;
 int r1=grid_h/2,r2=grid_h-r1,half=w/2;
 char dist[24]="",dur[24]="",avg[24]="",mx[24]="";
 append_miles_hud(dist,sizeof(dist),ts_live.cur.dist_m);
 ts_format_duration(dur,sizeof(dur),ts_live.cur.dur_s);
 ts_format_speed(avg,sizeof(avg),ts_live.cur.avg_mph10);
 ts_format_speed(mx,sizeof(mx),ts_live.cur.max_mph10);
 int y1=y+header,y2=y1+r1;
 dash_divider(x+half,y1+6,r1-12);
 dash_metric(x,y1,half,r1,ui_tr("Distance"),dist,C_WHITE);
 dash_metric(x+half,y1,w-half,r1,ui_tr("Duration"),dur,C_WHITE);
 dash_rule(b,y2);
 dash_divider(x+half,y2+6,r2-12);
 dash_metric(x,y2,half,r2,ui_tr("Avg speed"),avg,dash_accent());
 dash_metric(x+half,y2,w-half,r2,ui_tr("Max speed"),mx,C_WHITE);
 if(foot_h){
  u32 stop_s=ts_live.cur.dur_s>ts_live.cur.moving_s?ts_live.cur.dur_s-ts_live.cur.moving_s:0u;
  char ms[20]="",ss[20]="",line[80]="";
  if(ts_live.cur.moving_s)ts_format_duration(ms,sizeof(ms),ts_live.cur.moving_s);
  else copystr(ms,sizeof(ms),"0 min");
  if(stop_s)ts_format_duration(ss,sizeof(ss),stop_s);
  else copystr(ss,sizeof(ss),"0 min");
  copystr(line,sizeof(line),ui_tr("Moving"));appendstr(line,sizeof(line)," ");appendstr(line,sizeof(line),ms);
  appendstr(line,sizeof(line),"  ·  ");appendstr(line,sizeof(line),ui_tr("Stopped"));appendstr(line,sizeof(line)," ");appendstr(line,sizeof(line),ss);
  if(width(line,0)>w-4){
   char mc[16]="",sc[16]="";
   u32 mm=(ts_live.cur.moving_s+30u)/60u,sm=(stop_s+30u)/60u;
   if(mm>=60u){append_int(mc,sizeof(mc),(int)(mm/60u));appendstr(mc,sizeof(mc),"h");if(mm%60u){append_int(mc,sizeof(mc),(int)(mm%60u));appendstr(mc,sizeof(mc),"m");}}
   else{append_int(mc,sizeof(mc),(int)mm);appendstr(mc,sizeof(mc),"m");}
   if(sm>=60u){append_int(sc,sizeof(sc),(int)(sm/60u));appendstr(sc,sizeof(sc),"h");if(sm%60u){append_int(sc,sizeof(sc),(int)(sm%60u));appendstr(sc,sizeof(sc),"m");}}
   else{append_int(sc,sizeof(sc),(int)sm);appendstr(sc,sizeof(sc),"m");}
   copystr(line,sizeof(line),ui_tr("Moving"));appendstr(line,sizeof(line)," ");appendstr(line,sizeof(line),mc);
   appendstr(line,sizeof(line)," · ");appendstr(line,sizeof(line),ui_tr("Stopped"));appendstr(line,sizeof(line)," ");appendstr(line,sizeof(line),sc);
  }
  int fy=y2+r2;
  dash_rule(b,fy);
  call_text(x+2,fy,w-4,foot_h,0,line,C_MUTED);
 }
}

static void dash_card_nearby(struct HudBox b,u32 now){
 int x=b.x+8,y=b.y,w=b.w-16;
 if(dash_nearby_pick){
  if(!trip.active){dash_nearby_pick=0;}
  else{
   int header=b.h<126?24:28;
   char dist[32]="";append_nearby_route_label(dist,sizeof(dist),&dash_nearby_pick_poi);
   int dw=dist[0]?width(dist,0)+6:0;
   dash_line(x+2,y,w-4-dw,header,header>24?3:1,place_display_name(dash_nearby_pick_poi.name),C_WHITE);
   if(dw)dash_line(x+w-dw,y,dw,header,0,dist,dash_accent());
   dash_rule(b,y+header);
   int gap=6,avail=b.h-header-12;
   int bh=(avail-gap)/2;
   if(bh>42)bh=42;
   if(bh<22)bh=22;
   int total_h=2*bh+gap;
   int top=y+header+(b.h-header-total_h)/2;
   static const char*const opts[2]={"Add as stop","Route as new"};
   for(int i=0;i<2;i++){
    int by=top+i*(bh+gap);
    int light=dash_row_light(i,dash_nearby_pick_sel,now);
    if(light)round_rect(x,by,w,bh,8,C_ACTIVE,(15*light+8)/16);
    u16 base_ink=hud_mix16(C_WHITE,C_MUTED,6u);
    u16 ink=hud_mix16(base_ink,C_ACTIVE_TEXT,light);
    call_text(x+6,by,w-12,bh,bh>=32?3:1,ui_tr(opts[i]),ink);
   }
   return;
  }
 }
 int compact=b.h<150;
 int header=compact?0:25;
 if(header){
  const char*title=dash_journey()&&nearby_scope==NEARBY_SCOPE_ROUTE?ui_tr("Along route"):ui_tr("Nearby");
  dash_line(x+2,y,w-4,header,3,title,dash_accent());
 }
 int poi_n=dash_nearby_row_count();
 if(dash_nearby_sel>=poi_n)dash_nearby_sel=poi_n?poi_n-1:0;
 if(dash_nearby_sel<0)dash_nearby_sel=0;
 int tab_y=y+(header?header:5),tab_h=compact?23:25;
 const char*labels[NEARBY_CAT_COUNT];
 for(int c=0;c<NEARBY_CAT_COUNT;c++)labels[c]=nearby_cat_title(c);
 x+=dash_tabs(DASH_CARD_NEARBY,x,tab_y,w,tab_h,dash_nearby_cat,NEARBY_CAT_COUNT,labels,now);
 int list_y=tab_y+tab_h+(compact?3:5),span=b.y+b.h-list_y-2;
 if(!poi_n){
  call_text(x,list_y,w,span,1,ui_tr(dash_journey()?"No places along route":"No places nearby"),C_MUTED);
  return;
 }
 int cap=span/(compact?21:25);if(cap<1)cap=1;
 int visible=poi_n>cap?cap:poi_n;
 struct DashScroll list=dash_scroll_begin(DASH_CARD_NEARBY,dash_nearby_sel,poi_n,visible,list_y,span,now);
 int tw=w-(poi_n>visible?6:0);
 for(int i=0;i<list.end;i++){
  int idx=list.first+i,sel=idx==dash_nearby_sel;
  int ty=list_y+span*i/visible-list.shift;
  int rh=span*(i+1)/visible-span*i/visible-2;
  int light=dash_row_light(idx,dash_nearby_sel,now);
  if(light)round_rect(x,ty,tw,rh,6,C_ACTIVE,(15*light+8)/16);
  else if(i>0&&idx-1!=dash_nearby_sel)round_rect(x+8,ty-2,tw-16,1,0,C_BORDER,6);
  char dist[32]="";append_nearby_route_label(dist,sizeof(dist),&nearby_pois[idx]);
  int dw=width(dist,0)+4;
  u16 ink=hud_mix16(C_WHITE,C_ACTIVE_TEXT,light);
  dash_line(x+6,ty,tw-12-dw,rh,1,place_display_name(nearby_pois[idx].name),ink);
  dash_line(x+tw-dw-4,ty,dw,rh,0,dist,sel?ink:dash_accent());
 }
 dash_scroll_end(list);
 if(poi_n>visible){
  int thumb=span*visible/poi_n;if(thumb<6)thumb=6;
  int off=(span-thumb)*list.offset/((poi_n-visible)*256);
  round_rect(b.x+b.w-8,list_y,2,span,1,C_BORDER,6);
  round_rect(b.x+b.w-8,list_y+off,2,thumb,1,dash_accent(),15);
 }
}
