# Phase 4B plan: recording into Arrangement tracks

**Status: plan only. No Phase 4B code exists.** This plan was written on 2026-12-16, after the integrated Phase 4A
build `16e6f91` passed local verification (see [PHASE4A_INTEGRATION.md](PHASE4A_INTEGRATION.md)). Implementation
waits for the owner's review of those integration results. PH2-01 and every physical qualification item stay open.

## 1. Current recording architecture (16e6f91)

| Path | Entry point | What it does | Gaps for Phase 4B |
| --- | --- | --- | --- |
| Global Record button (header ●) | `Main.cpp` `rec.onClick` → `Engine::record` | Asks for a file, then records the **stereo Main mix** through one `ThreadedWriter`. | Ignores armed tracks. Does not start the transport. Creates no clip. |
| Armed track WAVs | Track control panel (DCA / track recording), "Record armed WAVs" → `TrackRecorder::start` | Asks for a folder, then writes one mono or stereo 24-bit WAV per armed Main channel, taken from **raw hardware inputs**. Every file starts in the same callback. Each track has its own `ThreadedWriter` on the shared `disk` thread. The callback uses a try-lock, never waits, and stops the whole group on any dropout. | Not tied to the transport or the timeline position. No project folder. No clip creation. No latency offset. Files are named only "N-Name". |
| Raw inputs | Arrangement "Record inputs" → `MultitrackRecorder` | Writes one interleaved WAV of all active inputs (at most 32). | A capture tool, not track recording. |
| MIDI | `MidiOverdub` (Instruments page) | Records MIDI takes for instrument slots. | Not linked to the Arrangement record flow. |
| Takes and comping | `Take`, `CompSegment`, `takesFromCycle` (`ClipEdits.h`, `AudioEditing.h`) | Splits a cycle recording into takes and builds a comp. | Already usable for cycle-recorded passes. |

**Guards that already exist.** While any recorder is active:

- `canEditStructure()` is false, so channels and tracks cannot be added, deleted or moved.
- Arm changes are refused through the strip's `canArm` guard.
- Device faults call `invalidate()` on every recorder.

**What a project stores.** Projects keep **absolute media paths** (`ProjectMedia.h`). There is no concept of the
current project's folder.

## 2. Target behaviour

1. **Record button.** Pressing the global Record button with at least one armed Main channel starts recording all
   armed tracks and the transport in the same callback. With nothing armed it shows "Arm a track to record" and does
   nothing. The current stereo master recorder moves to a "Record Main mix to file…" menu item (owner decision D1).
2. **Track placement.** Each armed channel records onto its own linked Arrangement track (`channelUid`). Mono
   channels record mono files, and stereo pairs (`source` plus `rightSource`) record stereo files.
3. **Timing.** The clip start is the timeline frame of the first recorded sample. It is corrected by the driver's
   reported input plus output latency (owner decision D3).
4. **Storage.** Files go to project-managed storage:
   - a saved project uses `<project folder>/<project name> Audio/`;
   - an unsaved project uses `Documents/Pulse Studio/Recordings/<date time>/`.
   - Files are never overwritten.
5. **Finishing a take.** When recording stops, the writers are flushed and every file is validated. Then each track
   gets a clip (or cycle takes) in one undo step, "Record".
6. **Failures.** Disk full, disk too slow, a device fault or a driver restart stop the group cleanly. Every file
   written so far is kept and finalised, the clips that are valid are created, and the operator is told which
   tracks were affected.
7. **Isolation.** Recording taps raw hardware inputs. It never changes Main, Broadcast or monitor processing, and it
   adds no FOH or IEM latency.

## 3. Design

**3.1 Transport-synchronous start (audio thread, no allocation).**

- `Engine::armRecording(plan)` is called on the message thread. It prepares every writer, file and FIFO first, then
  publishes the plan with `runAtBlockBoundary`.
- The callback starts both the transport and the `TrackRecorder` in the same block. It stores
  `recordStartFrame = transport position at block start`, plus the device sample counter.
- Recording does not start until the linked read-ahead reports `ready(n)`. Use `LinkedReadAhead::ready` for linked
  timelines, and `transportMayHold` otherwise. That way no hold can happen in the first block.

**3.2 Holds during recording.**

A read-ahead hold stops the timeline but not the input. The callback keeps a preallocated ring of hold events, each a
timeline frame and a length. When recording stops, the clips are split at those frames, so later audio is not
shifted. If the ring overflows, the take is marked "timing uncertain" and the operator is warned (owner decision D4:
the alternative is to stop the take on its first hold).

**3.3 Disk writing.**

- Keep one `ThreadedWriter` per track on the existing `disk` thread.
- Size each FIFO to about 2 s of audio. At 128 stereo tracks and 48 kHz that is about 98 MB, so the size must be
  measured.
- Check free disk space before starting, enough for at least 10 minutes of the armed set.
- Count blocks that `write()` refuses. A refusal stops the group, as `TrackRecorder` does today. The take keeps
  everything written up to that point.
- Measure the worst-case disk thread lag. Consider a dedicated recording `TimeSliceThread`, so that stem and linked
  read-ahead cannot starve the writers.

**3.4 Storage and project paths.**

- Add `currentProjectFile` to `Main`, set by save and load.
- Recordings made before the first save go to the session folder. On "Save as", the owner chooses whether to copy them
  next to the project (decision D2).
- `ProjectMedia` gains an optional relative `path` next to the absolute one, so a moved project folder still finds
  its audio. Older builds keep reading the absolute path.

**3.5 Crash safety.**

- At start, write a small journal, `<folder>/.pulse-recording.json`. It lists the track uids, files, start frame,
  rate and latency used.
- When a take finishes cleanly, delete the journal.
- On the next launch, an existing journal leads to a "Recover recording" prompt. The prompt repairs the WAV headers
  (or rewrites them from the file size) and offers to place the clips.

**3.6 Clip creation.**

- On stop, on the message thread:
  - destroy the writers, which flushes them and writes the headers;
  - open each file with an `AudioFormatReader` and check its length against the recorder's frame count;
  - build the clips in a copy of the session, and commit it with `commitProduction` (one undo step).
- New clips go on top of existing material, and nothing is deleted.
- With cycle on, `takesFromCycle` makes one take per pass and comps the last complete pass.
- Undo removes the clips but never deletes the files.

**3.7 Monitoring while recording.**

While a track records, its own Arrangement lane is muted, so the operator hears the live input and not the old clip
plus the input. The other tracks play normally. Input monitoring through Main stays exactly as it is now (owner
decision D5: tape-style auto-input).

**3.8 MIDI and instrument tracks (optional in 4B).**

A linked instrument track arms its MIDI input. `MidiOverdub` records into that track's notes with the same start
frame. It is included only if the owner wants MIDI in 4B.

## 4. Tests to add

| Group | Checks |
| --- | --- |
| testP4BRecordButton | Armed tracks start in one callback with the transport. Nothing armed means nothing starts. The master recorder is still reachable from its menu item. |
| testP4BTrackPlacement | Each armed channel's file lands on its own linked track. Mono and stereo files have the right channel count. |
| testP4BSampleAccurate | An impulse recorded at a known device sample lands on the clip at the expected timeline frame, with and without latency correction, at 32 to 512 sample buffers. |
| testP4BHolds | An injected read-ahead hold during recording splits the clip, and later audio stays aligned. |
| testP4BStorage | Saved and unsaved project folders are used. No file is overwritten. A relative path still resolves after the project folder moves. |
| testP4BFinalize | A clean stop gives valid WAV files and one undo step. Undo removes the clips but keeps the files. |
| testP4BFailures | Disk full (a fixture), a refused write, a device fault and a restart: the group stops, the files are kept, the valid clips are placed, and the message names the affected tracks. |
| testP4BRecovery | The journal is left behind on a simulated crash, then recovered on the next start. |
| testP4BCycle | Cycle recording produces one take per pass on the right track. |
| testP4BIsolation | Main, Broadcast and IEM outputs are bit-identical with and without recording. FOH and IEM latency are both 0 samples. There are no callback allocations. |
| testP4BScale | 2, 8, 16, 32, 64 and 128 armed tracks (mono and stereo): no dropped blocks on the synthetic disk, with the FIFO memory measured. |

All 166 existing groups and the 19 Phase 4A groups stay unchanged.

## 5. Order of work

1. Project folder and storage (§3.4), with tests. This step has no audio-thread change.
2. The record plan and its transport-synchronous start (§3.1), the start frame and latency, with tests.
3. Finishing a take, clip creation and undo (§3.6).
4. Hold handling and failures (§3.2, §3.3), and the recovery journal (§3.5).
5. Monitoring while recording (§3.7), and MIDI if approved (§3.8).
6. Benchmarks against `16e6f91`, screenshots, docs, and hardware checklist §18.

## 6. Owner decisions needed

| ID | Question | Recommendation |
| --- | --- | --- |
| D1 | Should the global Record button record armed tracks, with the master-mix recorder moved to a menu item? | Yes |
| D2 | When an unsaved project is saved, should the recordings be copied next to the project or kept where they are? | Copy, and keep the originals until a successful save |
| D3 | Should clips be corrected by the driver's reported latency, or by a measured loopback figure when one is available? | Reported, with the measured figure as an override |
| D4 | On a read-ahead hold during recording: split and keep, or stop the take? | Split and keep, with a warning |
| D5 | Mute a recording track's own playback (auto-input)? | Yes |
| D6 | Include MIDI recording of instrument tracks in 4B? | No, keep it for later |

## 7. Risks and open items

- **Disk writes on the show PC.** Throughput at 64 to 128 tracks is untested. `ThreadedWriter` FIFO overruns stop
  the take.
- **Disk thread contention.** The `disk` thread is shared with the linked read-ahead, so contention needs measuring.
- **128-channel playback deadline misses** are still open, and recording adds callback work on top.
- **Driver latency figures** vary by vendor. Physical round-trip verification stays a hardware item.
- **Still open:** PH2-01, low-buffer sandbox helper performance, macOS native timeout, licensed plug-ins, physical ASIO
  round trip, installer install / upgrade / uninstall, and signing.
