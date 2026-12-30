#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
python3 tools/text_engine.py --target host
clang -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-strict-aliasing -DCLIO_UNICODE=1 -Iclio843/src prototype/check.c build/text-host/libtext.a -lc++ -o build/check
dir=$(mktemp -d "$PWD/build/check.XXXXXX")
echo "Captures in $dir"
mkdir -p "$dir/state/clio843"
cp clio843/font.bin card-template/clio843/prefs.ini "$dir/state/clio843"
ln -s "${CLIO_MAPS:-$HOME/Desktop/CLIOPLAY/Github/ClioPlay/src/navigation-output}" "$dir/state/clio843/maps"
cd "$dir"
../check
