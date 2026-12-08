#!/usr/bin/env bash
# Builds an Ubuntu/Debian package from a built "Pulse Studio" binary.
#   packaging/linux/make-deb.sh <binary> <version> <output-dir>
# Installs to /opt/pulse-studio with a /usr/bin/pulse-studio launcher, a desktop
# entry, the hardware checklist, the show-PC runbook and the show-PC check script.
# Unsigned: apt repository signing is not part of this package.
set -euo pipefail
bin="$1"; version="$2"; out="$3"
here="$(cd "$(dirname "$0")/../.." && pwd)"
arch="$(dpkg --print-architecture)"
root="$(mktemp -d)"
trap 'rm -rf "$root"' EXIT
install -Dm755 "$bin" "$root/opt/pulse-studio/Pulse Studio"
install -Dm644 "$here/docs/HARDWARE_ACCEPTANCE.md" "$root/opt/pulse-studio/docs/HARDWARE_ACCEPTANCE.md"
install -Dm644 "$here/docs/SHOW_PC_RUNBOOK.md" "$root/opt/pulse-studio/docs/SHOW_PC_RUNBOOK.md"
install -Dm644 "$here/docs/OUTSTANDING.md" "$root/opt/pulse-studio/docs/KNOWN_LIMITATIONS.md"
install -Dm644 "$here/tools/showpc-check.ps1" "$root/opt/pulse-studio/tools/showpc-check.ps1"
mkdir -p "$root/usr/bin"
cat > "$root/usr/bin/pulse-studio" <<'L'
#!/bin/sh
exec "/opt/pulse-studio/Pulse Studio" "$@"
L
chmod 755 "$root/usr/bin/pulse-studio"
install -Dm644 /dev/stdin "$root/usr/share/applications/pulse-studio.desktop" <<'D'
[Desktop Entry]
Type=Application
Name=Pulse Studio
Comment=Live mixing, recording and broadcast DAW
Exec=pulse-studio
Terminal=false
Categories=AudioVideo;Audio;Mixer;
D
size="$(du -sk "$root" | cut -f1)"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<C
Package: pulse-studio
Version: $version
Section: sound
Priority: optional
Architecture: $arch
Installed-Size: $size
Depends: libasound2t64 | libasound2, libfreetype6, libfontconfig1, libx11-6, libxext6, libgl1
Recommends: libjack-jackd2-0 | libjack0, libcurl4t64 | libcurl4
Maintainer: Pulse Studio <noreply@users.noreply.github.com>
Description: Pulse Studio native DAW (release candidate, unsigned)
 Live FOH mixing, multitrack recording, arrangement and an independent
 broadcast mix. Qualify it on the show's own audio hardware with
 /opt/pulse-studio/docs/HARDWARE_ACCEPTANCE.md before live use.
C
mkdir -p "$out"
deb="$out/pulse-studio_${version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$root" "$deb" >/dev/null
echo "$deb"
