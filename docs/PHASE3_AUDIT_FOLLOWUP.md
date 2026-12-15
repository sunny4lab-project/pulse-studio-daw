# Phase 3 corrective audit follow-up

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — This earlier report describes the baseline. The newer performance report records the retained revisions and rejected experiments.

**Phase 4 recommendation — NO-GO pending performance qualification.** Recording development has not started. This is a stricter recommendation than the earlier software-only GO at `913f9af`. The crash-safe workload still misses audio deadlines, and its late responses increased substantially. No physical driver, console, IEM or broadcast chain has been certified.

## Source and scope

All changes are on `audit/phase3-independent`. The base and audit refs both resolved to the requested Phase 3 checkpoint before the first sandbox edit. The integrated branch includes concurrent work. No merge to main, release, paid runner request or rollback branch change was made by this follow-up.

| Revision | What changed |
| --- | --- |
| `dc3f2a7f6830cacd061a37be31a24d064b6eed7c` | Phase 3 base. The preceding [native job logs](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49402064629) supply the original 138 test names. The base changed only documentation from that run. |
| `6b9b571969467389dd07b96677016993d979b6f2` | Absolute wait deadline and shared payload ownership, with stale, delayed and unresponsive helper checks |
| `03d7ae8a5a6a8412fa356b5a491c458f95c72ed8` | Concurrent typed source, Broadcast, Settings and regression changes |
| `171540714306a093bc8246f96b947d1c6ccefde8` | Concurrent latency preview and stage profiling |
| `913f9af04973fe5df1d06bd01bfdeeee7e48b652` | Concurrent adaptive callback budget and native screenshot support |
| `6a6d3c2358d939fe7b63c0519decf239ef5b5bb5` | Earlier report and evidence checkpoint |
| `dd6ea3a6d28acd9712002d5ab1e3d8840ae834e2` | Restore 4096 input range, keep old preset wire values, separate menu commands and flag missing stereo sides |
| `dbc218ae330f02cdf4f5da54234251cc19fce003` | Interactive legacy source review, sidechain validation and Broadcast routing lock checks |

## Confirmed defects and changes

* A stale wake could restart the entire wait interval. The callback now supplies its entry timestamp. Nested budgets can only shorten the current deadline. Every poll checks the same upper bound, with a smaller per-effect cap. Non-realtime waits receive only the time left. The device path uses bounded active polling. Polling consumes CPU and the OS can still preempt the thread.
* Two alternating audio buffers shared a single frame count and parameter mailbox. A timeout previously allowed writes while a helper could still be reading. Only one request may own the payload. Its release acknowledgment is acquired before publishing again. Outstanding requests immediately yield delayed dry effect audio or silent instrument audio. No late wet sample is mixed into the next block. The fallback ring covers up to 4096 samples. The helper remains in a separate process. Existing crash and delay tests remain active. No new callback locks or dynamic containers were added.
* At the base, a physical span above 256 disabled instrument rendering. Physical 257 and instrument 1 left could resolve to the same index. Typed text now records physical ordinal or rack slot and side. The callback maps these into disjoint ranges. Hardware identity is relative to the current driver's physical channel order. Aliases are display names. A driver that renumbers its own channels needs a patch review.
* The intermediate 1024-input cap would lose higher physical assignments. The final range covers 0–4095 physical and 4096–4111 rack sides. The v2t preset codec swaps the previous rack range with the new tail on both encode and decode. Existing v2 and v2t presets retain their earlier interpretation. Selector tests include 666, 1100 and 4096 inputs. A synthetic callback separately exercises input 1025. At 666 inputs Broadcast choice 999 previously invoked Shared. Main choice 5000 could invoke Settings. Advanced left and right actions could also overlap. These menu ranges are now separate.
* Independent Broadcast can select a rack directly. Shared Main remains a separate selection. A missing right side now marks the Broadcast patch unavailable. No fader, insert or output path was merged. IEM input taps use the same resolved source table.
* The old integers 256–271 cannot uniquely identify an instrument or physical input. Interactive project load asks per ambiguous assignment before applying the project. Cancel discards the staged decisions. Save a reviewed copy to retain typed IDs. Headless loads, legacy routing presets and standalone scene imports still use the old instrument convention. Inspect those before live use. The tests exercise decision logic, including cancellation, independently of the native prompt.
* Settings can detach and resize while the main workspace remains usable. Insert latency is assessed after preparation. In Compensated mode affected Main inserts start bypassed for operator review. Cached values are specific to rate and block size. Unseen plugins and runtime latency changes still require measurement.

## Performance evidence

[Final source CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49443411058) succeeded on all three runners. Each had 147 distinct native PASS names, with all 138 baseline names present and nine additional Phase 3 groups. CTest passed on each platform. Release drafting was skipped. The intermediate range-only run was superseded by this build.

Standard synthetic benchmark, 32 channels, 256 frames at 48 kHz, one test plugin per channel, AI off, 20 seconds of audio. Durations are approximate, converted from logged percentages of a 5.333 ms period. CPU is process CPU time relative to audio duration. This is a separate workload from the paced helper stress case below.

| Runner and job log | p99 ms | p99.9 ms | Max ms | Misses | CPU | Peak RSS MB | Blocks allocating |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [build (ubuntu-24.04)](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49443411058/job/152198629919) | 0.325 | 0.411 | 0.438 | 0 | 7.10% | 18 | 0 |
| [build (windows-latest)](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49443411058/job/152198630271) | 1.027 | 4.443 | 31.407 | 4 | 12.89% | 19 | 0 |
| [build (macos-latest)](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49443411058/job/152198630394) | 1.363 | 3.541 | 12.585 | 3 | 9.54% | 67 | 0 |

Windows classified its four misses as preemption. macOS recorded two CPU-bound and one mixed miss. Ubuntu recorded none. At 128 channels with a 32-frame buffer, Main, Broadcast and four IEM mixes, the separate unpaced workload recorded 0, 1 and 5 misses respectively in the table's runner order. These hosted VMs do not establish a hardware deadline guarantee.

On each platform, the single hung helper consumed about 2.67 ms on the first block, then 0.01 ms or less on each of the next four. Two hung helpers together consumed 3.73 ms on the first block. The synthetic stale-wake test advances a controlled clock to the exact deadline. Worst crashing-instrument callbacks were 2.72, 2.73 and 2.77 ms. Crash-safe delay compensation stayed at 104 samples before and after the crash on each runner. The source clamps the adaptive fraction to 40–70%. A test log string still references the older 25% floor.

Impulse checks at 16, 32, 64, 128, 256 and 512 frames measured 0 added samples on Main and the monitor path and 516 on Broadcast (10.75 ms at 48 kHz). The 64-sample compensated insert was held bypassed pending acceptance. The detached Settings regression exercised all 13 categories, workspace switching, resize, dock and close, with 187, 101 and 135 simulated blocks respectively, zero gated blocks and zero device stops.

[Archived test names and selected measurements](evidence/phase3-audit/followup-ci.txt) include each runner separately.

### Earlier stress evidence

The [Linux VM measurements](evidence/phase3-audit/benchmark.md) compare the base with `913f9af`. They predate the final menu, migration and range corrections. In the unpaced 16-channel, 64-frame, one sandbox insert per channel scenario, p99 fell from 966 to 760 µs, p99.9 from 1590 to 960 µs and maximum from 4898 to 2647 µs. CPU went from 33.33% to 30.68%, end RSS from 19876 to 20168 KiB. Misses totaled 21 and 16 over three runs.

In four paced runs, deadline misses fell from 129 to 90 while late helper blocks rose from 5963 to 15679. These are different counters. A single callback may have several late effects. The adaptive budget reserves time for downstream DSP but increases audible fallback risk. The AI plus Broadcast workload also showed a repeatable mean CPU-time increase. The show-PC cause is unresolved. Do not infer zero dropouts from a regression pass.

## Native evidence and next checks

[Native Linux screenshots](evidence/phase3-audit/screenshots/) were captured for the earlier `913f9af` UI under Xvfb. They cover [Broadcast](evidence/phase3-audit/screenshots/PulseStudio-P3A-Broadcast-InstrumentSources-1360.png), [detached Settings](evidence/phase3-audit/screenshots/PulseStudio-P3A-SettingsWindow-InputConfiguration-760x480.png) and [concurrent mixer access](evidence/phase3-audit/screenshots/PulseStudio-P3A-MainWindow-WhileSettingsDetached-1360.png). No final-revision desktop capture was possible in this disconnected workspace. No physical test was run.

Before Phase 4, repeat the paced sandbox and AI plus Broadcast comparison on the intended system, record both deadline misses and late helper blocks, and verify migration decisions and the output paths in [the acceptance checklist](HARDWARE_ACCEPTANCE.md). The earlier Ubuntu `testControlRoom` failure at line 136 concerns opening and matching the two recorded lengths. The logs do not establish which condition failed. Preserve the assertion and collect both files on recurrence.
