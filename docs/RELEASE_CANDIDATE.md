# Pulse Studio 0.29.0 · release candidate 2 (0.29.0-rc2)

**Status: release candidate, not a production release.** Unsigned. Qualify it on the
show PC with the [hardware checklist](HARDWARE_ACCEPTANCE.md) before live use.

- Branch: `release-candidate` (PR #6 `online-update` and `rc2` merged on 2026-12-08 with the owner's authorization). The branch is frozen for release: acceptance fixes, signing and documentation only.
- Rollback packages: the rc1 packages from run [48011772762](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48011772762) (revision `198fd41`) and 0.28.0. Keep them.
- Exact source revision, CI run and package hashes: see
  [development status](DEVELOPMENT_STATUS.md), section *Release candidate 0.29.0 rc2* (rc1 for the rollback packages).
  Hashes differ between CI runs (the builds are not bit-for-bit reproducible),
  so always compare a package against the manifest from the same run.

## Packages (CI artifacts of the recorded run)

| Platform | Artifact | Install | Verified in CI |
| --- | --- | --- | --- |
| Windows 10 1809+ x64 | `PulseStudio-Windows-Installer-<sha>` → `PulseStudio-Setup.exe` + `build.json` | Run the installer (administrator) | Install, payload hash, upgrade over a running copy, rollback from a newer build, uninstall |
| macOS (Apple silicon build on the hosted runner) | `PulseStudio-macOS-Package-<sha>` → `PulseStudio-0.29.0-macOS.dmg` + `build.json` | Drag **Pulse Studio** to Applications. Not notarized: on first launch use Control-click → Open | Copy-install, payload hash, upgrade, rollback, removal |
| Ubuntu 24.04 x64 | `PulseStudio-Linux-Package-<sha>` → `pulse-studio_0.29.0_amd64.deb` + `build.json` | `sudo apt install ./pulse-studio_0.29.0_amd64.deb`, then `pulse-studio` | Install, payload hash, upgrade, rollback (`--allow-downgrades`), removal |

Every package contains the hardware checklist, the show-PC runbook, the show-PC check
script (`showpc-check.ps1`, Windows PowerShell) and the known limitations
([OUTSTANDING.md](OUTSTANDING.md), installed as `KNOWN_LIMITATIONS.md`).

**Upgrade from 0.28.0:** install over it. Projects from 0.28.0 open in 0.29.0. Projects
saved by 0.29.0-rc2 use project format 16 and do not open in 0.28.0 or rc1, so keep a copy of
show files before upgrading. **Rollback (Windows):** run the 0.28.0 installer; it asks
before replacing a newer version (silent installs do not ask). On macOS replace the app;
on Ubuntu install the older package with `--allow-downgrades`.

## Known limitations

The full list is [OUTSTANDING.md](OUTSTANDING.md). In short:

- No physical audio hardware, licensed third-party plugin, real instrument or operator
  result has been recorded. All verification uses synthetic signals and test plugins.
- Unsigned on every platform (Windows SmartScreen and macOS Gatekeeper will warn).
- macOS timing has been measured only on the hosted virtual machine, where occasional
  multi-millisecond stalls occur (including one crash-moment callback of 5–6.5 ms in two
  of about ten runs); measure on a physical Mac before live use.
- MIDI latency and tempo-relative Broadcast lanes are implemented; their physical acceptance is in HARDWARE_ACCEPTANCE.md.

## Publishing a release for the online updater

1. Set the version in `CMakeLists.txt` (`project(... VERSION x.y.z)` and `PULSE_PRERELEASE`, empty for a final release) and merge to `release-candidate`.
2. After CI passes on that commit, push the tag `v<version>` (for example `v0.29.0-rc1`). The tag must match the source version or the job stops.
3. CI rebuilds, tests and packages the tag and creates a **draft** GitHub release with `PulseStudio-<v>-Windows-Setup.exe`, `PulseStudio-<v>-macOS.dmg`, `pulse-studio_<v>_amd64.deb` and `SHA256SUMS.txt` (release candidates are marked pre-release).
4. Review the draft and publish it. Only then does **Check for updates** offer it: stable releases to everyone, pre-releases only with **Include release candidates**.

Nothing is tagged or published yet. rc2 is qualified at `fb2e5cd` (run 48216507845); it is integrated into `release-candidate`; the integrated head's CI run is recorded in the development status. Tagging or publishing needs the owner's separate approval.
