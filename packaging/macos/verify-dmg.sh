#!/usr/bin/env bash
# Install, upgrade, rollback and uninstall check for the macOS disk image.
#   packaging/macos/verify-dmg.sh <PulseStudio.dmg> <built Pulse Studio.app>
# macOS apps install by copying the bundle, so each step copies from the mounted
# image into a test Applications folder. The upgrade uses a copy of the release
# bundle with a higher version number (ad-hoc re-signed) only to exercise the
# replace-in-place path.
set -euo pipefail
dmg="$1"; built="$2"
exe="Contents/MacOS/Pulse Studio"
want="$(shasum -a 256 "$built/$exe" | cut -d' ' -f1)"
apps="$(mktemp -d)/Applications"; mkdir -p "$apps"
mnt="$(mktemp -d)"
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$mnt" "$dmg"
trap 'hdiutil detach -quiet "$mnt" || true' EXIT
for f in "Show PC/HARDWARE_ACCEPTANCE.md" "Show PC/showpc-check.ps1" "Show PC/KNOWN_LIMITATIONS.md"; do [[ -f "$mnt/$f" ]] || { echo "missing $f"; exit 1; }; done
installed="$apps/Pulse Studio.app"
ver() { /usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" "$installed/Contents/Info.plist"; }
put() { rm -rf "$installed"; ditto "$1" "$installed"; }
check() { [[ "$(shasum -a 256 "$installed/$exe" | cut -d' ' -f1)" == "$want" ]] || { echo "payload differs after $1"; exit 1; }; echo "$1: version $(ver), payload verified"; }
put "$mnt/Pulse Studio.app"; check install; relv="$(ver)"
( cd "$(mktemp -d)" && PULSE_TEST_ONLY=testProjectRecall "$installed/$exe" --test-stems && grep -q testProjectRecall PulseStudio-native-tests.log )
newer="$(mktemp -d)/Pulse Studio.app"; ditto "$mnt/Pulse Studio.app" "$newer"
/usr/libexec/PlistBuddy -c "Set CFBundleShortVersionString $relv.1" "$newer/Contents/Info.plist"
codesign --force --deep -s - "$newer" 2>/dev/null
want="$(shasum -a 256 "$newer/$exe" | cut -d' ' -f1)"
put "$newer"; check upgrade; [[ "$(ver)" == "$relv.1" ]]
want="$(shasum -a 256 "$built/$exe" | cut -d' ' -f1)"
put "$mnt/Pulse Studio.app"; check rollback; [[ "$(ver)" == "$relv" ]]
rm -rf "$installed"; [[ ! -e "$installed" ]] && echo "uninstall: removed"
