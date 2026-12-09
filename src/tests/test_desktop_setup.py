"""Offline tests for local dependency provisioning and source package boundaries."""
import importlib.util
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import desktop_setup as setup
import desktop_entry as entry
from package_desktop import package


class SetupTests(unittest.TestCase):
    def test_dependency_approval_noninteractive_and_doctor(self):
        with patch.object(setup.sys.stdin,'isatty',return_value=False), patch('builtins.input') as prompt:
            with self.assertRaisesRegex(RuntimeError,'--setup'):setup.require_approval('install',False,True)
            with self.assertRaisesRegex(RuntimeError,'cancelled'):setup.require_approval('install',True,False)
            setup.require_approval('install',True,True)
            prompt.assert_not_called()

    def test_environment_scrubs_packaged_runtime_settings(self):
        with tempfile.TemporaryDirectory() as t, patch.dict(os.environ,{'PYTHONHOME':'wrong','PYTHONPATH':'wrong','CLIOPLAY_PACKAGED':'1','CLIOPLAY_NATIVE_DIR':'wrong','CONDA_PREFIX':'wrong'}):
            env=setup.clean_env(Path(t),True)
            self.assertNotIn('PYTHONHOME',env);self.assertNotIn('PYTHONPATH',env)
            self.assertNotIn('CLIOPLAY_PACKAGED',env);self.assertNotIn('CLIOPLAY_NATIVE_DIR',env)
            self.assertEqual(env['CONDA_PREFIX'],t)
            self.assertEqual(env['PYTHONUTF8'],'1')
            self.assertEqual(Path(env['PATH'].split(os.pathsep)[0]),Path(t) if os.name=='nt' else Path(t)/'bin')

    def test_update_reuses_python_without_map_toolchain(self):
        with tempfile.TemporaryDirectory() as t, patch.object(setup,'check_python',return_value=True) as check, patch.object(setup,'find_conda') as conda, patch.object(setup,'run') as run:
            python,env=setup.provision(Path(t),False)
            self.assertEqual(python,Path(sys.executable));self.assertFalse(check.call_args.args[2]);conda.assert_not_called();run.assert_not_called()
            self.assertFalse((Path(t)/'environments').exists())

    def test_system_mode_no_package_install(self):
        with tempfile.TemporaryDirectory() as t, patch.object(setup,'native_tools',return_value=(None,None,None)), patch.object(setup,'check_python',return_value=False), patch.object(setup,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'System mode'):setup.provision(Path(t),True,mode='system',yes=True)
            run.assert_not_called()

    def test_managed_doctor_never_provisions(self):
        with tempfile.TemporaryDirectory() as t, patch.object(setup,'find_conda',return_value=Path(t)/'miniforge/bin/conda'),patch.object(setup,'native_tools',return_value=(None,None,'c++')),patch.object(setup,'check_python',return_value=False),patch.object(setup,'sdk_manifest_tool',return_value='mt'),patch.object(setup,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'--setup'):setup.provision(Path(t)/'deps',True,mode='managed',allow=False,yes=True)
            run.assert_not_called();self.assertFalse((Path(t)/'deps/environments').exists())

    def test_local_venv_reuse_marker_and_repair(self):
        if os.name=='nt':self.skipTest('POSIX native venv path')
        with tempfile.TemporaryDirectory() as t, patch.object(setup,'native_tools',return_value=('osmium','cabextract','c++')),patch.object(setup,'find_conda',return_value=None),patch.object(setup.sys,'version_info',(3,12,0,'final',0)),patch.object(setup.subprocess,'run',return_value=subprocess.CompletedProcess([],0)),patch.object(setup,'check_python',side_effect=lambda python,env,full:Path(python)!=Path(sys.executable)),patch.object(setup.venv,'EnvBuilder') as builder,patch.object(setup,'run') as run:
            builder.return_value.create.side_effect=lambda prefix:prefix.mkdir(parents=True,exist_ok=True)
            root=Path(t);python,env=setup.provision(root,True,yes=True)
            self.assertTrue((python.parent.parent/'clioplay-ready.json').is_file())
            self.assertEqual(run.call_count,2);self.assertEqual(env['CLIOPLAY_DEPENDENCIES_READY'],'1')
            self.assertEqual(setup.provision(root,True,allow=False)[0],python)
            self.assertEqual(run.call_count,2);builder.assert_called_once()

    def test_newer_bootstrap_python_requires_managed_fallback(self):
        if os.name=='nt':self.skipTest('POSIX native venv fallback')
        with tempfile.TemporaryDirectory() as t, patch.object(setup,'native_tools',return_value=('osmium','cabextract','c++')),patch.object(setup,'find_conda',return_value=None),patch.object(setup.sys,'version_info',(3,14,0,'final',0)),patch.object(setup.subprocess,'run',return_value=subprocess.CompletedProcess([],0)),patch.object(setup,'check_python',return_value=False),patch.object(setup.venv,'EnvBuilder') as builder,patch.object(setup,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'Miniforge/Conda not found'):
                setup.provision(Path(t),True,yes=True)
            builder.assert_not_called();run.assert_not_called()

    def test_direct_update_does_not_provision(self):
        with tempfile.TemporaryDirectory() as t, patch.object(setup,'provision') as provision,patch.object(subprocess,'call',return_value=0) as call:
            self.assertEqual(entry.main(['--env-dir',t,'--data-dir',str(Path(t)/'data'),'--update','card with spaces','--dry-run']),0)
            provision.assert_not_called();self.assertEqual(call.call_args.args[0][-3:],['--update','card with spaces','--dry-run'])

    def test_package_only_manifest_and_permissions(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)/'repo';root.mkdir();(root/'src').mkdir();(root/'src/VERSION').write_text('4.4.0\n');(root/'Install.sh').write_text('#!/bin/bash\n');(root/'runtime').mkdir();(root/'runtime/never-ship').write_text('third party')
            files={n:hashlib.sha256((root/n).read_bytes()).hexdigest() for n in ('src/VERSION','Install.sh')}
            (root/'latest.json').write_text(json.dumps({'version':'4.4.0','files':files}))
            archive=package(root,Path(t)/'out')
            with zipfile.ZipFile(archive) as z:
                self.assertEqual(set(z.namelist()),{'ClioPlay-4.4.0/'+n for n in (*files,'latest.json')})
                self.assertTrue(z.getinfo('ClioPlay-4.4.0/Install.sh').external_attr>>16&0o111)
            files['runtime/never-ship']=hashlib.sha256(b'third party').hexdigest()
            (root/'latest.json').write_text(json.dumps({'version':'4.4.0','files':files}))
            with self.assertRaisesRegex(RuntimeError,'desktop-runtime'):package(root,Path(t)/'out')


if __name__=='__main__':unittest.main()
