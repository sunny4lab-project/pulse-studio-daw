# AI Auto Mix and Intelligent Fader Balancing — test candidate report

Branch `ai-automix`, based on the frozen release candidate (`release-candidate` at `6478b8c`,
code identical to the qualified 0.29.0-rc2 source `6e50f62`). The release candidate itself is
unchanged. Status: **isolated test candidate, verified locally (Ubuntu, Xvfb)**. Hosted CI on
Windows and macOS has not been run for this branch (it needs the owner's approval). Nothing is
merged, tagged or published.

## What was built

| Requirement | Implementation |
| --- | --- |
| Automatic fader balancing, gain riding | `AutoMixEngine.h`: per-mixer engine producing a separate **AI gain offset** per channel, applied in the existing gain stage (`aiGain`, `aiBroadcastGain`, `busAiGain`, `broadcastBusAiGain`). Faders are never moved. |
| Vocal and instrument balance, choir | Targets relative to the leading voice from a profile (Worship band, Speech and sermon, Choir, Concert) or a learned reference; choir members balanced against each other; partial correction (Gentle 40 %, Balanced 60 %, Strong 80 %). |
| Speech / singing detection with confidence | Level-pattern features (gaps, syllabic spread) plus the channel role and, when available, the coarse spectrum. General-role channels with weak evidence show **Classify?** and the operator's choice sticks. |
| Masking | Instruments duck under a leading voice, capped at 4 dB (`maxDuckDb`), only when not above the voice's priority. (Spectral masking EQ stays with the existing AI Engineer recommendations.) |
| Short-term / integrated loudness, peak and headroom | Existing meters. No rise near the ceiling (true peak within 1 dB) or 4 LU over target; over the ceiling the AI eases down; no channel raised into −3 dBFS peaks; optional **Hold loudness** with one slow common offset (0.3 dB/s). |
| Priorities, profiles, exclusion, locking | Per-channel priority 1–5, AI on/off (exclusion returns to 0 dB), lock (offset frozen); four profiles; Gentle / Balanced / Strong with configurable speed, sensitivity and maximum movement. |
| Learning from an approved reference | **Learn** (instant) or **Learn and balance** (10 s), stored per channel name. |
| Modes | Suggest only, Learn and balance, Live auto mix, Hold, Manual override (as ownership), Restore previous mix (glide), Stop, Undo. |
| Independent engines | FOH channels, Broadcast channels, FOH buses, Broadcast buses — separate settings, state and gains. **FOH is off by default** and must be allowed per session. |
| AI Control Room | Balance the entire mix, maintain my current mix, improve vocal clarity, balance the choir, increase instrument presence, maintain the selected broadcast loudness, lock a channel, stop automatic adjustments — with reasons, Review, Apply (approval while live) and Undo. |
| Interface | Compact **AI Mix Assistant** panel: Mixer (header button **AI Mix**), Broadcast (tab **AI Mix**), AI Engineer (**AI Mix** in place of the channel analysis). Shows AI-enabled channels, locks, applied offsets, previous and recommended levels, confidence, owner, target loudness, profile, strength, Learn / Start / Hold / Stop / Restore / Undo / Apply. Channel strips, Option C navigation and cards unchanged. |
| Projects | Optional `<AIMix>` section, strictly validated in two steps (nothing applied on error), written only when AI Mix settings differ from the defaults. Loading never starts automatic control and never re-allows FOH. |

### Safety rules (each covered by a test)

Ownership per channel, highest first: Excluded → Locked → Manual (any fader move: frozen 8 s) →
Automation (a Broadcast lane in Read/Touch/Write while playing) → AI. Rises are half the speed of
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
Room, projects). All 42 native groups (41 existing + `testAiAutoMix`) and CTest pass locally.

| Scenario | Result |
| --- | --- |
| Lead vocal entering and leaving | Keys too loud by 20 dB: −5.3 dB under the vocal (bounded by Balanced's 6 dB), easing back to −0.7 dB after the vocal leaves; lead never moved; max step 0.067 dB/tick |
| Quiet and loud singers (choir) | Gap 12.0 → 6.7 dB (closer, natural differences kept) |
| Multiple simultaneous vocals | No flip-flop of the leading channel; ≤ 4 reversals in 90 s |
| Choir and instrumental passages | Choir profile and anchor fallback to the loudest priority channel |
| Speech over music | Speech detected (confidence 100 % with the Speech role); pad −5.3 dB under speech |
| Sudden drum transients | Offset steady within 1 dB once settled; ≤ 4 reversals in 2 min |
| Silent channels, background noise | Classified Silent / Noise; never raised |
| Manual override | Offset frozen the moment the fader moves (host and engine), AI resumes after 8 s |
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

## Not done / limits

- No recordings of real performances are in the repository; "representative multitrack" here
  means synthetic level patterns (DSP) and sine sources through the real audio callback (native).
  The objective comparison should be repeated with recorded stems of the church's own services.
- No loudness-matched listening test has been performed. **No claim of professional mixing
  quality is made**; that needs supervised listening by the operator.
- Speech/singing detection uses level patterns, roles and a coarse spectrum, not pitch tracking:
  general-role channels will often ask for classification. That is by design.
- Spectral masking is handled through capped ducking and priorities; the AI does not change EQ.
- Hosted CI (Windows, macOS) and the show-PC benchmark are pending approval.
- Projects saved with AI Mix settings contain `<AIMix>` and do not open in 0.29.0-rc2; projects
  that never used AI Mix are unchanged.
