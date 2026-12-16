# Phase 4A: unified Mixer and Arrangement tracks

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

Branch `phase4-recording-arrangement-integration`, started at the audited checkpoint `1f423ad` (previously tested
source `97d0918`, baseline 147/147 native groups). This document covers only Phase 4A. Phase 4B (placing new
recordings on the Arrangement) has not been started and waits for the Phase 4A review.

**Status: implemented; software evidence only (Windows show PC, synthetic devices).** This does not approve production.
PH2-01 stays open. Physical hardware qualification and unrestricted low-buffer production operation remain NO-GO.

## 1. Assessment of the existing architecture (1f423ad)

- The Main Mixer is `Engine::ch` (a `StableList<Channel>`). Each channel has a stable `uid`. Broadcast uses that uid
  for its counterparts and saves it in the Broadcast inventory (`bcMain`). Only a managed Broadcast inventory saved it.
- The Arrangement is a `TimelineSession` of `TimelineTrack`s, rendered by `TimelineSource` into the engine's
  `playback` buffer. That buffer was added to the Master after the channel loop, through the buses and sends.
- A timeline track had its own name, gain, pan, mute, solo, sends, bus, FX rack and automation. Nothing tied it to
  a Mixer channel. "Insert audio track" created no channel. Adding a channel created no track. Renaming, colouring,
  arming, reordering or deleting in one view changed nothing in the other.

## 2. Root cause

The Mixer and the Arrangement were two separate track models with two separate signal paths. A recorded or imported
clip played through the timeline track's own mix and FX, and never through the channel strip of the input it came
from. With 28 Main channels, the Arrangement showed only the tracks that a recording or import had created. There was
no identity that could keep the two lists in step.

## 3. Corrected architecture

**One identity.** `TimelineTrack::channelUid` holds the uid of the Main channel that the track belongs to (0 is an
Arrangement-only track from an earlier project). The Main channel uid is the only identity. Names, positions and
pointers are never used to match. `channelUid` and `colour` are saved per track in `ProjectMedia.h`. Each Main
channel's `uid` is now also saved on its own `Channel` node, so the links survive without a Broadcast inventory.

**Shared and independent stages.**

| Stage | Owner |
| --- | --- |
| Name, colour, order, record arm, input, trim, EQ, dynamics, channel inserts, fader, pan, mute, solo, bus routing, Broadcast counterpart | Main channel (shown in both views) |
| Clips, takes, MIDI notes, gain/pan automation lanes, plug-in automation lanes | Arrangement track |
| Broadcast-only channels | Broadcast mixer only: no Main channel, no track |
| Buses, FX returns, DCAs, Main / Broadcast masters | Mixer only: never recording tracks |

**One signal path, processed once.** A linked track has no mix of its own. `TimelineSource::create` sets it to unity
and centre, with no sends, no bus and no track rack. Creation refuses a linked track whose rack holds a plug-in.
Each linked track with media gets its own stereo playback lane after the existing outputs. The callback now renders
the transport *before* the channel loop. `channelInput` adds the lane to that channel's input, so the strip applies
trim, EQ, dynamics, inserts, fader, pan, mute, solo and bus routing exactly once, at the same sample position as live
input. With LIVE off, a channel that plays its lane hears only the lane (`laneOn`). Arrangement solo never gates a
linked track: the channel's solo does. Arrangement-only tracks keep the earlier path unchanged. WAV export
(`offlineArrangement`) gives each linked track its channel's gain, pan, mute and solo.

**Reconciliation** (`ProductionTracks.h`, `pulse::ptrack::reconcile`). This step is deterministic and runs on the
message thread after every topology or arrangement change, and once after a project load:

- It links by uid only, and never by name.
- Every Main channel without a track gets an empty track, next to the tracks of its neighbouring channels.
- A second track that claims the same uid is unlinked and reported. A track whose channel no longer exists is removed
  if it is empty. Otherwise it is unlinked and kept as Arrangement-only. Clips are never discarded.
- Linked tracks follow the Mixer order. Arrangement-only tracks keep their positions.
- Names and colours come from the channel.

**Edits from either view** (`Main.cpp`, production block):

- **Insert audio or MIDI track** in the Arrangement creates the Mixer channel at the matching position. A MIDI or
  instrument track creates one channel that plays that instrument slot.
- **Rename and colour:** the header and menu go to the strip, and the strip goes to the track.
- **Arm:** a new header button and a menu item. Both use the strip's own arm guard, which refuses an edit while the
  transport plays or records.
- **Fader, pan, mute and solo:** the Arrangement strips and header buttons drive the same strip controls.
- **Move:** "Move track up/down" in the Arrangement, and "Move channel left/right" on the strip menu.
- **Duplicate and delete:** deleting from the Mixer asks for confirmation, and deleting from the Arrangement is one
  undo step. Source audio files are never deleted. Undo and redo
  restore the channel with the same uid and settings, and a restored channel is never armed.
- **Create Mixer channel:** "Create Mixer channel for this track" links an Arrangement-only track.

Edits share one undo history (the arrangement snapshot plus a stash of deleted channel settings, at most 256).

**Realtime.**

- Lanes are sized when the device starts and when the arrangement is applied, both on the message thread.
- The callback allocates nothing: `testP4AScale` and `testP4AAudioContinuity` count 0 allocations.
- Topology edits use the existing `runAtBlockBoundary` gate. Nothing restarts the device.
- No buffering is added to FOH or the monitor mixes. A linked lane takes no timeline delay, so it is aligned like a
  live input.
- Main, Broadcast and the monitor mixes stay isolated. The sandbox deadline and buffer ownership are untouched.

## 4. Modified files (from 1f423ad)

- `Source/ProductionTracks.h` (new): the reconciliation, migration report, offline mix and helpers.
- `Source/TimelineSource.h`: the track link, colour, neutral linked tracks and playback lanes.
- `Source/AudioEngine.h`: the lane input to channel strips, render order, channel reorder, offline export, the
  timeline hook, and the generation counter for the Arrangement view.
- `Source/Main.cpp`: the production sync, bidirectional edit paths, delete and undo stash, channel uid persistence,
  strip menu items and test registration.
- `Source/Pages/TimelineArrangementPage.h`: the arm button, header menu items, linked edit routing and the
  Arrangement-only label.
- `Source/Pages/ArrangementMixer.h`: Arrangement strips show the channel mix and inserts for linked tracks.
- `Source/Pages/TimelineEditor.h`: export uses the channel mix.
- `Source/ProjectMedia.h`: saves `channelUid` and `colour`. The format version is unchanged, and earlier builds ignore
  both attributes.
- `Source/PerformanceBench.h`: adds `--arrangement` and `--arrangement-only`.
- `Source/Phase4ATests.h` (new): the 16 native groups and `--capture-phase4a`.
- Merged `claude/project-thread-l8qvjo` (`16f9263`, the build identification): `BuildInfo.h`, `TestDiagnostics.h`,
  `SettingsPage.h`, CMake, CI and installer.

## 5. Migration results

`testP4ALegacyMigration` loads a project saved without track links. It contains tracks named like channels, a
duplicate name, and a track with clips. The result: "3 tracks created, 3 Arrangement-only tracks from an earlier
project".

- Same-named tracks are not linked.
- Every recording is still present and plays as before.
- Loading the same file twice gives the same result.
- The report appears in the log, and in an information alert in the interactive app.
- `testP4ASaveRecall` reorders the Mixer and saves, then loads into a fresh app. Uids, links, names, colours, clips and
  order are identical, with no duplicate tracks or channels.

## 6. Regression results

Source `8b9e49c`, built locally with `tools/build-windows.ps1`. Exe SHA-256 `EDB19214…F721A`. Full details are in
[evidence/phase4a/RESULTS.md](evidence/phase4a/RESULTS.md).

- **CTest and `--test-asio`:** pass.
- **`--test-stems`:** 162 of 163 groups pass. The failure is `testUnifiedMixer` (TEST-ISO-01), which depends on this
  PC's saved Inspector preference. It fails the same way at `1f423ad`, which gives 146/147.
- **`--test-phase4a`:** 16 of 16 pass. That covers the 15 requested tests plus the scale test for 28→28, and 2, 8,
  16, 32, 48, 64 and 128 tracks.
- **Intermittent:** `testMidiRecording` and `testSandboxProject` each failed once in four full runs, and passed 5 of 5
  isolated runs on both builds.
- **Not run:** hosted CI (no paid compute was authorised) and every physical check.

Key measurements from the groups:

- **Processed once:** a channel gain of .25 gives a linked impulse peak of 0.0625, so gain is applied once. A ×2
  channel insert doubles it once. With compensation on, an 8-sample insert delays it by 8 samples, not 16.
- **No added latency:** linked and Arrangement-only impulses arrive at the same sample.
- **Audio continuity:** a live channel kept a block RMS of exactly 0.02500 while tracks were created, renamed,
  reordered and deleted. The worst callback was 0.116 ms, with 0 audio-thread allocations.

## 7. CPU, RAM and callback timing

The figures are from the synthetic benchmark on the show PC: 256 samples at 48 kHz, 30 s of audio, and the full
channel DSP on every channel. The baseline is the `1f423ad` build. The raw output is in
[evidence/phase4a/bench](evidence/phase4a/bench).

| Scenario | Mean % of deadline | p99 | Max | Over deadline | Process CPU | RSS |
| --- | --- | --- | --- | --- | --- | --- |
| 32 ch, no arrangement, `1f423ad` | 5.69 | 8.86 | 17.0 | 0 | 6.82 % | 21 MB |
| 32 ch, no arrangement, `8b9e49c` | 5.59 | 7.21 | 14.1 | 0 | 6.61 % | 21 MB |
| 32 ch + 32 Arrangement-only clips, `8b9e49c` | 6.93 | 17.21 | 28.2 | 0 | 8.75 % | 23 MB |
| 32 ch + 32 linked clips, `8b9e49c` | 8.06 | 18.29 | 34.4 | 0 | 10.16 % | 27 MB |
| 128 ch, no arrangement, `1f423ad` | 19.80 | 23.81 | 42.5 | 0 | 24.27 % | 23 MB |
| 128 ch, no arrangement, `8b9e49c` | 19.76 | 24.24 | 42.8 | 0 | 24.22 % | 23 MB |
| 128 ch + 128 Arrangement-only clips, `8b9e49c` | 24.10 | 73.37 | 110.2 | 2 | 29.32 % | 26 MB |
| 128 ch + 128 linked clips, `8b9e49c` | 31.49 | 85.32 | 170.9 | 6 | 37.08 % | 43 MB |

Memory growth during every run was 0.09 to 0.11 MB, and no block allocated on the audio thread.

- **Without arrangement playback,** Phase 4A matches the baseline within run-to-run noise.
- **With playback,** a linked track costs more than an Arrangement-only track. The channel strip processes its clip,
  and a mono input channel runs in stereo while its lane plays.
  - At 128 channels, the channel stage rises from 1095 µs mean (`1f423ad`, no arrangement) to 1641 µs (`--profile`).
  - Both 128-clip arrangement paths exceed the deadline in a few blocks on this PC. Most of those misses fall in the first
    2.5 s, while the clip readers fill, and the earlier run attributed them to pre-emption rather than CPU-bound work.
- **RSS** grows by about 16 MB at 128 tracks. That is the lane buffers, sized once at device start.

## 8. Native screenshots

[evidence/phase4a](evidence/phase4a): Mixer and Arrangement at 800×600, 1366×768 and 1920×1080 (`--capture-phase4a`).
The scene has 28 named Main channels and 28 linked tracks, with clips on 7 tracks, one Arrangement-only guide track,
Snare armed and Kick muted.

## 9. Historical limitations before independent correction

- **Phase 4B is not started.** New recordings do not yet land on their channel's track.
- **Linked-playback CPU cost** is higher (see §7). It needs a show-PC measurement with the real channel count and
  plug-ins before playback at low buffers. A possible optimisation keeps a mono channel mono when its clips are mono.
- **Plug-ins on undo and duplicate:** undo of a channel delete restores the settings but not plug-in instances.
  Duplicating a track does not copy the channel's plug-ins.
- **Edit history** is cleared when a project loads.
- **Opening stems** replaces the arrangement, as before. Channels stay.
- **Broadcast counterparts** of a linked channel hear its playback through the Main processed path. With "keep
  Broadcast on Main delete", undo can leave both the independent copy and a new counterpart.
- **Older builds** ignore `channelUid` and the per-channel `uid`. They load linked tracks as Arrangement-only tracks.
- **Earlier native groups** run with production sync off. The 16 Phase 4A groups turn it on.
- **Hardware:** no physical device, interface or plug-in check was run. PH2-01 and the hardware acceptance list stay
  open ([HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §17).
