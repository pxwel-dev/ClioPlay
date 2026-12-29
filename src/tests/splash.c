/* Exercise the maintained splash, shared boot resolver and real file I/O. */
#define HOST_TEST 1
#define CLIO_SPLASH_TEST 1
#define main unused_splash_entry
#include "../clio843/src/cliospl.c"
#undef main
#include <assert.h>
#include <string.h>

static void put(const char*path,const char*text){FILE*f=fopen(path,"wb");assert(f);assert(fwrite(text,1,strlen(text),f)==strlen(text));fclose(f);}
static void snapshot(const char*out,const char*name){char p[1024];snprintf(p,sizeof(p),"%s/%s.rgb565",out,name);FILE*f=fopen(p,"wb");assert(f);assert(fwrite(fb,1,sizeof(fb),f)==sizeof(fb));fclose(f);}
static unsigned check(void){unsigned n=0;for(int i=0;i<FB_PIX;i++)n=n*33u+fb[i];return n;}
static void icon_checks(int night){
 u16 background=ui_canvas(night);fill(0,0,W,H,background);spl_icon(204,70,night);int soft_outer=0,soft_arrow=0;
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){
  u16 c=fb[y*W+x];
  if(x<204||x>=204+SPL_ICON_SIZE||y<70||y>=70+SPL_ICON_SIZE){assert(c==background);continue;}
  int xx=x-204,yy=y-70,i=yy*SPL_ICON_SIZE+xx;
  assert(c==fb[y*W+204+SPL_ICON_SIZE-1-xx]); // Symmetric tile and mark.
  if(spl_icon_outer[i]&&spl_icon_outer[i]<64&&c!=background)soft_outer++;
  if(spl_icon_arrow[i]&&spl_icon_arrow[i]<64){
   assert(spl_icon_outer[i]==64);u16 blue=0;int found=0;
   for(int bx=0;bx<SPL_ICON_SIZE;bx++){int bi=yy*SPL_ICON_SIZE+bx;if(spl_icon_outer[bi]==64&&!spl_icon_arrow[bi]){blue=fb[y*W+204+bx];found=1;break;}}
   assert(found);assert(((c>>11)&31)>=((blue>>11)&31));assert(((c>>5)&63)>=((blue>>5)&63));assert((c&31)>=(blue&31));soft_arrow++;
  }
 }
 assert(soft_outer>40&&soft_arrow>40); // Both independent contours have coverage.
}
static int test_day=CLIO_DAY_START,test_night=CLIO_NIGHT_START,test_solar=0,test_calibration=0;
static void run_case(int mode,long utc,const char*saved,int night,int valid_fix){
 char pref[192];snprintf(pref,sizeof(pref),"theme=%d\nbright=50\nhoff=1\nmoff=0\ndaystart=%d\nnightstart=%d\nautosolar=%d\n",mode,test_day,test_night,test_solar);if(test_calibration)strcat(pref,"daybright=90\nnightbright=30\n");put(SPLASH_PREF,pref);put(SPLASH_THEME,saved);put(SPLASH_BL_MAX,"255");put(SPLASH_BL_VAL,"");put(SPLASH_FB,"");
 struct LastFixDisk fix={{'L','G','P','1'},5497548,-164050,0,0,0};fix.check=lastfix_check(fix.lat,fix.lon,fix.course);
 if(valid_fix){if(valid_fix<0)fix.check++;FILE*f=fopen(SPLASH_LASTGPS,"wb");assert(f&&fwrite(&fix,sizeof(fix),1,f)==1);fclose(f);}else unlink(SPLASH_LASTGPS);
 spl_theme=2;spl_bright=50;spl_test_utc=utc;
 assert(spl_run()==0);unsigned actual=check();spl_render(night);assert(actual==check());
 FILE*image=fopen(BOOT_IMAGE_PATH,"rb");assert(image);struct BootImageHeader header;
 assert(fread(&header,sizeof(header),1,image)==1&&header.magic==0x31425043u&&header.pixels==FB_PIX&&header.hash==boot_image_hash(fb));
 fclose(image);assert(access(BOOT_IMAGE_TEMP,F_OK)<0);
 FILE*f=fopen(SPLASH_THEME,"rb");assert(f);char b[32];size_t n=fread(b,1,sizeof(b),f);fclose(f);assert(n==strlen(saved)&&!memcmp(b,saved,n));
 f=fopen(SPLASH_BL_VAL,"rb");assert(f);n=fread(b,1,sizeof(b),f);fclose(f);const char*want=test_calibration?(night?"77":"230"):"128";assert(n==strlen(want)&&!memcmp(b,want,n));
 f=fopen(SPLASH_FB,"rb");assert(f);assert(fseek(f,0,SEEK_END)==0&&ftell(f)==sizeof(fb));fclose(f);
}
int main(int argc,char**argv){
 assert(argc==2||argc==3);
 FILE*tour=argc==3?fopen(argv[2],"wb"):NULL;assert(argc==2||tour);
 icon_checks(0);icon_checks(1);
 run_case(0,1793984400L,"1",0,1);snapshot(argv[1],"splash-day");
 unsigned plain=check();
 const char*markers[]={SPL_CARD "ota.cur",SPL_CARD "ota.nxt",SPL_CARD "ota.try"};
 for(int i=0;i<3;i++){
  put(markers[i],"A");spl_render(0);assert(check()!=plain);
  unlink(markers[i]);spl_render(0);assert(check()==plain);
 }
 run_case(1,1793966400L,"0",1,1);snapshot(argv[1],"splash-night");
 // Daily times are local, using the saved UTC +01:00 offset at boot.
 run_case(2,1793923200L+5*3600+59*60,"0",1,1);
 run_case(2,1793923200L+6*3600,"1",0,1);
 run_case(2,1793923200L+16*3600+59*60,"1",0,1);
 run_case(2,1793923200L+17*3600,"0",1,1);
 test_day=557;test_night=1062;
 run_case(2,1793923200L+8*3600+16*60,"0",1,0);
 run_case(2,1793923200L+8*3600+17*60,"1",0,0);
 run_case(2,1793923200L+16*3600+41*60,"1",0,-1);
 run_case(2,1793923200L+16*3600+42*60,"0",1,-1);
 test_day=CLIO_DAY_START;test_night=CLIO_NIGHT_START;
 run_case(2,-1,"0",0,1);run_case(2,-1,"1",1,1);run_case(2,-1,"invalid",1,1);
 run_case(2,1793966400L,"1",0,0);run_case(2,1793966400L,"1",0,-1);
 run_case(8,1793966400L,"1",0,1);
 // Astronomical Solar splash using Newcastle lastfix (54.975, -1.640) on Nov 6, 2026 (UTC+1):
 // Dawn is ~08:11 local (07:11 UTC), Dusk is ~17:27 local (16:27 UTC).
 test_solar=1;
 run_case(2,1793923200L+7*3600+5*60,"0",1,1);
 run_case(2,1793923200L+7*3600+20*60,"1",0,1);
 run_case(2,1793923200L+16*3600+15*60,"1",0,1);
 run_case(2,1793923200L+16*3600+35*60,"0",1,1);
 // Without valid lastfix, Solar splash falls back cleanly to custom schedule.
 run_case(2,1793923200L+6*3600,"1",0,0);
 test_solar=0;test_calibration=1;
 run_case(0,1793984400L,"1",0,1);
 run_case(1,1793966400L,"0",1,1);
 test_calibration=0;
 put(SPLASH_PREF,"version=8\ntheme=2\nbright=50\nhoff=1\nmoff=0\n");spl_load_prefs();
 assert(spl_day_start==CLIO_DAY_START&&spl_night_start==CLIO_NIGHT_START&&spl_offset==60&&spl_auto_solar==1);
 /* The SD preference can be beyond the old 512 byte prefix. */
 for(int id=0;id<=AP_CUSTOM;id++){
  struct Appearance a;ap_reset(&a);ap_preset(&a,id==AP_CUSTOM?AP_CLIO_ORANGE:id);
  if(id==AP_CUSTOM)for(int m=0;m<2;m++)a.color[m][AP_ACCENT]^=1;
  char hex[AP_HEX+1],data[1024];ap_to_hex(&a,hex);
  snprintf(data,sizeof(data),"ignored=%0600d\nappearance=%s\n",1,hex);
  put(SPLASH_PREF,data);spl_load_prefs();assert(ap_equal(&a,&appearance));
  for(int m=0;m<2;m++){
   spl_render(m);
   if(a.enabled)assert(spl_accent==a.color[m][AP_ACCENT]&&spl_ink==a.color[m][AP_TEXT]&&(id<AP_CUSTOM&&!m?spl_base==0xffff:spl_base==a.color[m][AP_HUD]));
   /* The logo interior must stay flat in every cabin and custom palette.
    * Exclude antialiased edge coverage and the navigation arrow. */
   u16 fill_colour=id<AP_CUSTOM?spl_signal(id):spl_accent;
   for(int y=0;y<SPL_ICON_SIZE;y++)for(int x=0;x<SPL_ICON_SIZE;x++){
    int k=y*SPL_ICON_SIZE+x;
    if(spl_icon_outer[k]==64&&!spl_icon_arrow[k])
     assert(fb[(90+y)*W+(W-SPL_ICON_SIZE)/2+x]==fill_colour);
   }
   if(id<AP_CUSTOM){
    /* Check the lockup in the front-most layer: identical universal placement,
     * Day white canvas, Day/Night tile parity, wordmark, and sweep behind logo. */
    static u16 unlit[FB_PIX],lit[FB_PIX];
    static u16 tile[SPL_ICON_SIZE*SPL_ICON_SIZE];
    static u8 letters[32*128];
    const int ix=(W-SPL_ICON_SIZE)/2,iy=90;
    spl_background(m);spl_cache(1);
    if(!m)assert(spl_base==0xffff&&fb[0]==0xffff&&fb[W-1]==0xffff&&fb[(H-1)*W]==0xffff);
    if(id==AP_SCENIC)memcpy(unlit,fb,sizeof(unlit));
    spl_render(m);
    if(id==AP_SCENIC)memcpy(lit,fb,sizeof(lit));
    unsigned end=check(),first=0,mid=0;
    int count=0;
    for(int y=0;y<SPL_ICON_SIZE;y++)for(int x=0;x<SPL_ICON_SIZE;x++){
     int k=y*SPL_ICON_SIZE+x;
     if(spl_icon_outer[k]!=64)continue;
     u16 c=fb[(iy+y)*W+ix+x];
     if(spl_icon_arrow[k]==64)assert(c==(m?rgb(5,14,24):0xffff));
     else if(!spl_icon_arrow[k]){if(!m)tile[k]=c;else assert(c==tile[k]);}
    }
    for(int y=0;y<32;y++)for(int x=0;x<128;x++){
     int k=y*128+x;
     u16 c=fb[(154+y)*W+176+x];
     int ink=c==(m?rgb(235,239,244):rgb(20,26,34));
     count+=ink;
     if(id==AP_FACTORY&&!m)letters[k]=ink;else assert(letters[k]==ink);
    }
    assert(count>300);
    for(int ms=0;ms<=SPL_SWEEP_MS;ms+=SPL_STEP_MS){
     spl_cache(0);spl_indicator(id,m,spl_progress(ms));
     if(tour&&m)for(int i=0;i<(ms==SPL_SWEEP_MS?18:1);i++)
      assert(fwrite(fb,sizeof(fb),1,tour)==1);
     /* A tick can only have its unlit or final coverage, never grow. */
     if(id==AP_SCENIC)for(int k=0;k<FB_PIX;k++)assert(fb[k]==unlit[k]||fb[k]==lit[k]);
     if(!ms)first=check();
     if(ms==280)mid=check();
     /* Logo and wordmark stay intact in the front-most layer throughout the sweep. */
     for(int y=0;y<SPL_ICON_SIZE;y++)for(int x=0;x<SPL_ICON_SIZE;x++){
      int k=y*SPL_ICON_SIZE+x;
      if(spl_icon_outer[k]!=64)continue;
      u16 c=fb[(iy+y)*W+ix+x];
      if(spl_icon_arrow[k]==64)assert(c==(m?rgb(5,14,24):0xffff));
      else if(!spl_icon_arrow[k])assert(c==tile[k]);
     }
     for(int y=0;y<32;y++)for(int x=0;x<128;x++){
      if(!letters[y*128+x])continue;
      assert(fb[(154+y)*W+176+x]==(m?rgb(235,239,244):rgb(20,26,34)));
     }
    }
    assert(check()==end&&first!=mid&&mid!=end&&first!=end);
   }
   if(id<AP_CUSTOM){char name[48];snprintf(name,sizeof(name),"boot-%d-%d",id,m);snapshot(argv[1],name);}
   if(id==AP_CUSTOM)snapshot(argv[1],m?"custom-night":"custom-day");
  }
 }
 for(int i=0;i<AP_CUSTOM;i++)for(int j=0;j<AP_CUSTOM;j++){
  ap_reset(&appearance);
  ap_select(&appearance,0,ap_palette(i,0));ap_select(&appearance,1,ap_palette(j,1));
  for(int m=0;m<2;m++){
   struct Appearance mixed=appearance;
   spl_render(m);unsigned hash=check();
   ap_preset(&appearance,m?j:i);spl_render(m);assert(check()==hash);appearance=mixed;
  }
 }
 put(SPLASH_PREF,"appearance=010178563412DFEFDFF7A30867195CAEA3088B096880D263A408C408FFFF5EE7CA19FFFFFF8EDAFCD77C\n");
 spl_load_prefs();assert(!appearance.enabled&&ap_match_preset(&appearance)==AP_FACTORY);
 put(SPLASH_PREF,"appearance=12ad\n");spl_load_prefs();assert(!appearance.enabled);
 if(tour)assert(!fclose(tour));
 puts("Native splash passed: soft Day/Night artwork, RAM handoff, antialiased icon, Solar astronomical dawn/dusk + custom AUTO schedule and saved UTC offset, GPS-independent startup, Day/Night overrides, brightness, exact framebuffer write and unchanged saved theme.");
 return 0;
}
