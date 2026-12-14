#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
make -f Makefile.mac -j"${JOBS:-4}" all
for format in vst3 clap; do
bundle="build/mac/Heist.$format"
cat > "$bundle/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Heist</string>
<key>CFBundleIdentifier</key><string>audio.heist.Heist.$format</string>
<key>CFBundleName</key><string>Heist</string>
<key>CFBundlePackageType</key><string>BNDL</string>
<key>CFBundleShortVersionString</key><string>11.28</string>
<key>CFBundleVersion</key><string>11.28</string>
</dict></plist>
PLIST
codesign --force --sign - "$bundle"
file "$bundle/Contents/MacOS/Heist"
codesign --verify --strict "$bundle"
plutil -lint "$bundle/Contents/Info.plist"
done
