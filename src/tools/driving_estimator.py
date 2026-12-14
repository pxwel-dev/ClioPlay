"""P2.1 journey-weighted Q8 class estimators; offline research only."""
from dataclasses import dataclass, field
QUALITY, ROBUST, RECENCY = 1, 2, 4

def clamp(x, lo, hi):
    return max(lo, min(hi, x))

def quality(o):
    known = o.moving_ms + o.slow_ms + o.stopped_ms
    if not (0 < o.covered_u <= o.total_u and known > 0 and
            min(o.moving_ms,o.slow_ms,o.stopped_ms,o.unknown_ms)>=0):
        return 0
    a = o.covered_u*256//o.total_u
    b = known*256//(known+o.unknown_ms)
    return max(1,a*b//256) if b else 0

@dataclass
class State:
    ratio: int = 256
    mass: int = 0
    count: int = 0

@dataclass
class Model:
    flags: int
    states: list = field(default_factory=lambda:[State() for _ in range(8)])

    def factor(self,c):
        s=self.states[c]
        return clamp((2048*256+s.mass*s.ratio)//(2048+s.mass),230,512) if s.count>=4 else 256

    def predict(self,o):
        return max(1,(o.base_ds*self.factor(o.cls)+128)//256)

    def commit(self, observations):
        stages=[[0,0,0] for _ in range(8)]
        for o in observations:
            if not (0<=o.cls<8 and 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000):continue
            s,t=self.states[o.cls],stages[o.cls]
            if t[2]>=200:continue
            w=quality(o) if self.flags&QUALITY else 256
            if not w:continue
            r=clamp((o.actual_ds*256+o.base_ds//2)//o.base_ds,180,512)
            if self.flags&ROBUST and s.count>=4 and s.mass>=1024:
                r=clamp(r,s.ratio-128,s.ratio+128)
            t[0]+=w*r;t[1]+=w;t[2]+=1
        for s,(weighted,mass,count) in zip(self.states,stages):
            if self.flags&RECENCY:s.mass=s.mass*245//256
            if not count:continue
            r=(weighted+mass//2)//mass;w=(mass+count//2)//count
            s.ratio=clamp((s.ratio*s.mass+r*w)//(s.mass+w),218,512)
            s.mass=min(8192,s.mass+w);s.count=min(60000,s.count+1)
