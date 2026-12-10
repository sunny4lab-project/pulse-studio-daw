# Phase 5: professional AI mixing (AI-P5-01)

Branch `phase5-ai-mixing`, from `development` after Phase 4 was consolidated (`development` fast-forwarded to
`phase4-advanced-routing` `9bfc1b3`, then `a22a129` with the LIVE routing block, merged into this branch). `main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) are unchanged.
PH2-01 stays open.

**Status: implemented and tested with synthetic signals only. Validation with real multitrack recordings and manual
reference mixes has not been done: no such recordings are in the repository or this environment.** Every result
below that comes from synthetic audio says so.

## What existed and was kept

The verified AI Auto Mix (`AutoMixEngine.h`, `AutoMixHost.h`, AI Mix Assistant panel, AI Control Room) and the AI
Engineer rules (`MixAnalysis.h`, per-channel FFT in `ChannelSpectrum.h`) are unchanged in behaviour:

- separate AI gain offsets for FOH channels, Broadcast channels, FOH buses and Broadcast buses, applied in the existing
  gain stage (no added latency), never moving faders;
- ownership (Excluded, Locked, Manual with hold or until released, Automation, AI), dead band, dwell, rate limits,
  output protection, ducking limit, cumulative channel + bus limit;
- Suggest / Learn and balance / Live / Hold / Restore / Undo, FOH off by default, loading never starts control;
- the legacy fader-riding modes (Mixing mode Manual / Assisted / Autonomous / Hybrid on the mixer and Broadcast page)
  and the AI Engineer suggestions.

All 59 existing native groups still pass (see Verification).

## What Phase 5 adds

| Requirement | Implementation | Where |
| --- | --- | --- |
| Intelligent gain staging | Input-peak targets per recognised source (voice -12, drums -8, bass -12, others -14 dBFS); clipping first (priority 0); trim steps bounded by the operator's *max trim step*; a dead-steady low channel (likely hum or hiss) is never raised | `ProMix.h` `analyse` |
| Instrument, vocal and speech recognition | Speech, singing voice, drums, bass, keys, guitar from 9 FFT bands, measured crest factor, level spread and syllabic gaps; the operator's mixer role always wins and is refined (speech vs singing, keys vs guitar); confidence lowered without FFT data | `recognise` |
| Frequency masking, competing frequencies | Pairwise, per band (315 Hz-10 kHz, kick vs bass in 20-160 Hz), on post-fader levels; the lower-ranked channel masks when it is within 6 dB of (or above) the protected one; severity weighted by speech band importance | `maskingConflicts` |
| EQ, compression, de-essing, dynamics | High-pass by source, 500 Hz mud cut, 2.5 kHz presence for the leading voice when clarity is low, masking cut on the competing instrument, de-esser on / deeper, compression for inconsistent voices and bass, gate for noisy voices with pauses. Only on flat strip EQ bands still near their default frequency; never on tone-bypassed strips; every value bounded by the operator's *max EQ change* | `analyse` |
| Independent AI for Main Stereo and Broadcast | One state per mix: mode, limits, profile, Hybrid hand-over, analysis, quality, queue, journal, bypass, reference. Level changes go to that mix's own AI gains only | `ProMixHost.h` |
| Vocal clarity and intelligibility | Clarity index: importance-weighted (ANSI S3.5 octave weights) voice-to-accompaniment ratio per band, 0-1; drives presence and masking proposals; the AI Auto Mix ducking and balance keep the voice ahead | `clarityIndex` |
| Adaptive instrument and vocal balance | AI Auto Mix engine (unchanged), now bounded by the Phase 5 limits and Hybrid ownership | `AutoMixEngine.h` |
| Clipping, excessive noise, inconsistent levels | Clipped meter frames in 10 s; noise floor from the quietest tenth of the window when the channel really pauses; level spread (stricter for sustained sources, looser for speech and drums) | `detectIssues` |
| Genre and worship-service profiles | Contemporary worship, Traditional hymns and organ, Gospel, Acoustic worship, Choir and orchestra, Speech and sermon, Prayer and communion, Rock and pop concert: balance profile, Main and Broadcast loudness, tonal target, clarity target, peak-to-loudness window, voice compression ratio | `profiles` |
| Reference-track analysis | WAV/AIFF/FLAC up to 20 min: BS.1770-4 integrated loudness (K-weighting for any rate, absolute and relative gates), EBU loudness range, sample peak, crest, PLR, clipped samples, tonal balance (FFT, 9 bands); mix-versus-reference tonal comparison and mix-bus EQ notes | `measureLoudness`, `analyseReference`, `compareTonal` |
| Real-time mix quality | Score 0-100 at 5 Hz: clarity vs profile target, tonal error vs profile or reference, loudness error, PLR, clipping, masking, noise, inconsistency; notes explain each deduction | `assess` |

### Operating modes (per mix)

| Mode | Level riding (AI Auto Mix) | Processing proposals | Automatic processing |
| --- | --- | --- | --- |
| **Manual** | Live and Learn and balance refused; Suggest allowed; Apply refused | Shown as recommendations only; approval refused | Never |
| **Assisted** | Live and Learn and balance refused; Apply allowed (explicit) | Queued; each applied only when approved | Never |
| **Autonomous** | Live allowed within the limits | Queued for approval | Only with *Allow AI processing changes*, FOH allowed, priority 0-1, confidence ≥ 60 %, AI-owned channel, channel not feeding Broadcast, each change at most once a minute |
| **Hybrid** | Live allowed, only on channels handed to the AI (AI column); the others are *Engineer* and glide back to 0 dB; buses stay with the engineer | Queued for approval | As Autonomous, only on handed-over channels |

Switching to a mode without automatic moves holds a running engine. Changing the mode never starts anything.
**Default mode: Assisted** (owner decision, 2026-12-10): new sessions and projects without an `<AIPro>` section start
in Assisted, so Live and Learn and balance are refused until the operator chooses Autonomous or Hybrid. Three verified
groups that start Live (`testAiAutoMix`, `testBroadcastProgramMaster`; `testProMix` checks the default) got one setup
line that selects Autonomous; their assertions are unchanged.

### Live-service safety

- Smooth changes: processing glides at 0.1 dB per 15 Hz tick (1.5 dB/s), high-pass 10 Hz per tick, a de-esser or
  gate switching on starts just above off; levels keep the engine's slew, dead band and dwell, capped by
  *max AI gain speed*.
- Manual override and locking: AI Auto Mix ownership applies; any operator edit of a parameter the AI is gliding ends
  that change and keeps the operator's value, also through Undo and Restore.
- Adjustable limits per mix (Limits…): max AI gain change (0.5-12 dB), max AI gain speed (0.1-6 dB/s), max trim step,
  max EQ change. Defaults equal the engine's own limits, so nothing changes until the operator lowers them.
- Undo (last AI change: processing first, then levels), **Bypass AI** (unity AI gains and processing back to the values
  before the AI; release returns to the AI mix; no Start while bypassed), Restore settings before the AI.
- Main / Broadcast: Broadcast analysis never proposes strip processing (the strip is Main's and feeds Broadcast when the
  channel follows the mixer); a Main processing change on such a channel is never automatic and its approval says
  Broadcast hears it too. Bypass, mode, limits, profile and reference are per mix.
- Nothing in Phase 5 touches LIVE, auxiliary or broadcast-copy arming, bus direct outputs, record arming, routing or
  the device; the native test checks all of these before and after.
- Projects: optional `<AIPro>` section (version 1), written only when something differs from the defaults, validated
  strictly before anything changes (invalid mode, profile or limit refuses the project), stripped by the RC2 export.
  Project version unchanged (16). Loading never starts automatic control.

### Interface

AI Mix Assistant panel (Mixer header **AI Mix**, Broadcast tab **AI Mix**, AI Engineer **AI Mix**), one extra row:
**AI mode** (Manual / Assisted / Autonomous / Hybrid), **Proposals (n)** (approve / dismiss each, analysis and
masking notes, reference notes, Undo, Restore, service profile, load / clear reference track, allow AI processing,
Phase 5 analysis on/off) and **Bypass AI**. The footer starts with the quality score, clarity index and first note.
In Hybrid the AI column (shown as `AI*`) hands channels to the AI. Limits… has four more sliders. Channel strips and
other pages are unchanged. No new screenshots were taken in this round.

### Analysis data and cost

Phase 5 uses the AI Engineer's one-channel FFT capture: one channel at a time is copied by the audio callback
(4096 samples), analysed on the message thread, at most once a second per channel. While the AI Engineer page is
visible it services the capture; otherwise the Phase 5 host does. The callback condition gained one relaxed atomic
load (`aiAnalysis`). Without FFT data the analysis falls back to the engine's three bands (when measured) or a neutral
shape, with lower confidence.

## Verification (synthetic)

Local, Ubuntu 24.04 VM (4 vCPU), Release, JUCE 8.0.11:

- CI: run [48661818975](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48661818975) at `441fd75` green on Windows, macOS and Ubuntu (60/60 native groups and CTest on each).
- Native: **60/60 groups pass** (59 existing + `testProMix`) at the Phase 5 branch, also after merging `development`
  `a22a129`; baseline `development` `9bfc1b3` was 59/59 before any change. CTest (DSP) passes.
- `testProMix`: defaults (Assisted on both mixes, processing off, nothing running); Assisted refuses Live and Learn and balance; Manual refuses Apply and approvals while still
  analysing; Assisted approval of a gain-staging proposal on a clipping input glides the trim at ≤ 0.1 dB per tick and
  reports the Broadcast side effect; Undo restores; Broadcast analysis never proposes processing; Broadcast level
  offset leaves FOH gains at unity; Broadcast bypass gives unity gains while the engine keeps its offsets, Start refused
  while bypassed; mode change holds the engine; limits 2 dB / 0.5 dB/s held (Broadcast keys -1.27 dB, fastest
  0.50 dB/s); Hybrid: handed-over keys ridden, engineer's lead stays 0 dB with indicator 6; Autonomous processing only
  with *allow processing*, never on a Broadcast-shared or locked channel, bypass parks and restores it, Restore undoes
  it and keeps an operator's high-pass; quality 64 (clarity 0.61) with the vocal ahead vs 40 (0.33) with keys on top
  (sines); reference notes; profile per mix; nothing armed and LIVE unchanged; audio finite; project save/reopen,
  defaults write no section, malformed section refused with nothing changed, RC2 copy drops it; tick 36 µs mean,
  55 µs max (11 + 11 channels).
- DSP (`tests/ProMixTests.h`): mode rules, limits sanitising, recognition per source and role precedence, tracker
  statistics, gain staging bounds, processing recommendations and their suppression, issues, masking and lead-vocal
  protection, retuned bands left alone, clarity monotonic, EQ limit, BS.1770 (−20.0 LUFS for a −20 dBFS stereo sine,
  −3.01 LUFS mono 0 dBFS at 48 and 44.1 kHz, LRA of 10 dB steps), reference analysis and comparison, quality ordering,
  approval queue, journal glide / override / undo / bypass / restore, engine Hybrid ownership and limits.

### Callback deadlines with AI on and off (cloud VM)

`--benchmark --paced --seconds=40 --channels=32 --block=256`, alternating runs, commit `eeadd2a`. `--ai` now runs the
AI Auto Mix engines **and** the Phase 5 analysis for both mixes at 15 Hz (three times the console's 5 Hz) with FFT
capture servicing. Raw JSON in `docs/evidence/ai-p5-01/`.

| Run | AI | Mean % | p99 % | p99.9 % | Max % | Over deadline | Process CPU | RSS | AI side-thread tick |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | off | 5.90 | 10.85 | 37.8 | 84.1 | 0 | 8.31 % | 14 MB | - |
| 1 | on | 5.98 | 10.27 | 52.6 | 79.6 | 0 | 9.52 % | 15 MB | 691 µs mean, 3.2 ms max |
| 2 | off | 6.02 | 10.39 | 40.2 | 218.1 | 1 | 8.47 % | 14 MB | - |
| 2 | on | 5.78 | 10.17 | 44.0 | 101.0 | 1 | 9.17 % | 15 MB | 661 µs mean, 3.0 ms max |
| 3 | off | 5.54 | 9.48 | 40.6 | 97.0 | 0 | 7.92 % | 14 MB | - |
| 3 | on | 5.30 | 9.17 | 25.2 | 113.1 | 1 | 8.63 % | 15 MB | 628 µs mean, 1.5 ms max |

Callback mean and p99 are the same within run-to-run noise; single over-deadline blocks occur with AI off as with AI
on, consistent with the VM stalls documented in PH2-01. Process CPU rises by about 0.7-1.2 points (the side thread's
analysis), RSS by about 1 MB. **This is a shared VM, not the show PC: PH2-01 stays open** and the AI-on/off pair must
be repeated on the show PC (`--benchmark --realtime --ai` and without `--ai`, see HARDWARE_ACCEPTANCE §7).

## Validation with real recordings: not done

Required: real multitrack recordings with vocals, speech, drums, bass, keys, guitars and other worship instruments,
and the operator's manual reference mixes. None were available. The comparison tool is ready for them:

```
"Pulse Studio" --automix-compare <stems folder> [output folder]
```

Folder: one WAV per channel, `roles.txt`, `manual.txt`, `reference.txt` (operator fader levels), `settings.txt`
(`profile`, `strength`, `service=0..7`) and optionally `reference-mix.wav` (the operator's rendered manual mix). The
report now adds per mix: **vocal clarity index**, **share of time the leading voice is masked**, **tonal balance error**
against `reference-mix.wav` (or the service profile), **peak-to-loudness ratio**, **clipped samples**, next to the
existing integrated loudness, LRA, sample peak, vocal-over-rest, choir spread and balance error; and per stem the
**source recognised without its role** against the role, with an agreement count. Loudness-matched blind files and the
listening sheet are unchanged.

A 20-second synthetic smoke test (`docs/evidence/ai-p5-01/synthetic-compare-smoke-test.md`) only shows that the tool
runs; its numbers say nothing about real material. In it, role-free recognition got 2 of 5 stems right (keys, bass):
the gated-noise "vocal" read as speech, the noise "guitar" as a voice and the sine kick as bass.

## Limitations (honest)

- No real-recording validation and no listening test yet; all thresholds are heuristics, not a trained model.
- Role-free recognition cannot reliably tell a singing voice from a guitar or a kick-heavy drum mic from a bass with
  9 bands; the operator's role always wins and confidence is capped. Real recordings are needed to measure accuracy.
- The clarity index is SII-style band weighting of voice-to-accompaniment ratio, not a calibrated ANSI S3.5 SII; it
  ignores reverberation, the room and the PA.
- Mix tonal balance and quality are estimated from channel inputs × effective faders (before strip EQ and dynamics,
  bus processing and the room); Main and Broadcast output processing is not in that estimate.
- Spectral data is one channel at a time, refreshed about once a second per channel; fast changes are seen late.
- Channel-strip processing is shared by Main and Broadcast when the Broadcast channel follows the mixer, so the
  Broadcast AI cannot change processing and the Main AI never does so automatically on such channels.
- Reference tracks are analysed for the session only (not saved in the project); loudness uses sample peak, not true
  peak, for PLR.
- Automatic processing covers gain staging, high-pass, EQ, de-esser, compressor threshold/ratio and gate; plug-in
  parameters are never touched.
- UI: one more row in the AI Mix Assistant; not re-captured or checked against the UI parity contract in this round.

## Hardware and operator acceptance still required

See [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §7: AI on/off deadline pairs on the show PC, a rehearsal with
real sources in each mode, listening to Main and Broadcast separately, and the real-recording comparison above.
