"""P2.2 research models. Time categories are observational proxies, not causes.

No unknown time is allocated to a motion category. All split models learn
only from fully observed accepted traversals. No target motion is read at
prediction time. Units: deciseconds; ratios dimensionless.
"""
from collections import defaultdict
from dataclasses import dataclass, field
import math
import evaluate_navigation as ev
import driving_estimator as de


def split(o):
    """Equivalent full-arc time components, using the SAME scaling as target.

    Not measured full-arc time; return None if decomposition is unidentifiable.
    """
    parts=(o.moving_ms,o.slow_ms,o.stopped_ms,o.unknown_ms)
    if min(parts)<0 or not sum(parts) or o.unknown_ms or not (0<o.covered_u<=o.total_u):
        return None
    return tuple(o.actual_ds*x/sum(parts) for x in parts[:3])

@dataclass
class State:
    moving: float=1.
    delay: float=0.
    count: int=0

@dataclass
class SplitModel:
    additive: bool=False
    cap: bool=True
    states: list=field(default_factory=lambda:[State() for _ in range(8)])
    fallback: object=field(default_factory=lambda:ev.ClassModel(512,512))

    def predict(self,o):
        s=self.states[o.cls]
        if s.count<4:return self.fallback.predict(o)
        n=min(s.count,32)
        moving=(8+n*s.moving)/(8+n)*o.base_ds
        delay=n*s.delay/(8+n)*(1 if self.additive else o.base_ds)
        value=moving+delay
        if self.cap:value=max(o.base_ds*230/256,min(o.base_ds*2,value))
        return max(1,math.floor(value+.5))

    def commit(self,observations):
        self.fallback.commit(observations)
        groups=defaultdict(list)
        for o in observations:
            if not (0<=o.cls<8 and 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000):continue
            parts=split(o)
            if parts is None or len(groups[o.cls])>=200:continue
            m,c,s=parts
            # No causal delay attribution: creeping+stationary proxy only.
            groups[o.cls].append((m/o.base_ds,(c+s)/(1 if self.additive else o.base_ds)))
        for cls,vals in groups.items():
            s=self.states[cls];n=min(s.count,32)
            s.moving=(n*s.moving+sum(v[0] for v in vals)/len(vals))/(n+1)
            s.delay=(n*s.delay+sum(v[1] for v in vals)/len(vals))/(n+1)
            s.count=min(60000,s.count+1)

@dataclass
class TotalModel:
    """Matched unbounded/shrunk total-ratio control, direct-only or all."""
    direct: bool=False
    states: list=field(default_factory=lambda:[State() for _ in range(8)])
    fallback: object=field(default_factory=lambda:ev.ClassModel(512,512))
    def predict(self,o):
        s=self.states[o.cls];n=min(s.count,32)
        return max(1,math.floor(o.base_ds*(8+n*s.moving)/(8+n)+.5)) if s.count>=4 else self.fallback.predict(o)
    def commit(self,obs):
        self.fallback.commit(obs); groups=defaultdict(list)
        for o in obs:
            if 0<=o.cls<8 and 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000 and (not self.direct or split(o) is not None) and len(groups[o.cls])<200:
                groups[o.cls].append(o.actual_ds/o.base_ds)
        for c,g in groups.items():
            s=self.states[c];n=min(s.count,32);s.moving=(n*s.moving+sum(g)/len(g))/(n+1);s.count=min(60000,s.count+1)

class QualityRelative(de.Model):
    """Quality affects within-session ratio, not between-session support."""
    def __init__(self):super().__init__(0)
    def commit(self,observations):
        groups=defaultdict(list)
        for o in observations:
            if not (0<=o.cls<8 and 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000):continue
            w=de.quality(o)
            if w and len(groups[o.cls])<200:groups[o.cls].append((w,de.clamp((o.actual_ds*256+o.base_ds//2)//o.base_ds,180,512)))
        for c,vals in groups.items():
            s=self.states[c];mass=sum(w for w,r in vals)
            r=(sum(w*r for w,r in vals)+mass//2)//mass
            s.ratio=de.clamp((s.ratio*s.mass+r*256)//(s.mass+256),218,512)
            s.mass=min(8192,s.mass+256);s.count=min(60000,s.count+1)
