#!/usr/bin/env python3
"""Test the actual package after relocation, not the build environment."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
import zipfile


def main():
    assets=Path(sys.argv[1]);target=sys.argv[2]
    archives=[p for p in assets.iterdir() if p.name.endswith(('.zip','.tar.gz'))]
    if len(archives)!=1:raise RuntimeError('Expected one desktop archive')
    with tempfile.TemporaryDirectory(prefix='ClioPlay relocation test Łódź ') as d:
        dest=Path(d)
        if archives[0].suffix=='.zip':
            with zipfile.ZipFile(archives[0]) as z:z.extractall(dest)
        else:
            with tarfile.open(archives[0]) as t:t.extractall(dest,filter='data')
        root=next(dest.iterdir())
        # Native environment only; avoid accidental use of CI's installed conda tools.
        env={k:v for k,v in os.environ.items() if not k.startswith(('CONDA_','_CONDA_','MAMBA_'))};env.pop('PYTHONPATH',None);env.pop('PYTHONHOME',None)
        if os.name=='nt':
            env['PATH']=str(Path(os.environ['SystemRoot'])/'System32')+os.pathsep+os.environ['SystemRoot']
            command=['cmd.exe','/d','/c','Install.cmd','--self-test']
        else:
            env['PATH']='/usr/bin:/bin:/usr/sbin:/sbin'
            command=['/bin/bash','Install.sh','--self-test']
        for i in range(2):
            run=subprocess.run(command,cwd=root,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                               text=True,encoding='utf-8',errors='replace',check=False)
            print(run.stdout)
            if run.returncode:raise RuntimeError(f'Package test failed: {run.returncode}')
            if i==0:result=dict(re.findall(r'^(CPR2_SHA256|QAD7_SHA256)=([0-9a-f]{64})$',run.stdout,re.M))
            else:assert result==dict(re.findall(r'^(CPR2_SHA256|QAD7_SHA256)=([0-9a-f]{64})$',run.stdout,re.M))
        assert len(result)==2,result
        (assets/'native-smoke.json').write_text(json.dumps({'target':target,**result},indent=2)+'\n')

if __name__=='__main__':main()
