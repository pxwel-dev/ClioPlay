#!/usr/bin/env python3
"""Build one portable ClioPlay publication ZIP, without third-party desktop runtimes."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import stat
import zipfile

ROOT=Path(__file__).resolve().parents[2]


def sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
    return h.hexdigest()


def package(root, output):
    root=Path(root).resolve();output=Path(output).resolve()
    if output.is_relative_to(root):raise ValueError('Write the release archive outside the source checkout')
    manifest=json.loads((root/'latest.json').read_text(encoding='utf-8'))
    version=(root/'src/VERSION').read_text(encoding='utf-8').strip()
    if manifest['version']!=version:raise RuntimeError('Refresh publication before packaging')
    name=f'ClioPlay-{version}';output.mkdir(parents=True,exist_ok=True)
    dest=output/(name+'.zip');tmp=dest.with_suffix('.zip.tmp')
    try:
        with zipfile.ZipFile(tmp,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6,allowZip64=True) as z:
            for rel,digest in sorted({**manifest['files'],'latest.json':sha(root/'latest.json')}.items()):
                p=PurePosixPath(rel)
                if p.is_absolute() or '..' in p.parts or '\\' in rel or p.parts[0] in ('runtime','desktop-tools','desktop-licenses'):
                    raise RuntimeError('Unsafe or desktop-runtime publication path: '+rel)
                path=root/rel
                if not path.resolve().is_relative_to(root) or path.is_symlink() or not path.is_file() or sha(path)!=digest:
                    raise RuntimeError('Publication checksum mismatch: '+rel)
                info=zipfile.ZipInfo.from_file(path,name+'/'+rel)
                info.create_system=3
                mode=0o755 if rel in ('Install.sh','Install.command') or path.stat().st_mode&0o111 else 0o644
                info.external_attr=(stat.S_IFREG|mode)<<16
                info.compress_type=zipfile.ZIP_DEFLATED
                with path.open('rb') as f, z.open(info,'w',force_zip64=True) as out:
                    import shutil
                    shutil.copyfileobj(f,out,1024*1024)
        if tmp.stat().st_size>=2*1024**3:raise RuntimeError('Archive exceeds GitHub release limit')
        tmp.replace(dest)
    finally:tmp.unlink(missing_ok=True)
    dest.with_suffix('.zip.sha256').write_text(f'{sha(dest)}  {dest.name}\n',encoding='utf-8')
    print('Packaged source publication:',dest)
    return dest


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--output',type=Path,required=True)
    package(ROOT,ap.parse_args().output)
