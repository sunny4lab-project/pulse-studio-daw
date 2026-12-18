# Pulse Design Bridge evidence: Main Mixer design freeze `5fa74e4`

| Item | Value |
|---|---|
| Source revision | `5fa74e438d47a3c75f9115585d8e13ff3e057ae3`, branch `claude/project-thread-gvv20s`, not modified ([manifest](build-manifest.md)) |
| Previous checkpoints | `b272bde` (first design-freeze pass), `18df710` (first Main Mixer proof of concept) |
| Base | `phase4a-approved-ui` `d2317e1` (the approved UI Figma pass `fa7dfb1` plus its evidence) |
| Build | local Windows, MSVC 19.44 Release x64, `tools/build-windows.ps1`, JUCE 8.0.11. No hosted CI: every pushed commit carries `[skip ci]`, and the GitHub Actions API lists 0 runs for the branch |
| Executable | `Documents\PulseStudio-builds\5fa74e438d\dist\Pulse Studio.exe`, SHA-256 `ED6C733E7626FBDA1A04F61DB641298855466A741D5FD3C96258288AB4010C8E` |
| Installer | not built |
| Figma design | file `2P6PJve2OqNedRqRsSneHM`, snapshot `513a23b5`, Inspector supplement `fc50fcc5`, Midnight and Silver frame literals (`theme-frames.json`), extracted 2026-12-18. Figma was not changed |
| Generated files | `py -3 tools/design-bridge/generate.py --check` passes (no stale output) |

The owner's design-freeze rules and the decisions behind this checkpoint are in
[DESIGN_BRIDGE.md](../../DESIGN_BRIDGE.md#design-freeze-owner-2026-12-18).

## Regression tests

| Run | Result |
|---|---|
| `tools/build-windows.ps1` (bridge on, the default) | ctest passed, `--test-asio` passed, `--test-stems` 168 of 168 groups ([log](tests/native-tests-bridge-on.log), [manifest](build-manifest.md)) |
| `--test-stems --design-bridge off` | 168 of 168 groups ([log](tests/native-tests-bridge-off.log)) |
| `--test-approved-ui` and `--test-ui-correction` (bridge on) | passed; the layout audit over 15 sizes and scales x 3 banks finds 0 layout faults |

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
| Mixer click to repainted window, p50 / p95 / max | 0.28 / 0.57 / 1.07 ms | 0.23 / 0.59 / 0.81 ms |

[bridge on](probe/ui-latency-bridge.json), [bridge off](probe/ui-latency-bridge-off.json). Repeats with no lost click:
bridge on 0.21 / 0.50 / 0.64 and 0.28 / 0.59 / 0.85 ms; bridge off 0.26 / 0.58 / 0.85 ms; `b272bde`
0.28 / 0.70 / 0.96 and 0.28 / 0.63 / 0.83 ms.

**Lost clicks and a correction.** The probe needs its window uncovered: JUCE asks Windows which window is at the click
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

| Theme | Mean diff: before → `18df710` → `b272bde` → **now** | Pixels > 32 now | Edge IoU: before → `18df710` → `b272bde` → **now** |
|---|---|---|---|
| Graphite | 9.69 → 3.88 → 1.76 → **1.28** | 0.54 % | 48.3 % → 89.9 % → 96.2 % → **97.2 %** |
| Midnight | 11.31 → 3.58 → 1.51 → **1.03** | 0.53 % | 48.5 % → 90.2 % → 96.4 % → **97.8 %** |
| Silver | 14.47 → 3.60 → 1.76 → **0.93** | 0.50 % | 51.4 % → 86.0 % → 90.8 % → **93.7 %** |

Per region, Graphite, mean difference now (before): header 2.42 (18.49), rail 0.83 (3.95), channel strips 0.84
(12.19), Master 0.75 (10.73), Sections menu 1.63 (27.05). Each folder holds the overlay (50/50 blend), the heatmap
(black equal, red to white large), the side-by-side and the metrics: [Graphite](compare-graphite/metrics.md),
[Midnight](compare-midnight/metrics.md), [Silver](compare-silver/metrics.md). Figma, native and heatmap in one image:
[main-mixer-figma-native-heatmap.png](main-mixer-figma-native-heatmap.png). Native captures: [captures](captures/)
(`*-bridge.png` now, `*-before.png` with the bridge off).

Changed since `b272bde`:
* Text is filled from glyph outlines at Figma's positions, with the baseline on a whole design pixel as in Figma's own
  glyph geometry. The 1.4 times heavier ink reported earlier came from JUCE's glyph cache and is gone.
* M / S / R and the Master knob are drawn on Figma's half-pixel boxes.
* Fixed colours in Midnight and Silver come from Figma's frames 7:1570 and 7:2610 (Silver: icon inks, knob pointer,
  Master bar, flat meter segments). They were token blends before. The selected rail icon uses the same ink as the others.
* The fader cap's shadow is no longer cut off on the right, and the gaps between lit meter segments are as dark as Figma's.

What the heatmap still shows (see [DESIGN_BRIDGE.md](../../DESIGN_BRIDGE.md#remaining-measured-differences)): mostly
text. Figma's file reports an Inter variable font with weight and slant axes only, which points to Inter 3; the app
bundles Inter 4.0. Its letter spacing differs, by 1 to 2 px over the project name and timecode. Anti-aliasing of edges
and shadows makes up the rest.

## Performance (no regression)

The workload matches the approved UI evidence: `--audit-ui <folder> --callback`. It renders every page at several
sizes and scales. Then it runs 10 s of a synthetic 32-channel callback with the UI idle, and 10 s while full-window
renders run, at 64, 128 and 256 frames. The configurations ran alternately for three rounds:
* base `fa7dfb1`
* the bridge `5fa74e4`
* `5fa74e4 --design-bridge off`

The script is [tools/design-bridge/perf-ab.ps1](../../../tools/design-bridge/perf-ab.ps1), and the raw results are in
[perf-ab.json](perf/perf-ab.json).

| Measure | base `fa7dfb1` | bridge | bridge off |
|---|---|---|---|
| Process CPU for the run, rounds 1-3 | 57.4 / 56.3 / 56.7 s | 59.2 / 58.4 / 55.7 s | 57.9 / 55.7 / 57.5 s |
| Peak working set, rounds 1-3 | 265.1 / 264.9 / 278.2 MB | 262.1 / 272.0 / 276.9 MB | 263.9 / 263.4 / 261.0 MB |
| Callback p99, 64 frames, idle / rendering (round 1) | 0.064 / 0.076 ms | 0.060 / 0.072 ms | 0.073 / 0.075 ms |
| Callback p99, 256 frames, idle / rendering (round 1) | 0.127 / 0.112 ms | 0.102 / 0.117 ms | 0.141 / 0.120 ms |
| Full-window renders at 150 % in 10 s, 64 / 128 / 256 frames (round 1) | 567 / 583 / 612 | 583 / 593 / 589 | 609 / 611 / 635 |
| Deadline misses, all rounds | 0 | 0 | 0 |
| Image cache after the audit | - | 1.36 MB, 92 entries ([file](perf/chrome-cache-bridge.txt)) | [file](perf/chrome-cache-bridge-off.txt) |

Reading:
* Mean CPU is 57.8 s with the bridge, 56.8 s on the base and 57.0 s with the bridge off; single runs of one
  configuration differ by up to 3.5 s. With the bridge the window rendered 2 to 5 % fewer frames than with it off.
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
