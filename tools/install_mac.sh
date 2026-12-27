#!/bin/bash
set -euo pipefail

if [[ $# != 1 ]]; then
  echo "Usage: $0 BUNDLE_DIR" >&2
  exit 2
fi

bundles=(Heist.vst3 Heist.clap Heist.component)
folders=("$HOME/Library/Audio/Plug-Ins/VST3" "$HOME/Library/Audio/Plug-Ins/CLAP" "/Library/Audio/Plug-Ins/Components")
backup_root="${HEIST_BACKUP_ROOT:-$HOME/Library/Application Support/Heist/Plug-in Backups}"
lock="$backup_root/.install-lock"
backup=""
stages=()
replacing=()
complete=false

cleanup() {
  local status=$? i stage destination
  trap - EXIT
  for i in "${!bundles[@]}"; do
    [[ -n ${stages[i]:-} ]] || continue
    stage=${stages[i]}
    destination="${folders[i]}/${bundles[i]}"
    if ! $complete && [[ ${replacing[i]:-false} == true ]]; then
      # Bring back the exact original bundle from this volume. Keep the
      # staging directory available for recovery if either move fails.
      if [[ ! -e "$stage/new" && -e "$destination" ]] &&
         ! /bin/mv "$destination" "$stage/new"; then
        echo "Could not roll back $destination. Recovery files are in $stage" >&2
        status=1
        continue
      fi
      if [[ -e "$stage/previous" ]] && ! /bin/mv "$stage/previous" "$destination"; then
        echo "Could not restore $destination. Recovery files are in $stage" >&2
        status=1
        continue
      fi
    fi
    /bin/rm -rf "$stage"
  done
  if [[ -n "$backup" ]]; then printf 'Backups: %s\n' "$backup"; fi
  /bin/rmdir "$lock"
  exit "$status"
}
/bin/mkdir -p "$backup_root"
if ! /bin/mkdir "$lock" 2>/dev/null; then
  echo "Could not acquire the Heist installation lock at $lock" >&2
  exit 1
fi
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

for i in "${!bundles[@]}"; do
  bundle=${bundles[i]}
  source="$1/$bundle"
  folder=${folders[i]}
  destination="$folder/$bundle"
  /usr/bin/codesign --verify --strict "$source"
  /usr/bin/lipo "$source/Contents/MacOS/Heist" -verify_arch arm64 x86_64
  if [[ -L "$destination" || ( -e "$destination" && ! -d "$destination" ) ]]; then
    echo "Expected a plug-in bundle at $destination" >&2
    exit 1
  fi
  if [[ -d "$destination" ]] && /usr/bin/diff -qr "$source" "$destination" >/dev/null &&
     /usr/bin/codesign --verify --strict "$destination" 2>/dev/null; then
    printf 'Already current: %s\n' "$destination"
    continue
  fi
  /bin/mkdir -p "$folder"
  if [[ ! -w "$folder" ]]; then
    echo "Write access is required for $folder" >&2
    exit 1
  fi
  stages[i]=$(/usr/bin/mktemp -d "$folder/.heist-install.XXXXXX")
  stage=${stages[i]}
  /usr/bin/ditto "$source" "$stage/new"
  /usr/bin/codesign --verify --strict "$stage/new"
  if [[ -d "$destination" ]]; then
    if [[ -z "$backup" ]]; then
      backup=$(/usr/bin/mktemp -d "$backup_root/$(/bin/date -u +%Y-%m-%d_%H%M%SZ).XXXXXX")
    fi
    /usr/bin/ditto "$destination" "$backup/$bundle"
    /usr/bin/diff -qr "$destination" "$backup/$bundle"
  fi
done

for i in "${!bundles[@]}"; do
  [[ -n ${stages[i]:-} ]] || continue
  stage=${stages[i]}
  destination="${folders[i]}/${bundles[i]}"
  replacing[i]=true
  if [[ -d "$destination" ]]; then /bin/mv "$destination" "$stage/previous"; fi
  /bin/mv "$stage/new" "$destination"
  /usr/bin/codesign --verify --strict "$destination"
  /usr/bin/diff -qr "$1/${bundles[i]}" "$destination"
  printf 'Installed: %s\n' "$destination"
done
complete=true
