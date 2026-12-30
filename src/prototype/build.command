#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
version="$(cat VERSION)"
app="../../Release-$version/ClioPlay 6.app/Contents"
atlas="${CLIO_MAPS:-$HOME/Desktop/CLIOPLAY/Github/ClioPlay/src/navigation-output}"
# The GUI can have different Desktop permissions from Terminal. Stage an
# independent APFS copy next to the app on first build. Never replace user maps.
maps="../../Release-$version/Simulator/state/clio843/maps"
if [[ ! -f "$maps/atlas.cpa" ]]; then
 if [[ ! -f "$atlas/atlas.cpa" ]]; then echo "Set CLIO_MAPS to the local UK atlas directory."; exit 1; fi
 if [[ -e "$maps" || -L "$maps" ]]; then echo "Incomplete simulator maps at $maps"; exit 1; fi
 mkdir -p "$(dirname "$maps")"
 cp -cR "$atlas" "$maps"
fi
mkdir -p build "$app/MacOS" "$app/Resources"
python3 tools/text_engine.py --target host
clang -O2 -fno-strict-aliasing -DCLIO_UNICODE=1 -Iclio843/src -c prototype/runtime.c -o build/v6host.o
clang -fobjc-arc -O2 -framework Cocoa prototype/Mac.m build/v6host.o build/text-host/libtext.a -lc++ -o "$app/MacOS/ClioPlay"
cp clio843/font.bin card-template/clio843/prefs.ini "$app/Resources/"
printf '%s\n' "$atlas" > "$app/Resources/atlas-path.txt"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>ClioPlay</string>
<key>CFBundleIdentifier</key><string>dev.clioplay.simulator6</string>
<key>CFBundleName</key><string>ClioPlay 6</string>
<key>CFBundleShortVersionString</key><string>$version</string>
<key>CFBundleVersion</key><string>$version</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
codesign -f -s - "$app/.."
codesign --verify "$app/.."
