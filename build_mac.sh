#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
major=$(awk '$2 == "HEIST_VER_MAJOR" {print $3}' src/plugin.h)
minor=$(awk '$2 == "HEIST_VER_MINOR" {print $3}' src/plugin.h)
build=$(awk '$2 == "HEIST_MAC_BUILD" {print $3}' src/plugin.h)
version="$major.$minor.$build"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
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
<key>CFBundleShortVersionString</key><string>$version</string>
<key>CFBundleVersion</key><string>$version</string>
</dict></plist>
PLIST
# Finder uses PkgInfo to recognize these plug-in directories as packages.
# Store the marker as a regular file so strict code signing still passes.
printf 'BNDL????' > "$bundle/Contents/PkgInfo"
codesign --force --sign - "$bundle"
file "$bundle/Contents/MacOS/Heist"
codesign --verify --strict "$bundle"
plutil -lint "$bundle/Contents/Info.plist"
done
/usr/bin/swift tools/check_mac_bundles.swift build/mac/Heist.vst3 build/mac/Heist.clap
