# Pulse Design Bridge evidence: Main Mixer design freeze `cbd0919`

| Item | Value |
|---|---|
| Source revision | `cbd091994dccfb2d6375c1452f69491ab8dc977d`, branch `claude/project-thread-gvv20s`, not modified ([manifest](build-manifest.md)) |
| Previous checkpoints | `5fa74e4` (text and half-pixel fixes, Inter 4.0), `b272bde` (first design-freeze pass), `18df710` (first Main Mixer proof of concept) |
| Base | `phase4a-approved-ui` `d2317e1` (the approved UI Figma pass `fa7dfb1` plus its evidence) |
| Build | local Windows, MSVC 19.44 Release x64, `tools/build-windows.ps1`, JUCE 8.0.11. No hosted CI: every pushed commit carries `[skip ci]`, and the GitHub Actions API lists 0 runs for the branch |
| Executable | `Documents\PulseStudio-builds\cbd091994d\dist\Pulse Studio.exe`, SHA-256 `B81AEB06F818BEB96B1DB204F59FDAF7D1E1EAF289EF155B71D6F9C82A70BA4B` |
| Installer | not built |
| Figma design | file `2P6PJve2OqNedRqRsSneHM`, snapshot `513a23b5`, Inspector supplement `fc50fcc5`, Midnight and Silver frame literals (`theme-frames.json`), extracted 2026-12-18. Figma was not changed |
| Generated files | `py -3 tools/design-bridge/generate.py --check` passes (no stale output) |

The owner's design-freeze rules and the decisions behind this checkpoint are in
[DESIGN_BRIDGE.md](../../DESIGN_BRIDGE.md#design-freeze-owner-2026-12-18).

## Typeface: Inter 3.19

| Check | Result |
|---|---|
| Source | official release [rsms/inter v3.19](https://github.com/rsms/inter/releases/tag/v3.19), `Inter-3.19.zip`, hashes in [Resources/Fonts/README.md](../../../Resources/Fonts/README.md); the files are embedded unmodified |
| Version against Figma | sizes of 43 glyphs in 6 Main Mixer text layers, from Figma's own outlines: Inter 3.19 differs by 0.001 px on average and 0.013 px at most, Inter 4.0 by 0.116 px and 0.503 px |
| Layout | `testApprovedUi` lays out 10 of the design's texts; each ink width is within 0.1 px of Figma |
| Licence | SIL Open Font License 1.1; `Inter-OFL.txt` is the release's `LICENSE.txt`, identical to the file at the repository's `v3.19` tag. The build's `licenses` folder holds it, and the installer script includes it (no installer was built) |
| System fonts | text uses the embedded files, not installed copies. Four symbols that Inter lacks still come from the system font: the "more" button's three dots, the small right and down triangles, and the cross on AI Engineer suggestions. So do characters a user types that Inter lacks (Chinese, emoji) |

`cbd0919` changes the typeface only: no layout, colour or engine file. All pages share the typeface, so text outside the
Main Mixer also moves from Inter 4.0 to 3.19.

## Regression tests

| Run | Result |
|---|---|
| `tools/build-windows.ps1` (bridge on, the default) | ctest passed, `--test-asio` passed, `--test-stems` **167 of 168**: `testTempoTransitions` failed ([log](tests/native-tests-bridge-on.log), [manifest](build-manifest.md)) |
| `--test-stems` again, same executable, 4 full runs | 168 of 168 groups each time ([1](tests/native-tests-bridge-on-rerun1.log), [2](tests/native-tests-bridge-on-rerun2.log), [3](tests/native-tests-bridge-on-rerun3.log), [4](tests/native-tests-bridge-on-rerun4.log)) |
| `--test-stems --design-bridge off` | 168 of 168 groups ([log](tests/native-tests-bridge-off.log)) |
| `--test-approved-ui` and `--test-ui-correction` (bridge on) | passed; the layout audit over 15 sizes and scales x 3 banks finds 0 layout faults |

**The one failure.** `testTempoTransitions` stopped at `Main.cpp:493`, the check that a quantized cue jump lands on the
exact sample. It did not repeat in 5 further full runs (4 with the bridge on, 1 off), and the commit changes no engine or
transport file. The cause is not established. It is recorded as TEST-TEMPO in [KNOWN_ISSUES.md](../../KNOWN_ISSUES.md).

`testApprovedUi` now also checks, with the bridge on:
* the Main Mixer Sections menu has no "View options" row and its view actions are still reachable;
* the header's Figma minimise, maximise and close buttons and its caption are reported to the window, at 1672, 1360,
  1100 and 864 px, and no header control overlaps them, with the tempo still shown;
* the Master shows M only, and its name opens and closes the full Master;
* the fader position matches each Figma cap to within half a pixel (-4.0, -6.0, -8.1, -12.0 dB and the Master's
  -4.2 dB), the inverse mapping returns the same dB, and the engine gain still follows the slider value in dB;
* M keeps Figma's half-pixel box inside its whole-pixel bounds, and the strip name and readout draw as Figma text.

## Control bindings

`--ui-latency` clicks the real mute, solo and fader controls of 11 strips through the window's ComponentPeer (the same
path as mouse input) with audio and AI Mix Live running, and checks the engine and the screen after every click.

| | Bridge on | Bridge off |
|---|---|---|
| Screen / engine mismatches | 0 | 0 |
| Clicks without effect | 0 | 0 |
| Mixer click to repainted window, p50 / p95 / max | 0.28 / 0.58 / 0.68 ms | 0.20 / 0.53 / 0.79 ms |

[bridge on](probe/ui-latency-bridge.json), [bridge off](probe/ui-latency-bridge-off.json). The probe ran 8 times,
alternating, with its window kept on top. Seven runs lost no click: bridge on p50 0.17 to 0.39 ms, max 0.34 to 1.85 ms;
bridge off p50 0.19 to 0.29 ms, max 0.47 to 1.70 ms. One bridge-off run lost 3 clicks while another window covered it for
28 % of the samples. Two earlier runs without the window kept on top lost 59 (on) and 22 (off) and are not used.

**Lost clicks and a correction (from `5fa74e4`).** The probe needs its window uncovered: JUCE asks Windows which window is at the click
position (`WindowFromPoint`), so a click under another window goes nowhere. Runs made while something covered the window
lost up to 62 clicks, on `5fa74e4`, on `b272bde` and with the bridge off. In the 6 runs where the cover was measured, the
window's centre was covered at every sample and all 62 were lost; the Start menu was open on the PC when checked right
after. Those runs are not used here. The probe file published with `b272bde` was one of them: it recorded 48 clicks
without effect, but this page reported 0, and its 0.04 ms median came from those lost clicks. The table above replaces it.

## Visual comparison with Figma (1672 x 941, same content)

`tools/design-bridge/compare.py`: the Figma render of frame 4:60 against `--capture-approved` (the Main Mixer with
Sections open). The capture's sample content now copies the frame: Keys and Pastor armed, Snare and Lead soloed, each
strip's lit meter segments, the channel colours, the Master levels and timecode 00:00:00:00. "Before" is
`--design-bridge off` (the earlier approved drawing) with the same content.

| Theme | Mean diff: before → `18df710` → `b272bde` → `5fa74e4` → **now** | Pixels > 32 now | Edge IoU: before → `18df710` → `b272bde` → `5fa74e4` → **now** |
|---|---|---|---|
| Graphite | 9.63 → 3.88 → 1.76 → 1.28 → **1.04** | 0.19 % | 48.3 % → 89.9 % → 96.2 % → 97.2 % → **97.6 %** |
| Midnight | 11.25 → 3.58 → 1.51 → 1.03 → **0.79** | 0.18 % | 48.4 % → 90.2 % → 96.4 % → 97.8 % → **98.2 %** |
| Silver | 14.41 → 3.60 → 1.76 → 0.93 → **0.69** | 0.15 % | 50.5 % → 86.0 % → 90.8 % → 93.7 % → **93.8 %** |

Per region, Graphite, mean difference now (`5fa74e4`): header 0.64 (2.42), rail 0.83 (0.83), channel strips 0.68
(0.84), Master 0.56 (0.75), Sections menu 0.57 (1.63). Each folder holds the overlay (50/50 blend), the heatmap
(black equal, red to white large), the side-by-side and the metrics: [Graphite](compare-graphite/metrics.md),
[Midnight](compare-midnight/metrics.md), [Silver](compare-silver/metrics.md). Figma, native and heatmap in one image:
[main-mixer-figma-native-heatmap.png](main-mixer-figma-native-heatmap.png). Native captures: [captures](captures/)
(`*-bridge.png` now, `*-before.png` with the bridge off).

Changed in `cbd0919`: the typeface, Inter 3.19. Changed in `5fa74e4`:
* Text is filled from glyph outlines at Figma's positions, with the baseline on a whole design pixel as in Figma's own
  glyph geometry. The 1.4 times heavier ink reported earlier came from JUCE's glyph cache and is gone.
* M / S / R and the Master knob are drawn on Figma's half-pixel boxes.
* Fixed colours in Midnight and Silver come from Figma's frames 7:1570 and 7:2610 (Silver: icon inks, knob pointer,
  Master bar, flat meter segments). They were token blends before. The selected rail icon uses the same ink as the others.
* The fader cap's shadow is no longer cut off on the right, and the gaps between lit meter segments are as dark as Figma's.

What the heatmap still shows (see [DESIGN_BRIDGE.md](../../DESIGN_BRIDGE.md#remaining-measured-differences)): mostly
anti-aliasing of text, edges and shadows.

## Performance (no regression)

The workload matches the approved UI evidence: `--audit-ui <folder> --callback`. It renders every page at several
sizes and scales. Then it runs 10 s of a synthetic 32-channel callback with the UI idle, and 10 s while full-window
renders run, at 64, 128 and 256 frames. The configurations ran alternately for three rounds:
* base `fa7dfb1`
* the bridge `cbd0919`
* `cbd0919 --design-bridge off`

The script is [tools/design-bridge/perf-ab.ps1](../../../tools/design-bridge/perf-ab.ps1), and the raw results are in
[perf-ab.json](perf/perf-ab.json).

| Measure | base `fa7dfb1` | bridge | bridge off |
|---|---|---|---|
| Process CPU for the run, rounds 1-3 | 63.6 / 63.5 / 64.0 s | 63.6 / 63.8 / 86.5 s | 61.0 / 62.4 / 66.3 s |
| Peak working set, rounds 1-3 | 265.2 / 262.2 / 268.8 MB | 266.3 / 273.5 / 267.0 MB | 258.7 / 282.1 / 262.8 MB |
| Callback p99, worst of all rounds | 0.192 ms | 0.197 ms | 0.274 ms |
| Deadline misses, all rounds | 0 | 0 | 0 |
| Image cache after the audit | - | 1.36 MB, 92 entries ([file](perf/chrome-cache-bridge.txt)) | [file](perf/chrome-cache-bridge-off.txt) |

Reading:
* Rounds 1 and 2 are equal within 3 s. The bridge's third round used 86.5 s. In a first comparison the day before, while
  the PC was busy, it was the bridge-off configuration that had one such run (86.3 s; bridge 62.0 / 63.3 / 66.2 s). Other
  programs were using the PC both times, so these single runs are not assigned to the bridge, but the cause was not traced.
* Peak memory is in the same range for all three. The cache is bounded at 24 MB.
* The bridge changes only message-thread painting, layout and the fader slider's position mapping. No audio-engine file
  changed, so the bridge adds no audio latency, no callback allocation and no duplicate processing.
* The Master knob is painted only. It is not a control and has no engine path.
* The callback is synthetic (no device). Physical ASIO latency and 128-channel load stay hardware checks.

## Not covered here

- The window frame with the Figma buttons was checked by hit-testing in `testApprovedUi`. It was not checked by hand on
  a desktop: moving, snapping, the maximise flyout, resizing and multi-monitor DPI are on the
  [hardware checklist](../../HARDWARE_ACCEPTANCE.md).
- Physical display scaling on the show PC, and the owner's visual approval.
- Broadcast mixer, Arrangement and the other pages. They are unchanged and wait for the Main Mixer to be accepted.
  Broadcast strip conversion is approved for after that.
- macOS and Linux builds were not run (no hosted builds, by rule). The window frame relies on JUCE's
  `findControlAtPoint`, which only Windows uses for native snapping. Other platforms are not verified.
- Independent verification by Codex Local.
