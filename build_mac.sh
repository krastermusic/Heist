#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
major=$(awk '$2 == "HEIST_VER_MAJOR" {print $3}' src/plugin.h)
minor=$(awk '$2 == "HEIST_VER_MINOR" {print $3}' src/plugin.h)
build=$(awk '$2 == "HEIST_MAC_BUILD" {print $3}' src/plugin.h)
version="$major.$minor.$build"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
make -f Makefile.mac -j"${JOBS:-4}" all
# Live can run either architecture on Apple Silicon (and the AU scanner may be
# launched under Rosetta), so keep the AU bundle universal without changing the
# existing VST3/CLAP outputs.  Build only the AU target in a disposable
# x86_64 tree, then merge the two AU executables.
au_x86=$(mktemp -d "${TMPDIR:-/tmp}/heist-au-x86.XXXXXX")
trap 'rm -rf "$au_x86"' EXIT
make -f Makefile.mac OUT="$au_x86" OBJ="$au_x86/obj" \
  FLAGS='-arch x86_64 -mmacosx-version-min=11.0' \
  "$au_x86/Heist.component/Contents/MacOS/Heist"
lipo -create build/mac/Heist.component/Contents/MacOS/Heist \
  "$au_x86/Heist.component/Contents/MacOS/Heist" \
  -output build/mac/Heist.component/Contents/MacOS/Heist.universal
mv build/mac/Heist.component/Contents/MacOS/Heist.universal \
  build/mac/Heist.component/Contents/MacOS/Heist
chmod 755 build/mac/Heist.component/Contents/MacOS/Heist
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
au="build/mac/Heist.component"
au_version_int=$(( (major << 16) | (minor << 8) | build ))
mkdir -p "$au/Contents/MacOS" "$au/Contents/Resources"
cat > "$au/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Heist</string>
<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
<key>CFBundleIdentifier</key><string>audio.heist.Heist.au</string>
<key>CFBundleName</key><string>Heist</string>
<key>CFBundleDisplayName</key><string>Heist</string>
<key>CFBundleDevelopmentRegion</key><string>English</string>
<key>CFBundlePackageType</key><string>BNDL</string>
<key>CFBundleSignature</key><string>Heis</string>
<key>CFBundleShortVersionString</key><string>$version</string>
<key>CFBundleVersion</key><string>$version</string>
<key>CFBundleSupportedPlatforms</key><array><string>MacOSX</string></array>
<key>LSMinimumSystemVersion</key><string>11.0</string>
<key>NSHumanReadableCopyright</key><string>Copyright © Heist</string>
<key>AudioComponents</key><array><dict>
<key>description</key><string>Heist drum sampler and sequencer</string>
<key>factoryFunction</key><string>AUPluginFactory</string>
<key>manufacturer</key><string>K1HD</string>
<key>name</key><string>Heist Audio: Heist</string>
<key>subtype</key><string>Heis</string>
<key>type</key><string>aumu</string>
<key>sandboxSafe</key><true/>
<key>tags</key><array><string>Instrument</string><string>Sampler</string><string>Drum Machine</string><string>Synthesizer</string></array>
<key>version</key><integer>$au_version_int</integer>
</dict></array>
</dict></plist>
PLIST
printf 'BNDL????' > "$au/Contents/PkgInfo"
codesign --force --sign - "$au"
file "$au/Contents/MacOS/Heist"
codesign --verify --strict "$au"
plutil -lint "$au/Contents/Info.plist"
/usr/bin/swift tools/check_mac_bundles.swift build/mac/Heist.vst3 build/mac/Heist.clap
