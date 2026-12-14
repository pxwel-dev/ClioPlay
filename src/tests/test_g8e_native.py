from pathlib import Path
import ctypes as C
import random, subprocess, tempfile, sys, unittest, math
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import traversal_recovery as tr
import kinematic_recovery as kr
import probabilistic_recovery as pr
U=C.c_uint32; I=C.c_int32
class Fix(C.Structure):_fields_=[(k,U) for k in ('arc','along','total','d2','ms','speed','epoch')]
class Motion(C.Structure):_fields_=[('centre',U),('tolerance',U)]
class Pending(C.Structure):_fields_=[(k,U) for k in ('state','dist','priority','serial')]+[('rev',U*4),('depth',U)]
class PathRow(C.Structure):_fields_=[('arc',U*6),('count',U),('distance',U),('weight',U)]
class Work(C.Structure):_fields_=[('queue',Pending*352),('path',PathRow*64)]+[(k,U) for k in ('count','queued','serial','states','edges','pruned')]
class Fixture(C.Structure):_fields_=[(k,U) for k in ('nstate','narc','nedge','nsrc')]+[('lat',I*300)]+[(k,U*300) for k in ('src','length','cost','from','to','arc')]+[('endlat',I),('invalid',U)]

def fix(a):return Fix(*(getattr(a,k) for k,_ in Fix._fields_)) if a else None

def make_fixture(nstate,length,cost,edges,sources,lat=None,endlat=0,invalid=0):
    f=Fixture();f.nstate=nstate;f.narc=len(length);f.nedge=len(edges);f.nsrc=len(sources);f.endlat=endlat;f.invalid=invalid
    for i,x in enumerate(lat or [0]*nstate):f.lat[i]=x
    for i,x in enumerate(sources):f.src[i]=x
    for i,x in enumerate(length):f.length[i]=x;f.cost[i]=cost[i]
    for i,(a,b,c) in enumerate(edges):getattr(f,'from')[i]=a;f.to[i]=b;f.arc[i]=c
    return f

class Top:
    def __init__(self,f):self.f=f
    def sources(self,a):
        if a>=self.f.narc or not 0<self.f.nsrc<=96:raise ValueError()
        return self.f.src[:self.f.nsrc]
    def node_lat(self,s):
        if s>=self.f.nstate:raise ValueError()
        return self.f.lat[s]
    def start_end_lat(self,a):return self.f.endlat
    def incoming(self,s):
        f=self.f;rows=[(getattr(f,'from')[i],f.arc[i]) for i in range(f.nedge) if f.to[i]==s]
        if s>=f.nstate or len(rows)>256:raise ValueError()
        for a,b in rows:
            if f.invalid or a>=f.nstate or b>=f.narc:raise ValueError()
            yield a,b
    def length(self,a):return self.f.length[a]
    def features(self,path,d,a,b):
        costs=[self.f.cost[x]/10 for x in path]
        if not all(costs):raise ValueError()
        t=costs[0]*(a.total-a.along)/a.total+costs[-1]*b.along/b.total+sum(costs[1:-1]);turns=[(x*7+y*3)%3 for x,y in zip(path,path[1:])]
        return pr.Features(d,t,sum(x>=1 for x in turns),sum(x>=2 for x in turns))

class G8Native(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();lib=Path(cls.tmp.name)/'g8.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC','-fsanitize=undefined','-fno-sanitize-recover=all',str(ROOT/'tests/g8e-parity.c'),'-o',str(lib)],check=True)
        cls.lib=C.CDLL(str(lib));fp=C.POINTER(Fix)
        cls.lib.fixture_recover.argtypes=[C.POINTER(Fixture),fp,fp,fp,fp,C.POINTER(Work)];cls.lib.fixture_motion.argtypes=[fp,fp,fp,fp,C.POINTER(Motion)];cls.lib.fixture_occ.argtypes=[C.POINTER(Work),U];cls.lib.fixture_occ.restype=U;cls.lib.fixture_exp.argtypes=[C.c_uint64];cls.lib.fixture_exp.restype=U
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_exp(self):
        error=max(abs(self.lib.fixture_exp(x)/(1<<30)-math.exp(-x/65536)) for x in range(0,16*65536+1,97));self.assertLess(error,1e-6);print(f'exp maximum absolute error {error:.10g}')
    def test_motion(self):
        r=random.Random(41);checked=0
        for i in range(5000):
            dt=r.randrange(1,12001);a=tr.Fix(0,80,100,0,4000,r.randrange(32,2000),5);b=tr.Fix(1,20,100,0,4000+dt,r.randrange(32,2000),6)
            p=tr.Fix(0,50,100,0,4000-r.randrange(1,3001),r.randrange(32,2000),4);n=tr.Fix(1,30,100,0,b.ms+r.randrange(1,3001),r.randrange(32,2000),7)
            if i%3==0:p=None
            af,bf,pf,nf=map(fix,(a,b,p,n));m=Motion();got=self.lib.fixture_motion(af,bf,pf,nf,C.byref(m));ref=kr.motion(a,b,p,n);self.assertEqual(bool(got),ref is not None)
            if ref:self.assertEqual((m.centre,m.tolerance),(ref.centre,ref.tolerance));checked+=1
        print(f'motion gates 5000, accepted centre/tolerance {checked}')
    def test_graphs(self):
        r=random.Random(82);cases=[]
        # Two distinct feasible paths; duplicate restriction states; loops; invalid; pruning; edge/state/depth/candidate budgets.
        a=tr.Fix(0,90,100,0,4000,350,10);b=tr.Fix(1,10,100,0,12000,350,12)
        cases.append(make_fixture(5,[100,100,20,25],[100,100,35,75],[(0,1,0),(1,3,2),(1,3,3)],[3]))
        cases.append(make_fixture(5,[100,100,20],[100,100,35],[(0,1,0),(1,3,2),(1,4,2)],[3,4]))
        cases.append(make_fixture(2,[1,100,1],[100,100,20],[(0,1,0),(1,1,2)],[1]))
        cases.append(make_fixture(2,[100,100],[100,100],[(0,1,0)],[1],invalid=1))
        cases.append(make_fixture(2,[100,100],[100,100],[(0,1,0)],[1],lat=[0,1000]))
        cases.append(make_fixture(2,[100,100],[100,100],[(0,1,0)]*257,[1]))
        cases.append(make_fixture(2,[100,100,10],[100,100,20],[(0,1,0),(0,1,2)]*100,[1]))
        cases.append(make_fixture(2,[100,100]+[20]*70,[100]*72,[(0,1,i) for i in range(2,72)]+[(0,0,0)],[1]))
        for i in range(1600):
            ns=r.randrange(3,15);na=r.randrange(3,25);length=[r.randrange(5,150) for _ in range(na)];cost=[r.randrange(1,500) for _ in length];edges=[(r.randrange(ns),r.randrange(ns),r.randrange(na)) for _ in range(r.randrange(1,35))];edges.append((0,1,0));sources=r.sample(range(ns),r.randrange(1,min(ns,4)+1));cases.append(make_fixture(ns,length,cost,edges,sources))
        counts={};maxerr=0.;paths=0;occupancy=0
        for f in cases:
            top=Top(f);w=Work();status=self.lib.fixture_recover(C.byref(f),fix(a),fix(b),None,None,C.byref(w));ref=pr.enumerate_paths(top,a,b);expected={'complete':0,'infeasible':1,'disconnected':2,'budget':3,'invalid':4}[ref.status];self.assertEqual(status,expected);counts[ref.status]=counts.get(ref.status,0)+1
            if status:self.assertEqual(w.count,0);continue
            got={tuple(p.arc[:p.count]):(p.distance,p.weight/(1<<24)) for p in w.path[:w.count]};self.assertEqual({p:d for p,(d,_) in got.items()},ref.paths);self.assertEqual(sum(p.weight for p in w.path[:w.count]),1<<24)
            truth=pr.assign('G8e',{p:top.features(p,d,a,b) for p,d in ref.paths.items()},None,kr.motion(a,b));paths+=len(truth)
            maxerr=max(maxerr,max(abs(got[p][1]-v) for p,v in truth.items()));occ=pr.occupancy(truth)
            for arc,v in occ.items():self.assertLess(abs(self.lib.fixture_occ(C.byref(w),arc)/(1<<24)-v),3e-5);occupancy+=1
        self.assertLess(maxerr,2e-5);print(f'graph cases {len(cases)}, statuses {counts}, paths {paths}, occupancy {occupancy}, max probability error {maxerr:.10g}, workspace {C.sizeof(Work)} bytes')
if __name__=='__main__':unittest.main()
