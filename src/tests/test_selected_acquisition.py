"""G8e selection and separation of timing and uncertain turn evidence."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
from collections import Counter
from dataclasses import replace
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import selected_acquisition as sa
import probabilistic_recovery as pr
import traversal_recovery as tr
import kinematic_recovery as kr


class SelectedAcquisitionTest(unittest.TestCase):
    def setUp(self):
        self.a = tr.Fix(1,90,100,4,1000,250,1000)
        self.b = tr.Fix(4,10,100,9,7000,250,1006)
        self.f = {(1,2,4):pr.Features(40,4,0,0), (1,3,4):pr.Features(70,7,2,0)}
        self.m = kr.Motion(70,5,0,100)

    def test_frozen_parameters(self):
        self.assertEqual((sa.SELECTED, sa.TIMING), ('G8e','G2C'))
        self.assertEqual(sa.LIMITS, pr.Limits(96,256,4,64))
        self.assertEqual((pr.TAU_S,pr.TURN_S,pr.TURN_DEG,pr.SHARP_DEG),(10.,3.,35.,135.))

    def test_selected_weights_exact(self):
        with patch.object(pr,'enumerate_paths',return_value=pr.Search('complete',{p:f.distance for p,f in self.f.items()})) as search, patch.object(pr,'features',side_effect=lambda t,p,*a:self.f[p]), patch.object(kr,'motion',return_value=self.m):
            status,w=sa.recover_turn('graph',self.a,self.b)
        self.assertEqual(status,'assigned')
        self.assertEqual(w,pr.assign('G8e',self.f,None,self.m))
        search.assert_called_once_with('graph',self.a,self.b,pr.BASE,True,True)
        self.assertAlmostEqual(sum(w.values()),1.)
        self.assertAlmostEqual(pr.occupancy(w)[1],1.)

    def test_incomplete_and_missing_motion_abstain(self):
        for status in ('budget','invalid','disconnected','infeasible'):
            with patch.object(pr,'enumerate_paths',return_value=pr.Search(status,{(1,2,4):40})):
                self.assertEqual(sa.recover_turn(None,self.a,self.b),(status,{}))
        with patch.object(pr,'enumerate_paths',return_value=pr.Search('complete',{(1,2,4):40})), patch.object(pr,'features',return_value=self.f[(1,2,4)]), patch.object(kr,'motion',return_value=None):
            self.assertEqual(sa.recover_turn(None,self.a,self.b),('no_assignment',{}))

    def test_timing_channel_unchanged_and_turns_separate(self):
        pack=object();counts=Counter();obs=[object()]
        def acquire(samples,packs,counts,**kw):
            self.assertTrue(kw['continuity']);self.assertTrue(kw['recover_gaps'])
            kw['turn_observer'](pack,self.a,self.b,None,None)
            kw['turn_observer'](pack,self.a,replace(self.b,ms=8000),None,None)
            return obs
        with patch.object(sa.ev,'acquire',side_effect=acquire), patch.object(sa,'recover_turn',side_effect=[('assigned',{(1,2,4):.4,(1,3,4):.6}),('budget',{})]):
            out=sa.acquire_session([],[],counts,strict_cache=[],topologies={pack:object()})
        self.assertIs(out.timing,obs)
        self.assertEqual(len(out.turns),2)
        self.assertIs(out.turns[0].pack,pack)
        self.assertEqual(out.turns[0].elapsed_ms,6000)
        self.assertAlmostEqual(out.turns[0].occupancy[1],1.)
        self.assertEqual(out.turns[1].occupancy,{})
        self.assertEqual(counts['g8e_turn_assigned'],1)
        self.assertEqual(counts['g8e_turn_ambiguous'],1)
        self.assertEqual(counts['g8e_turn_budget'],1)

if __name__=='__main__':unittest.main()
