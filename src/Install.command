#!/bin/bash
set -e
HERE="$(cd -- "$(dirname -- "$0")" && pwd -P)"
if [ -f "$HERE/../Install.sh" ] && [ -f "$HERE/../src/tools/desktop_entry.py" ]; then
    exec /bin/bash "$HERE/../Install.sh" "$@"
fi
if [ "$#" -eq 0 ]; then
    exec python3 "$HERE/tools/desktop_installer.py"
fi
exec python3 "$HERE/install.py" "$@"
