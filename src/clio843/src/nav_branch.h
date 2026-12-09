/* Standalone branch confirmation state machine. The routing adapter must
 * provide fresh unique directed-road observations, not proximity alone.
 * This header does NOT change a live route. */
#ifndef CLIO_NAV_BRANCH_H
#define CLIO_NAV_BRANCH_H
enum NiBranch { NI_BRANCH_UNKNOWN, NI_BRANCH_ORIGINAL, NI_BRANCH_ALTERNATIVE, NI_BRANCH_NEITHER };
enum NiBranchResult { NI_BRANCH_WAIT, NI_BRANCH_PICK_ORIGINAL, NI_BRANCH_PICK_ALTERNATIVE, NI_BRANCH_RECOVER, NI_BRANCH_INVALID };
struct NiBranchTracker {
 unsigned serial, revision, last_sample, last_at, pending_at, samples;
 unsigned progress;
 enum NiBranch branch;
 int active, have_sample, pending;
};
static inline void ni_branch_begin(struct NiBranchTracker*t,unsigned serial,unsigned revision){
 *t=(struct NiBranchTracker){0};t->serial=serial;t->revision=revision;t->active=1;
}
/* progress is monotonic along the selected directed path, in metres. It must
 * be produced by a revision-bound adapter, with shared geometry excluded. */
static inline enum NiBranchResult ni_branch_observe(struct NiBranchTracker*t,unsigned serial,unsigned revision,
 unsigned sample,unsigned now,enum NiBranch branch,unsigned progress,int after_fork,int trustworthy){
 if(!t->active||t->serial!=serial||t->revision!=revision){t->active=0;return NI_BRANCH_INVALID;}
 if(!after_fork)return NI_BRANCH_WAIT;
 if(!t->pending){t->pending=1;t->pending_at=now;}
 if(now-t->pending_at>=6000u){t->active=0;return NI_BRANCH_RECOVER;}
 if(t->have_sample&&sample==t->last_sample)return NI_BRANCH_WAIT;
 int continuous=t->have_sample&&now-t->last_at<=2500u;
 t->have_sample=1;t->last_sample=sample;t->last_at=now;
 if(!trustworthy||branch==NI_BRANCH_UNKNOWN){t->samples=0;t->branch=NI_BRANCH_UNKNOWN;return NI_BRANCH_WAIT;}
 if(!continuous||t->branch!=branch||progress<=t->progress)t->samples=1;
 else t->samples++;
 t->branch=branch;t->progress=progress;
 if(t->samples<3u)return NI_BRANCH_WAIT;
 t->active=0;
 return branch==NI_BRANCH_ORIGINAL?NI_BRANCH_PICK_ORIGINAL:branch==NI_BRANCH_ALTERNATIVE?NI_BRANCH_PICK_ALTERNATIVE:NI_BRANCH_RECOVER;
}
#endif
