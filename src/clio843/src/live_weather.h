/* Live Weather & Road-Condition Awareness over CLP3:W (ClioPlay v4.0).
 * - Zero heap, pure 32-bit integer freestanding C.
 * - Renders a crisp 15x15 weather glyph inside HC_CLOCK beside temperature,
 *   supplies outside temp fallback if CAN temp is unavailable, displays a
 *   non-spammy frosted-glass road-condition hazard banner (max once per
 *   hazard per 20 min), and applies a subtle weather ETA factor. */
#ifndef CLIO_LIVE_WEATHER_H
#define CLIO_LIVE_WEATHER_H

enum {
 LW_COND_CLEAR=0, LW_COND_CLOUD=1, LW_COND_FOG=2, LW_COND_RAIN=3,
 LW_COND_HEAVY_RAIN=4, LW_COND_SNOW=5, LW_COND_STORM=6, LW_COND_ICE=7
};
enum {
 LW_HAZ_ICE=1u, LW_HAZ_FOG=2u, LW_HAZ_HEAVY_RAIN=4u,
 LW_HAZ_SNOW=8u, LW_HAZ_WIND=16u, LW_HAZ_STORM=32u
};

#define LW_HAZARD_COOLDOWN_MS 1200000u /* 20 minutes per hazard bit */
#define LW_BANNER_MS 6000u

static struct {
 int valid;
 u8 cond,wind_kmh,vis_km,haz_mask;
 s16 temp_c;
 u32 updated_ms,expires_ms;
 u32 banner_until;
 u8 banner_haz,h2_banner_cond;
 u32 haz_seen_ms[6];
 u32 h2_alert_seen_ms[8];
 u32 serial;
 char summary[64];
} lw_state;

static u32 lw_age_minutes(u32 now){return time_before_u32(now,lw_state.updated_ms)?0:udiv32(now-lw_state.updated_ms,60000u);}
static int lw_valid(u32 now){
 return hw_bluetooth_enabled&&!pref.weather_off&&lw_state.valid&&time_before_u32(now,lw_state.expires_ms);
}
static int lw_temp_c(void){return (int)lw_state.temp_c;}
static u8 lw_cond(void){return lw_state.cond;}

static void lw_reset(void){
 memzero(&lw_state,sizeof(lw_state));
}

static const char* lw_hazard_label(u8 haz_bit){
 if(haz_bit&LW_HAZ_ICE)return ui_tr("Ice risk ahead");
 if(haz_bit&LW_HAZ_SNOW)return ui_tr("Snow on road");
 if(haz_bit&LW_HAZ_STORM)return ui_tr("Severe storm");
 if(haz_bit&LW_HAZ_FOG)return ui_tr("Dense fog");
 if(haz_bit&LW_HAZ_HEAVY_RAIN)return ui_tr("Heavy rain");
 if(haz_bit&LW_HAZ_WIND)return ui_tr("High crosswinds");
 return "";
}

static u8 lw_banner_icon_cond(void){
 u8 h=lw_state.banner_haz;
 if(h==0x80u)return lw_state.h2_banner_cond;
 if(h&LW_HAZ_ICE)return LW_COND_ICE;
 if(h&LW_HAZ_SNOW)return LW_COND_SNOW;
 if(h&LW_HAZ_STORM)return LW_COND_STORM;
 if(h&LW_HAZ_FOG)return LW_COND_FOG;
 if(h&LW_HAZ_HEAVY_RAIN)return LW_COND_HEAVY_RAIN;
 return lw_state.cond;
}
static int lw_trigger_h2_banner(u8 cond,u8 haz_idx,const char*line,u32 now){
 if(!hw_bluetooth_enabled||pref.weather_off||!line||!line[0]||haz_idx>=8u)return 0;
 if(lw_state.h2_alert_seen_ms[haz_idx]&&(u32)(now-lw_state.h2_alert_seen_ms[haz_idx])<LW_HAZARD_COOLDOWN_MS)return 0;
 if(cond>LW_COND_ICE)cond=LW_COND_CLOUD;
 lw_state.h2_alert_seen_ms[haz_idx]=now?now:1u;
 lw_state.banner_haz=0x80u;
 lw_state.h2_banner_cond=cond;
 lw_state.banner_until=now+LW_BANNER_MS;
 hud_event_set(HUD_EVENT_WEATHER,line,HUD_WARNING);
 hud_events[HUD_EVENT_WEATHER].left=LW_BANNER_MS;
 lw_state.serial++;
 return 1;
}

static void lw_format_hazard_line(char*out,unsigned cap,u8 haz_bit){
 out[0]=0;
 const char*msg=lw_hazard_label(haz_bit);
 if(!msg||!msg[0])return;
 copystr(out,cap,msg);
 if((haz_bit&LW_HAZ_WIND)&&lw_state.wind_kmh>=35){
  appendstr(out,cap," \xe2\x80\xa2 ");
  if(display_imperial()){append_int(out,cap,(int)udiv32((u32)lw_state.wind_kmh*621u+500u,1000u));appendstr(out,cap," mph");}
  else{append_int(out,cap,(int)lw_state.wind_kmh);appendstr(out,cap," km/h");}
 }
}

static void lw_apply(u32 packed_a,s32 temp_c,u32 ttl_min,const char*summary,u32 now){
 if(!hw_bluetooth_enabled)return;
 u8 cond=(u8)(packed_a&0xffu);
 u8 wind=(u8)((packed_a>>8)&0xffu);
 u8 vis=(u8)((packed_a>>16)&0xffu);
 u8 haz=(u8)((packed_a>>24)&0xffu);
 if(cond>LW_COND_ICE)cond=LW_COND_CLOUD;
 if(temp_c< -50)temp_c=-50;if(temp_c>60)temp_c=60;
 if(ttl_min<5u)ttl_min=15u;if(ttl_min>240u)ttl_min=240u;
 lw_state.valid=1;
 lw_state.cond=cond;
 lw_state.wind_kmh=wind;
 lw_state.vis_km=vis;
 lw_state.haz_mask=haz;
 lw_state.temp_c=(s16)temp_c;
 lw_state.updated_ms=now;
 lw_state.expires_ms=now+ttl_min*60000u;
 copystr(lw_state.summary,sizeof(lw_state.summary),summary?summary:"");
 /* Trigger a non-spammy hazard notice inside the shared HC_STATUS pill for the
  * highest-priority fresh hazard bit, marking all active bits seen for 20 min. */
 static const u8 prio[6]={LW_HAZ_ICE,LW_HAZ_SNOW,LW_HAZ_STORM,LW_HAZ_FOG,LW_HAZ_HEAVY_RAIN,LW_HAZ_WIND};
 int triggered=0;
 for(int i=0;i<6;i++){
  if(!(haz&prio[i]))continue;
  if(!lw_state.haz_seen_ms[i]||(u32)(now-lw_state.haz_seen_ms[i])>=LW_HAZARD_COOLDOWN_MS){
   if(!triggered){
    lw_state.banner_haz=prio[i];
    lw_state.banner_until=now+LW_BANNER_MS;
    char line[96];lw_format_hazard_line(line,sizeof(line),prio[i]);
    if(line[0])hud_event_set(HUD_EVENT_WEATHER,line,HUD_WARNING);
    triggered=1;
   }
   lw_state.haz_seen_ms[i]=now?now:1u;
  }
 }
 lw_state.serial++;
}

static void lw_dismiss_banner(void){
 if(lw_state.banner_until){lw_state.banner_until=0;lw_state.serial++;}
 hud_events[HUD_EVENT_WEATHER].left=0;
}

static int lw_banner_active(u32 now){
 return hw_bluetooth_enabled&&!pref.weather_off&&(lw_state.banner_haz==0x80u||lw_valid(now))&&lw_state.banner_haz&&lw_state.banner_until&&time_before_u32(now,lw_state.banner_until);
}

/* Subtle Q8 weather ETA multiplier (256 = 1.00x). */
static u32 lw_eta_scale_q8(u32 now){
 if(!lw_valid(now))return 256u;
 if(lw_state.cond==LW_COND_ICE||lw_state.cond==LW_COND_SNOW||lw_state.cond==LW_COND_STORM||(lw_state.haz_mask&(LW_HAZ_ICE|LW_HAZ_SNOW|LW_HAZ_STORM)))return 294u; /* +15% */
 if(lw_state.cond==LW_COND_HEAVY_RAIN||lw_state.cond==LW_COND_FOG||(lw_state.haz_mask&(LW_HAZ_HEAVY_RAIN|LW_HAZ_FOG)))return 276u; /* +8% */
 return 256u;
}

static u32 lw_adjust_eta_ds(u32 ds,u32 now){
 u32 q=lw_eta_scale_q8(now);
 if(q==256u||!ds||ds==ROUTE_INF)return ds;
 if(ds>0x00800000u)return ds;
 return (ds*q+128u)>>8;
}

#include "weather_icons.h"

/* Crisp 15x15 two-layer 8x8 supersampled weather glyph for HC_CLOCK and HC_STATUS.
 * Uses theme-aware Day/Night colours so every condition (and symmetric 6-fold
 * ice crystal) remains sharp and legible on both Light and Dark frosted glass. */
static u8 lw_current_glyph(u8 cond){
 if(cond!=LW_COND_CLEAR)return cond<=LW_COND_ICE?cond:LW_COND_CLOUD;
 int dawn=-1,dusk=-1,status=solar_theme_resolve(&dawn,&dusk);
 if(status==SOLAR_ALWAYS_NIGHT||
    (status==SOLAR_OK&&clio_schedule_night(local_clock_minutes(),dawn,dusk)==1))return LW_ICON_MOON;
 return LW_COND_CLEAR;
}
static void lw_draw_icon(int x,int y,u8 cond,int alpha){
 lw_draw_glyph(x,y,lw_current_glyph(cond),alpha);
}
static void lw_glyph_colours(u8 cond,u16*primary,u16*accent){
 u16 pc=0,ac=0;
 if(ap_active(&appearance,theme_resolved)){
  pc=(cond==LW_COND_CLEAR||cond==LW_ICON_MOON||cond==LW_COND_ICE)?C_CYAN:ap_mix(C_WHITE,C_CYAN,11);
  ac=pc==C_CYAN?C_WHITE:C_CYAN;
 }else if(cond==LW_ICON_MOON){
  pc=theme_resolved?rgb(220,234,255):rgb(51,82,139);
 }else if(theme_resolved){
  switch(cond){
  case LW_COND_CLEAR:      pc=rgb(255,204,48);  ac=rgb(255,244,176); break;
  case LW_COND_CLOUD:      pc=rgb(212,224,238); ac=pc;               break;
  case LW_COND_FOG:        pc=rgb(212,224,238); ac=rgb(146,170,196); break;
  case LW_COND_RAIN:       pc=rgb(212,224,238); ac=rgb(84,182,255);  break;
  case LW_COND_HEAVY_RAIN: pc=rgb(190,206,224); ac=rgb(62,164,255);  break;
  case LW_COND_SNOW:       pc=rgb(212,224,238); ac=rgb(242,250,255); break;
  case LW_COND_STORM:      pc=rgb(190,206,224); ac=rgb(255,198,42);  break;
  default:                 pc=rgb(96,224,255);  ac=rgb(230,250,255); break;
  }
 }else{
  switch(cond){
  case LW_COND_CLEAR:      pc=rgb(232,148,8);   ac=rgb(255,216,72);  break;
  case LW_COND_CLOUD:      pc=rgb(96,114,134);  ac=pc;               break;
  case LW_COND_FOG:        pc=rgb(96,114,134);  ac=rgb(132,150,170); break;
  case LW_COND_RAIN:       pc=rgb(96,114,134);  ac=rgb(24,118,214);  break;
  case LW_COND_HEAVY_RAIN: pc=rgb(76,94,114);   ac=rgb(16,96,204);   break;
  case LW_COND_SNOW:       pc=rgb(96,114,134);  ac=rgb(48,148,224);  break;
  case LW_COND_STORM:      pc=rgb(74,90,108);   ac=rgb(236,142,0);   break;
  default:                 pc=rgb(0,136,214);   ac=rgb(128,216,255); break;
  }
 }
 *primary=pc;*accent=ac;
}
static void lw_draw_glyph(int x,int y,u8 cond,int alpha){
 if(alpha<=0)return;
 if(cond>LW_ICON_MOON)cond=LW_COND_CLOUD;
 int a=alpha>15?15:alpha;
 u16 pc,ac;lw_glyph_colours(cond,&pc,&ac);
 const u8*pm=lw_icon_primary[cond];
 const u8*am=lw_icon_accent[cond];
 for(int row=0;row<LW_ICON_SIZE;row++){
  int off=row*LW_ICON_SIZE;
  for(int col=0;col<LW_ICON_SIZE;col++){
   int pa=pm[off+col],aa=am[off+col];
   if(pa){
    int ca=(pa*a+7)/15;
    if(ca>0)blend_pixel(x+col,y+row,pc,ca);
   }
   if(aa){
    int ca=(aa*a+7)/15;
    if(ca>0)blend_pixel(x+col,y+row,ac,ca);
   }
  }
 }
}

/* Monochrome-tinted weather icon for highlighted/selected rows so the glyph
 * matches the highlighted text colour (C_ACTIVE_TEXT) in both Day and Night themes. */
static void lw_draw_icon_mono(int x,int y,u8 cond,u16 col,int alpha){
 if(alpha<=0)return;
 if(cond>LW_ICON_MOON)cond=LW_COND_CLOUD;
 int a=alpha>15?15:alpha;
 const u8*pm=lw_icon_primary[cond];
 const u8*am=lw_icon_accent[cond];
 for(int row=0;row<LW_ICON_SIZE;row++){
  int off=row*LW_ICON_SIZE;
  for(int col_i=0;col_i<LW_ICON_SIZE;col_i++){
   int pa=pm[off+col_i],aa=am[off+col_i];
   int m=pa>aa?pa:aa;
   if(m){
    int ca=(m*a+7)/15;
    if(ca>0)blend_pixel(x+col_i,y+row,col,ca);
   }
  }
 }
}

#endif
