import pathlib, subprocess, tempfile, unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
class AppearanceCodec(unittest.TestCase):
    def test_wire_and_revision(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe=pathlib.Path(tmp)/'appearance'
            subprocess.run(['cc','-std=c99','-O2',str(ROOT/'tests/appearance-codec.c'),'-o',str(exe)],check=True)
            out=subprocess.check_output([str(exe)],text=True).splitlines()
            self.assertEqual(len(out),4)
            self.assertTrue(all(len(x)==84 for x in out))
