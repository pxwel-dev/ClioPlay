from pathlib import Path
import sys,unittest
from dataclasses import replace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import hierarchical_estimator as he
import evaluate_hierarchical as eh
import evaluate_navigation as ev

def obs(key=1,cls=3,base=100,actual=200,stop=9000,unknown=0):
    return ev.Observation(cls,base,actual,100,100,10000,1000,stop,(key,0,1),unknown)

class HierarchyTests(unittest.TestCase):
    def test_cold_neutral_and_unseen_fallback(self):
        m=he.Hierarchy('graph','low');self.assertEqual(m.predict(obs()),100)
        m.commit([obs()]);c=he.Hierarchy('graph','low','context');c.commit([obs()]);self.assertEqual(m.predict(obs(key=2)),c.predict(obs(key=2)))
    def test_joint_event_mass(self):
        m=he.Hierarchy('graph','stop','global');m.commit([obs(),obs(stop=0)])
        r,p,d=m.components(obs());self.assertAlmostEqual(p,1/18);self.assertAlmostEqual(d,90);self.assertAlmostEqual(p*d,5)
    def test_unknown_excluded(self):
        m=he.Hierarchy('graph','low');m.commit([obs(unknown=100)]);self.assertEqual(m.nodes,{})
        t=he.Hierarchy('graph');t.commit([obs(unknown=100)]);self.assertTrue(t.nodes)
    def test_target_motion_and_duration_not_used(self):
        m=he.Hierarchy('graph','stop');m.commit([obs()]);o=obs();self.assertEqual(m.predict(o),m.predict(replace(o,actual_ds=999,stopped_ms=0,unknown_ms=999,covered_u=80)))
    def test_session_balance_and_cap(self):
        a=he.Hierarchy('graph');b=he.Hierarchy('graph')
        for _ in range(40):a.commit([obs(actual=1000)]);b.commit([obs(actual=1000)]*250)
        self.assertEqual(a.nodes,b.nodes);self.assertEqual(a.nodes[('global',)].count,40)
        c=he.Hierarchy('graph',cap=True);c.commit([obs(actual=1000)]);self.assertLessEqual(c.predict(obs()),200)
    def test_scoped_road_key(self):
        a=he.Hierarchy('A');b=he.Hierarchy('B');self.assertNotEqual(a.keys(obs())[-1],b.keys(obs())[-1]);self.assertEqual(len(a.keys(replace(obs(),token=()))),3)
    def test_prequential(self):
        x=[[obs()]]*17;target=[[obs()]]*17
        self.assertEqual(eh.evaluate(x,target,'graph'),eh.evaluate(x[:-1]+[[obs(actual=9999)]],target,'graph'))
    def test_direct_control(self):
        a=he.Hierarchy('graph',direct=True);b=he.Hierarchy('graph');a.commit([obs(),obs(unknown=100,actual=999)]);b.commit([obs()]);self.assertEqual(a.nodes,b.nodes)
    def test_common_targets(self):
        x=[[obs()]]*17;r=eh.run(x,x,'graph');self.assertEqual(r['common']['G0'],r['selected']['G8e-T']);self.assertEqual(r['common']['G0']['A3']['pooled']['traversals'],1)
if __name__=='__main__':unittest.main()
