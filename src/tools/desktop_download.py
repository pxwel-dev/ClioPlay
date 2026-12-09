"""Geofabrik catalogue and resumable, atomically published downloads."""
import hashlib
import json
import os
import re
import shutil
import urllib.request
import urllib.error
from urllib.parse import urlsplit
from pathlib import Path

INDEX = 'https://download.geofabrik.de/index-v1.json'
HOST = 'download.geofabrik.de'
CHUNK = 1024 * 1024


def trusted(url):
    u = urlsplit(url)
    if (u.scheme != 'https' or u.hostname != HOST or u.port not in (None,443)
            or u.username or u.password or u.query or u.fragment):
        raise ValueError('Untrusted Geofabrik URL')
    return url


class SafeRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return super().redirect_request(req, fp, code, msg, headers, trusted(newurl))


def request(url, headers=None, method=None):
    return urllib.request.build_opener(SafeRedirect()).open(
        urllib.request.Request(trusted(url), headers={'User-Agent':'ClioPlay/4.4',
            'Accept-Encoding':'identity', **(headers or {})}, method=method), timeout=60)


def catalog():
    with request(INDEX) as response:
        data = json.load(response)
    result = []
    for f in data['features']:
        p = f['properties']; url = p.get('urls', {}).get('pbf')
        if url and url.endswith('.osm.pbf'):
            result.append((str(p['id']), str(p['name']), trusted(url)))
    return sorted(result)


def digest(path, algorithm='sha256'):
    h = hashlib.new(algorithm)
    with Path(path).open('rb') as f:
        for chunk in iter(lambda:f.read(CHUNK), b''):
            h.update(chunk)
    return h.hexdigest()


def md5_from_provider(url):
    with request(url+'.md5') as f:
        text = f.read(1024).decode('ascii')
    m = re.match(r'^([0-9a-fA-F]{32})(?:\s|$)', text)
    if not m:
        raise ValueError('Invalid Geofabrik MD5 sidecar')
    return m.group(1).lower()


def atomic_json(path, data):
    tmp = path.with_name(path.name+'.new')
    with tmp.open('w', encoding='utf-8') as f:
        json.dump(data,f,indent=2);f.write('\n');f.flush();os.fsync(f.fileno())
    os.replace(tmp,path)


def download(url, directory, progress=None):
    """Use an MD5 from HTTPS for transfer integrity, not authenticity.

    Resume only if a strong HTTP validator matches; publish only after verification.
    A provider snapshot changing mid-transfer causes a safe retry, never mixed data.
    """
    url=trusted(url); directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    expected=md5_from_provider(url)
    filename=Path(urlsplit(url).path).name
    # A content-addressed name pins the exact downloaded snapshot for future resumes.
    target=directory/(expected+'-'+filename)
    if target.is_file() and digest(target,'md5')==expected:
        return target
    part=target.with_suffix('.pbf.part');meta=part.with_suffix('.json')
    saved={}
    try:saved=json.loads(meta.read_text(encoding='utf-8'))
    except (OSError,ValueError):pass
    validator=saved.get('etag'); offset=part.stat().st_size if part.is_file() else 0
    if not (saved.get('url')==url and saved.get('md5')==expected and isinstance(validator,str)
            and validator.startswith('"') and validator.endswith('"')):
        offset=0
    headers={'Range':f'bytes={offset}-','If-Range':validator} if offset else {}
    try:response=request(url,headers)
    except urllib.error.HTTPError as e:
        if offset and e.code==416:
            if digest(part,'md5')==expected:
                os.replace(part,target);meta.unlink(missing_ok=True);return target
            part.unlink(missing_ok=True);meta.unlink(missing_ok=True)
            response=request(url);offset=0
        else:raise
    with response as f:
        status=f.status;etag=f.headers.get('ETag','')
        if status==206:
            m=re.fullmatch(r'bytes (\d+)-(\d+)/(\d+)',f.headers.get('Content-Range',''))
            if not offset or not m or int(m[1])!=offset or etag!=validator:
                part.unlink(missing_ok=True);meta.unlink(missing_ok=True)
                raise ValueError('Download range changed; retry')
            total=int(m[3]);mode='ab'
            if int(m[2])+1!=total:raise ValueError('Incomplete server range')
        elif status==200:
            offset=0;mode='wb';total=int(f.headers.get('Content-Length','0'))
            # Truncate before updating validator so interruption cannot relabel stale data.
            part.unlink(missing_ok=True)
        else:raise ValueError(f'Unexpected download HTTP status {status}')
        if total and shutil.disk_usage(directory).free < total-offset:
            raise OSError('Not enough disk space for the remaining map download')
        atomic_json(meta,{'url':url,'md5':expected,'etag':etag})
        written=offset
        with part.open(mode) as out:
            for chunk in iter(lambda:f.read(CHUNK),b''):
                out.write(chunk);written+=len(chunk)
                if progress:progress(written,total)
            out.flush();os.fsync(out.fileno())
        if total and written!=total:raise IOError('Incomplete download; run again to resume')
    if digest(part,'md5')!=expected:
        part.unlink(missing_ok=True);meta.unlink(missing_ok=True)
        raise ValueError('Map checksum mismatch (provider may have updated); retry')
    os.replace(part,target);meta.unlink(missing_ok=True)
    return target
