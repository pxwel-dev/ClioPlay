"""No-network tests for the new desktop installer support modules."""
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'navigation-builder/tools')]
import desktop_download as dl
from desktop_resources import read_path
from desktop_cards import Card,revalidate
from desktop_installer import exclusive
from desktop_native import bundled_helper,_verified


class Response(io.BytesIO):
    def __init__(self,body,status=200,headers=None):
        super().__init__(body);self.status=status;self.headers=headers or {}


class DesktopTests(unittest.TestCase):
    def test_literal_unicode_and_quoted_paths(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/"Łódź O'Brien map.osm.pbf";p.touch()
            self.assertEqual(read_path(str(p)),p)
            self.assertEqual(read_path('"'+str(p)+'"'),p)

    def test_trusted_urls(self):
        self.assertEqual(dl.trusted('https://download.geofabrik.de/europe/poland-latest.osm.pbf'),'https://download.geofabrik.de/europe/poland-latest.osm.pbf')
        for u in ('http://download.geofabrik.de/a','https://download.geofabrik.de.evil.com/a','https://evil.com/a','https://user@download.geofabrik.de/a'):
            with self.assertRaises(ValueError):dl.trusted(u)

    def test_verified_download_and_cached_reuse(self):
        body=b'complete simulated PBF';md5=hashlib.md5(body).hexdigest()
        with tempfile.TemporaryDirectory() as t,patch.object(dl,'md5_from_provider',return_value=md5),patch.object(dl,'request',return_value=Response(body,headers={'Content-Length':str(len(body)),'ETag':'"test"'})) as request:
            target=dl.download('https://download.geofabrik.de/test.osm.pbf',Path(t))
            self.assertEqual(target.read_bytes(),body)
            self.assertEqual(dl.download('https://download.geofabrik.de/test.osm.pbf',Path(t)),target)
            self.assertEqual(request.call_count,1)

    def test_resume_only_matching_validator(self):
        body=b'1234567890';md5=hashlib.md5(body).hexdigest();url='https://download.geofabrik.de/test.osm.pbf'
        with tempfile.TemporaryDirectory() as t,patch.object(dl,'md5_from_provider',return_value=md5):
            target=Path(t)/(md5+'-test.osm.pbf');part=target.with_suffix('.pbf.part')
            part.write_bytes(body[:4]);dl.atomic_json(part.with_suffix('.json'),{'url':url,'md5':md5,'etag':'"a"'})
            with patch.object(dl,'request',return_value=Response(body[4:],206,{'Content-Range':'bytes 4-9/10','ETag':'"a"'})) as request:
                self.assertEqual(dl.download(url,Path(t)).read_bytes(),body)
                self.assertEqual(request.call_args.args[1],{'Range':'bytes=4-','If-Range':'"a"'})

    def test_bad_checksum_not_published(self):
        with tempfile.TemporaryDirectory() as t,patch.object(dl,'md5_from_provider',return_value=hashlib.md5(b'right').hexdigest()),patch.object(dl,'request',return_value=Response(b'wrong',headers={'Content-Length':'5'})):
            with self.assertRaisesRegex(ValueError,'checksum'):dl.download('https://download.geofabrik.de/test.osm.pbf',Path(t))
            self.assertFalse(list(Path(t).glob('*.osm.pbf')))

    def test_card_swap_refused(self):
        p=Path('/media/card');original=Card(p,'device','vfat','original',8_000_000_000,3_000_000_000,False)
        changed=Card(p,'device','vfat','replacement',8_000_000_000,3_000_000_000,False)
        with patch('desktop_cards.validate_card',return_value=changed):
            with self.assertRaises(ValueError):revalidate(original)
        with patch('desktop_cards.validate_card',return_value=original):self.assertEqual(revalidate(original),original)

    def test_lock_released_and_conflicting_process_refused(self):
        with tempfile.TemporaryDirectory() as t:
            lock=Path(t)/'lock'
            child='from pathlib import Path;from desktop_installer import exclusive;import sys\nwith exclusive(Path(sys.argv[1])): pass'
            env=dict(os.environ,PYTHONPATH=str(ROOT/'tools'))
            with exclusive(lock):
                result=subprocess.run([sys.executable,'-c',child,str(lock)],env=env,capture_output=True)
                self.assertNotEqual(result.returncode,0)
            result=subprocess.run([sys.executable,'-c',child,str(lock)],env=env,capture_output=True)
            self.assertEqual(result.returncode,0,result.stderr)

    def test_packaged_helper_provenance_and_corruption(self):
        with tempfile.TemporaryDirectory() as t:
            base=Path(t);src=base/'helper.cpp';header=base/'desktop_io.h';src.write_text('source');header.write_text('header')
            name='helper';exe=base/(name+('.exe' if os.name=='nt' else ''));exe.write_bytes(b'fake exe')
            sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
            (base/'manifest.json').write_text(json.dumps({'desktop_io_sha256':sha(header),'helpers':{name:{'file':exe.name,'source_sha256':sha(src),'sha256':sha(exe)}}}))
            with patch.dict(os.environ,{'CLIOPLAY_NATIVE_DIR':str(base)}):
                self.assertEqual(bundled_helper(name, src), exe.resolve())
                _verified.cache_clear();exe.write_bytes(b'corrupted')
                with self.assertRaises(RuntimeError):bundled_helper(name,src)
            _verified.cache_clear()

    @unittest.skipUnless(shutil.which('c++') and os.name!='nt','POSIX C++ compiler required')
    def test_native_io_bridge(self):
        header=ROOT/'navigation-builder/tools/desktop_io.h'
        with tempfile.TemporaryDirectory(prefix='ClioPlay Łódź ') as t:
            base=Path(t);src=base/'test.cpp';exe=base/'test';data=base/'source file';out=base/'destination file'
            data.write_bytes(b'hello');out.write_bytes(b'old')
            src.write_text('''#include "desktop_io.h"
int CP_MAIN(int argc,cp_arg**argv){
 if(argc!=3)return 1;
 int in=cp_io::open_read(argv[1]);if(in<0||cp_io::size(in)!=5)return 2;
 auto p=cp_io::map_read(in,5);if(!p||p[0]!='h')return 3;
 cp_io::path tmp=argv[2];tmp+=".new";int out=cp_io::open_write(tmp);
 if(out<0||cp_io::write(out,p,5)!=5||cp_io::flush(out)||cp_io::close(out))return 4;
 cp_io::unmap(p,5);cp_io::close(in);return cp_io::replace(tmp,argv[2]);
}''')
            subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-I',str(header.parent),str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe),str(data),str(out)],check=True)
            self.assertEqual(out.read_bytes(),b'hello')

if __name__=='__main__':unittest.main()
