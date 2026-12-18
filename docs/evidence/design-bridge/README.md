# Pulse Design Bridge evidence: Main Mixer checkpoint `18df710`

| Item | Value |
|---|---|
| Source revision | `18df7105f533b43801791dd5c7d1576ccd1cc661`, branch `claude/project-thread-gvv20s`, not modified (`--build-info`) |
| Base | `phase4a-approved-ui` `d2317e1` (the approved UI Figma pass `fa7dfb1` plus its evidence) |
| Build | local Windows, MSVC 19.44 Release x64, `tools/build-windows.ps1`, JUCE 8.0.11. No hosted CI: every pushed commit carries `[skip ci]` |
| Executable | `Documents\PulseStudio-builds\18df7105f5\dist\Pulse Studio.exe`, SHA-256 `CC6298A873746F96ABE3DB1210D8B17340B1AA4A40E6B8A2AE4394128FA008A2` (checked again after the build) |
| Installer | not built |
| Figma design | file `2P6PJve2OqNedRqRsSneHM`, snapshot `513a23b5`, Inspector supplement `fc50fcc5`, extracted 2026-12-18 |
| Generated files | `py -3 tools/design-bridge/generate.py --check` passes (no stale output) |

## Regression tests

| Run | Result |
|---|---|
| `tools/build-windows.ps1` (bridge on, the default) | ctest passed, `--test-asio` passed, `--test-stems` 168 of 168 groups ([log](tests/native-tests-bridge-on.log), [manifest](build-manifest.md)) |
| `--test-stems --design-bridge off` | 168 of 168 groups ([log](tests/native-tests-bridge-off.log)) |
| `--test-approved-ui` and `--test-ui-correction` (bridge on) | passed; the layout audit over 15 sizes and scales x 3 banks finds 0 layout faults ([log](tests/ui-tests-bridge-on.log)) |

Three test expectations changed with the design, not with behaviour (`Source/Main.cpp` `testUnifiedMixer`): the Figma
strip is 116 px on a 118 px pitch (2 px gap, was 4), the Master is the strip width plus 17 px (Figma 133 px), and the
check that the Broadcast strip equals the Main strip runs only with the bridge off, because this checkpoint converts the
Main Mixer only. The test logs say so on each run.

## Control bindings

`--ui-latency` clicks the real mute, solo and fader controls of 11 strips through the window's ComponentPeer (the same
path as mouse input) with audio and AI Mix Live running, and checks the engine and the screen after every click.

| | Bridge on | Bridge off |
|---|---|---|
| Screen / engine mismatches | 0 | 0 |
| Clicks without effect | 0 | 0 |
| Mixer click to repainted window, p50 / p95 / max | 0.53 / 1.03 / 2.68 ms | 0.57 / 1.03 / 1.28 ms |
| Full Mixer repaint, p50 | 0.01 ms | 0.01-0.02 ms |

[bridge on](probe/ui-latency-bridge.txt), [bridge off](probe/ui-latency-bridge-off.txt). Header, rail, Sections and
Inspector controls are the same components as before; `testApprovedUi` and `testUiCorrection` drive every Sections item
and toolbar action from the menu.

## Visual comparison with Figma (1672 x 941, same content)

`tools/design-bridge/compare.py`: the Figma render of the frame against `--capture-approved` (Main Mixer with Sections
open, synthetic sample content), before (`--design-bridge off`, the earlier approved drawing) and with the bridge.

| Theme | Mean diff before → bridge | Pixels >32 | Coarse 1/8 | Edge IoU |
|---|---|---|---|---|
| Graphite | 10.10 → **3.88** | 7.44 % → 2.88 % | 7.83 → 3.40 | 48.9 % → **89.9 %** |
| Midnight | 11.70 → **3.58** | 9.38 % → 2.91 % | 9.10 → 3.09 | 49.0 % → **90.2 %** |
| Silver | 14.64 → **3.60** | 11.29 % → 3.93 % | 10.46 → 2.69 | 51.4 % → **86.0 %** |

Per region (Graphite): header 18.38 → 3.99, rail 3.95 → 0.86, channel strips 13.08 → 5.98, Master 11.74 → 5.43,
Sections menu 26.74 → 3.03 mean difference. Each folder holds the overlay (50/50 blend), the heatmap (black equal, red to
white large), the side-by-side and the metrics: [Graphite](compare-graphite/metrics.md),
[Midnight](compare-midnight/metrics.md), [Silver](compare-silver/metrics.md).

What remains in the heatmap is content, not chrome: fader caps follow the engine's dB law while the frame's caps are
illustrative, meter levels, the timecode, the Master pan knob and the Sections row that the native menu keeps (see the
deviations in [DESIGN_BRIDGE.md](../../DESIGN_BRIDGE.md)). The Inspector comparison is not a pass mark: the Figma
Inspector frame uses Graphite and different sample content (plug-in names, source and bus), and this checkpoint converts
its chrome only.

Captures: [captures/](captures/) (bridge and before, Main Mixer, Sections, Inspector, all three themes, and 1024 x 768
at 125 %, 1366 x 768, 1920 x 1080 at 150 %, 2560 x 1440). Under 1400 px the header falls back to the earlier approved
layout, which fits narrow windows.

## Performance (no regression)

Same workload as the approved UI evidence: `--audit-ui <folder> --callback` (every page at several sizes and scales, then
10 s of a synthetic 32-channel callback with the UI idle and 10 s while full-window renders run, at 64, 128 and 256
frames). Base `fa7dfb1`, bridge `18df710`, and `18df710 --design-bridge off`, run alternately, four rounds
([tools/design-bridge/perf-ab.ps1](../../../tools/design-bridge/perf-ab.ps1)).

| Measure | base `fa7dfb1` | bridge | bridge off |
|---|---|---|---|
| Process CPU for the run, rounds 1-4 | 53.7 / 54.3 / 60.5 / 56.0 s | 52.8 / 54.6 / 76.2 / 55.9 s | 54.7 / 54.9 / 75.9 / 54.6 s |
| Peak working set, rounds 1-4 | 262.0 / 255.2 / 266.1 / 260.5 MB | 270.7 / 276.2 / 266.9 / 266.5 MB | 265.1 / 267.8 / 262.7 / 260.7 MB |
| Callback p99, 64 frames, idle / rendering (round 1) | 0.104 / 0.068 ms | 0.074 / 0.071 ms | 0.079 / 0.072 ms |
| Callback p99, 256 frames, idle / rendering (round 1) | 0.201 / 0.135 ms | 0.170 / 0.120 ms | 0.202 / 0.127 ms |
| Full-window renders at 150 % in 10 s, 64 frames (round 1) | 564 | 570 | 563 |
| Runs with deadline misses | 1 of 4 (134 misses, max 39.7 ms, round 4) | 1 of 4 (3 misses, max 5.3 ms, round 1) | 0 of 4 |
| Bridge image cache after the audit | - | 1.38 MB (98 entries) | 0.95 MB |

Reading: CPU, callback percentiles and render rate are the same within run-to-run noise. Round 3 ran while the PC was
busy (all three configurations show raised CPU). The deadline misses came from other load on the PC: the base build had
the largest burst, in the same workload. Peak memory is within about 10 MB of the base, inside the spread of earlier runs
(256-274 MB). An earlier bridge build used about 70 MB more, because the cache held whole strip and Inspector panel images
per size and scale; flat panels are now nine-slice templates and the cache is bounded at 24 MB as well
([chrome-cache-bridge.txt](perf/chrome-cache-bridge.txt)).

The bridge changes only message-thread painting and layout. No audio-engine file changed, so it adds no audio latency,
no callback allocation and no duplicate processing. The callback is synthetic (no device): physical ASIO latency and
128-channel load stay hardware checks.

## Not covered here

- Physical display scaling on the show PC and owner visual approval.
- Broadcast mixer, Arrangement and the other pages: unchanged in this checkpoint, waiting for acceptance.
- macOS and Linux builds: not run (no hosted builds by rule). The bridge is plain JUCE and C++17; nothing is
  Windows-specific, but this is not verified.
- Independent verification by Codex Local.
