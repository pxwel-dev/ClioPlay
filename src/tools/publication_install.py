#!/usr/bin/env python3
"""Launch the common ClioPlay desktop installer or existing CLI options."""
from pathlib import Path
import runpy
import sys

if __name__ == '__main__':
    entry=Path(__file__).resolve().parent/'src/tools/desktop_entry.py'
    sys.path.insert(0,str(entry.parent))
    runpy.run_path(str(entry),run_name='__main__')
