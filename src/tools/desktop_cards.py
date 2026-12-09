"""Read-only mounted-volume discovery; explicit confirmation precedes card writes."""
import os
import shutil
import sys
from pathlib import Path
from dataclasses import dataclass

FAT={'fat','fat32','vfat','msdos','msdosfs'}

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


def windows_volume(path):
    import ctypes
    from ctypes import wintypes
    k=ctypes.WinDLL('kernel32',use_last_error=True)
    label=ctypes.create_unicode_buffer(261);fs=ctypes.create_unicode_buffer(261)
    serial=wintypes.DWORD();maxlen=wintypes.DWORD();flags=wintypes.DWORD()
    if not k.GetVolumeInformationW(str(path),label,len(label),ctypes.byref(serial),
            ctypes.byref(maxlen),ctypes.byref(flags),fs,len(fs)):
        raise OSError(ctypes.get_last_error(),'Cannot identify volume')
    return str(serial.value),label.value,fs.value.lower()


def partitions():
    import psutil
    return psutil.disk_partitions(all=False)


def cards():
    found=[];seen=set()
    for part in partitions():
        p=Path(part.mountpoint)
        try:
            if not p.is_dir() or p.is_symlink() or getattr(p,'is_junction',lambda:False)():continue
            resolved=p.resolve()
            if resolved in seen or resolved == Path(resolved.anchor) and os.name!='nt':continue
            fs=part.fstype.lower();label=p.name
            if os.name=='nt':
                if resolved==Path(os.environ.get('SystemDrive','C:')+'\\'):continue
                identity,label,fs=windows_volume(resolved)
            else:
                if not str(resolved).startswith(('/Volumes/','/media/','/run/media/','/mnt/')):continue
                identity=f'{resolved.stat().st_dev}:{part.device}'
            # Don't offer NTFS/APFS/system disks or unknown filesystems.
            if fs not in FAT:continue
            usage=shutil.disk_usage(resolved)
            # Carminat documentation recommends SDHC 2–32 GB. Allow marketed 32 GB tolerance.
            if usage.total < 1_000_000_000 or usage.total > 34_500_000_000:continue
            found.append(Card(resolved,part.device,fs,identity,usage.total,usage.free,
                         (resolved/'clio843').is_dir(),label));seen.add(resolved)
        except OSError:continue
    return sorted(found,key=lambda c:str(c.path))


def revalidate(card):
    for current in cards():
        if (current.path,current.identity,current.filesystem,current.total)==(card.path,card.identity,card.filesystem,card.total):
            return current
    raise ValueError('Selected card is no longer the same mounted volume. Reinsert it and select again.')


def choose():
    while True:
        available=cards()
        print('\nFAT32 card targets (2–32 GB SDHC recommended):')
        for i,c in enumerate(available,1):
            print(f' {i}. {c.path}  {c.label or "(no label)"}  {c.total/1e9:.1f} GB, '
                  f'{c.free/1e9:.1f} GB free, '+('existing ClioPlay' if c.existing else 'no ClioPlay found'))
        if not available:print(' No suitable mounted FAT32 card found. Insert/mount the card in your OS.')
        raw=input('Select number, R to rescan, or Enter to cancel: ').strip().lower()
        if not raw:return None
        if raw=='r':continue
        if raw.isdecimal() and 1<=int(raw)<=len(available):return available[int(raw)-1]
        print('Invalid selection.')
