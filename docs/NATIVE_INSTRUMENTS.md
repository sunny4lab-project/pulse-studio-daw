# Phase 9: professional native instruments (INST-P9-01)

Branch `phase9-native-instruments` from `development` `9f59ee2` (Phase 8 consolidated: `development` fast-forwarded
from `7281558` to `9f59ee2`, CI run 48724731363 green on all three platforms at `ba45c57`, later commit docs only).
Not merged: merging waits for the audio device channel correction to land in `development`, then this branch is
rebased onto it. `main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) are unchanged. PH2-01 and physical hardware
acceptance stay open.

## What already existed (audited, kept)

- Eight-slot instrument rack (`LiveInstrument`): VST3 / AU instruments in process or in a separate sandbox process,
  per-slot MIDI device and channel, MIDI effects chain, automation, rack layers, project recall (format 16-18),
  offline bounce (`InstrumentBounce`), Main / Broadcast / Control Room isolation.
- Phase 8 MIDI production: piano roll, quantise, MIDI effects, step sequencer, takes, controller lanes, MPE, panic.
- Built-in "Timeline synths" (simple voices used by Arrangement MIDI tracks without a rack slot).
- Missing: any native instrument for the rack, a sampler, a preset library, keyboard splits / layers per slot,
  per-slot volume, performance sets and preset switching with tail preservation.

## Design

Native instruments are a `juce::AudioPluginInstance` (`NativeInstrumentPlugin`) published through a small plug-in
format, **Pulse Native** (identifiers `pulse-native:<type>`), registered in the Engine, the sandbox worker and the
bounce helper. The rack therefore hosts them exactly like third-party plug-ins: routing, MIDI effects, automation
(every parameter is a host parameter), project recall, sandboxing, bounce and isolation work unchanged. Native
instruments are always listed in the plug-in browser's instrument list and need no scan.

Each plug-in owns **two sound engines**. A preset switch is handed to the audio thread through a lock-free mailbox;
at the next block the idle engine is configured and becomes active. The old engine keeps its ringing notes, receives
note-offs, sustain, bend and pressure until they finish, so tails and sustain survive a switch with no gap or jump.

## Instruments

| Instrument | Implementation |
| --- | --- |
| Acoustic piano | Modal synthesis: inharmonic partials with two-stage decay, strike position, hammer noise, dampers (none above F6, like a real piano), sustain / sostenuto / soft pedal. |
| Electric piano | Tine FM with velocity bark, bell partial, pickup drive, stereo tremolo, chorus. |
| Tonewheel organ | 91 continuously running tonewheels, nine drawbars with foldback, single-trigger percussion (2nd / 3rd, fast / slow), key click, scanner vibrato / chorus V1-C3, overdrive, rotary speaker with horn and drum inertia (slow / fast / brake, mod wheel toggles). Velocity-insensitive, like the real instrument. |
| Polyphonic synthesizer | Two polyBLEP oscillators, detune, unison with spread, sub and noise, 12 / 24 dB state-variable filter, filter and amp envelopes, LFO vibrato. |
| Bass synthesizer | The synth voice in mono legato mode with glide and last-note priority. |
| Drum sampler | Generated "Pulse Worship Kit" (kick, snare, toms, hats, cymbals, clap, rim, shaker) on GM keys; one-shot; hi-hat choke group. |
| Multisample player | Generated "Pulse Felt Keys" (13 roots, two velocity layers, two round-robins), or any imported samples. |
| Strings and pads | Unison ensemble voices, slow envelopes, motion LFO, chorus and long reverb; ambient pads and drones. |

Common controls: ADSR, filter cutoff / resonance / envelope, velocity sensitivity, pitch bend range, mod wheel
vibrato, sustain (CC64), sostenuto (CC66), soft pedal (CC67), expression (CC11) and volume (CC7), channel and
polyphonic aftertouch (brightness), polyphony 1-64 with oldest-voice stealing (5 ms fade), mono / legato / glide,
tone, width, drive, chorus, ping-pong delay, reverb. The editor shows only the controls the selected instrument uses.

## Sampler

- Import WAV, AIFF and FLAC (up to 10 minutes per file, any rate; resampled on playback with cubic interpolation).
- Automatic mapping from file names (`C4`, `F#2`, MIDI numbers, `v2` / `vel2` velocity layers, `rr1` round robins);
  drums map to GM keys from C1 with the hi-hat choke group; melodic samples split halfway between roots.
- Per zone: key range, root, velocity range, round robin, gain, tune, start / end trim, loop start / end, loop on /
  off, one-shot, choke group. Edited in the **Samples** tab with a waveform view and preview.
- Sample maps are immutable and generation-numbered; the audio thread never frees memory, the message thread frees
  old maps once no engine uses them. Projects store the file paths; a missing file is reported on load.

## Sound library

- 29 factory presets for worship, gospel and live services (pianos, EPs, B3 organs incl. Gospel B3 Full and Hymn
  Organ, synths, basses, pads, strings, drum kits, felt keys). All sounds are synthesized or generated by this code:
  **no third-party samples or libraries** are included.
- Instruments page, **Sounds** tab: search, category filter, favourites, load into the selected slot, save the
  slot's current sound as a user preset, delete user presets, import a `.pulsepreset` file or a library folder
  (presets go to `User/Imported/<name>`, samples to `Samples/<name>`). Library root:
  `<user app data>/Pulse Studio/Sound Library`.

## Live performance

- Per slot: key range, velocity window, transpose, volume (ramped), takes-notes switch, MIDI channel. Note-offs follow
  the note that started even if the split or transpose changes while a key is held.
- Performance sets (up to 128): store, update, recall, delete; five templates (piano + pad layer, bass / piano split,
  gospel organ + bass split, keys + strings layer, pad swell + felt keys). Optional MIDI program change recalls a set.
- Fast preset switching per slot from the library or the slot's program list (program change), with tail and
  sustain preservation (see Design).

## Realtime safety and live isolation

- No allocation, lock or file access in `processBlock`: verified with a replaced global allocator that counts on the
  audio thread (0 allocations in 2400 fuzzed blocks across all instruments).
- Stuck-note protection: all-notes-off / all-sound-off / panic, note-offs to both engines, sustain released on reset.
- Output safety stage (transparent to 0.9, soft knee towards 1.2), denormal protection, voice-steal fades, ramped
  slot volume. Main, Broadcast and Control Room stay bit-identical while native instruments play and switch.
- Project format 19 is written only when Phase 9 data (splits, sets, program change) is used; native instruments
  alone save as format 16-18 rack slots. Older projects load unchanged; format-19 data in an older file is rejected.

## Verification

Local Ubuntu 24.04 Release: native 107/107 groups (93 existing + 14 Phase 9 groups). `--test-phase9` runs only the new
groups. CI run [48734346124](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48734346124) at `b2ddf0f`: green on Windows, macOS and Ubuntu,
107/107 native groups on each (acoustic piano 64 voices: 10.4 % Windows, 3.7 % macOS, 5.1 % Ubuntu runner core; 0
audio-thread allocations on all three). The first run (48732520164) failed only on macOS, in the allocation probe's own
sanity check (clang elided a test allocation); fixed in `b2ddf0f`.

| Group | Checks |
| --- | --- |
| `testNativePlayback` | Every instrument: chord level, finite output, release to silence. |
| `testNativePolyphony` | Voice limit and click-free stealing, 64-voice piano, repeated strikes, organ, mono glide. |
| `testNativeExpression` | Pitch bend (2 st: 493.88 / 392.00 Hz from A4), mod wheel, sustain, expression, channel / poly aftertouch. |
| `testNativeOrgan` | Drawbar spectra, percussion single trigger, key click, rotary speeds and inertia, swell. |
| `testSamplerImport` | WAV / AIFF / FLAC import, rates, layers, rejection of bad files. |
| `testSamplerMapping` | Key / velocity mapping, round robin, loop, trim, zone edits. |
| `testDrumSampler` | Kit mapping, choke group, one-shot. |
| `testSoundLibrary` | Factory presets, search, categories, favourites, user presets, import. |
| `testPresetSwitching` | Tails and sustain across switches, program change, rapid switching, map freeing. |
| `testKeyboardLayering` | Splits, layers, velocity windows, held-note safety, channels, slot volume, all eight slots, sets, templates. |
| `testNativeRecall` | Save / reopen with a new app, identical playback, strict loading. |
| `testNativeCpuLoad` | One core at 48 kHz, 256 samples: piano 8.2 % (64 voices), EP 8.0 %, pads 6.0 %, organ 1.5 %, drums 1.4 %, multisample 0.9 %, synth 0.6 %, bass 0.2 % (32 voices unless noted). |
| `testNativeAudioSafety` | No audio-thread allocation; fuzzed MIDI; no stuck notes. |
| `testNativeIsolation` | 400 LIVE blocks with native instruments, switches, preview, split changes, panic: outputs bit-identical. |

## Limitations

- The sounds are synthesized models, not recorded instruments; tone needs a listening review by the music team.
- Samples are held in memory (no disk streaming); very large libraries cost RAM.
- Pitch bend, pressure and pedals are tracked per MIDI channel, so MPE input gives per-note bend and pressure, but
  this is untested with MPE hardware.

## Hardware and operator checks

See [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §11: keyboard with pedals on the show PC, listening review by
the worship team, splits and fast switching during a rehearsal, CPU and callback deadlines with the show workload.
