# Phase 2 · Ultra-low-latency FOH and IEM

[Independent Phase 2 audit](PHASE2_INDEPENDENT_AUDIT.md) · `audit/phase2-independent` at `119d46b`. **Software NO-GO for unrestricted use.** The original Phase 2 report and CI describe the earlier checkpoint. PH2-01, show hardware, cross-platform requalification and the missing owner register remain open. Preserve both rollback branches and hold Phase 3.


Owner programme "Professional Corrective Development", Phase 2. Branch `phase2-ultra-low-latency`, created from
`phase1-audit` at `4936992` (code `78b769f`, 120/120 native groups). `phase1-audit` is unchanged and stays the rollback
checkpoint. Not merged into `main`, `development` or `release-candidate`; no release; no paid compute.

**Evidence class.** Every figure in this report is **simulated**: virtual or synthetic audio devices on a Linux cloud VM
and on hosted CI runners (Windows, macOS, Ubuntu). Nothing here has been heard or measured on a physical interface.
Phase 1 physical acceptance (HARDWARE_ACCEPTANCE §13) is still open. No FOH or IEM readiness is claimed.

## 1. Summary

| ID | What changed | Status |
| --- | --- | --- |
| P2-ARCH-01 | Ultra-low latency is the default architecture, not a mode to switch on. The clean Main path adds 0 samples at every buffer size (16-512); Broadcast processing never delays Main or monitor mixes | Verified (simulated) |
| P2-IEM-01 | Optional musician monitor mixes (up to 8): own sends and pans per channel, own level, mute, tap point, pre/post fader, own output pair; 0 samples added; never wait for Main or Broadcast compensation | Implemented, simulated |
| P2-LAT-01 | Per-plug-in and per-path latency inventory, warning when a latency plug-in is inserted on a FOH path (Keep / Bypass / Remove), one-click bypass, per-figure latency report, measured round trip | Implemented, simulated |
| P2-BUF-01 | 16 and 32 sample buffers offered; while a device runs only the driver's own sizes are offered; a driver that picks another size says so. Benchmark clamp 32 → 8 removed | Implemented, simulated |
| P2-GATE-01 | Phase 1 callback gate: the callback now waits up to min(¼ block, 250 µs) for a short structural edit instead of always outputting a silent block | Implemented, simulated |
| P2-PERF-01 | Deadline misses classified by cause (CPU-bound, pre-empted, mixed, allocation); thread CPU clock on all platforms; audio-thread allocation counter | Implemented, simulated |
| PH2-01 | Callback deadline misses on the show PC | **Still open**: classification tools added; physical cause not established |

## 2. Audio architecture changes

### 2.1 Main (FOH) path

Inspection of every native processor on the Main path (ToneDSP gate / 8-band EQ / de-esser / low-pass / transient /
saturation / clipper, StripDSP high-pass and compressor, MasterDSP limiter, AI Auto Mix gain) found **no algorithmic
latency**: all are sample-by-sample IIR or feed-forward, the Main limiter has no lookahead. Nothing was removed.

The Main path added latency is therefore only what plug-ins add:

- **Low latency** (default, unchanged): Main channel and bus effects that report latency are skipped, so FOH is
  sample-accurate to the input (0 samples). The insert warning (2.3) tells the operator so when such an effect is loaded.
- **Compensated**: the whole Main mix waits for the slowest Main path (existing PDC). Opt-in.
- **Main master rack**: effects there always run (existing behaviour, kept). Their latency always reaches FOH; the
  inventory lists it and the insert warning says so.

Measured (simulated impulse, Main to Out 1/2, `testPhase2MainLatency`): **0 samples at 16, 32, 64, 128, 256 and 512**
sample buffers, identical with Broadcast processing on, off, compensated, and with 2528 samples of Broadcast effects.

No extra buffer or copy was added on the Main path. The monitor-mix work reads values the channel loop already
computes (`lastPreGain`, the pre-fader processed channel signal) and adds nothing when no mix exists
(`monitorChannelFeeds` is false and the pointers stay null).

### 2.2 Musician monitor mixes (IEM)

`Source/MonitorMix.h`, engine members `iem*` in `Source/AudioEngine.h`, UI `Routing > Monitor mixes`
(`Source/Pages/MonitorMixPage.h`), project attributes (`Source/MonitorMixProject.h`).

- Optional. A new project has none, so Main and Broadcast workflows show no extra outputs. Up to 8 mixes; each starts on
  No output and writes nothing until a pair is chosen.
- Each mix: name, output pair, level, mute, tap (Channel = after channel EQ and dynamics, before inserts; or Input =
  trim and polarity only), pre or post Main fader; per channel a send (0 to +6 dB) and pan.
- **Latency: 0 samples added.** The mix is fed inside the same callback, from a tap before every plug-in insert, and is
  written to its output in the same block. It never waits for Main PDC (Compensated mode) or Broadcast PDC.
  Simulated: 0 samples with Main delayed 1024 samples by PDC and Broadcast at 516 (`testPhase2MonitorLatency`,
  `testPhase2PdcIsolation`).
- Output conflicts use the existing rules: a pair used by Main, Broadcast Master, an AUX, a Broadcast copy or the Control
  Room is refused, naming the user, and those refuse a monitor mix's pair. A pair the device lacks or with a disabled
  channel is refused.
- Ramps: send, pan and master level glide per block; removing a mix or a channel fades its send.
- **Hardware direct monitoring** is not exposed in a uniform way by ASIO, Core Audio or ALSA (each manufacturer has its
  own mixer software or control protocol). Pulse Studio does not hard-code any manufacturer. The UI says to use the
  interface's own control when zero-latency hardware monitoring is wanted; the software monitor mix is the universal path.
- Monitor mixes do not hear channel plug-in inserts (by design, so a latency plug-in can never delay a musician). Effects
  for in-ear mixes (reverb on vocals) are a later item.

### 2.3 Plug-in latency awareness (P2-LAT-01)

- `Engine::pluginLatencyInventory()`: every loaded effect with its reported latency, whether it is running, skipped by Low
  latency mode, bypassed, and which paths it delays (FOH, AUX buses, Broadcast only). "High" = 1 ms or more.
- After a plug-in is inserted into a Main channel, bus or the Main master, `insertLatencyAdvice` explains the effect on
  FOH and monitors and offers **Keep / Bypass it / Remove it**. Broadcast racks get no warning (Broadcast compensation is
  independent and never reaches FOH).
- Rack rows show "N samples (x ms, delays FOH | Broadcast only | track)".
- `bypassMainLatencyPlugins()` bypasses every running FOH effect that reports latency (one action, reversible per slot).
- Broadcast PDC is unchanged and stays independent: Broadcast plug-in latency never delays Main or monitor mixes
  (`testPhase2Isolation`).

### 2.4 Latency reporting

`Engine::latencyBreakdown()`, shown in Audio device > Diagnostics, the exported diagnostics report and the Routing
alignment card. Each figure is separate:

| Figure | Source |
| --- | --- |
| Buffer duration | block size / sample rate. Labelled "one audio block ... not the round-trip latency" |
| Hardware input / output latency | as reported by the driver (`getInputLatencyInSamples` / `getOutputLatencyInSamples`) |
| Internal processing, Main | 0 + Main plug-in latency that is running (master rack, or Compensated mode) |
| Internal processing, monitor mixes | 0 |
| Internal processing, Broadcast | 516 fixed (limiter 276 + dynamics lookahead 240) + Broadcast plug-ins when compensated |
| Plug-in latency | per-plug-in inventory above |
| Driver round-trip estimate | input + output reported + one buffer each way + internal; marked as an estimate |
| Measured round trip | **Measure round trip** button: plays a test signal on a chosen output pair and finds it on a chosen input pair by cross-correlation (cable loopback). "Not measured" until done |

The earlier hard-coded "Actual round trip: Not measured" line is now the real measured value when there is one.
Simulated loopback with a 300-sample delay was measured as 300 samples (6.25 ms at 48 kHz), confidence 20.3.

### 2.5 Buffer sizes (P2-BUF-01)

- Device panel offers 16, 32, 64, 128, 256, 512 (and larger) when no device runs; while a device runs, only the
  sizes the driver reports. If the driver opens with a different size than requested, a notice lists the sizes it offers.
- The benchmark no longer clamps to 32 (now 8..4096), so 16-sample results are real 16-sample results.
- `testPhase2SmallBuffers`: 16, 32, 64, 128, 256 give bit-identical output to 512 after the first-block ramps.

### 2.6 Structural editing gate (P2-GATE-01)

Phase 1 (P1-AUD-06) made the callback output one silent block whenever a structural edit held the gate. Phase 2 lets the
callback wait briefly for a short edit: it spins (with yield) up to min(25 % of the block period, 250 µs) and then
plays normally; only an edit still running after that gives the silent block. No lock, allocation or unbounded wait
was added. Simulated: a 20 µs edit gives audio after a wait of 17-158 µs on Linux; a long edit still gives exactly one
silent block (`testPhase2CallbackDeadline`); `testPhase1StructuralStall` and `testPhase1StructuralRecovery` still pass.

### 2.7 Performance instrumentation (P2-PERF-01, PH2-01)

`CallbackDeadline` measures per block the wall time and the audio thread's own CPU time
(`platform::threadCpuNanoseconds`: `CLOCK_THREAD_CPUTIME_ID` on Linux and macOS, `QueryThreadCycleTime` calibrated once
on Windows). Each miss is classified:

- **CPU-bound** (thread CPU ≥ 80 % of wall time): DSP, plug-ins or AI cost too much for the block.
- **Pre-empted** (< 50 %): the thread was not running: OS scheduling, driver, another thread, GUI, background work, VM.
- **Mixed** (between), and **with allocation** (the block allocated on the audio thread).

Shown in the diagnostics export and the benchmark JSON (`deadlineClassification`). In a VM, hypervisor steal time may be
counted as thread CPU, so "CPU-bound" can include steal; the show PC gives the authoritative split.

## 3. Measurements (simulated, Linux cloud VM, 48 kHz, Main + Broadcast both rendering)

Benchmark: `--benchmark --broadcast-mix --seconds=10`. Raw JSON in `docs/evidence/phase2/` and `/mnt/project-files/phase2/`.

### 3.1 Before / after (interleaved A/B, 3 runs each, medians)

| Config | phase1-audit mean | Phase 2 mean | CPU % of audio time (before / after) |
| --- | --- | --- | --- |
| 48 ch, 32 smp | 76.3 µs | 76.0 µs | 14.4 / 14.3 |
| 48 ch, 64 smp | 140.6 µs | 141.5 µs | 13.3 / 13.4 |
| 48 ch, 256 smp | 520.1 µs | 524.6 µs | 12.4 / 12.5 |
| 128 ch, 32 smp | 169.7 µs | 167.5 µs | 33.1 / 32.8 |
| 128 ch, 256 smp | 1131.3 µs | 1122.4 µs | 28.2 / 27.9 |

No regression, and no material DSP speed-up: Phase 2 did not make the DSP cheaper; it removed added latency paths,
added monitor mixes at near-zero cost when unused, and made small buffers usable and measurable.

### 3.2 Phase 2 matrix (single 10 s runs; % = callback time / block deadline)

| Config | mean | p95 | p99 | p99.9 | max | misses (cause) |
| --- | --- | --- | --- | --- | --- | --- |
| 48 ch, 16 smp | 44 µs (13.2 %) | 16.9 % | 19.1 % | 42.3 % | 99.9 % | 0 |
| 48 ch, 32 smp | 109 µs (16.3 %) | 22.1 % | 24.5 % | 30.2 % | 151 % | 1 (pre-empted) |
| 48 ch, 64 smp | 165 µs (12.3 %) | 19.8 % | 27.7 % | 39.7 % | 63 % | 0 |
| 48 ch, 128 smp | 319 µs (12.0 %) | 18.2 % | 19.7 % | 22.0 % | 45 % | 0 |
| 48 ch, 512 smp | 1010 µs (9.5 %) | 9.8 % | 10.3 % | 12.2 % | 20 % | 0 |
| 16 ch, 16 smp, 4 monitor mixes | 25 µs (7.5 %) | 10.7 % | 16.2 % | 28.9 % | 427 % | 2 (pre-empted) |
| 32 ch, 16 smp, 4 mixes | 37 µs (11.2 %) | 16.2 % | 21.5 % | 49.0 % | 252 % | 6 (5 pre-empted, 1 CPU) |
| 48 ch, 16 smp, 4 mixes | 52 µs (15.5 %) | 22.7 % | 32.6 % | 51.2 % | 512 % | 7 (6 pre-empted, 1 CPU) |
| 64 ch, 16 smp, 4 mixes | 65 µs (19.4 %) | 35.0 % | 48.1 % | 65.6 % | 593 % | 8 (pre-empted) |
| 128 ch, 16 smp, 4 mixes | 103 µs (31.0 %) | 35.6 % | 42.4 % | 58.9 % | 115 % | 1 (pre-empted) |
| 16-64 ch, 32 smp, 4 mixes | 43-100 µs (6-15 %) | ≤ 17 % | ≤ 20 % | ≤ 39 % | ≤ 150 % | 0-1 |
| 128 ch, 32 smp, 4 mixes | 179 µs (26.8 %) | 29.8 % | 36.9 % | 65.3 % | 287 % | 6 (4 pre-empted, 2 mixed) |
| 64 ch, 32 smp, 8 mixes, AI on | 102 µs (15.2 %) | 17.4 % | 18.7 % | 20.7 % | 28 % | 0 |
| 48 ch, 32 smp, AI on | 77 µs (11.6 %) | 13.7 % | 16.3 % | 31.5 % | 101 % | 1 (pre-empted) |
| 48 ch, 64 smp, 2 synthetic latency plug-ins | 160 µs (12.0 %) | 13.2 % | 14.0 % | 15.5 % | 21 % | 0 |
| 16 ch, 64 smp, 1 sandboxed plug-in | 282 µs (21.1 %) | 27.8 % | 41.5 % | 82.7 % | 219 % | 5 (4 pre-empted, 1 CPU) |
| 48 ch, 16 smp, 4 mixes, real-time thread, paced | 56 µs (16.9 %) | 24.1 % | 35.6 % | 100.7 % | 664 % | 31 (5 CPU, 20 pre-empted, 2 mixed; 66 late starts; probe saw 2.4 ms stalls) |
| 48 ch, 32 smp, 4 mixes, real-time thread, paced | 102 µs (15.3 %) | 23.5 % | 28.2 % | 82.7 % | 380 % | 13 (2 CPU, 9 pre-empted, 1 mixed; 32 late starts) |

Every run: **0 blocks allocating on the audio thread**, all output finite, resident memory growth ≤ 0.7 MB over the run.

Reading: average and p99 load leave large headroom down to 16 samples at 128 channels with monitor mixes. The misses
are dominated by pre-emption with late starts (the thread was not scheduled), matching the VM's multi-millisecond
stalls also seen by the scheduling probe; CPU-bound misses are few and isolated. These numbers say nothing about the
show PC; the PH2-01 matrix there (HARDWARE_ACCEPTANCE §14) decides which buffer is stable.

### 3.3 Internal latency (simulated impulse)

| Path | 16 | 32 | 64 | 128 | 256 | 512 |
| --- | --- | --- | --- | --- | --- | --- |
| Main (FOH), clean | 0 | 0 | 0 | 0 | 0 | 0 |
| Monitor mix | 0 | 0 | 0 | 0 | 0 | 0 |
| Broadcast (fixed) | 516 | 516 | 516 | 516 | 516 | 516 |

Physical round trip = hardware input + output latency + converter delay + one buffer each way; < 3 ms needs a 16 or
32 sample buffer and an interface with low converter/driver latency. It must be measured with the round-trip button.

## 4. Tests

12 new native groups (all in `--test-stems`; `--test-phase2` runs only these):
`testPhase2MainLatency`, `testPhase2MonitorLatency`, `testPhase2Isolation`, `testPhase2PdcIsolation`,
`testPhase2SmallBuffers`, `testPhase2CallbackDeadline`, `testPhase2AllocationSafety`, `testPhase2Workload`
(16-128 channels, monitor mixes, AI on/off), `testPhase2ChannelEdits` (add / remove channels and mixes while
processing), `testPhase2DeviceRecovery` (stop / restart, device change, buffer change), `testPhase2LatencyReport`,
`testPhase2MonitorPanel`.

Results: Linux 132/132 native (120 earlier groups unchanged + 12), `--test-phase1-audit` 7/7, CTest pass. CI run
49216548328 at `3a1ed00`: Windows, macOS and Ubuntu green, 132/132 native on each, CTest pass. Windows test
installer SHA256 `CB61C39D397AC110091FC45AE0D3511C76E953CFB92304B1E1E29664C8B24A8C` (unsigned).

CI fixes during Phase 2 (test-only): the gate test's releasing thread busy-waits 20 µs (a Windows `sleep_for` lasts a
timer tick, longer than the 250 µs budget); test lambdas heap-allocate `Main` (it embeds `Engine`, which with monitor
mix state no longer fits the 1 MB Windows main-thread stack in `testAiAutoMix`); the allocation-count check uses an
explicit `operator new` call (clang removes a `new`/`delete` expression pair).

## 5. Remaining limitations

1. All evidence is simulated. Physical FOH and IEM latency, the measured round trip and deadline behaviour on the show
   PC are not yet known (HARDWARE_ACCEPTANCE §14).
2. Effects on the Main master always run; their latency always reaches FOH (warned, not prevented).
3. Monitor mixes have no effects of their own and do not hear channel inserts.
4. Hardware direct monitoring is not controlled from Pulse Studio (no uniform driver API).
5. PH2-01 stays open. The VM cannot reproduce the show PC's scheduling; the classification shows what kind of miss it
   is once run there.
6. No DSP speed-up; CPU cost is unchanged from Phase 1.
7. A monitor mix without an output pair (or on a pair the device lacks) does no processing and shows no meter, so
   it cannot be pre-listened before it is assigned.
8. The "153 recorded feedback requirements" are not in the repository; [FEEDBACK_TRACEABILITY.md](FEEDBACK_TRACEABILITY.md)
   holds the P1 and P2 rows.

## 6. Physical acceptance

Run sheet: [PHASE2_HARDWARE_PROCEDURE.md](PHASE2_HARDWARE_PROCEDURE.md); checklist: HARDWARE_ACCEPTANCE §14.
