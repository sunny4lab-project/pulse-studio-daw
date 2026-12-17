# Approved UI evidence

Source: branch `phase4a-approved-ui`, corrective-pass commit `2d31fd1a4be550ae5ab6104f000f44af3e490e22` (application version 0.29.0-rc2), built with `tools/build-windows.ps1` on Windows 11 with MSVC 19.44 and JUCE 8.0.11. Every image here was captured from that executable. The previous evidence (`ba4f383`) is in git history at `428111c`.

| File | What it is |
| --- | --- |
| `build-manifest.md`, `build-manifest.json` | `tools/build-windows.ps1` manifest. CTest passed, `--test-asio` passed, `--test-stems` 168/168. Executable SHA-256 `7DB9CBDB7A5FF0CC1A7F2622E04FFE902FC637B2F82264C0CFF622FF724E36A6`. Unsigned, no installer. The machine name has been removed. |
| `test-stems-groups.txt` | The PASS / FAIL line for each of the 168 native groups from that build. |
| `test-phase4a-groups.txt` | `--test-phase4a` on the same executable, 19/19. |
| `native/` | Graphite (`--appearance graphite`): every screen at 1672 x 941, including the Sections panels, the four appearance captures, the remaining workspaces and every Settings page. |
| `native-silver/`, `native-midnight/` | The approved screens captured separately in Silver and in Midnight. |
| `matrix/` | 8 approved screens at 864x648, 1280x720 (100/125 %), 1366x768 (100/125/150 %), 1366x800 (100/125 %), 1672x941 (100/125 %), 1920x1080 (100/125/150 %) and 2560x1440. `layout-audit.txt` checks for controls outside the window, controls under 8 px and overlapping sibling controls: 0 findings. The 125 / 150 % images are JUCE renders at that scale; the real Windows display-scale check is on the owner's hardware checklist. |
| `compare/` | For each approved image: `*-side-by-side.png` (approved left, native right, same viewport), `*-approved-native-diff.png` (approved, native, difference), and `comparison.md` with the numbers, the before / after table and the remaining differences. |
| `performance.md` | Callback, CPU and memory comparison with `ba4f383`. |

The capture data is sample data and must not be read as real audio, devices or plug-ins:
- Meter levels, waveforms, setlist, cue points and the plug-in library are synthetic.
- No audio device is opened, so destinations show Not running and devices show Offline.
