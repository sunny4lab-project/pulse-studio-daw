# Phase 7: advanced audio editing (ED-P7-01)

Branch `phase7-audio-editing` from `development` `0c2980a` (Phase 6 consolidated). Not merged. `main` (`6478b8c`)
and `release-candidate` (`3ebe3ee`) are unchanged. PH2-01 and physical hardware acceptance stay open.

## What already existed (audited, kept)

- `TimelineSource` (Arrangement playback) renders immutable `TimelineSession` snapshots on the transport read-ahead
  thread at a fixed 48 kHz clock: clips with start / source offset / length, linear fades, clip gain and varispeed
  playback rate (linear interpolation), track gain / pan / mute / solo, automation, inserts, sends, buses.
- Edits: split, cut / copy / paste, duplicate, delete, move (drag), clip fields in the Timeline editor. Every edit
  rebuilds the arrangement through `Engine::setTimeline`, which refuses while the transport plays, LIVE is on or a
  recording runs.
- Two separate 32-step undo stacks (Arrangement page and Timeline editor) of whole arrangements.
- Recording (`TrackRecorder`) writes raw input files; there was no take model.
- Nothing existed for time stretch, pitch, warp, transients, spectral editing, noise reduction, normalise, reverse,
  silence removal, audio to MIDI, takes or comping.

## What Phase 7 adds

Every edit is non-destructive. Original files are only ever opened for reading (tests compare SHA-256 before and
after every operation).

| Area | Implementation |
| --- | --- |
| Non-destructive model | `AudioClip` gains `source` (original), `processing` (stretch, pitch, warp markers, noise reduction, spectral cuts, source tempo), `gainEnvelope`, `reverse`, `fadeCurve`, `transients`, `compTake`; `TimelineTrack` gains `autoCrossfade`, `takes`, `comp`, `compFade` (`ClipEdits.h`, `TimelineSource.h`). |
| Realtime edits | Rendered by `TimelineSource::renderEditedClip`: reverse, clip gain envelope (x clip gain), linear / equal-power / S-curve fades, automatic crossfades. No allocation or locks. A clip without these edits takes the unchanged original path, so earlier projects render bit-identically. |
| Elastic audio, time stretch | Phase vocoder (2048-point FFT, hop 512, Hann) with identity phase locking and one shared phase for both channels (no stereo image drift). Transient lock: frames whose window reaches an attack read the source with the attack exactly at its stretched position, and phases restart there, so attacks are neither smeared nor pre-echoed. 25-400 %. |
| Independent pitch and tempo | Pitch = stretch by the pitch ratio, then band-limited Lanczos (16-lobe) resampling; length and pitch independent. +/-24 semitones. |
| Warp markers, tempo sync | Piecewise-linear source-to-render map (`warpForward` / `warpInverse`). Sync to project tempo places one marker per source beat over the project tempo map (tempo changes included). Quantise moves each transient to the nearest 1/16. |
| Transients | Log spectral flux (1024 / 256), adaptive median threshold, sample-refined onset (steepest energy rise, 10 % of local peak), 12 dB rise and -50 dBFS floor checks. Editable list on the clip; split at transients. |
| Multi-take and comping | Cycle recording split into one take per loop pass (a final pass over half a loop kept); files added as takes; comp segments per take; comp clips regenerated with equal-power seams (`compFade`, default 10 ms); every take kept. Last take wins where it was recorded. |
| Crossfades | Automatic: overlapping clips on a track with automatic crossfades fade equal-power across the overlap; every clip edge gets a 2 ms de-click fade. Manual: "Crossfade with next clip" extends a tail or head into the available source and sets the curve. Earlier tracks keep automatic crossfades off (unchanged sound). |
| Clip gain envelopes | Breakpoints in clip time, 0-4 linear; split, trim and stretch keep them aligned. |
| Normalise, reverse, silence removal | Normalise sets clip gain from the clip's peak (target -1 dBFS, max +12 dB). Reverse is realtime. Silence removal (threshold, minimum 200 ms, 20 ms padding, 5 ms fades, optional close gaps) splits the clip into parts of the same original. |
| Audio to MIDI | Melody: YIN pitch per 5 ms, segmentation on half-semitone stability, starts snapped to detected onsets, velocity from level. Drums: one note (36) per transient. Result is a new MIDI track under the audio track. |
| Spectral editing, noise reduction | STFT (2048 / 512) with per-bin gains: band cut / boost rectangles in time and frequency with smooth edges; noise reduction by profiled spectral gating (noise region or the quietest 10 % automatically), over-subtraction 2, gain floor = depth, frequency and release smoothing. |
| Render cache | Processed clips play a cached render (`<user data>/Pulse Studio/Edit Renders/<name>-<SHA-256>.wav`, 32-bit float) keyed by the original's path, size and time and the parameters. The project stores the original and the parameters; missing renders are re-created on load. |
| Background jobs | `edit::Jobs`: one low-priority thread; progress and cancel; while live audio runs a job works at most ~2 ms between 2 ms pauses. Results are committed on the message thread only if the arrangement did not change meanwhile and audio is stopped; otherwise nothing is applied and the user is told. |
| Undo / redo | `EditHistory`: one labelled history shared by the Arrangement page, the Timeline editor and the Audio edit commands; 100 entries and 32 MB; refused while LIVE / playing / recording. |
| Project format | Format 17 is written only when an arrangement uses Phase 7 edits; otherwise projects stay format 16 and open in earlier builds. Format 17 data in a file claiming 16 is refused. |
| UI | Timeline editor: **Audio edit** button with the menu (clip, fades and crossfades, elastic audio, spectral, takes and comping, audio to MIDI, cancel), small forms for parameters, progress in the status line, Undo / Redo tooltips with labels. Edited clips are drawn from peak data through the same edits that play (reverse, envelope, fades), with the envelope and transient markers. Arrangement: reversed clips drawn mirrored; clip names carry edit tags (REV, 110%, +2.0 st, WARP, NR, SPEC, ENV, TAKE n). |

## Realtime safety and live isolation

- No processed edit runs in the audio callback. The callback is unchanged; `TimelineSource` (read-ahead thread)
  only gained the cheap realtime edits above, without allocation or locks.
- Every edit goes through `Engine::commitEdit` -> `setTimeline`, which is refused while the transport plays, LIVE is
  on or a recording runs, exactly as before. Background jobs only read files and write the cache.
- `testEditIsolation` runs two LIVE engines (Main, Broadcast on AUX 1 with an own-patch track, Control Room speaker
  pair) for 8041 blocks while one of them renders a 20-second time / pitch job: all six outputs stay bit-identical,
  an edit requested during LIVE is refused at once, and the finished render is not applied ("nothing was applied").

## Verification

Twelve new native groups (78 in total; the 66 earlier groups unchanged). `--test-phase7` runs only these.

| Group | Checks (local Ubuntu 24.04 VM, from the test log) |
| --- | --- |
| `testEditStretch` | Stretch 150 / 75 / 100 / 125 / 200 % with pitch 0 / 0 / +3 / -5 / +7 st: exact lengths, frequency error 0.00 Hz both channels, level 0.00 dB, stereo image 6.02 dB kept, residual -47.6 to -59.0 dB. Identity is a copy. Warp markers: 8 of 8 hits placed within 1 sample. Tempo sync 120 BPM source to 100 BPM with 140 BPM from bar 3: 16 beats within 1 sample. Invalid requests refused. |
| `testEditTransients` | 10 irregular hits found, worst error 1 sample, none on a noise floor; through the commands: detect, split (11 parts at the hits); quantise to 1/16 at 120 BPM: hits up to 21 ms off land within 0 samples. Original unchanged. |
| `testEditClipOps` | Reverse sample-exact; envelope x clip gain sample-exact; equal-power midpoint sin(pi/4), S-curve 0.5; automatic crossfade of uncorrelated noise: 0.15 dB level deviation, de-click from silence; legacy tracks still sum; manual crossfade overlap 4800 with exact curve values; normalise to -1.000 dBFS; silence removal (2 parts, positions +/-10 ms, close-gaps variant); undo; refusals while LIVE leave the arrangement and history unchanged; originals unchanged. |
| `testEditTakes` | Cycle recording of 3.3 passes -> 3 takes; last take wins (700 Hz); comp 700 / 300 / 700 / 500 Hz per range; largest sample step across seams 0.0443 (tone slope limit 0.0586); undo keeps takes; added take keeps all. |
| `testEditSpectral` | STFT reconstruction error -136.5 dBFS; band cut -40.0 dB inside, 0.00 dB outside and on the 500 Hz tone; noise reduction 20 dB: noise -19.4 dB (profiled) / -19.0 dB (automatic), tone -0.21 / -0.22 dB. |
| `testEditAudioToMidi` | A4 C5 E5 G4 melody: pitches exact, starts within 14 ms, lengths within 15 ms; drums: 5 notes at the hits within 5 ms; new MIDI track under the audio track. |
| `testEditWaveform` | Columns vs the rendered audio, per pixel: 0.0000 (forward and reversed), 0.0028 with an envelope; editor snapshot shows the reversed clip loud end first; `PulseStudio-UI-AudioEdit.png`; Audio edit menu items; 10-minute peak cache 92-105 ms, 2000 columns 0.2 ms, 878 KB. |
| `testEditPlaybackSync` | 96 BPM project, 120 BPM loop tempo-synced, played in 256-frame blocks against a grid reference: 12 beats, worst 1.00 ms. Seeking (3 positions) equals the continuous render sample-exact with reverse, envelope, processing and automatic crossfades. Clip start sample-exact. |
| `testEditRecall` | Arrangement with every edit type saved through the real project path (format 17), reopened in a new instance with the render cache deleted: description identical, renders re-created, maximum sample difference 0; missing original refused by name; format 17 data in a format 16 file refused; plain arrangements still saved as format 16; originals unchanged. |
| `testEditUndo` | 15 different edits (reverse, gain point, fade curve, automatic crossfades, crossfade, detect transients, time & pitch, normalise, noise reduction, spectral edit, remove processing, split at transients, audio to MIDI, add take, remove silence) undone and redone in order with the right labels; new edit clears redo; shared with the Timeline editor; refused while LIVE; limits 100 entries / 32 MB enforced. |
| `testEditPerformance` | 60 s stereo, 110 % and +2 st: 5.6-6.0 s (about 10x realtime) on the VM, resident memory +109 MB during the render, back to +12 MB after. Read-ahead cost, 8 tracks x 4 clips: 43 us per 512-frame block plain, 72 us with reverse + envelopes + equal-power fades + automatic crossfades (block period 10 667 us). |
| `testEditIsolation` | As above (realtime safety and live isolation); job courtesy: 9 pauses in 20 ms of work while live. |

CI run 48689014252 at `378bb4d`: green on Windows, macOS and Ubuntu, 78/78 native groups on each (render 60 s stereo 15.9x / 12.1x / 10.2x realtime on macOS / Windows / Ubuntu; no RSS growth on repeat renders). First run failed on MSVC lambda captures and a macOS RSS check; fixed in `378bb4d`.

## Memory and CPU

- Realtime: no extra memory in the callback; `TimelineSource` per clip gains two 64-bit fade fields.
- Offline render of N seconds stereo: about 5 float buffers of N x 48 000 x 2 (input, spectral pass, intermediate,
  output, file read) -> about 110 MB per minute, released afterwards. Processed edits are limited to 20 minutes
  per clip.
- Render cache: 32-bit float WAV per processed clip version (11.5 MB per stereo minute). Old versions are not
  deleted automatically.
- Waveform peak cache: 2 floats per 256 frames (about 88 KB per minute), built on demand for edited clips.
- Undo history: arrangements only (no audio), bounded at 32 MB.

## Limitations

- Synthetic signals only: no real recordings, no listening test. Phase-vocoder quality on dense polyphonic material,
  formant preservation (vocals pitched far) and transient detection on real mixes need listening checks.
- Pitch shift does not preserve formants. Stretch outside 50-200 % is allowed but is audibly processed.
- Processed edits render the whole clip source in memory (20-minute limit); there is no streaming renderer and no
  realtime (unrendered) elastic preview: the clip plays the previous version until the render is committed.
- Comping is range based (forms and commands); there is no swipe-comping lane UI. Cycle recording into takes uses a
  recorded file plus the loop range; the recorder itself does not yet create takes automatically.
- Spectral editing is rectangle based from a form; there is no spectrogram view with a drawing tool.
- Audio to MIDI is monophonic (melody) or one-pitch (drums); no polyphonic transcription.
- Render cache files are not cleaned up automatically and are not copied with a project (they are re-created).
- Arrangement page shows reversed clips mirrored and edit tags, but not envelopes or transients (Timeline editor does).

## Hardware and operator checks

See [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) section 9.
