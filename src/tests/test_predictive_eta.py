"""Synthetic parity for route-level proportional A6 and full SHA-256 identity."""
from pathlib import Path
import ctypes as c
import hashlib
import random
import subprocess
import tempfile
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from a6_fixed import FixedA6, nearest, R
from evaluate_navigation import Observation

class PredictiveTests(unittest.TestCase):
    def test_reference(self):
        source=r'''
#include "a6_sha256.h"
#include "predictive_eta.h"
int hash(const uint8_t*p,unsigned n,unsigned step,uint8_t*out){struct A6Hash h;a6_hash_init(&h);while(n){unsigned k=n<step?n:step;a6_hash_update(&h,p,k);p+=k;n-=k;}a6_hash_final(&h,out);return 1;}
int route(const uint8_t*b,const uint32_t*segments,unsigned n,uint32_t nominal,uint32_t*out){
 struct A6Model m;uint8_t g[32]={1};struct PeResult r={0};if(!a6_decode(&m,g,A6_TOTAL,b,A6_BYTES))return 0;
 for(unsigned i=0;i<n;i++)if(!pe_segment(&r,&m,g,segments[3*i],segments[3*i+1],segments[3*i+2]))return 0;
 out[0]=r.nominal;out[1]=r.expected;out[2]=r.learned;out[3]=r.context;out[4]=r.unknown;return pe_finish(&r,nominal);
}'''
        rng=random.Random(48291)
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/'kernel.c'; p.write_text(source); lib=Path(td)/'kernel.so'
            subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT/'clio843/src'),str(p),'-o',str(lib)],check=True)
            dll=c.CDLL(str(lib));dll.hash.argtypes=[c.c_void_p,c.c_uint,c.c_uint,c.c_void_p];dll.route.argtypes=[c.c_void_p,c.c_void_p,c.c_uint,c.c_uint32,c.c_void_p]
            hashes=0;routes=0
            for n in [0,1,2,55,56,57,63,64,65,119,120,127,128,129,16383,16384,16385,32769,100000]+[rng.randrange(0,40000) for _ in range(100)]:
                data=rng.randbytes(n);expected=hashlib.sha256(data).digest()
                for step in (1,17,64,1024,16384):
                    out=(c.c_ubyte*32)();self.assertEqual(dll.hash(data,n,step,out),1);self.assertEqual(bytes(out),expected);hashes+=1
            m=FixedA6()
            for j in range(2000):
                if j%50==0 and j:
                    batch=[Observation(rng.randrange(8),rng.randrange(20,36001),rng.randrange(10,36001),100,100,1000,0,0) for _ in range(20)]
                    m.commit(batch)
                segments=[];base_sum=pred_sum=supported=context=unknown=0
                for _ in range(rng.randrange(1,80)):
                    cls=rng.randrange(10);full=rng.choice([0,19,20,49,50,149,150,36000,36001,rng.randrange(20,10000)]);part=rng.randrange(0,full+10)
                    segments.extend((cls,full,part));base_sum+=part
                    if part and cls<8 and 20<=full<=36000 and part<=full and m.nodes[0][3]:
                        v=m.predict(cls,full);pred_sum+=nearest(v[-1]*part,full);supported+=part;context+=part if v[-2] else 0
                    else:pred_sum+=part;unknown+=part
                a=(c.c_uint32*len(segments))(*segments);out=(c.c_uint32*5)();n=len(segments)//3
                self.assertEqual(dll.route(m.encode(),a,n,base_sum,out),1);self.assertEqual(list(out),[base_sum,pred_sum,supported,context,unknown]);routes+=1
                self.assertEqual(dll.route(m.encode(),a,n,base_sum+1,out),0)
            a=(c.c_uint32*3)(3,100,2**32-1);out=(c.c_uint32*5)();self.assertEqual(dll.route(m.encode(),a,1,2**32-1,out),0)
            print(f'Predictive SHA-256 exact: {hashes}; route parity: {routes}; mismatch abstentions: {routes}; INF rejected')
if __name__=='__main__':unittest.main()
