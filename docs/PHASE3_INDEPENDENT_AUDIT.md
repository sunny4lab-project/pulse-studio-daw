# Phase 3 independent corrective audit (P3A)

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open. The report below is the historical assessment of `913f9af`. Its 1024-input limit, automatic legacy interpretation and software GO have been superseded.

Owner request 2026-12-15. Audited commit: `dc3f2a7` on `phase3-universal-routing-settings` (138/138 native groups).
Audit branch: `audit/phase3-independent`. The Phase 3 branch is untouched and remains the rollback point; no
branch was deleted, nothing was merged into `main`, and no release was published. No Phase 4 recording work was done.

**All evidence in this report is software verification** (Linux VM, virtual audio devices, synthetic signals, xvfb
screenshots, GitHub CI). None of it is physical hardware or production qualification. Phase 1 and Phase 2 physical
acceptance is still open, and so is PH2-01.

## Commits

| Commit | Author | Content |
| --- | --- | --- |
| `6b9b571` | owner | Bound sandbox waits from callback entry; keep ownership until the helper acknowledges (found on the branch when pushing; the audit is rebased on it) |
| `03d7ae8` | audit | Typed stable source ids, collision fix above 256 inputs, instruments to Broadcast, detachable Settings window, P3A tests |
| `1715407` | audit | Per-stage callback profile, plug-in latency assessed before activation |
| `913f9af` | audit | Adaptive crash-safe helper budget (P3A-12), audit screenshot capture |
| `e886429` | audit | This report, traceability, known issues, evidence [skip ci] |

## Defects found and corrections

| ID | Sev | Defect (verified on `dc3f2a7`) | Correction | Test |
| --- | --- | --- | --- | --- |
| P3A-01 | P0 | Instruments were mapped onto input indexes 256..271. With more than 256 device inputs the callback skipped instrument rendering, and hardware inputs 257..272 were read as instruments. Repro on `dc3f2a7`, 300 inputs: an instrument playing 0.25 gave a channel peak of **0.000**; with the instrument silent and hardware 257 playing, the instrument channel peaked at **0.250** (leakage). The source list had 459 entries with 8 duplicate pairs. | Typed source ids (`Source/SourceIdCore.h`, `SourceId.h`): hardware 0..4095, instruments 4096..4111, Main-shared and none as their own types. The engine resolves into a 1040-entry table and the bypass is removed. | `testP3ASourceIds`, `testP3ALargeDeviceInstruments` |
| P3A-02 | P1 | Projects, routing presets, Broadcast scenes and Broadcast-only tracks stored raw integers, so an id meant different things on different devices | Every route attribute is written as the legacy integer plus a typed `<name>Id` attribute (for example `inputId="inst:2:L"`). The typed attribute wins on load. Presets are written as `v2` when unambiguous (older builds still read them) and `v2t` otherwise. | `testP3ASourceIds`, `testP3AProjectSourceIds` |
| P3A-03 | P1 | Broadcast source lists filtered out instruments, so a virtual instrument could not feed the independent Broadcast mixer | Filter removed; instruments are offered on Broadcast channels and Broadcast-only tracks, and the stereo path clears the right input first | `testP3AInstrumentBroadcast` |
| P3A-04 | P2 | Broadcast channel indexes shift when Main channels are added (Main counterparts come first). This is not a user-visible defect, because the UI addresses channels by uid, but code and tests must not keep indexes. | Documented; the tests find channels by name or uid | `testP3AInstrumentBroadcast` |
| P3A-05 | P2 | No defined limit on the number of inputs; ids above 1023 would collide with the new instrument range | Inputs are addressable up to 1024 and higher ones are never offered. Instruments still play at 1100 inputs. **The 1024 limit is my choice; the owner has not set one.** | `testP3ALargeDeviceInstruments` |
| P3A-08 | P2 | Settings existed only as a panel inside the main window | A "Window" button detaches Settings into a resizable, modeless native window (minimum 720×460) with the same navigator and pages, and "Dock" puts it back. The main window stays usable. Opening, resizing, docking and closing do not stop the device or gate the callback. | `testP3ASettingsWindow` |
| P3A-10 | P1 | Deadline misses had a cause class (CPU-bound or pre-empted) but no engine stage | `StageProfile`: per-callback time for prelude / instruments / channels / mix / monitors / outputs plus the time spent waiting on sandbox helpers; each miss is attributed to its dominant stage (benchmark `--profile`, JSON `stageProfile`). Lock-free and allocation-free. | `testP3AStageProfile` |
| P3A-11 | P1 | Plug-in latency was only reported after the effect was already live and delaying FOH | Latency is measured before the instance is published. In Compensated mode a Main insert that would delay FOH is published **bypassed**, and the operator chooses Activate / Remove / Keep bypassed. Latency is cached per plug-in, rate and block (`plugin-latency.xml`), so the browser tooltip shows the last known latency before loading. Existing callers and project recall are unchanged. | `testP3APluginLatency` |
| P3A-12 | P1 | PH2-01: crash-safe helpers had a fixed 70 % of the block, so whenever a helper was slow, the work after it overran the deadline | The helper budget follows what the rest of the callback needs: 0.9 × period minus the recent peak of the callback's own work, clamped to 40–70 %. Each block's contribution is capped at half a period, so a VM stall cannot pin the budget. | `testP3AHelperBudget` |

Documented limitation **P3A-LIM-01**: a project saved before this branch stores only integers, so a value of 256..271
is read as an instrument (the only meaning older builds could use). A hardware input 257..272 saved by `dc3f2a7` on a
device with more than 256 inputs cannot be told apart. That configuration could not work on `dc3f2a7` anyway, because
instruments were dropped there.

## Verified without change

These items are covered by existing groups plus the new P3A groups: mono, stereo, custom (nonconsecutive) pairs and
internal Main-shared routing (`testPhase3StripRouting`, `--test-io` groups); input and output aliases and disabled
channels; disconnected and reconnected devices (`testP3ADeviceChanges`: a route keeps its id, stays silent while the
channel or device is missing, is never replaced by another input, and returns on reconnection); output conflicts
(`Engine::pairsOverlap`); feedback (an instrument has no hardware return, so no loop can form through it, per
`testP3AInstrumentBroadcast`); and Main, Broadcast and monitor independence (muting or fading Main does not touch the
Broadcast instrument copy, and vice versa; monitor mixes are unchanged).

## Regression

| Build | Native groups | CTest |
| --- | --- | --- |
| `dc3f2a7` (baseline) | 138/138 | 1/1 |
| `913f9af` (audit) | **147/147** (138 unchanged + 9 `testP3A*`) | 1/1 |

No existing test was changed or weakened. `--test-phase3` is unchanged; `--test-phase3-audit` runs the 9 new groups.
The routing-preset test that rejects unknown versions (`v3`) still passes, because the typed format is named `v2t`.
CI at `913f9af`: run [49440463911](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49440463911) (workflow_dispatch) is
green on Windows, macOS and Ubuntu with **147/147 native groups on each**. In the push run
[49440450567](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49440450567), Windows and macOS were green, but
Ubuntu failed once (146/147): `testControlRoom` at `ControlRoomTests.h:136`, where the two Broadcast recordings that the
test compares had different lengths. That test and the recorder are untouched by the audit, and the same SHA passed in
the other run and locally. It is recorded as intermittent (CI-FLAKE-P3A) and not changed.

## Performance, before and after (simulated, Linux VM)

See `docs/evidence/phase3-audit/benchmark.md`. Summary:

* Unpaced A/B (`dc3f2a7` vs `913f9af`), 5 scenarios × 3 runs interleaved: mean callback time 115 → 112 µs (48 ch / 32),
  2223 → 1990 µs (128 ch / 256 with Broadcast mix), 463 → 423 µs (crash-safe). The 48 ch / 64 IEM scenario flips with
  run order (noise). **32 ch / 128 with AI and Broadcast mix is about 30 % slower on the audit build in both orders
  (338 → 451 µs).** AI alone shows no difference, and the Broadcast mix alone overlaps with wide spread. The audit adds
  nothing to those paths except one clock read per callback, so the cause is not identified in simulation; it is listed
  for the show-PC A/B (§16.6). RSS is about +0.3 MB.
* Paced crash-safe scenario (16 channels, 64 samples, 1 sandboxed insert per channel, `--paced --probe`), 4 runs each:

  | | Deadline misses | Late (dry) helper blocks | Mean % of deadline |
  | --- | --- | --- | --- |
  | `dc3f2a7` | 50 / 27 / 29 / 23 (**129**) | 1773 / 1755 / 1511 / 924 (**5963**) | 44.3–49.5 |
  | `913f9af` | 15 / 29 / 20 / 26 (**90**) | 5759 / 1808 / 3671 / 4441 (**15679**) | 38.8–44.6 |

  **The trade-off is real and is the owner's decision:** deadline misses (dropouts on every output) fall by about 30 %.
  Late helper blocks, where the crash-safe effect is passed through dry for one block with its latency preserved, rise
  about 2.6×. A first variant with a 25 % floor cut misses by 44 % but raised late blocks about 10×, so it was rejected.

### PH2-01 root cause (simulated)

The stage profile showed that **every** simulated crash-safe deadline miss waited on a sandbox helper. On misses the
mean wait was 0.9–1.0 ms of a 1.33 ms block, and the dominant stage was `channels` (where crash-safe inserts run).
The fixed 70 % helper budget plus the DSP that follows it exceeded the block. The worst callbacks (about 9 ms) were VM
pre-emption (`preempted` class, OS probe stalls), not engine work. Average CPU (about 45 % of the deadline) hides both
effects. The show-PC cause of the RC2 misses is **not** established: the native path (no sandbox) had no comparable
cause in simulation, and only the show-PC matrix with `--profile` can close PH2-01.

## Native UI screenshots

`docs/evidence/phase3-audit/screenshots/` (xvfb, Linux): Mixer and Broadcast with instrument sources at 1360, Settings
docked, the detached Settings window at 760×480 / 1100×720 / 1400×900 on several categories, and the main window while
Settings is detached.

## Remaining limitations

* P3A-LIM-01 (above).
* PH2-01 open; the helper budget trade-off needs an owner decision and show-PC measurement.
* The unexplained AI + Broadcast mix benchmark difference (above) must be checked on the show PC.
* Settings window position and size are not remembered between sessions, and there is no always-on-top option (not specified).
* All results are simulated; Windows and macOS native window behaviour is CI-built but not exercised interactively.
* UNI-IO-02 is fixed on this branch only.

## Owner requirements that are missing or undefined (not invented)

1. Maximum number of hardware inputs and outputs (1024 chosen for addressing).
2. Policy for ambiguous legacy integer routes (P3A-LIM-01).
3. Settings window: remembered position and size, always-on-top, multi-monitor behaviour.
4. Scope of "hold before activation": which racks and modes, and whether to hold for any latency or only above a threshold.
5. PH2-01 acceptance criteria: buffer sizes, run length, allowed misses, and whether late dry helper blocks count as failures.
6. Whether Broadcast counterparts of instrument channels should follow Main in sync modes like hardware inputs.
7. What "internal audio sources" should include beyond instruments and Main-shared (for example playback tracks, buses or return feeds as Broadcast sources).

## GO / NO-GO

* **Software: GO to start Phase 4 development**, on top of `audit/phase3-independent`, after the owner has reviewed
  this report and decided on the P3A-12 trade-off. Basis: the P0 source collision is reproduced and fixed with tests,
  147/147 groups pass, and CI is green on three platforms.
* **Hardware / production: NO-GO.** Phase 1 (§13), Phase 2 (§14), Phase 3 (§15) and the new §16 physical checks, PH2-01
  on the show PC, and code signing are all still open. Nothing here qualifies a production release.
