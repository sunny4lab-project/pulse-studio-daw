# Performance: approved UI (`ba4f383`) compared with `951eb99`

Both executables came from clean `tools/build-windows.ps1` builds. They ran one after the other on the same PC with the same workload: `--audit-ui <folder> --callback`.

The workload has two parts:
- The Mixer and every page at 1280 x 720, 1366 x 768 and 1920 x 1080, at 100 % and 150 %.
- 10 s of a synthetic 32-channel engine callback with the UI idle, then 10 s while full-window renders run at 150 %.

Each build ran twice. The table shows the second run. The first runs gave the same picture.

| Measure | Baseline `951eb99` | Approved UI `ba4f383` |
| --- | --- | --- |
| Callback p99, 64 frames, idle / rendering | 0.082 / 0.067 ms | 0.085 / 0.075 ms |
| Callback p99.9, 64 frames, idle / rendering | 0.189 / 0.141 ms | 0.131 / 0.163 ms |
| Callback p99, 128 frames, idle / rendering | 0.099 / 0.083 ms | 0.112 / 0.088 ms |
| Callback p99.9, 128 frames, idle / rendering | 0.211 / 0.156 ms | 0.205 / 0.147 ms |
| Callback p99, 256 frames, idle / rendering | 0.174 / 0.112 ms | 0.175 / 0.121 ms |
| Callback p99.9, 256 frames, idle / rendering | 0.306 / 0.150 ms | 0.245 / 0.219 ms |
| Worst callback, any block size | 0.421 ms | 0.359 ms |
| Deadline misses | 0 | 0 |
| Full-window renders at 150 % in 10 s (64 / 128 / 256) | 529 / 531 / 523 | 566 / 511 / 507 |
| Process CPU time for the whole run (two runs) | 54.3 / 54.0 s | 53.0 / 53.2 s |
| Peak working set (separate sampled run) | 285.4 MB | 273.1 MB |

The differences are within run-to-run noise, in both directions. The approved UI does not touch the audio callback. All of its state is read on the message thread:
- Sections visibility.
- The appearance palette.
- The Live bank, which reads meters and writes `dcaGain` / `dcaMute` the same way the existing Stage DCA controls do.

The callback is synthetic (no audio device), so it measures interference from UI work, not driver latency. The following remain hardware and scale checks:
- Physical ASIO latency.
- The 128-channel performance qualification.
