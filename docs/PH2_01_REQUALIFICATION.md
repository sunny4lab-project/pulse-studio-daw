# PH2-01 performance qualification

**Phase 4 remains on hold.** The results below are for synthetic devices. A physical show-computer trial is still required.

## What changed

The baseline is `92d4e244d5a75eebe81c085489d13e42ff979d3f` on `audit/phase3-independent`. The measured source is `97d0918099859b97e8dc2258c06e015b4e4036c5`. Both descend from the requested Phase 3 base `dc3f2a7f6830cacd061a37be31a24d064b6eed7c`.

* Shutdown previously signaled the response doorbell even though the helper was listening on the request doorbell. It now signals the correct object. The existing bounded idle wait can still run to its timeout if the request counter has not changed.
* Added tests for polling versus sleeping, nested deadlines, period changes, and both channels of the dry fallback across a history wrap. The deadline-expired test passes 40 consecutive blocks without publishing another request. The existing IPC protocol and delay history are retained.
* The reserve for downstream work still decays by a factor of 0.995 per block. The estimate is discarded on a change of callback period. The old estimate could restrict helpers at the new block size even when no such load had been observed there. The helper fraction stays within 40–70%. The original absolute deadline, one outstanding request, crash isolation and PDC remain in place.
* An additional DSP test compares samples for all 256 EQ band masks and copied filter states. The final channel EQ and Broadcast signal path are unchanged from the baseline.

## Rejected experiments

Commit `fa6d40fc65028de576c3b0bfee4ec8b12b5f1fd8` recovered the helper budget earlier after single spikes and optimized active EQ bands and Broadcast peak metering. In the short sandbox trial late inserts fell from 14,347 to 10,080, but missed callbacks rose from 127 to 147. In four 30-second pairs the misses rose from 224 to 288. In two series of AI plus Broadcast trials with the order reversed, misses totaled 46 on the base and 89 on the experimental build. These experiments did not isolate causation. The faster recovery and DSP changes were withdrawn before final qualification. [Exploratory evidence](evidence/phase3-audit/ph2-01/exploratory/) is kept separate. In that directory, after and second refer to the experimental build.

A second candidate, `47aba7ac016208c9b89a259af58fecac68fc9d0e`, removed a redundant response wake during real-time polling and changed the dry history to contiguous copies. At 64 frames it recorded 584 misses against 296 in the base and 54,211 late insert blocks against 28,415. Independent scheduling probe stalls of 1 ms or longer also increased from 216 to 368. Eight shorter pairs again showed more misses (332 vs 259) and late inserts (29,245 vs 23,340). The exact cause was not isolated. Both changes were withdrawn. [Second candidate evidence](evidence/phase3-audit/ph2-01/rejected-ipc/) identifies this build as verified in the long comparison and in the short raw data, and as after in the short CSV. These labels identify experimental executables only.

## Final verification

Local Release build with Clang 19 and JUCE 8.0.11 on Linux, four CPU equivalents available to the container. CTest passed 1/1. All 147 [native groups](evidence/phase3-audit/ph2-01/native-linux.txt) matched the preceding audit by name. Nine [native screenshots](evidence/phase3-audit/screenshots/) regenerated with Xvfb matched the existing PNGs byte for byte. [SHA-256 manifest](evidence/phase3-audit/ph2-01/captures.sha256).

The 128-frame impulse test measured 0 samples added to Main and monitors and 516 on Broadcast (10.75 ms at 48 kHz). Crash-safe compensation measured 104 samples before and after failure. The crashing instrument reached 2.83 ms on a high-priority thread without realtime privileges. A hung helper used 2.68 ms on the first block and 0.00 ms at the logged precision on each of the next four. Settings processed 191 blocks with no gated blocks or device stops during navigation, detaching and docking.

These are device-free measurements. They exclude converter and driver latency.

[CI run 49465097683](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49465097683) passed CTest and all 147 distinct native groups on each platform. No earlier group was missing. Release drafting was skipped. The standard CI scenario uses 32 channels, 256 frames at 48 kHz, one test effect per channel, AI off, 20 seconds of audio and a 5.333 ms callback period. Durations below are converted from the logged percentages.

| Runner | p99 ms | p99.9 ms | Max ms | Misses | Process CPU | Peak RSS MB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Windows](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49465097683/job/152271523138) | 0.459 | 0.523 | 0.531 | 0 | 6.95% | 19 |
| [Ubuntu](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49465097683/job/152271523626) | 0.429 | 0.447 | 0.458 | 0 | 7.20% | 19 |
| [macOS](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49465097683/job/152271523914) | 1.401 | 2.819 | 71.301 | 1 | 9.01% | 67 |

The macOS runner classified its miss as preemption. No runner reported a block with callback allocations. The standard scenario is separate from the paced helper workload below.

## Local paired trials

Each comparison alternated the order of the two executables, using four runs per revision. Both builds ran on the same machine without a concurrent local build. The AI test used 32 channels, 128 frames, AI plus Broadcast, 60 seconds of audio per unpaced run. The sandbox test used 16 channels with one crash-safe insert each, 64 frames, 30 seconds paced per run and a 1 ms scheduling probe. All runs used 48 kHz and stage profiling. The remaining buffer sizes were tested once each with the same paced settings on the final revision.

| Workload | Callbacks | Mean µs | p99 µs | p99.9 µs | Max µs | Misses | Late inserts | CPU % | End RSS KiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 64 frames, 30 s base | 90000 | 410.2 | 921.7 | 2449.9 | 12270.7 | 395 | 39342 | 34.93 | 17790 |
| 64 frames, 30 s retained | 90000 | 384.3 | 910.5 | 2602.4 | 21295.7 | 341 | 27761 | 32.5 | 17718 |
| AI + Broadcast base | 90000 | 205.8 | 427.6 | 1005.1 | 14370.9 | 22 | 0 | 9.83 | 15204 |
| AI + Broadcast retained | 90000 | 209.8 | 446.4 | 1500.2 | 24792.0 | 17 | 0 | 10.0 | 15140 |
| 128 frames, retained | 11250 | 523.3 | 1802.5 | 3453.4 | 7658.6 | 20 | 1958 | 23.61 | 17652 |
| 256 frames, retained | 5625 | 671.9 | 2154.5 | 3910.9 | 13372.7 | 1 | 152 | 15.92 | 17780 |
| 512 frames, retained | 2813 | 992.0 | 2672.3 | 5881.8 | 11896.8 | 1 | 10 | 12.48 | 17892 |

Times and resource values are medians of the per-run statistics, except maximum, which is the single worst callback. Counts are totals. CPU is host process CPU relative to audio duration. RSS is host memory at the end of the run. Helper processes are excluded from both. Late insert counts measure individual fallback blocks, so several may occur within one callback. Misses count callbacks whose elapsed time exceeded one buffer period. Neither count measures a physical audio dropout directly.

At 64 frames the retained build recorded fewer late inserts and fewer missed callbacks overall. Its p99.9 and maximum were worse. The fourth pair accounts for most of the drop in total misses. The separate scheduling probe also recorded fewer stalls of at least 1 ms (206 against 271). These observations do not prove a repeatable speedup. The reserve reset only applies on a period change, and the shutdown fix applies outside active processing.

The stage profiler observed helper waits in 320 missed callbacks on the retained build. A wait during a miss does not prove that IPC caused it. The AI workload had no helper waits and still missed deadlines. It also had a worse p99.9 than the baseline. No measured callback allocated in the retained or baseline trials.

The 256- and 512-frame runs each missed one deadline. At 512 frames there were still ten late inserts. No tested buffer size passed a zero-miss, zero-fallback criterion. Keep PH2-01 open and Phase 4 on hold. Repeat with the intended interface, actual driver scheduling and a recorded external loopback before approving an operating buffer size. The [hardware checklist](HARDWARE_ACCEPTANCE.md) includes period changes, startup, helper recovery and output isolation.

[Raw results](evidence/phase3-audit/ph2-01/long-raw.json) · [Paired trials](evidence/phase3-audit/ph2-01/paired-long.csv) · [Buffer sweep](evidence/phase3-audit/ph2-01/buffer-sweep.csv)

## Reproduction

Build each revision in Release with the same compiler and JUCE version. Run in separate output directories or move PulseStudio-benchmark.json after every run. For the buffer sweep substitute 128, 256 and 512 in the second command. The first and last AI pairs started with the base. The sandbox pairs used the opposite order.

```sh
"Pulse Studio" --benchmark --seconds=60 --channels=32 --block=128 --ai --broadcast-mix --profile
"Pulse Studio" --benchmark --seconds=30 --channels=16 --block=64 --plugins=1 --sandbox --paced --profile --probe
```
