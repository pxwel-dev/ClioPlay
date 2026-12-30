#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
maps="${CLIO_MAPS:-$PWD/../../Release-$(cat VERSION)/Simulator/state/clio843/maps}"
test -f "$maps/atlas.cpa" || { echo "Build the simulator first or set CLIO_MAPS."; exit 1; }
mkdir -p build
if [[ ! -f build/text-host/libtext.a ]]; then python3 tools/text_engine.py --target host; fi
dir=$(mktemp -d "${TMPDIR:-/tmp}/clioplay-study.XXXXXX")
echo "Native captures in $dir"
clang -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-strict-aliasing -DCLIO_UNICODE=1 -Iclio843/src prototype/study.c build/text-host/libtext.a -lc++ -o "$dir/test"
mkdir -p "$dir/state/clio843"
cp clio843/font.bin card-template/clio843/prefs.ini "$dir/state/clio843/"
ln -s "$maps" "$dir/state/clio843/maps"
cd "$dir"
./test
