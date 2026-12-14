"""P1.3 synthetic tests and native arithmetic parity; no private fixtures."""
from pathlib import Path
from dataclasses import replace
import sys, unittest, tempfile, subprocess, random
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import traversal_recovery as tr
import kinematic_recovery as kr
from test_traversal_recovery import Graph

class MotionTest(unittest.TestCase):
    def setUp(self):
        self.a=tr.Fix(1,30,500,4,1000,250,1000)
        self.b=tr.Fix(1,100,500,9,7000,250,1006)
    def test_endpoint_and_envelope(self):
        a,b=self.a,self.b;m=kr.motion(a,b)
        self.assertEqual(m.centre,60);self.assertEqual(m.tolerance,35)
        self.assertLess(m.lower,60);self.assertGreater(m.upper,60)
        self.assertTrue(kr.same_arc('G3',a,b));self.assertTrue(kr.same_arc('G4',a,b))
        self.assertTrue(tr.same_arc(a,replace(b,along=160)))
        self.assertFalse(kr.same_arc('G3',a,replace(b,along=160)))
        for kw in (dict(speed=0),dict(ms=14000),dict(epoch=999),dict(d2=101),dict(ms=1000)):
            self.assertIsNone(kr.motion(a,replace(b,**kw)))
    def test_smoothing_and_no_context_fallback(self):
        a,b=self.a,self.b;p=replace(a,ms=1,along=20,speed=200,epoch=999)
        f=replace(b,ms=8000,along=110,speed=200,epoch=1007)
        m=kr.motion(a,b,p,f);self.assertTrue(m.contextual);self.assertGreater(m.centre,60)
        self.assertEqual(kr.motion(a,b,p,replace(f,arc=2)),kr.motion(a,b))
        self.assertEqual(kr.motion(a,b,p,replace(f,ms=15000)),kr.motion(a,b))
    def test_path_scoring_abstains(self):
        m=kr.Motion(50,10,0,150)
        self.assertEqual(kr.choose('G6',{(1,2):50,(1,3,2):55},m),('ambiguous',None))
        self.assertEqual(kr.choose('G6',{(1,2):50,(1,3,2):100},m),('scored',(1,2)))
        self.assertEqual(kr.choose('G6',{(1,2):90},m),('motion_rejected',None))
        self.assertEqual(kr.choose('G4',{(1,2):50,(1,3,2):100},m),('ambiguous',None))
        a=replace(self.a,total=100,along=90);b=replace(self.b,arc=4,total=100,along=10)
        g=Graph({9:[(7,2)]*257},{4:[9]},{2:20})
        self.assertEqual(kr.connecting_path('G6',g,a,b),('budget',None))
    def test_native_arithmetic_parity(self):
        # Compile the production header with tiny diagnostic stubs, then compare
        # exactly against Python across ordinary and adversarial endpoint cases.
        source=r"""
#include <stdio.h>
#include <string.h>
typedef unsigned int u32;
#define memzero(p,n) memset(p,0,n)
enum {LD_gap_shadow_pending,LD_gap_shadow_attempt,LD_gap_shadow_same_arc,
 LD_gap_motion_g3,LD_gap_motion_g4,LD_gap_shadow_turn,LD_gap_shadow_rejected};
static void ld_inc(unsigned n){(void)n;}
#include "traversal_recovery.h"
int main(void){unsigned v0,v1,dt;while(scanf("%u %u %u",&v0,&v1,&dt)==3){
 struct TgFix a={1,30,500,4,1,v0,1000},b={1,100,500,9,1+dt,v1,1006};
 struct TgMotion m;
 if(!tg_motion(&a,&b,&m))puts("invalid");
 else printf("%u %u %u %u\n",m.centre,m.tolerance,m.lower,m.upper);
 }return 0;}
"""
        rng=random.Random(13)
        cases=[(1999,1999,12000),(32,32,1),(32,1999,1000),(250,250,6000),(0,250,6000),(250,250,12001)]
        cases += [(rng.randrange(0,2000),rng.randrange(0,2000),rng.randrange(1,13000)) for _ in range(256)]
        cases += [(rng.randrange(32,800),rng.randrange(32,800),rng.randrange(1,12001)) for _ in range(256)]
        with tempfile.TemporaryDirectory() as td:
            path=Path(td);(path/'motion.c').write_text(source)
            subprocess.run(['cc','-std=c99','-O1','-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(ROOT/'clio843/src'),str(path/'motion.c'),'-o',str(path/'motion')],check=True)
            output=subprocess.run([str(path/'motion')],input=''.join(f'{x} {y} {t}\n' for x,y,t in cases),text=True,capture_output=True,check=True).stdout.splitlines()
        self.assertEqual(len(output),len(cases))
        for (v0,v1,dt),line in zip(cases,output):
            a=replace(self.a,ms=1,speed=v0);b=replace(self.b,ms=1+dt,speed=v1)
            m=kr.motion(a,b);expected='invalid' if m is None else f'{m.centre} {m.tolerance} {m.lower} {m.upper}'
            self.assertEqual(line,expected,(v0,v1,dt))

    def test_synthetic_kinematic_profiles(self):
        # 1 m/s² acceleration over six seconds; endpoint mean integrates exactly.
        a=replace(self.a,speed=100);b=replace(self.b,speed=233,along=70)
        m=kr.motion(a,b);self.assertTrue(kr.accepts('G4',m,40))
        # Hidden stop at mid-gap is physically possible despite moving endpoints.
        a=replace(self.a,speed=80);b=replace(self.b,speed=80,along=40)
        self.assertTrue(kr.same_arc('G4',a,b))
        # Endpoint speed alone does not justify assigning stationary duration.
        self.assertFalse(kr.same_arc('G4',a,replace(b,along=29)))

if __name__=='__main__':unittest.main()
