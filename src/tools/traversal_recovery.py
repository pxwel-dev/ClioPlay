"""Experimental fixed-lag gap recovery. No raw GPS synthesis or model writes.

Only a later reliable observation can close a gap. Same-arc bridges can recover
elapsed time; multi-arc bridges are path evidence ONLY (no inferred arc times).
CPR2 reverse adjacency preserves restriction-state transitions, unlike matching
physical geometry or joining OSM way IDs alone.
"""
from dataclasses import dataclass
import struct

MAX_GAP_MS = 12000
MAX_D2 = 100                 # roughly 11 m in CPR coordinates
MAX_STATES = 96
MAX_EDGES = 256
MAX_INTERMEDIATE = 4
NODE = struct.Struct('<iiIHHIIIIHHI')
ARC = struct.Struct('<IIIIIBBH')

@dataclass(frozen=True)
class Fix:
    arc: int
    along: int
    total: int
    d2: int
    ms: int
    speed: int               # tenths of mph
    epoch: int


def distance_budget(a, b):
    # CPR units approximately 1.11 m. Max endpoint speed + 12 m/s, capped
    # at 40 m/s; 12 units for projection jitter. Not a speed recommendation.
    dt = b.ms-a.ms
    if not 0 < dt <= MAX_GAP_MS or min(a.speed,b.speed)<32 or max(a.speed,b.speed)>=2000:
        return 0
    if max(a.d2,b.d2)>MAX_D2 or not (0<=a.along<=a.total<=100000 and 0<=b.along<=b.total<=100000):
        return 0
    # Epoch used only to reject backwards clocks; monotonic ms measures time.
    if a.epoch==0xffffffff or b.epoch==0xffffffff or b.epoch<a.epoch:
        return 0
    speed_mm_s=min(40000, max(a.speed,b.speed)*45+12000)
    return 12+speed_mm_s*dt//1110000


def same_arc(a,b):
    budget=distance_budget(a,b)
    if not budget or a.arc!=b.arc or a.total!=b.total or b.along<=a.along:
        return False
    progress=b.along-a.along
    # A path that leaves at the end and re-enters at the start would need at
    # least total+progress. Reject if that alternative is physically plausible.
    return progress<=budget and a.total+progress>budget


class Topology:
    """Bounded reverse search over actual base route-state edges, not shortcuts."""
    def __init__(self, pack):
        self.pack=pack
        f=pack._fp; f.seek(0)
        import replay_history as rh
        h=rh.CPR_HDR_STRUCT.unpack(f.read(rh.CPR_HDR_STRUCT.size))
        self.nodes,self.route_edges,self.src_refs=h[3],h[6],h[13]
        self.node_off,self.edge_off,self.src_off,self.arc_off=h[16],h[17],h[19],h[20]

    def read(self, off, n):
        self.pack._fp.seek(off); data=self.pack._fp.read(n)
        if len(data)!=n: raise ValueError('short graph read')
        return data

    def sources(self, arc):
        b=self.pack.read_base(arc)
        if not b or not 0<b[5]<=MAX_STATES or b[2]+b[5]>self.src_refs:
            raise ValueError('invalid or over-budget source states')
        s=struct.unpack('<%dI'%b[5],self.read(self.src_off+4*b[2],4*b[5]))
        if any(x>=self.nodes for x in s):raise ValueError('invalid source state')
        return s

    def incoming(self, state):
        if not 0<=state<self.nodes:raise ValueError('invalid node')
        _,_,first,count,*_=NODE.unpack(self.read(self.node_off+state*NODE.size,NODE.size))
        if count>MAX_EDGES or first+count>self.route_edges:raise ValueError('invalid or over-budget adjacency')
        ids=struct.unpack('<%dI'%count,self.read(self.edge_off+4*first,4*count))
        for rid in ids:
            if rid>=self.route_edges:raise ValueError('invalid route edge')
            fr,to,_,base,_,_,flags,_=ARC.unpack(self.read(self.arc_off+rid*ARC.size,ARC.size))
            if to!=state or fr>=self.nodes or base>=self.pack.base_edges or flags&1:
                raise ValueError('invalid base edge')
            yield fr,base

    def length(self, arc):
        import replay_history as rh
        pts=self.pack.read_geom(arc)
        if len(pts)<2:raise ValueError('missing geometry')
        return sum(rh.seg_units(*a,*b) for a,b in zip(pts,pts[1:]))


def connecting_path(topology,a,b):
    """Return (status,path) for one physically feasible directed base sequence.

    Bounds fail closed: if search cannot exhaust possibilities within limits,
    do not assert uniqueness. Multiple legal state paths with identical physical
    sequence count once. No route preference or static speed selects a winner.
    """
    budget=distance_budget(a,b)
    remaining=a.total-a.along+b.along
    if not budget or a.arc==b.arc or remaining>budget:return 'infeasible',None
    paths=set(); states=edges=0
    try:
        stack=[(s,(),0) for s in topology.sources(b.arc)]
        while stack:
            state,reverse,dist=stack.pop(); states+=1
            if states>MAX_STATES:return 'budget',None
            for fr,arc in topology.incoming(state):
                edges+=1
                if edges>MAX_EDGES:return 'budget',None
                if arc==a.arc:
                    paths.add((a.arc,)+tuple(reversed(reverse))+(b.arc,))
                    if len(paths)>1:return 'ambiguous',None
                    # Also consider reaching this same arc on an earlier loop;
                    # do not terminate search if a whole extra arc fits.
                length=topology.length(arc)
                if length<=0:return 'invalid',None
                if remaining+dist+length>budget:continue
                if len(reverse)>=MAX_INTERMEDIATE:return 'budget',None
                stack.append((fr,reverse+(arc,),dist+length))
    except (ValueError,struct.error, OSError):return 'invalid',None
    return ('unique',next(iter(paths))) if paths else ('disconnected',None)


def masked_reference(samples,packs,counts,topologies):
    """Hide fixes in non-overlapping windows of dense strict reference matches.

    This tests agreement with the full-data map-matched sequence, NOT surveyed
    road truth. Selection uses the full reference only to define eligible test
    windows; the predictor receives exactly the two gap endpoints.
    """
    import replay_history as rh
    ref=[]
    for s in samples:
        p=rh.pick_pack(packs,s.lat,s.lon)
        hit=p.snap(s.lat,s.lon,s.mph10,s.heading,require_unique=True) if p and s.mph10>=32 else None
        f=Fix(*hit,s.elapsed,s.mph10,s.epoch) if hit and hit[3]<=MAX_D2 else None
        ref.append((p,f))
    i=1
    while i+2<len(ref):
        p,a=ref[i]; pp,prev=ref[i-1]
        if not a or not prev or p is not pp or prev.arc!=a.arc or a.along<prev.along or not 0<a.ms-prev.ms<=3000 or a.epoch<prev.epoch:
            i+=1;continue
        # Alternate 4 s / 8 s masks deterministically (no parameter fitting).
        target=4000 if counts['windows']%2==0 else 8000
        j=i+1; last=a; seq=[a.arc]; valid=True
        while j<len(ref):
            q,b=ref[j]
            if not b or q is not p or not 0<b.ms-last.ms<=3000 or b.epoch<last.epoch or (b.arc==last.arc and b.along+20<last.along):
                valid=False;break
            if seq[-1]!=b.arc:seq.append(b.arc)
            last=b
            if b.ms-a.ms>=target:break
            j+=1
        if not valid or j>=len(ref) or last.ms-a.ms>MAX_GAP_MS or j<=i+1:
            i+=1;continue
        counts['windows']+=1
        kind='same' if a.arc==last.arc else 'turn'
        counts[kind+'_windows']+=1
        if kind=='same':path=(a.arc,) if same_arc(a,last) else None
        else:
            if p not in topologies:topologies[p]=Topology(p)
            status,path=connecting_path(topologies[p],a,last)
            counts['masked_turn_'+status]+=1
        if path is not None:
            counts[kind+'_accepted']+=1
            counts[kind+('_agree' if tuple(seq)==path else '_disagree')]+=1
        else:counts[kind+'_abstain']+=1
        i=j+1
