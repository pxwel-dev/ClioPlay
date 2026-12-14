"""Build an offline-signed, fixed-layout Bluetooth runtime bundle."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
FILES = ('clio040', 'clioa2dp', 'btstart.sh')


def difference(old, new):
    """Per 64-byte target block, predict the source alignment from 8-byte
    anchors. Subtraction preserves repeated relocation changes for DEFLATE."""
    anchors = {old[i:i+8]: i for i in range(0,len(old)-7,4)}
    shifts = bytearray()
    errors = bytearray()
    shift = 0
    for start in range(0,len(new),64):
        block = new[start:start+64]
        pos = start+shift
        if old[pos:pos+len(block)] != block:
            votes = {shift: 0}
            for j in range(len(block)-7):
                offset = anchors.get(block[j:j+8])
                if offset is not None:
                    candidate = offset-start-j
                    votes[candidate] = votes.get(candidate,0)+1
            shift = max(votes,key=votes.get)
            pos = start+shift
        if pos < 0 or pos+len(block)>len(old):
            shift, pos = 0, start
        shifts.extend(struct.pack('<i',shift))
        source = old[pos:pos+len(block)].ljust(len(block),b'\0')
        errors.extend((x-y)&255 for x,y in zip(block,source))
    return zlib.compress(shifts+errors,9,wbits=-15)


def unpack_base(path, variant):
    """Only use the archived full bundle for this exact build flavour."""
    data = path.read_bytes()
    if data[:4]!=b'CPU1' or len(data)<152 or data[7]!=variant:
        raise ValueError('Expected a matching full base bundle')
    packed,*sizes = struct.unpack_from('<4I',data,8)
    if packed!=len(data)-152 or sum(sizes)>3145728 or hashlib.sha256(data[152:]).digest()!=data[24:56]:
        raise ValueError('Invalid base data')
    old = zlib.decompressobj(-15)
    raw = old.decompress(data[152:],3145729)
    if not old.eof or old.unused_data or len(raw)!=sum(sizes) or hashlib.sha256(raw).digest()!=data[56:88]:
        raise ValueError('Invalid base runtime')
    return '.'.join(map(str,data[4:7])), raw


def build(version, variant, files, key, base=None):
    parts = tuple(map(int, version.split('.')))
    if len(parts) != 3 or any(not 0 <= x <= 255 for x in parts):
        raise ValueError('Expected three byte version')
    public = subprocess.check_output(['openssl','pkey','-in',key,'-pubout','-outform','DER'])
    pinned = bytes(int(x,16) for x in re.findall(r'0x(..)', (ROOT/'clio843/src/update/public.inc').read_text()))
    if public[-32:] != pinned:
        raise ValueError('Wrong signing key')
    payload = b''.join(files)
    if not all(files) or len(payload) > 3145728:
        raise ValueError('Runtime exceeds RAM budget or is incomplete')
    magic = b'CPU1' if base is None else b'CPD1'
    compressed = (zlib.compress(payload,9,wbits=-15) if base is None else
                  hashlib.sha256(base).digest()+difference(base,payload))
    header = struct.pack('<4s4B4I', magic, *parts, variant, len(compressed), *map(len, files))
    header += hashlib.sha256(compressed).digest() + hashlib.sha256(payload).digest()
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp)/'header'
        path.write_bytes(header)
        signature = subprocess.check_output(['openssl','pkeyutl','-sign','-rawin','-inkey',key,'-in',path])
    result = header + signature + compressed
    if len(signature) != 64 or len(result) > 1572864:
        raise ValueError('Invalid signature size or oversized bundle')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--key', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--base', type=Path, action='append', default=[],
                        help='Archived full .cpupd from a previous version, repeatable')
    args = parser.parse_args()
    version = (ROOT/'VERSION').read_text().strip()
    files = []
    for name in FILES[:2]:
        report = json.loads((ROOT/f'build/{name}.build.json').read_text())
        data = (ROOT/'clio843'/name).read_bytes()
        if report['version'] != version or report['sha256'] != hashlib.sha256(data).hexdigest():
            raise ValueError('Rebuild ARM programs first')
        if not files:
            variant = int('-DMAP_ANTIALIAS=0' in report['compile_flags'])
        files.append(data)
    files.append((ROOT/'card-template/clio843/btstart.sh').read_bytes())
    bundle = build(version, variant, files, args.key)
    def publish(blob, suffix=''):
        name = f'clioplay-{version}-{variant}{suffix}.cpupd'
        (args.out/name).write_bytes(blob)
        return {'size':len(blob),'sha256':hashlib.sha256(blob).hexdigest()}

    entry = publish(bundle)
    for path in args.base:
        previous, raw = unpack_base(path,variant)
        if tuple(map(int,previous.split('.'))) >= tuple(map(int,version.split('.'))):
            raise ValueError('Base release must precede target')
        delta = build(version,variant,files,args.key,raw)
        if len(delta)<len(bundle):
            info = publish(delta, f'-from-{previous}')
            info['baseHash'] = hashlib.sha256(raw).hexdigest()
            entry.setdefault('deltas',{})[previous] = info
    print(json.dumps({str(variant):entry}))
