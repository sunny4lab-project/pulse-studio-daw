# Approved UI evidence

Source: branch `phase4a-approved-ui`, Figma-pass commit `fa7dfb15d7c9cc8a75aca7fe7b3e919ba78b041c` (application version 0.29.0-rc2), built with `tools/build-windows.ps1` on Windows 11 with MSVC 19.44 and JUCE 8.0.11. Every image here was captured from that executable (SHA-256 `F5588BB516DEB249D4429F84D0BCB5A6F73F1C2D9BCE4B2112447FC4BF4E4FBA`). Earlier evidence is in git history: `ba4f383` at `428111c`, `2d31fd1` at `8db8b3f`.

| File | What it is |
| --- | --- |
| `build-manifest.md`, `build-manifest.json` | `tools/build-windows.ps1` manifest. CTest passed, `--test-asio` passed. Its `--test-stems` run passed 167 of 168: `testBroadcastInventory` missed its timing budget once while other programs loaded the PC, so the manifest says do not distribute that run. See the record for the reruns. Unsigned, no installer (Inno Setup is not installed). The machine name has been removed. |
| `test-stems-groups.txt` | The PASS / FAIL line for each of the 168 native groups from a complete rerun of `--test-stems` on the same executable: 168/168. |
| `test-phase4a-groups.txt` | `--test-phase4a` on the same executable, 19/19. |
| `native/` | Graphite (`--appearance graphite`): every screen at 1672 x 941, including the Sections panels, the four appearance captures, the remaining workspaces and every Settings page. |
| `native-silver/`, `native-midnight/` | Every screen captured separately in Silver and in Midnight. |
| `matrix/` | 8 approved screens at 864x648, 1024x768 (100/125 %), 1280x720 (100/125 %), 1366x768 (100/125/150 %), 1366x800 (100/125 %), 1440x900 (100/125 %), 1672x941 (100/125 %), 1920x1080 (100/125/150 %) and 2560x1440: 144 images. `layout-audit.txt` checks for controls outside the window, controls under 8 px and overlapping sibling controls: 0 findings. The 125 / 150 % images are JUCE renders at that scale; the real Windows display-scale check is on the owner's hardware checklist. |
| `compare-figma/` | The specification comparison. `figma-frames/` holds the Figma frames exported from file `2P6PJve2OqNedRqRsSneHM` at 1672 x 941. For each, `*-side-by-side.png` (Figma left, native right), `*-approved-native-diff.png` (Figma, native, difference) and `comparison.md`. In these files "approved" means the Figma frame. |
| `compare/` | The same comparison against the source PNGs in `design/approved-ui`. `comparison-2d31fd1.md` and `comparison-428111c.md` are the earlier results. |
| `performance.md` | Callback, CPU and memory comparison with `2d31fd1`; `performance-2d31fd1.md` is the earlier comparison with `ba4f383`. |

The capture data is sample data and must not be read as real audio, devices or plug-ins:
- Meter levels, waveforms, setlist, cue points and the plug-in library are synthetic.
- No audio device is opened, so destinations show Not running and devices show Offline.
