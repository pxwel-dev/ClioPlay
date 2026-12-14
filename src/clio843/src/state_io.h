/* Common durable state I/O. No format, privacy policy or publication policy.
 * Callers own slot/rename semantics and handle directory-sync uncertainty. */
#ifndef CLIO_STATE_IO_H
#define CLIO_STATE_IO_H
#ifdef HOST_TEST
#define STATE_DIR CLIO_HOST_ROOT "clio843"
#else
#define STATE_DIR "./clio843"
#endif
static long state_fsync(int fd){
#ifdef HOST_TEST
 return fsync(fd);
#else
 return sc1(118,fd);
#endif
}
static int state_sync_dir(void){long fd=s_open(STATE_DIR,O_RDONLY_,0);if(fd<0)return 0;long ok=state_fsync((int)fd),closed=s_close((int)fd);return ok==0&&closed==0;}
static int state_missing(long rc){
#ifdef HOST_TEST
 return rc<0&&errno==ENOENT;
#else
 return rc==-2;
#endif
}
static int state_unlink_ok(const char*p){long rc=s_unlink(p);return rc==0||state_missing(rc);}
static int state_marker(const char*p){long fd=s_open(p,O_RDONLY_,0);if(fd<0)return !state_missing(fd);s_close((int)fd);return 1;}
static int state_mark(const char*p){long fd=s_open(p,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);if(fd<0)return 0;long flushed=state_fsync((int)fd),closed=s_close((int)fd);return !flushed&&!closed&&state_sync_dir();}
/* -1: failed open (do not unlink an existing path); 0: failed write/sync/close;
 * 1: file contents durable. Parent directory publication is the caller's job. */
static int state_write_file(const char*path,const u8*b,unsigned n){
 long fd=s_open(path,O_WRONLY_|O_CREAT_|O_TRUNC_,0600);if(fd<0)return -1;
 long wrote=s_write((int)fd,b,n),flushed=wrote==(long)n?state_fsync((int)fd):-1,closed=s_close((int)fd);
 return wrote==(long)n&&!flushed&&!closed;
}
#endif
