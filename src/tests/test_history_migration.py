"""Exercise the public desktop migration contract on disposable SD cards."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

SRC = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(SRC/'tools'))
import history_migration as m


def model(*epochs):
    b=bytearray(m.rh.MOB_MODEL_SIZE)
    struct.pack_into('<4sIII',b,0,b'MOB1',len(epochs),len(epochs),len(epochs)%512)
    for i,t in enumerate(epochs):
        m.JOURNEY.pack_into(b,16+292*i,5130000,-100000,5140000,-100000,t,i+1,2100,500,0,b'')
    return m.packed(b)


class Migration(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.card=Path(temp.name).resolve()
        self.root=self.card/'clio843'
        self.archive=self.root/'archive/v502'
        self.archive.mkdir(parents=True)
        data=model(100000,200000)
        (self.archive/'mobility.dat').write_bytes(data)
        header=bytearray(308)
        struct.pack_into('<4sI',header,0,b'H503',4)
        struct.pack_into('<II',header,32,len(data),m.rh.fnv1a(data[-256:],zlib.crc32(data[:256])))
        (self.root/'hist503.ok').write_bytes(header+struct.pack('<I',zlib.crc32(header)))
        self.current=self.root/'mobility.dat'
        self.current.write_bytes(model(200000,300000))

    def run_mode(self,mode,dry=False):
        m.migrate(self.card,mode,lambda _:None,dry)

    def test_merge_and_confirmed_deletion(self):
        self.run_mode('keep')
        self.run_mode('history',True)
        self.assertEqual(self.current.read_bytes(),model(200000,300000))
        for _ in range(2):
            self.run_mode('history')
            self.assertEqual(self.current.read_bytes(),model(100000,200000,300000))
        script=SRC/'repository/migrate_legacy_driving_history.py'
        args=[sys.executable,str(script),'--mode','delete','--card',str(self.card),'--yes']
        self.assertNotEqual(subprocess.run(args,capture_output=True).returncode,0)
        self.assertTrue((self.archive/'mobility.dat').exists())
        subprocess.run(args+['--confirm-delete'],check=True,capture_output=True)
        self.assertFalse((self.archive/'mobility.dat').exists())
        self.assertEqual(self.current.read_bytes(),model(100000,200000,300000))

    def test_interrupted_commit(self):
        write=m.write_atomic
        def interrupt(path,data):
            if path==self.root/'mobml.dat':
                raise OSError('disconnected')
            write(path,data)
        with patch.object(m,'write_atomic',interrupt),self.assertRaises(OSError):
            self.run_mode('history')
        for mode in ('history','delete'):
            with self.assertRaisesRegex(ValueError,'Resume'):
                self.run_mode(mode)
        self.run_mode('resume')
        self.assertEqual(self.current.read_bytes(),model(100000,200000,300000))
        self.assertFalse((self.root/m.LOCK).exists())

    def test_archive_validation(self):
        (self.archive/'mobility.dat').write_bytes(b'truncated')
        with self.assertRaisesRegex(ValueError,'incomplete'):
            self.run_mode('history')
        self.assertEqual(self.current.read_bytes(),model(200000,300000))

    def test_native_slot_roundtrip(self):
        model=m.a6.FixedA6()
        model.nodes[0]=(1<<20,0,0,4)
        blob=m.slot_bytes(7,model,[1,2,3,4,5,0,0,0])
        self.assertEqual(m.parse_slot(blob)[1],model)
        with self.assertRaises(ValueError):
            m.parse_slot(blob[:-1])


if __name__=='__main__':
    unittest.main()
