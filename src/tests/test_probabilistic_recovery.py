"""Synthetic RPTR checks: no private GPS, no production updates."""
from pathlib import Path
import sys, unittest
from dataclasses import replace
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import probabilistic_recovery as pr
import traversal_recovery as tr
import kinematic_recovery as kr
from test_traversal_recovery import Graph

class GeoGraph(Graph):
    def node_lat(self,s):return 0
    def start_end_lat(self,a):return 0

class RPTRTest(unittest.TestCase):
    def setUp(self):
        self.a=tr.Fix(1,90,100,4,1000,250,1000)
        self.b=tr.Fix(4,10,100,9,7000,250,1006)
        self.g=GeoGraph({9:[(7,2),(8,3)],7:[(5,1)],8:[(5,1)]},{4:[9]},{1:100,2:20,3:50})
        self.f={(1,2,4):pr.Features(40,4,0,0),(1,3,4):pr.Features(70,7,2,0)}
    def test_complete_deduplicated_and_restricted(self):
        self.g.inc[9].append((7,2))
        r=pr.enumerate_paths(self.g,self.a,self.b)
        self.assertEqual(r.status,'complete');self.assertEqual(r.paths,{(1,2,4):40,(1,3,4):70})
        self.g.inc[8]=[]
        self.assertEqual(pr.enumerate_paths(self.g,self.a,self.b).paths,{(1,2,4):40})
    def test_budget_abstains_and_depth_not_silent(self):
        for lim in (pr.Limits(1,256,4,64),pr.Limits(96,1,4,64),pr.Limits(96,256,0,64),pr.Limits(96,256,4,1)):
            r=pr.enumerate_paths(self.g,self.a,self.b,lim)
            self.assertEqual(r.status,'budget');self.assertEqual(r.paths,{})
    def test_pruning_and_order(self):
        r=pr.enumerate_paths(self.g,self.a,self.b)
        self.assertEqual(r.paths,pr.enumerate_paths(self.g,self.a,self.b,prune=False,best_first=False).paths)
        self.g.node_lat=lambda s:200 if s==8 else 0
        r=pr.enumerate_paths(self.g,self.a,self.b)
        self.assertGreater(r.pruned,0);self.assertEqual(r.paths,{(1,2,4):40})
    def test_normalisation_priors_and_occupancy(self):
        m=kr.Motion(70,5,0,100)
        a=pr.assign('G8a',self.f,m,m);self.assertEqual(list(a.values()),[.5,.5])
        self.assertGreater(pr.assign('G8d-turn',self.f,m,m)[(1,2,4)],pr.assign('G8d-cost',self.f,m,m)[(1,2,4)])
        b=pr.assign('G8e',self.f,m,m);self.assertGreater(b[(1,3,4)],b[(1,2,4)])
        for mode in pr.MODES:
            w=pr.assign(mode,self.f,m,m);self.assertAlmostEqual(sum(w.values()),1)
            q=pr.occupancy(w);self.assertAlmostEqual(q[1],1);self.assertAlmostEqual(q[4],1);self.assertAlmostEqual(q[2]+q[3],1)
        self.assertEqual(pr.occupancy({(1,2,2,4):1}),{1:1,2:1,4:1})
    def test_envelope_and_motion_missing(self):
        m=kr.Motion(70,5,60,80)
        self.assertEqual(pr.assign('G8e-envelope',self.f,m,m),{(1,3,4):1})
        self.assertEqual(pr.assign('G8c',self.f,None,None),{})
        self.assertEqual(pr.assign('G8e-envelope',self.f,m,replace(m,lower=90)),{})
        self.assertEqual(pr.enumerate_paths(self.g,self.a,replace(self.b,ms=14000)).status,'infeasible')
    def test_reference_subsequence_diagnostic(self):
        self.assertTrue(pr.ordered_subsequence((1,4),(1,2,3,4)))
        self.assertTrue(pr.ordered_subsequence((1,2,1,4),(1,3,2,1,4)))
        self.assertFalse(pr.ordered_subsequence((1,2,1,4),(1,2,4)))
        self.assertFalse(pr.ordered_subsequence((1,3,2,4),(1,2,3,4)))
    def test_partial_arc_cost_and_turn_geometry(self):
        class T:
            def cost(self,a):return {1:10,2:4,4:20}[a]
            def geom(self,a):return {1:[(0,-10),(0,0)],2:[(0,0),(10,0)],4:[(10,0),(20,0)]}[a]
        f=pr.features(T(),(1,2,4),40,self.a,self.b)
        self.assertEqual(f,pr.Features(40,7.,1,0))
if __name__=='__main__':unittest.main()
