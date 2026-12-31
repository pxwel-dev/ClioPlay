"""Independent integer reference for the bounded native context-only A6 kernel."""
from dataclasses import dataclass, field
import struct, zlib
R=1<<20
Q=1<<16
N=33
OBS_RATIO_CAP=4

def nearest(n,d):return (n+d//2)//d

def keys(cls,base):return (0,1+cls,9+3*cls+(0 if base<50 else 1 if base<150 else 2))

@dataclass
class FixedA6:
    kind:int=0
    nodes:list=field(default_factory=lambda:[(0,0,0,0) for _ in range(N)])
    def commit(self,observations):
        groups=[[] for _ in range(N)]
        for o in observations:
            if not (0<=o.cls<8 and 20<=o.base_ds<=36000 and 10<=o.actual_ds<=36000):continue
            if self.kind:
                total=o.moving_ms+o.slow_ms+o.stopped_ms
                if o.unknown_ms or not 0<total<=3600000 or not 0<o.covered_u<=o.total_u:continue
                low=o.stopped_ms+(o.slow_ms if self.kind==1 else 0)
                row=(nearest(o.actual_ds*(total-low)*R,total*o.base_ds),Q if low else 0,nearest(o.actual_ds*low*Q,total),1)
            else:
                actual=min(o.actual_ds,o.base_ds*OBS_RATIO_CAP)
                row=(actual*R,0,0,o.base_ds)
            for k in keys(o.cls,o.base_ds):
                if len(groups[k])<200:groups[k].append(row)
        for k,rows in enumerate(groups):
            if rows:
                *old,count=self.nodes[k];w=min(count,32)
                denom=sum(x[3] for x in rows) if not self.kind else len(rows)
                self.nodes[k]=(
                    nearest(old[0]*w+nearest(sum(x[0] for x in rows),denom),w+1),
                    nearest(old[1]*w+nearest(sum(x[1] for x in rows),len(rows)),w+1),
                    nearest(old[2]*w+nearest(sum(x[2] for x in rows),len(rows)),w+1),
                    min(count+1,2**32-1),
                )
    def predict(self,cls,base):
        v=(R,0,0)
        priors=(8,4,4) if not self.kind else (8,8,4)
        for i,(k,p) in enumerate(zip(keys(cls,base),priors)):
            *local,count=self.nodes[k];n=min(count,4 if (not self.kind and i==0) else 32)
            v=tuple(nearest(a*p+b*n,p+n) for a,b in zip(v,local))
        r,e,d=v
        t=max(base*230*(R//256),min(base*2*R,base*r+d*16))
        return (*v,self.nodes[keys(cls,base)[-1]][3],nearest(t,R))
    def encode(self,graph=bytes([1])+bytes(31)):
        body=struct.pack('<4sI32sI',b'A6C1',1|(self.kind<<16),graph,N)+b''.join(struct.pack('<4I',*x) for x in self.nodes)
        return body+struct.pack('<I',zlib.crc32(body))
