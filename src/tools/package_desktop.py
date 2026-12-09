#!/usr/bin/env python3
"""Build a platform-specific desktop package from the verified tracked publication.
Run in CI with a fully populated conda environment and conda-pack available in PATH.
No proprietary files, workspace data or system compilers are shipped.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT=Path(__file__).resolve().parents[2]
HELPERS=ROOT/'src/navigation-builder/tools'


def run(*args,**kwargs):return subprocess.run(list(map(str,args)),check=True,**kwargs)


def sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
    return h.hexdigest()


def helper_manifest(directory):
    manifest={'desktop_io_sha256':sha(HELPERS/'desktop_io.h'),'helpers':{}}
    for name in ('ch_preprocess','build_qadj'):
        binary=directory/(name+('.exe' if os.name=='nt' else ''))
        manifest['helpers'][name]={'file':binary.name,'sha256':sha(binary),'source_sha256':sha(HELPERS/(name+'.cpp'))}
    (directory/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def copy_publication(stage):
    # Copy only entries in the verified publication manifest, not untracked files.
    manifest=json.loads((ROOT/'latest.json').read_text(encoding='utf-8'))
    if manifest['version']!=(ROOT/'src/VERSION').read_text().strip():raise RuntimeError('Refresh publication before packaging')
    for name,digest in manifest['files'].items():
        p=Path(name)
        if p.is_absolute() or '..' in p.parts or '\\' in name:raise RuntimeError('Unsafe publication path')
        src=ROOT/p
        if src.is_symlink() or not src.is_file() or sha(src)!=digest:raise RuntimeError('Publication hash mismatch: '+name)
        # Keep the complete manifest-linked publication (including documentation) so
        # all links and integrity checks remain valid in the desktop package.
        dst=stage/p;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
    shutil.copy2(ROOT/'latest.json',stage/'latest.json')


def enable_windows_utf8(runtime, work):
    """Enable Unicode narrow-path APIs in packaged Windows processes."""
    if os.name != 'nt':
        return

    import xml.etree.ElementTree as ET

    mt = shutil.which('mt.exe')
    if not mt:
        sdk = Path(os.environ['ProgramFiles(x86)']) / 'Windows Kits/10/bin'
        candidates = sorted(sdk.glob('*/x64/mt.exe'), reverse=True)
        if not candidates:
            raise RuntimeError('Windows SDK manifest tool not found')
        mt = str(candidates[0])

    ns1 = 'urn:schemas-microsoft-com:asm.v1'
    ns3 = 'urn:schemas-microsoft-com:asm.v3'
    ns19 = 'http://schemas.microsoft.com/SMI/2019/WindowsSettings'

    ET.register_namespace('', ns1)
    ET.register_namespace('asmv3', ns3)

    targets = [
        runtime / 'python.exe',
        runtime / 'Library/bin/osmium.exe',
    ]

    records = {}

    for exe in targets:
        if not exe.is_file():
            raise RuntimeError(f'Missing packaged executable: {exe}')

        original_hash = sha(exe)
        manifest = work / (exe.stem + '-original.manifest')
        modified = work / (exe.stem + '-utf8.manifest')

        run(mt, '-nologo',
            f'-inputresource:{exe};#1',
            f'-out:{manifest}')

        tree = ET.parse(manifest)
        root = tree.getroot()

        application = root.find(f'{{{ns3}}}application')
        if application is None:
            application = ET.SubElement(root, f'{{{ns3}}}application')

        settings = application.find(f'{{{ns3}}}windowsSettings')
        if settings is None:
            settings = ET.SubElement(
                application, f'{{{ns3}}}windowsSettings'
            )

        codepage = settings.find(f'{{{ns19}}}activeCodePage')
        if codepage is None:
            codepage = ET.SubElement(
                settings, f'{{{ns19}}}activeCodePage'
            )

        if codepage.text != 'UTF-8':
            codepage.text = 'UTF-8'
            tree.write(modified, encoding='utf-8', xml_declaration=True)

            run(mt, '-nologo',
                '-manifest', modified,
                f'-outputresource:{exe};#1')

        # Read back the embedded manifest to verify the modification.
        verified = work / (exe.stem + '-verified.manifest')

        run(mt, '-nologo',
            f'-inputresource:{exe};#1',
            f'-out:{verified}')

        actual = ET.parse(verified).find(
            f'.//{{{ns19}}}activeCodePage'
        )

        if actual is None or actual.text != 'UTF-8':
            raise RuntimeError(f'UTF-8 manifest verification failed: {exe}')

        records[exe.relative_to(runtime).as_posix()] = {
            'original_sha256': original_hash,
            'packaged_sha256': sha(exe),
            'activeCodePage': 'UTF-8',
        }

        print(f'Windows UTF-8 manifest verified: {exe.name}')

    (runtime / 'clioplay-windows-utf8.json').write_text(
        json.dumps(records, indent=2) + '\\n',
        encoding='utf-8'
    )


def pack(prefix,stage,work):
    runtime=stage/'runtime';runtime.mkdir()
    archive=work/('runtime.zip' if os.name=='nt' else 'runtime.tar.gz')
    run('conda-pack','-p',prefix,'-o',archive,'--n-threads','2')
    # We trust the environment assembled by this build job, not user archives.
    if os.name=='nt':
        with zipfile.ZipFile(archive) as z:z.extractall(runtime)
    else:
        with tarfile.open(archive) as t:t.extractall(runtime,filter='data')
    archive.unlink()
    enable_windows_utf8(runtime, work)
    tools=stage/'desktop-tools';tools.mkdir()
    run('cmake','-S',HELPERS,'-B',work/'native','-DCMAKE_BUILD_TYPE=Release')
    run('cmake','--build',work/'native','--config','Release','--parallel','2')
    run('cmake','--install',work/'native','--config','Release','--prefix',tools)
    helper_manifest(tools)
    # Provenance for the exact solved environment, including transitive packages.
    lock=stage/'desktop-environment.explicit.txt'
    with lock.open('w',encoding='utf-8') as out:run('conda','list','-p',prefix,'--explicit','--md5',stdout=out)
    py=prefix/('python.exe' if os.name=='nt' else 'bin/python')
    with (stage/'desktop-python-lock.txt').open('w',encoding='utf-8') as out:run(py,'-m','pip','freeze','--all',stdout=out)
    # Conda package metadata is retained in runtime/conda-meta. The publisher must
    # supply corresponding source/recipes for copyleft components before release.
    (stage/'DESKTOP-THIRD-PARTY.md').write_text((ROOT/'src/docs/desktop-distribution.md').read_text(encoding='utf-8'),encoding='utf-8')



def collect_licenses(prefix,stage):
    info=json.loads(subprocess.check_output(['conda','info','--json'],text=True))
    target=stage/'desktop-licenses'/'conda';target.mkdir(parents=True,exist_ok=True)
    records=[]
    for record in sorted((prefix/'conda-meta').glob('*.json')):
        data=json.loads(record.read_text(encoding='utf-8'))
        package=f"{data['name']}-{data['version']}-{data['build']}"
        found=False
        for cache in info.get('pkgs_dirs',[]):
            source=Path(cache)/package/'info/licenses'
            if source.is_dir():
                shutil.copytree(source,target/package,dirs_exist_ok=True);found=True;break
        records.append({'package':package,'license':data.get('license'),'license_files_copied':found})
    (stage/'desktop-licenses'/'conda-license-inventory.json').write_text(json.dumps(records,indent=2)+'\n',encoding='utf-8')

def archive_tree(stage,out):
    if out.suffix=='.zip':
        with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=5,allowZip64=True) as z:
            for p in sorted(stage.rglob('*')):
                if p.is_file():z.write(p,p.relative_to(stage.parent).as_posix())
    else:
        with tarfile.open(out,'w:gz',compresslevel=5) as t:t.add(stage,arcname=stage.name)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix',type=Path,required=True);parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--platform',required=True);a=parser.parse_args()
    version=(ROOT/'src/VERSION').read_text().strip();a.output.mkdir(parents=True,exist_ok=True)
    name=f'ClioPlay-{version}-{a.platform}'
    with tempfile.TemporaryDirectory(prefix='cp-package-') as tmp:
        work=Path(tmp);stage=work/name;stage.mkdir()
        copy_publication(stage);pack(a.prefix.resolve(),stage,work);collect_licenses(a.prefix.resolve(),stage)
        out=a.output/(name+('.zip' if os.name=='nt' else '.tar.gz'))
        archive_tree(stage,out)
        if out.stat().st_size >= 2*1024**3:raise RuntimeError('Desktop archive exceeds GitHub release asset limit; split/review package before publishing')
        (out.parent/(out.name+'.sha256')).write_text(f'{sha(out)}  {out.name}\n',encoding='utf-8')
    print('Packaged:',out)

if __name__=='__main__':main()
