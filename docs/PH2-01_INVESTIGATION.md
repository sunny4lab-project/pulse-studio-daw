# PH2-01 — Intermittent audio callback deadline misses

**Status: Open.** Do not close until physical acceptance evidence exists (see "Acceptance").
Branch `ph2-01-callback-timing`, based on `release-candidate` `3ebe3ee`. `main` (`6478b8c`)
and `release-candidate` are unchanged.

## Summary (2026-12-10)

| # | Finding | Kind | Status |
|---|---|---|---|
| 1 | Sandbox helper skipped the first block after every Prepare (thread start-up race) | Confirmed defect, reproduced | **Fixed** (`16b0843`), regression test added |
| 2 | The show-PC benchmark runs the callback loop unpaced on the normal-priority message thread, not on a realtime thread like a driver callback | Measurement limitation | New `--realtime`/`--probe`/`--raw` modes; not yet run on the show PC |
| 3 | An unpaced realtime loop hits OS realtime throttling (Linux: ~50 ms once per second) | Benchmark artefact found and prevented | `--realtime` implies `--paced` (`547a06f`) |
| 4 | AI Auto Mix on vs off: no consistent difference in over-deadline counts (synthetic, VM) | Synthetic result | Show PC still to measure |
| 5 | Live engine reported only peak and miss count for real device callbacks | Telemetry gap | p50/p99/p99.9, longest callback, start-interval peak and late starts now in Export diagnostics |
| 6 | Show-PC High performance plan: 3–244 misses vs Balanced clean | Observation (earlier runs) | Not explained; candidates below |

No common root cause for the show-PC misses is established. Finding 1 explains the intermittent
`testSandboxTimeline` failure at `Main.cpp:271` (`lateBlocks()!=0` on the first block) and dry
first blocks after every device restart with crash-safe hosting. It does not explain the
in-process benchmark misses on the show PC.

## 1. Sandbox first-block race (fixed)

`Worker::run()` (helper process) began with `seen = shared->request`. `Prepare` stops and
restarts the helper's audio thread and replies as soon as the thread has been created. If the
host rang for its next block before the new thread reached its first line, the thread recorded
that request as already seen and waited for the next one. The host waited its full budget,
counted the block late and passed it through dry.

Fix: start from the last answered request (`shared->response`). A request pending at thread start
is processed at once; the protocol already handles stale requests (double-buffered slots,
the host compares the sequence number).

Effects of the defect: one dry (unprocessed) block, a late count and a wait of up to the block
budget after every `prepareToPlay` of a sandboxed effect — device start, buffer-size change,
Arrangement render start. In the test it is the `lateBlocks()!=0` assertion at `Main.cpp:271`.

Evidence (`docs/evidence/ph2-01/sandbox-first-block-race.txt`): new check in `testPluginSandbox`
(40 × Prepare then one block, Offline policy so scheduling noise cannot fail it). Before the
fix 2 of 9 runs failed on Linux (up to 2 of 40 first blocks dry); after it 15 of 15 runs passed
(600 cycles, none dry), and CI Windows/macOS/Ubuntu passed the check.

## 2–3. Benchmark method

`showpc-check.ps1` runs `--benchmark` unpaced on the JUCE message thread at normal priority.
A real ASIO/WASAPI callback runs on a high or realtime-priority driver thread once per buffer
period. A normal-priority thread that never sleeps is exposed to every scheduler decision
(E-core placement on hybrid CPUs like the i9-12900HK, priority boosts of other threads, power
management), so its misses are not necessarily misses a driver callback would have.

New options:

- `--realtime`: loop on a realtime-priority thread (report says `realtime`, or `high` if refused),
  paced to the buffer period.
- `--probe`: a same-priority thread sleeping 1 ms at a time records late wake-ups; the report
  counts over-deadline callbacks that overlap a probe stall ≥ 1 ms (points at OS/driver/power
  management rather than DSP).
- `--raw=FILE`: every measured callback (start, duration, % of deadline) as CSV, plus the stalls.
- Sandboxed runs report how many blocks effects answered late (dry).

First matrix attempt (kept in `docs/evidence/ph2-01/linux-rt-unpaced-throttled/`): realtime and
unpaced. Every run showed a ~35–50 ms callback once per wall-clock second, at every buffer size
and channel count. Cause: Linux realtime throttling (`sched_rt_runtime_us` 950000 of 1000000),
which stops a realtime thread that never sleeps for 50 ms each second. A driver callback is never
in that state, so `--realtime` now implies `--paced`.

## 4. Synthetic Linux matrix (not physical)

Revision `547a06f`, binary SHA-256 `d19329ec…d00d1`, 4 vCPU Intel Xeon 2.3 GHz container
(shared VM), 48 kHz, one in-process test effect per channel, live-mix load. Full table:
`docs/evidence/ph2-01/linux-matrix/summary.md`; JSON and stdout alongside; per-callback CSVs
in the project files archive `ph2-01-linux-raw-2026-12-10.tar.xz`.

- Compute headroom is large: p50 5–13 % of the deadline for 32 and 64 channels at every buffer
  size, p99 8–33 %. 64 samples with 64 channels: p50 ≈ 12 %.
- Misses come from multi-millisecond stalls (max 3–73 ms) that do not scale with the workload,
  so they cost more at small buffers: 64 samples 25–54 misses per run, 256+ samples 0–5.
  On this VM most of them do not overlap a probe stall on another core, consistent with vCPU
  preemption. This VM cannot answer whether the show PC has such stalls.
- AI Auto Mix off/on, over-deadline callbacks per pair: unpaced 64 ch/64: 25 vs 45; paced
  realtime 64 ch/64: 54 vs 53; 32 ch/128: 6 vs 19; 64 ch/128: 19 vs 27; 32 ch/256: 5 vs 2.
  No consistent direction; p50/p99 unchanged. The earlier 64-sample concern stays open for the
  show PC.
- Crash-safe hosting (32 helpers, paced realtime, 256): p50 ≈ 25 %, p99 ≈ 74 % of the deadline,
  11–12 misses per 30 s. Cross-process round trips use a large share of the budget; at 64 channels
  sandboxed it will be tighter still. Not changed in this round.
- Resident memory growth ≤ 0.3 MB per run.

## 5. Live callback telemetry

`CallbackDeadline` now keeps a 1 % histogram (0–300 %), the longest callback in µs and the
interval between callback starts. A start more than 1.5 periods after the previous one counts
as a *late start*: the driver or OS delayed the callback even if Pulse Studio's processing was
short. Export diagnostics (Audio devices page) now lists callbacks measured, p50/p99/p99.9,
longest callback, peak start interval and late starts. These are the figures to record during
the physical test workload. DSP test `testCallbackDeadline` covers the histogram and intervals.

## 6. Show-PC hypotheses still to test (High performance worse than Balanced)

None is confirmed. Each can be separated with the new tools on the show PC:

1. **Message-thread benchmark vs driver priority** — compare `message` and `realtime` rows of
   `tools/ph2-01-matrix.ps1` under both power plans.
2. **Thermal / power limits** of the i9-12900HK under a sustained unpaced single-core load
   (High performance holds higher clocks): compare unpaced and paced rows; note if misses
   cluster late in a run (`overDeadlineAtSeconds`, raw CSV).
3. **DPC/ISR latency** (Wi-Fi/Bluetooth were on): misses that overlap probe stalls; confirm with
   LatencyMon during the run.
4. **Hybrid-core scheduling**: record whether misses disappear on the realtime thread.

## What runs next on the show PC (needs the person at DESKTOP-12KUPVM)

1. Build or install `ph2-01-callback-timing` (CI artefact of the run that passes).
2. `powershell -ExecutionPolicy Bypass -File tools\ph2-01-matrix.ps1` once on Balanced and once on
   High performance (≈40 min each). Nothing opens a device or changes settings.
3. Physical workload with the real interface at 64/128/256/512/1024 where the driver offers them,
   32 and 64 channels, AI Auto Mix off/on, real plugins as used in the show: 10 minutes each,
   listen for dropouts, then Export diagnostics. Record driver name/version, interface, firmware,
   plugin names/versions, buffer and power plan.

## Acceptance (unchanged)

No missed callback deadlines or audible dropouts during the agreed physical test workload, with
stable memory and documented driver, hardware, plugin and buffer configurations. Synthetic
results above are not acceptance evidence.
