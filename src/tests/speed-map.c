#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
int main(int argc,char**argv){
 assert(argc==2&&load_map()&&mapfmt==5&&load_regions());gps.fix=1;gps.mph10=200;
 FILE*f=fopen(argv[1],"r");assert(f);int lat,lon,heading;char expected[32];int count=0;
 while(fscanf(f,"%d %d %d %31s",&lat,&lon,&heading,expected)==4){
  gps.lat=track_lat=lat;gps.lon=track_lon=lon;gps.course=track_course=heading;track_valid=1;
  pref.units=0;region_resolve(lat,lon);update_road_context();char actual[32]="";append_road_limit(actual,sizeof(actual),&roadctx);
  printf("%s %d,%d: %s, %s\n",region_iso,lat,lon,roadctx.street,actual);
  if(strcmp(actual,expected)){fprintf(stderr,"Expected %s, got %s\n",expected,actual);return 1;}count++;
 }
 fclose(f);assert(count>=10);
 display_course_valid=1;gps.course=track_course=display_course=90;pref.units=1;
 for(int i=0;i<4;i++){
  int y=4895000+i*1000;
  gps.lat=track_lat=y;gps.lon=track_lon=235050;
  region_resolve(gps.lat,gps.lon);update_road_context();
  for(int j=0;j<6;j++)speed_look_service(!j);
  int drop=speed_drop();
  printf("Lookahead case %d: %d -> %d, %u m\n",i,roadctx.speed,drop,speed_look.metres);
  assert(roadctx.speed==50&&drop==((i==0||i==3)?30:0));
  if(!drop)continue;
  assert(speed_look.metres>=50&&speed_look.metres<=65);
  trip.active=1;route_status=R_READY;route_head=0;route_n=3;
  route_lat[0]=route_lat[1]=route_lat[2]=y;
  route_lon[0]=235050;route_lon[1]=235130;route_lon[2]=235220;
  assert(speed_drop()==30);
  route_lat[2]=y+80;route_lon[2]=235130;assert(!speed_drop());
  trip.active=0;route_status=R_IDLE;
  gps.lon=track_lon=235160;update_road_context();speed_look_service(1);
  assert(!speed_drop()&&roadctx.speed==30);
 }
 puts("Production map matching passed: country/context estimates, local metric/mph votes, wrong-way/unsupported/special road exclusions and explicit limits.");return 0;
}
