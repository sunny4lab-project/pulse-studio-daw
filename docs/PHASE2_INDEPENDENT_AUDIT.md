# Phase 2 independent audit

**Decision — software NO-GO for unrestricted low-buffer operation.** Keep the corrective branch for controlled testing. The clean paths and deterministic isolation checks pass. Deadline overruns and late sandbox responses remain reproducible. PH2-01 stays open. No physical FOH, IEM or production approval. Phase 3 remains on hold.

| Record | Revision |
|---|---|
| Phase 1 rollback | `phase1-audit` · `4936992e1ff79ca50b26ceff565036272de42484` |
| Phase 2 rollback and audit base | `phase2-ultra-low-latency` · `d4d4e317e78413d7014ae381d4b923ecc28d0ccb` |
| Prior source | `3a1ed008c0aace5cf5526690a76d4de0e52d77a7` · identical Source, tests and CMake to the audit base. Run 49216548328 belongs to that revision. |
| Corrective source | `audit/phase2-independent` · `119d46b9a17674a14f41cddad7afe14779502ba3` |

Remote rollback references verified unchanged. No merge, release, paid CI or new controls for activation. Evidence below comes from a Linux cloud machine, Clang 19 Release, JUCE 8.0.11, Xvfb, virtual devices and synthetic inputs. No physical interface or licensed show chains were available.

## Findings and disposition

| Severity | Finding | Correction or remaining exposure |
|---|---|---|
| P0 | Calibration passed a constant false to the live guard. An empty selection could fall back to the first pair. The probe shared the normal render path. | Calibration now takes exclusive use of the physical buffers, clears other channels, skips the mixers and recorders, checks conflicts and aborts on a device generation change. The UI requires explicit pairs and warns that all programme audio pauses. Hardware patching is beyond software control. |
| P0 | PH2-01, callback overruns | Still open. No buffer size certified. See timing evidence and [physical run sheet](PHASE2_HARDWARE_PROCEDURE.md). |
| P1 | Main master always processed delayed effects. Rack latency over the alignment budget could display zero. The device page summed parallel plug-ins. | Main master follows Main mode. Low latency skips nonzero reported delay, including a changed runtime report. Compensated preserves the effect and serial master delay outside alignment rings. The report uses longest parallel arrival plus serial stages. |
| P1 | Escape on the three-button warning mapped to removal. Existing projects could sound different after the policy correction. | Keep is the cancel action. Delayed master slots get a project-open notice. A stale dialog checks the instance. Bypass and removal require an explicit choice. No bypass flag or project schema migration for the low-latency policy. |
| P1 | An unavailable IEM pair disabled accumulation and meters. Recycling a mix could ramp from old sends. Custom slot reuse ignored IEM owners. | Separate mix processing from physical writes. Reset ramps on reuse and protect custom targets. No default IEMs or new AUX outputs. |
| P1 | Gate yielded to a potentially lower-priority editor. Diagnostics excluded gate wait, instrument rendering, logical routing and IEM work. | Single acquisition attempt. Normal edits stay on the block boundary. A held gate produces counted silence and retains editor ownership. Outer telemetry now covers those stages. |
| P2 | Driver estimate accepted one missing direction. Same-name restarts could retain a measurement. External-insert capacity rejected long cable measurements. | Require both positive reports for an estimate. Check device epoch, rate, buffer, compensation and path delays. Separate the 4,096-sample insert limit from physical correlation. |

## Signal paths and evidence

- **Main** — Physical channel unpacking and logical output binding map pointers into this callback. Input trim and polarity, ToneDSP gate, EQ, de-esser, low-pass, transient, saturation and clipping, StripDSP high-pass and compressor, fader smoothing, DCA, AI gain and pan operate on current samples. Filter phase and gain envelopes can change the waveform. They introduce no queued block. Insert scratch and dry recovery copies, bus buffers in graph order, playback summing, master rack, master gain, zero-lookahead sample limiter, safety clamp and mono/custom folding all complete in this block. Meters, spectrum and recording taps do not feed a delayed copy back into the dry path.
- **Intentional delay** — Reverb and delay rings are parallel wet returns. Arrangement read-ahead and track FX belong to playback. In Compensated mode channel, bus, key, playback, arrangement and send alignment use prepared delay lines. An impossible Main plan fails closed while Broadcast continues. Only reported delay is knowable for third-party code. Parallel 512 and 128 plus serial 96 and 4,800 reported 5,408 samples. Bypassing the last master slot restored 608. The separate impulse case measured 608 and then zero after explicit bypass.
- **Broadcast** — Independent dry inputs, channel and bus racks and Quality compensation, dynamics lookahead 240 and true-peak limiter 276 at 48 kHz. A/V offset is separate. The Phase 1 paired engines exercised 208 changed blocks in each direction including mutes, levels, processing, outputs, channel changes and faults. Broadcast master and copy stayed bit-identical during Main changes. Main and AUX stayed bit-identical during Broadcast changes.
- **Monitors** — Input tap uses trim and polarity. Channel tap uses processed pre-gain samples ahead of inserts. Pre-fader ignores FOH fader and mute. Post follows fader, mute, solo, DCA and AI. Independent levels and pans, route collisions, deletion, reuse, custom routing and XML round trip were exercised. With no usable Main path the channel tap can fall back to trimmed input. No separate IEM insert chains. The interface's own mixer can provide hardware-direct monitoring. JUCE has no uniform control for this and double monitoring can cause comb filtering.
- **Measured in software** — At 16, 32, 64, 128, 256 and 512 samples the 48 kHz impulses arrived at Main +0, monitor +0 and Broadcast +516. Main and monitor maximum difference versus the 512 reference was zero. Monitor remained +0 with Main +1,024 and with 2,528 samples of Broadcast effects. Monitor edits left both masters, a copy and AUX bit-identical for 96 blocks. FOH and Broadcast edits left the pre-fader monitor bit-identical for 80 blocks. The eight-mix test exercised simultaneous unassigned meters and alternating pan. Physical eight-pair operation remains pending.
- **Round trip** — Buffer duration = frames / rate. Driver estimate = input + output + relevant internal delay, with plug-in delay already included. The fixture gave 333 for 111 + 222 at a 256-frame buffer. A missing direction suppresses the estimate. The cable measurement is raw I/O, independent of mix DSP. It recovered 300 samples (6.25 ms) and 5,120 samples, with the latter still rejected for an insert. Correlation searches lags 0–47,999 samples. A conflict introduced after start aborted without a burst. Device or timing changes require remeasurement. No result here measures a physical converter or PA.

## Callback safety

At 48 kHz the deadlines are 333.33, 666.67 and 1,333.33 µs at 16, 32 and 64 frames. The previous loop budgeted 83.33, 166.67 and 250 µs before rendering. A yield can resume after the budget. [Isolated gate test](evidence/phase2-audit/gate.csv) extracted both actual methods, held the gate and timed 2,000 denials per size. Old means were 84.38, 171.04 and 256.10 µs. Maxima were 309.98, 1,729.48 and 4,540.87 µs. New means were about 0.03 µs. This measures acquisition only. Immediate denial can silence a short collision that previously recovered. It prevents a priority-dependent wait. A prolonged hold can silence multiple callbacks.

The 400 ms handoff and 2 s refusal apply to the editor. Prepared structures are adopted at the boundary. Removed channels and racks move to editor-owned holders for retirement. The Phase 1 tests injected stalls, saw no overlapping structural changes, and recovered without a callback restart. The explicit heap probe counted zero new/delete events in steady, concurrent edit and monitor mutation checks. It does not cover arbitrary C allocators, OS calls or helper processes.

Remaining risk includes JUCE transport synchronization and synchronous sandbox IPC. The helper path copies request/response buffers, spins or waits for a response, and can fall back to dry audio or instrument silence. A late response for a prior sequence can cause another wait with the original budget. The gate fix does not guarantee a sandbox deadline. Inspect per-request elapsed time and scheduler traces before qualifying sandbox chains. No test establishes universal lock freedom or click-free bypass, deletion and unplug transitions.

## Performance and PH2-01

[Full matrix with microsecond percentiles](evidence/phase2-audit/matrix.csv) · [raw JSON and scripts](evidence/phase2-audit/) · [summary](evidence/phase2-audit/summary.txt)

The original evidence contains 30 interleaved, 13 before and 27 after JSON reports. Recomputing medians from the 30 files gave 76.34 → 76.05 µs at 48/32, 140.56 → 141.53 at 48/64, 520.07 → 524.63 at 48/256, 169.69 → 167.45 at 128/32 and 1,131.27 → 1,122.41 at 128/256. The original changes largely added routing, diagnostics and optional sends. They retained sample processing in two mixers, lookahead, analysis, per-slot checks and dry safety copies. Removing an algorithmic delay does not reduce these costs. The new code snapshots monitor tap selection per block, skips a redundant input/trim/gain pass for channels already sent when no input taps exist, and avoids repeated inactive meter writes. Active sends still require accumulation and the channel-tap scratch buffer. Dry fault recovery and both independent processors were retained.

**Separate interleaved comparison.** Three runs per build, five seconds of synthetic audio each, AI and test inserts off, native processing and both masters on. Median of per-run means, process CPU time as a percentage of audio duration, and median end RSS / growth in KiB. Each cell goes from base to corrected.

| Channels / frames / mixes | Callback µs | CPU % | End RSS | Growth | Misses across three runs |
|---|---:|---:|---:|---:|---:|
| 48 / 32 / 0 | 81.26 → 84.07 | 15.70 → 16.24 | 14276 → 14164 | 180 → 180 | 23 → 58 |
| 48 / 32 / 4 | 82.92 → 82.00 | 15.90 → 15.82 | 14296 → 14416 | 176 → 176 | 38 → 74 |
| 128 / 16 / 8 | 118.11 → 117.72 | 45.17 → 46.03 | 14900 → 14852 | 296 → 296 | 714 → 414 |
| 128 / 256 / 4 | 1437.39 → 1348.59 | 35.61 → 33.31 | 15888 → 15988 | 76 → 76 | 7 → 4 |

No consistent speedup. The 48/32 no-monitor case worsened, and the four-monitor case missed more often despite a slightly lower mean. These comparisons include process input generation and telemetry. They do not isolate DSP cycles. Short-run memory deltas partly include touched benchmark sample arrays. No long-duration leak conclusion follows.

**Broad screen.** Each binary ran 64 scenarios at 48 kHz for four seconds of audio per scenario. Every combination of 16/32/48/64/128 channels and 16/32/64/128/256/512 frames ran with filters, EQ, dynamics, sends, limiter, analysis and both mixers. Plain has AI off and no monitors or test inserts. Loaded adds AI, four mixes and one in-process synthetic unity effect per channel. Three paced probe runs used 48 channels, AI, eight monitors and one insert per channel. One 16/64 run used two monitors and sandboxed gain effects. These are representative host workloads. Real show plug-ins remain untested. The screens overlapped other test or build work on the shared four-CPU quota host. Use the separate interleaved runs for comparison.

| Corrected case | Mean µs | P95 | P99 | P99.9 | Max | Misses | CPU / low CPU / mixed | Probe overlap |
|---|---:|---:|---:|---:|---:|---:|---|---:|
| Paced 16 | 72.54 | 117.05 | 306.00 | 1912.26 | 4247.70 | 102 | 97 / 1 / 1 | 10 |
| Paced 32 | 119.08 | 184.12 | 370.18 | 1465.51 | 3703.10 | 12 | 12 / 0 / 0 | 2 |
| Paced 64 | 241.03 | 378.06 | 881.48 | 4883.59 | 21803.83 | 17 | 13 / 4 / 0 | 1 |
| Loaded 128 / 16 | 119.84 | 180.40 | 270.29 | 527.15 | 2134.83 | 61 | 52 / 2 / 3 | — |

Each broad screen timed 260,250 callbacks. Outer misses were 898 → 502. Internal classifications were 667 → 436 CPU-heavy, 102 → 20 low CPU share, 14 → 19 mixed, zero unknown clock. The outer stopwatch includes telemetry overhead and the baseline scope omitted whole stages. Respectively 115 and 27 outer misses have no matching internal count. No detected callback heap calls or gated silence in the matrix. End RSS peaked across runs at 17,504 → 17,404 KiB and largest warm-to-end growth was 380 → 404 KiB. The sandbox run had 1,216 → 314 late responses, even though the corrected outer callback missed zero deadlines in that case. Late processing can change what is heard.

CPU-heavy means thread CPU ≥80% of elapsed time. Low share means <50%, which includes waiting. Busy spins can count as CPU. A probe overlap indicates coincidence, not causation. In the supplied paced 16-frame trace only one of 31 misses overlapped a probe stall. Here ten of 102 overlapped. The virtual host does not establish Windows driver, power, DPC/ISR or show-load causes. Repeat on the show computer with controlled power plans and timestamped traces. See [acceptance §14](HARDWARE_ACCEPTANCE.md).

## Regression and limits

- [Corrected Linux Release](evidence/phase2-audit/corrected.log) passed **132/132** in one run including all 12 Phase 2 and seven Phase 1 audit groups. [CTest](evidence/phase2-audit/ctest.log) passed 1/1. The crash simulation measured 3.62 ms worst with a 5.33 ms deadline. No realtime thread privileges were available for that test.
- Baseline reruns each passed 131/132. The [first](evidence/phase2-audit/baseline-first.log) lacked a writable crash marker. A private writable profile fixed that. The [second](evidence/phase2-audit/baseline-second.log) and [third](evidence/phase2-audit/baseline.log) exceeded the unchanged crash-test threshold of 4.8 ms at 7.01 and 6.00 ms. An intermediate development build also exceeded it at 5.59 ms. A later pass cannot close this risk.
- [Phase 2](evidence/phase2-audit/asan-ubsan-p2.log) and [Phase 1](evidence/phase2-audit/asan-ubsan-p1.log) passed under AddressSanitizer and UndefinedBehaviorSanitizer with leak detection, exit 0, no sanitizer diagnostics. Instrumentation covered Main.cpp including the engine and test headers at -O0. JUCE and Platform objects were reused from Release. Sanitizer timings are excluded. No ThreadSanitizer or physical driver coverage.
- Phase 1 to Phase 2 retained all 120 unique native test names and added 12. Prior dedicated test headers and tests/ were unchanged. Reviewed heap placement of Main, explicit operator new and the 20 µs releasing thread with up to five retries. The retry test could mask intermittent contention. This branch replaces the short-wait expectation with deterministic editor ownership, counted rejection and next-block signal assertions. It changes the default master expectation to zero while retaining the compensated 608-sample assertion. No timing limit was relaxed.
- Follow-up includes Windows/macOS builds, real project and plug-in recall, manual dialog and keyboard checks, monitoring transitions and prolonged stress. Advice is shown after a plug-in loads. The individual inventory indicates eligibility under current policy, not proof a muted or disconnected channel rendered audio. Hardware direct routing and physical wiring must be checked manually. The full 153-item owner register is absent. [Traceability](FEEDBACK_TRACEABILITY.md) covers the supplied requirements only.

To reproduce, build each revision with CMake Release and JUCE 8.0.11. Copy the executables as `before` and `final` into a scratch directory with the evidence scripts and a working X display. Use `bash native.sh final corrected`, `bash matrix.sh before pre`, `bash matrix.sh final post`, `bash paired.sh` and `python summary.py`. Run gate.py from the repository root with both commits available. The raw files include config, CPU, RSS, deadline classifications and histogram summaries. The measured source and binary hashes identify this run.
