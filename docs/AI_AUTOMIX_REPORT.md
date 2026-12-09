# AI Auto Mix and Intelligent Fader Balancing — test candidate report

Branch `ai-automix`, based on the frozen release candidate (`release-candidate` at `6478b8c`,
code identical to the qualified 0.29.0-rc2 source `6e50f62`). The release candidate itself is
unchanged. Status: **isolated test candidate, verified locally (Ubuntu, Xvfb)**. The final-qualification
round (control ownership, indicators, RC2 export, comparison tool, performance investigation) is
recorded in the section *Final qualification round* below. Hosted CI on
Windows and macOS has not been run for this branch (it needs the owner's approval). Nothing is
merged, tagged or published.

## What was built

| Requirement | Implementation |
| --- | --- |
| Automatic fader balancing, gain riding | `AutoMixEngine.h`: per-mixer engine producing a separate **AI gain offset** per channel, applied in the existing gain stage (`aiGain`, `aiBroadcastGain`, `busAiGain`, `broadcastBusAiGain`). Faders are never moved. |
| Vocal and instrument balance, choir | Targets relative to the leading voice from a profile (Worship band, Speech and sermon, Choir, Concert) or a learned reference; choir members balanced against each other; partial correction (Gentle 40 %, Balanced 60 %, Strong 80 %). |
| Speech / singing detection with confidence | Level-pattern features (gaps, syllabic spread) plus the channel role and, when available, the coarse spectrum. General-role channels with weak evidence show **Classify?** and the operator's choice sticks. |
| Masking | Instruments duck under a leading voice, capped by the **instrument ducking limit** (default 4 dB, 0–6 dB), separate from the balance limit, only when not above the voice's priority. (Spectral masking EQ stays with the existing AI Engineer recommendations.) |
| Short-term / integrated loudness, peak and headroom | Existing meters. No rise near the ceiling (true peak within 1 dB) or 4 LU over target; over the ceiling the AI eases down; no channel raised into −3 dBFS peaks; optional **Hold loudness** with one slow common offset (0.3 dB/s). |
| Priorities, profiles, exclusion, locking | Per-channel priority 1–5, AI on/off (exclusion returns to 0 dB), lock (offset frozen); four profiles; Gentle / Balanced / Strong with configurable speed, sensitivity and maximum movement. |
| Learning from an approved reference | **Learn** (instant) or **Learn and balance** (10 s), stored per channel name. |
| Modes | Suggest only, Learn and balance, Live auto mix, Hold, Manual override (as ownership), Restore previous mix (glide), Stop, Undo. |
| Independent engines | FOH channels, Broadcast channels, FOH buses, Broadcast buses — separate settings, state and gains. **FOH is off by default** and must be allowed per session. |
| AI Control Room | Balance the entire mix, maintain my current mix, improve vocal clarity, balance the choir, increase instrument presence, maintain the selected broadcast loudness, lock a channel, stop automatic adjustments — with reasons, Review, Apply (approval while live) and Undo. |
| Interface | Compact **AI Mix Assistant** panel: Mixer (header button **AI Mix**), Broadcast (tab **AI Mix**), AI Engineer (**AI Mix** in place of the channel analysis). Shows AI-enabled channels, locks, applied offsets, previous and recommended levels, confidence, owner, target loudness, profile, strength, Learn / Start / Hold / Stop / Restore / Undo / Apply. Channel strips, Option C navigation and cards unchanged. |
| Projects | Optional `<AIMix>` section, strictly validated in two steps (nothing applied on error), written only when AI Mix settings differ from the defaults. Loading never starts automatic control and never re-allows FOH. |

### Safety rules (each covered by a test)

Ownership per channel, highest first: Excluded → Locked → Manual (any fader or DCA move: frozen
for the configurable hold, default 8 s, or **until released**; or the per-channel Manual override)
→ Automation (a Broadcast lane in Read/Touch/Write while playing, or a FOH/Broadcast scene recall
for the hold time) → AI. Rises are half the speed of
cuts; a dead band with hysteresis and a 3 s dwell after a direction change prevent hunting; slow
(seconds) levels ignore transients; silent, noise-only or faded-out channels are never raised;
Apply moves at most 3 dB per channel; Live cannot start on a mixer already ridden by the legacy
Autonomous/Hybrid modes; the AI never writes recorded automation.

## Real-time and performance

- Audio callback: one relaxed atomic load and one multiply per channel/bus in the existing gain
  stage; no allocation, locks or blocking. An impulse leaves at the same sample with and without
  an AI offset (`testAiAutoMix`: sample 17 in both cases) — **no added latency**; plugin delay
  compensation is untouched.
- Analysis, learning and command interpretation run on the message thread at 15 Hz: **≈18–19 µs
  per tick** for 11 FOH + 11 Broadcast channels + 2 × 10 buses (≈0.03 % of one core); 7-channel
  engine alone 10–25 µs per tick.
- `--benchmark` (synthetic load, same machine, four runs each):

| Build | Callback mean % of deadline | p99 % | Max % | Over deadline | Process CPU | RSS |
| --- | --- | --- | --- | --- | --- | --- |
| Baseline (rc2 code) | 6.23–7.48 | 9.79–10.77 | 44.6–99.8 | 0 | 8.4–10.2 % | 12–13 MB |
| AI Mix candidate | 6.25–6.73 | 9.71–11.48 | 24.9–114.2 | 0 in 5 of 6 runs, 1 in 1 | 8.5–9.2 % | 14 MB |

  Callback cost is within run-to-run noise of this shared VM. One candidate run showed a single
  over-deadline block (114 %); the baseline showed a 99.8 % peak in another run, so this is
  attributed to VM scheduling, but it must be re-checked on the show PC. Resident memory is about
  2 MB higher (the three panels and their state).
- Two simulated hours (DSP test): all offsets finite and bounded, maximum step 1 dB/s, 1.3
  direction changes per minute across 7 channels with 0.8 dB random level noise.

## Acceptance tests (synthetic)

DSP `testAutoMix` (engine) and native `testAiAutoMix` (audio callback, host, panels, Control
Room, projects, ownership, cumulative limit, indicators, RC2 export). All 42 native groups
(41 existing + `testAiAutoMix`) and CTest pass locally.

| Scenario | Result |
| --- | --- |
| Lead vocal entering and leaving | Keys too loud by 20 dB: −5.3 dB under the vocal (bounded by Balanced's 6 dB), easing back to −0.7 dB after the vocal leaves; lead never moved; max step 0.067 dB/tick |
| Quiet and loud singers (choir) | Gap 12.0 → 6.7 dB (closer, natural differences kept) |
| Multiple simultaneous vocals | No flip-flop of the leading channel; ≤ 4 reversals in 90 s |
| Choir and instrumental passages | Choir profile and anchor fallback to the loudest priority channel |
| Speech over music | Speech detected (confidence 100 % with the Speech role); pad −5.3 dB under speech |
| Sudden drum transients | Offset steady within 1 dB once settled; ≤ 4 reversals in 2 min |
| Silent channels, background noise | Classified Silent / Noise; never raised |
| Manual override | Offset frozen the moment the fader moves (host and engine), AI resumes after the hold (default 8 s) or on Release when set to *until released* |
| Locked channels | Untouched; exclusion glides back to 0 dB |
| Automation conflicts | Channel owned by its Broadcast lane while playing; offset frozen |
| FOH and Broadcast isolation | Broadcast offset leaves FOH output bit-identical in level and vice versa; FOH engine off and refused until allowed |
| Output protection, loudness | No rise near the ceiling; eases down over it; common offset 0.3 dB/s, bounded |
| Save and reopen | Settings, priorities, references restored by name; mode Off; FOH not re-allowed; offsets reset; malformed section refused |
| Control Room | All eight command types plan with reasons; Apply refused without approval while live; Apply ≤ 3 dB; Undo restores |
| Extended stability | 2 simulated hours, see above |

### Objective comparison (synthetic multitrack)

Operator reference learned with keys 8 dB and bass 6 dB under the vocal; then the sources drift
(keys +6 dB, bass −4 dB). Balance error against the reference (RMS over keys and bass):
**original 5.10 dB → AI-balanced 2.44 dB** (Balanced strength corrects about 60 % on purpose, to
keep the operator's dynamics; Strong corrects 80 %).

## Final qualification round (on top of `9ef6966`)

### Control ownership and safety

| Requirement | Implementation | Evidence |
| --- | --- | --- |
| Configurable manual override, incl. until released | **Limits… → Manual hold** 1–600 s or *Until released*; per-channel **Manual override** (strip/row menu, Owner column); **Release** returns the channel to the AI. Saved in the project (`v2` line; v1 files still load). | DSP block 19; native H2 |
| Loudness correction respects owners | The common loudness offset is now a per-channel share: only AI-owned channels follow it; locked, manual and automation-owned channels keep their share frozen; excluded channels return to 0. | DSP block 19 (lock/exclude/manual each checked during a 12 s hold) |
| FOH and Broadcast automation ownership | Scene recalls on either mixer (`fohRecalls`, `broadcastRecalls`) mark moved faders as *Automation*, not Manual; a DCA move counts as a fader move. | native H2: Broadcast recall → Automation, FOH recall → Automation, DCA move → Manual |
| Separate limits | Balance correction ≤ **maximum balance movement** (strength or Limits), instrument ducking ≤ **ducking limit**; each part shown in the panel reason. | DSP: max move 2, ducking 1 → balance −2.00, ducking −1.00; native C asserts each part |
| Cumulative channel + bus gain | Applied channel offset is clamped so channel + its bus stays within **+6 / −18 dB** in total; the strip shows *bus-limited*. | native H2: channel +6 on a bus at +6 → **6.00 dB** total |
| FOH/Broadcast independence, FOH off by default | Unchanged; re-asserted (impulse, isolation, refusal until allowed). | native B, C, D |

### Interface

- Channel strips keep the approved design; with the AI inactive on a mixer nothing is drawn.
- When the AI is active on a channel, a compact pill at the top of the fader shows the **AI gain
  offset** and the **effective level** (fader + AI), e.g. `AI −2.5 / =−14.5`; a lime bar under
  the channel name marks channels the AI is adjusting *now*. Locked, Manual, Automation, Excluded
  and bus-limited states are shown in the pill in their own colours. Broadcast rows show the same pill.
- Clicking the pill (strip or Broadcast row) opens a small menu: **AI on**, **Lock**, **Manual
  override (hold until released)**, **Release**, **Show AI Mix Assistant** — no extra buttons on the strip.
- Capture `PulseStudio-UI-AIMix-Strips.png` (`--capture-ui`): 11 strips with offsets, one locked,
  one manual, one excluded; strip geometry identical to the AI-off capture.

### RC2-compatible project export

- **Project → Export RC2-compatible copy…** saves the current session without the `AIMix`
  section, version 16, as `<name> (RC2).pulse`. **Make an RC2-compatible copy of a project
  file…** converts an existing file. The original is never written (same-file target refused).
- Native: the original stays **byte-identical**; the copy equals the original with only `AIMix`
  removed (XML equivalence of every other element).
- Checked with the **actual 0.29.0-rc2 code** (`6e50f62`, local worktree build with a probe that
  opens a project file): both exported copies **load** (11 channels, timeline restored); the
  original AI project is **refused** by rc2 (“Unsupported project file.”), as expected.

### Real-audio comparison

- New command `"Pulse Studio" --automix-compare <stems folder> [output folder]`: reads WAV stems
  plus `roles.txt`, `manual.txt`, `reference.txt` (operator-approved faders) and `settings.txt`;
  runs the real engine at 15 Hz on the manual mix; renders **manual**, **AI-balanced** and
  **reference** mixes; writes **loudness-matched (−23 LUFS) blind files** `Mix A/B/C.wav`, a
  sealed key, `report.md`, `metrics.json` and `LISTENING_SHEET.md` (vocal intelligibility,
  instrumental presence, choir balance, dynamics, stability, noise, excessive ducking).
- Measurements: integrated LUFS, LRA, sample peak, vocal-over-rest, choir spread, accompaniment
  with/without voice, balance-shape error to the reference, AI movement (rate, range, ducking,
  direction changes per minute, raises on silent/noise frames).
- **No recorded worship multitracks were available** in this environment. The tool was exercised on
  synthetic worship-style stems only (`docs/evidence/ai-automix/synthetic-comparison.md`):
  balance-shape error manual 4.53 dB → AI 3.07 dB; vocal over rest −12.0 → −8.6 dB (reference
  −3.5); choir spread 5.0 → 3.6 dB (reference 1.9); max 1 dB/s; **0 raises on silence or hiss**;
  7 direction changes per minute across 10 stems (higher than the DSP stability test; to be
  judged by ear). These numbers are **not** a listening result. **Listening approval is open.**
- Fixed during this round from the comparison: uncertain (unclassified) content is never raised;
  steady hiss is classified as noise; learning covers the whole reference.

### Performance investigation (same machine, 2 vCPU shared VM, alternating runs)

Workload identical in every run: 32 channels, 256 samples @ 48 kHz, one insert per channel,
sends, limiter and analysis on. `--ai` adds the host's work (four engines: FOH, Broadcast, both
bus sets) on a 15 Hz side thread with non-unity offsets on every channel and bus. Raw data:
`docs/evidence/ai-automix/benchmark-runs.json` (script alongside).

| Series | Runs | Mean % | p99 % | p99.9 % | Max % | Over deadline per run | Process CPU | RSS |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| rc2 baseline binary, 60 s | 4 | 6.45–8.44 | 9.28–13.37 | 12.4–22.2 | 42.6–**117.2** | 0, 0, **1**, 0 | 8.7–11.3 % | 13.8–14.5 MB |
| Candidate, AI off, 60 s | 4 | 7.45–9.04 | 10.89–11.86 | 13.2–41.0 | 26.9–96.3 | 0 ×4 | 10.0–12.1 % | 15.3–15.9 MB |
| Candidate, AI on, 60 s | 4 | 6.98–7.52 | 10.79–12.02 | 12.7–16.6 | 26.2–83.0 | 0 ×4 | 9.5–10.2 % | 15.7–16.1 MB |
| AI off, 600 s | 2 | 6.88–7.29 | 11.31–11.89 | 14.2–27.4 | 258–321 | 2, 14 | 9.3–9.8 % | 16.4 MB |
| AI on, 600 s | 2 | 6.88–7.19 | 11.54–11.88 | 17.6–17.7 | 197–349 | 2, 1 | 9.3–9.7 % | 16.9–17.1 MB |
| AI off, paced like a device, 60 s | 3 | 8.48–9.17 | 13.43–13.90 | 25.3–42.9 | 67–1321 | 3, 1, 0 | 11.8–12.6 % | 15.6–15.7 MB |
| AI on, paced, 60 s | 3 | 8.50–9.12 | 13.46–13.79 | 23.7–39.9 | 66–410 | 2, 0, 0 | 11.9–13.0 % | 16.1–16.2 MB |
| AI off, paced, 64 samples, 30 s | 2 | 9.62–10.02 | 15.3–18.5 | 30.4–44.1 | 228–424 | 8, 3 | 14.3–14.4 % | 15.1–15.6 MB |
| AI on, paced, 64 samples, 30 s | 2 | 9.79–9.88 | 17.3–18.4 | 47.2–47.7 | 867–1438 | 11, 14 | 14.4–14.6 % | 15.8 MB |

Findings on the **114.2 %** event:

- Over-deadline callbacks occur **with the AI off and in the unmodified rc2 binary** (117 %,
  and up to 1321 % paced with AI off). They arrive in bursts (e.g. eleven within 0.6 s at
  122.6 s with AI off) and their timing has **no relation to the AI tick** (phases spread over
  the whole 66.7 ms period in paced runs). This is host/VM preemption of a non-realtime thread;
  the 114.2 % event is not attributable to AI Mix.
- Typical cost (mean, p99) is unchanged within run-to-run noise at 256 samples. The AI side
  thread costs 125–180 µs per tick for four engines (≈0.2–0.3 % of one core), and up to 3 ms
  when that thread itself is preempted; it never runs on the audio thread.
- At 64 samples the paced AI-on runs showed more over-deadline blocks (11, 14 vs 8, 3) and a
  higher p99.9. On a 2-vCPU VM with an unprivileged thread the sample is too small to separate
  this from noise, and an extra runnable thread can plausibly cost scheduling slack. **This is the
  one performance point to settle on the show PC** (realtime audio thread, 64/128 samples, AI on/off).
- Resident memory: +1.5–2 MB against rc2 (panels and engine state), no growth during runs.
- Whole-machine CPU from `/proc/stat` is not reliable in this sandbox (values 0.4–50 %
  regardless of load) and is not used; process CPU is reported instead.
- **Added latency: none** — an impulse leaves at the same sample (17) with and without an AI
  offset; plugin delay compensation is untouched.
- Context switches during the run are now recorded by `--benchmark` (and `--ai`, `--paced`).

### Regression evidence

- DSP (CTest `pulse_dsp_tests`): all pass, including `testAutoMix` blocks 1–19.
- Native, final build: **42 of 42 groups pass** (41 existing + `testAiAutoMix`). In an earlier
  full run of this round `testSandboxInstrument` failed once on its timing assertion (worst
  callback over 90 % of the deadline) and passed in three isolated reruns and in the final full run
  (2.93 ms against a 4.8 ms limit); it does not touch AI Mix and its timing sensitivity is already
  recorded under PLUG-03.

## Cross-platform CI qualification (run 48253153233, source `99afd38`)

One authorized `workflow_dispatch` of the standard workflow on `ai-automix`:
https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48253153233 (artifacts kept
until 2027-03-09). Every job verified that it built exactly `99afd38b81eb7e565db69ad3c95d3248147b567d`.

| Check | Ubuntu 24.04 | macOS | Windows |
| --- | --- | --- | --- |
| Build | pass | pass | pass |
| CTest (`pulse_dsp_tests`, incl. `testAutoMix` 1–19) | pass | pass | pass |
| Native groups | **42/42 pass** | **42/42 pass** | attempt 1: 41/42 (`testPluginScanning`, see below); **attempt 2: 42/42 pass** |
| `testAiAutoMix`: ownership, manual override, locks, automation and scene-recall protection, FOH/Broadcast isolation, RC2 export | pass | pass | pass |
| Cumulative channel + bus limit | 6.00 dB total | 6.00 dB total | 6.00 dB total |
| Added latency | none (impulse at sample 17 with and without AI offset) | none | none |
| Install, upgrade, rollback, uninstall | pass (`.deb`) | pass (`.dmg`) | pass (attempt 2) |
| Installer / package | `pulse-studio_0.29.0~rc2_amd64.deb` | `PulseStudio-0.29.0-macOS.dmg` | `PulseStudio-Setup.exe` (attempt 2) |
| UI captures (Windows-only step) | — | — | captured (artifact `PulseStudio-UI-Snapshots`, attempt 2) |

Package SHA-256 (unsigned; artifacts `PulseStudio-Linux-Package-99afd38…`, `PulseStudio-macOS-Package-99afd38…`):

- Ubuntu `.deb` `3645E47EF0776DAAC0BF11228CED09306E25E7FBD1905DAB4078BE33B8FC04DA`, executable `CD268E443E1C9D14438DF5317D6349CA9259897EC3656EA086944708B07FDC34`
- Windows `PulseStudio-Setup.exe` `BBF9C684E70CF68B5E6FECDF8CFDD1AE5208C53A3EE1F7431FB8215BCDA7CB0E`, executable `F95B14C27D21EBFB6510D37F0C2F720843E82273829D6D2D39C9F8E329B86DCF` (artifact `PulseStudio-Windows-Installer-99afd38…`)
- macOS `.dmg` `A79C96EDB2DE1FF620ABDCCEEE6CA69EE22A867FFD31AD6838C5FF88C34F0F45`, executable `FFC14D64AD97DFA040C89548DD67974C07E90411BB964728D640D8835FC63D0F`

**Windows failure.** `testPluginScanning` (PLUG-01) asserts that a scan helper which deliberately
aborts is reported as *crashed*; on this runner it was reported as *Timed out* (the test gives each
helper 1.5 s), so the assertion at `PluginScanTests.h:37` failed. The scan code and test are
unchanged from the frozen candidate (`git diff 6478b8c 99afd38` is empty for them), the helper
process exits before the mixer or AI Mix is created, and the frozen candidate's Windows run
classified the same helper as crashed. It is most likely Windows crash handling delaying the
aborted process beyond 1.5 s on that runner, but that is not proven. The threshold was not changed.
With the owner's approval only the failed Windows job was re-run once (attempt 2, same source
`99afd38`): the same test classified the helper as *crashed* and all 42 groups passed, so the
attempt-1 failure is recorded as an intermittent Windows runner timing failure in PLUG-01's test,
not attributable to AI Mix. The UI captures could not be downloaded into this workspace (network
policy) and still need a visual check from the artifact.

Same version number: these packages report 0.29.0 / 0.29.0~rc2, the same as the frozen candidate.
Installed over rc2 they are treated as the same version; use rollback by reinstalling the rc2
package if needed.

## Not done / limits

- No recordings of real performances were available; every comparison so far uses synthetic
  stems. Run `--automix-compare` on recorded stems of the church's own services.
- No loudness-matched listening test has been performed. The blind files and listening sheet are
  produced by the tool, but **listening approval has not been given and no claim of mixing quality
  is made**.
- 64-sample behaviour with AI on, and every timing figure, must be confirmed on the show PC
  (`AI_AUTOMIX_ACCEPTANCE.md`); it is **not resolved**.
- Speech/singing detection uses level patterns, roles and a coarse spectrum, not pitch tracking:
  general-role channels will often ask for classification. That is by design.
- Spectral masking is handled through capped ducking and priorities; the AI does not change EQ.
- Hosted CI (Windows, macOS) and the show-PC benchmark are pending approval.
- Projects saved with AI Mix settings contain `<AIMix>` and do not open in 0.29.0-rc2; use
  **Export RC2-compatible copy…** (verified with the rc2 code). Projects that never used AI Mix
  are unchanged.
