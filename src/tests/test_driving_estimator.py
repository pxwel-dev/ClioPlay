from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import driving_estimator as de
from evaluate_navigation import Observation, ClassModel
from evaluate_driving_estimator import compare

def obs(actual=200,covered=100,unknown=0,cls=3):
    return Observation(cls,100,actual,covered,100,10000,0,0,(),unknown)

class DrivingEstimatorTest(unittest.TestCase):
    def test_quality(self):
        self.assertEqual(de.quality(obs()),256)
        self.assertEqual(de.quality(obs(covered=75,unknown=5000)),127)
        self.assertEqual(de.quality(obs(covered=0)),0)
        self.assertEqual(de.quality(obs(covered=101)),0)
    def test_a3_parity(self):
        m=de.Model(0);old=ClassModel(512,512);rng=random.Random(17)
        for i in range(100):
            batch=[obs(rng.randrange(10,36001),cls=rng.randrange(8)) for _ in range(i%9)]
            m.commit(batch);old.commit(batch)
            for c in range(8):
                self.assertEqual(m.states[c].ratio,old.ratios[c]);self.assertEqual(m.factor(c),old.factor(c))
    def test_mass_journey_balanced(self):
        a=de.Model(de.QUALITY);b=de.Model(de.QUALITY)
        a.commit([obs()]);b.commit([obs()]*220)
        self.assertEqual(a.states,b.states)
        a.commit([obs(covered=75,unknown=5000)])
        self.assertEqual(a.states[3].mass,383)
    def test_robust_and_recency(self):
        a=de.Model(de.ROBUST);b=de.Model(0)
        for _ in range(4):a.commit([obs(100)]);b.commit([obs(100)])
        a.commit([obs(200)]);b.commit([obs(200)])
        self.assertLess(a.states[3].ratio,b.states[3].ratio)
        c=de.Model(de.RECENCY)
        for _ in range(16):c.commit([obs()])
        before=c.factor(3)
        for _ in range(30):c.commit([])
        self.assertLess(c.factor(3),before);self.assertEqual(c.states[3].count,16)
    def test_no_lookahead(self):
        a=compare([[obs(100)]]*4+[[obs(300)]],[[obs(100)]]*4+[[obs(300)]],4)
        b=compare([[obs(100)]]*4+[[obs(100)]],[[obs(100)]]*4+[[obs(300)]],4)
        self.assertEqual(a,b)
    def test_c_parity(self):
        rng=random.Random(42);batches=[]
        for j in range(96):
            batches.append([obs(rng.randrange(10,36001),rng.randrange(75,101),rng.randrange(5001),rng.randrange(8)) for _ in range(j%13)])
        batches.append([obs()]*220)
        lines=[];expected=[]
        for f in range(8):
            model=de.Model(f);lines.append(f'F {f}')
            for batch in batches:
                for o in batch:lines.append(f'O {o.cls} {o.base_ds} {o.actual_ds} {o.covered_u} {o.total_u} {o.moving_ms+o.slow_ms+o.stopped_ms} {o.unknown_ms}')
                lines.append('C');model.commit(batch)
                expected.extend(f'{s.ratio} {s.mass} {s.count} {model.factor(c)}' for c,s in enumerate(model.states))
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'parity';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all',str(ROOT/'tests/driving-estimator-parity.c'),'-o',str(exe)],check=True)
            got=subprocess.run([str(exe)],input='\n'.join(lines)+'\n',text=True,capture_output=True,check=True).stdout.splitlines()
            self.assertEqual(got,expected)
