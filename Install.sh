#!/bin/bash
set -e
ROOT="$(cd -- "$(dirname -- "$0")" && pwd -P)"
cd "$ROOT"
if [ -x "$ROOT/runtime/bin/python" ]; then
    unset PYTHONHOME PYTHONPATH
    export PYTHONNOUSERSITE=1 PYTHONUTF8=1
    # conda-pack's activation script sets library paths and certificates.
    source "$ROOT/runtime/bin/activate"
    exec "$ROOT/runtime/bin/python" "$ROOT/src/tools/desktop_entry.py" "$@"
fi
exec python3 "$ROOT/src/tools/desktop_entry.py" "$@"
