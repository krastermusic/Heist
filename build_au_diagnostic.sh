#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
major=$(awk '$2 == "HEIST_VER_MAJOR" {print $3}' src/plugin.h)
minor=$(awk '$2 == "HEIST_VER_MINOR" {print $3}' src/plugin.h)
build=$(awk '$2 == "HEIST_MAC_BUILD" {print $3}' src/plugin.h)
version="$major.$minor.$build"
root=build/au-diagnostic
for arch in arm64 x86_64; do
  make -f Makefile.mac -j"${JOBS:-4}" \
    OUT="$root/slices/$arch" OBJ="build/mac/$arch" \
    FLAGS="-arch $arch -mmacosx-version-min=11.0" \
    "$root/slices/$arch/HeistDiag.component/Contents/MacOS/HeistDiag"
done
bundle="$root/Heist AU Diagnostic.component"
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources"
lipo -create "$root/slices/arm64/HeistDiag.component/Contents/MacOS/HeistDiag" \
  "$root/slices/x86_64/HeistDiag.component/Contents/MacOS/HeistDiag" \
  -output "$bundle/Contents/MacOS/HeistDiag"
chmod 755 "$bundle/Contents/MacOS/HeistDiag"
python3 - "$bundle" "$version" "$major" "$minor" "$build" <<'PY'
import plistlib, pathlib, sys
bundle, version, major, minor, build = sys.argv[1:]
info = {
    'CFBundleExecutable': 'HeistDiag',
    'CFBundleIdentifier': 'audio.heist.Heist.diagnostic.au',
    'CFBundleName': 'Heist AU Diagnostic',
    'CFBundleDisplayName': 'Heist AU Diagnostic',
    'CFBundlePackageType': 'BNDL',
    'CFBundleSignature': 'Heis',
    'CFBundleVersion': version,
    'CFBundleShortVersionString': version,
    'CFBundleSupportedPlatforms': ['MacOSX'],
    'LSMinimumSystemVersion': '11.0',
    'AudioComponents': [{
        'factoryFunction': 'AUPluginFactory',
        'manufacturer': 'K1HD',
        'name': 'Heist Audio: Heist AU Diagnostic',
        'subtype': 'HsD1', 'type': 'aumu',
        'version': (int(major) << 16) | (int(minor) << 8) | int(build),
    }],
}
p = pathlib.Path(bundle) / 'Contents'
with (p / 'Info.plist').open('wb') as f: plistlib.dump(info, f)
(p / 'PkgInfo').write_bytes(b'BNDL????')
PY
codesign --force --sign - "$bundle"
codesign --verify --strict "$bundle"
plutil -lint "$bundle/Contents/Info.plist"
lipo "$bundle/Contents/MacOS/HeistDiag" -verify_arch arm64 x86_64
zip="$root/Heist-AU-Diagnostic-$version.zip"
if [[ -e "$zip" ]]; then mv "$zip" "$zip.previous"; fi
distribution="$root/Heist AU Diagnostic"
mkdir -p "$distribution"
ditto "$bundle" "$distribution/Heist AU Diagnostic.component"
cat > "$distribution/Read Me.txt" <<'TXT'
Heist AU Diagnostic

PURPOSE
This separate AU is for investigating silence and the PLAY button in Logic.
It can coexist with normal Heist. It includes the 11.28.55 state-loading fix.
The suspected sidechain issue remains unchanged so the report can capture it.

INSTALL
1. Quit Logic.
2. In Finder, choose Go > Go to Folder and enter
   ~/Library/Audio/Plug-Ins/Components
   Create the Components folder if needed.
3. Copy Heist AU Diagnostic.component into that folder.
4. Reopen Logic. In a software instrument track, choose AU Instruments >
   Heist Audio > Heist AU Diagnostic.

TEST IN A NEW PROJECT
1. Set Logic's Side Chain menu to None.
2. Load a known working local WAV onto Pad 1. Click the pad in Heist.
   Note whether Heist's meter and Logic's track meter move, and whether
   you hear sound. Try a MIDI keyboard and note whether Heist sees MIDI.
3. Make a simple four-step pattern. With Logic stopped, press Heist's PLAY.
   Note whether its playhead moves. Then press Logic's Play and check again.
4. In the Heist window, click Export AU Diagnostic Report… in the bar above
   the interface. Save the text file as Fresh-Project.txt, even if it works.

TEST THE AFFECTED PROJECT
1. Save a copy of the affected Logic project first. In the copy, load the
   diagnostic AU on a software instrument track and recreate the settings
   needed to reproduce the issue. Keep the original project unchanged.
2. Repeat the pad, MIDI and PLAY tests. If the problem occurs, export a
   report immediately as Affected-Project.txt.
3. If a sidechain was connected, try Logic's Side Chain > None in the copy.
   Export another report as Sidechain-None.txt and note what changed.

SEND BACK
Send the saved report files to the person who gave you this build. Include
your macOS version, exact Logic version, Mac model, sidechain setting for
each test, and what you heard or saw in the meters and playhead.
The report contains counters and host information. It contains no audio
or preset data. There is no need to send your project or samples.

When testing is finished, quit Logic and remove Heist AU Diagnostic.component
from the Components folder if you no longer need it.
TXT
ditto -c -k --sequesterRsrc --keepParent "$distribution" "$zip"
echo "Diagnostic AU: $bundle"
echo "Download ZIP: $zip"
