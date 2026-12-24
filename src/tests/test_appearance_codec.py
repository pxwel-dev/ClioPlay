import pathlib, subprocess, tempfile, unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
class AppearanceCodec(unittest.TestCase):
    def test_wire_and_revision(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe=pathlib.Path(tmp)/'appearance'
            subprocess.run(['cc','-std=c99','-O2',str(ROOT/'tests/appearance-codec.c'),'-o',str(exe)],check=True)
            out=subprocess.check_output([str(exe)],text=True).splitlines()
            self.assertEqual(out,['010078563412FFFFFFFFA30867195CAEA3088B096880906383088308FFFF5EE7CA19FFFFFF8EDAFCD77C', '010178563412BDFFDEFF8118E55111FE601880A92091EBAB40086110BDFF72C52151DEFFE4FB62FBC59A', '010178563412DEFFFEFFA210474ACEF681106062E0514C9441088210DDFFF5C5C241FEFFE6FEA4FEE78B', '010178563412DFEFFFF7E4086A321DA7C4008C020902935462008308DFEF7A9EE909FFF7FE2E3F471224', '0101785634129EEFDFF7C4104A429BCEA310E931A3A852846208A310BFF7B8ADE839FFFFFDD669F2F173'])
            self.assertTrue(all(len(x)==84 for x in out))
