# Phase 8: advanced MIDI production (MIDI-P8-01)

Branch `phase8-midi-production` from `development` `7281558` (Phase 7 consolidated: `development` fast-forwarded
from `0c2980a` to `phase7-audio-editing` `7281558`, CI run 48689014252 green on all three platforms). Not merged.
`main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) are unchanged. PH2-01 and physical hardware acceptance stay
open.

## What already existed (audited, kept)

- Eight-slot instrument rack (`LiveInstrument`, in process or in a separate process), live MIDI input, MIDI input
  latency compensation, Arrangement MIDI tracks played by built-in voices or by a rack slot.
- Timeline note editor (`MusicPanel`): notes drawn on a simple grid, velocity, plug-in and volume / pan automation
  lanes, MIDI file import of notes, capture of live input into the working copy.
- Instruments page overdub recording into a track (notes, sustain, pitch bend), project tempo and tempo map
  (`launch::TempoMap`, bar-line tempo and meter changes), sample-accurate cue jumps.
- Missing: piano-roll editing tools (selection, multi-note editing, resize from either edge, duplicate, keyboard
  commands, zoom), quantisation, scales and chords, MIDI effects, step sequencer, replace / cycle recording and
  takes, controller lanes for modulation / expression / pressure, channel routing and MPE, MIDI file export, a panic.

## What Phase 8 adds

| Area | Implementation |
| --- | --- |
| Piano roll | `Pages/PianoRoll.h` in the Timeline note editor: click to create (snapped, one step), drag band to select, Shift toggles, drag to move (time and pitch, group clamped), resize from the end or the start, Alt-drag duplicates the selection, right / double click deletes; arrows nudge and transpose (Shift = octave), Ctrl+D / A / Z / Shift+Z / Y, Delete, Q (quantise selection), Esc; key column auditions; velocity lane or controller lane under the roll; wheel scroll, Ctrl+wheel zoom; scale rows highlighted; ghost notes of the other MIDI tracks (up to 20 000); bar numbers. |
| Grid and quantise | Straight and triplet grids 1/4 to 1/64; swing; groove templates (none, swing 16 at 58 %, shuffle 8, laid back, push, hip-hop lazy, samba); strength; note-start and note-end quantise; capture window. **Quantise on play** keeps the recorded notes and quantises only what plays (non-destructive); **Quantise now** writes it with undo. Grid lines follow the tempo map and time signature changes. |
| Scales and chords | 13 scales with highlight and optional lock (new and moved notes snap into the scale); 15 chord qualities, inversions, diatonic chords; chord progression from text (`C Am F G7`, one chord per bar) with voice leading (smallest moves); transpose, transpose in scale, octave shift, snap selection to scale; humanise timing and velocity (seeded, reproducible); legato. |
| MIDI effects | Per-track chain of up to 8: arpeggiator (up, down, up-down, random, as played; rate, octaves, gate, latch), chord generator (fixed quality and inversion, or in-scale), note repeater (rate, gate, decay, maximum), MIDI transpose (semitones, octaves, optional scale snap), velocity (scale, offset, min, max, fixed, random), channel filter (mask, remap). Configurable order and bypass. The same chain runs offline for Arrangement playback and in realtime on live input through the slot, on the transport beat grid while playing and a free-running clock when stopped (`MidiEffects.h`, realtime-safe, fixed capacity, no allocation). |
| Drum and step sequencer | Patterns with up to 32 lanes (default 8 GM drum lanes) and 64 steps, step entry, per-step velocity, accent, probability (seeded), per-lane mute, division, gate, duplicate, variation; pattern clips placed on the Arrangement (repeats) render with the track; **Patterns to notes** converts with undo. |
| Recording | Overdub (unchanged path), Replace (recorded range replaced), cycle recording with one take per pass (`CycleRecorder`, sample-accurate cycle jump in the callback via the cue mechanism); takes kept per track, choose take with undo. Channels are recorded per note and controller. |
| Expression and controllers | Controller lanes: sustain, modulation, expression, pitch bend, channel pressure, polyphonic aftertouch, any CC; draw ramps, erase, thin; plug-in or volume automation to CC; per-channel playback with controller reset on stop / jump. |
| Routing and MPE | Per-track output channel, rack layers (play one track on several of the eight slots), MPE (per-note channels allocated from the zone, MPE configuration messages sent once, bend range) when MPE is switched on for the track. |
| MIDI files | Export (format 1, 960 PPQ, tempo and meter map, channels, CC / bend / pressure / poly AT) as played (effects, quantise, patterns) or as recorded; import of notes, controllers, channels, tempo and meter map (tempo adopted with the import), drum tracks named. |
| Safety | Stuck notes: the chain and the slot track what they have sounding per channel; retriggers end the earlier note; stop, jump, cycle wrap, chain change and bypass end everything; **Panic** sends note-offs, sustain off and all-notes-off on all 16 channels. Note audition and preview go through the slot and always end. |
| Undo / project | Every Phase 8 change is a labelled step in the shared `EditHistory` and is refused while playing, LIVE or recording (`MidiCommands.h`). Project format 18 is written only when Phase 8 data is used (format 16 / 17 otherwise); strict validation on load. |

## Realtime safety and live isolation

- Offline work (quantise, effects for playback, patterns, MPE allocation) runs on the message thread when the
  arrangement is committed (`midi::playback` pipeline); the callback only plays the result.
- The live chain is realtime-safe (fixed-size event arrays, no allocation, no locks beyond the existing slot
  try-lock). Live MIDI changes never touch Main or Broadcast routing; Main, Broadcast and Control Room outputs stay
  bit-identical in `testMidiIsolation` while live effects, audition and panic run with LIVE on.
- The eight-slot rack, sample-accurate scheduling and the existing PDC / latency compensation are unchanged.

## Verification

Fifteen new native groups (93 in total; the 78 earlier groups unchanged). `--test-phase8` runs only these.

| Group | Checks |
| --- | --- |
| `testMidiPianoRoll` | Note operations (add, select, group move with clamping, resize, duplicate, velocity set / ramp, delete); the PianoRoll component driven with synthetic mouse and key events: click create on the grid, drag, resize, band select, arrow / Shift / Ctrl+D / Delete / undo / redo, Alt-drag duplicate, right-click delete, velocity lane, triplet grid, scale lock, zoom, ghost notes not editable, key column audition; MusicPanel progression written and applied with undo. |
| `testMidiQuantize` | Straight, triplet, swing, groove, strength, capture window, note ends; tempo map with meter changes; quantise on play leaves the stored notes unchanged. |
| `testMidiChordsScales` | 13 scale masks, snap, chord intervals and inversions, diatonic chords, progression parsing and voice leading (largest move 2 semitones), transpose / octave / in-scale, humanise reproducible. |
| `testMidiEffects` | Each effect offline (arp modes on the exact grid, repeater decay and cap, chord fixed and in-scale, transpose drop out of range, velocity, channel filter); order matters; bypass passes through; realtime blocks match offline sample for sample (28 notes); flush leaves nothing sounding. |
| `testMidiEffectsLive` | Live input through a rack slot: transpose, chord, chain change with a key held, arpeggiator on the transport grid, transport stop with keys held, bypass, panic (16 all-notes-off), preview. |
| `testStepSequencer` | Lanes, accents, probability (8 kicks, 4 snares, 10 of 16 hats at 50 %), variation, tempo map, Arrangement playback of pattern clips. |
| `testMidiControllers` | Lanes, ramps, sustain, pitch bend, pressure, automation to CC, channel playback and reset. |
| `testMidiRouting` | Output channel, MPE allocation and configuration messages, layers, per-channel tracking. |
| `testMidiRecording` | Cycle passes, channels, overdub / replace / takes, take choice with undo; engine cycle in the callback: 3 wraps, never past the cycle end, the note inside the cycle plays every pass, the note after it never. |
| `testMidiFileIO` | Notes, channels, CC / bend / pressure / poly AT, tempo and meter map round trip; broken file refused; import adopts the tempo with undo; export as played and as recorded. |
| `testMidiUndo` | 9 MIDI commands undone and redone in order with labels; refused while LIVE. |
| `testMidiRecall` | Every Phase 8 field saved through the real project path (format 18) and reopened in a new instance identical; playback maximum difference 0; malformed data refused; plain projects stay at their earlier format. |
| `testMidiStuckNotes` | Overlaps, channels, jumps, stop, re-apply, chain + panic, random chain input: no note left on. |
| `testMidiIsolation` | 400 LIVE blocks with live effects, audition, panic and refused edits: Main, Broadcast and Control Room bit-identical. |
| `testMidiPerformance` | Effect chain 0.05 us per 256-sample block with 16 held keys; playback pipeline 20 000 notes in about 5 ms; slot render about 1 us per block with 50 000 notes (local VM). |

Local Ubuntu 24.04 Release: 93/93 native groups, CTest pass. CI run [48724731363](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48724731363) at `ba45c57`: green on
Windows, macOS and Ubuntu, 93/93 native groups on each (effect chain 0.04-0.07 us per block, pipeline 3-5 ms for
20 000 notes, slot 0.8-1.3 us per block with 50 000 notes). The new tests found and fixed a live stuck note
(note-offs from flushing the chain on a transport stop were discarded with the incoming keys). The first CI run
also found a Windows-only voice-leading bug (32-bit `long` overflow, fixed) and a dangling reference in a test.

## Limitations

- Synthetic instrument only (a recording test synth); no real instrument, keyboard or MPE controller tested.
- Audition from the piano roll plays through rack-slot tracks; tracks on the built-in voices have no realtime
  path, so they are heard only on playback.
- Live MIDI effects follow the first track that uses a slot; several tracks with different chains on one slot use
  the first track's chain for live input (playback uses each track's own chain).
- MIDI file import moves tempo or meter changes that fall inside a bar to the next bar line (the tempo map only
  changes at bar lines). Undoing an import does not restore the previous project tempo.
- Step sequencer and MIDI effect panels are compact forms; there is no swing per pattern and no per-step
  ratchets. Takes are chosen whole (no MIDI comping across takes).
- MPE is sent when it is switched on for a track, whether or not the instrument reports MPE support (the slot can report it, `instrumentSupportsMpe`, but nothing refuses MPE yet). No real MPE controller or MPE instrument was tested.

## Hardware and operator checks

See [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) section 10.
