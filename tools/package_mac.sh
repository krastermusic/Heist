#!/bin/bash
set -euo pipefail

if [[ $# != 3 ]]; then
  echo "Usage: $0 BUNDLE_DIR INSTALL_TXT OUTPUT_DIR" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/.." && pwd)
bundle_dir=$1
install_notes=$2
output_dir=$3
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$bundle_dir/Heist.vst3/Contents/Info.plist")
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name="Heist-${version%.*}-macos.${version##*.}"
mkdir -p "$output_dir"
output_dir=$(cd "$output_dir" && pwd)
scratch=$(mktemp -d "$output_dir/.heist-package.XXXXXX")
trap 'rm -rf "$scratch"' EXIT
staging="$scratch/$name"
mkdir -p "$staging"

bundles=(Heist.vst3 Heist.clap)
if [[ -d "$bundle_dir/Heist.component" ]]; then
  bundles+=(Heist.component)
fi
staged=()
expanded=()
architecture_label=Universal
for name_with_extension in "${bundles[@]}"; do
  source_bundle="$bundle_dir/$name_with_extension"
  source_plist="$source_bundle/Contents/Info.plist"
  /usr/bin/codesign --verify --strict "$source_bundle"
  if ! /usr/bin/lipo "$source_bundle/Contents/MacOS/Heist" -verify_arch arm64 x86_64; then
    /usr/bin/lipo "$source_bundle/Contents/MacOS/Heist" -verify_arch arm64
    architecture_label=Apple-Silicon
  fi
  bundle_version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$source_plist")
  if [[ "$name_with_extension" == Heist.component ]]; then
    [[ "$bundle_version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
    IFS=. read -r au_major au_minor au_build <<< "$bundle_version"
    [[ "$au_minor" -lt 256 && "$au_build" -lt 256 ]]
    [[ $(/usr/libexec/PlistBuddy -c 'Print :AudioComponents:0:version' "$source_plist") == "$(( (au_major << 16) | (au_minor << 8) | au_build ))" ]]
  else
    [[ "$bundle_version" == "$version" ]]
  fi
  staged_bundle="$staging/$name_with_extension"
  # Stage only release files and leave build-machine xattrs and ACLs behind.
  /usr/bin/ditto --norsrc --noextattr --noacl "$source_bundle" "$staged_bundle"
  staged+=("$staged_bundle")
  expanded+=("$scratch/extracted/$name/$name_with_extension")
done

/usr/bin/install -m 0644 "$install_notes" "$staging/Install.txt"
/usr/bin/install -m 0644 "$root/CHANGELOG.txt" "$staging/CHANGELOG.txt"
/usr/bin/install -m 0644 "$root/LICENSE" "$staging/LICENSE.txt"
/usr/bin/install -m 0644 "$root/FONT_LICENSE.txt" "$staging/FONT_LICENSE.txt"
/usr/bin/install -m 0644 "$root/third_party/clap/LICENSE" "$staging/CLAP-LICENSE.txt"
/usr/bin/install -m 0644 "$root/third_party/vst3/LICENSE.txt" "$staging/VST3-LICENSE.txt"
/usr/bin/install -m 0644 "$root/third_party/vst3/NOTE.txt" "$staging/VST3-NOTICE.txt"
/usr/bin/install -m 0644 "$root/third_party/NITools-NOTICE.txt" "$staging/NITools-NOTICE.txt"

/usr/bin/swift "$root/tools/check_mac_bundles.swift" "${staged[@]}"
zip_name="$name-$architecture_label.zip"
[[ ! -e "$output_dir/$zip_name" ]] || { echo "Archive already exists at $output_dir/$zip_name" >&2; exit 1; }
# Package recognition comes from PkgInfo inside the bundle. Keep the directory
# structure and mode bits while leaving machine-specific metadata out of the ZIP.
/usr/bin/ditto -c -k --norsrc --noextattr --noacl --keepParent "$staging" "$scratch/$zip_name"
/usr/bin/ditto -x -k "$scratch/$zip_name" "$scratch/extracted"
/usr/bin/swift "$root/tools/check_mac_bundles.swift" "${expanded[@]}"
for expanded_bundle in "${expanded[@]}"; do
  /usr/bin/codesign --verify --strict "$expanded_bundle"
done
diff -qr "$staging" "$scratch/extracted/$name"
ln "$scratch/$zip_name" "$output_dir/$zip_name"
cd "$output_dir"
/usr/bin/shasum -a 256 "$zip_name"
