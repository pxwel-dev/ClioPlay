"""Research-only RPTR: bounded legal path enumeration and soft assignments.
No native activation, inferred per-arc timing, or persistent model writes.
CPR distance units approximate 1.11 m; static base cost is deciseconds.
"""
from dataclasses import dataclass
from functools import lru_cache
import heapq
import math
import struct
import traversal_recovery as tr
import kinematic_recovery as kr

MODES=('G8a','G8b','G8c','G8c-envelope','G8d-distance','G8d-distance-turn','G8d-cost','G8d-turn','G8e','G8e-envelope')
TAU_S=10.0
DISTANCE_SCALE_M=100.0
TURN_S=3.0
TURN_DEG=35.0
SHARP_DEG=135.0

@dataclass(frozen=True)
class Limits:
    states:int=96
    edges:int=256
    intermediate:int=4
    candidates:int=64

BASE=Limits()
WIDE=Limits(384,1024,8,64)

@dataclass
class Search:
    status:str
    paths:dict
    states:int=0
    edges:int=0
    pruned:int=0
    reason:str=''

class Topology(tr.Topology):
    @lru_cache(maxsize=16384)
    def node_lat(self,state):
        if not 0<=state<self.nodes:raise ValueError('bad state')
        return struct.unpack('<i',self.read(self.node_off+state*tr.NODE.size,4))[0]
    @lru_cache(maxsize=16384)
    def length(self,arc):return super().length(arc)
    def geom(self,arc):
        pts=self.pack.read_geom(arc)
        if len(pts)<2:raise ValueError('missing geometry')
        return pts
    def cost(self,arc):
        b=self.pack.read_base(arc)
        if not b or b[0]<=0:raise ValueError('bad base cost')
        return b[0]/10
    def start_end_lat(self,a):return self.geom(a.arc)[-1][0]


def enumerate_paths(t,a,b,limits=BASE,prune=True,best_first=True):
    """Reverse legal state search. Only complete searches yield assignments.

    Latitude lower bound is admissible on CPR2 builder graphs: state lat is
    physical junction lat and each geometry length >= absolute latitude delta.
    Endpoint arc suffix/prefix distances are counted once. Preserve cycles that
    fit the physical envelope, deduplicate physical sequences, never silently
    truncate depth or candidate count. Ordering is not a proof of completeness.
    """
    budget=tr.distance_budget(a,b); fixed=a.total-a.along+b.along
    out=Search('disconnected',{})
    if not budget or not a.total or not b.total or a.arc==b.arc or fixed>budget:
        out.status='infeasible';return out
    todo=[];serial=0;incomplete=set()
    try:
        lat=t.start_end_lat(a) if prune else 0
        def push(state,rev,dist):
            nonlocal serial
            lb=abs(t.node_lat(state)-lat) if prune else 0
            if fixed+dist+lb>budget:
                out.pruned+=1;return
            # Distance lower bound first. Cost prior is for assignment only;
            # do not prune on behavioural assumptions.
            serial+=1
            heapq.heappush(todo,(dist+lb if best_first else -serial,serial,state,rev,dist))
        for s in t.sources(b.arc):push(s,(),0)
        while todo:
            if out.states>=limits.states:incomplete.add('states');break
            _,_,state,rev,dist=heapq.heappop(todo);out.states+=1
            for fr,arc in t.incoming(state):
                if out.edges>=limits.edges:incomplete.add('edges');break
                out.edges+=1
                if arc==a.arc:
                    p=(a.arc,)+tuple(reversed(rev))+(b.arc,)
                    if p not in out.paths and len(out.paths)>=limits.candidates:
                        incomplete.add('candidates');break
                    out.paths[p]=fixed+dist
                length=t.length(arc)
                if length<=0:raise ValueError('zero length')
                if fixed+dist+length>budget:continue
                if prune and fixed+dist+length+abs(t.node_lat(fr)-lat)>budget:
                    out.pruned+=1;continue
                if len(rev)>=limits.intermediate:
                    incomplete.add('depth');continue
                push(fr,rev+(arc,),dist+length)
            if 'edges' in incomplete or 'candidates' in incomplete:break
    except (ValueError,struct.error,OSError,KeyError,IndexError):
        out.status='invalid';out.paths={};return out
    if incomplete:
        out.status='budget';out.reason='+'.join(sorted(incomplete));out.paths={}
    elif out.paths:out.status='complete'
    return out


def tangent(points,at_end):
    # Ignore duplicate endpoints; heading in local geographic metric.
    pairs=list(zip(points,points[1:]))
    for a,b in reversed(pairs) if at_end else pairs:
        dy=b[0]-a[0];dx=(b[1]-a[1])*math.cos(math.radians((a[0]+b[0])/200000))
        if dx or dy:return math.atan2(dy,dx)
    raise ValueError('degenerate geometry')

@dataclass(frozen=True)
class Features:
    distance:int
    time_s:float
    turns:int
    sharp:int


def features(t,path,d,a,b):
    # Partial endpoint arcs; all intermediate arc costs in full. No turn cost
    # is embedded in builder's base speed-derived cost; separate ablation.
    cost=t.cost(path[0])*(a.total-a.along)/a.total+t.cost(path[-1])*b.along/b.total
    cost+=sum(t.cost(x) for x in path[1:-1])
    angles=[]
    for x,y in zip(path,path[1:]):
        angle=abs(math.degrees(math.remainder(tangent(t.geom(y),False)-tangent(t.geom(x),True),2*math.pi)))
        angles.append(angle)
    return Features(d,cost,sum(x>=TURN_DEG for x in angles),sum(x>=SHARP_DEG for x in angles))


def assign(mode,found,m3,m5):
    """Conditional weights on a *complete* candidate set; not calibrated.
    G4 envelope only in explicit ablations, not mandatory in G8e. A rejected
    candidate receives zero mass, and if all are rejected return no assignment.
    """
    if mode not in MODES:raise ValueError('unknown mode')
    motion=m3 if mode=='G8b' else m5
    use_motion=mode in ('G8b','G8c','G8c-envelope','G8e','G8e-envelope')
    use_cost=mode in ('G8d-cost','G8d-turn','G8e','G8e-envelope')
    use_turn=mode in ('G8d-distance-turn','G8d-turn','G8e','G8e-envelope')
    use_distance=mode in ('G8d-distance','G8d-distance-turn')
    if use_motion and motion is None:return {}
    scores={}
    for p,f in found.items():
        if mode.endswith('-envelope') and not motion.lower<=f.distance<=motion.upper:continue
        s=0.0
        if use_motion:s-=0.5*((f.distance-motion.centre)/max(1,motion.tolerance))**2
        if use_cost:s-=f.time_s/TAU_S
        if use_distance:s-=f.distance*1.11/DISTANCE_SCALE_M
        if use_turn:s-=TURN_S*(f.turns+f.sharp)/TAU_S
        scores[p]=s
    if not scores:return {}
    hi=max(scores.values());weights={p:math.exp(s-hi) for p,s in scores.items()};z=sum(weights.values())
    return {p:w/z for p,w in weights.items()}


def occupancy(weights):
    """Probability of visiting each arc at least once, conditional on set.
    Shared arcs retain support; no fake fractional independent observations.
    """
    out={}
    for p,w in weights.items():
        for arc in set(p):out[arc]=out.get(arc,0)+w
    return out


def ordered_subsequence(reference,path):
    """Diagnostic only: could the reference have skipped intermediate arcs?"""
    it=iter(path)
    return all(any(x==a for x in it) for a in reference)
