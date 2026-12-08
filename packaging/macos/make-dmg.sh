#!/usr/bin/env bash
# Builds a drag-to-install disk image from a built "Pulse Studio.app".
#   packaging/macos/make-dmg.sh <Pulse Studio.app> <version> <output-dir>
# Unsigned and not notarized (ad-hoc signature from the build only): Gatekeeper
# asks the user to confirm the first launch. Developer ID signing and
# notarization wait for credentials.
set -euo pipefail
app="$1"; version="$2"; out="$3"
here="$(cd "$(dirname "$0")/../.." && pwd)"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
ditto "$app" "$stage/Pulse Studio.app"
mkdir -p "$stage/Show PC"
cp "$here/docs/HARDWARE_ACCEPTANCE.md" "$here/docs/SHOW_PC_RUNBOOK.md" "$stage/Show PC/"
cp "$here/docs/OUTSTANDING.md" "$stage/Show PC/KNOWN_LIMITATIONS.md"
cp "$here/tools/showpc-check.ps1" "$stage/Show PC/"
ln -s /Applications "$stage/Applications"
mkdir -p "$out"
dmg="$out/PulseStudio-$version-macOS.dmg"
rm -f "$dmg"
hdiutil create -quiet -volname "Pulse Studio $version" -srcfolder "$stage" -fs HFS+ -format UDZO "$dmg"
echo "$dmg"
