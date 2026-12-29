#!/usr/bin/env python3
"""Generate the full native gallery with --maps, or local mapless test scenes."""
import sys
from pathlib import Path
import subprocess

if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    args = sys.argv[1:]
    if any(a.split('=')[0]=='--maps' for a in args):
        script = 'render_previews.py'
    else:
        script = 'render_mapless_gifs.py'
        if '--output' not in args:
            args += ['--output', str(root/'build/mapless')]
    subprocess.run([sys.executable, root/'tools'/script, *args], check=True)
