#!/usr/bin/env python3
"""Entry point for native distributions after environment activation."""
import os
from pathlib import Path
import runpy
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[2]

def main():
    runtime=ROOT/'runtime'; marker=runtime/'.clioplay-relocated'
    expected=str(runtime.resolve())
    if runtime.is_dir():
        sys.path.insert(0,str(Path(__file__).resolve().parent))
        from desktop_installer import exclusive
        with exclusive(ROOT/'.runtime-relocation.lock'):
            if marker.exists():
                if marker.read_text(encoding='utf-8')!=expected:
                    raise SystemExit('The packaged runtime was moved after first launch. Re-extract the original archive to this location.')
            else:
                script=runtime/('Scripts/conda-unpack-script.py' if os.name=='nt' else 'bin/conda-unpack')
                if not script.exists():
                    alt=runtime/'Scripts/conda-unpack.exe'
                    if not alt.exists():raise SystemExit('Runtime archive is incomplete. Re-extract it.')
                    command=[str(alt)]
                else:command=[sys.executable,str(script)]
                subprocess.run(command,check=True)
                marker.write_text(expected,encoding='utf-8')
        # Conda-forge installs 7-Zip into runtime/bin on Windows,
        # which is not included in the standard Windows activation PATH.
        if os.name == 'nt':
            os.environ['PATH'] = (
                str(runtime / 'bin') + os.pathsep
                + os.environ.get('PATH', '')
            )
        os.environ['CLIOPLAY_PACKAGED']='1'
        os.environ['CLIOPLAY_NATIVE_DIR']=str(ROOT/'desktop-tools')
        os.environ['PYTHONNOUSERSITE']='1'
        os.environ.pop('PYTHONPATH',None)
    os.environ.setdefault('CLIOPLAY_PIPELINE','1')
    os.environ.setdefault('PYTHONUTF8','1')
    args=sys.argv[1:]
    # Maintain the published command-line automation/update interface unchanged.
    legacy={'--pbf','--update','--dry-run','--speed-import','--guidance'}
    if any(arg.split('=',1)[0] in legacy for arg in args):
        target=ROOT/'src/install.py'
    else:target=ROOT/'src/tools/desktop_installer.py'
    sys.path.insert(0,str(target.parent))
    runpy.run_path(str(target),run_name='__main__')

if __name__=='__main__':main()
