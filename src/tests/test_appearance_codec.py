import pathlib, subprocess, tempfile, unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
class AppearanceCodec(unittest.TestCase):
    def test_wire_and_revision(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe=pathlib.Path(tmp)/'appearance'
            subprocess.run(['cc','-std=c99','-O2',str(ROOT/'tests/appearance-codec.c'),'-o',str(exe)],check=True)
            out=subprocess.check_output([str(exe)],text=True).splitlines()
            self.assertEqual(out,['010078563412FFFFFFFFA30867195CAEA3088B096880906383088308FFFF5EE7CA19FFFFFF8EDAFCD77C', '010178563412BDFFDEFF8118E549AEFD6018C0A92081EBA3200861107BFF73C50149BCFF25FCA3FBA68A', '010178563412BDF7FEFFC218064266FE6108E0592031EA8B400881107AFFD3C5804196FF66FEE3FD868B', '010178563412DFE7FFF7E4002922FC6EE4004A028801313C410062009FB71A76E901FFDFBE36FF46D213', '0101785634129FEFDFFFC5100B327EC6C51085806470B36B420083085FE79BA5AB29DFF72FFB8FFB335B'])
            self.assertTrue(all(len(x)==84 for x in out))
