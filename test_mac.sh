#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
./build_mac.sh --no-install
clang++ -O2 -arch arm64 -std=c++17 tools/check_percussion.cpp src/percussion.cpp -o build/mac/check_percussion
clang++ -O2 -arch arm64 -std=c++17 tools/check_kitbuilder.cpp -o build/mac/check_kitbuilder
build/mac/check_kitbuilder
build/mac/check_percussion
clang++ -O2 -arch arm64 -std=c++17 -ffunction-sections -fdata-sections tools/check_ideas.cpp src/melody.cpp src/base.cpp -Wl,-dead_strip -o build/mac/check_ideas
build/mac/check_ideas
clang++ -O2 -arch arm64 -std=c++17 -ffunction-sections -fdata-sections tools/check_melody_rhythm.cpp src/melody.cpp src/seq.cpp src/base.cpp -Wl,-dead_strip -o build/mac/check_melody_rhythm
build/mac/check_melody_rhythm
clang++ -O2 -arch arm64 -std=c++17 tools/check_rhythm_fx.cpp src/base.cpp src/fx.cpp src/fxdev.cpp src/filter.cpp -o build/mac/check_rhythm_fx
clang++ -O2 -arch arm64 -std=c++17 tools/check_space_reverb.cpp build/mac/arm64/{base,fx,fxdev,filter}.o -o build/mac/check_space_reverb
build/mac/check_space_reverb
build/mac/check_rhythm_fx
clang++ -O2 -arch arm64 -std=c++17 tools/check_space_reverb.cpp build/mac/arm64/{base,fx,fxdev,filter}.o -o build/mac/check_space_reverb
build/mac/check_space_reverb
clang++ -arch arm64 -std=c++17 -Ithird_party/clap/include -Ithird_party/vst3 tools/smoke_mac.mm -framework Cocoa -o build/mac/smoke
testdir=$(mktemp -d "$PWD/build/mac/test.XXXXXX")
trap 'rm -rf "$testdir"' EXIT
export HOME="$testdir" XDG_CONFIG_HOME="$testdir"
build/mac/smoke
# The smoke host leaves a generated WAV inside the temporary home.
make -f Makefile.mac build/mac/check_editor
build/mac/check_editor "$testdir/test.wav"

# Use a private database so testing never changes Live's installed plug-in index.
scanner="${LIVE_SCANNER:-/Applications/Ableton Live 12 Suite.app/Contents/App-Resources/Extensions/PluginScanner/Ableton Plugin Scanner}"
if [[ -x "$scanner" ]]; then
  mkdir "$testdir/plugins"
  ditto build/mac/Heist.vst3 "$testdir/plugins/Heist.vst3"
  "$scanner" --db "$testdir/test.db" --vst3 "test=$testdir/plugins" --verbose
  version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' build/mac/Heist.vst3/Contents/Info.plist)
  [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
  [[ $(sqlite3 "$testdir/test.db" "select count(*) from plugins where name='Heist' and version='$version'") == 1 ]]
else
  echo "Live scanner unavailable, skipping discovery test"
fi
