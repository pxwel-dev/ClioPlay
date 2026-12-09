"""Read-only target discovery. Never format, mount, or write a selected volume."""
import os
import ntpath
import plistlib
import re
import shutil
import subprocess
import sys
from pathlib import Path
from dataclasses import dataclass

from desktop_resources import read_path

FAT={'fat','fat32','vfat','msdos','msdosfs'}
MOUNT_PREFIXES=('/Volumes/','/media/','/run/media/','/mnt/')

@dataclass(frozen=True)
class Card:
    path: Path
    device: str
    filesystem: str
    identity: str
    total: int
    free: int
    existing: bool
    label: str=''
    selection: Path | None=None

@dataclass(frozen=True)
class Folder:
    path: Path
    identity: tuple
    free: int
    update: bool=False

@dataclass(frozen=True)
class Mount:
    mountpoint: str
    device: str
    fstype: str
    opts: str=''
    root: str='/'

@dataclass(frozen=True)
class WindowsVolume:
    root: str
    guid: str
    serial: int
    label: str
    filesystem: str
    drive_type: int
    read_only: bool


def windows_path(raw):
    """Normalise a drive letter without accidentally selecting its current directory."""
    raw=raw.strip()
    if len(raw)>=2 and raw[0]==raw[-1] and raw[0] in ('"',"'"):raw=raw[1:-1]
    if re.fullmatch(r'[A-Za-z]:?',raw):return raw[0].upper()+':\\'
    return raw


def windows_key(path):
    return ntpath.normcase(ntpath.normpath(str(path)))


def drive_roots(mask):
    return [f'{chr(65+i)}:\\' for i in range(26) if mask & (1<<i)]


def windows_drives():
    import ctypes
    from ctypes import wintypes
    k=ctypes.WinDLL('kernel32',use_last_error=True)
    k.GetLogicalDrives.argtypes=[];k.GetLogicalDrives.restype=wintypes.DWORD
    mask=k.GetLogicalDrives()
    if not mask:raise OSError(ctypes.get_last_error(),'GetLogicalDrives failed')
    return drive_roots(mask)


def windows_volume(path):
    """Ask Windows about the actual mounted volume, not the psutil filesystem hint."""
    import ctypes
    from ctypes import wintypes
    k=ctypes.WinDLL('kernel32',use_last_error=True)
    k.GetVolumePathNameW.argtypes=[wintypes.LPCWSTR,wintypes.LPWSTR,wintypes.DWORD]
    k.GetVolumePathNameW.restype=wintypes.BOOL
    k.GetDriveTypeW.argtypes=[wintypes.LPCWSTR];k.GetDriveTypeW.restype=wintypes.UINT
    k.GetVolumeInformationW.argtypes=[wintypes.LPCWSTR,wintypes.LPWSTR,wintypes.DWORD,
        ctypes.POINTER(wintypes.DWORD),ctypes.POINTER(wintypes.DWORD),ctypes.POINTER(wintypes.DWORD),
        wintypes.LPWSTR,wintypes.DWORD]
    k.GetVolumeInformationW.restype=wintypes.BOOL
    k.GetVolumeNameForVolumeMountPointW.argtypes=[wintypes.LPCWSTR,wintypes.LPWSTR,wintypes.DWORD]
    k.GetVolumeNameForVolumeMountPointW.restype=wintypes.BOOL
    # Avoid a blocking Windows critical-error dialog for empty reader slots.
    k.SetThreadErrorMode.argtypes=[wintypes.DWORD,ctypes.POINTER(wintypes.DWORD)]
    k.SetThreadErrorMode.restype=wintypes.BOOL
    old=wintypes.DWORD();changed=k.SetThreadErrorMode(1,ctypes.byref(old))
    try:
        root=ctypes.create_unicode_buffer(32768)
        if not k.GetVolumePathNameW(str(path).rstrip('\\')+'\\',root,len(root)):
            raise OSError(ctypes.get_last_error(),'Cannot locate mounted volume')
        mount=root.value.rstrip('\\')+'\\'
        if windows_key(mount)!=windows_key(path):
            raise ValueError('Select the volume root, not a directory inside it (root: '+mount+')')
        kind=k.GetDriveTypeW(mount)
        if kind not in (2,3):raise ValueError('Not a local removable or fixed disk (Windows drive type '+str(kind)+')')
        label=ctypes.create_unicode_buffer(261);fs=ctypes.create_unicode_buffer(261)
        serial=wintypes.DWORD();maxlen=wintypes.DWORD();flags=wintypes.DWORD()
        if not k.GetVolumeInformationW(mount,label,len(label),ctypes.byref(serial),
                ctypes.byref(maxlen),ctypes.byref(flags),fs,len(fs)):
            raise OSError(ctypes.get_last_error(),'Cannot identify volume (is a card inserted and unlocked?)')
        guid=ctypes.create_unicode_buffer(261)
        if not k.GetVolumeNameForVolumeMountPointW(mount,guid,len(guid)):
            # A stable volume name is important for mounted folders and identity checks.
            guid.value=''
        return WindowsVolume(mount,guid.value,serial.value,label.value,fs.value.lower(),kind,bool(flags.value&0x80000))
    finally:
        if changed:k.SetThreadErrorMode(old.value,None)


def partitions():
    import psutil
    return psutil.disk_partitions(all=True)


def linux_mounts():
    """Linux mount table fallback, including custom mount paths and escaped spaces."""
    def unescape(s):return re.sub(r'\\([0-7]{3})',lambda m:chr(int(m.group(1),8)),s)
    result=[]
    for line in Path('/proc/self/mountinfo').read_text(encoding='utf-8',errors='surrogateescape').splitlines():
        left,sep,right=line.partition(' - ')
        a,b=left.split(),right.split()
        if sep and len(a)>=6 and len(b)>=3:
            result.append(Mount(unescape(a[4]),unescape(b[1]),b[0],a[5]+','+b[2],unescape(a[3])))
    return result


def mounted_volumes():
    """Combine the general enumeration with native Linux evidence when available."""
    result={};errors=[]
    try:
        for p in partitions():result[p.mountpoint]=Mount(p.mountpoint,p.device,p.fstype,p.opts)
    except (OSError,RuntimeError,ImportError) as e:errors.append('psutil: '+str(e))
    if sys.platform.startswith('linux'):
        try:
            for p in linux_mounts():result[p.mountpoint]=p
        except OSError as e:errors.append('Linux mount table: '+str(e))
    return list(result.values()),errors


def mac_mount(path):
    """Fallback for a mounted macOS volume omitted by psutil (no mount operation)."""
    try:
        data=plistlib.loads(subprocess.check_output(['diskutil','info','-plist',str(path)],stderr=subprocess.DEVNULL,timeout=8))
    except (OSError,ValueError,subprocess.SubprocessError,plistlib.InvalidFileException):return None
    if data.get('MountPoint')!=str(path) or not data.get('DeviceNode'):return None
    fs=str(data.get('FilesystemType','')).lower()
    opts='ro' if data.get('ReadOnlyVolume') or data.get('ReadOnlyMedia') else 'rw'
    return Mount(str(path),data['DeviceNode'],fs,opts)


def require_compatible(fs,usage,read_only=False):
    if fs not in FAT:
        raise ValueError(f'Filesystem {fs or "unknown"} is not supported; use FAT32 (not exFAT/NTFS). No formatting performed.')
    if read_only:raise ValueError('Volume is read-only; check the card lock and OS mount permissions.')
    if not 1_000_000_000<=usage.total<=34_500_000_000:
        raise ValueError(f'Capacity {usage.total/1e9:.1f} GB is outside the supported card range (2–32 GB SDHC recommended).')


def validate_card(path,mounts=None):
    """Validate even an unlisted manual path. Only a real compatible volume root qualifies."""
    p=Path(path).expanduser().absolute()
    if not p.is_dir() or p.is_symlink():raise ValueError('Path is not a mounted directory (or is a symbolic link).')
    if os.name=='nt':
        if str(p).startswith('\\\\') and not str(p).startswith('\\\\?\\Volume{'):
            raise ValueError('Network and redirected paths are not card targets.')
        v=windows_volume(p)
        system=Path(os.environ.get('SystemDrive','C:')+'\\')
        if windows_key(v.root)==windows_key(system):raise ValueError('Windows system volume is not a card target.')
        # Refuse aliases of the system volume too; querying it is read-only.
        sv=windows_volume(system)
        if (v.guid and sv.guid and windows_key(v.guid)==windows_key(sv.guid)) or ((not v.guid or not sv.guid) and v.serial==sv.serial):
            raise ValueError('Windows system volume is not a card target.')
        target=p
        if not v.guid and p.resolve(strict=True)!=p:
            raise ValueError('Cannot verify a redirected drive; select the actual card root.')
        if not re.fullmatch(r'[A-Za-z]:\\',v.root):
            # An actual Windows volume mount point is a reparse point. Use its
            # verified volume root rather than passing a junction to the writer.
            if not v.guid:raise ValueError('Cannot identify this mounted volume; assign it a drive letter and retry.')
            target=Path(v.guid)
        if not target.is_dir() or target.is_symlink() or getattr(target,'is_junction',lambda:False)():
            raise ValueError('Cannot access the real volume root; assign the card a drive letter and retry.')
        usage=shutil.disk_usage(target);require_compatible(v.filesystem,usage,v.read_only)
        identity=f'{windows_key(v.guid or v.root)}:{v.serial}'
        return Card(target,v.guid or v.root,v.filesystem,identity,usage.total,usage.free,(target/'clio843').is_dir(),v.label,p)
    if getattr(p,'is_junction',lambda:False)():raise ValueError('Redirected path is not a card target.')
    resolved=p.resolve(strict=True)
    if resolved==Path(resolved.anchor):raise ValueError('System root is not a card target.')
    if mounts is None:mounts,_=mounted_volumes()
    matches=[m for m in mounts if Path(m.mountpoint)==resolved]
    if not matches and sys.platform=='darwin':
        m=mac_mount(resolved)
        if m:matches=[m]
    if not matches:raise ValueError('Select the exact mounted-volume root, not a folder inside it.')
    m=matches[-1]
    if m.root!='/' or not m.device.startswith('/dev/'):
        raise ValueError('Not a local whole mounted filesystem (bind/network mounts are not card targets).')
    usage=shutil.disk_usage(resolved)
    require_compatible(m.fstype.lower(),usage,'ro' in m.opts.split(','))
    identity=f'{resolved.stat().st_dev}:{m.device}'
    return Card(resolved,m.device,m.fstype.lower(),identity,usage.total,usage.free,(resolved/'clio843').is_dir(),resolved.name,p)


def discover():
    """Return compatible cards and reasons for rejected candidate volumes."""
    mounts,errors=mounted_volumes();paths=[]
    if os.name=='nt':
        try:paths.extend(windows_drives())
        except OSError as e:errors.append('Windows drive enumeration: '+str(e))
        paths.extend(m.mountpoint for m in mounts)
    else:
        paths.extend(m.mountpoint for m in mounts if m.device.startswith('/dev/') or m.mountpoint.startswith(MOUNT_PREFIXES))
        if sys.platform=='darwin':
            try:paths.extend(str(p) for p in Path('/Volumes').iterdir())
            except OSError as e:errors.append('/Volumes: '+str(e))
    found=[];rejected=[];seen=set();identities=set()
    for raw in paths:
        key=windows_key(raw) if os.name=='nt' else raw
        if key in seen:continue
        seen.add(key)
        try:
            c=validate_card(raw,mounts)
            if c.identity not in identities:found.append(c);identities.add(c.identity)
        except (OSError,ValueError) as e:rejected.append((raw,str(e)))
    return sorted(found,key=lambda c:str(c.selection or c.path)),rejected,errors


def cards():return discover()[0]


def revalidate(card):
    try:current=validate_card(card.selection or card.path)
    except (OSError,ValueError) as e:raise ValueError('Selected card is no longer available: '+str(e)) from e
    if (current.path,current.identity,current.filesystem,current.total)!=(card.path,card.identity,card.filesystem,card.total):
        raise ValueError('Selected card is no longer the same mounted volume. Reinsert it and select again.')
    return current


def validate_folder(path,update=False):
    """Separate, explicit local-copy mode. Never treat an arbitrary folder as a card."""
    p=Path(path).expanduser().absolute()
    if not p.is_dir() or p.is_symlink() or getattr(p,'is_junction',lambda:False)():
        raise ValueError('Choose an existing ordinary folder, not a link. Create the folder first if needed.')
    if p.resolve(strict=True)!=p or p==Path(p.anchor) or os.path.ismount(p):
        raise ValueError('Choose a non-redirected subfolder, not a drive or mounted-volume root.')
    if os.name=='nt' and str(p).startswith('\\\\'):raise ValueError('Choose a local folder, not a network path.')
    if update:
        if not (p/'clio843').is_dir() or not (p/'ttn').is_file():raise ValueError('Select an existing local copy of a ClioPlay card.')
    elif any(p.iterdir()):raise ValueError('Choose an empty folder for a complete installation export.')
    st=p.stat()
    return Folder(p,(st.st_dev,st.st_ino),shutil.disk_usage(p).free,update)


def revalidate_folder(folder):
    current=validate_folder(folder.path,folder.update)
    if current.identity!=folder.identity:raise ValueError('Selected folder was replaced; select it again.')
    return current


def choose(update=False):
    while True:
        available,rejected,errors=discover()
        print('\nFAT32 card targets (2–32 GB SDHC recommended):')
        for i,c in enumerate(available,1):
            print(f' {i}. {c.selection or c.path}  {c.label or "(no label)"}  {c.total/1e9:.1f} GB, '
                  f'{c.free/1e9:.1f} GB free, '+('existing ClioPlay' if c.existing else 'no ClioPlay found'))
        if not available:print(' No suitable mounted FAT32 card found. Insert/mount the card in your OS, or enter its path.')
        if rejected or errors:print(f' {len(rejected)} excluded volume(s); D shows detection diagnostics.')
        print(' R. Rescan   P. Enter drive letter or path   D. Detection diagnostics')
        print(' S. Update a local card copy' if update else ' S. Save complete installation to a local folder')
        raw=input('Select number, R/P/D/S, Q or Enter to cancel: ').strip().lower()
        if raw in ('','q'):return None
        if raw=='r':continue
        if raw=='d':
            for path,reason in rejected:print(f' {path}: {reason}')
            for reason in errors:print(' Discovery: '+reason)
            if not rejected and not errors:print(' No rejected volumes or enumeration errors.')
            continue
        if raw=='p':
            try:
                value=input('Mounted SD-card root (drive letter or full path): ')
                if not value.strip():continue
                return validate_card(read_path(windows_path(value) if os.name=='nt' else value))
            except (OSError,ValueError) as e:print(' Cannot use card: '+str(e));continue
        if raw=='s':
            try:
                value=input('Existing local card-copy folder: ' if update else 'Existing empty export folder: ')
                if not value.strip():continue
                return validate_folder(read_path(value),update)
            except (OSError,ValueError) as e:print(' Cannot use folder: '+str(e));continue
        if raw.isdecimal() and 1<=int(raw)<=len(available):return available[int(raw)-1]
        print('Invalid selection.')
