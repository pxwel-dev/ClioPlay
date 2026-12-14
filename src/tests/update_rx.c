#include <stdio.h>
typedef unsigned short u16;
typedef unsigned char u8;
typedef short s16;
typedef int s32;
typedef unsigned u32;
#include "../clio843/src/update_modem.h"
static void update_packet(const u8 *bytes){fwrite(bytes+4,512,1,stdout);}
int main(void){
 struct UpdateRx rx={0};s16 x[2];
 while(fread(x,4,1,stdin))update_sample(&rx,x[0]);
}
