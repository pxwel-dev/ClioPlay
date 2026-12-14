"""Independent integer reference for N03. No private data or accuracy claim."""
import ctypes as C
from pathlib import Path
import random
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
ONE=4096
MASK=2**32-1

def rounded(n,d): return (n+d//2)//d

def ratio(a,p): return min(8192,max(2048,rounded(a*ONE,p)))

def trunc_div(n,d): return (abs(n)//d)*(1 if n>=0 else -1)

class Ref:
    def __init__(self):
        self.recent=[];self.moments=[[(0,0) for _ in range(4)] for _ in range(8)];self.abort()
    def abort(self): self.recent=[];self.rows=[]
    def observe(self,t,c,a,p,m,l,s,u,b):
        if c>=8 or not 10<=a<=36000 or not 10<=p<=72000 or u or not 0<m+l+s<=3600000:return
        self.rows.append((c,a,p,b))
        if 4*s<=m+l+s:self.recent=(self.recent+[(t,c,ratio(a,p),min(p,1200))])[-32:]
    def factors(self,t):
        q=[];n=[]
        for c in range(8):
            samples=[(r,w*(300000-age)//300000) for at,cls,r,w in self.recent if cls==c and (age:=(t-at)&MASK)<300000]
            samples=[(r,w) for r,w in samples if w];mass=sum(w for r,w in samples)
            if len(samples)<3 or mass<300:q.append(ONE);n.append(0)
            else:q.append(max(3072,min(6144,rounded(sum(r*w for r,w in samples)+1200*ONE,mass+1200))));n.append(len(samples))
        return q+n
    def commit(self):
        for c in range(8):
            for b in range(4):
                rows=[r for r in self.rows if r[0]==c and r[3]<3 and (b==3 or r[3]==b)][:200]
                if rows:
                    old,n=self.moments[c][b];w=min(n,32);v=ratio(sum(r[1] for r in rows),sum(r[2] for r in rows));self.moments[c][b]=(rounded(w*old+v,w+1),n+1)
        self.abort()
    def weather(self,c,b):
        if b>=3:return ONE
        x,n=self.moments[c][b];pool,_=self.moments[c][3]
        if n<3 or not pool or not any(self.moments[c][j][1]>=3 for j in range(3) if j!=b):return ONE
        w=min(n,32);return ONE+max(-1024,min(1024,trunc_div((x-pool)*w,w+8)))
class Residuals(unittest.TestCase):
    def test_native_reference(self):
        src='''#include "predictive_residual.h"
static struct PrState s;
void reset(void){s=(struct PrState){0};}
void obs(uint32_t t,uint32_t c,uint32_t a,uint32_t p,uint32_t m,uint32_t l,uint32_t st,uint32_t u,uint32_t b){pr_observe(&s,t,c,a,p,m,l,st,u,b);}
void factors(uint32_t t,uint32_t*out){struct PrFactors f;pr_factors(&s,t,&f);for(unsigned i=0;i<8;i++){out[i]=f.q[i];out[8+i]=f.n[i];}}
void commit(void){pr_commit(&s);}void abort_j(void){pr_abort(&s);}
uint32_t weather(uint32_t c,uint32_t b){return pr_weather_factor(&s,c,b);}
'''
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/'kernel.c';p.write_text(src);lib=Path(td)/'kernel.so'
            subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT/'clio843/src'),str(p),'-o',str(lib)],check=True)
            d=C.CDLL(str(lib));d.obs.argtypes=[C.c_uint32]*9;d.factors.argtypes=[C.c_uint32,C.c_void_p];d.weather.argtypes=[C.c_uint32,C.c_uint32];d.weather.restype=C.c_uint32
            rng=random.Random(70423);ref=Ref();d.reset();t=MASK-10000;factor_n=weather_n=0
            for j in range(120):
                for i in range(rng.randrange(3,70)):
                    t=(t+rng.randrange(1,45000))&MASK
                    args=(t,rng.randrange(9),rng.randrange(1,37000),rng.randrange(1,73000),rng.randrange(0,40000),rng.randrange(0,20000),rng.randrange(0,20000),rng.choice([0,0,0,1000]),rng.randrange(4))
                    d.obs(*args);ref.observe(*args);out=(C.c_uint32*16)();d.factors(t,out);self.assertEqual(list(out),ref.factors(t));factor_n+=16
                if j%7==0:d.abort_j();ref.abort()
                else:d.commit();ref.commit()
                for c in range(8):
                    for b in range(4):self.assertEqual(d.weather(c,b),ref.weather(c,b));weather_n+=1
            print(f'J1/A7 reference: factor fields={factor_n}, weather factors={weather_n}, all exact')
if __name__=='__main__':unittest.main()
