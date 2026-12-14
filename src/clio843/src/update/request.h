#define UPDATE_REQUEST "/tmp/clupd.req"
static void update_listen(void){
 int fd=s_open(UPDATE_REQUEST,O_RDONLY_,0);
 if(fd<0)return;
 u32 sent;
 long n=s_read(fd,&sent,sizeof(sent));
 s_close(fd);s_unlink(UPDATE_REQUEST);
 if(n!=sizeof(sent)||s_now_ms()-sent>2000u||ts_mode!=TS_NONE||
    !hw_bluetooth_enabled||!gps_stationary_now(s_now_ms())||
    update_marker(UPDATE_PENDING)||update_marker(UPDATE_TRIAL))return;
 update_state=UPD_ARM;
}
