from collections import Counter
from pathlib import Path
import contextlib
import io
import json
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import evaluate_navigation as ev
import replay_history as rh
from test_replay_history import make_synthetic_cpr2, make_trip_records

class NavigationResearchTest(unittest.TestCase):
    def test_strict_read_only_and_aggregate(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); graph=root/'route.cpr'; hist=root/'history.dat'
            make_synthetic_cpr2(graph)
            trip=make_trip_records(315792000,5496980,5497620,70)
            hist.write_bytes(trip+trip+trip[:-rh.REC_STRUCT.size])
            before=hist.read_bytes(); output=io.StringIO()
            with contextlib.redirect_stdout(output):
                ev.main(['--history',str(hist),'--maps',str(graph),'--warmup','1','--paired-continuity'])
            data=json.loads(output.getvalue())
            self.assertEqual(data['raw_sessions'],3);self.assertEqual(data['completed_sessions'],2)
            self.assertEqual(data['evaluation_sessions'],1)
            self.assertNotIn('5496980',output.getvalue());self.assertNotIn('-161000',output.getvalue())
            self.assertEqual(hist.read_bytes(),before);self.assertEqual(set(p.name for p in root.iterdir()),{'history.dat','route.cpr'})
            self.assertEqual(data['acquisition']['matched']+data['acquisition']['unmatched'],data['acquisition']['gps_samples'])
            hist.write_bytes(before+b'x')
            with contextlib.redirect_stderr(io.StringIO()),self.assertRaises(SystemExit):
                ev.main(['--history',str(hist),'--maps',str(graph),'--warmup','1'])
            hist.write_bytes(trip[rh.REC_STRUCT.size:]+trip)
            with contextlib.redirect_stderr(io.StringIO()),self.assertRaises(SystemExit):
                ev.main(['--history',str(hist),'--maps',str(graph),'--warmup','0'])
    def test_no_lookahead_and_boundaries(self):
        o=ev.Observation(3,100,200,100,100,10000,0,0)
        report=ev.compare([[o]]*5,0)
        self.assertEqual(report['original']['mae_seconds'],(10*4+8.4)/5)
        m=ev.ClassModel(512,512)
        for _ in range(32):m.commit([o])
        self.assertEqual(m.ratios[3],512);self.assertEqual(m.factor(3),460)
    def test_continuity_never_selects_a_new_ambiguous_road(self):
        # Two near-parallel northbound arcs; arc 1 is geometrically closer.
        # A third candidate is the previous active arc only on the second test.
        class Pack(rh.CprPack):
            def covers(self,*a):return True
            def tile_arcs(self,*a):return [1,2]
            def read_geom(self,arc):return [(0,0 if arc==1 else 3),(100,0 if arc==1 else 3)]
        pack=object.__new__(Pack)
        args=(50,0,200,0)
        c=Counter()
        self.assertIsNone(pack.snap(*args,-1,diagnostics=c,retain_active=True,previous_along=45))
        self.assertEqual(c['ambiguous'],1)
        self.assertIsNone(pack.snap(*args,2,previous_along=45))
        self.assertEqual(pack.snap(*args,2,retain_active=True,previous_along=45)[0],2)
        self.assertIsNone(pack.snap(*args,2,retain_active=True,previous_along=90))
        self.assertIsNone(pack.snap(50,0,200,180,2,retain_active=True,previous_along=45))

    def test_stored_models_are_audited_not_used_as_priors(self):
        import struct
        with tempfile.TemporaryDirectory() as td:
            m=Path(td)/'mobility.dat'; ml=Path(td)/'mobility-ml.dat'
            mob=bytearray(rh.MOB_MODEL_SIZE);struct.pack_into('<4I',mob,0,rh.MOB_MAGIC,7,7,7)
            raw=bytearray(rh.MOB_ML_SIZE);struct.pack_into('<3I',raw,0,rh.MOB_ML_MAGIC,1,5)
            for c in range(8):struct.pack_into('<IHHHH',raw,32+c*12,384,3,256,0,0)
            m.write_bytes(mob+struct.pack('<I',rh.fnv1a(mob)))
            ml.write_bytes(raw+struct.pack('<I',rh.fnv1a(raw)))
            audit=ev.audit_legacy_models(m,ml)
            self.assertEqual(audit['serial_difference'],2)
            self.assertTrue(all(x['warm_applied_q8']==256 for x in audit['mobility_ml']['classes']))
            ml.write_bytes(ml.read_bytes()[:-1]+b'\0')
            with self.assertRaises(ValueError):ev.audit_legacy_models(m,ml)

    def test_native_class_parity(self):
        with tempfile.TemporaryDirectory(prefix='clio-research-') as td:
            exe=Path(td)/'parity'; (Path(td)/'clio843').mkdir()
            subprocess.run(['cc','-O1','-fsanitize=undefined','-fno-sanitize-recover=all',f'-DCLIO_HOST_ROOT="{td}/"',str(ROOT/'tests/nav-research-parity.c'),'-lm','-o',str(exe)],check=True,capture_output=True)
            lines=subprocess.check_output([str(exe)],text=True).splitlines(); model=ev.ClassModel()
            self.assertEqual(len(lines),40)
            for line in lines:
                j,c,q,n=map(int,line.split(','));self.assertEqual((q,n),(model.factor(c),model.counts[c]))
                model.commit([ev.Observation(c,100,80+j*9+x,100,100,0,0,0) for x in (0,20)])

if __name__=='__main__':unittest.main()
