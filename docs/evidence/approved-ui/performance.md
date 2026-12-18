# Performance: Figma pass (`fa7dfb1`) compared with `2d31fd1`

Both executables came from clean `tools/build-windows.ps1` builds. They ran alternately on the same PC with the same workload: `--audit-ui <folder> --callback`.

The workload has two parts:
- The Mixer and every page at 1280 x 720, 1366 x 768 and 1920 x 1080, at 100 % and 150 %.
- 10 s of a synthetic 32-channel engine callback with the UI idle, then 10 s while full-window renders run at 150 %, at 64, 128 and 256 frames.

Process CPU time and peak working set come from the same runs (PowerShell `Start-Process`, working set sampled every 200 ms). The previous comparison (`2d31fd1` against `ba4f383`) is in `performance-2d31fd1.md`.

## Conditions

Other programs were running on the PC (a DAW, a browser and other applications), outside this work. All four runs were clean this time: no deadline misses in either build.

| Measure | `2d31fd1` run 1 / run 2 | `fa7dfb1` run 1 / run 2 |
| --- | --- | --- |
| Callback p99, 64 frames, idle | 0.077 / 0.073 ms | 0.072 / 0.078 ms |
| Callback p99, 64 frames, rendering | 0.086 / 0.073 ms | 0.082 / 0.071 ms |
| Callback p99, 128 frames, idle / rendering | 0.113 / 0.111, 0.102 / 0.093 ms | 0.105 / 0.117, 0.108 / 0.088 ms |
| Callback p99, 256 frames, idle / rendering | 0.153 / 0.164, 0.185 / 0.131 ms | 0.191 / 0.141, 0.187 / 0.129 ms |
| Worst callback, any block size | 0.621 / 0.625 ms | 0.516 / 0.526 ms |
| Deadline misses | 0 / 0 | 0 / 0 |
| Full-window renders at 150 % in 10 s (64 / 128 / 256) | 507 / 509 / 502, 515 / 519 / 516 | 507 / 515 / 520, 523 / 521 / 517 |
| Process CPU time for the whole run | 56.9 / 55.1 s | 54.8 / 54.6 s |
| Peak working set | 266.3 / 273.8 MB | 261.7 / 256.4 MB |

## Reading

- No deadline misses. p99 stays far below the 1.33 ms budget of a 64-frame block, and the two builds are within run-to-run noise of each other.
- CPU time and render rate are the same within noise. Peak working set is about 10 MB lower, also within the spread of earlier runs.

## Audio path

This pass changes only message-thread code: the Plugin Manager navigation and list (`Pages/PluginBrowser.h`), header layout (`UI/HeaderBar.h`), the Settings margins (`Main.cpp` `resized`), a capture-only level list in the Arrangement dock (`Pages/ArrangementMixer.h`, empty except during `--capture-approved`), tests and the capture tool. No audio-engine file changes. So it adds no audio latency, no callback allocation and no duplicate processing.

The callback is synthetic (no audio device), so it measures interference from UI work, not driver latency. Physical ASIO latency and 128-channel performance stay hardware and scale checks.
