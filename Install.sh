#!/bin/bash
set -e
ROOT="$(cd -- "$(dirname -- "$0")" && pwd -P)"
cd "$ROOT"
unset PYTHONHOME PYTHONPATH
export PYTHONNOUSERSITE=1 PYTHONUTF8=1
# Finder does not normally inherit Homebrew or shell-initialized Conda PATHs.
export PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
try_python() {
    if [ -x "$1" ] && "$1" -c 'import sys; assert sys.version_info >= (3,11)' >/dev/null 2>&1; then
        local python="$1"; shift
        exec "$python" "$ROOT/src/tools/desktop_entry.py" "$@"
    fi
}
if [ -n "${CLIOPLAY_PYTHON:-}" ]; then
    try_python "$CLIOPLAY_PYTHON" "$@"
    echo 'CLIOPLAY_PYTHON must identify Python 3.11 or newer.' >&2; exit 1
fi
# Prefer an active interpreter, then the default local Miniforge paths.
for python in "$(command -v python3 || true)" "$(command -v python || true)" "$(command -v python3.12 || true)" \
    "${HOME}/miniforge3/bin/python" "${HOME}/miniconda3/bin/python" \
    "${HOME}/anaconda3/bin/python" "${HOME}/mambaforge/bin/python" \
    /opt/homebrew/Caskroom/miniforge/base/bin/python /usr/local/Caskroom/miniforge/base/bin/python \
    /opt/conda/bin/python; do
    try_python "$python" "$@"
done
printf '\nInstall Python 3.11+ or Miniforge once, then reopen ClioPlay.\nhttps://github.com/conda-forge/miniforge/releases/latest\n'
if [ "$#" -eq 0 ] && [ -t 0 ]; then read -r -p 'Press Enter to close.' _ || true; fi
exit 1
