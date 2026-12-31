/* The driving sheet and the end-of-drive receipt share one optical target.
 * Geometry comes from the live dashboard so the clock, bay and glass agree
 * throughout a camera move. Acknowledgements only replace the matrix. */
static void dash_sync_progress(struct HudBox b){
 int y=b.y+b.h-15;
 if(!qr_pill_bt_ack){
  call_text(b.x+9,y-10,b.w-18,20,1,ui_tr("Scan to sync"),C_MUTED);
 }else if(qr_pill_total<=12){
  int start=b.x+(b.w-(qr_pill_total-1)*11)/2;
  for(int i=0;i<qr_pill_total;i++){
   u16 ink=i==qr_pill_idx?dash_accent():i<qr_pill_idx?C_WHITE:C_BORDER;
   dash_aa_capsule((start+i*11)*8,y*8,0,i==qr_pill_idx?26:18,ink,15);
  }
 }else{
  char prog[24]="";
  append_int(prog,sizeof(prog),qr_pill_idx+1);
  appendstr(prog,sizeof(prog)," / ");
  append_int(prog,sizeof(prog),qr_pill_total);
  call_text(b.x+9,y-10,b.w-18,20,1,prog,dash_accent());
 }
}
static void dash_sync_surface(struct HudBox b,int q){
 if(!b.a||b.w<=8||b.h<=8)return;
 dash_glass(b,0);
 if(!q)return;
 int x=clip_x,right=clip_right,y=clip_y,bottom=clip_bottom,ink=hud_ink_alpha;
 if(clip_x<b.x+4)clip_x=b.x+4;
 if(clip_right>b.x+b.w-4)clip_right=b.x+b.w-4;
 if(clip_y<b.y+3)clip_y=b.y+3;
 if(clip_bottom>b.y+b.h-3)clip_bottom=b.y+b.h-3;
 hud_ink_alpha=(q*16+128)>>8;
 int cx=b.x+b.w/2;
 if(qr_pill_active==1){
  /* Keep integral modules and four quiet modules on every edge. The
   * journey row can still be retracting when a request arrives. */
  int pad=(b.h-154)/2;
  call_text(b.x+9,b.y+1+(pad-22)/2,b.w-18,22,3,ui_tr("Sync to phone"),C_WHITE);
  qr_draw_matrix(&qr_pill_mat,cx,b.y+b.h/2,154,hud_ink_alpha);
  dash_sync_progress(b);
 }else if(qr_pill_active==2||(qr_pill_total&&qr_closed_ms)){
  int cy=b.y+b.h/2-16;
  gps_ring(cx*8,cy*8,23*8,0,dash_accent(),15);
  for(int i=-10;i<=14;i++){
   int dy=i<=-2?i+10:6-i;
   dash_aa_capsule((cx+i)*8,(cy+dy)*8,0,14,appearance_role(AP_HUD,C_PANEL),15);
  }
  call_text(b.x+8,cy+32,b.w-16,24,3,ui_tr("Synced"),C_WHITE);
 }else call_text(b.x+8,b.y,b.w-16,b.h,3,ui_tr("Sync failed"),C_WHITE);
 clip_x=x;clip_right=right;clip_y=y;clip_bottom=bottom;hud_ink_alpha=ink;
}
static void dash_sync_draw(struct HudBox b,u32 now){
 int q=frame_ease(now-qr_transition_at(),qr_transition_ms());
 dash_sync_surface(b,q);
}

static void dash_receipt_stats(struct HudBox b,const struct TripReceipt*r){
 char values[4][32]={{0}};
 append_miles(values[0],sizeof(values[0]),r->dist_m);
 ts_format_duration(values[1],sizeof(values[1]),r->dur_s);
 ts_format_speed(values[2],sizeof(values[2]),r->avg_mph10);
 ts_format_speed(values[3],sizeof(values[3]),r->max_mph10);
 const char*names[]={"Distance","Duration","Avg speed","Top speed"};
 int col=(b.w-16)/2;
 for(int row=0;row<2;row++){
  int face=4;
  for(int i=row*2;i<row*2+2;i++)face=dash_fit(values[i],col-6,face);
  for(int k=0;k<2;k++){
   int i=row*2+k,x=b.x+8+(ui_language_rtl()?1-k:k)*col,y=b.y+10+row*70;
   call_text(x+3,y,col-6,18,1,ui_tr(names[i]),C_MUTED);
   call_text(x+3,y+21,col-6,30,face,values[i],C_WHITE);
  }
 }
 dash_rule(b,b.y+70);
}
static void dash_receipt_action(struct HudBox b,u32 now){
 int timed=ts_mode==TS_SHUTDOWN||ts_mode==TS_STANDBY;
 int x=b.x+10,w=b.w-20,y=b.y+b.h-(timed?58:52);
 char label[96]="";
 copystr(label,sizeof(label),ts_mode==TS_SHUTDOWN?ts_shutdown_action_label():ui_tr("Done"));
 u32 total=ts_mode==TS_SHUTDOWN?TS_SHUTDOWN_MS:TS_STANDBY_MS;
 u32 left=time_before_u32(now,ts_deadline_ms)?ts_deadline_ms-now:0;
 if(left>total)left=total;
 int scanning=ts_scan_paused||qr_pill_active==2;
 if(timed&&!scanning&&left){
  appendstr(label,sizeof(label)," (");append_int(label,sizeof(label),udiv32(left+999u,1000u));
  appendstr(label,sizeof(label),"s)");
 }
 round_rect(x,y,w,38,9,C_ACTIVE,15);
 call_text(x+6,y,w-12,38,3,label,C_ACTIVE_TEXT);
 if(!timed)return;
 int fill=udiv32(left*(u32)w,total);
 if(qr_pill_active==2)fill=w;
 else if(ts_scan_paused&&qr_pill_total>0){
  fill=udiv32((u32)(qr_pill_idx+1)*w,(u32)qr_pill_total);
  if(fill>w)fill=w;
  if(fill<4)fill=4;
 }
 round_rect(x,y+45,w,4,2,C_BORDER,9);
 if(fill)round_rect(x,y+45,fill,4,2,dash_accent(),15);
}
static void ts_draw(u32 now){
 if(!ts_active)return;
 const struct TripReceipt*r=ts_summary_receipt();
 if(!r)return;
 u32 age=now-ts_opened_ms,duration=ts_transition_ms();
 u32 lead=duration/2;
 int sweep=frame_ease(age,lead);
 int q=age<lead?0:frame_ease(age-lead,duration-lead);
 int extent=dash_motion.ready?iabs32(dash_motion.side):DASH_BALANCED;
 int panel=extent>DASH_BALANCED?extent:DASH_BALANCED;
 int x=(pref.map_right?panel:0)+DASH_MARGIN,w=W-panel-2*DASH_MARGIN;
 struct HudBox head=hud_box(x,DASH_MARGIN,w,DASH_TOP_H);
 struct HudBox stats=hud_box(x,DASH_BODY_Y,w,DASH_BODY_H);
 dash_bay_surface(extent,pref.map_right,sweep);
 int column=dash_column_width(),compact=extent<column?256-extent*256/column:0;
 dash_clock_view(dash_clock_pose(),dash_stack.extra,now,compact);
 if(extent){
  struct HudBox sync=dash_body_pose(extent,pref.map_right,dash_stack.extra);
  int done=qr_pill_active==2?frame_ease(now-qr_pill_done_ms,qr_transition_ms()):sweep;
  dash_sync_surface(sync,done);
 }
 /* Reveal the statistics only over glass. The code never moves with the wipe. */
 int entering=hud_lerp(pref.map_right?-10:10,0,q);
 x+=entering;head.x=stats.x=x;
 head.a=stats.a=q;
 if(!q)return;
 dash_glass(head,0);dash_glass(stats,0);
 int ink=hud_ink_alpha;hud_ink_alpha=(q*16+128)>>8;
 const char*name=r->dest_name[0]?place_display_name(r->dest_name):"";
 char sub[128]="";
 u32 trips=ts_session_trip_count();
 if(trips>1u){
  append_int(sub,sizeof(sub),(int)trips);appendstr(sub,sizeof(sub)," ");appendstr(sub,sizeof(sub),ui_tr("trips"));
  if(*name){appendstr(sub,sizeof(sub)," · ");appendstr(sub,sizeof(sub),name);}
 }else if(*name)copystr(sub,sizeof(sub),name);
 if(sub[0]){
  call_text(x+10,head.y+2,w-20,21,3,ui_tr("Trip summary"),C_WHITE);
  call_text(x+10,head.y+23,w-20,17,1,sub,dash_accent());
 }else call_text(x+10,head.y,w-20,head.h,4,ui_tr("Trip summary"),C_WHITE);
 dash_receipt_stats(stats,r);
 dash_receipt_action(stats,now);
 hud_ink_alpha=ink;
}
