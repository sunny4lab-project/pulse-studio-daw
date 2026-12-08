#!/usr/bin/env bash
# Install, upgrade, rollback and uninstall check for the Ubuntu package.
#   packaging/linux/verify-deb.sh <release.deb> <newer-test.deb> <verified-binary>
# The newer package carries the same binary with a higher version number; it
# exists only to exercise upgrade and rollback. Needs sudo (CI runner).
set -euo pipefail
rel="$(realpath "$1")"; newer="$(realpath "$2")"; bin="$3"
want="$(sha256sum "$bin" | cut -d' ' -f1)"
inst="/opt/pulse-studio/Pulse Studio"
ver() { dpkg-query -W -f='${Version}' pulse-studio; }
check() {
  [[ "$(sha256sum "$inst" | cut -d' ' -f1)" == "$want" ]] || { echo "payload differs after $1"; exit 1; }
  [[ -x /usr/bin/pulse-studio && -f /opt/pulse-studio/docs/HARDWARE_ACCEPTANCE.md && -f /opt/pulse-studio/tools/showpc-check.ps1 ]] || { echo "files missing after $1"; exit 1; }
  echo "$1: version $(ver), payload verified"
}
relv="$(dpkg-deb -f "$rel" Version)"; newv="$(dpkg-deb -f "$newer" Version)"
sudo apt-get install -y "$rel" >/dev/null
check install; [[ "$(ver)" == "$relv" ]]
# Launch the installed copy through the launcher and run one native group.
cd "$(mktemp -d)"
PULSE_TEST_ONLY=testProjectRecall xvfb-run -a pulse-studio --test-stems
grep -q "testProjectRecall" PulseStudio-native-tests.log
cd - >/dev/null
sudo apt-get install -y "$newer" >/dev/null
check upgrade; [[ "$(ver)" == "$newv" ]]
sudo apt-get install -y --allow-downgrades "$rel" >/dev/null
check rollback; [[ "$(ver)" == "$relv" ]]
sudo apt-get remove -y pulse-studio >/dev/null
[[ ! -e "$inst" && ! -e /usr/bin/pulse-studio ]] || { echo "uninstall left files"; exit 1; }
if dpkg-query -W -f='${Status}' pulse-studio 2>/dev/null | grep -q "ok installed"; then echo "still registered"; exit 1; fi
echo "uninstall: removed"
