# Pulse Studio - hardware acceptance checklist

**2026-12-17 — Owner-approved UI design lock:** [Mandatory native implementation contract and exact approved image files](../design/approved-ui/README.md). Branch `phase4a-approved-ui` begins at `36999dc` (source `951eb99`). Design assets and checklist only; no new native implementation, build, tests, CI or hardware acceptance. Claude Local implements and builds; Codex Local independently audits. Phase 4B remains on hold. PH2-01 remains open.

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — Pending on each supported show computer. Repeat the 16-channel paced helper workload and AI plus Broadcast comparison at 48 kHz. Record actual driver buffer size, glitches, misses, late inserts, per-process CPU, RSS and measured loopback latency. Switch between 64 and 512 frames while stopped, then restart and check the first block. Repeat shutdown and reload. Confirm delayed dry audio and instrument silence during a helper hang, and verify both output isolation and PDC after recovery.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

### Pulse Design Bridge Main Mixer (`18df710`, design freeze `b272bde`) — pending on the show system

No hardware evidence was recorded for this checkpoint. The local runs used a synthetic device.

- [ ] On the show display at 100 %, 125 % and 150 % Windows scaling, open the Main Mixer with the bridge on and with `--design-bridge off`. Record the source SHA from `--build-info`, the display size and the scale. Check the header, rail, strips, Master, Sections menu and Inspector for clipped text, blurred icons and misaligned controls.
- [ ] With the interface armed safely at a low monitor level, move a fader, the pan, and mute and solo on one strip and on the Master. Confirm the engine follows (meters, output) and the screen matches the engine after each change.
- [ ] Run a service-length idle period with meters active. Record CPU, peak working set and callback gaps beside the same run with `--design-bridge off`.
- [ ] Design freeze window frame: with the bridge on, the window has the Figma header buttons and no Windows title bar. On each show display, drag the header to move the window, snap it to both halves and a corner (Win+Arrow and by dragging), hover the maximise button for the snap flyout, double-click the header to maximise and restore, resize from every edge and corner, and minimise, maximise and close with the header buttons and with Alt+F4. Repeat on a second monitor with a different scale. Record any edge that does not resize or any button that does not respond.
- [ ] Master: double-click the Master name to open the full Master and again to close it; right-click it for the same. Turn the inactive Master knob area and confirm nothing changes (the knob is reserved; the stereo output is unaffected).
- [ ] Main Mixer Sections: right-click the Sections button and run each view action (strip width, bank, Add channel, Tracks, DCA groups, plug-in racks).

### Follow-up to §16 — pending on the show system

- [ ] Record source SHA, OS, driver, device identity and channel order. On appropriate hardware check physical 257/258 and 1025/1026 alongside instruments 1 and 8. Include aliases, custom L/R, disabled right, reconnect and output conflict refusal. Verify Main, Broadcast and IEM fader and effect isolation.
- [ ] Open an integer-only project with ambiguous routes. Cancel after one choice and check the current mix. Reopen, choose both origins on different channels, save a copy and check recall. Check sidechains, scenes and old presets separately.
- [ ] Float, resize, dock and close Settings during a monitored stream. Log callback gaps and device resets. Confirm bypassed latency preview before activation.
- [ ] Run matched paced sandbox and AI plus Broadcast cases. Record rate, buffer, duration, p99, p99.9, maximum, misses by cause, CPU, peak RSS, allocations, late blocks per helper and measured impulse offsets. Exercise delayed replies, hang, crash and restart using the built-in test helper. Record audible discontinuities separately.

This checklist covers the device-dependent checks that CI cannot perform.
Use a test project and a low monitor level. Do not make routing changes during
a live service. A screenshot of the Figma prototype is **not** device evidence.

Run `tools/showpc-check.ps1` first and follow the order in
[SHOW_PC_RUNBOOK.md](SHOW_PC_RUNBOOK.md); this page holds the pass criteria.

## Equipment and connection

Pulse Studio is qualified against **the audio hardware the show actually uses**.
No particular brand or model is required: any interface with a working driver for
the platform (ASIO or WASAPI on Windows, Core Audio on macOS, ALSA/JACK on Linux),
including network audio virtual soundcards, follows the same steps.

- The show computer with the interface's current driver installed and running.
- If the show uses more than one interface or driver (for example a console's USB
  audio and a network audio virtual soundcard), test each one as its own
  configuration.
- Configure the driver at the intended sample rate (48 kHz is the reference) and
  channel count, then confirm the actual enabled channel count in Pulse Studio. Do
  not assume a channel count from what the driver advertises.
- A physically separate stereo output pair for the broadcast return, if the
  interface exposes one. Keep the FOH route unchanged while checking it.

**Reference devices (optional).** Development has used a Behringer WING (USB and
Dante), Dante Virtual Soundcard and a Focusrite interface as reference hardware.
They are examples of the driver types above, not requirements: results on them
do not qualify other hardware, and other hardware does not need them.

## 1. Driver discovery and setup

1. Open **Settings → Audio devices** (or click the engine status in the status bar), stop transport and turn LIVE off.
2. Click **Refresh devices** and check **Discovered devices**.
3. Choose the actual backend and named input/output device in the setup card.
4. Select 48,000 Hz and start at 256 samples. Connect, then inspect the active
   input/output lists. Repeat at 128 and 512 only if the driver offers them.
5. Check that the app does not claim a connected device when the driver is
   offline and that setup survives a safe restart.

**Pass:** device and backend names match the OS driver; sample rate, buffer,
enabled channel names and counts are correct. No silent device substitution or
unexpected LIVE activation occurs.

## 1b. Channel configuration (DEV-02)

0. Run `"Pulse Studio.exe" --probe-channels ASIO` (or without a backend name for all) with
   other audio applications closed. It opens and closes 0/2, 2/0, 1/0, 0/1, 2/2 and all/all
   on each device without playing anything and writes `PulseStudio-channel-probe.txt`.
   Attach the file: it is the record of what the real driver accepts and refuses.
   A driver call that does not return within 15 s is reported as HUNG and that device is skipped.

   **Result 2026-12-11, show PC (DESKTOP-12KUPVM, Windows 11, build of `f50b4e9`):** Focusrite USB ASIO
   (2 in / 2 out) opened 0/2, 2/0, 1/0, 0/1 and 2/2 with exactly the requested channels. Windows Audio and
   DirectSound: every attempted configuration opened as requested, except Windows Audio Exclusive Mode,
   which refuses a mono input on "Analogue 1 + 2 (Focusrite USB Audio)" ("Couldn't open the input device!";
   2 inputs open). Realtek ASIO hung inside the driver's open() after several open/close cycles (probe
   since hardened). Dante Virtual Soundcard refused everything while DVS was not running.

1. With LIVE off, connect with **Input channels** / **Output channels** set to 0 / 2 (output only),
   then 2 / 0 (input only), then 1 / 0 and 0 / 1, then full duplex. On separate-endpoint backends (WASAPI,
   Core Audio, ALSA) also try a different input and output device.
2. Open **Channels...**, switch off output 1-2 and switch on a later pair, Apply.
   Check that LIVE is still off, the Main route did not move to another pair
   (Routing still shows the old pair; nothing plays on the new pair), and the
   Hardware channel assignment shows the enabled names and counts.
3. On ASIO, select inputs and outputs that are not the first channels (for example
   inputs 5-6 and outputs 3-4) and Apply.
4. Switch to another interface and back: its own channels, rate and buffer return.
5. Record any refusal or clamped channel set exactly as the setup card reports it.

**Pass:** every configuration the driver accepts opens as requested, limits are
named in the setup card, routes keep their physical channels, LIVE stays off.

## 2. Input channels and independent routing

1. With LIVE off, use **Create mixer inputs** to create muted strips for enabled
   input slots. Check the first, a middle, and the last available input.
2. Unmute one known-safe test input at a low level and confirm the source meter
   follows it without appearing in unrelated strips.
3. In **Routing Matrix**, send test audio to the intended bus; check that Mute,
   Solo and pan have the expected scope.
4. In **Broadcast Control**, create an independent broadcast channel, patch its
   input, select a broadcast bus, then choose the dedicated hardware stereo
   return pair.
5. Adjust a broadcast fader while watching the FOH/master path. Confirm the
   house path is not unintentionally changed by broadcast-only adjustments.
6. Verify left and right independently, including the physical return into the
   ATEM/OBS path, with any redundant ATEM audio processing disabled.
7. With LIVE off, open **Broadcast Control → Setup** and set **A/V sync** to
   120 ms; then resume the test feed. Measure the output against a matching
   zero-delay recording or clap/slate reference. Confirm only AUX 1 is delayed,
   FOH timing stays unchanged, and disarming/rearming produces silence during
   the delay's initial fill rather than old audio. Restore 0 ms afterwards.

   Positive delay makes broadcast audio **later**; it cannot correct audio
   that is already later than the video. Change it only with LIVE off. The
   broadcast true-peak limiter adds a fixed **48-sample** lookahead on top of
   this adjustment (1 ms at 48 kHz).

8. With a known broadcast test mix, use **Setup → Save scene** (slot 1),
   close and reopen Pulse Studio, restore the same project and press
   **Recall scene**. Confirm only broadcast fader, pan, mute, lock and mix mode
   change; no output becomes armed and routing does not move. Then modify one
   channel name, house/broadcast input assignment or broadcast bus patch and
   confirm Recall refuses to apply the old scene. Save it again only after
   verifying the revised patch. Saved slots are user-local, not part of the
   project file; no scene is applied automatically at startup.

9. With LIVE off, open **Broadcast Control → Setup → EQ**, enable the
   broadcast EQ and apply a controlled +3 dB change to the 1 kHz band.
   Restart the test feed and compare the physical AUX 1 return against the
   FOH output. Only broadcast should change. Stop LIVE, press **Flat**, and
   confirm the default 0 dB/bypassed signal path is neutral. Save the `.pulse`
   project, reopen it, and confirm the EQ values and enabled state are restored
   without arming a live output. Finally bypass EQ before normal operation.

10. With LIVE off, choose **Broadcast FX**. Load one known zero-latency stereo
    effect into the new independent rack, save the project, and confirm that
    recalling it restores its state and bypass. With low test levels, confirm
    the effect changes only AUX 1, not FOH or other AUX outputs. Try an effect
    that reports nonzero latency: since Phase 6 it loads (within 4096 samples per
    rack), is bypassed and listed in Broadcast Low latency mode, and runs aligned
    in Broadcast Compensated mode (section 8).
    Repeat at the actual device rate and buffer. Remove test effects afterward.

11. Feed a controlled high-frequency test signal into the broadcast mix and
    capture the physical stereo return at 48 kHz. Check the output with a
    trusted *external* true-peak meter and record its highest dBTP against the
    -1 dB nominal limiter setting, with documented headroom. Verify stereo
    balance and absence of clipping or limiter-induced dropouts. This 4x FIR
    limiter has not been certified against ITU-R BS.1770 conformance signals.

**Pass:** distinct house and broadcast levels/routes; correct stereo assignment,
no right-only output, no accidental feedback loop, and no broadcast signal
when the selected hardware pair is unavailable.

## 3. Buffer and stability check

1. Capture the idle Pulse Studio CPU and process memory footprint before
   loading plugins (Windows Task Manager/Resource Monitor, macOS Activity
   Monitor, or a Linux process monitor). Record the actual process RSS or
   working set, not the computer's total installed RAM.
2. Record actual rates, buffers, driver CPU load, peak levels, dropouts and
   write-error counts after a 10-minute controlled audio pass.
3. Load one known installed plugin at a time while LIVE is off; confirm the
   plugin scanner does not freeze the audio process.
4. Recheck 128/256/512 sample operation and compare the same signal path.
   Include a run at 0 ms and 120 ms broadcast A/V delay, watching CPU and
   audio deadline misses to confirm the delay stays low overhead.
5. Measure physical round-trip latency with an external loopback procedure if
   needed. The displayed buffer duration is **not** measured round-trip delay.
6. With the same 48 kHz / 256-sample routing, compare no plugin, one effect,
   four effects, and eight effects in **Broadcast FX**. Keep the same input
   signal and note the exact plugin name, version, preset, bypass state and
   sample-accurate latency reported by each plugin. For each step, capture
   60 seconds of peak driver CPU, process CPU/RAM, callback deadline usage,
   missed deadlines, dropouts and physical return latency. Repeat the
   10-minute stability test with the intended real-world chain at 128 and
   512 samples. Any problematic plugin should remain bypassed.

**Pass:** no audio-engine fault, unexpected disconnect, deadline miss, dropout
or escalating memory usage under the agreed test load. Record the exact
hardware/driver/plugin versions alongside the measurements.

### Real plugin-load measurements (fill in on the test machine)

Use the same project, interface, 48 kHz rate, buffer and monitored test input
for each row. Record CPU and *process* RAM from the OS process monitor and
deadline usage from exported Pulse Studio diagnostics. Do not substitute
synthetic DSP unit-test results for these measurements.

| Broadcast effects | Device / buffer | Pulse Studio CPU peak % | Process RAM peak MB | Callback deadline peak % | Missed deadlines | Measured return latency ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 0 (baseline) | | | | | | |
| 1 real plugin | | | | | | |
| 4 real plugins | | | | | | |
| 8 real plugins | | | | | | |
| Intended livestream chain, 10 min | | | | | | |

## 3b. MIDI input latency (instruments)

Needs a MIDI interface with an output and an input (or a driver loopback port) and one MIDI cable.

1. Connect a MIDI cable from the interface's MIDI OUT to the MIDI IN the instrument will use.
2. Open **Instruments**, choose the slot, set its MIDI input to that device (any channel).
3. Press **Latency...** and choose the MIDI output the cable comes from. Twenty probe notes
   (channel 16, velocity 1) are sent; instruments never play them. Press **Cancel** to stop.
4. Record the result line: MIDI round trip (median, min-max, jitter), probes returned, estimated
   input latency (half the round trip) and key-to-sound time at the current buffer.
5. Repeat at the show buffer size and with the show instruments loaded.

| Interface / driver | MIDI input | Buffer | Round trip median (ms) | Jitter (ms) | Returned | Key to sound (ms) | Result |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| | | | | | /20 | | Pending physical test |

Pass if every probe returns, jitter stays under 2 ms and key to sound is under 12 ms at the show buffer
(or the value the operator accepts for playing).

## 4. Save a diagnostic report

Open **Settings → Audio devices → Diagnostics → Export diagnostics** and save the generated
`.txt` file. It includes the selected backend, discovered endpoints, enabled
channel names, sample rate, buffer size, broadcast effect count and limiter
lookahead, engine faults, callback deadlines and write errors. No audio content
is captured. Review the report before sharing it if device or channel names
include private information.

For an operator handoff, open **Broadcast Control → Export log** and choose a
location for the current session's last 100 broadcast events. This is not a
complete audit trail, and the event history is not automatically preserved
when Pulse Studio closes. Check the text for sensitive channel names before
sharing it.

## 5. Control Room monitoring (Phase 3, CR-P3-01)

Use real speaker and headphone outputs that are not FOH, an AUX or a Broadcast destination. Keep LIVE off unless the
step says otherwise, and keep a hand on the speaker level.

1. Route speakers A (and B / C if present) and headphones in **Broadcast Control → Control Room**. Each output shows
   **Ready**; a pair already used by FOH, an AUX or a destination is refused. Record the channel names shown.
2. Listen to each source on speakers and headphones: Broadcast before / after mastering, B1, B2, B3, external
   return, Main before master, Main Stereo output. Confirm by ear that changing the source, level, dim, mono and mute
   does not change FOH, the Broadcast destinations or the external recorder (meter them separately).
3. Switch A / B / C / Off: only the chosen set plays, without clicks; headphones keep playing.
4. PFL and AFL a Main channel, a Main bus, a broadcast channel and a broadcast bus. With **Cue to spk** off the cue is
   on headphones only. **Solo clear** returns to the programme.
5. With an SPL meter at the listening position, set the speaker level for the agreed reference (e.g. 79 or 83 dB SPL
   with pink noise at -20 dBFS RMS) and press **Set ref**. Move the level, press **REF**, confirm the same SPL. Check dim
   depth with the meter.
6. Play a mono source, a wide stereo source and a polarity-inverted source; compare the CORR meter and mono reading
   with a reference correlation meter.
7. Store a preset, change everything, recall it: listening state returns; routing, arming and LIVE are unchanged.
8. Unplug the interface while monitoring, reconnect: every destination is disarmed, LIVE is off, monitoring fades in.
9. Save, close and reopen the project: no cue active, nothing muted from before, speaker level no louder than the reference.

| Check | Interface / driver | Result |
| --- | --- | --- |
| Routing and route status (1) | | Pending physical test |
| Sources and isolation by ear (2) | | Pending physical test |
| Speaker switching (3) | | Pending physical test |
| PFL / AFL / Solo clear (4) | | Pending physical test |
| Reference SPL and dim (5) | | Pending physical test |
| Correlation vs reference meter (6) | | Pending physical test |
| Presets (7) | | Pending physical test |
| Disconnect / reconnect (8) | | Pending physical test |
| Project reopen (9) | | Pending physical test |

## 6. Advanced routing (Phase 4, RT-P4-01)

Keep LIVE off unless the step says otherwise. See [ROUTING.md](ROUTING.md).

1. **Routing Matrix → Buses & flow**: route a bus to another bus and to **No output**, give a bus a stereo and another a
   mono direct output on free hardware outputs. Outputs used by Main, an AUX, Broadcast or the Control Room are refused.
2. Arm the direct outputs, turn LIVE on, meter each physical output: the subgroup, the stereo direct (L/R not swapped)
   and the mono direct each carry only their bus. Turn LIVE off: they stop.
3. Pre-fader AUX send to a monitor: pull the bus fader down; the monitor keeps playing, Main drops. Mute the bus: both stop.
4. Sidechain: key a channel compressor from a voice-over mic and confirm ducking by ear; key a real sidechain-capable
   plug-in and confirm it reacts to the key.
5. Latency: put a latency plug-in on a subgroup, switch to Compensated, measure a click through two paths with a loopback
   cable: they arrive together; compare with the reported Main path latency plus device latency.
6. Patch a loopback cable (or driver loopback) from an output to an input, declare it, and try to route that input to the
   same output: refused with the loop named.
7. Store two presets, recall each: routes change, every output is disarmed, LIVE is off.
8. Unplug the interface: warnings name the unavailable inputs and outputs; reconnect: nothing armed.
9. With LIVE on, try to change a channel's input and bus on a mixer strip: refused, selector unchanged, audio
   uninterrupted. Turn on **Allow live routing edits**: the button and Monitor panel turn orange; the same change now
   works without a dropout on the other outputs; a loopback route (step 6) is still refused. Turn it off. Faders, mute,
   solo, EQ, dynamics and PFL work throughout.

| Check | Interface / driver | Result |
| --- | --- | --- |
| Bus routes and direct outputs (1, 2) | | Pending physical test |
| Pre/post sends (3) | | Pending physical test |
| Sidechain (4) | | Pending physical test |
| Latency compensation and report (5) | | Pending physical test |
| Loopback refusal (6) | | Pending physical test |
| Presets (7) | | Pending physical test |
| LIVE block and Allow live routing edits (9) | | Pending physical test |
| Disconnect warnings (8) | | Pending physical test |

## 7. Professional AI mixing (Phase 5, AI-P5-01)

Keep LIVE off unless the step says otherwise. See [AI_PHASE5_REPORT.md](AI_PHASE5_REPORT.md).

1. Callback deadlines with AI on and off on the show PC: `--benchmark --realtime --seconds=600 --channels=<show count>`
   and the same with `--ai`, alternating, at least three pairs, on Balanced and High performance. Attach the JSON files.
   PH2-01 stays open until its own evidence is complete.
2. Rehearsal with real sources, Main and Broadcast separately, in each mode: Manual (nothing changes; Apply and Start
   Live refused), Assisted (approve two proposals, Undo one), Autonomous (Live within a 3 dB limit; allow processing
   on a channel that does not feed Broadcast), Hybrid (hand two channels to the AI; the others stay put).
3. Bypass AI during a song and release it: no clicks, the mix returns. Restore settings before the AI.
4. Move a fader and edit an EQ band the AI is changing: the operator's value stays.
5. Confirm LIVE, output arming and recording are never changed by the AI in any mode.
6. Listen to Main and Broadcast separately while the Broadcast AI rides: Main does not move.
7. Real-recording comparison: `--automix-compare` on at least one worship set and one sermon with the operator's
   manual reference mix; fill in the listening sheet blind.

| Check | Setup | Result |
| --- | --- | --- |
| AI on/off deadlines (1) | | Pending physical test |
| Modes in rehearsal (2) | | Pending physical test |
| Bypass / Restore (3) | | Pending physical test |
| Operator override (4) | | Pending physical test |
| No LIVE / arming changes (5) | | Pending physical test |
| Main / Broadcast isolation by ear (6) | | Pending physical test |
| Real-recording comparison and listening (7) | | Pending: recordings needed |

## 8. Broadcast plug-in delay compensation (Phase 6, BC-P6-01)

Keep LIVE off unless the step says otherwise. See [BROADCAST_PDC.md](BROADCAST_PDC.md).

1. Real latency plug-ins (for example a linear-phase EQ and a look-ahead limiter) on a Broadcast track, a Broadcast
   bus and the Program Master. In Broadcast Low latency they are listed as bypassed; switch to Compensated with audio
   stopped. Feed one click to two Broadcast tracks (one with the plug-in), record the AUX 1 return and measure the
   offset in samples (expected 0). Compare with the totals on the Processing tab.
2. With the same session, record Main (FOH) and confirm its latency did not change between Broadcast modes
   (expected identical arrival).
3. Main Compensated with a subgroup feeding another bus and both sending to an AUX: record the AUX, one click, a single
   peak. Sidechain: a ducker keyed from a talkback input after a latency plug-in; the ducking lines up with the key.
4. Crash-safe effect with latency: kill its helper (Task Manager / Activity Monitor) during a click loop; the click
   stays at the same sample on Main and on Broadcast.
5. Hardware insert: cable an outboard device to a free output pair and input pair, measure the round trip (record
   samples, ms, confidence, return level, three repeats), place it on a bus, compare a click through the insert with
   a dry channel (expected 0 samples). Unplug the return while LIVE: the path keeps its timing.
6. A/V sync: enter the measured video path delay (camera to programme output), A/V Auto, then film a clapperboard /
   sync flash and check the encoder recording with a frame-accurate tool. Record the residual shown and the measured
   offset in ms. Change Broadcast latency while LIVE: the delay is held; Re-sync applies it.
7. CPU and memory on the show PC with Broadcast Compensated and the real plug-ins (Task Manager or `--benchmark`).

| Check | Setup | Result |
| --- | --- | --- |
| Broadcast alignment with real plug-ins (1) | | Pending physical test |
| Main unchanged by Broadcast mode (2) | | Pending physical test |
| Subgroup sends and sidechain (3) | | Pending physical test |
| Crash-safe effect with latency (4) | | Pending physical test |
| Hardware insert round trip and alignment (5) | | Pending: outboard gear needed |
| A/V sync against video (6) | | Pending: camera / encoder needed |
| CPU and memory on the show PC (7) | | Pending physical test |

## 9. Advanced audio editing (Phase 7, ED-P7-01)

Keep LIVE off. See [AUDIO_EDITING.md](AUDIO_EDITING.md). Use real multitrack recordings (vocal, drums, bass, a full
mix) and note their SHA-256 before starting.

1. Time & pitch on a vocal, a drum loop and a full mix at 80 / 125 / 150 % and -5 / +3 semitones: listen for phasiness,
   transient smearing and pre-echo; compare against the original.
2. Sync a drum loop of known tempo to a project with a tempo change; record playback and check each hit against the
   click (expected within 1 ms).
3. Transient detection, split and quantise on a real drum track; count missed / extra transients.
4. Record three cycle passes from a physical input into one file, make takes, comp four ranges; listen across the
   seams.
5. Noise reduction on a real noisy recording (hum, hiss); spectral cut of a cough or squeak; listen for artefacts.
6. Audio to MIDI on a sung or played monophonic line and a drum track.
7. Render a 10-minute stereo clip while LIVE is on with the show workload: record callback deadlines
   (Export diagnostics) and CPU; the render must not cause misses (PH2-01 rules apply).
8. Save, move the render cache folder away, reopen: renders re-created; original files' SHA-256 unchanged.

| Check | Setup | Result |
| --- | --- | --- |
| Stretch / pitch listening (1) | | Pending: real recordings needed |
| Tempo sync on hardware playback (2) | | Pending physical test |
| Transients on real drums (3) | | Pending: real recordings needed |
| Cycle takes and comping from a physical input (4) | | Pending physical test |
| Noise reduction / spectral edit listening (5) | | Pending: real recordings needed |
| Audio to MIDI on real material (6) | | Pending: real recordings needed |
| Background render while LIVE on the show PC (7) | | Pending physical test |
| Recall with renders re-created, originals unchanged (8) | | Pending physical test |

## 10. Advanced MIDI production (Phase 8, MIDI-P8-01)

Keep LIVE off except where noted. See [MIDI_PRODUCTION.md](MIDI_PRODUCTION.md). Use the show's keyboard, a
licensed instrument in the rack and, if available, an MPE controller and MPE instrument.

1. Piano roll with mouse and keyboard on the show PC: create, move, resize, duplicate, delete, undo; audition from
   the key column through a rack instrument.
2. Play a chord into a rack slot with the arpeggiator, chord generator and repeater on; with the transport running
   the arpeggio must follow the click; stop the transport while holding keys: no hanging notes.
3. Cycle-record four passes from the keyboard into takes; choose takes; replace and overdub.
4. Sustain pedal, mod wheel, pitch bend and expression: record, edit in the controller lane, play back.
5. MPE controller into an MPE instrument (if available): per-note bend and pressure.
6. Export a MIDI file and open it in another DAW; import a third-party multitrack MIDI file with tempo changes.
7. With LIVE on and the show workload, play the keyboard through live MIDI effects and press **Panic**: Main and
   Broadcast must not change; record callback deadlines (Export diagnostics, PH2-01 rules apply).
8. Save, reopen, compare playback (format 18).

| Check | Setup | Result |
| --- | --- | --- |
| Piano roll and audition on the show PC (1) | | Pending physical test |
| Live MIDI effects with a keyboard (2) | | Pending physical test |
| Cycle takes, replace, overdub from a keyboard (3) | | Pending physical test |
| Controllers from real hardware (4) | | Pending physical test |
| MPE controller and instrument (5) | | Pending: MPE hardware needed |
| MIDI file exchange with another DAW (6) | | Pending operator test |
| Live effects and panic while LIVE (7) | | Pending physical test |
| Project recall (8) | | Pending physical test |

## 11. Native instruments (Phase 9, INST-P9-01)

See [NATIVE_INSTRUMENTS.md](NATIVE_INSTRUMENTS.md). Use the show's keyboard with sustain and expression pedals, and
the worship team's keys player for the listening checks.

1. Play every factory category (piano, EP, organ, synth, bass, pads, strings, drums, felt keys) through the show
   system; the music team rates each sound for Sunday use and notes level differences between presets.
2. Organ: drawbars, percussion, rotary slow / fast from the mod wheel; expression pedal as swell.
3. Import a licensed or self-recorded multisample (WAV / AIFF / FLAC); check mapping, layers, loop and choke.
4. Rehearsal: bass / piano split and piano + pad layer; switch performance sets between songs while holding the
   sustain pedal and chords: no gaps, jumps or hanging notes.
5. With LIVE on and the show workload, play dense parts on two or three native slots; record callback deadlines
   (Export diagnostics, PH2-01 rules apply); Main and Broadcast unaffected by switches and panic.
6. Save, reopen, compare (format 19 when splits or sets are used).

| Check | Setup | Result |
| --- | --- | --- |
| Listening review of factory sounds (1) | | Pending operator test |
| Organ controls and pedals (2) | | Pending physical test |
| Licensed sample import (3) | | Pending operator test |
| Splits, layers and set switching in rehearsal (4) | | Pending physical test |
| CPU and deadlines while LIVE (5) | | Pending physical test |
| Project recall (6) | | Pending physical test |

## 12. Phase 10 audio device and routing acceptance (AUD-P10-01)

Build: `phase10-integration` `fa2dbcb` (CI run 48815778224). See [PHASE10_INTEGRATION.md](PHASE10_INTEGRATION.md).
Run with LIVE off unless a step says otherwise. Use the show interface (Focusrite USB ASIO on DESKTOP-12KUPVM)
and, if available, one multichannel interface. A speaker or headphones on every physical output: listen for
anything that should be silent.

1. **Independent counts.** Audio interface: Input channels 0..max and Output channels 0..max are offered
   separately; set 2 / 0, 0 / 2, 1 / 0, 0 / 1, 2 / 2 and Connect each. The setup card names recording-only,
   playback-only or full duplex. Any driver refusal is shown verbatim.
2. **Recording only.** 2 / 0: arm a track, record 30 s from input 1 (mono) and input 1-2 (stereo), play back
   through Main on a later 0 / 2 connection. Main and Broadcast meters move while recording with no outputs.
3. **Playback only.** 0 / 2: play a project; nothing asks for an input.
4. **Mono output.** 0 / 1: Main selector shows `Out 1 (mono)` on a 1-output setup; programme plays as a
   mono fold on output 1.
5. **Main = No output.** Main master → Output → `No output (internal only)`. LIVE on: Main meters, loudness
   and limiter still work, **no physical output plays Main**. Then set Broadcast 1 (Broadcast dock or Outputs)
   to Out 1/2 on the 2-out Focusrite, arm it, LIVE on: only the broadcast programme plays on 1/2.
6. **Internal AUX / Broadcast.** Route AUX 2 and Broadcast 2 to a pair that is switched off (Channels...):
   the Outputs page shows "internal only"; nothing plays physically; arming works.
7. **Explicit No output everywhere.** AUX 1-3: Disabled; Broadcast 1-3: Not routed; Control Room: off; bus
   direct outs: none. LIVE on with signal: every physical output silent.
8. **Conflict messages.** Try to put AUX 2 on Main's pair, Broadcast 2 on AUX 1's pair and Main on the
   Control Room speaker pair. Each refusal names the destination that holds the pair ("Outputs 1/2 already
   carry Main ..."). With LIVE on, a change is refused with "Stop audio and turn LIVE off ...".
9. **ASIO shared device.** On ASIO the input device follows the output driver; choose inputs 1 and outputs 2
   only (0/1 + 1/0 combinations) and confirm the driver enables exactly those (compare with
   `--probe-channels ASIO`).
10. **Driver keeps outputs open.** If a driver opens more outputs than requested, the setup card says so and
    the extra outputs stay silent (listen on each).
11. **Hardware detection.** Hot-plug: disconnect the interface with LIVE off, reconnect, Refresh; the channel
    totals and names match the device; stored per-device counts return.
12. Save the project with Main on No output, reopen: Main is still on No output and nothing plays physically.

| Check | Setup | Result |
| --- | --- | --- |
| 1 Independent input / output counts | | Pending physical test |
| 2 Recording only (mono and stereo inputs) | | Pending physical test |
| 3 Playback only | | Pending physical test |
| 4 Mono output | | Pending physical test |
| 5 Main No output; Broadcast on the only pair | | Pending physical test |
| 6 Internal AUX / Broadcast | | Pending physical test |
| 7 Explicit No output on every destination | | Pending physical test |
| 8 Conflict messages | | Pending operator test |
| 9 ASIO shared device | | Pending physical test (driver-level probe done, see §1b) |
| 10 Driver keeps outputs open | | Pending physical test (Focusrite did not do this in the probe) |
| 11 Hot-plug and detection | | Pending physical test |
| 12 Project recall of No output | | Pending physical test |

## 13. Phase 1 corrective: independent Main and Broadcast mixers (P1-ARCH-01)

Replaces, wherever sections 2-12 mention them: **AUX 1 as the Broadcast output, arming / disarming outputs, the
broadcast feed switch and LIVE.** There is a Main Master and a Broadcast Master, each with its own output (or No output);
an assigned output plays as soon as the device runs. AUX 1-3 and Broadcast copies are optional and start on No output.
Simulated evidence: `testIndependentMixers` ([PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md)). Everything below is physical.
Concise run sheet for the acceptance session: [PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md).

1. **WING over ASIO, 48 in / 48 out (the reported failure).** New project, a few channels on WING inputs. Main Master on
   Out 1/2, Broadcast Master on another pair. Without pressing anything else: Main and Broadcast are both heard / metered
   on the WING; the Program Master shows ON AIR; the header shows Broadcast Output Active. No FEED OFF anywhere.
2. **Main-only / Broadcast-only / both.** Broadcast Master to No output: Broadcast outputs silent, Program Master meters
   still move (INTERNAL). Main to No output: Main outputs silent, Broadcast unchanged. Both assigned again.
3. **Independence by ear and meter.** Ride Main faders, mute, solo, EQ, Main Master mute: the Broadcast output does not
   change. Ride Broadcast faders, mute, solo, Broadcast Master mute: Main does not change.
4. **Defaults.** New project: Main and Broadcast channels unmuted, Broadcast counterparts at −12 dB, both masters
   unmuted, no solo; no AUX or Broadcast copy written to any output until assigned.
5. **Conflicts.** Try to put Main, an AUX, a Broadcast copy or a Control Room output on the Broadcast Master's pair: refused,
   naming the Broadcast Master. Choose a pair the device does not have: Broadcast Output Unavailable, nothing moves.
6. **Disconnect / reconnect** (USB or network cable): both mixers stop with the device; after reconnect Main and Broadcast
   resume on their saved outputs, nothing else is assigned, no click on the outputs.
7. **Legacy project** saved by an earlier build with Broadcast on AUX 1: it opens with the Broadcast Master on AUX 1's old
   pair and level, and the load notes list every change.
8. **Stereo-only interface** (e.g. Focusrite 2 x 2): Main on No output, Broadcast Master on Out 1/2: Broadcast heard, Main
   still metered.
9. **CPU / RAM** on the show PC with both mixers loaded (`--benchmark --broadcast-mix --channels=48`) and with the show
   session: record in the table of section 3.
10. **Patch after adding (audit P1-AUD-01).** New project, Auto Sync. Add a channel with no input, then choose the WING
    microphone input on the Main strip. Without touching Broadcast: the Broadcast counterpart shows the same input and
    the microphone is heard on the Broadcast Master output. Change the Main input again: Broadcast follows. Choose a
    different input on the Broadcast strip, then change Main: Broadcast keeps its own input.
11. **No click on assignment (audit P1-AUD-02).** With programme running and the Broadcast Master on No output, assign it
    to a pair, then move it to another pair: no click or pop on either pair (listen and record the output).
12. **Copies count as on air (audit P1-AUD-03).** Broadcast Master on No output, a Broadcast copy on a physical pair:
    a Broadcast latency-mode change or a channel-selection change is refused with a message that names the copies.
13. **Buffers 16 / 32 / 64 / 128 / 256 (Phase 2 baseline).** Callback time, deadline misses and the driver's reported
    input / output latency at each size; one physical round trip (loopback cable) at 64 and 256.

| Check | Result | Status |
| --- | --- | --- |
| WING ASIO 48 x 48: Main and Broadcast both received (1) | | Pending physical test |
| Main-only / Broadcast-only / both (2) | | Pending physical test |
| Independence (3) | | Pending physical test |
| Defaults (4) | | Pending physical test |
| Conflicts and unavailable output (5) | | Pending physical test |
| Disconnect / reconnect (6) | | Pending physical test |
| Legacy project (7) | | Pending physical test |
| Stereo-only interface (8) | | Pending physical test |
| CPU / RAM (9) | | Pending physical test |
| Patch after adding, Broadcast follows (10) | | Pending physical test |
| No click on Broadcast Master assignment (11) | | Pending physical test |
| Copy on air blocks restarts (12) | | Pending physical test |
| Buffer sizes and round trip (13) | | Pending physical test |

## 14. Phase 2: ultra-low-latency FOH and musician monitor mixes (P2-ARCH-01, P2-IEM-01, P2-LAT-01)

Simulated evidence: `testPhase2*` ([PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md)). Everything below is
physical. Run sheet: [PHASE2_HARDWARE_PROCEDURE.md](PHASE2_HARDWARE_PROCEDURE.md).

1. **Buffers.** Only driver-supported sizes are offered while the device runs; 16 / 32 open where the driver offers
   them; a driver that picks another size is reported.
2. **Measured round trip.** Follow the isolation steps in [procedure B](PHASE2_HARDWARE_PROCEDURE.md) first. Disconnect PA and IEMs and disable driver direct monitoring. Exclusive calibration interrupts programme audio. Use spare pairs at 16, 32, 64, 128, 256 and 512 where supported. Record
   samples and ms; note the smallest stable buffer under 3 ms (target).
3. **FOH adds nothing.** Main timing unchanged by Broadcast processing and by a latency plug-in on a Main channel in
   Low latency mode. Repeat on Main master. Verify Compensated, bypass, cancel and recall with independent external capture.
4. **Monitor mix.** Verify internal meters on all eight unassigned mixes and silence at unused connectors. Own sends / pans / level on its own pair; musician hears no echo; timing unchanged when Main is
   Compensated; pre / post fader and Input / Channel tap behave as labelled; conflicts refused; save / reopen.
5. **Deadline cause split.** 20 min each: show workload, AI on, real plug-ins; Export diagnostics; `tools/ph2-01-matrix.ps1`
   on Balanced and High performance. Require zero misses, zero gated silence and no audible dropouts. Correlate failures with CPU and OS traces (PH2-01).
6. **Edits while playing and device recovery.** Add / delete channels and monitor mixes, insert / remove plug-ins,
   unplug / replug: no click, no dropout longer than one buffer.

## 15. Phase 3: universal routing and centralized Settings (P3-ROUTE-01)

Simulated evidence: `testPhase3*` ([PHASE3_ROUTING_SETTINGS.md](PHASE3_ROUTING_SETTINGS.md)). Everything below needs the
show PC or another computer with a real interface, on Windows and on macOS where available.

1. **Settings.** Open with the gear and Ctrl / Cmd+, while programme audio plays; switch all 13 categories, search,
   close with Esc. No click, no dropout, device not reopened.
2. **Device discovery.** The interface's channels appear with the driver's names in Input / Output Configuration;
   a second device (or virtual / network device) shows its own layout; unplug / replug keeps names and layout.
3. **Mono / Stereo offer.** Switch off a Mono channel and a Stereo pair; they leave the strip Source list and the input
   patch; a channel already patched to them keeps its route and shows "Current: … (not enabled)".
4. **Patching.** Patch a mono mic, a stereo keyboard pair and a custom L / R pair (Advanced) on Main channels, a
   Broadcast channel and an Arrangement track; signal on the expected channels only.
5. **Masters.** Main Master and Broadcast Master on separate outputs, then a Mono output, then No output: each mix
   still meters internally; a conflict is refused; nothing else moves.
6. **Buses.** Default bus view routes every bus to its Master; Advanced routing reveals direct outputs and sends;
   reverb / delay sends unchanged.
7. **Projects.** Open an existing show project: every input and output assignment as before; save, reopen.

## 16. Phase 3 independent audit corrections (P3A)

Simulated evidence: `testP3A*` ([PHASE3_INDEPENDENT_AUDIT.md](PHASE3_INDEPENDENT_AUDIT.md)). Physical checks:

1. **Large device.** On an interface or network device with more than 256 inputs (for example a Dante or MADI
   stagebox), load an instrument: it plays on its channel; hardware inputs 257+ reach only their own channels.
2. **Instrument to Broadcast.** Pick an instrument as a Broadcast channel source; it is heard on the Broadcast Master
   only. Muting Main does not affect it.
3. **Old projects.** Open a show project saved before this branch; every route is the same; save and reopen in this build
   and in `dc3f2a7`.
4. **Settings window.** On Windows and macOS, detach Settings, move it to a second monitor, resize it, dock it, and close
   it while programme audio plays: no click, no dropout, the main window stays usable.
5. **Latency hold.** In Compensated mode, insert a lookahead plug-in on a Main channel: it arrives bypassed with the
   latency message; Activate then delays FOH by the reported amount.
6. **Helper budget / PH2-01.** Run the PH2-01 matrix with crash-safe plug-ins and `--profile` on the show PC with this
   build and `dc3f2a7`; record misses, late (dry) helper blocks and the dominant stage.

## 17. Phase 4A: unified Mixer and Arrangement tracks (P4A-TRACKS-01)

Simulated evidence: `testP4A*` ([PHASE4A_TRACKS.md](PHASE4A_TRACKS.md)). Physical checks:

1. **Show project.** Open the show project (28 or more Main channels): the Arrangement shows one track per Main
   channel in Mixer order, named and coloured like the channels; Broadcast-only channels, buses, returns, DCAs and the
   masters have no track. Earlier Arrangement tracks keep their clips and are marked "Arrangement only".
2. **Playback through the strip.** Play a clip on a linked track with LIVE on and the real input connected: the clip is
   heard once, through the channel's EQ, dynamics, inserts, fader and bus, with no echo, comb filtering or level jump;
   muting the channel silences it in FOH.
3. **Arm.** Arm a track from the Arrangement header: the strip's arm lights and the real input is armed; arming is
   refused while the transport plays.
4. **Create, move, delete, undo.** Insert a track from the Arrangement, move it, delete it and undo, while programme
   audio plays on other channels: no dropout and no device restart; the channel comes back with its input and settings.
5. **Load.** Run the PH2-01 matrix and the show channel count with every track playing a clip at the show buffer
   size; record misses, CPU and RSS against `1f423ad`.
6. **Still pending after 94d562f.** Test 16, 28, 32, 48, 64 and 128 channels. Log linked underruns, late helpers and driver dropouts separately. Confirm FOH and IEM timing by physical loopback. Duplicate and restore licensed inserts with Broadcast retention on and off. Check independent settings, one counterpart, disarmed input and unconfirmed external ports after restore. Keep raw device reports private.

## 18. Approved native UI on the show PC (UI-001…UI-083)

Simulated evidence: `testApprovedUi` and `docs/evidence/approved-ui/` ([record](APPROVED_UI_IMPLEMENTATION.md)). Physical checks:

1. **Scaling.** Set Windows display scaling to 100, 125 and 150 % on the show PC. Check every approved screen: nothing is clipped or overlapping, and every control can still be reached.
2. **Live bank.** With the interface connected, play a song. Move a Live bus fader, the master fader and a DCA fader. Check that the Main mixer bus strips, the Main Master and the DCA member channels follow, audibly and on the meters. The FOH and Monitors destinations should show real levels.
3. **Input / Output staging.** Rename an input and turn an output off. Cancel, and check that nothing changed. Repeat and Apply: the device must not restart and routing must not change by itself.
4. **Routing guards.** While recording or LIVE, try to change a source or bus. Check that the existing guard messages appear and that the audio does not drop.
5. **Appearance.** Switch between System, Midnight, Silver and Custom during playback, and import and export a theme. Check that there is no dropout and no restart, and that the choice is still there after you restart the application.
6. **CPU and RAM.** Record CPU and RAM with the approved UI open on Main Mixer and on Live Performance for 10 minutes at the show buffer size.
7. **Insert rack (corrective pass).** With playback stopped, load two licensed effects on a channel in the Plugin Manager, bypass one from its power icon, drag one by its handle to another slot and remove one with its close icon. Check that the audio and the Inspector's insert list follow each step.
8. **Compact mixer on the show display.** At the show monitor's resolution and scaling, check that the Main and Broadcast strips stay compact and bottom-aligned and that the Inspector shows whole strips.
9. **Plugin Manager origins (Figma pass).** On the show PC with the real plug-in library, check that Native Stock Plugins lists the 8 built-in instruments, that Third-Party Plugins lists every scanned plug-in (including any Pulse Audio VST3s) under the right manufacturers, and that the counts match the scan.

| Check | Result | Notes |
| --- | --- | --- |
| Scaling 100 / 125 / 150 % | | Pending physical test |
| Live bank to engine | | Pending physical test |
| I/O Apply / Cancel | | Pending physical test |
| Routing guards | | Pending physical test |
| Appearance during playback | | Pending physical test |
| 10-minute CPU / RAM | | Pending physical test |
| Insert rack load / bypass / reorder / remove | | Pending physical test |
| Compact mixer on the show display | | Pending physical test |
| Plugin Manager origins with the real library | | Pending physical test |

## Evidence to attach to the acceptance result

Record the source SHA, CI run and attempt, installer SHA-256, Windows edition
and build or other OS version, machine and driver versions, and plugin versions.
Attach the diagnostic output, external loopback or return measurements, and
process CPU and memory traces. Use a separate row for each tested configuration.

| Scenario | Device/backend | Rate | Buffer | Inputs/outputs | Result |
| --- | --- | --- | --- | --- | --- |
| Show interface (each driver used) | | | | | Pending physical test |
| Additional interface or network audio driver (if used) | | | | | Pending physical test |
| Optional reference device (e.g. WING, DVS, Focusrite) | | | | | Optional |
| Independent broadcast return | | | | | Pending physical test |
| Broadcast A/V sync +120 ms | | | | | Pending physical test |
| Broadcast FX isolation + plugin load | | | | | Pending physical test |
| Broadcast true peak / external meter | | | | | Pending physical test |
| Broadcast effect CPU/RAM (0/1/4/8) | | | | | Pending physical test |
| 10-minute plugin load | | | | | Pending physical test |

CI verifies compilation, non-hardware unit tests and UI snapshots. It cannot
substitute for any of the hardware tests above.
