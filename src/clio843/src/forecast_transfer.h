/* H2 snapshot byte staging; strict chunk ordering and canonical Base64URL.
 * This layer owns no record interpretation or persistent data. */
#ifndef CLIO_FORECAST_TRANSFER_H
#define CLIO_FORECAST_TRANSFER_H
#include "forecast_wire.h"
#define WX_RECORD 92u
#define WX_SNAPSHOT_MAX 1488u
#define WX_CHUNK 60u
#define WX_TRANSFER_TIMEOUT 180000u
struct ForecastTransfer {u32 batch,length,received,started;u8 bytes[WX_SNAPSHOT_MAX];};
static void wx_transfer_reset(struct ForecastTransfer*t){t->batch=t->length=t->received=t->started=0;for(u32 i=0;i<WX_SNAPSHOT_MAX;i++)t->bytes[i]=0;}
static int wx_transfer_current(const struct ForecastTransfer*t,u32 batch,u32 ms){return batch&&batch==t->batch&&(u32)(ms-t->started)<WX_TRANSFER_TIMEOUT;}
static int wx_transfer_begin(struct ForecastTransfer*t,u32 batch,u32 n,u32 ms){if(!batch||batch>65535||n<16||n>WX_SNAPSHOT_MAX||(n-16)%WX_RECORD)return 0;if(wx_transfer_current(t,batch,ms))return t->length==n;wx_transfer_reset(t);t->batch=batch;t->length=n;t->started=ms;return 1;}
static int wx_transfer_data(struct ForecastTransfer*t,u32 batch,u32 index,const u8*p,u32 n,u32 ms){if(!wx_transfer_current(t,batch,ms)||index>=25||!p)return 0;u32 off=index*60;if(off>=t->length)return 0;u32 remain=t->length-off;if(n!=(remain<60?remain:60))return 0;if(off<t->received)return off+n<=t->received&&wfc_equal(t->bytes+off,p,n);if(off!=t->received)return 0;wfc_copy(t->bytes+off,p,n);t->received+=n;return 1;}
/* Strict unpadded Base64URL; reject noncanonical unused bits. */
static int wx_b64val(u8 c){if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='-')return 62;if(c=='_')return 63;return -1;}
static u32 wx_b64decode(const char*s,u32 n,u8*out){if(!s||!out||!n||n>80||n%4==1)return 0;u32 acc=0,bits=0,k=0;for(u32 i=0;i<n;i++){int v=wx_b64val((u8)s[i]);if(v<0)return 0;acc=(acc<<6)|(u32)v;bits+=6;if(bits>=8){bits-=8;out[k++]=(u8)(acc>>bits);acc&=(1u<<bits)-1u;}}return acc?0:k;}
static int wx_transfer_data_text(struct ForecastTransfer*t,u32 batch,u32 index,const char*s,u32 n,u32 ms){u8 chunk[60];u32 len=wx_b64decode(s,n,chunk);return len&&wx_transfer_data(t,batch,index,chunk,len,ms);}
#endif
