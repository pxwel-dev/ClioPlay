"""Read-only discovery and installer recovery tests; no physical disks or downloads."""
import contextlib
import io
import json
import os
from pathlib import Path, PureWindowsPath
import shutil
import sys
import tempfile
import types
import unittest
from unittest.mock import patch, Mock

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import desktop_cards as dc
import desktop_installer as di

USAGE=shutil._ntuple_diskusage(32_000_000_000,2_000_000_000,30_000_000_000)

class CardTests(unittest.TestCase):
    def test_windows_drive_mask_and_paths(self):
        self.assertEqual(dc.drive_roots((1<<2)|(1<<4)|(1<<25)),['C:\\','E:\\','Z:\\'])
        for raw in ('E','e:','"e:"',"'E'"):
            self.assertEqual(dc.windows_path(raw),'E:\\')
        self.assertEqual(dc.windows_path('"C:\\Mounts\\My Card"'),'C:\\Mounts\\My Card')
        self.assertEqual(dc.windows_key('e:/'),dc.windows_key('E:\\'))
        self.assertNotEqual(dc.windows_key('E:\\child'),dc.windows_key('E:\\'))

    @unittest.skipUnless(os.name=='nt','actual Windows read-only API smoke')
    def test_native_windows_system_volume(self):
        system=os.environ.get('SystemDrive','C:')+'\\'
        self.assertIn(dc.windows_key(system),[dc.windows_key(root) for root in dc.windows_drives()])
        volume=dc.windows_volume(Path(system))
        self.assertEqual(dc.windows_key(volume.root),dc.windows_key(system))
        self.assertIn(volume.drive_type,(2,3))
        with self.assertRaisesRegex(ValueError,'system volume'):dc.validate_card(system)

    def test_windows_native_discovery_with_psutil_omission(self):
        card=dc.Card(Path('E:/'),'device','fat32','serial',USAGE.total,USAGE.free,False)
        with patch.object(dc.os,'name','nt'),patch.object(dc,'mounted_volumes',return_value=([],['psutil unavailable'])),patch.object(dc,'windows_drives',return_value=['C:\\','E:\\','F:\\']),patch.object(dc,'validate_card',side_effect=[ValueError('system disk'),card,OSError('empty reader')]) as validate:
            found,rejected,errors=dc.discover()
        self.assertEqual(found,[card]);self.assertEqual(len(rejected),2);self.assertIn('psutil unavailable',errors)
        self.assertEqual(validate.call_count,3)

    def test_windows_native_validation_and_mounted_folder(self):
        # Use pure Windows paths and mocked filesystem calls even on a POSIX runner.
        class WinPath(PureWindowsPath):
            def expanduser(self):return self
            def absolute(self):return self
            def is_dir(self):return True
            def is_symlink(self):return False
            def is_junction(self):return str(self).lower().startswith('c:\\mounts')
        system=dc.WindowsVolume('C:\\','SYS',1,'Windows','ntfs',3,False)
        target=dc.WindowsVolume('E:\\','CARD',2,'SanDisk','fat32',3,False)
        alias=dc.WindowsVolume('C:\\Mounts\\SD\\','\\\\?\\Volume{123}\\',2,'SanDisk','fat32',3,False)
        with patch.object(dc.os,'name','nt'),patch.object(dc,'Path',WinPath),patch.dict(os.environ,{'SystemDrive':'C:'}),patch.object(dc.shutil,'disk_usage',return_value=USAGE):
            with patch.object(dc,'windows_volume',side_effect=[target,system]):
                c=dc.validate_card('E:\\');self.assertEqual(c.path,WinPath('E:\\'));self.assertEqual(c.identity,'card:2')
            with patch.object(dc,'windows_volume',side_effect=[alias,system]):
                c=dc.validate_card('C:\\Mounts\\SD');self.assertEqual(c.path,WinPath(alias.guid));self.assertEqual(c.selection,WinPath('C:\\Mounts\\SD'))
            with patch.object(dc,'windows_volume',return_value=system):
                with self.assertRaisesRegex(ValueError,'system volume'):dc.validate_card('C:\\')
            for v,msg in [(dc.WindowsVolume('E:\\','CARD',2,'SanDisk','exfat',2,False),'Filesystem'),(dc.WindowsVolume('E:\\','CARD',2,'SanDisk','fat32',2,True),'read-only')]:
                with patch.object(dc,'windows_volume',side_effect=[v,system]):
                    with self.assertRaisesRegex(ValueError,msg):dc.validate_card('E:\\')

    def test_windows_native_and_psutil_deduplicate(self):
        card=dc.Card(Path('E:/'),'device','fat32','serial',USAGE.total,USAGE.free,False)
        with patch.object(dc.os,'name','nt'),patch.object(dc,'mounted_volumes',return_value=([dc.Mount('e:\\','disk','FAT32')],[])),patch.object(dc,'windows_drives',return_value=['E:\\']),patch.object(dc,'validate_card',return_value=card) as validate:
            self.assertEqual(dc.discover()[0],[card]);validate.assert_called_once()

    @unittest.skipIf(os.name=='nt','POSIX mount fixture')
    def test_custom_mount_manual_validation_and_diagnostics(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp).resolve()/'My card';p.mkdir();(p/'child').mkdir()
            mount=dc.Mount(str(p),'/dev/sdz1','vfat','rw')
            with patch.object(dc,'mounted_volumes',return_value=([mount],[])),patch.object(dc.shutil,'disk_usage',return_value=USAGE):
                c=dc.validate_card(p);self.assertEqual(c.path,p);self.assertEqual(dc.cards(),[c]);self.assertEqual(dc.revalidate(c),c)
                with self.assertRaisesRegex(ValueError,'exact mounted'):dc.validate_card(p/'child')
                with patch.object(dc,'mounted_volumes',return_value=([dc.Mount(str(p),'/dev/sdz1','exfat','rw')],[])):
                    found,rejected,_=dc.discover();self.assertFalse(found);self.assertIn('exfat',rejected[0][1])
                with patch.object(dc,'mounted_volumes',return_value=([dc.Mount(str(p),'/dev/sdz1','vfat','ro')],[])):
                    with self.assertRaisesRegex(ValueError,'read-only'):dc.validate_card(p)
                with patch.object(dc,'mounted_volumes',return_value=([dc.Mount(str(p),'/dev/sdz1','vfat','rw','/child')],[])):
                    with self.assertRaisesRegex(ValueError,'bind'):dc.validate_card(p)

    @unittest.skipUnless(sys.platform.startswith('linux'),'Linux mount table fixture')
    def test_linux_mountinfo_decodes_spaces_and_bind_root(self):
        sample='36 25 8:1 / /custom/My\\040card rw,nosuid - vfat /dev/sdb1 rw\n37 25 8:1 /sub /custom/bind rw - vfat /dev/sdb1 rw\n'
        with patch.object(Path,'read_text',return_value=sample):mounts=dc.linux_mounts()
        self.assertEqual(mounts[0].mountpoint,'/custom/My card');self.assertEqual(mounts[1].root,'/sub')
        with patch.object(dc,'partitions',side_effect=OSError('enumeration failed')),patch.object(dc,'linux_mounts',return_value=mounts):
            self.assertEqual(dc.mounted_volumes()[0],mounts)

    @unittest.skipIf(os.name=='nt','POSIX fixture')
    def test_macos_manual_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp).resolve();m=dc.Mount(str(p),'/dev/disk9s1','msdos','rw')
            with patch.object(dc.sys,'platform','darwin'),patch.object(dc,'mac_mount',return_value=m),patch.object(dc.shutil,'disk_usage',return_value=USAGE):
                self.assertEqual(dc.validate_card(p,[]).filesystem,'msdos')

    def test_manual_selection_and_revalidation_without_discovery(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp).resolve();card=dc.Card(p,'disk','fat32','one',USAGE.total,USAGE.free,False,selection=p)
            with patch.object(dc,'discover',return_value=([],[(str(p),'not listed')],[])),patch.object(dc,'validate_card',return_value=card) as validate,patch('builtins.input',side_effect=['d','p','"'+str(p)+'"']),contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(dc.choose(),card);self.assertEqual(dc.revalidate(card),card)
                self.assertIn('not listed',out.getvalue());self.assertEqual(validate.call_count,2)
            with patch.object(dc,'validate_card',return_value=dc.Card(p,'disk','fat32','two',USAGE.total,USAGE.free,False)):
                with self.assertRaisesRegex(ValueError,'same mounted volume'):dc.revalidate(card)

    def test_export_and_local_update_distinct(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp).resolve()/'empty folder';p.mkdir()
            with patch.object(dc,'discover',return_value=([],[],[])),patch('builtins.input',side_effect=['s',str(p)]),contextlib.redirect_stdout(io.StringIO()):
                folder=dc.choose();self.assertIsInstance(folder,dc.Folder);self.assertEqual(dc.revalidate_folder(folder).identity,folder.identity)
            (p/'clio843').mkdir();(p/'ttn').touch()
            with self.assertRaisesRegex(ValueError,'empty folder'):dc.revalidate_folder(folder)
            with patch.object(dc,'discover',return_value=([],[],[])),patch('builtins.input',side_effect=['s',str(p)]),contextlib.redirect_stdout(io.StringIO()):
                self.assertTrue(dc.choose(update=True).update)
            with self.assertRaises(ValueError):dc.validate_folder(Path(p.anchor))

    def test_card_capacity_and_filesystem_policy(self):
        for fs,total,read_only in [('exfat',USAGE.total,False),('ntfs',USAGE.total,False),('fat32',64_000_000_000,False),('fat32',USAGE.total,True)]:
            with self.assertRaises(ValueError):dc.require_compatible(fs,shutil._ntuple_diskusage(total,0,total),read_only)
        dc.require_compatible('fat32',USAGE)

class InstallerTests(unittest.TestCase):
    def test_completed_resume_without_pbf_or_rebuild(self):
        with tempfile.TemporaryDirectory() as tmp:
            data=Path(tmp);paths=[data/'missing.osm.pbf'];output=di.workspace(data,paths,True)/'output';output.mkdir(parents=True);(output/'build.json').touch()
            (data/'last-build.json').write_text(json.dumps({'version':di.version(),'paths':list(map(str,paths)),'guidance':True}))
            self.assertEqual(di.load_session(data),(paths,True,di.version()))
            with patch.dict(sys.modules,{'install_nav':types.SimpleNamespace(validate_bundle=Mock())}),patch.object(di,'build') as build:
                self.assertEqual(di.resume_output(data,paths,True),output);build.assert_not_called()
            with patch.dict(sys.modules,{'install_nav':types.SimpleNamespace(validate_bundle=Mock(side_effect=ValueError('checksum')))}),patch.object(di,'build') as build:
                with self.assertRaisesRegex(ValueError,'sources are missing'):di.resume_output(data,paths,True)
                build.assert_not_called()

    def test_resume_compatible_prior_release(self):
        with tempfile.TemporaryDirectory() as tmp:
            data=Path(tmp);paths=[data/'deleted.osm.pbf'];previous='4.4.0'
            output=di.workspace(data,paths,False,previous)/'output';output.mkdir(parents=True);(output/'build.json').touch()
            (data/'last-build.json').write_text(json.dumps({'version':previous,'paths':list(map(str,paths)),'guidance':False}))
            self.assertEqual(di.load_session(data),(paths,False,previous))
            with patch.dict(sys.modules,{'install_nav':types.SimpleNamespace(validate_bundle=Mock())}),patch.object(di,'build') as build:
                self.assertEqual(di.resume_output(data,paths,False,previous),output);build.assert_not_called()

    def test_reselect_after_card_removed(self):
        p=Path('first');old=dc.Card(p,'disk','fat32','one',USAGE.total,USAGE.free,False)
        new=dc.Card(Path('second'),'disk','fat32','two',USAGE.total,USAGE.free,False)
        with patch.object(di,'checked_target',side_effect=[ValueError('removed'),new]),patch.object(di,'choose',return_value=new):
            self.assertEqual(di.select_target(old),new)

    def test_preflight_before_build_and_cancel(self):
        with tempfile.TemporaryDirectory() as tmp,patch.object(di.sys.stdin,'isatty',return_value=True),patch.object(di,'doctor'),patch.object(di,'select_target',return_value=None),patch.object(di,'yes',return_value=False),patch.object(di,'choose_maps') as choose,patch.object(di,'build') as build:
            self.assertEqual(di.main(['--data-dir',tmp,'--action','1']),0);choose.assert_not_called();build.assert_not_called()

    def test_export_protected_workspace_and_cancel(self):
        with tempfile.TemporaryDirectory() as tmp:
            data=Path(tmp).resolve();out=data/'output';out.mkdir();folder=dc.validate_folder(out)
            with self.assertRaisesRegex(ValueError,'workspace'):di.checked_target(folder,(data,))
            p=data.parent/(data.name+'-export');p.mkdir()
            try:
                folder=dc.validate_folder(p);write=Mock();prepare=Mock()
                modules={'prepare_card':types.SimpleNamespace(prepare=prepare),'install_nav':types.SimpleNamespace(install=write),'update_card':types.SimpleNamespace(verify_release=Mock())}
                with patch.dict(sys.modules,modules),patch.object(di,'yes',return_value=False):di.install(data,out,folder)
                write.assert_not_called();self.assertFalse(list(p.iterdir()))
                def fake_write(output,path,stage):
                    (path/'ttn').write_text('fixture');backup=path/'backup';backup.mkdir();return backup
                write.side_effect=fake_write
                with patch.dict(sys.modules,modules),patch.object(di,'yes',return_value=True),patch.object(di,'user_data',return_value=data):di.install(data,out,folder)
                write.assert_called_once();self.assertTrue((p/'ttn').exists());self.assertFalse((p/'backup').exists())
            finally:shutil.rmtree(p)

if __name__=='__main__':unittest.main()
