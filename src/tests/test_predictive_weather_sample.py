"""Bounded exact-group weather sampler; independent synthetic reference."""
import ctypes as c
from pathlib import Path
import random
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]

class Sample(unittest.TestCase):
    def test_reference(self):
        source=r'''
#include <stdint.h>
typedef uint32_t u32;typedef int32_t s32;
#include "predictive_weather_sample.h"
int sample(u32 total,const u32 *in,unsigned n,u32*out){
 struct PwSample s;pw_begin(&s,total);
 for(unsigned i=0;i<n;i++){struct PwGroup g={in[i*2],in[i*2+1],i+1,0,0,0};if(!pw_add(&s,&g))return -1;}
 unsigned k=0;for(unsigned i=0;i<PW_CAP;i++){const struct PwGroup*g=pw_at(&s,i);if(g)out[k++]=g->pred-1;}
 return k==s.n?(int)k:-2;
}
'''
        rng=random.Random(4105)
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/'sample.c';p.write_text(source);lib=Path(td)/'sample.so'
            subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT/'clio843/src'),str(p),'-o',str(lib)],check=True)
            dll=c.CDLL(str(lib));dll.sample.argtypes=[c.c_uint32,c.c_void_p,c.c_uint,c.c_void_p];dll.sample.restype=c.c_int
            def run(total,groups):
                a=(c.c_uint32*(2*len(groups)))(*(v for g in groups for v in g));out=(c.c_uint32*32)();n=dll.sample(total,a,len(groups),out)
                return n,list(out[:max(n,0)])
            def ref(total,groups):
                if len(groups)<=32:return list(range(len(groups)))
                result={}
                for i,(suffix,part) in enumerate(groups):
                    x=(2*suffix+part)*32;k=x//(2*total);dist=abs(x-(2*k+1)*total)
                    if k not in result or dist<result[k][0]:result[k]=(dist,i)
                return [result[k][1] for k in sorted(result)]
            for case in range(3000):
                n=rng.randrange(0,501);groups=[];at=0
                for i in range(n):
                    at+=rng.randrange(0,300);part=rng.randrange(1,8000);groups.append((at,part));at+=part
                total=at+rng.randrange(1,1000);expected=ref(total,groups)
                count,actual=run(total,groups)
                self.assertEqual((count,actual),(len(expected),expected),case)
                self.assertLessEqual(count,32)
            for total,groups in [(0,[(0,1)]),(10,[(0,0)]),(10,[(10,1)]),(10,[(11,1)]),(10,[(9,2)])]:
                self.assertEqual(run(total,groups)[0],-1)
            # Near UINT32_MAX: midpoint math must not overflow.
            groups=[(i*100_000_000,100_000_000) for i in range(40)]
            self.assertEqual(run(4_000_000_000,groups)[1],ref(4_000_000_000,groups))
            print('Weather sampler: 3000 exact reference cases; five invalid inputs and 32-bit boundary PASS')

    def test_normal_build_activation(self):
        import sys
        sys.path.insert(0,str(ROOT/'tools'))
        from build_ui import parse_build_args, intelligence_flags, require_active_intelligence
        for args in ([],['--install'],['--out','foo'],['--no-map-antialias']):
            a=parse_build_args(args)
            self.assertEqual(intelligence_flags(a),['-DCLIO_ACTIVE_INTELLIGENCE=1'])
            require_active_intelligence({'compile_flags':intelligence_flags(a)})
            if '--out' not in args:self.assertEqual(a.out,ROOT/'build/clio040')
        for option in ('g2c','a6-shadow','predictive-shadow','g8e-shadow','wx-route','intelligence-shadow'):
            with self.assertRaises(SystemExit):parse_build_args(['--experimental-'+option])
        for flags in ([],['-DCLIO_ACTIVE_INTELLIGENCE=0'],['-DCLIO_INTELLIGENCE_VALIDATION=1'],['-DCLIO_ACTIVE_INTELLIGENCE=1','-DCLIO_ACTIVE_INTELLIGENCE=0']):
            with self.assertRaises(ValueError):require_active_intelligence({'compile_flags':flags})
        with self.assertRaises(SystemExit):parse_build_args(['--intelligence-validation'])

    def test_retired_build_options_rejected(self):
        for args in (['--install'],['--out','foo'],['--experimental-g2c'],['--experimental-a6-shadow'],['--experimental-predictive-shadow'],['--experimental-g8e-shadow'],['--experimental-wx-route']):
            p=subprocess.run(['python3',str(ROOT/'tools/build_ui.py'),'--experimental-intelligence-shadow',*args],capture_output=True,text=True)
            self.assertEqual(p.returncode,2,p.stderr);self.assertIn('unrecognized arguments',p.stderr)

if __name__=='__main__':unittest.main()
