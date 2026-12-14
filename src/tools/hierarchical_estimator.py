"""A6 offline hierarchy, deciseconds. One verified graph per instance."""
from collections import defaultdict
from dataclasses import dataclass, field
import math
import pace_delay as pd

@dataclass
class Node:
    count: int=0
    mean: tuple=(0.,0.,0.) # ratio, occurrence fraction, unconditional delay
    def update(self, rows):
        n=min(32,self.count)
        self.mean=tuple((n*m+sum(r[i] for r in rows)/len(rows))/(n+1) for i,m in enumerate(self.mean))
        self.count+=1
    def shrink(self,parent,prior):
        n=min(32,self.count)
        return tuple((prior*p+n*m)/(prior+n) for p,m in zip(parent,self.mean))

@dataclass
class Hierarchy:
    graph: str
    kind: str='total'
    level: str='road'
    cap: bool=False
    direct: bool=False
    nodes: dict=field(default_factory=dict)
    def __post_init__(self):
        if not self.graph or self.kind not in ('total','low','stop') or self.level not in ('global','class','context','road'):
            raise ValueError('invalid hierarchy configuration')
    def keys(self,o):
        # Only target-independent graph features, no target motion/coverage.
        keys=[(('global',),8)]
        if self.level=='global':return keys
        keys.append((('class',o.cls),8))
        if self.level=='class':return keys
        keys.append((('context',o.cls,0 if o.base_ds<50 else 1 if o.base_ds<150 else 2),4))
        if self.level=='road' and o.token and o.token[0]:keys.append((('road',self.graph,o.token[0]),4))
        return keys
    def components(self,o):
        v=(1.,0.,0.)
        for k,prior in self.keys(o):
            node=self.nodes.get(k)
            if node is not None:v=node.shrink(v,prior)
        ratio,p,expected=v
        # Joint shrinkage conserves unconditional delay; event-weighted severity.
        return ratio,p,expected/p if p>0 else 0.
    def predict(self,o):
        r,p,d=self.components(o);value=o.base_ds*r+p*d
        if self.cap:value=max(o.base_ds*230/256,min(o.base_ds*2,value))
        return max(1,math.floor(value+.5))
    def commit(self,observations):
        groups=defaultdict(list)
        for o in observations:
            if not (0<=o.cls<8 and 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000):continue
            if self.kind=='total':
                if self.direct and pd.split(o) is None:continue
                row=(o.actual_ds/o.base_ds,0.,0.)
            else:
                parts=pd.split(o)
                if parts is None:continue # Unknown motion cannot be split.
                m,c,s=parts;delay=c+s if self.kind=='low' else s
                row=((o.actual_ds-delay)/o.base_ds,float(delay>0),delay)
            for k,_ in self.keys(o):
                if len(groups[k])<200:groups[k].append(row)
        for k,rows in groups.items():self.nodes.setdefault(k,Node()).update(rows)
