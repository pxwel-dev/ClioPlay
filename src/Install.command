#!/bin/bash
set -e
HERE="$(cd -- "$(dirname -- "$0")" && pwd -P)"
if [ -f "$HERE/../Install.sh" ]; then
    exec /bin/bash "$HERE/../Install.sh" "$@"
fi
exec python3 "$HERE/tools/desktop_entry.py" "$@"
