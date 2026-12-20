/* Actual inline console/FIFO, UI actions and Focus/PAC temperature integration. */
#define HOST_TEST 1
#define main unused_device_entry
#include "../clio843/src/clio040.c"
#undef main
#include <assert.h>
#include <string.h>
static void put32(u8*b,unsigned value){for(int i=0;i<4;i++)b[i]=(u8)(value>>(i*8));}
static void record(u8*b,unsigned src,unsigned dir,unsigned rot,unsigned press,unsigned count){
 memset(b,0,28);put32(b,src);put32(b+4,dir);put32(b+8,rot);put32(b+16,press);put32(b+20,1);b[24]=(u8)count;
}
static void reset_console(void){
 if(csw.fd>=0)s_close(csw.fd);memset(&csw,0,sizeof(csw));csw.fd=-1;csw_defaults(csw.map);pref.debug=0;
}
static void write_text(const char*p,const char*s){FILE*f=fopen(p,"wb");assert(f);fputs(s,f);fclose(f);}
static void console_protocol(void){
 u8 b[28];reset_console();
 const int buttons[]={K_ESC,K_BACK,K_SR,0,K_MENU,0,0,0,K_MAP};
 for(unsigned src=1;src<=9;src++){
  memset(b,255,sizeof(b));put32(b,src);csw_record(b,1000);assert(csw_next()==buttons[src-1]);assert(!csw_next());
  csw_record(b,1100);assert(!csw_next());csw_record(b,1250);assert(!csw_next());csw_record(b,1500);assert(csw_next()==buttons[src-1]);
 }
 reset_console();record(b,0,0,0,1,0);csw_record(b,0);assert(!csw_next());record(b,0,5,3,0,0);csw_record(b,0);assert(!csw_next());
 record(b,0,5,3,1,0);csw_record(b,1);assert(csw_next()==K_ENTER);
 /* Duplicate/held push records (or a burst read after a render stall) give one OK. */
 csw_record(b,1);assert(!csw_next());csw_record(b,200);assert(!csw_next());csw_record(b,400);assert(!csw_next());
 /* The car sends one pressed==1 record per push and NO release record
  * (csw.log): consecutive pushes must each be an OK. */
 csw_record(b,1000);assert(csw_next()==K_ENTER&&!csw_next());
 csw_record(b,1600);assert(csw_next()==K_ENTER&&!csw_next());
 csw_record(b,2200);assert(csw_next()==K_ENTER&&!csw_next());
 /* A real release still re-arms immediately. */
 record(b,0,5,3,0,0);csw_record(b,2201);record(b,0,5,3,1,0);csw_record(b,2202);assert(csw_next()==K_ENTER);
 /* Car sequence: push on the map, MENU button, push selects the first option. */
 reset_console();record(b,0,5,3,1,0);put32(b+12,1);csw_record(b,5000);assert(csw_next()==K_ENTER);
 record(b,5,0,0,0,0);csw_record(b,6000);assert(csw_next()==K_MENU);
 record(b,0,5,3,1,0);put32(b+12,1);csw_record(b,7000);assert(csw_next()==K_ENTER&&!csw_next());
 reset_console();record(b,0,5,1,0,14);csw_record(b,100);for(int i=0;i<14;i++)assert(csw_next()==K_ROTCCW);assert(!csw_next());
 record(b,0,5,2,0,3);csw_record(b,101);for(int i=0;i<3;i++)assert(csw_next()==K_ROTCW);
 record(b,0,5,1,0,0);csw_record(b,102);assert(!csw_next());b[24]=255;csw_record(b,103);assert(!csw_next());
 reset_console();unsigned invalid=csw.invalid;record(b,10,1,1,1,1);csw_record(b,104);assert(csw.invalid==invalid+1&&!csw_next()&&!csw.active);
 record(b,0,0,0,1,0);csw_record(b,105);assert(!csw.active);
 reset_console();record(b,0,1,3,0,0);csw_record(b,0);assert(csw_next()==K_UP);csw_record(b,40);assert(!csw_next());csw_record(b,150);assert(csw_next()==K_UP);
 record(b,0,5,3,0,0);csw_record(b,151);record(b,0,1,3,0,0);csw_record(b,152);assert(csw_next()==K_UP);
 /* All possible byte split points retain exactly one complete action. */
 for(int split=1;split<28;split++){
  reset_console();record(b,5,0,0,0,0);csw_feed(b,split,100);assert(!csw_next());csw_feed(b+split,28-split,100);assert(csw_next()==K_MENU&&!csw_next());
 }
 reset_console();for(int i=0;i<32;i++)csw_enqueue(K_DOWN,14);csw_enqueue(K_ENTER,1);assert(csw.dropped==1);
 for(int i=0;i<448;i++)assert(csw_next()==K_DOWN);assert(!csw_next());
 /* Laguna III detents are reversed relative to the Scenic defaults.
  * The local setting survives restart without rewriting the mapping. */
 reset_console();assert(!pref.reverse_knob);
 menu_open_setting(3,1000);assert(sheet_page==P_SET_SYSTEM&&sheet_focus==7);
 key_handle(K_RIGHT);assert(pref.reverse_knob);
 save_prefs();pref.reverse_knob=0;load_prefs();assert(pref.reverse_knob);
 record(b,0,5,1,0,2);csw_record(b,1100);assert(csw_next()==K_ROTCW&&csw_next()==K_ROTCW&&!csw_next());
 record(b,0,5,2,0,1);csw_record(b,1200);assert(csw_next()==K_ROTCCW&&!csw_next());
 key_handle(K_LEFT);assert(!pref.reverse_knob);
 write_text(CSW_MAP_PATH,"rot1=ROTNEXT\nrot2=ROTPREV\n");csw_config_load();
 record(b,0,5,1,0,1);csw_record(b,1300);assert(csw_next()==K_ROTCW);
 key_handle(K_ENTER);assert(pref.reverse_knob);csw_record(b,1400);assert(csw_next()==K_ROTCCW);
 key_handle(K_ENTER);save_prefs();assert(!pref.reverse_knob&&csw.map[13]==K_ROTCW);
 menu_close(1500);
 /* Bounded config parser, aliases, unsupported edits and same-size reload. */
 u16 map[17];int verbose;char good[]="btn4=BACK\nrot2=knob+\npush=ok\nverbose=1\n";
 assert(csw_parse_config(good,map,&verbose)&&map[3]==K_BACK&&map[14]==K_ROTCW&&verbose);
 char bad[]="btn5=MAP\nrot2=NOT_AN_ACTION\n";assert(!csw_parse_config(bad,map,&verbose));
 write_text(CSW_MAP_PATH,"btn5=UP\n");csw_config_load();assert(csw.map[4]==K_UP);
 write_text(CSW_MAP_PATH,"btn5=OK\n");csw_config_load();assert(csw.map[4]==K_ENTER);
 write_text(CSW_MAP_PATH,"btn5=NOPE\n");csw_config_load();assert(csw.map[4]==K_ENTER);
 s_unlink(CSW_MAP_PATH);csw_config_load();assert(csw.map[4]==K_MENU);
 /* Console-only shortcut slots are retired (0); legacy cswmap.ini action names still parse cleanly to 0. */
 assert(csw.map[3]==0&&csw.map[5]==0&&csw.map[6]==0&&csw.map[7]==0);
 char custom_map[]="btn4=info\nbtn7=bt\nbtn8=trip\n";
 assert(csw_parse_config(custom_map,map,&verbose)&&map[3]==0&&map[6]==0&&map[7]==0);
 char btctrl_map[]="btn4=btctrl\nbtn8=explore\n";
 assert(csw_parse_config(btctrl_map,map,&verbose)&&map[3]==0&&map[7]==0);
 write_text(CSW_MAP_PATH,"btn7=MAP\n");csw_config_load();memset(b,255,sizeof(b));put32(b,7);csw_record(b,9000);assert(csw_next()==K_MAP&&!csw_next());
 s_unlink(CSW_MAP_PATH);csw_config_load();assert(csw.map[6]==0);
 puts("Console protocol: buttons with garbage tails, release/hold edges, neutral suppression, detents, framing, queue bounds and atomic same-size config reload passed.");
}
static void console_ui(void){
 modal=MOD_NONE;menu_open(P_HOME,0,hud_now_ms());key_handle(K_ROTCW);assert(sheet_focus==1);key_handle(K_ROTCCW);assert(sheet_focus==0);
 modal=MOD_ROUTE_POINT;modal_choice=0;key_handle(K_ROTCW);assert(modal_choice==1);key_handle(K_ROTCCW);assert(modal_choice==0);
 modal=MOD_NONE;pref.language=0;keyboard_open_fave_name(1,2);menu_open(P_NAME,0,hud_now_ms());pk_reset();pk_prepare();pk_focus=5;key_handle(K_ROTCW);assert(pk_focus==6);pk_focus=PK_LANGUAGE;key_handle(K_ROTCW);assert(pk_focus==PK_MODE);
 pk_focus=PK_LANGUAGE;key_handle(K_ENTER);key_handle(K_ROTCW);assert(kbd_pick==1);key_handle(K_BACK);
 screen=SCR_COORDINATES;coordinates.step=COORD_LAT;coordinates.focus=2;key_handle(K_ROTCW);assert(coordinates.focus==3);
 screen=SCR_MAP;freecam=0;route_status=R_READY;
 gps.fix=track_valid=roadctx.valid=1;gps.lat=track_lat=5497100;gps.lon=track_lon=-161367;
 copystr(roadctx.street,sizeof(roadctx.street),"Quayside");
 /* Unified driving-map controls on console == remote:
  * SOFT-RIGHT (K_SR) toggles Right Pane; UP flips Weather <-> GPS; DOWN resizes active widget; SOFT-LEFT (K_ESC) toggles BT CTRL. */
 pref.gps_hud=0;pref.right_pane=0;pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_FULL;
 console_key_handle(K_SR);assert(pref.gps_hud&&screen==SCR_MAP&&gps_hud_mode()==GPS_HUD_FULL&&pref.right_pane==0);
 console_key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==0&&pref.wx_hud_size==GPS_HUD_MEDIUM&&gps_hud_mode()==GPS_HUD_MEDIUM);
 console_key_handle(K_UP);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_FULL&&gps_hud_mode()==GPS_HUD_FULL);
 console_key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_MEDIUM);
 console_key_handle(K_DOWN);assert(pref.gps_hud&&pref.right_pane==1&&pref.gps_hud_size==GPS_HUD_COMPACT&&gps_hud_mode()==GPS_HUD_COMPACT);
 console_key_handle(K_UP);assert(pref.gps_hud&&pref.right_pane==0&&gps_hud_mode()==GPS_HUD_MEDIUM);
 console_key_handle(K_SR);assert(!pref.gps_hud&&screen==SCR_MAP&&gps_hud_mode()==GPS_HUD_OFF);
 pref.wx_hud_size=GPS_HUD_FULL;pref.gps_hud_size=GPS_HUD_FULL;
 console_key_handle(K_ENTER);assert(!pref.gps_hud);
 console_key_handle(K_ENTER);assert(!pref.gps_hud);
 hw_bluetooth_enabled=btui.connected=1;set_band("CD");bt_control_mode=0;
 console_key_handle(K_ESC);assert(bt_control_mode&&pref.bt_ctrl);
 console_key_handle(K_BACK);assert(bt_control_mode);
 /* Both BT CTRL and Right Pane can stay open simultaneously without input conflict. */
 console_key_handle(K_SR);assert(bt_control_mode&&pref.gps_hud);
 console_key_handle(K_UP);assert(bt_control_mode&&pref.gps_hud&&pref.right_pane==1);
 console_key_handle(K_SR);assert(bt_control_mode&&!pref.gps_hud);
 /* Persistent BT CTRL survives Settings, MAP hub, modals and FM/AUX transitions, and round-trips through prefs.ini. */
 console_key_handle(K_MENU);assert(sheet_page==P_SETTINGS&&bt_control_mode);
 console_key_handle(K_BACK);assert(sheet_page==P_CLOSED&&screen==SCR_MAP&&bt_control_mode);
 console_key_handle(K_MAP);assert(rp_active&&bt_control_mode);
 console_key_handle(K_MAP);assert(!rp_active&&screen==SCR_MAP&&bt_control_mode);
 set_band("FM");assert(!bt_controls_available()&&bt_control_mode);
 set_band("CD");assert(bt_controls_available()&&bt_control_mode);
 save_prefs();pref.bt_ctrl=0;load_prefs();assert(pref.bt_ctrl==1&&bt_control_mode==1);
 console_key_handle(K_ESC);assert(!bt_control_mode);
 save_prefs();pref.bt_ctrl=1;load_prefs();assert(pref.bt_ctrl==0);
 gps.fix=track_valid=roadctx.valid=0;
 modal=MOD_RESUME_TRIP;key_handle(K_SR);assert(modal==MOD_RESUME_TRIP&&!pref.gps_hud);modal=MOD_NONE;
 modal=MOD_RESUME_TRIP;key_handle(K_ESC);assert(modal==MOD_RESUME_TRIP&&!bt_control_mode);modal=MOD_NONE;
 modal=MOD_RESUME_TRIP;key_handle(K_MAP);assert(modal==MOD_RESUME_TRIP&&screen==SCR_MAP);modal=MOD_NONE;
 /* An evdev remote stays usable while the independent console queue runs. */
 int fds[2];assert(pipe(fds)==0);fcntl(fds[0],F_SETFL,O_NONBLOCK);
 for(int i=0;i<INPUT_MAX;i++)infd[i]=-1;infd[0]=fds[0];input_lock=-1;
 int wheel[2];assert(pipe(wheel)==0);fcntl(wheel[0],F_SETFL,O_NONBLOCK);infd[1]=wheel[0];
 struct input_event16 rotary={0,0,EV_KEY,K_ROTCW,1};menu_open(P_SETTINGS,0,hud_now_ms());
 assert(write(wheel[1],&rotary,sizeof(rotary))==sizeof(rotary));poll_keys();assert(sheet_focus==1&&input_lock==-1);
 sheet_focus=0;menu_close(hud_now_ms());
 struct input_event16 e={0,0,EV_KEY,K_MENU,1};assert(write(fds[1],&e,sizeof(e))==sizeof(e));poll_keys();assert(screen==SCR_SET&&sheet_page==P_SETTINGS&&input_lock==0);
 reset_console();csw_init();assert(csw.fd>=0&&!csw_live());
 /* An idle automatically opened FIFO must not steal evdev knob input. */
 assert(write(wheel[1],&rotary,sizeof(rotary))==sizeof(rotary));poll_csw();poll_keys();assert(sheet_focus==1&&!csw_live());
 /* The first real FIFO record and matching evdev event in the same slice
  * produce one action, while the Bluetooth remote keeps its input lock. */
 sheet_focus=0;int writer=open(CSW_FIFO_PATH,O_WRONLY|O_NONBLOCK);assert(writer>=0);
 u8 b[28];record(b,0,5,2,0,1);assert(write(writer,b,sizeof(b))==sizeof(b));s_close(writer);
 assert(write(wheel[1],&rotary,sizeof(rotary))==sizeof(rotary));poll_csw();poll_keys();assert(sheet_focus==1&&input_lock==0&&csw_live());
 e.code=K_UP;assert(write(fds[1],&e,sizeof(e))==sizeof(e));poll_keys();assert(sheet_focus==0&&input_lock==0);
 s_close(fds[0]);s_close(fds[1]);s_close(wheel[0]);s_close(wheel[1]);infd[0]=infd[1]=-1;input_lock=-1;reset_console();s_unlink(CSW_FIFO_PATH);
 puts("Console UI: menus, popup choices, complete keyboard/coordinate traversal, shortcuts and simultaneous Bluetooth-remote input passed.");
}
static void fifo_transport(void){
 reset_console();s_unlink(CSW_FIFO_PATH);s_unlink(CSW_LOG_PATH);
 csw_init();assert(csw.fd>=0&&!csw_live());poll_csw();assert(!csw_live());
 struct stat st;assert(stat(CSW_FIFO_PATH,&st)==0&&S_ISFIFO(st.st_mode));
 int writer=open(CSW_FIFO_PATH,O_WRONLY|O_NONBLOCK);assert(writer>=0);
 u8 b[28];record(b,5,0,0,0,0);assert(write(writer,b,9)==9);poll_csw();assert(csw.used==9);s_close(writer);
 poll_csw();assert(csw.fd>=0&&!csw_live());writer=open(CSW_FIFO_PATH,O_WRONLY|O_NONBLOCK);assert(writer>=0);
 assert(write(writer,b+9,19)==19);screen=SCR_MAP;modal=MOD_NONE;menu_close(hud_now_ms());poll_csw();assert(screen==SCR_SET&&sheet_page==P_SETTINGS&&csw_live());s_close(writer);
 assert(access(CSW_LOG_PATH,F_OK)<0); /* Debug off really means no log creation. */
 pref.debug=1;control_log("RAW",(s32)0x80000000u,(s32)0x80000000u);assert(access(CSW_LOG_PATH,F_OK)==0);pref.debug=0;remove_stale_logs();assert(access(CSW_LOG_PATH,F_OK)<0);
 reset_console();s_unlink(CSW_FIFO_PATH);write_text(CSW_FIFO_PATH,"not a pipe");csw_init();assert(csw.fd<0&&!csw_live());
 s_unlink(CSW_FIFO_PATH);csw.retry_at=s_now_ms()-1000u;poll_csw();assert(csw.fd>=0&&!csw_live());
 reset_console();s_unlink(CSW_FIFO_PATH);
 puts("Console FIFO: automatic creation, idle/invalid input isolation, late endpoint retry, partial records, writer reconnect, non-FIFO rejection and Debug-only logs passed.");
}
static void temp_packet(u8*b,int value){memset(b,0,11);b[0]=37;b[2]=1;put32(b+3,4);put32(b+7,(u32)value);}
static void temperatures(void){
 memset(&temperature,0,sizeof(temperature));u8 b[12];
 temp_packet(b,18);vehicle_packet(b,11);assert(car.tempok&&car.temp==18);
 car_read_temperature("temp=20\n");assert(car.tempok&&car.temp==20);
 temp_packet(b,21);vehicle_packet(b,11);assert(car.temp==20);
 car_read_temperature("temp=999\n");assert(car.tempok&&car.temp==21);
 temp_packet(b,-1024);vehicle_packet(b,11);assert(!car.tempok);
 temp_packet(b,-60);vehicle_packet(b,11);assert(car.tempok&&car.temp==-60);
 temp_packet(b,85);vehicle_packet(b,11);assert(car.tempok&&car.temp==85);
 temp_packet(b,86);vehicle_packet(b,11);assert(!car.tempok);
 temp_packet(b,10);vehicle_packet(b,10);assert(!car.tempok);b[11]=0;vehicle_packet(b,12);assert(!car.tempok);
 b[0]=40;vehicle_packet(b,11);assert(!car.tempok);temp_packet(b,19);put32(b+3,99);vehicle_packet(b,11);assert(!car.tempok);
 temp_packet(b,17);vehicle_packet(b,11);vehicle_disconnect();assert(!car.tempok);
 car_read_temperature("temp=-4\n");temp_packet(b,10);vehicle_packet(b,11);vehicle_disconnect();assert(car.tempok&&car.temp==-4);
 memset(&temperature,0,sizeof(temperature));temperature_select();
 puts("Temperature providers: Focus priority, VehicleStatus fallback, invalid sentinels/ranges, exact packet validation and disconnect invalidation passed.");
}
static void socket_transport(void){
 vehicle_init();assert(vehicle.enabled&&!temperature.vehicle_connected&&!car.tempok);
 int probe=control_socket();if(probe<0){vehicle_close();puts("Host AF_UNIX SEQPACKET unavailable: transport test skipped; automatic initialization and protocol tests above passed.");return;}s_close(probe);
 int idx=2;assert(vehicle.listen[idx]>=0);char path[108];vehicle_path(3700,path);
 int client=control_socket();assert(client>=0&&control_address(client,path,1)==0);poll_vehicle();
 u8 b[11];temp_packet(b,23);assert(write(client,b,11)==11);poll_vehicle();assert(car.tempok&&car.temp==23);
 s_close(client);poll_vehicle();assert(!car.tempok);
 /* Another listener must not steal or unlink our live endpoint. */
 assert(vehicle_listener(3700)<0);assert(access(path,F_OK)==0);
 vehicle_close();assert(access(path,F_OK)<0);
 puts("VehicleStatus sockets: real seqpacket accept/read/disconnect and live-endpoint ownership passed.");
}
static void status_packet(u8*b,u32 item,u32 value){memset(b,0,11);b[0]=37;b[2]=1;put32(b+3,item);put32(b+7,value);}
static int unblanks,returns_to_first,nav_selects,nav_busy;
static long camera_ioctl(int fd,u32 req,long arg){
 assert(fd>=0);
 if(req==0x40044604u){
  assert(arg==0xfff000L&&vehicle_can.screen_valid&&!vehicle_can.screen_state);
  nav_selects++;return nav_busy?-16:0;
 }
 if(req==FB_GET_MODE){
  *(struct FrameFbMode*)arg=(struct FrameFbMode){.width=W,.height=H,.virtual_width=W,.virtual_height=2*H,.y_offset=H,.bits=16};
 }else if(req==FB_BLANK){assert(!arg);unblanks++;}
 else if(req==FB_PAN){assert(!((struct FrameFbMode*)arg)->y_offset);returns_to_first++;}
 else return -1;
 return 0;
}
static void can_headlights_and_states(void){
 u8 b[11];
 hud_capture_clock=1;hud_capture_ms=10000;
 memset(&gps,0,sizeof(gps));gps.fix=1;gps.lat=5497800;gps.lon=-161700;
 gps.year=2026;gps.mon=6;gps.day=21;gps.hour=12;gps.min=0;gps.sec=0; /* Noon Day */
 pref.theme=THEME_AUTO;pref.auto_solar=1;pref.auto_lights=1;pref.hoff=pref.moff=0;
 vehicle_disconnect();refresh_theme();assert(theme_resolved==0);
 /* Each valid headlight edge changes the daytime theme in the packet handler. */
 status_packet(b,2u,0u);vehicle_packet(b,11);assert(vehicle_can.lights_valid&&!vehicle_can.lights_on&&theme_resolved==0);
 status_packet(b,2u,2u);vehicle_packet(b,11);assert(!vehicle_can.lights_on&&theme_resolved==0);
 status_packet(b,2u,1u);vehicle_packet(b,11);assert(vehicle_can.lights_on&&theme_resolved==1);
 status_packet(b,2u,0u);vehicle_packet(b,11);assert(!vehicle_can.lights_on&&theme_resolved==0);
 /* The same lights-off edge preserves solar and custom Night. */
 gps.hour=23;gps.min=30;gps.mon=12;gps.day=21;
 status_packet(b,2u,1u);vehicle_packet(b,11);
 status_packet(b,2u,0u);vehicle_packet(b,11);assert(theme_resolved==1);
 pref.auto_solar=0;pref.day_start=420;pref.night_start=1200;
 status_packet(b,2u,1u);vehicle_packet(b,11);
 status_packet(b,2u,0u);vehicle_packet(b,11);assert(theme_resolved==1);
 pref.auto_solar=1;
 /* Setting auto_lights=0 disables tunnel Night override even when headlights are On. */
 gps.hour=12;gps.min=0;gps.mon=6;gps.day=21;
 status_packet(b,2u,1u);vehicle_packet(b,11);hud_capture_ms=25000;refresh_theme();assert(theme_resolved==1);
 pref.auto_lights=0;refresh_theme();assert(theme_resolved==0);
 pref.auto_lights=1;refresh_theme();assert(theme_resolved==1);
 /* Manual THEME_DAY overrides headlights. */
 pref.theme=THEME_DAY;refresh_theme();assert(theme_resolved==0);
 pref.theme=THEME_AUTO;refresh_theme();assert(theme_resolved==1);
 /* PAC03700 item 1 (UserPerceivedState) tracks 1->0 standby edge; item 3 tracks Screen. */
 status_packet(b,1u,1u);vehicle_packet(b,11);assert(vehicle_can.user_valid&&vehicle_can.user_state==1&&!vehicle_can.user_off_edge);
 status_packet(b,1u,0u);vehicle_packet(b,11);assert(vehicle_can.user_state==0&&vehicle_can.user_off_edge==1);
 status_packet(b,3u,0u);vehicle_packet(b,11);assert(vehicle_can.screen_valid&&vehicle_can.screen_state==0);
 frame_fb_test_ioctl=camera_ioctl;
 render_screen_return(90);assert(!screen_return.remaining);
 status_packet(b,3u,1u);vehicle_packet(b,11);render_screen_return(95);
 assert(!frame_fb_present(1,0,1)&&!nav_selects&&!unblanks);
 status_packet(b,3u,2u);vehicle_packet(b,11);assert(vehicle_can.screen_state==1);
 status_packet(b,3u,0u);vehicle_packet(b,11);render_screen_return(99);
 assert(!unblanks); /* Still in standby. */
 status_packet(b,1u,1u);vehicle_packet(b,11);
 frame_fb_ready=frame_fb_verified=1;render_screen_return(100);
 assert(unblanks==1&&renderer.pending&&!frame_fb_ready&&!frame_fb_verified&&frame_fb_page==1);
 u8 rows[H]={0};fb[W*H-1]=0xabcd;
 assert(frame_fb_present(0,rows,0)&&returns_to_first==1&&frame_fb_page==0);
 u16 last=0;assert(s_lseek(frame_fb_fd,sizeof(fb)-2,SEEK_SET_)==sizeof(fb)-2);
 assert(s_read(frame_fb_fd,&last,2)==2&&last==0xabcd);
 status_packet(b,3u,0u);vehicle_packet(b,11);render_screen_return(349);assert(unblanks==1);
 render_screen_return(350);render_screen_return(1000);render_screen_return(2000);assert(unblanks==3&&nav_selects==1);
 status_packet(b,3u,1u);vehicle_packet(b,11);vehicle_disconnect();
 status_packet(b,3u,0u);vehicle_packet(b,11);render_screen_return(2100);assert(unblanks==4);
 status_packet(b,3u,1u);vehicle_packet(b,11);render_screen_return(2500);assert(unblanks==4&&!screen_return.remaining);
 assert(nav_selects==2);
 /* Replay the reporter's two complete cycles, including a rapid re-entry
  * that must cancel both pending repaints and failed selector retries. */
 status_packet(b,3u,0u);vehicle_packet(b,11);render_screen_return(2550);
 int baseline=nav_selects;
 for(int i=0;i<2;i++){
  status_packet(b,3u,1u);vehicle_packet(b,11);render_screen_return(3000+i*1000);
  assert(nav_selects==baseline+i&&!screen_return.remaining);
  nav_busy=1;status_packet(b,3u,0u);vehicle_packet(b,11);render_screen_return(3100+i*1000);
  assert(nav_selects==baseline+i+1&&screen_return.select_source);
 }
 nav_busy=0;render_screen_return(4350);render_screen_return(5000);
 assert(nav_selects==baseline+3&&!screen_return.select_source&&!screen_return.remaining);
 frame_fb_test_ioctl=0;s_close(frame_fb_fd);frame_fb_fd=-1;
 /* Disconnect clears CAN state cleanly and restores Solar Day at noon. */
 vehicle_disconnect();refresh_theme();assert(!vehicle_can.lights_valid&&!vehicle_can.user_valid&&theme_resolved==0);
 hud_capture_clock=0;
 puts("CAN VehicleStatus: HeadLights (ID 2) instant tunnel entry and exit, solar/custom night fallback, manual/setting overrides, UserPerceivedState (ID 1) and Screen (ID 3) passed.");
}
static void update_remote_reconnect(void){
 reset_console();
 u32 next_scan=0;
 struct input_event16 e={0,0,EV_KEY,K_ENTER,1};
 for(int pass=0;pass<3;pass++){
  const char *path=pass==1?CLIO_HOST_ROOT "event2":INPUT_EVENT_PATH;
  assert(mkfifo(path,0600)==0);
  int writer=open(path,O_RDWR|O_NONBLOCK);assert(writer>=0);
  update_state=pass==2?UPD_FAILED:UPD_CONFIRM;
  e.code=pass?K_BACK:K_ENTER;
  assert(write(writer,&e,sizeof(e))==sizeof(e));
  poll_controls(next_scan-1,&next_scan);
  assert(input_lock==-1);
  poll_controls(next_scan,&next_scan);
  assert(input_lock==(pass==1?2:0));
  assert(update_state==(pass?UPD_CANCEL:UPD_INSTALL));
  s_close(writer);s_unlink(path);
  poll_controls(next_scan-400,&next_scan);
  assert(input_lock==-1);
 }
 update_state=UPD_OFF;
 reset_console();s_unlink(CSW_FIFO_PATH);
 puts("Update remote reconnect: OK to install, Back to cancel and Back after timeout passed.");
}
int main(void){update_remote_reconnect();console_protocol();console_ui();fifo_transport();temperatures();can_headlights_and_states();socket_transport();return 0;}
