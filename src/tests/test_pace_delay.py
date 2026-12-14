from pathlib import Path
import sys,unittest
from dataclasses import replace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import pace_delay as pd
import evaluate_pace_delay as ep
import evaluate_navigation as ev

def obs(base=100,actual=200,moving=10000,slow=1000,stopped=9000,unknown=0,token=(1,0,1)):
    return ev.Observation(3,base,actual,100,100,moving,slow,stopped,token,unknown)

class PaceDelayTest(unittest.TestCase):
    def test_split_conserves_target(self):
        self.assertEqual(pd.split(obs()),(100.,10.,90.))
        self.assertIsNone(pd.split(obs(unknown=100)))
        self.assertIsNone(pd.split(obs(moving=-1)))
        self.assertIsNone(pd.split(obs(moving=0,slow=0,stopped=0)))
    def test_support_and_no_unknown_imputation(self):
        m=pd.SplitModel(additive=True)
        for _ in range(8):m.commit([obs(unknown=100)])
        self.assertEqual(m.states[3].count,0)
        for _ in range(4):m.commit([obs()])
        self.assertEqual(m.states[3].count,4)
        self.assertEqual(m.states[3].delay,100.)
        self.assertEqual(m.predict(obs()),133)
    def test_ratio_is_total_control(self):
        a=pd.SplitModel(cap=False);b=pd.TotalModel(direct=True)
        for i in range(50):
            g=[obs(actual=100+i*3,stopped=i*300),obs(base=40,actual=150),obs(unknown=100)]
            a.commit(g);b.commit(g)
            self.assertAlmostEqual(a.states[3].moving+a.states[3].delay,b.states[3].moving)
            self.assertEqual(a.predict(obs(base=123)),b.predict(obs(base=123)))
    def test_additive_zero_inclusive(self):
        m=pd.SplitModel(additive=True,cap=False)
        for _ in range(8):m.commit([obs(),obs(actual=100,moving=10000,slow=0,stopped=0)])
        self.assertEqual(m.states[3].delay,50.)
        self.assertEqual(m.predict(obs(base=100)),125)
        self.assertEqual(m.predict(obs(base=300)),325)
    def test_no_target_motion_leak(self):
        m=pd.SplitModel(additive=True)
        for _ in range(6):m.commit([obs()])
        self.assertEqual(m.predict(obs()),m.predict(obs(actual=500,moving=1,stopped=90000,unknown=100)))
    def test_relative_support(self):
        m=pd.QualityRelative();a=ev.ClassModel(512,512)
        for _ in range(10):
            m.commit([obs(unknown=10000)]);a.commit([obs(unknown=10000)])
        self.assertEqual(m.states[3].mass,2560)
        self.assertEqual(m.factor(3),a.factor(3))
    def test_prequential_and_common_target(self):
        train=[[obs()]]*17;targets=[[obs()]]*17
        a,_=ep.evaluate({'A3':ev.ClassModel(512,512)},train,targets)
        b,_=ep.evaluate({'A3':ev.ClassModel(512,512)},train[:-1]+[[obs(actual=500)]],targets)
        self.assertEqual(a,b)
        res=ep.run(train,train)
        self.assertEqual(res['common']['acquisition']['G0'],res['common']['acquisition']['G8e-T'])
        self.assertEqual(res['common']['audit']['all']['n'],1)
    def test_journey_weight_and_bound(self):
        a=pd.SplitModel(additive=True);b=pd.SplitModel(additive=True)
        for _ in range(4):a.commit([obs(actual=1000)]);b.commit([obs(actual=1000)]*220)
        self.assertEqual(a.states,b.states)
        self.assertLessEqual(a.predict(obs()),200)

if __name__=='__main__':unittest.main()
