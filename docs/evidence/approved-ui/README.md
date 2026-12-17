# Approved UI evidence

Source: branch `phase4a-approved-ui`, implementation commit `ba4f383cd87883efb9fbb9f2e3e602d8a629ca74`, on Windows 11 with MSVC 19.44 and JUCE 8.0.11.

| File | What it is |
| --- | --- |
| `build-manifest.md`, `build-manifest.json` | `tools/build-windows.ps1` manifest. CTest passed, `--test-asio` passed, `--test-stems` 168/168. Executable SHA-256 `63C7B94D4E204F3B213937605A3CBA256062FD892563546F1897D7A5E8F447EB`. Unsigned, no installer. The machine name has been removed. |
| `test-stems-groups.txt` | The PASS / FAIL line for each of the 168 native groups from that build. |
| `test-phase4a-groups.txt` | `--test-phase4a`, 19/19. Run from the same source with the small-window layout fixes. |
| `native/` | Every screen at 1672 x 941 (`--capture-approved`), including the Sections panels, the four appearance captures, the remaining workspaces and every Settings page. |
| `matrix/` | 8 approved screens at 864x648, 1366x768 (100/125/150 %), 1672x941, 1920x1080 (100/125/150 %) and 2560x1440. `layout-audit.txt` checks for controls outside the window, controls under 8 px and overlapping sibling controls: 0 findings. |
| `compare/` | A sheet for each approved image: approved image, native capture and difference. `comparison.md` gives the numbers. |
| `performance.md` | Like-for-like callback, CPU and memory comparison with `951eb99`. |

The capture data is sample data and must not be read as real audio, devices or plug-ins:
- Meter levels, waveforms, setlist, cue points and the plug-in library are synthetic.
- No audio device is opened, so destinations show Not running and devices show Offline.
