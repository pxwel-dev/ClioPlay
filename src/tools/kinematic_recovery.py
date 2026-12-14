"""P1.3 research-only motion gates. GPS endpoint speed is not independent odometry.
Distances in CPR units (approx 1.11 m); speed in tenths mph, time ms.
No inferred time decomposition or native model writes.
"""
from dataclasses import dataclass
import struct
import traversal_recovery as tr

MODES = ('G3','G4','G5','G6')
UNIT_MM = 1110

@dataclass(frozen=True)
class Motion:
    centre: int
    tolerance: int
    lower: int
    upper: int
    contextual: bool = False


def motion(a, b, prev=None, following=None):
    """G3 mean-speed centre; G4 acceleration envelope; G5 optional endpoint slopes.

    Conservative rectangle integration of intersecting speed envelopes, with
    +/-2 m/s endpoint uncertainty and +/-12 CPR units position allowance.
    Acceleration +3/-5 m/s² is a candidate heuristic, not a physical limit.
    """
    if not tr.distance_budget(a,b):
        return None
    dt=b.ms-a.ms
    v0,v1=a.speed*45,b.speed*45
    if v1-v0>3*dt+4000 or v0-v1>5*dt+4000:
        return None
    centre=(v0+v1)*dt//(2000*UNIT_MM)
    tolerance=12+centre//4+dt*dt//(4000*UNIT_MM)
    def limits(t):
        return (max(0,v0-2000-5*t,v1-2000-3*(dt-t)),
                min(40000,v0+2000+3*t,v1+2000+5*(dt-t)))
    lo=hi=0
    for t in range(0,dt,250):
        end=min(dt,t+250); l0,h0=limits(t);l1,h1=limits(end)
        # lower is convex, upper concave: include a Lipschitz allowance for
        # an interior extremum (5 mm/s per ms, half interval width).
        pad=5*(end-t+1)//2
        lo+=max(0,min(l0,l1)-pad)*(end-t)
        hi+=(max(h0,h1)+pad)*(end-t)
    lower=max(0,lo//(1000*UNIT_MM)-12)
    upper=min(tr.distance_budget(a,b), (hi+1000*UNIT_MM-1)//(1000*UNIT_MM)+12)
    contextual=False
    if prev is not None and following is not None and _adjacent(prev,a) and _adjacent(b,following):
        s0=max(-5.,min(3.,(a.speed-prev.speed)*45/(a.ms-prev.ms)))
        s1=max(-5.,min(3.,(following.speed-b.speed)*45/(following.ms-b.ms)))
        # Integral of cubic Hermite speed curve; bounded correction, no
        # actual reconstructed samples, slopes only from outside the gap.
        correction=round((s0-s1)*dt*dt/(12000*UNIT_MM))
        correction=max(-centre//2,min(centre//2,correction))
        centre=max(0,centre+correction);contextual=True
    return Motion(centre,tolerance,lower,upper,contextual)


def _adjacent(a,b):
    return (a.arc==b.arc and a.total==b.total and a.along<=b.along and
            0<b.ms-a.ms<=3000 and a.epoch!=0xffffffff and b.epoch!=0xffffffff and
            a.epoch<=b.epoch and max(a.d2,b.d2)<=tr.MAX_D2 and
            32<=min(a.speed,b.speed) and max(a.speed,b.speed)<2000)


def accepts(mode,m,d):
    if m is None:return False
    if mode=='G3':return abs(d-m.centre)<=m.tolerance
    if not m.lower<=d<=m.upper:return False
    return mode=='G4' or abs(d-m.centre)<=m.tolerance


def same_arc(mode,a,b,prev=None,following=None):
    if not tr.same_arc(a,b):return False
    m=motion(a,b,prev,following) if mode in ('G5','G6') else motion(a,b)
    return accepts(mode,m,b.along-a.along)


def paths(topology,a,b):
    """Exhaust bounded G2 search, retaining all distinct physical sequences.
    Never infer uniqueness after a budget/format failure.
    """
    budget=tr.distance_budget(a,b); remaining=a.total-a.along+b.along
    if not budget or a.arc==b.arc or remaining>budget:return 'infeasible',{}
    found={};states=edges=0
    try:
        stack=[(s,(),0) for s in topology.sources(b.arc)]
        while stack:
            state,rev,dist=stack.pop();states+=1
            if states>tr.MAX_STATES:return 'budget',{}
            for fr,arc in topology.incoming(state):
                edges+=1
                if edges>tr.MAX_EDGES:return 'budget',{}
                if arc==a.arc:found[(a.arc,)+tuple(reversed(rev))+(b.arc,)]=remaining+dist
                length=topology.length(arc)
                if length<=0:return 'invalid',{}
                if remaining+dist+length>budget:continue
                if len(rev)>=tr.MAX_INTERMEDIATE:return 'budget',{}
                stack.append((fr,rev+(arc,),dist+length))
    except (ValueError,struct.error,OSError,KeyError):return 'invalid',{}
    return ('complete',found) if found else ('disconnected',{})


def choose(mode,found,m):
    if m is None:return 'motion_rejected',None
    if not found:return 'disconnected',None
    if mode!='G6':
        # G3-G5 are strictly filters on unique G2 paths.
        if len(found)!=1:return 'ambiguous',None
        path,d=next(iter(found.items()))
        return ('unique',path) if accepts(mode,m,d) else ('motion_rejected',None)
    # Score physically feasible paths; do not call this a calibrated probability.
    ranked=sorted(((d-m.centre)**2/max(1,m.tolerance)**2,p) for p,d in found.items() if m.lower<=d<=m.upper)
    if not ranked or ranked[0][0]>1:return 'motion_rejected',None
    if len(ranked)>1 and ranked[1][0]-ranked[0][0]<4:return 'ambiguous',None
    return ('scored' if len(found)>1 else 'unique',ranked[0][1])


def connecting_path(mode,topology,a,b,prev=None,following=None):
    status,found=paths(topology,a,b)
    if status!='complete':return status,None
    m=motion(a,b,prev,following) if mode in ('G5','G6') else motion(a,b)
    return choose(mode,found,m)
