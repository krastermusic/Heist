#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
install=true
if [[ ${1:-} == --no-install ]]; then
  install=false
  shift
fi
if [[ $# != 0 ]]; then
  echo "Usage: $0 [--no-install]" >&2
  exit 2
fi
major=$(awk '$2 == "HEIST_VER_MAJOR" {print $3}' src/plugin.h)
minor=$(awk '$2 == "HEIST_VER_MINOR" {print $3}' src/plugin.h)
build=$(awk '$2 == "HEIST_MAC_BUILD" {print $3}' src/plugin.h)
version="$major.$minor.$build"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
for arch in arm64 x86_64; do
  # Cache thin slices separately so a repeat build never merges an already
  # universal executable with a new slice.
  make -f Makefile.mac -j"${JOBS:-4}" \
    OUT="build/mac/slices/$arch" OBJ="build/mac/$arch" \
    FLAGS="-arch $arch -mmacosx-version-min=11.0" all
done
for format in vst3 clap component; do
  executable="Heist.$format/Contents/MacOS/Heist"
  mkdir -p "build/mac/${executable%/*}"
  lipo -create "build/mac/slices/arm64/$executable" \
    "build/mac/slices/x86_64/$executable" -output "build/mac/$executable.universal"
  lipo "build/mac/$executable.universal" -verify_arch arm64 x86_64
  mv "build/mac/$executable.universal" "build/mac/$executable"
  chmod 755 "build/mac/$executable"
done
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
/usr/bin/swift tools/check_mac_bundles.swift build/mac/Heist.vst3 build/mac/Heist.clap "$au"
if $install; then /bin/bash tools/install_mac.sh build/mac; fi
