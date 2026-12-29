static void call_text(int x,int y,int w,int h,int face,const char*text,u16 colour){
 while(face&&(width(text,face)>w||ink_bounds(text,face)->h>h-2))face--;
 box_text(x,y,w,h,face,text,colour);
}
/* HFP supplies zero to five bars, or an unknown reading. Never invent
 * reception or charge while a phone is still reporting its state. */
static void call_meters(struct HudBox b,int y,int inset){
 int x=b.x+inset;
 for(int i=0;i<5;i++){
  int height=3+2*i;
  round_rect(x+i*4,y+5-height,3,height,1,C_CYAN,
    handset.signal<=5&&i<handset.signal?15:4);
 }
 x=b.x+b.w-inset-21;
 round_rect(x,y-5,19,10,3,C_MUTED,13);
 round_rect(x+1,y-4,17,8,2,appearance_role(AP_HUD,C_PANEL),15);
 round_rect(x+19,y-2,2,4,1,C_MUTED,13);
 if(handset.battery>0&&handset.battery<=5)
  round_rect(x+2,y-3,handset.battery*3,6,1,handset.battery==1?C_WARN:C_CYAN,15);
}
