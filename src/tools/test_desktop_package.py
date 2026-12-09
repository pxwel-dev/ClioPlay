#!/usr/bin/env python3
"""Exercise the shared ZIP on each OS via the actual launcher and local provisioning."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile


def main():
    assets=Path(sys.argv[1]).resolve();target=sys.argv[2];reports=Path(sys.argv[3]).resolve()
    archives=list(assets.glob('ClioPlay-*.zip'))
    if len(archives)!=1:raise RuntimeError('Expected one shared source ZIP')
    archive=archives[0]
    expected=archive.with_suffix('.zip.sha256').read_text(encoding='utf-8').split()[0]
    with archive.open('rb') as source:
        if hashlib.file_digest(source,'sha256').hexdigest()!=expected:raise RuntimeError('Archive checksum mismatch')
    # Keep the provider environment path separate from the Unicode release/work paths.
    # Conda installers may impose restrictions on their own prefix names.
    with tempfile.TemporaryDirectory(prefix='cp-local-deps-') as deps, tempfile.TemporaryDirectory(prefix='ClioPlay relocation Łódź ') as d:
        dest=Path(d)
        if os.name=='nt':
            with zipfile.ZipFile(archive) as z:z.extractall(dest)
        else:
            subprocess.run(['unzip','-q',str(archive),'-d',str(dest)],check=True)
        root=dest/archive.stem
        if not root.is_dir() or any((root/name).exists() for name in ('runtime','desktop-tools','desktop-licenses')):raise RuntimeError('Unexpected source archive layout')
        env=os.environ.copy();env.pop('PYTHONPATH',None);env.pop('PYTHONHOME',None)
        env['CLIOPLAY_ENV_DIR']=deps
        env['CLIOPLAY_PYTHON']=sys.executable
        env['PYTHONUTF8']='1'
        # Use the actual direct executable on Unix and cmd.exe on Windows.
        command=['cmd.exe','/d','/c','Install.cmd'] if os.name=='nt' else [str(root/'Install.sh')]
        def execute(flags, expected_code=0, launcher=None):
            result=subprocess.run([*(launcher or command),*flags],cwd=root,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace',check=False)
            print(result.stdout,flush=True)
            if result.returncode!=expected_code:raise RuntimeError(f'Unexpected installer status: {result.returncode} expected {expected_code}')
            return result.stdout
        # Doctor must not create dependencies without consent; the empty prefix
        # deliberately has no ready marker even if ambient CI has Python modules.
        execute(['--managed','--doctor'],expected_code=1)
        if list(Path(deps).glob('environments/*/*/clioplay-ready.json')):raise RuntimeError('Doctor installed dependencies')
        execute(['--managed','--setup','--yes'])
        ready=list(Path(deps).glob('environments/maps/*/clioplay-ready.json'))
        if len(ready)!=1:raise RuntimeError('Expected one ready dependency environment')
        marker=ready[0];stamp=marker.stat().st_mtime_ns
        results=[]
        for _ in range(2):
            output=execute(['--managed','--self-test'])
            results.append(dict(re.findall(r'^(CPR2_SHA256|QAD7_SHA256)=([0-9a-f]{64})$',output,re.M)))
        if len(results[0])!=2 or results[0]!=results[1]:raise RuntimeError('Native parity fixture mismatch')
        if marker.stat().st_mtime_ns!=stamp:raise RuntimeError('Ready environment was unnecessarily rebuilt')
        if sys.platform=='darwin':execute(['--managed','--doctor'],launcher=[str(root/'Install.command')])
        reports.mkdir(parents=True,exist_ok=True)
        (reports/'native-smoke.json').write_text(json.dumps({'target':target,**results[0]},indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':main()
