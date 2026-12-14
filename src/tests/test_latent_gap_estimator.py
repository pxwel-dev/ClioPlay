"""Synthetic P2.4 contract tests; no driving data required."""
from collections import Counter
from pathlib import Path
from types import SimpleNamespace
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import latent_gap_estimator as lg
import hierarchical_estimator as he
import evaluate_navigation as ev
import evaluate_latent_gap as el
import selected_acquisition as sa
import traversal_recovery as tr


def obs(c=1,base=100,actual=150,token=(1,0,1)):
    return ev.Observation(c,base,actual,100,100,10000,0,0,token)

class Pack:
    def read_base(self,a):return (100,0,0,0,0,0,a,0) if 1<=a<8 else None
    def traffic_key(self,a):return a

class Tests(unittest.TestCase):
    def setUp(self):
        self.samples=[SimpleNamespace(elapsed=i*1000) for i in range(12)]
        self.a=tr.Fix(1,80,100,0,2000,100,100)
        self.b=tr.Fix(3,20,100,0,6000,100,104)
        self.turn=sa.TurnEvidence(Pack(),4000,'assigned',{(1,2,3):.75,(1,3):.25},{},self.a,self.b)
    def test_endpoint_fraction_and_mixture(self):
        c=Counter();g=lg.prepare(self.samples,[],[self.turn],c)[0]
        self.assertEqual(c['eligible'],1)
        x,y=lg.exposure(g,he.Hierarchy('g',cap=True),'weighted')
        self.assertAlmostEqual(x[2],75/115)
        self.assertAlmostEqual(y,40/115-1)
        x,y=lg.exposure(g,he.Hierarchy('g',cap=True),'uniform')
        self.assertAlmostEqual(x[2],50/90)
        self.assertIsNone(lg.exposure(g,he.Hierarchy('g',cap=True),'unique'))
    def test_overlap_and_duplicate(self):
        c=Counter();self.assertEqual(lg.prepare(self.samples,[obs(token=(1,1,3))],[self.turn],c),[])
        self.assertEqual(c['overlap'],1)
        c=Counter();self.assertEqual(len(lg.prepare(self.samples,[obs(token=(1,0,2))],[self.turn,self.turn],c)),1)
        self.assertEqual(c['overlap'],1)
    def test_bad_clock(self):
        c=Counter();self.assertEqual(lg.prepare(self.samples[::-1],[],[self.turn],c),[])
        self.assertEqual(c['invalid_elapsed_session'],1)
    def test_incomplete_and_invalid_graph(self):
        from dataclasses import replace
        c=Counter();self.assertEqual(lg.prepare(self.samples,[],[replace(self.turn,status='budget'),replace(self.turn,weights={(1,8,3):1.})],c),[])
        self.assertEqual(c['invalid_features'],1)
    def test_journey_weight_not_path_or_gap_count(self):
        g=lg.Gap(150,((1.,((obs(),1.),)),))
        a=lg.Residual(he.Hierarchy('g',cap=True));b=lg.Residual(he.Hierarchy('g',cap=True))
        a.commit([], [g]);b.commit([], [g]*8)
        self.assertAlmostEqual(a.coef[1],.5/9)
        self.assertAlmostEqual(a.coef[1],b.coef[1]);self.assertEqual(a.sessions,b.sessions)
        self.assertEqual(a.predict(obs()),106)
    def test_no_gap_parity_and_prequential(self):
        training=[[obs()] for _ in range(17)];gaps=[[] for _ in training]
        r=el.run(training,training,gaps,'g')
        for k in r:
            if '+L-' in k:self.assertEqual(r[k]['pooled'],r[k.split('+')[0]]['pooled'])
        g=lg.Gap(200,((1.,((obs(),1.),)),))
        gaps[-1]=[g]
        q=el.run(training,training,gaps,'g')
        for k in r:self.assertEqual(q[k]['pooled'],r[k]['pooled'])
    def test_clipping_and_bounds(self):
        a=lg.Residual(he.Hierarchy('g',cap=True))
        g=lg.Gap(10000,((1.,((obs(),1.),)),))
        for _ in range(100):a.commit([], [g])
        self.assertEqual(a.coef[1],.5);self.assertEqual(a.coef[2],0)
        self.assertEqual(a.predict(obs()),150)

if __name__=='__main__':unittest.main()
