"""Resolve release-built host binaries without compiling on the end user's PC."""
import hashlib
import json
import os
from pathlib import Path
from functools import lru_cache


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


@lru_cache(maxsize=8)
def _verified(directory,name,source):
    base=Path(directory).resolve();source=Path(source)
    manifest=json.loads((base/'manifest.json').read_text(encoding='utf-8'))
    entry=manifest['helpers'][name]
    expected=name+('.exe' if os.name=='nt' else '')
    if entry['file']!=expected:raise RuntimeError('Invalid native helper filename')
    binary=base/expected
    if binary.is_symlink() or not binary.is_file() or sha(binary)!=entry['sha256']:
        raise RuntimeError('Packaged native helper missing or corrupted: '+name)
    if sha(source)!=entry['source_sha256'] or sha(source.parent/'desktop_io.h')!=manifest['desktop_io_sha256']:
        raise RuntimeError('Packaged helper does not match builder source: '+name)
    return binary


def bundled_helper(name,source):
    directory=os.environ.get('CLIOPLAY_NATIVE_DIR')
    if not directory:
        if os.environ.get('CLIOPLAY_PACKAGED')=='1':raise RuntimeError('Packaged native tool directory is missing')
        return None
    return _verified(directory,name,str(Path(source).resolve()))
