/* Intelligent Navigation: bounded, session-scoped invitation ledger.
 * No libc, allocation, wall clock, persistent writes or drawing side effects.
 * All times are unsigned 32-bit monotonic milliseconds. */
#ifndef CLIO_NAV_INVITATION_H
#define CLIO_NAV_INVITATION_H
#define NI_INV_DURATION_MS 30000u
#define NI_INV_CAPACITY 64u
struct NiInviteKey {
 unsigned kind;
 int lat, lon, target_lat, target_lon;
};
struct NiInviteEntry { struct NiInviteKey key; unsigned shown_at; int expired; };
struct NiInviteBook { unsigned session, count; struct NiInviteEntry entries[NI_INV_CAPACITY]; };
typedef int (*NiInviteEqual)(const struct NiInviteKey *,const struct NiInviteKey *);
static inline void ni_inv_reset(struct NiInviteBook *b,unsigned session){b->session=session;b->count=0;}
static inline int ni_inv_index(const struct NiInviteBook*b,const struct NiInviteKey*k,NiInviteEqual equal){
 for(unsigned i=0;i<b->count;i++)if(equal(&b->entries[i].key,k))return (int)i;
 return -1;
}
static inline unsigned ni_inv_remaining(const struct NiInviteBook*b,const struct NiInviteKey*k,NiInviteEqual equal,unsigned now){
 int i=ni_inv_index(b,k,equal);
 if(i<0)return b->count<NI_INV_CAPACITY?NI_INV_DURATION_MS:0;
 if(b->entries[i].expired)return 0;
 unsigned age=now-b->entries[i].shown_at;
 return age<NI_INV_DURATION_MS?NI_INV_DURATION_MS-age:0;
}
/* Commit only after the actual framebuffer is presented, not during layout
 * or speculative rendering. Refreshing a candidate never restarts its clock. */
static inline int ni_inv_present(struct NiInviteBook*b,const struct NiInviteKey*k,NiInviteEqual equal,unsigned now){
 int i=ni_inv_index(b,k,equal);
 if(i>=0)return ni_inv_remaining(b,k,equal,now)!=0;
 if(b->count>=NI_INV_CAPACITY)return 0;
 struct NiInviteEntry *e=&b->entries[b->count++];
 e->key=*k;e->shown_at=now;e->expired=0;return 1;
}
/* Latch elapsed entries so even a full monotonic clock wrap cannot resurrect
 * a previous invitation during an unusually long session. */
static inline void ni_inv_tick(struct NiInviteBook*b,unsigned now){
 for(unsigned i=0;i<b->count;i++)if(now-b->entries[i].shown_at>=NI_INV_DURATION_MS)b->entries[i].expired=1;
}
static inline void ni_inv_expire(struct NiInviteBook*b,const struct NiInviteKey*k,NiInviteEqual equal,unsigned now){
 int i=ni_inv_index(b,k,equal);
 if(i>=0){b->entries[i].expired=1;return;}
 if(b->count>=NI_INV_CAPACITY)return;
 struct NiInviteEntry *e=&b->entries[b->count++];
 e->key=*k;e->shown_at=now;e->expired=1;
}
static inline void ni_inv_extend(struct NiInviteBook*b,const struct NiInviteKey*k,NiInviteEqual equal,unsigned now,unsigned min_remaining_ms){
 int i=ni_inv_index(b,k,equal);
 if(i<0||b->entries[i].expired)return;
 unsigned age=now-b->entries[i].shown_at;
 if(age>=NI_INV_DURATION_MS){b->entries[i].expired=1;return;}
 unsigned rem=NI_INV_DURATION_MS-age;
 unsigned want=min_remaining_ms>NI_INV_DURATION_MS?NI_INV_DURATION_MS:min_remaining_ms;
 if(rem<want)b->entries[i].shown_at=now-(NI_INV_DURATION_MS-want);
}
#endif
