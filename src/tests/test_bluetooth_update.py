"""End-to-end signer, device verifier, fake SD and boot recovery tests."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import update_bundle


class FeedbackTest(unittest.TestCase):
    def test_feedback(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(['cc','-O2',ROOT/'tests/update_feedback.c','-o','feedback'],cwd=tmp,check=True)
            subprocess.run(['./feedback'],cwd=tmp,check=True)


class UpdateTest(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work=w=Path(tmp.name)
        self.card=w/'clio843'
        self.card.mkdir()
        (w/'clioplay-bin').mkdir()
        self.key=w/'test.pem'
        subprocess.run(['openssl','genpkey','-algorithm','ED25519','-out',self.key],check=True)
        pub=subprocess.check_output(['openssl','pkey','-in',self.key,'-pubout','-outform','DER'])[-32:]
        src=self.card/'src'
        shutil.copytree(ROOT/'clio843/src/update',src/'update')
        shutil.copy(ROOT/'clio843/src/a6_sha256.h',src)
        (src/'update/public.inc').write_text(','.join(f'0x{x:02x}' for x in pub))
        self.addCleanup(setattr,update_bundle,'ROOT',update_bundle.ROOT)
        update_bundle.ROOT=w
        install=src/'update/install.h'
        install.write_text(install.read_text().replace('/tmp/','./'))
        subprocess.run(['cc','-O2','-I',src,ROOT/'tests/update_verify.c',*sorted((src/'update').glob('*.c')),'-o',w/'test'],check=True)
        self.files=[(ROOT/'clio843'/name).read_bytes() for name in update_bundle.FILES[:2]]+[b'#!/bin/sh\n']
        self.bundle=update_bundle.build('5.0.1',0,self.files,self.key)

    def apply(self,bundle,off=False):
        (self.work/'clupd.data').write_bytes(bundle+bytes(-len(bundle)%512))
        return subprocess.run(['./test'],cwd=self.work,env={'POWER_OFF':'1'} if off else {}).returncode

    def test_signed_staging(self):
        original=self.bundle
        for offset in (0,4,7,28,56,88,151,152,len(original)-1):
            bad=bytearray(original)
            bad[offset]^=1
            self.assertEqual(self.apply(bad),1)
        for version,variant in [('4.9.9',0),('5.0.0',0),('5.0.2',1)]:
            self.assertEqual(self.apply(update_bundle.build(version,variant,self.files,self.key)),1)
        self.assertEqual(self.apply(original[:-512]),1)
        self.assertEqual(self.apply(original,True),1)
        self.assertFalse(list(self.card.glob('ota.*')))
        (self.card/'ota.cur').write_bytes(b'A')
        (self.card/'ota.a').write_bytes(b'known good')
        self.assertEqual(self.apply(original),0)
        self.assertEqual((self.card/'ota.nxt').read_bytes(),b'B')
        self.assertEqual((self.card/'ota.a').read_bytes(),b'known good')
        self.assertEqual(self.apply(original),1)
        subprocess.run(['./test','B'],cwd=self.work,check=True)
        for name,data in zip(update_bundle.FILES,self.files):
            self.assertEqual((self.work/'clioplay-bin'/name).read_bytes(),data)
        (self.card/'ota.b').write_bytes(original[:-1])
        self.assertEqual(subprocess.run(['./test','B'],cwd=self.work).returncode,1)

    def test_delta_becomes_independent_slot(self):
        old=[b'prefix'+self.files[0][12:]+b'extra',self.files[1],b'old']
        delta=update_bundle.build('5.0.1',0,self.files,self.key,b''.join(old))
        self.assertLess(len(delta),len(self.bundle)//5)
        self.assertEqual(self.apply(delta),1)
        paths=[self.work/'clioplay-bin'/name for name in update_bundle.FILES]
        for path,data in zip(paths,old):
            path.write_bytes(data)
        paths[2].write_bytes(b'bad')
        self.assertEqual(self.apply(delta),1)
        self.assertFalse(list(self.card.glob('ota.*')))
        paths[2].write_bytes(old[2])
        self.assertEqual(self.apply(delta[:-1]+bytes([delta[-1]^1])),1)
        self.assertEqual(self.apply(delta),0)
        for path in paths:
            path.unlink()
        subprocess.run(['./test','A'],cwd=self.work,check=True)
        self.assertEqual([p.read_bytes() for p in paths],self.files)
        slot=self.card/'ota.a'
        corrupted=bytearray(slot.read_bytes())
        corrupted[-1]^=1
        slot.write_bytes(corrupted)
        self.assertEqual(subprocess.run(['./test','A'],cwd=self.work).returncode,1)

    def test_trial_reset(self):
        source=(ROOT/'card-template/ttn').read_text()
        selection=source[source.index('ota_load(){'):source.index('if stage_ram_runtime && ota_select;')]
        script='SD=$PWD; CD=$SD/clio843; DIR=$SD/clioplay-bin\nsync(){ :; }\nstage_ram_runtime(){ echo base > "$DIR/clio040"; }\n'+selection.replace('/tmp/','$SD/')+'ota_select\n'
        app=self.card/'clio040'
        app.write_text('#!/bin/sh\nexec ./test "$(cat clupd.boot)"\n')
        app.chmod(0o755)
        (self.card/'ota.a').write_bytes(self.bundle)
        (self.card/'ota.nxt').write_bytes(b'A')
        def boot():
            subprocess.run(['sh','-c',script.replace('\nota_select\n','\nstage_ram_runtime\nota_select\n')],cwd=self.work,check=True)
            return (self.work/'clioplay-bin/clio040').read_bytes()
        self.assertEqual(boot(),self.files[0])
        self.assertEqual(boot(),b'base\n')
        (self.card/'ota.cur').write_bytes(b'A')
        (self.card/'ota.nxt').write_bytes(b'B')
        (self.card/'ota.b').write_bytes(self.bundle[:-1])
        self.assertEqual(boot(),self.files[0])

    def test_splash_sync(self):
        splash = self.card / 'cliospl'
        splash.write_bytes(b'old-5.1.1-splash')
        # Ignition-off aborts before touching the SD splash.
        rc = subprocess.run(['./test', 'S'], cwd=self.work, env={'POWER_OFF': '1'}).returncode
        self.assertEqual(rc, 1)
        self.assertEqual(splash.read_bytes(), b'old-5.1.1-splash')
        self.assertFalse((self.card / 'spl.tmp').exists())
        # Normal promotion writes the embedded cliospl atomically and verifies SHA-256.
        rc = subprocess.run(['./test', 'S'], cwd=self.work).returncode
        self.assertEqual(rc, 0)
        expected = (ROOT / 'clio843/cliospl').read_bytes()
        self.assertEqual(splash.read_bytes(), expected)
        self.assertFalse((self.card / 'spl.tmp').exists())
        self.assertEqual(splash.stat().st_mode & 0o111, 0o111)
        # Already up-to-date splash is a verified no-op without rewriting the file.
        before = splash.stat()
        rc = subprocess.run(['./test', 'S'], cwd=self.work).returncode
        self.assertEqual(rc, 0)
        after = splash.stat()
        self.assertEqual((after.st_ino, after.st_mtime_ns), (before.st_ino, before.st_mtime_ns))

    def test_launcher_sync(self):
        launcher = self.work / 'ttn'
        launcher.write_bytes(b'#!/bin/sh\n# old-5.3.2-launcher\n')
        # Ignition-off aborts before touching the SD launcher.
        rc = subprocess.run(['./test', 'T'], cwd=self.work, env={'POWER_OFF': '1'}).returncode
        self.assertEqual(rc, 1)
        self.assertEqual(launcher.read_bytes(), b'#!/bin/sh\n# old-5.3.2-launcher\n')
        self.assertFalse((self.work / 'ttn.tmp').exists())
        # Normal promotion writes the embedded ttn atomically and verifies SHA-256.
        rc = subprocess.run(['./test', 'T'], cwd=self.work).returncode
        self.assertEqual(rc, 0)
        expected = (ROOT / 'card-template/ttn').read_bytes()
        self.assertEqual(launcher.read_bytes(), expected)
        self.assertFalse((self.work / 'ttn.tmp').exists())
        self.assertEqual(launcher.stat().st_mode & 0o111, 0o111)
        # Already up-to-date launcher is a verified no-op without rewriting the file.
        before = launcher.stat()
        rc = subprocess.run(['./test', 'T'], cwd=self.work).returncode
        self.assertEqual(rc, 0)
        after = launcher.stat()
        self.assertEqual((after.st_ino, after.st_mtime_ns), (before.st_ino, before.st_mtime_ns))

    def test_sd_markers_are_strict_8_3(self):
        import re
        for rel,pattern in (
            ('clio843/src/update/install.h', r'\./clio843/([A-Za-z0-9._-]+)'),
            ('card-template/ttn', r'\$CD/(ota\.[A-Za-z0-9_-]+)'),
            ('clio843/src/forecast_resume.h', r'"/([A-Za-z0-9._-]+)"'),
        ):
            text=(ROOT/rel).read_text()
            names=re.findall(pattern,text)
            self.assertTrue(names, rel)
            for name in names:
                parts=name.split('.')
                self.assertLessEqual(len(parts),2,f'{rel}: {name}')
                self.assertLessEqual(len(parts[0]),8,f'{rel}: {name}')
                if len(parts)==2:
                    self.assertLessEqual(len(parts[1]),3,f'{rel}: {name}')


if __name__=='__main__':
    unittest.main()
