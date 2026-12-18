# Pulse Design Bridge evidence: Main Mixer design freeze `b272bde`

| Item | Value |
|---|---|
| Source revision | `b272bdeec13c5c9c01a8fd4b357a3f2728fc290f`, branch `claude/project-thread-gvv20s`, not modified ([manifest](build-manifest.md)) |
| Previous checkpoint | `18df710` (first Main Mixer proof of concept) |
| Base | `phase4a-approved-ui` `d2317e1` (the approved UI Figma pass `fa7dfb1` plus its evidence) |
| Build | local Windows, MSVC 19.44 Release x64, `tools/build-windows.ps1`, JUCE 8.0.11. No hosted CI: every pushed commit carries `[skip ci]`, and the GitHub Actions API lists 0 runs for the branch |
| Executable | `Documents\PulseStudio-builds\b272bdeec1\dist\Pulse Studio.exe`, SHA-256 `D0D12B772F6A24D67A7A02A68625C9D866D9F06444103D79B18F7807EC4E69D7` |
| Installer | not built |
| Figma design | file `2P6PJve2OqNedRqRsSneHM`, snapshot `513a23b5`, Inspector supplement `fc50fcc5`, extracted 2026-12-18. Figma was not changed |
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
  -4.2 dB), the inverse mapping returns the same dB, and the engine gain still follows the slider value in dB.

## Control bindings

`--ui-latency` clicks the real mute, solo and fader controls of 11 strips through the window's ComponentPeer (the same
path as mouse input) with audio and AI Mix Live running, and checks the engine and the screen after every click.

| | Bridge on | Bridge off |
|---|---|---|
| Screen / engine mismatches | 0 | 0 |
| Clicks without effect | 0 | 0 |
| Mixer click to repainted window, p50 / p95 / max | 0.04 / 0.32 / 0.51 ms | 0.26 / 0.61 / 1.02 ms |
| Full Mixer repaint, p50 | 0.01 ms | 0.01 ms |

[bridge on](probe/ui-latency-bridge.json), [bridge off](probe/ui-latency-bridge-off.json).

## Visual comparison with Figma (1672 x 941, same content)

`tools/design-bridge/compare.py`: the Figma render of frame 4:60 against `--capture-approved` (the Main Mixer with
Sections open). The capture's sample content now copies the frame: Keys and Pastor armed, Snare and Lead soloed, each
strip's lit meter segments, the channel colours, the Master levels and timecode 00:00:00:00. "Before" is
`--design-bridge off` (the earlier approved drawing) with the same content.

| Theme | Mean diff: before → `18df710` → **now** | Pixels > 32 now | Edge IoU: before → `18df710` → **now** |
|---|---|---|---|
| Graphite | 9.69 → 3.88 → **1.76** | 1.08 % | 48.3 % → 89.9 % → **96.2 %** |
| Midnight | 11.31 → 3.58 → **1.51** | 1.07 % | 48.5 % → 90.2 % → **96.4 %** |
| Silver | 14.47 → 3.60 → **1.76** | 1.77 % | 51.4 % → 86.0 % → **90.8 %** |

Per region, Graphite, mean difference now (before): header 3.51 (18.49), rail 0.86 (3.95), channel strips 1.57
(12.19), Master 1.30 (10.73), Sections menu 3.00 (27.05). Each folder holds the overlay (50/50 blend), the heatmap
(black equal, red to white large), the side-by-side and the metrics: [Graphite](compare-graphite/metrics.md),
[Midnight](compare-midnight/metrics.md), [Silver](compare-silver/metrics.md). Native captures:
[captures](captures/) (`*-bridge.png` now, `*-before.png` with the bridge off; `main-mixer-864x648@100-bridge.png`
shows the narrowest header with the window buttons).

What the heatmap still shows (see [DESIGN_BRIDGE.md](../../DESIGN_BRIDGE.md#remaining-measured-differences)):
* Text weight. Glyph sizes and positions match Figma to about 1 px, but JUCE's software rasteriser puts about 1.4
  times as much ink on light text on a dark ground as Figma's renderer. This is most of what is left in the header and
  the Sections menu. The bundled font is Inter 4.000 (static Regular and SemiBold).
* Half-pixel edges. Figma places some boxes on half pixels, for example the M / S / R buttons. Components sit on whole
  pixels, so one anti-aliased edge column differs.
* Silver: the Silver reference frame is from the earlier approved-UI pass, and the Master and strip edges differ more
  (edge IoU 88-89 % in those regions).

## Performance (no regression)

The workload matches the approved UI evidence: `--audit-ui <folder> --callback`. It renders every page at several
sizes and scales. Then it runs 10 s of a synthetic 32-channel callback with the UI idle, and 10 s while full-window
renders run, at 64, 128 and 256 frames. The configurations ran alternately for four rounds:
* base `fa7dfb1`
* the bridge `b272bde`
* `b272bde --design-bridge off`

The script is [tools/design-bridge/perf-ab.ps1](../../../tools/design-bridge/perf-ab.ps1), and the raw results are in
[perf-ab.json](perf/perf-ab.json).

| Measure | base `fa7dfb1` | bridge | bridge off |
|---|---|---|---|
| Process CPU for the run, rounds 1-4 | 53.9 / 54.4 / 55.9 / 54.7 s | 53.5 / 53.7 / 53.6 / 53.6 s | 54.2 / 54.8 / 54.5 / 55.1 s |
| Peak working set, rounds 1-4 | 265.0 / 261.6 / 268.7 / 263.2 MB | 275.4 / 279.7 / 271.6 / 264.4 MB | 263.4 / 261.4 / 260.7 / 261.2 MB |
| Callback p99, 64 frames, idle / rendering (round 1) | 0.058 / 0.064 ms | 0.060 / 0.063 ms | 0.059 / 0.067 ms |
| Callback p99, 256 frames, idle / rendering (round 1) | 0.142 / 0.116 ms | 0.164 / 0.101 ms | 0.157 / 0.112 ms |
| Full-window renders at 150 % in 10 s, 64 / 128 / 256 frames (round 1) | 575 / 581 / 571 | 585 / 591 / 577 | 587 / 578 / 581 |
| Deadline misses, all rounds | 1 (round 1, max 4.0 ms) | 0 | 0 |
| Bridge image cache after the audit | - | 1.42 MB, 101 entries ([file](perf/chrome-cache-bridge.txt)) | [file](perf/chrome-cache-bridge-off.txt) |

Reading:
* CPU, callback percentiles and render rate are the same within run-to-run noise.
* Peak memory is 1 to 18 MB above the base. That is within the spread of earlier runs (256-280 MB). The cache is
  bounded at 24 MB.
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
