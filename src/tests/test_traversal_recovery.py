"""Gap bridge tests, all synthetic; real trace is never a test fixture."""
from pathlib import Path
from dataclasses import replace
from collections import Counter
import sys, unittest, tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import traversal_recovery as tr
import evaluate_navigation as ev
import replay_history as rh
from test_replay_history import make_synthetic_cpr2, make_trip_records

class Graph:
    def __init__(self,incoming,sources,lengths):
        self.inc=incoming;self.src=sources;self.lengths=lengths
    def incoming(self,state):return self.inc.get(state,[])
    def sources(self,arc):return self.src[arc]
    def length(self,arc):return self.lengths[arc]

class RecoveryTest(unittest.TestCase):
    def setUp(self):
        self.a=tr.Fix(1,30,500,4,1000,250,1000)
        self.b=tr.Fix(1,100,500,9,7000,250,1006)
    def test_same_arc_and_bounds(self):
        a,b=self.a,self.b
        self.assertEqual(tr.distance_budget(a,b),137)
        self.assertTrue(tr.same_arc(a,b))
        for kw in [dict(along=29),dict(ms=14000),dict(d2=101),dict(epoch=999),dict(speed=0),dict(along=350),dict(arc=2),dict(ms=1000)]:
            self.assertFalse(tr.same_arc(a,replace(b,**kw)),kw)
        self.assertFalse(tr.same_arc(replace(a,total=110,along=90),replace(b,total=110)))
    def test_turn_paths_and_abstention(self):
        a=replace(self.a,total=100,along=90);b=replace(self.b,arc=4,total=100,along=10)
        # 1 -> 2 -> 4; a restricted route-state not linked by mere proximity.
        g=Graph({9:[(7,2)],7:[(5,1)]},{4:[9]},{1:100,2:20})
        self.assertEqual(tr.connecting_path(g,a,b),('unique',(1,2,4)))
        g.inc[9].append((8,3));g.inc[8]=[(5,1)];g.lengths[3]=20
        self.assertEqual(tr.connecting_path(g,a,b),('ambiguous',None))
        self.assertEqual(tr.connecting_path(Graph({}, {4:[9]},{}),a,b),('disconnected',None))
        self.assertEqual(tr.connecting_path(Graph({}, {4:[9]},{}),a,replace(b,along=100,ms=1100)),('infeasible',None))
        g=Graph({9:[(7,2)]*257},{4:[9]},{2:20})
        self.assertEqual(tr.connecting_path(g,a,b),('budget',None))
    def test_gap_elapsed_not_speed_split(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/'route.cpr';h=Path(td)/'history.dat';make_synthetic_cpr2(p)
            h.write_bytes(make_trip_records(315792000,5496980,5497620,70))
            sessions,*_=rh.parse_history_files([h]);samples=sessions[0].samples
            pk=rh.CprPack(p)
            try:
                normal=ev.acquire(samples,[pk],Counter())
                masked=[s for i,s in enumerate(samples) if i not in range(25,30)]
                base=ev.acquire(masked,[pk],Counter());counts=Counter()
                rec=ev.acquire(masked,[pk],counts,recover_gaps=True)
                self.assertEqual(len(normal),1);self.assertEqual(len(base),0);self.assertEqual(len(rec),1)
                self.assertEqual(rec[0].actual_ds,normal[0].actual_ds)
                self.assertEqual(rec[0].unknown_ms,6000)
                self.assertEqual(rec[0].moving_ms+rec[0].slow_ms+rec[0].stopped_ms+rec[0].unknown_ms,
                                 normal[0].moving_ms+normal[0].slow_ms+normal[0].stopped_ms)
                mask=Counter();tr.masked_reference(samples,[pk],mask,{})
                self.assertGreater(mask['same_agree'],0);self.assertEqual(mask['same_disagree'],0)
            finally:pk.close()

if __name__=='__main__':unittest.main()
