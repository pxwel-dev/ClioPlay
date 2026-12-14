/* Permanent history format boundary, independent of the software version.
 * Keep these names and the H503 plan layout stable across future releases.
 * An empty plan also becomes HA_READY before the first new drive.
 * All renames stay on the same volume. A durable move list precedes the
 * first rename. Never replace an archive or learn into a half-moved set. */
#define HA_ROOT STATE_DIR "/archive"
#define HA_DIR HA_ROOT "/v502"
#define HA_PLAN STATE_DIR "/hist503.new"
#define HA_TMP STATE_DIR "/hist503.tmp"
#define HA_READY STATE_DIR "/hist503.ok"
#define HA_DESKTOP STATE_DIR "/histmove.lck"
#define HA_RESTORED STATE_DIR "/histimp.dat"

struct HistoryFile {const char*from,*to;u32 magic;};
#define HA_FILE(name) {STATE_DIR "/" name,HA_DIR "/" name,0}
#define HA_LONG(old,name,magic) {STATE_DIR "/" old,HA_DIR "/" name,magic}
static const struct HistoryFile history_files[]={
 HA_FILE("history.dat"),HA_FILE("histprev.dat"),HA_FILE("mobility.dat"),HA_FILE("mobility.tmp"),
 HA_FILE("mobml.dat"),HA_FILE("mobml.tmp"),HA_FILE("mobni.dat"),HA_FILE("mobni.tmp"),
 HA_FILE("mobfav.dat"),HA_FILE("mobfav.tmp"),HA_FILE("lasttrip.dat"),
 HA_FILE("a6.dat"),HA_FILE("a6.bak"),HA_FILE("a6.tmp"),HA_FILE("a6.rev"),
 HA_FILE("a7.dat"),HA_FILE("a7.bak"),HA_FILE("a7.rev"),
 HA_LONG("history.prev.dat","oldprev.dat",MOB_BEGIN),
 HA_LONG("mobility-ml.dat","oldml.dat",MOB_ML_MAGIC),
 HA_LONG("mobility-intel.dat","oldni.dat",NI_MAGIC),
 HA_LONG("mobility-places.dat","oldfav.dat",0x3150464du),
 HA_LONG("mobility-ml.tmp","oldml.tmp",MOB_ML_MAGIC),
 HA_LONG("mobility-intel.tmp","oldni.tmp",NI_MAGIC),
 HA_LONG("mobility-places.tmp","oldfav.tmp",0x3150464du)
};
#undef HA_FILE
#undef HA_LONG
enum { HA_COUNT=sizeof(history_files)/sizeof(history_files[0]) };
struct HistoryItem {u32 size,signature,alias;};
struct HistoryPlan {u32 magic,mask;struct HistoryItem items[HA_COUNT];u32 crc;};
static int history_directory(const char*path){
#ifdef HOST_TEST
 if(mkdir(path,0700)&&errno!=EEXIST)return 0;
#else
 long r=sc2(39,(long)path,0700);if(r&&r!=-17)return 0;
#endif
 return 1;
}
static int history_sync(const char*path){
 long fd=s_open(path,O_RDONLY_,0);if(fd<0)return 0;
 int ok=!state_fsync(fd);return !s_close(fd)&&ok;
}
/* The FAT directory entry is moved, never copied. Check size and both
 * boundaries without scanning up to 128 MiB of GPS data on the device. */
static int history_probe(const char*path,struct HistoryItem*item,u32 magic){
 long fd=s_open(path,O_RDONLY_,0);
 if(fd<0){
#ifndef HOST_TEST
  if(fd==-36&&magic)return 0; /* old long name on an 8.3-only mount */
#endif
  return state_missing(fd)?0:-1;
 }
 long size=s_lseek(fd,0,SEEK_END_);
 u8 buf[256];unsigned n=size>256?256:(unsigned)size;
 int ok=size>=0&&!s_lseek(fd,0,SEEK_SET_)&&mob_read_all(fd,buf,n);
 if(ok&&magic&&(n<4||a6_get(buf)!=magic)){s_close(fd);return 0;}
 if(ok){
  item->size=(u32)size;item->signature=a6_crc(buf,n);
  if(size>256){
   ok=s_lseek(fd,size-n,SEEK_SET_)==size-n&&mob_read_all(fd,buf,n);
   if(ok)item->signature=mob_hash(item->signature,buf,n);
  }
 }
 return !s_close(fd)&&ok?1:-1;
}
static const char*history_source(unsigned i,unsigned alias,char*buf){
 const struct HistoryFile*f=&history_files[i];
 if(!alias)return f->from;
 copystr(buf,96,STATE_DIR "/");
 appendstr(buf,96,f->magic==MOB_BEGIN?"histor~":"mobili~");
 append_int(buf,96,alias);appendstr(buf,96,i>=HA_COUNT-3?".tmp":".dat");return buf;
}
static int history_plan(struct HistoryPlan*plan){
 memzero(plan,sizeof *plan);plan->magic=0x33303548u;
 for(unsigned i=0;i<HA_COUNT;i++){
  const struct HistoryFile*f=&history_files[i];struct HistoryItem tmp={0},*v=&plan->items[i];
  if(history_probe(f->to,&tmp,0)!=0)return 0;
  int found=history_probe(f->from,v,0);
#ifndef HOST_TEST
  if(found<0&&f->magic){
   long fd=s_open(f->from,O_RDONLY_,0);
   if(fd>=0)s_close(fd);
   if(fd==-36)found=0;
  }
#endif
  /* Only claim DOS aliases whose contents identify a ClioPlay model. */
  if(!found&&f->magic){
   char name[96];
   for(unsigned k=1;k<=9;k++){
    found=history_probe(history_source(i,k,name),v,f->magic);
    if(found){v->alias=k;break;}
   }
  }
  if(found<0)return 0;
  if(found)plan->mask|=1u<<i;
 }
 plan->crc=a6_crc((const u8*)plan,sizeof *plan-4);
 return state_write_file(HA_TMP,(const u8*)plan,sizeof *plan)==1&&
        !s_rename(HA_TMP,HA_PLAN)&&state_sync_dir();
}
static int history_read_plan(const char*file,struct HistoryPlan*p){
 long fd=s_open(file,O_RDONLY_,0);if(fd<0)return 0;
 u8 extra;int ok=mob_read_all(fd,p,sizeof *p)&&!s_read(fd,&extra,1);
 return !s_close(fd)&&ok&&p->magic==0x33303548u&&!(p->mask>>HA_COUNT)&&
   p->crc==a6_crc((const u8*)p,sizeof *p-4);
}
static int history_move(const struct HistoryPlan*plan,unsigned i){
 const struct HistoryItem*v=&plan->items[i];struct HistoryItem before={0},after={0};
 char buf[96];if(v->alias>9)return 0;
 const char*from=history_source(i,v->alias,buf),*to=history_files[i].to;
 int a=history_probe(from,&before,v->alias?history_files[i].magic:0);
 int b=history_probe(to,&after,0);
 if(a==1&&b==0){
  if(before.size!=v->size||before.signature!=v->signature||s_rename(from,to))return 0;
  b=history_probe(to,&after,0);
 }else if(a!=0||b!=1)return 0;
 return b==1&&v->size==after.size&&v->signature==after.signature;
}
static int history_archive_start(void){
 struct HistoryPlan plan;
 if(state_marker(HA_DESKTOP))return 0;
 if(state_marker(HA_READY))return history_read_plan(HA_READY,&plan)&&!state_marker(HA_PLAN);
 /* A receipt can only follow a completed transition. If its marker was
  * lost, preserve both sets of files and never classify restored drives
  * as legacy, even when the user has since deleted the archive. */
 if(state_marker(HA_RESTORED))return 0;
 if(!state_marker(HA_PLAN)&&!history_plan(&plan))return 0;
 if(!history_read_plan(HA_PLAN,&plan))return 0;
 if(plan.mask){
  if(!history_directory(HA_ROOT)||!history_directory(HA_DIR)||!history_sync(HA_ROOT))return 0;
  for(unsigned i=0;i<HA_COUNT;i++)if((plan.mask>>i&1)&&!history_move(&plan,i))return 0;
  if(!history_sync(HA_DIR)||!state_sync_dir())return 0;
 }
 return !s_rename(HA_PLAN,HA_READY)&&state_sync_dir();
}
static int history_has_archive(void){
 struct HistoryPlan p;if(!history_read_plan(HA_READY,&p))return 0;
 for(unsigned i=0;i<HA_COUNT;i++)if((p.mask>>i&1)&&state_marker(history_files[i].to))return 1;
 return 0;
}
static int history_delete_archive(void){
 struct HistoryPlan p;
 if(history_locked||state_marker(HA_DESKTOP)||!history_read_plan(HA_READY,&p))return 0;
 for(unsigned i=0;i<HA_COUNT;i++)if((p.mask>>i&1)&&!state_unlink_ok(history_files[i].to))return 0;
 return history_sync(HA_DIR)&&state_sync_dir();
}
