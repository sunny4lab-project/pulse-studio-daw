# Broadcast Program Master, Output Manager and Control Room (BC-PM-01)

Branch `broadcast-program-master`, based on `ai-automix` `479ee48` with the broadcast limiter fix and bus
compressor (`broadcast-output-quality` `bfa646e`) merged. The frozen `release-candidate` (`6478b8c`) is unchanged.
A targeted change to Broadcast Control only: the navigation rail, mixer channel strips, broadcast channel rows
and other workspaces are unchanged.

## Signal chain (engine, `AudioEngine.h`)

```
Broadcast tracks / FOH-follow channels -> broadcast buses (racks, faders) -> sends
  -> [PRE tap] -> input gain -> EQ -> Program Master rack -> bus compressor -> true-peak limiter (ceiling)
  -> [PROGRAM tap -> programme recorder] -> output gain (AUX 1, <= 0 dB) -> A/V delay -> loudness / true-peak meters
  -> Broadcast 2 / 3 copies (trim <= 0 dB) -> destination stage (mono fold, trim <= 0 dB, mute) per destination
  -> Control Room (own output pair only)
```

- Reuses the existing Broadcast engine, AUX 1 mapping (Broadcast 1), the Broadcast 2/3 copy outputs, the
  loudness meter, the limiter and the multitrack recorder class. No allocation in the callback: the tap and cue
  buffers (2 x 2048) are sized at construction, like the broadcast buses.
- Everything after the limiter only attenuates (output gain, Broadcast 2/3 trims, destination trims, mono fold),
  so the true-peak ceiling holds on every destination.
- FOH-follow channels tap after the FOH channel EQ / dynamics and before the FOH fader (as before); the signal
  flow inspector states this for the selected channel.

## Interface (Broadcast Control only)

**Program Master** (right of the broadcast console, always visible): full-length output fader, large stereo
meters with peak hold and clip latch, dB scale, limiter gain-reduction bar, input gain, mute, rack, EQ/dynamics
shortcut, limiter ceiling (-0.1 to -9 dBTP), short-term loudness in large type against a selectable target
(-14, -16, -18, -20, -23, -24), momentary, integrated, loudness range and true peak, meter reset, limiter
reduction, AI Mix effective gain, A/V delay and total broadcast latency, programme recording, destination status.

**Dock** (below the console, collapsible; the header always shows destination, monitor and diagnostic status):

- *Outputs*: one column per destination: editable name, arming, output pair (real channel names), device and
  backend, status, mono/stereo, mute, trim and signal meter. Status never claims reception: "Sending signal |
  reception not confirmed", or "return: signal present / silent" when the Control Room return is set for it.
- *Control Room*: monitor output pair, source (programme before mastering, after mastering, a destination's
  output, external return), return input, PFL / AFL cue of any broadcast channel or bus, level, dim (-20 dB),
  mono check, mute, monitor and return meters.
- *Processing*: the existing broadcast EQ and bus compressor rows (moved here from Setup), Live / Quality mode,
  Program rack, compressor reduction and latency breakdown.
- *Signal flow*: Input -> Broadcast track -> Broadcast bus -> Program Master -> Destinations for the selected
  channel, with source, tap point, levels, mutes and signal presence at each stage.
- *Diagnostics*: signal present but output disarmed; missing hardware outputs; same input on left and right;
  left-only / right-only programme; clipping; excessive limiter activity; programme silent while inputs have
  signal; program master muted on air; unavailable device or driver; silent return. Each condition must persist
  (2 to 10 s) before it is reported. The former Log / Export log buttons are here.

Compact layout (below 1150 x 760): narrower master strip and the dock starts collapsed (status line visible)
until the operator opens it. Captures at 1700 x 1000 and 1360 x 800: `PulseStudio-UI-Broadcast-*.png`
(`--capture-ui`).

## Safety rules

- Arming needs LIVE off; disarming works any time; routes change only with audio stopped; changing a route
  disarms all auxiliary and Broadcast outputs; every device start or stop disarms them (no destination comes
  back on air after a reconnect). Arming is never saved in the project.
- A pair is used by one output only: FOH, the AUXes, Broadcast 2/3 and the monitor pair are mutually exclusive
  in every setter and again when a project loads; a colliding monitor pair is never written.
- External return inputs are monitored only and refused when they already feed the broadcast mix (feedback).
- Monitoring is computed after every transmitted and FOH output is final and writes only its own pair.

## AI Mix coordination

- Broadcast loudness was metered after the output gain, so lowering the Program Master output made AI Mix
  raise the channels. The host now removes the output gain from the reading (muted output reads as no
  measurement), so the output fader and the AI no longer fight.
- AI Mix holds its loudness share (no raise) while the output limiter reduces more than 3 dB or the bus
  compressor's glue band more than 6 dB (FOH: its master limiter). Channel and bus balancing keep the existing
  combined +6 / -18 dB cap; manual override, locks, automation ownership and FOH isolation are unchanged.
- The AI Mix Assistant stays on the Broadcast page (AI Mix button); the Program Master shows its mode and
  average effective offset.

## Broadcast Quality mode (evaluation and implementation)

Latency-producing plug-ins on a broadcast *bus* or *track* would put that source out of time with the rest of
the programme; on the *Program Master* rack the whole programme passes through the plug-in, so nothing goes out
of alignment and only the total latency changes. Implemented accordingly:

- **Live** (default, unchanged): every broadcast rack runs zero-latency plug-ins only.
- **Quality** (Processing tab, audio stopped): latency plug-ins on the Program Master rack are processed; their
  reported latency is added to the total shown on the master. Bus and track racks stay zero-latency. The A/V
  delay remains the operator's control; reduce it by the shown rack latency to keep picture sync.
- Not done: per-bus delay compensation in Quality mode (would need alignment buffers per bus).

## Evidence (local, Ubuntu, Xvfb)

- Native `testBroadcastProgramEngine`: routing to three destinations, stereo integrity (left/right
  uncorrelated, left stays left), independent trims, trims never boost, destination mute / mono isolated;
  64 Control Room settings with every transmitted and FOH output bit-identical to a twin engine; monitor
  programme, dim, mute; PFL 0.200 vs AFL 0.050 at a -12 dB fader; colliding monitor pair never written;
  +12 dB input into the limiter: sample peaks -1.25 dBFS (ceiling -1) and -3.25 dBFS (ceiling -3) on all
  destinations; return feedback refused; programme recording (stereo WAV, no missed blocks); disarm on device
  restart.
- Native `testBroadcastProgramMaster`: every Program Master, destination, Control Room and Processing control
  reaches the engine; arming refused without a device; diagnostics report the missing device; project save and
  recall, defaults for older projects, clamping of invalid values, colliding monitor pair dropped, arming not
  restored; AI loudness raise / hold behaviour with output gain and limiter.
- DSP: loudness range (steady tone < 0.5 LU, 10 dB steps 8 - 11 LU), AI guard; all earlier DSP tests.
- Native suite: **45 of 45 groups pass** (43 earlier + `testBroadcastProgramEngine` + `testBroadcastProgramMaster`);
  DSP tests pass.
- Cost: Control Room plus an AFL cue add about 3 - 4 us per 256-sample block (about 170 us for the whole
  broadcast chain in the test, 5333 us deadline). New memory: three 2 x 2048 float buffers (48 KB) and the
  programme recorder's FIFO while recording. No analysis in the callback beyond one histogram increment per
  100 ms for the loudness range.

## Physical acceptance still required

- Real interfaces on Windows (ASIO / WASAPI), macOS (Core Audio) and Linux: channel names, pairs beyond 2,
  disconnect / reconnect during a service, return monitoring from a real encoder.
- Listening: monitor dim/mono, PFL/AFL, programme vs destination; loudness readings against a reference
  meter (this meter is not IEC/ITU conformance-tested).
- Encoder chain: true peak at the encoder input, A/V sync with the new 10.75 ms (plus rack) latency.
- Operator review of the layout on the show screen size; CI build on Windows and macOS (not run).

## Phase 1: Main Stereo Master and output isolation (branch `phase1-master-outputs`)

**Main Stereo Master (Mixer).** `Source/Pages/MainStereoMaster.h`, placed at the right of the Mixer when the strip area is at least 600 x 420 px (206 px wide below 1000 px of strip area, 236 px above). The pinned master strip, channel strips and inspector are unchanged. The section owns no audio state: the fader mirrors the `master` slider both ways, Mute writes `masterMute`, the limiter controls write `limiterEnabled`, `limiterCeiling` and `limiterRelease`, and the output selector calls `setOutputPair(0, …)`, which refuses a pair in use by an AUX, Broadcast destination or the monitor, and refuses any change with audio running. The Main limiter is the existing sample-peak, zero-latency limiter; its meter readout is labelled as an estimate. Processing latency shown = input alignment (plug-in delay compensation) + master insert latency; the device output latency is shown separately.

**Program Master additions.** Bus-compressor (glue band) gain reduction is drawn beside the limiter's and shown as "Comp" in the readout; it reads the current-block value, so the Processing tab keeps sole ownership of the peak-since-last-read exchange. B1-B3 arming buttons sit on the bottom row; arming needs LIVE off and a routed, available pair; disarming always works.

**Isolation evidence** (`Source/MasterIsolationTests.h`, two engines in lockstep, outputs compared bit for bit):

| Check | Result |
|---|---|
| Main fader, mute, limiter on/ceiling/release changed on 96 blocks → Broadcast 1-3 | bit-identical, for an own-patch broadcast feed and for a feed following FOH |
| Broadcast output gain, input gain, ceiling, quality mode, dynamics, EQ, A/V delay, destination trim/mute/mono changed on 128 blocks → Main | bit-identical, both feed types |
| Impulse onset on Main with Broadcast off / live / quality + dynamics + 120 ms A/V delay | sample 2065 in all three (no added Main latency) |
| Broadcast 1 impulse onset vs Main | +516 samples = reported latency (10.75 ms at 48 kHz) |
| FOH AI offset → Broadcast; broadcast AI offset → Main | bit-identical |
| Broadcast copy or AUX pair set onto the Main pair; two copies on one pair | not written, Main bit-identical, second copy rejected; colliding saved monitor pair dropped on load; setters refuse with no device |
| Destination trims x8 and +inf, +12 dB input, -1 dBTP ceiling | worst sample peak -1.25 dBFS, all finite |

Not covered by an engine test: a Main master insert plug-in changing Broadcast (the broadcast taps sit before the master insert rack in the callback; verified by code reading, and with the sandbox effect only through the existing Main tests).

**Measurements (local, Ubuntu, Xvfb, Release build).** Broadcast callback 172-178 µs per 256-sample block with three destinations (5333 µs deadline, about 3.3 %). Main Stereo Master refresh 3.2 µs per update on the message thread; component 8.6 KB; no audio-thread or buffer memory added in Phase 1 beyond the Program Master's earlier ~48 KB. Main path latency unchanged (impulse test above).

## Phase 3: Independent Control Room monitoring (branch `phase3-control-room`)

Extends the Control Room above (same engine state, same `renderMonitor`, same dock tab); nothing was duplicated.
Based on `release-candidate` `3ebe3ee`. Engine: `AudioEngine.h` (Control Room block), helpers `Source/ControlRoom.h`,
project attributes `BroadcastOutputProject.h`, interface `Pages/BroadcastDock.h`, tests `Source/ControlRoomTests.h`.

**Signal position.** The Control Room now runs last in the audio callback, after the Main output, the Main recorder,
Broadcast 1-3 and the programme recorder are final. It reads taps and finished outputs and writes only its own pairs.
The Main pre-master tap (2 x 2048 floats, allocated at construction) is copied only while that source is selected.
PFL / AFL of Main channels and buses writes the existing cue buffer only.

| Requirement | Implementation |
|---|---|
| Main Stereo and Broadcast Program, pre and post master | Sources: Broadcast before / after mastering (as before), **Main before master** (before master inserts, fader and limiter), **Main Stereo output** (the final Main samples). |
| Broadcast destinations 1-3 | Destination output source with a B1 / B2 / B3 selector (after each destination's trim, mute and mono). |
| External return | As before (refused when the input feeds the broadcast mix). |
| Dedicated headphone and speaker routing | Speaker A (the original monitor pair, `bcMonitorPair`), speakers B and C, and a headphone pair. One speaker set plays at a time (A / B / C / Off); switching fades the old set out and the new one in over one block. Headphones always play, with their own level and mute. |
| Channel and bus PFL / AFL | Broadcast channels and buses (as before) plus **Main channels** (PFL after trim, EQ and dynamics, before the fader; AFL after fader, pan and inserts) and **Main buses** (PFL after bus inserts, before the fader; AFL after fader and pan). The cue always reaches the headphones; "Cue to spk" decides whether it also replaces the programme on the speakers. |
| Solo Clear | Ends every PFL / AFL (`Engine::clearCue`). Mix solos are mixing controls and are not touched. |
| Monitor level, dim, mute | Speaker level, dim (depth -6 to -40 dB, default -20), mute; headphone level and mute; mono check on both. |
| Mono compatibility and correlation | Correlation (-1..+1) and mono-sum level relative to the channel average (0 dB in phase, -3 dB uncorrelated, towards -60 dB anti-phase), integrated over ~300 ms on what the speakers carry (the headphones when no speaker set plays), before level and mono fold. |
| Reference listening level | REF recalls the stored speaker level (and clears dim); Set ref stores the current level; the calibrated SPL (default 79 dB) is shown in the tooltip. Saved with the project. |
| Multiple speaker destinations | Speakers A, B, C. |
| Presets and recall | Six presets: source, destination, speaker set, speaker and headphone level, dim depth, dim, mono, cue routing. Recall never changes a pair, return input, mute, arming, LIVE or anything transmitted. Saved as project attributes. |
| Named channels and route availability | Output and return lists use the device's channel names. Each Control Room output shows Ready / Missing (pair not on this device) / In use / No device / -, and an unavailable saved pair stays listed as "(unavailable)". |

**Safety rules (in addition to the ones above).**

- A Control Room pair is refused when it is FOH, an AUX, a Broadcast copy or another Control Room output; the FOH, AUX
  and Broadcast setters now refuse every Control Room pair (before: speaker A only). At run time a colliding pair is not
  written (the first slot keeps it); on project load colliding pairs are dropped.
- Control Room setters never arm, disarm or switch LIVE, and are allowed during LIVE because they carry no programme.
- Device start resets the Control Room ramps, so monitoring fades in from silence after a reconnect; device stop clears
  availability and meters (arming was already cleared).
- Safe startup on project load: no cue, no mute carried over, speaker and headphone levels no louder than the
  reference level, destinations disarmed.
- Recording and rendering: the Main recorder and the programme recorder write before the Control Room runs; timeline
  export renders from the timeline source and never runs the device callback, so the Control Room cannot reach it.
- PFL is independent of channel mute, fader, bus assignment and Main / Broadcast routing. When the mix skips the cued
  channel (silent everywhere, or Main / Broadcast not rendered), its trim, polarity, EQ / tone and dynamics run on a
  cue-only copy of the processing state, seeded read-only from the channel, and write only the cue buffer: the
  channel's own state, inserts, buses and sends are untouched, and channel inserts (post-fader in this engine) never run
  for the cue. A muted Broadcast bus PFLs its contents without running its rack; while Broadcast is off, an own-patch
  broadcast input is heard pre-rack. AFL stays after fader and mute. One cue target at a time.

**Evidence.** CI on Windows, macOS and Ubuntu: run [48586909463](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48586909463) at `c4d9f5b` and run [48593669949](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48593669949) at `1f9bc4e` (PFL fix), all
green. Locally (Ubuntu 24.04, Xvfb, Release): native suite 48 of 48 groups pass (47 earlier
plus `testControlRoom`); `testBroadcastProgramEngine` keeps its 64-setting isolation check; `testBroadcastProgramMaster`
covers the new dock controls and project recall.

- `testControlRoom`: 384 Control Room settings (6 sources, speakers A/B/C/off, headphones, 5 cue targets with PFL/AFL,
  cue routing, dim depth, mono, mute, preset store/recall, reference, Solo Clear) against a twin engine: Main,
  Broadcast 1-3 and every other output bit-identical, the recorded programme files bit-identical; arming, LIVE, trims,
  faders, solos and automation unchanged. Main post monitor equals the Main output sample for sample; Main pre 0.200
  vs post 0.100 at master 0.5; each destination monitored after its own trim; speaker switching, headphone level and
  mute, dim depth; Main channel PFL 0.200 / AFL 0.050 at fader 0.25; Main bus PFL 0.200 / AFL 0.100 at fader 0.5;
  cue on headphones only; Solo Clear; correlation 0 / -3 dB (uncorrelated), +1 / 0 dB (identical), -1 / -60 dB
  (anti-phase); reference store and recall; presets; pairs colliding with FOH, AUX or another Control Room output never
  written; setters refuse pairs without a device; a pair beyond the device's outputs is not written; device stop and
  restart (disarmed, LIVE off, fade-in from silence, nothing on air); project recall, clamping, dropped pairs, older
  projects and safe startup.
- PFL independence (`1f9bc4e`, twin engine): PFL reads 0.064 with the channel audible, muted, at fader -inf, with no
  broadcast feed, unrouted (Main pair unavailable and Broadcast disarmed) and as a broadcast-channel cue; trim, EQ and
  dynamics are in it (trimmed input 0.283); muted Main bus and muted Broadcast bus PFL 0.064; AFL on the muted channel
  and bus silent; PFL / AFL switching; Solo Clear leaves mute, faders, routing, arming and LIVE unchanged; unmuting
  after PFL stays bit-identical; insert blocks equal with and without the cue; Main, Broadcast 1-3 and the recorded
  programme bit-identical throughout. Fallback cost about 7 us per 256-sample block, 0 missed deadlines in 6300 blocks.
- Cost: no measurable difference at 256 samples in the test (about 173 us per block either way, 5333 us deadline);
  48 KB more buffers (Main pre tap) per engine.

**Physical acceptance still required** ([HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §5): listening checks of every
source, speaker set and the headphones on real outputs; PFL / AFL by ear; dim and reference against an SPL meter;
correlation against a reference meter; disconnect / reconnect during monitoring; operator review of the Control Room tab.
