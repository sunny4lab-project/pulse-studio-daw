# Independent Phase 4A corrective audit

**Decision - retain for controlled testing. PH2-01 and physical acceptance remain open.** No production approval, merge, Phase 4B, hosted build or paid compute. This report supersedes the open software findings in [the original review](PHASE4A_TRACKS.md) only for the cases verified here.

## Windows evidence

The reviewed input was `ced7e3c535db311b48cf4fa7fc17d5c62febb5a2`. The audited Phase 3 ancestor is `1f423ad660261cefef0e0d26ae54ba57c79b959e`. Changes were made in the independent worktree on `audit/phase4a-independent`. Git identity was supplied per command. The existing development worktrees were left intact.

The first regression attempt on the original build stopped at testTempoTransitions when the session restarted. It was incomplete. The intermediate corrected build `c461371a7a082c8db5270bfc1688e2ae61caea60` passed CTest, ASIO and all 166 groups. Its 128-channel linked test at 256 frames exceeded 135 deadlines in 30 seconds of unpaced synthetic audio. JUCE's BufferingAudioSource takes the same callbackLock for reading and for rendering from the source on its background thread. A long render can therefore delay a reader. This observation motivated the second change. The timing data alone cannot attribute every miss to this lock.

## Corrective findings

| Area | Classification | Evidence and remaining limits |
| --- | --- | --- |
| Mixer and Arrangement | Implemented and verified | Main channel UID drives linked order and identity. The independent Arrangement stages keep their own clips and automation. Tests cover 28 channels, migration, edit history, linked gain, insert and compensation impulses, arm refusal during playback, live continuity, and exclusion of buses, masters and independent Broadcast channels. |
| Channel history and duplication | Implemented and verified with synthetic effects | Deletion transfers the released rack into the bounded channel stash. Undo prepares it before block-boundary publication. Both duplication paths build separate instances, copy state, bypass, visible slots and sidechain configuration, and refuse preparation errors. Hardware inserts require renewed port confirmation. Restored channels stay disarmed. History is still cleared on project load. Retained instances can hold memory and helper processes until eviction or project change. |
| Broadcast | Implemented and verified | Restore checks surviving independent rows by origin UID. With keep-on-delete enabled the retained row stays independent and the new counterpart is hidden. Three undo/redo cycles and repeated import produce one representative in testP4ARackHistory. |
| Inspector and synchronization | Implemented and verified | Device-free previews skip saved UI and sidebar settings. The collapsed rail, expanded rail and recovered width checks remain. The original 163 groups are retained. Three extra groups cover production-synchronized Mixer layout, sandbox project recall and rack history. Legacy fixtures that require independent topology still run unchanged. |
| Sandbox | Implemented and verified with synthetic effects | The earlier failure was a restored gain mismatch. State capture allows a pending request to complete and passes unsent parameter edits to the helper before serialization. State load refreshes the proxy values. The audio thread does not wait for this control operation. Helper failure, licensed plug-ins and vendor-specific state behavior still require qualification. |
| MIDI | Implemented and verified for reproduced edge cases | The recorded symptom was a missing cycle pass. A held transport can map note-off to the same or an earlier frame than note-on. A tap now retains one frame. A separate predicted hold just after wrap can skip the loop-head note. The renderer retains that first window. Deterministic tests cover both sequences. The historical failure had no event trace to prove exact causation. |
| Read-ahead | Implemented and verified for tested scenarios | Non-looping timelines with linked audio use a preallocated stereo-lane ring on the existing disk thread. The callback reads published samples without waiting for file rendering. Missing data holds position and clears the requested region. The new check covers an empty ring, seek, non-aligned wrap, both channels, guard samples and allocations. Unlinked timelines, stems and clip loops retain their previous path. This does not establish that all engine and third-party code is lock-free. |
| Sync and provenance | Implemented and verified locally | A temporary Git fixture with divergent patches sharing a subject returned 1, then 0 for identical tips. The check uses patch equivalence, reports query failures and avoids remote URLs in reports. CMake and the builder include untracked build inputs. Packaging requires a clean tree, passing tests, matching build metadata and a fresh native log. Show-PC reports use the operator's local application data folder. The installer preserves old reports. Ignore patterns cover generated diagnostic and sync reports. Keep raw reports private. |
| Physical paths | Requires physical hardware testing | Run [the checklist](HARDWARE_ACCEPTANCE.md) on the actual driver, interface, monitoring and Broadcast chain. Test device arming and third-party effects separately. No physical or signed distribution evidence was produced. |

## Reproduction

Use the local Windows builder with a JUCE 8.0.11 checkout, Visual Studio 2022 x64 Release, static runtime and Inno Setup 6. Run `--test-phase4a` and `--test-audit-repeat` in separate working directories to preserve the full native log. Benchmark each binary in isolation with `--benchmark --seconds=30 --rate=48000`. The exact arguments and measured values are in the evidence table. The 30-second device-free runs are individual observations, not statistical bounds.

## Final acceptance at `94d562f0ac4091f31af0148cf1f7e37f431486a3`

Local Windows 11 x64 Release, MSVC 19.44, static runtime, Pulse Studio 0.29.0-rc2. The clean executable identified the exact branch and SHA with source_modified false. The following evidence applies to the binary revision. Subsequent documentation and CI evidence collection edits are excluded from that binary.

- CTest 1/1 and `--test-asio` passed. All 163 original group names from the Phase 4A evidence are present and passed. The three additional groups passed, giving 166 unique passes. See the [sanitized native results](evidence/phase4a-independent/native.txt).
- The dedicated Phase 4A run passed 19/19. The repeat runner passed 20/20 MIDI recording and 20/20 synchronized sandbox project runs. No existing threshold, exit code or assertion was relaxed. The synchronized fixtures enable reconciliation before exercising the UI or project path without starting a real device.
- Linked gain .25 produced .06250 at frame 4800. The x2 insert produced .12500 once, and an eight-sample compensated insert moved the impulse to 4808. Live RMS during edits stayed at .02500 with zero probed callback allocations. The simulated clean FOH and IEM paths each added zero samples at 16, 32, 64, 128, 256 and 512 frames. The test Broadcast path reported and measured 516 samples.
- Local outputs relative to the audit root are under `build/audit/94d562f0ac/dist/`. Both are unsigned. The installer was decompressed locally and the executable's branch-address transform reversed. All 14,993,179 unpacked bytes matched the executable, script, three documents and build-info file in packaging order. File hashes matched the build manifest. The executable and installer were not installed over the owner's system. Upgrade, running-copy replacement, uninstallation, signing, licensed plug-ins, manual UI review and physical hardware remain unqualified.

| Local file | Bytes | SHA-256 |
|---|---:|---|
| Pulse Studio.exe | 14912000 | `83A54B11593AEA713C86269592E0CF962B4CDA2817E9AD77DE7EDDA13A7A2A61` |
| PulseStudio-Setup.exe | 6557474 | `882773CC10A9AACE4100E95C019E84DA36B21DDC459225B3E30CA2CAAD387552` |

## CI and synchronization

[Run 49605105522](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49605105522) tested `ced7e3c`. Windows and Ubuntu succeeded. [macOS job 152758759604](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49605105522/job/152758759604) reached the native step at 17:49:30 UTC on December 15. GitHub terminated it for the eight-minute timeout at 17:57:43. The command only copied and printed the log after process exit. No failing assertion or last-running group was preserved, so neither a deadlock nor a specific test regression is established. The workflow now collects partial group markers on failure. A local Bash fixture verified that unrelated output stays out of that file. The timeout remains eight minutes and a future authorized macOS run is needed. Windows CI now checks the private report location without uploading its contents.

The only workflow triggers on push, pull request or manual dispatch, with draft releases restricted to version tags. The evidence commit uses `[skip ci]` to avoid commissioning hosted work. No other branch was updated by this audit. The corrected sync check flags six historical patch differences across the native instruments, UI responsiveness probe and universal routing branches. Their same-subject counterparts exist in history. A range comparison shows patch differences, so these were not silently classified as identical or merged into this audit.

## Measurements

The same machine ran each command serially. The Phase 3 binary was copied from the existing baseline build whose build log identifies `1f423ad`. Its SHA-256 was `DEAA58D234C2BB1E18B9069D977A7607AB50D99F4245A9DEBAACFF5BDABFF1E2`. Phase 3 had no linked lanes. The pre-correction comparison for linked playback was the locally compiled original `ced7e3c`, SHA-256 `A25E44691BE7AEECDC72D75FA6EA79D32ACA125EE25C004031084C068488BCA5`.

The original six unpaced 128-channel misses at `8b9e49c` were a warning, not a stable count. In this series the original Phase 4A build missed 257 deadlines unpaced, 221 classified as preempted. The corrected build missed 23, all classified as CPU-bound. In paced playback, misses fell from 124 to 36, with 34 CPU-bound, one mixed and one unknown on the corrected build. Process CPU rose from 49.53% to 64.95% in that paced pair. The audit recorded zero linked read misses. The change keeps the existing DSP and compensation paths. Read-ahead no longer shares the file-render lock with the callback. The residual CPU cost and variance still preclude qualification.

The 16, 28, 32, 48 and 64 channel paced trials all had zero missed deadlines and zero linked underruns. The sandbox stress case missed three deadlines versus zero on Phase 3, all classified as preempted. Late helper blocks fell from 510 to 347 but remain a dry-fallback risk. The separate native 128-channel, 32-frame Main, Broadcast and four-monitor stress case logged one overrun. A successful functional suite does not clear these performance failures.

All rows use 48 kHz and 30 seconds. Base, pre and audit denote `1f423ad`, `ced7e3c` and `94d562f`. Live, plain, linked and paced suffix numbers are channel counts at 256 frames. Plain adds `--arrangement-only`, linked adds `--arrangement`, and paced adds `--arrangement --paced --profile --probe`. AI128 uses 32 channels at 128 frames with `--ai --broadcast-mix --profile`. Sandbox64 uses 16 channels at 64 frames with `--plugins=1 --sandbox --paced --profile --probe`. CPU is process CPU time divided by audio time. RSS is peak resident memory and growth is measured after warmup. Mean, p99 and maximum are percentages of the callback period. Late counts delayed sandbox replies. Read counts linked underruns where instrumented. Alloc counts allocating callback blocks. A dash means unavailable.

| Run | CPU % | RSS MiB | Growth KiB | Mean % | p99 % | Max % | Misses | Late | Read | Alloc |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| ai128-audit | 15.57 | 22.4 | 288 | 13.59 | 29.91 | 59.75 | 0 | 0 | 0 | 0 |
| ai128-base | 15.21 | 22.4 | 296 | 13.2 | 29.9 | 40.31 | 0 | 0 | - | 0 |
| linked128-audit | 46.98 | 43.2 | 96 | 34.78 | 87.01 | 112.66 | 23 | 0 | 0 | 0 |
| linked128-pre | 54.58 | 43.2 | 92 | 45.54 | 150.99 | 258.42 | 257 | 0 | - | 0 |
| linked32-audit | 14.27 | 27.7 | 96 | 11.47 | 27.69 | 32.37 | 0 | 0 | 0 | 0 |
| linked32-pre | 12.45 | 27.7 | 96 | 10.33 | 27.55 | 69.68 | 0 | 0 | - | 0 |
| live128-audit | 31.2 | 23.4 | 100 | 25.59 | 61.58 | 84.23 | 0 | 0 | 0 | 0 |
| live128-base | 28.28 | 23.4 | 100 | 22.94 | 52.72 | 80.59 | 0 | 0 | - | 0 |
| live16-audit | 3.75 | 21.9 | 100 | 3.13 | 4.46 | 12.79 | 0 | 0 | 0 | 0 |
| live16-base | 3.85 | 21.9 | 100 | 3.25 | 4.25 | 11.47 | 0 | 0 | - | 0 |
| live28-audit | 6.09 | 22.1 | 104 | 5.11 | 6.83 | 18.22 | 0 | 0 | 0 | 0 |
| live28-base | 5.94 | 22.0 | 100 | 5.02 | 6.53 | 22.44 | 0 | 0 | - | 0 |
| live32-audit | 7.66 | 22.1 | 100 | 6.37 | 16.33 | 25.11 | 0 | 0 | 0 | 0 |
| live32-base | 8.02 | 22.0 | 100 | 6.74 | 20.94 | 25.78 | 0 | 0 | - | 0 |
| live48-audit | 10.16 | 22.3 | 100 | 8.4 | 11.41 | 22.99 | 0 | 0 | 0 | 0 |
| live48-base | 9.69 | 22.3 | 108 | 7.99 | 10.68 | 21.98 | 0 | 0 | - | 0 |
| live64-audit | 12.45 | 22.5 | 108 | 10.26 | 13.09 | 22.79 | 0 | 0 | 0 | 0 |
| live64-base | 12.86 | 22.5 | 108 | 10.59 | 15.09 | 28.53 | 0 | 0 | - | 0 |
| paced128-audit | 64.95 | 43.4 | 128 | 45.03 | 96.28 | 140.38 | 36 | 0 | 0 | 0 |
| paced128-pre | 49.53 | 43.3 | 132 | 37.13 | 116.18 | 231.52 | 124 | 0 | - | 0 |
| paced16-audit | 7.34 | 25.3 | 164 | 4.74 | 9.7 | 19.92 | 0 | 0 | 0 | 0 |
| paced28-audit | 11.51 | 27.1 | 148 | 7.47 | 13.45 | 26.55 | 0 | 0 | 0 | 0 |
| paced32-audit | 16.56 | 27.9 | 180 | 11.24 | 31.28 | 58.61 | 0 | 0 | 0 | 0 |
| paced48-audit | 18.54 | 30.4 | 148 | 11.68 | 17.4 | 27.18 | 0 | 0 | 0 | 0 |
| paced64-audit | 22.4 | 33.0 | 132 | 14.44 | 22.55 | 37.79 | 0 | 0 | 0 | 0 |
| plain128-audit | 37.86 | 26.7 | 96 | 30.01 | 97.79 | 194.07 | 54 | 0 | 0 | 0 |
| plain32-audit | 8.85 | 23.6 | 96 | 7.38 | 22.44 | 70.81 | 0 | 0 | 0 | 0 |
| sandbox64-audit | 18.49 | 25.4 | 420 | 18.05 | 50.32 | 173.76 | 3 | 347 | 0 | 0 |
| sandbox64-base | 19.74 | 25.4 | 416 | 19.34 | 54.73 | 87.37 | 0 | 510 | - | 0 |
