"""Optional desktop-only resource probes; no administrator privileges required."""
import os
import sys
from pathlib import Path


def user_data():
    home = Path.home()
    if os.name == 'nt':
        return Path(os.environ.get('LOCALAPPDATA', home / 'AppData/Local')) / 'ClioPlay'
    if sys.platform == 'darwin':
        return home / 'Library/Application Support/ClioPlay'
    return Path(os.environ.get('XDG_DATA_HOME', home / '.local/share')) / 'clioplay'


def read_path(text):
    """Prefer exact path, then quoted literal, then POSIX drag-and-drop escapes."""
    import shlex
    raw = text.strip()
    if not raw:
        raise ValueError('Empty path')
    p = Path(raw).expanduser()
    if p.exists():
        return p
    if len(raw) >= 2 and raw[0] == raw[-1] and raw[0] in ('"', "'"):
        return Path(raw[1:-1]).expanduser()
    if os.name != 'nt':
        try:
            parts = shlex.split(raw)
            if len(parts) == 1:
                return Path(parts[0]).expanduser()
        except ValueError:
            pass
    return p
