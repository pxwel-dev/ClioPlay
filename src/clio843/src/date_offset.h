/* Calendar presentation only. Raw mobility epochs remain unchanged.
 * GPS 1024-week rollover is exactly 7168 days, so weekday and hour are invariant.
 * Epoch 2000..2099 inclusive; all arithmetic is bounded unsigned 32-bit. */
#ifndef CLIO_DATE_OFFSET_H
#define CLIO_DATE_OFFSET_H
#define CLIO_DATE_UNKNOWN 0xffffffffu
#define CLIO_DATE_MAX 3155759999u
#define CLIO_DATE_OFFSET_LIMIT 20000
#define CLIO_DATE_ROLLOVER_DAYS 7168
#define CLIO_DATE_UNIX_BASE 946684800u
static int clio_date_offset_valid(int days){return days>=-CLIO_DATE_OFFSET_LIMIT&&days<=CLIO_DATE_OFFSET_LIMIT;}
static int clio_date_parse_offset(const char*s){
 int negative=0,value=0,n=0;
 if(*s=='+'||*s=='-'){negative=*s=='-';s++;}
 for(;*s;s++,n++){
  if(*s<'0'||*s>'9'||n>=5)return 0;
  value=value*10+*s-'0';
  if(value>CLIO_DATE_OFFSET_LIMIT)return 0;
 }
 return n?(negative?-value:value):0;
}
static u32 clio_date_shift(u32 raw,int days){
 if(raw>CLIO_DATE_MAX||!clio_date_offset_valid(days))return CLIO_DATE_UNKNOWN;
 u32 delta=(u32)(days<0?-days:days)*86400u;
 if(days<0){if(raw<delta)return CLIO_DATE_UNKNOWN;return raw-delta;}
 if(delta>CLIO_DATE_MAX-raw)return CLIO_DATE_UNKNOWN;
 return raw+delta;
}
static int clio_date_doy(u32 epoch){
 if(epoch>CLIO_DATE_MAX)return -1;
 u32 days=epoch/86400u;
 for(unsigned y=2000;y<=2099;y++){
  unsigned length=365u+(y%4u==0u);
  if(days<length)return (int)days;
  days-=length;
 }
 return -1;
}
static u32 clio_date_clock_utc(u32 corrected){
 if(corrected>CLIO_DATE_MAX)return 0;
 u32 utc=corrected+CLIO_DATE_UNIX_BASE;
 return utc>=1577836800u&&utc<2871763200u?utc:0;
}
#endif
