# Performance: corrective pass (`2d31fd1`) compared with `ba4f383`

Both executables came from clean `tools/build-windows.ps1` builds. They ran alternately on the same PC with the same workload: `--audit-ui <folder> --callback`.

The workload has two parts:
- The Mixer and every page at 1280 x 720, 1366 x 768 and 1920 x 1080, at 100 % and 150 %.
- 10 s of a synthetic 32-channel engine callback with the UI idle, then 10 s while full-window renders run at 150 %, at 64, 128 and 256 frames.

Process CPU time and peak working set come from the same runs (PowerShell `Start-Process`, working set sampled every 200 ms).

## Conditions

The PC was not idle. Other programs were running (another build with several compiler processes, a DAW and other applications), outside this work. The first pair of runs and one later run show callback spikes and deadline misses **in both builds, including while the UI was idle**, which points to the machine rather than to either build. Those runs are listed below but not used for the comparison. The table compares the two clean runs, one of each build.

| Measure | `ba4f383` (clean run) | `2d31fd1` (clean run) |
| --- | --- | --- |
| Callback p99, 64 frames, idle / rendering | 0.064 / 0.077 ms | 0.066 / 0.109 ms |
| Callback p99.9, 64 frames, idle / rendering | 0.105 / 0.122 ms | 0.136 / 0.164 ms |
| Callback p99, 128 frames, idle / rendering | 0.075 / 0.098 ms | 0.157 / 0.104 ms |
| Callback p99.9, 128 frames, idle / rendering | 0.124 / 0.166 ms | 0.207 / 0.177 ms |
| Callback p99, 256 frames, idle / rendering | 0.107 / 0.149 ms | 0.116 / 0.155 ms |
| Callback p99.9, 256 frames, idle / rendering | 0.167 / 0.241 ms | 0.171 / 0.280 ms |
| Worst callback, any block size | 0.330 ms | 0.641 ms |
| Deadline misses | 0 | 0 |
| Full-window renders at 150 % in 10 s (64 / 128 / 256) | 575 / 561 / 568 | 459 / 519 / 505 |
| Process CPU time for the whole run | 61.1 s | 71.7 s |
| Peak working set | 267.0 MB | 264.2 MB |

All runs (CPU time, peak working set; deadline misses over the six callback phases):

| Run | `ba4f383` | `2d31fd1` |
| --- | --- | --- |
| Pair 1, run 1 (disturbed) | 64.9 s, 256.6 MB, 14 misses | 98.6 s, 268.9 MB, 60 misses |
| Pair 1, run 2 (disturbed) | 116.0 s, 268.0 MB, 47 misses | 141.6 s, 254.7 MB, 224 misses |
| Pair 2, run 1 | 108.6 s, 265.6 MB, 0 misses | 71.7 s, 264.2 MB, 0 misses |
| Pair 2, run 2 | 61.1 s, 267.0 MB, 0 misses | 73.2 s, 263.6 MB, 71 misses (disturbed, also while idle) |

## Reading

- Memory is unchanged (about 264–267 MB peak).
- In the clean runs neither build missed a deadline, and p99 stays far below the 1.33 ms budget of a 64-frame block.
- The CPU-time and render-count differences are within the spread caused by the load on the PC (the same `ba4f383` executable took 61 s in one run and 109 s in another). The corrective pass draws slightly larger text and the same number of components, so a small increase in render cost is possible; this run cannot resolve it. A repeat on an idle PC is listed for Codex Local.

## Audio path

The corrective pass changes only message-thread code: layout (`resized`), painting, fonts, a mouse handler for the rack drag, test code and the capture tool. It changes no file in the audio engine. The rack drag first checks `canEditInserts()` (refused while playing, recording or with live inputs) and then calls the existing `Engine::reorderInsert`, the same call the Move up / Move down menu items use. The capture-only stand-in inserts exist only during `--capture-approved`, when no audio device is open. So the pass adds no audio latency, no callback allocation and no duplicate processing.

The callback is synthetic (no audio device), so it measures interference from UI work, not driver latency. Physical ASIO latency and the 128-channel performance qualification remain hardware and scale checks.
