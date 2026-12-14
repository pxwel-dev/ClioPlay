"""P2.4: one aggregate constraint per disjoint gap, not per-arc pseudo-labels.
Frozen path weights; regression on expected partial-path exposure. Offline only.
"""
from dataclasses import dataclass, field
import math
import evaluate_navigation as ev
import replay_history as rh

RIDGE=8.0
BOUND=.5

@dataclass(frozen=True)
class Gap:
    elapsed_ds: float
    paths: tuple  # (conditional weight, ((graph observation, fraction), ...))


def prepare(samples,timing,turns,counts):
    """Exclude time overlaps, fail closed on invalid graph features or clock.
    All identities and intervals stay in memory, never in evidence JSON.
    """
    times=[s.elapsed for s in samples]
    if any(a>=b for a,b in zip(times,times[1:])):
        counts['invalid_elapsed_session']+=1;return []
    used=[]
    for o in timing:
        if len(o.token)!=3 or not 0<=o.token[1]<o.token[2]<len(times):
            counts['invalid_timing_identity']+=1;return []
        used.append((times[o.token[1]],times[o.token[2]]))
    known=set(times);out=[]
    for t in turns:
        if t.status!='assigned':continue
        counts['assigned']+=1
        a,b=t.start,t.end
        if a is None or b is None or a.ms not in known or b.ms not in known or not 0<b.ms-a.ms<=12000 or t.elapsed_ms!=b.ms-a.ms:
            counts['invalid_gap']+=1;continue
        if any(a.ms<hi and lo<b.ms for lo,hi in used):
            counts['overlap']+=1;continue
        paths=[]
        try:
            if not t.weights or not math.isclose(sum(t.weights.values()),1.,abs_tol=1e-12):raise ValueError()
            if not (0<=a.along<=a.total and 0<=b.along<=b.total and a.total>0 and b.total>0):raise ValueError()
            for p,w in t.weights.items():
                if len(p)<2 or p[0]!=a.arc or p[-1]!=b.arc or not math.isfinite(w) or w<0:raise ValueError()
                pieces=[]
                for i,arc in enumerate(p):
                    f=(a.total-a.along)/a.total if i==0 else b.along/b.total if i==len(p)-1 else 1.
                    if not f:continue
                    base=t.pack.read_base(arc)
                    if base is None:raise ValueError()
                    cost,*_,cls,flags=base
                    c=0 if flags & rh.CPR_BASE_ROUNDABOUT else cls if 1<=cls<8 else -1
                    if c<0 or not 0<cost<=36000:raise ValueError()
                    o=ev.Observation(c,cost,0,0,0,0,0,0,(t.pack.traffic_key(arc),))
                    pieces.append((o,f))
                if not pieces:raise ValueError()
                paths.append((w,tuple(pieces)))
        except (ValueError,IndexError,TypeError,ZeroDivisionError,OverflowError,OSError):
            counts['invalid_features']+=1;continue
        out.append(Gap(t.elapsed_ms/100.,tuple(paths)));used.append((a.ms,b.ms))
        counts['eligible']+=1;counts['ambiguous']+=len(paths)>1
    return out


def exposure(gap,base,mode):
    if mode=='unique' and len(gap.paths)!=1:return None
    values=[]
    for w,pieces in gap.paths:
        v=[0.]*8
        for o,f in pieces:v[o.cls]+=base.predict(o)*f
        values.append((w,v))
    x=[sum((1/len(values) if mode=='uniform' else w)*v[i] for w,v in values) for i in range(8)]
    total=sum(x)
    if total<=0:return None
    return [v/total for v in x],gap.elapsed_ds/total-1

@dataclass
class Residual:
    """Journey-balanced ridge on normalized aggregate time residuals.
    Each completed journey adds at most one unit of weight, regardless of
    number of gaps. Predictor is frozen before observing that journey.
    """
    base: object
    mode: str='weighted'
    level: str='class'
    strength: float=RIDGE
    matrix: list=field(default_factory=lambda:[[0.]*8 for _ in range(8)])
    rhs: list=field(default_factory=lambda:[0.]*8)
    coef: list=field(default_factory=lambda:[0.]*8)
    sessions: int=0
    gaps: int=0
    def predict(self,o):
        p=self.base.predict(o)*(1+self.coef[0 if self.level=='global' else o.cls])
        return max(1,math.floor(max(o.base_ds*230/256,min(o.base_ds*2,p))+.5))
    def commit(self,obs,gaps):
        rows=[]
        for g in gaps:
            row=exposure(g,self.base,self.mode)
            if row is None:continue
            x,y=row
            if self.level=='global':x=[1.]+[0.]*7
            rows.append((x,max(-1.,min(1.,y))))
        if rows:
            self.sessions+=1;self.gaps+=len(rows)
            for x,y in rows:
                for i in range(8):
                    self.rhs[i]+=x[i]*y/len(rows)
                    for j in range(8):self.matrix[i][j]+=x[i]*x[j]/len(rows)
            # Deterministic box-constrained ridge coordinate descent.
            for _ in range(64):
                for i in range(8):
                    z=(self.rhs[i]-sum(self.matrix[i][j]*self.coef[j] for j in range(8) if j!=i))/(self.strength+self.matrix[i][i])
                    self.coef[i]=max(-BOUND,min(BOUND,z))
        self.base.commit(obs)
