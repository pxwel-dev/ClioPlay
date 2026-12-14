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

class A6FixedTest(unittest.TestCase):
    def test_parity_and_float_reference(self):
        r=random.Random(67291);batches=[[obs(r) for _ in range(i%23)] for i in range(130)]
        batches += [[obs(r)]*250,[],[Observation(0,20,36000,100,100,3600000,0,0)], [Observation(8,20,100,100,100,1,0,0),Observation(0,19,100,100,100,1,0,0)]]
        lines=[];expected=[];diff=[];float_n=0
        for kind,name in enumerate(('total','low','stop')):
            model=a.FixedA6(kind);fl=Hierarchy('graph',name,'context',True);lines.append(f'F {kind}')
            for batch in batches:
                for o in batch:lines.append('O '+' '.join(str(v) for v in (o.cls,o.base_ds,o.actual_ds,o.covered_u,o.total_u,o.moving_ms,o.slow_ms,o.stopped_ms,o.unknown_ms)))
                # query before commit (staged evidence cannot leak into prediction)
                for cls in range(8):
                    for base in (20,49,50,149,150,36000):
                        p=model.predict(cls,base);lines.append(f'P {cls} {base}');expected.append('P '+' '.join(map(str,p)))
                        d=abs(p[-1]-fl.predict(Observation(cls,base,10,100,100,1,0,0)));diff.append(d);float_n+=1
                lines.append('C');model.commit(batch);fl.commit(batch);expected.extend('N '+' '.join(map(str,n)) for n in model.nodes)
                lines.append('S');expected.append(model.encode().hex())
        # Aborted staged observation must not leak into the next commit.
        lines += ['F 0','O 0 20 36000 100 100 1 0 0 0','A','C'];expected+=['N 0 0 0 0']*33
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'a6';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all',str(ROOT/'tests/a6-parity.c'),'-o',str(exe)],check=True)
            got=subprocess.run([str(exe)],input='\n'.join(lines)+'\n',text=True,capture_output=True,check=True).stdout.splitlines()
        self.assertEqual(got,expected);self.assertLessEqual(max(diff),1)
        print(f'A6 exact lines {len(got)}; float comparisons {float_n}, max {max(diff)} ds, differing {sum(x!=0 for x in diff)}, mean {sum(diff)/len(diff):.8f} ds')
if __name__=='__main__':unittest.main()
