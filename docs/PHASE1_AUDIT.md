# Phase 1 independent technical audit (P1-AUDIT)

Status: **audit complete; Phase 1 NO-GO for completion at 89f7475. The corrected branch `phase1-audit` (final safety
correction `78b769f`, §12) is ready for physical acceptance ([PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md),
HARDWARE_ACCEPTANCE.md §13).** Not production-ready until that passes. Phase 2 has not been started. Nothing was merged, released or signed.

| Item | Value |
| --- | --- |
| Audited revision | `phase1-corrective-independent-mixers` `89f7475c6f0787c4b310ca25158d53aacab2c53e` |
| Audit / corrective branch | `phase1-audit`, created from that exact revision |
| Corrective commits | `269e3bb` (fixes + audit tests), then this report, the doc updates and one more audit assertion (Main alignment fault) on the same branch |
| Platform of all measurements | Linux VM, 4 vCPU Xeon 2.1 GHz, 15 GB, JUCE 8.0.11, Release build, `xvfb` |
| Evidence class | **Simulated** throughout (virtual / synthetic drivers in-process). No physical interface was available. |

The audit did not rely on the Phase 1 completion report: every claim was rebuilt and rerun, and new tests were written
against the audited engine before any fix (three of them fail on 89f7475, see §3).

## 1. Summary of findings

| ID | Severity | Finding | Status |
| --- | --- | --- | --- |
| P1-AUD-01 | **High** | An Auto Sync / Selective Sync Broadcast counterpart keeps the input its Main channel had **when the counterpart was created**. In the normal console workflow (Add channel, then choose its input, or change a Main input later) the counterpart stays on "no input", so **Broadcast is silent while Main has the microphone**: the owner's original symptom, reproduced on a simulated 48 x 48 ASIO-style interface. `patchChannel` and the Mixer strip input selector never propagated the input, although the sync setting "inputs" is on by default. | **Fixed** in 269e3bb |
| P1-AUD-02 | Medium | Assigning (or moving) the Broadcast Master output while the programme runs writes the already-running programme at full level from the first sample: a step / click on the transmitted output. With arming removed, assignment is the new "go on air" action, and the ramp that arming used to give implicitly was lost. Measured: first 4 samples at 100 % of programme level. | **Fixed** in 269e3bb (1.4 % after the fix; ramps over one block) |
| P1-AUD-03 | Low | The on-air guard (`onAir()`) only looked at the Broadcast Master. With the Master on No output but a Broadcast copy on a physical output, latency-mode changes, channel-selection changes and insert measurement (all controlled engine restarts) were allowed and interrupted the transmitted copy; the restart also resets the Broadcast limiter, dynamics and A/V delay line. | **Fixed** in 269e3bb (copies count as on air; messages mention copies) |
| P1-AUD-04 | Medium | **Owner decision needed.** Legacy migration moves AUX 1's output pair to the Broadcast Master even when AUX 1 had sends. In old builds the Broadcast feed switch was never saved and started off, so in most saved sessions that pair actually carried the **AUX 1 send mix** (e.g. a monitor or IEM feed). After upgrade it carries the Broadcast programme instead; AUX 1 keeps its sends but has no output. The load notes say so (not silent), but a performer's monitor feed changes content. Safer alternative: when AUX 1 had sends, keep AUX 1 on its pair and set the Broadcast Master to No output, with a note. | **Closed: owner decision 2026-12-13** — keep: the pair goes to the Broadcast Master (load notes report it) |
| P1-AUD-05 | Low (test quality) | `testIndependentMixers` says each input carries its own frequency; the virtual device feeds **the same sine** on every live input, so its "source change" isolation steps cannot detect a wrong source. The copy test in `OutputTests.h` lost its first-block "ramps in from silence" assertion, and `testBroadcastInventory` sets `broadcastMasterApplied` directly to avoid a ramp. No test was skipped or disabled. | Covered by the new audit groups (distinct frequencies per input; copy and Master ramps); original tests left as they are |
| P1-AUD-06 | Medium (pre-existing, Phase 12) | `runAtBlockBoundary` waited 400 ms for the audio thread and then ran the structural edit on the message thread with no guard (and ran it at once when the device reported stopped). A callback stuck in a block, or a driver resuming, could read the channel list while it changed. Reproduced by `testPhase1StructuralStall` on bcfb7ca: edit applied at 401 ms while the callback was still inside the mixer (channel list 6 -> 7 within one block). | **Fixed** (`78b769f`, §12) |
| P1-AUD-07 | Info | Broadcast has a fixed processing latency of **516 samples (10.75 ms at 48 kHz)** in Low latency mode: true-peak limiter look-ahead 276 + bus-dynamics look-ahead 240 (kept even when dynamics are off, so latency never jumps). Main adds **0 samples**. Relevant for Phase 2 only if Broadcast is ever monitored by performers. | Documented |
| P1-AUD-08 | Info | A controlled restart (latency mode / channel selection) resets Broadcast processing state and drops the A/V delay contents; this is why those actions are guarded while on air. | Documented |
| P1-AUD-09 | Low | Missing-attribute defaults on load are `mute=true` for Main strips and Broadcast-only tracks (only when the attribute is absent; every save writes it). Old projects without `bcNewGain` load −12.04 dB instead of −12.00 dB for new counterparts. | Documented, harmless |

Everything else the Phase 1 report claims was reproduced (§4).

## 2. Corrections made (269e3bb)

- `Source/AudioEngine.h`
  - `Channel::syncedMainSource/syncedMainRight` and `Engine::followMainInputs()`: a synced counterpart (Auto Sync or a
    Selective Sync row, setting "inputs" on, visible) follows a Main input change if it still had Main's previous input.
    An operator-chosen Broadcast input is kept, `-2` (shared Main processing) is never touched, a loaded project is only
    observed on the first pass. Called from `patchChannel` and from `serviceBroadcastInventory` (every UI tick), so every
    UI path that writes a Main input is covered. Message thread only; the audio thread reads the same atomics as before.
  - `renderDestinations`: destination 0 (Broadcast Master output) ramps from 0 when its physical pair changes or the
    device starts (`lastBroadcastDestPair`, audio thread, no allocation).
  - `onAir()` includes Broadcast copies on a physical output; the three refusal messages now say "Set the Broadcast
    Master to No output, unassign the Broadcast copies, and ..." (the old prefix is kept, so existing checks still hold).
- `Source/Phase1AuditTests.h` (new) and `Source/Main.cpp`: five native groups, added to `--test-stems`, and
  `--test-phase1-audit` to run them alone.

No UI redesign, no Phase 2 work, no WING- or Focusrite-specific code.

## 3. Regression evidence

| Run | Binary | Result |
| --- | --- | --- |
| Independent rerun of the audited revision | 89f7475, SHA-256 `03797bd3…d225f` | `--test-stems` **113/113 PASS**; CTest **1/1** |
| Audit groups against the **unmodified 89f7475 engine** | 89f7475 engine + audit tests | `testPhase1Isolation` FAIL (P1-AUD-03, line 135), `testPhase1BroadcastPath` FAIL (P1-AUD-01, Broadcast silent, line 229), `testPhase1Transients` FAIL (P1-AUD-02, 100 % step), `testPhase1RealtimeSafety` PASS, `testPhase1Latency` PASS |
| Full regression on the fix | 269e3bb and the docs commit after it (binary SHA-256 `415b64d9…553013`) | `--test-stems` **118/118 PASS** (113 existing + 5 audit); CTest 1/1 |
| AddressSanitizer + UBSan | phase1-audit, RelWithDebInfo | no sanitizer report; see §8 |
| CI (Windows / macOS / Ubuntu) | 158875a | run 49169118830: **all three succeeded** (269e3bb run 49168229497: Ubuntu success, then cancelled by the newer push) |

Tests modified in 89f7475 were read line by line (`OutputTests`, `ControlRoomTests`, `AdvancedRoutingTests`,
`BroadcastPdcTests`, `BroadcastProgramTests`, `BroadcastInventoryTests`, `DeviceChannelTests`, `DeviceCountTests`,
`OutputAssignmentTests`, `UniversalRoutingTests`, `ConsolidatedTests`, `MasterIsolationTests`, `AudioEditingTests`,
`DeviceTests`). They were ported from arming / feed switch / AUX 1 to the Broadcast Master and unmuted defaults; none was
skipped, disabled or reduced to a no-op. Weakened checks are listed as P1-AUD-05 and are covered by the audit groups.

## 4. Signal isolation (Audit 1) and Broadcast path (Audits 2-3)

`testPhase1Isolation`, 8-in / 16-out bench, **every input a different frequency**, two engines in lockstep, one changed
every block, outputs compared sample for sample (`!=` on floats, no tolerance):

- **208 blocks of Main changes, 26 kinds:** fader, mute, solo, pan, trim, polarity, EQ bands, compressor, HPF, AI gain,
  DCA, bus gain / mute / solo / pan, reverb and delay sends, AUX sends, Main channel / bus / master plug-ins (latency
  48/31/17), Main master fader / mute / limiter, Main output to No output and back, Main mono↔stereo source, a Main
  channel added live. **Broadcast Master (Out 3/4) and Broadcast copy (Out 11/12) bit-identical in every block.**
- **208 blocks of Broadcast changes, 26 kinds:** fader, mute, solo, pan, own source, bus, bus gain / mute / solo / AI
  gain, Broadcast Master gain / mute, Program Master input gain, ceiling, EQ, bus dynamics, A/V delay, channel AI gain,
  reverb / delay sends, Quality mode with latency plug-ins on bus (120) and master (33) racks, a Broadcast-only channel
  with a 77-sample plug-in added and removed live, Broadcast Master output moved between pairs, destination mono / trim,
  copy assigned / unassigned. **Main (Out 1/2) and AUX 2 (Out 5/6) bit-identical in every block.**
- A Main alignment fault (impossible Main latency plan) silences Main only; Broadcast and its copy keep playing.

Independence by design, verified by reading: separate input patch (`broadcastSource`), fader / pan / mute / solo,
insert racks, buses and bus racks, FX sends (`broadcastSends`), automation lanes (`broadcastAutomation`,
`broadcastMixAutomation`), AI gains (`aiBroadcastGain`, `broadcastBusAiGain`), Program Master chain, outputs and PDC
(`broadcastQualityMode`, separate alignment). Broadcast channels have no native channel EQ / compressor (plug-in racks
only); the Program Master has EQ, two-band dynamics and the true-peak limiter. A Broadcast channel set to "Shared: Main
processed" (`-2`) intentionally taps Main's channel processing; new projects never use it.

`testPhase1BroadcastPath` (simulated 48 x 48 ASIO-style driver, one microphone on input 5, channel added first and
patched afterwards): Main and Broadcast both carry it with no arming, no feed switch and no AUX; Broadcast processes
internally on No output; stereo on its own pair; Main channel mute, Main Master mute and Main on No output leave the
Broadcast samples identical; "Broadcast Output Active" only when samples are written; Master mute → no samples and not
"Active"; a pair the device lacks → "Unavailable", every output silent, nothing re-routed. A later Main re-patch follows;
an operator-set Broadcast input is kept. **Fails on 89f7475** (P1-AUD-01).

Defaults (Audit 3), verified in tests and code: Main and Broadcast channels unmuted, masters unmuted, solo off, Auto Sync
counterparts and Broadcast-only channels −12 dB (0.2511886), Broadcast Master / AUX / copies on No output, nothing
assigned on start or reconnect, saved mute states loaded as saved. There is no activation control left in the engine.

## 5. Real-time safety (Audit 4)

- Allocation probe (global `operator new/delete` counter armed on the audio thread only): **0 allocations / frees** in 64
  steady blocks with both mixers and a plug-in; **0** during 72-77 blocks in which another thread added and removed
  Main channels (block-boundary edits) and Broadcast-only channels (published list) 6 times each; Main output
  bit-identical to an engine that saw no edits.
- Callback reviewed end to end. Locks: only `ScopedTryLock` on `recordLock` (no blocking, no priority inversion); the
  message thread's `engineStatus()` takes `recordLock` briefly. Lifetime: Broadcast-only channels via the RCU
  `PublishedList` (freed on the message thread after readers leave); Main channels via block-boundary ownership transfer
  (freed on the message thread). Phase 1 added one per-block ramp and a few relaxed atomic loads per block.
- P1-AUD-06 fixed (§12). Remaining: `removeChannel` sleeps 60 ms on the message thread (UI hitch only).
- Plug-in crash containment is unchanged from Phase 6 / PLUGIN-SAFETY (sandbox, `renderFailed` bypass); not changed by
  Phase 1.

## 6. Latency (Audit 5), simulated

Impulse arrival on the 256-sample bench (`testPhase1Latency`): **Main 0 samples**, Control Room (Main source) 0, Broadcast
**516 samples** in Low latency mode. With 2528 samples of Broadcast plug-in latency in Quality mode (bus rack 2048 + master
rack 480), Broadcast arrives 2528 samples later and **Main and the Main Control Room are unchanged** (also bit-identical in
`testPdcIsolation`). Engine-added buffering beyond the driver block: none on Main. Input / output latency reporting comes
from the driver (`getInputLatencyInSamples` / `getOutputLatencyInSamples`); the virtual drivers report 0, so **no
round-trip figure is claimed**.

Callback time by buffer size, 48 channels, both mixers fully loaded (`--benchmark --broadcast-mix --seconds=10`, unpaced,
message thread, VM; % of the buffer deadline):

| Buffer | mean | p99 | p99.9 | max | over deadline | process CPU |
| --- | --- | --- | --- | --- | --- | --- |
| 16 | not measurable: the benchmark clamps the block to 32 | | | | | |
| 32 | 13.2 % (88 µs) | 18.7 % | 24.1 % | 373 % | 2 / 15000 | 16.4 % |
| 64 | 11.9 % | 16.4 % | 35.1 % | 95 % | 0 | 15.0 % |
| 128 | 12.0 % | 14.8 % | 23.3 % | 31 % | 0 | 15.2 % |
| 256 | 11.3 % (602 µs) | 15.0 % | 18.6 % | 28 % | 0 | 14.3 % |

The 32-sample misses are single multi-millisecond VM stalls (max 2.5 ms), the PH2-01 pattern; they are not DSP cost.
16-sample operation and real deadline misses must be measured on the show PC (Phase 2 baseline, PH2-01 matrix).

## 7. Performance and memory (Audit 6), simulated

256-sample buffer, both mixers fully loaded, 10 s each:

| Channels | mean / p99 (% deadline) | max | over | process CPU | RSS warm → end (peak) |
| --- | --- | --- | --- | --- | --- |
| 16 | 5.7 / 6.3 | 9.9 | 0 | 6.7 % | 17.5 → 17.6 MB |
| 32 | 8.9 / 14.7 | 78.8 | 0 | 10.8 % | 17.7 → 17.8 MB |
| 48 | 11.3 / 15.0 | 27.5 | 0 | 14.3 % | 18.1 → 18.2 MB |
| 64 | 14.3 / 18.6 | 48.2 | 0 | 18.4 % | 18.2 → 18.2 MB |
| 128 | 24.4 / 36.7 | 70.8 | 0 | 32.2 % | 19.1 → 19.1 MB |

Memory growth ≤ 0.3 MB per run. For comparison the unmodified 89f7475 gave 11.5 / 17.0 at 48 ch / 256 (run while a
sanitizer build was compiling, so not a clean A/B); the fixes add one comparison per block. Channel management under
load: covered by the realtime group above (no allocation, Main unchanged). RSS is the engine-only benchmark process,
not the full UI.

## 8. Sanitizers

AddressSanitizer + UndefinedBehaviorSanitizer build of the audit branch (RelWithDebInfo, `-fsanitize=address,undefined`,
leak detection off because JUCE singletons outlive `main`), running `--test-phase1-audit`, `--test-io`, `--test-phase6`
and `--test-broadcast-inventory` (28 groups): **no AddressSanitizer or UBSan report.** 26/28 groups pass; the two that
fail are wall-clock budget assertions that the sanitizer's 2-3x slowdown exceeds (`testUniversalRouting` 2239 µs vs a
2000 µs budget; `testBroadcastInventory` p99 5466 µs vs 5333 µs). Both pass in the Release build and in CI. ThreadSanitizer
was not run (JUCE's own threads produce known reports; the realtime group above covers the edit paths instead).

| Check | Result |
| --- | --- |
| CI run 49169118830 on `158875a` | **Windows, macOS, Ubuntu: success** |

## 9. Universal hardware (Audit 7) and migration (Audit 9)

- No manufacturer-specific code (searched for WING, Behringer, Focusrite, Scarlett outside tests). Mono / stereo /
  multichannel, input-only, output-only, No output, nonconsecutive custom pairs, disconnect / reconnect, conflicts and
  feedback loops are covered by `testUniversalRouting`, `testAudioDeviceChannels`, `testChannelCountMatrix`,
  `testOutputAssignment`, `testIndependentMixers`, `testDevicePolicy` (all pass) and the audit groups.
- Migration: output layout (`OutputProject.h`), routing snapshots v1 → v2, Broadcast destination names, bus direct outs,
  saved mute states, channel uids, plug-in states, automation and Broadcast sync attributes load as before; every
  migration change is written to the load notes. P1-AUD-04 (AUX 1 with sends): owner decided 2026-12-13 to keep the pair on the Broadcast Master.

## 10. Physical tests still required

All of HARDWARE_ACCEPTANCE.md §13, plus the audit items added there (§13 items 10-12): add a channel and patch the WING
microphone afterwards (Broadcast must carry it), assign / move the Broadcast Master output during programme (no click),
a Broadcast copy on air blocks latency / channel changes. Also: 16 and 32-sample buffers on the show PC, real
input/output latency and round trip, CPU / RAM with the show session.

## 11. Decision

- **89f7475: NO-GO.** P1-AUD-01 reproduces the reported failure (Broadcast silent while Main has the microphone) in the
  normal add-then-patch workflow.
- **`phase1-audit`: GO for physical acceptance**, not for completion. Phase 1 can be marked complete only after §13
  passes on the show PC with the WING (CI is green for 158875a). Phase 2 stays closed until the owner approves.
- P1-AUD-04 (legacy AUX 1 migration): decided by the owner 2026-12-13, behaviour kept.

## 12. Final safety correction: P1-AUD-06 (`78b769f`)

**Defect.** Structural edits (Main channel add / delete, insert graph changes) are handed to the audio thread and run at
the next block boundary. If no block picked the edit up within 400 ms, the message thread ran it itself, unguarded. A
callback stuck in a block (driver or plug-in stall) or a driver that resumed during the edit could therefore iterate the
channel list while it was being changed (use-after-free / torn state risk). With the device reported stopped the edit ran
at once with the same exposure.

**Correction** (`Source/AudioEngine.h`):

- `callbackGate` (atomic flag): the audio callback holds it for its whole block; the message thread holds it while it
  applies an edit the audio thread did not take. A callback that arrives while an edit holds it outputs **one silent
  block**, reads no engine state and allocates nothing (`gatedBlocks` counts these). No callback is removed or restarted.
- Normal case unchanged: the audio thread runs the edit at its next block boundary.
- After `blockOpHandOffMs` (400 ms) the edit is withdrawn from the audio thread (atomic compare-exchange, so it can run
  only once) and applied under the gate. If the gate stays held for `blockOpGiveUpMs` (2 s), the edit is **refused**:
  nothing is changed and `structuralEditError` reads "The audio driver is not responding (the audio callback has been
  busy for over 2 seconds). Nothing was changed; try again when audio is running normally."
- Callers report the refusal: `addChannels` frees the prepared channels; `removeChannel` checks first, before it touches
  the Broadcast counterpart (a later failure says exactly what happened to the counterpart); `editInsertGraph`,
  `reorderInsert`, plug-in and hardware insert loads and sidechain changes put the rack back in the signal path and
  return the message. The Mixer's add / duplicate / delete / hardware-inputs / instrument-channel actions show it.

**Tests** (`Source/Phase1AuditTests.h`, in `--test-stems` and `--test-phase1-audit`):

| Group | What it does | bcfb7ca engine | 78b769f |
| --- | --- | --- | --- |
| `testPhase1StructuralStall` | A driver thread runs the callback; an insert holds one block for 700 ms (> 400 ms hand-off) while a Main channel is added, then deleted. The insert reads the channel count before and after its stall. Run with audio started (hand-off path) and with the device reported stopped. | **FAIL**: add applied at 401 ms, list 6 -> 7 inside the stuck callback; delete at 461 ms, 7 -> 6; stopped path applies at once (2 overlaps each) | PASS: edits wait for the block (applied at ~700 ms), 0 overlaps |
| `testPhase1StructuralRecovery` | (1) callback stuck 2.4 s: add, delete and insert reorder refused at 2.0 s with the message, counts, counterpart and rack unchanged; (2) callback while an edit holds the gate: silent block, 0 allocations; (3) 12 driver stops resumed at 380-875 ms (around the hand-off) while Main channels are added and deleted under Auto Sync, Broadcast-only channels added / removed, each callback dwelling 1.5 ms in the mixer | n/a (new API) | PASS: 12/12 edits applied once, 6/6 counterparts unmuted at −12 dB, 0 overlaps, 0 audio-thread allocations, Main and Broadcast audible after, device never restarted (`deviceStopSerial` unchanged) |

Reproduction log: `/mnt/project-files/phase1-audit/p1-aud-06-repro-on-bcfb7ca-engine.log`.

**Remaining limitations.** A refused edit must be retried by the operator (no automatic retry). A callback that
coincides with a message-thread edit after a > 400 ms stall outputs one silent block (one block of dropout instead of
reading a list being changed); in normal running the audio thread performs every edit and no block is silenced. The
2 s give-up blocks the UI for up to 2 s while a driver is hung. The test stalls are synthetic (in-process driver thread).

## 13. Final Phase 1 acceptance report (2026-12-14)

| Item | Result |
| --- | --- |
| Corrective commit | `78b769f277afb80cbaf13b88bbc8234b8814ece8` on `phase1-audit` (code); docs in the commit after it |
| Full native regression, Linux Release | `--test-stems` **120/120 PASS** (118 before + 2 P1-AUD-06 groups); CTest 1/1. Binary SHA-256 `54bd0f26…08a401f`. Log `/mnt/project-files/phase1-audit/native-tests-p1-aud-06.log` |
| Independent Main and Broadcast paths | `testPhase1Isolation` (26 + 26 kinds of change, bit-exact), `testIndependentMixers` (16-64 ch and WING-like 48 x 48: Main-only, Broadcast-only, both, No output) PASS |
| Legacy AUX 1 migration (owner decision P1-AUD-04) | Preserved: AUX 1's pair and level go to the Broadcast Master (`testIndependentMixers` legacy case) |
| New channels and both Masters unmuted | PASS (`testIndependentMixers`, `testPhase1StructuralRecovery`: counterparts unmuted at −12 dB) |
| Broadcast input sync, channel created before its input | PASS (`testPhase1BroadcastPath`: add, then patch input 5, Broadcast carries it) |
| Independent processing and output routing | PASS (isolation, latency: Main 0 samples, Broadcast 516; Broadcast plug-in latency never delays Main) |
| Real-time safety | 0 audio-thread allocations in steady state, during live edits and in gated blocks; no structural edit overlaps a callback |
| Sanitizers | ASan + UBSan, `--test-phase1-audit` (7 groups incl. both P1-AUD-06 groups): 7/7 PASS, no sanitizer report |
| CI | run 49186623988 on `7d31121` (78b769f + docs): **Windows, macOS, Ubuntu success**; Windows 120/120 native |
| Windows test installer | artifact `PulseStudio-Windows-Installer-7d31121…` (run 49186623988): `PulseStudio-Setup.exe` SHA-256 `F54930986F1F6D724CE8C2226A8B457A123F2A4E9BA5422B3EB476E7432C6DEE`, `Pulse Studio.exe` `6CA60FC88986542C53EFE76D498F491B3E1FFBF6A7CB593E757279AF621C240E`. Test build, not code-signed for release |
| Physical acceptance | **Pending**: [PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md) on every show interface |

Decision: **`phase1-audit` at `78b769f`: GO for physical acceptance only.** Phase 1 is not complete and the build is not
production-ready until the hardware procedure passes. Phase 2 not started; nothing merged to `main`.
