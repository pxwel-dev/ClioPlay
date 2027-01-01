"""Git boundaries must exclude private/local outputs and detect stray files."""
from pathlib import Path
from contextlib import chdir
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from publication import gitignore
from refresh_latest import PREVIEW_MANIFEST, retained_preview_record
from verify_publication import sha, verify_git_candidates, verify_previews

ROOT = Path(__file__).resolve().parents[1]


class PublicationTest(unittest.TestCase):
    def test_retained_previews_keep_original_manifest_and_validate_gifs(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / 'src'
            demo = source / 'docs/demo'
            demo.mkdir(parents=True)
            (source/'VERSION').write_text('4.2.0\n')
            gif = demo/'preview.gif'
            gif.write_bytes(b'GIF89a'+struct.pack('<HH', 480, 272))
            (demo/'README.md').write_text('[Preview](preview.gif)\n')
            manifest = demo/'manifest.json'
            manifest.write_text(json.dumps({
                'schema': 'clioplay-readme-previews-1',
                'native_sources': {'clio843/src/app.c': '1'*64},
                'generator_inputs': {},
                'executables': {name: '2'*64 for name in ('clio040','cliospl','clioa2dp')},
                'previews': {'preview.gif': {'sha256': sha(gif), 'frames': 2, 'duration_ms': 100}},
            }))
            original_hash = sha(manifest)
            previous = {'version': '4.1.1', 'files': {PREVIEW_MANIFEST: original_hash}}
            retained = retained_preview_record(previous, '4.2.0', original_hash, True)
            self.assertEqual(retained['from_version'], '4.1.1')
            refreshed = {**previous, 'version': '4.2.0', 'retained_previews': retained}
            self.assertEqual(retained_preview_record(refreshed, '4.2.0', original_hash, False), retained)
            self.assertIsNone(retained_preview_record(refreshed, '4.3.0', original_hash, False))
            with patch('verify_publication.PREVIEW_GIFS', ('preview.gif',)):
                with self.assertRaisesRegex(ValueError, 'Preview native source'):
                    verify_previews(source, '')
                self.assertIn('preview.gif', verify_previews(source, '', retained))
                self.assertEqual(sha(manifest), original_hash)
                gif.write_bytes(gif.read_bytes()+b'changed')
                with self.assertRaisesRegex(ValueError, 'Invalid or changed preview'):
                    verify_previews(source, '', retained)
                manifest.write_text(manifest.read_text()+'\n')
                with self.assertRaisesRegex(ValueError, 'original manifest'):
                    verify_previews(source, '', retained)
                with self.assertRaisesRegex(ValueError, 'existing publication'):
                    retained_preview_record(previous, '4.2.0', sha(manifest), True)

    def test_check_from_source_subdirectory(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);managed=self.fixture(root)
            (root/'src').mkdir()
            with chdir(root/'src'):
                result=verify_git_candidates(root,managed)
            self.assertEqual(result['files'],2)

    def test_windows_launchers_keep_exact_bytes_through_git(self):
        # A working tree can contain CRLF while an older tracked Git blob is
        # LF. Exercise real Git storage/checkout with the published attributes,
        # including autocrlf=true, rather than checking only local file bytes.
        names = ('.gitattributes','Install.cmd','src/repository/Install.cmd')
        with tempfile.TemporaryDirectory(prefix='clioplay-git-bytes-') as temp:
            work, checkout = Path(temp)/'work', Path(temp)/'checkout'
            work.mkdir();checkout.mkdir()
            for name in names:
                destination=work/name;destination.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(ROOT.parent/name,destination)
            for name in names[1:]:
                raw=(work/name).read_bytes()
                self.assertGreater(raw.count(b'\r\n'),0)
                self.assertEqual(raw.count(b'\n'),raw.count(b'\r\n'))
            subprocess.run(['git','init','--quiet',str(work)],check=True)
            command=['git','-C',str(work),'-c','core.autocrlf=true']
            subprocess.run([*command,'add','--',*names],check=True)
            subprocess.run([*command,'checkout-index','--all','--prefix='+str(checkout)+'/'],check=True)
            for name in names:
                self.assertEqual((work/name).read_bytes(),(checkout/name).read_bytes(),name)

    def fixture(self, root):
        (root/'.gitignore').write_bytes(gitignore())
        (root/'latest.json').write_text('{}')
        return {'.gitignore': 'unused-hash'}

    def test_local_reports_and_private_links_are_ignored(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);managed=self.fixture(root)
            for name in ('src/docs/next-release/atlas-verification.json',
                         'src/clio843/wx2.clk', 'src/clio843/wxc.tmp',
                         'src/build/fixture/private.txt', 'src/clio843/prefs.ini',
                         'src/clio843/mobility-places.dat', 'src/clio843/mobility-places.tmp',
                         'src/clio843/mobni.dat', 'src/clio843/mobni.tmp', 'src/clio843/mobfav.dat', 'src/clio843/mobfav.tmp',
                         'src/clio843/drive65.dat', 'src/clio843/drive65.tmp',
                         'src/clio843/mobml.dat', 'src/clio843/mobml.tmp', 'src/clio843/histprev.dat',
                         'src/clio843/mobility-ml.dat', 'src/clio843/mobility-ml.tmp',
                         'src/clio843/a6.dat', 'src/clio843/a6.bak', 'src/clio843/a6.tmp', 'src/clio843/a6.rev', 'src/clio843/a7.dat', 'src/clio843/a7.bak', 'src/clio843/a7.rev',
                         '.env', 'src/navigation-builder/.cache/token'):
                p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('private fixture')
            (root/'src/navigation-builder/.build').symlink_to(root/'src/build', target_is_directory=True)
            (root/'src/docs/next-release/hardware-trial.md').write_text('public instructions')
            managed['src/docs/next-release/hardware-trial.md']='unused-hash'
            result=verify_git_candidates(root,managed)
            self.assertEqual(result['files'],3)

    def test_unmanaged_file_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);managed=self.fixture(root)
            (root/'accidental-notes.txt').write_text('not a release file')
            with self.assertRaisesRegex(ValueError,'unexpected'):
                verify_git_candidates(root,managed)

    def test_accidental_website_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);managed=self.fixture(root)
            (root/'SENDER').mkdir();(root/'SENDER/index.html').write_text('separate project')
            with self.assertRaisesRegex(ValueError,'unexpected'):
                verify_git_candidates(root,managed)


if __name__ == '__main__':
    unittest.main()
