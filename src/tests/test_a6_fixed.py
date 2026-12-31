from pathlib import Path
import random, subprocess, tempfile, sys, unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import a6_fixed as a
from hierarchical_estimator import Hierarchy
from evaluate_navigation import Observation

def obs(r):
    base=r.choice([20,49,50,149,150,36000,r.randrange(20,1000)])
    actual=r.randrange(10,36001) if r.randrange(5)==0 else min(36000,max(10,int(base*r.uniform(.4,3.0))))
    t=r.randrange(1,3600001);s=r.randrange(t);c=r.randrange(t-s)
    return Observation(r.randrange(8),base,actual,100,100,t-s-c,c,s,(),r.choice([0,0,0,100]))

def float_total_predict(nodes, cls, base):
    v = 1.0
    for i, (k, p) in enumerate(zip(a.keys(cls, base), (8, 4, 4))):
        ratio, count = nodes[k]
        if count:
            n = min(count, 4 if i == 0 else 32)
            v = (p * v + n * ratio) / (p + n)
    t = max(base * 230 / 256, min(base * 2, base * v))
    return int(t + 0.5)

def float_total_commit(nodes, batch):
    groups = [[] for _ in range(a.N)]
    for o in batch:
        if not (0 <= o.cls < 8 and 20 <= o.base_ds <= 36000 and 10 <= o.actual_ds <= 36000): continue
        actual = min(o.actual_ds, o.base_ds * a.OBS_RATIO_CAP)
        for k in a.keys(o.cls, o.base_ds):
            if len(groups[k]) < 200: groups[k].append((actual, o.base_ds))
    for k, rows in enumerate(groups):
        if rows:
            old, count = nodes[k]; w = min(count, 32)
            jr = sum(x for x, _ in rows) / sum(b for _, b in rows)
            nodes[k] = ((old * w + jr) / (w + 1), count + 1)

class A6FixedTest(unittest.TestCase):
    def test_parity_and_float_reference(self):
        r=random.Random(67291);batches=[[obs(r) for _ in range(i%23)] for i in range(130)]
        batches += [[obs(r)]*250,[],[Observation(0,20,36000,100,100,3600000,0,0)], [Observation(8,20,100,100,100,1,0,0),Observation(0,19,100,100,100,1,0,0)]]
        lines=[];expected=[];diff=[];float_n=0
        for kind,name in enumerate(('total','low','stop')):
            model=a.FixedA6(kind);fl=Hierarchy('graph',name,'context',True);ft=[(0.0,0) for _ in range(a.N)];lines.append(f'F {kind}')
            for batch in batches:
                for o in batch:lines.append('O '+' '.join(str(v) for v in (o.cls,o.base_ds,o.actual_ds,o.covered_u,o.total_u,o.moving_ms,o.slow_ms,o.stopped_ms,o.unknown_ms)))
                # query before commit (staged evidence cannot leak into prediction)
                for cls in range(8):
                    for base in (20,49,50,149,150,36000):
                        p=model.predict(cls,base);lines.append(f'P {cls} {base}');expected.append('P '+' '.join(map(str,p)))
                        ref=float_total_predict(ft,cls,base) if kind==0 else fl.predict(Observation(cls,base,10,100,100,1,0,0))
                        d=abs(p[-1]-ref);diff.append(d);float_n+=1
                lines.append('C');model.commit(batch);(float_total_commit(ft,batch) if kind==0 else fl.commit(batch));expected.extend('N '+' '.join(map(str,n)) for n in model.nodes)
                lines.append('S');expected.append(model.encode().hex())
        # Aborted staged observation must not leak into the next commit.
        lines += ['F 0','O 0 20 36000 100 100 1 0 0 0','A','C'];expected+=['N 0 0 0 0']*33
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'a6';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all',str(ROOT/'tests/a6-parity.c'),'-o',str(exe)],check=True)
            got=subprocess.run([str(exe)],input='\n'.join(lines)+'\n',text=True,capture_output=True,check=True).stdout.splitlines()
        self.assertEqual(got,expected);self.assertLessEqual(max(diff),1)
        print(f'A6 exact lines {len(got)}; float comparisons {float_n}, max {max(diff)} ds, differing {sum(x!=0 for x in diff)}, mean {sum(diff)/len(diff):.8f} ds')

    def test_duration_weighted_and_winsorized_total(self):
        # One short stopped segment (3s nominal, 33s actual -> 11x, capped to 4x = 12s)
        # alongside two smooth segments (20s->26s, 25s->35s) yields (12+26+35)/(3+20+25) = 1.52x,
        # instead of unweighted unclipped mean (11+1.3+1.4)/3 = 4.57x.
        m=a.FixedA6(0)
        m.commit([
            Observation(4,30,330,100,100,3000,0,30000),
            Observation(4,200,260,100,100,26000,0,0),
            Observation(4,250,350,100,100,35000,0,0),
        ])
        ratio=m.nodes[1+4][0]/a.R
        self.assertAlmostEqual(ratio,730/480,places=5)
        # Genuine uniformly slow traffic (2.3x across all arcs) is preserved accurately.
        m2=a.FixedA6(0)
        m2.commit([
            Observation(4,50,115,100,100,11500,0,0),
            Observation(4,150,345,100,100,34500,0,0),
            Observation(4,200,460,100,100,46000,0,0),
        ])
        self.assertAlmostEqual(m2.nodes[1+4][0]/a.R,2.3,places=5)
if __name__=='__main__':unittest.main()
