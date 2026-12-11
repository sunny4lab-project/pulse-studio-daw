# Phase 10 · final integration, corrective development and qualification

Branch `phase10-integration` (isolated; `main` stays `6478b8c`, `release-candidate` stays `3ebe3ee`).
Qualified source: **`fa2dbcb9162066e84c5f6892e521b475a12e85c8`**. Later commits on the branch are documentation only.

Status: **development candidate, CI-qualified on Windows, macOS and Ubuntu (synthetic tests).** Not merged,
not published, unsigned. Hardware and operator acceptance pending (see [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §1b–§12).
Feature freeze from this point: only reproducible defects are corrected on this branch.

## 1. Consolidation

| Step | Commit(s) on `phase10-integration` | Source |
| --- | --- | --- |
| Base: `development` with Phases 1–8 | `9f59ee2` | `development` (fast-forward) |
| Audio channel-count correction DEV-02b | `3409e12`, `f50b4e9` | `audio-channel-counts-fix` (fast-forward; CI 48730784657) |
| Phase 9 native instruments INST-P9-01 | `1b6e062`, `1b9200d`, `22b715e` | cherry-picks of `0d5d410`, `b2ddf0f`, `fee567e` (CI 48734346124) |
| Phase 10 audio acceptance fixes AUD-P10-01 | `bb7869f` | new |
| Hardened `--probe-channels`, show-PC probe record | `fa2dbcb` | cherry-pick of `c84e9b0` (CI 48811948857) |

Conflicts: one, in `Source/Main.cpp` (the `--test-stems` group list and the `--probe-channels` handler on one
line). Resolved by keeping Phase 9's list, adding `testChannelCountMatrix` after `testAudioDeviceChannels` and
keeping the probe handler; `docs/CHANGELOG.md` kept both entries. No other file overlapped
(Phase 9 touches the MIDI router in `AudioEngine.h`; DEV-02b touches output pairs and the callback).

Every earlier phase is contained (checked with `git merge-base --is-ancestor` on full history):
`release-candidate` 3ebe3ee (incl. `phase1-master-outputs`, `ai-automix`, `broadcast-output-quality`, UI probe),
`phase3-control-room` bf61191, `audio-device-channel-config` 6bf8a6a, `dashboard-getting-started-top` a4a89e1,
`ph2-01-callback-timing` 4b31ff1, `phase4-advanced-routing` a22a129, `phase5-ai-mixing` e75f206,
`phase6-broadcast-pdc` 0c2980a, `phase7-audio-editing` 7281558, `phase8-midi-production` 9f59ee2. No branch was
deleted; all rollback checkpoints remain.

## 2. Regression report

| Run | Source | Windows | macOS | Ubuntu |
| --- | --- | --- | --- | --- |
| [48811397580](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48811397580) | `22b715e` (pure integration) | pass | pass | pass |
| [48815778224](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48815778224) | **`fa2dbcb`** | pass, 109/109 native | pass, 109/109 native | pass, 109/109 native |

Each platform: Release build, CTest `pulse_dsp_tests`, all 109 native groups (no FAIL lines in any job log),
UI captures, report-only benchmark, package install / upgrade / rollback / uninstall.
Local Ubuntu 24.04 (4-core VM): 108/108 at `22b715e`, 109/109 at `bb7869f` and `fa2dbcb`, CTest and DSP tests pass.
One local run showed a `testPluginSandbox` timing miss (two hung helpers in one callback took 5.85 ms against a
3.73 ms budget while the VM was busy); it passed in the four following full runs and on all CI platforms.
Recorded as VM timing noise, consistent with the PH2-01 investigation; not hardware evidence.

Group count: 93 (Phases 1–8) + `testChannelCountMatrix` (DEV-02b) + 14 Phase 9 groups + `testOutputAssignment`
(Phase 10) = 109. No group was removed or weakened.

## 3. Audio device and routing acceptance (software)

| Requirement | Result | Evidence |
| --- | --- | --- |
| Independent input and output channel counts | Verified | `testChannelCountMatrix` §1–2 (separate **Input channels** / **Output channels**, both from 0) |
| Zero-output configurations | Verified | `testChannelCountMatrix` 2/0, 1/0; Focusrite USB ASIO opened 2/0 and 1/0 on the show PC |
| Recording-only and playback-only | Verified | `testAudioDeviceChannels` (12 configurations), `testChannelCountMatrix` |
| Mono input and output assignments | Verified | mono strips in both groups; 1-output interface plays a mono fold; selectors now list an odd last output as `Out N (mono)` (`testOutputAssignment` §4) |
| Internal AUX processing without physical outputs | Verified | `testChannelCountMatrix` §3 (AUX on a switched-off pair runs internally) |
| Broadcast processing without physical outputs | Verified | `testChannelCountMatrix` §3 (Broadcast 1 armed, 0 outputs, metered) |
| Correct ASIO shared-device behaviour | Verified (virtual driver); real driver: Focusrite probe | `testChannelCountMatrix` ASIO-style backend; `--probe-channels ASIO` on the show PC |
| Available hardware channel detection | Verified (virtual); real: probe | channel lists from the interface, remembered per device |
| Explicit No Output assignments | **Fixed in Phase 10** | Main could not be unassigned (always Out 1/2), and Broadcast 1 in the dock silently kept its pair when set to nothing. Main now has `No output (internal only)`; Broadcast 1 has `Not routed`. `testOutputAssignment` §1–2, `testMainStereoMaster` |
| Accurate output-conflict messages | **Fixed in Phase 10** | Messages were generic ("That pair is in use or not on this device"). `Engine::outputRouteRefusal` names the holder (Main, AUX n, Broadcast n, Control Room speaker / headphones, bus direct out, hardware insert), the device limit or the LIVE guard; used by the Main master, Outputs page and Broadcast dock. `testOutputAssignment` §3 |
| No unexpected physical output activation | Verified | unrequested driver outputs silent (`testChannelCountMatrix` §4); Main on No output leaves all 8 outputs silent while it is mixed (`testOutputAssignment` §1); opening a device never enables LIVE or arms an output (`testAudioDeviceChannels`) |
| Physical driver channels vs logical routing | Implemented | when a driver keeps outputs open, the setup card names them and they are cleared every block; logical destinations (Main, AUX, Broadcast) are listed separately with stereo / mono fold / internal only |

Stereo-only interface consequence (the Focusrite is 2 in / 2 out): before Phase 10, Broadcast 1 could never use
Out 1/2 because Main always held it. With Main on No output, Broadcast 1 plays on Out 1/2 and Main is still mixed,
metered and limited internally (`testOutputAssignment` §2). Older builds load a project saved this way with Main on
Out 1/2.

Real-driver probe, show PC (DESKTOP-12KUPVM, Windows 11, build of `f50b4e9`, nothing played): Focusrite USB ASIO
opened 0/2, 2/0, 1/0, 0/1 and 2/2 with exactly the requested channels; Windows Audio / DirectSound opened every
attempted configuration except WASAPI Exclusive refusing a mono input on the Focusrite (shown verbatim); Realtek
ASIO hung in `open()` after repeated cycles (probe hardened in `fa2dbcb`: 15 s limit per call, HUNG report);
Dante Virtual Soundcard refused while DVS was not running. Details: HARDWARE_ACCEPTANCE §1b.

## 4. Functional audit

Scope covered: every workspace captured natively at 864 × 648, 1360 × 800 and 1700 × 1000 (plus Main master,
Broadcast tabs, routing flow, mixer states, AI panels, spectrum) and reviewed; source search for placeholder
features, empty handlers and buttons without a handler; the existing control groups (`testWorkspaceNavigation`,
`testMixerControls`, `testArrangementControls`, `testArrangementContextMenus`, `testInstrumentRack`,
`testHardwareAssignment`, `testMainStereoMaster`, Phase 4–9 groups) all pass on three platforms.

Defects found and corrected: the three output-routing defects in §3 (Main No output, Broadcast 1 un-routing,
generic conflict messages) and missing mono entries in output selectors. No clipped controls, broken navigation,
unwired buttons or placeholder features presented as working were found. The External audio page states plainly
that SoundGrid server discovery and SuperRack control are not implemented (honest disclosure, unchanged).
Limits of this audit: it is not a click-through of every control by an operator; the keyboard-only walkthrough
(UI-01) and operator visual approval (UI-03) remain open.

## 5. Audio quality and performance

Synthetic benchmark, Linux VM (Xeon 2.3 GHz, 4 cores), 48 kHz / 256, 32 channels, one plugin per channel, paced
like a driver, both builds on the same machine back to back. Values are % of the callback deadline.

| Build | AI Auto Mix | p50 | p99 | p99.9 | over deadline | process CPU % | RSS growth |
| --- | --- | --- | --- | --- | --- | --- | --- |
| release-candidate `3ebe3ee` (2 × 30 s) | off | 5.07–5.12 | 10.7–12.9 | 48.6–53.6 | 2, 3 | 8.0–8.5 | 88–144 KB |
| phase10 `fa2dbcb` (2 × 30 s) | off | 5.47–5.59 | 11.4–11.6 | 37.3–48.2 | 1, 1 | 8.5–8.6 | 132–136 KB |
| release-candidate `3ebe3ee` (2 × 30 s) | on | 5.07–5.21 | 11.3–12.2 | 39.2–43.9 | 0, 0 | 8.5–8.7 | 216–304 KB |
| phase10 `fa2dbcb` (2 × 30 s) | on | 5.26–6.07 | 9.9–11.7 | 35.9–48.7 | 2, 0 | 9.3–10.5 | 484–684 KB |
| release-candidate `3ebe3ee` (120 s) | on | 5.21 | 11.8 | 50.0 | 3 | 8.7 | 364 KB |
| phase10 `fa2dbcb` (120 s) | on | 5.48 | 12.3 | 48.6 | 1 | 10.1 | 632 KB |

Reading: median callback cost is about 5–15 % higher than the qualified baseline (about 0.3 % of the deadline),
p99 is unchanged within run-to-run spread, and deadline overruns occur on both builds at the same rate (multi-ms VM
stalls, as documented for PH2-01). AI Auto Mix adds roughly 1–1.5 CPU points on the candidate. Memory growth with AI
on does not scale with run length (632 KB over 120 s vs 484–684 KB over 30 s), so it is warm-up, not a leak.
Main, Broadcast and Control Room independence, true-peak protection, Broadcast compression, PDC and destination
routing are covered by their native groups (`testMasterOutputIsolation`, `testBroadcastProgramMaster`,
`testBroadcastCompressor`, `testControlRoom`, `testBroadcastPdc`, `testPdcIsolation`, `testBroadcastCopies`) and pass
on three platforms. Recording reliability: `testRecordingRoundTrip`, `testEditTakes`, `testMidiRecording`.
Plugin isolation: `testPluginSandbox`, `testSandboxTimeline`, `testSandboxInstrument`, `testNativeIsolation`.

Not established here: real-driver latency, show-PC deadlines (PH2-01 stays Open), listening quality. These need the
show PC (HARDWARE_ACCEPTANCE §3, §7, §12; `tools/ph2-01-matrix.ps1`).

## 6. Delivery

| Item | Value |
| --- | --- |
| Source SHA | `fa2dbcb9162066e84c5f6892e521b475a12e85c8` |
| CI run | [48815778224](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48815778224), attempt 1 |
| Windows installer | artifact `PulseStudio-Windows-Installer-fa2dbcb…`, `PulseStudio-Setup.exe` SHA-256 `2EF6FB298B27AA526D66AEC7FBB7BD8CA4A619B00F1148BB9F1F67F215F46119`; executable `CC26F6258635238E3D01D5D40F1E1AD80273F8EC8CB694F7317465A011680DAB`; install, upgrade in place, rollback and uninstall passed |
| macOS installer | artifact `PulseStudio-macOS-Package-fa2dbcb…`, `PulseStudio-0.29.0-macOS.dmg` SHA-256 `71497487A3F9D8749EB995E2A8B765331E49EDE39D374432DDCF631BB7662766`; executable `5C716457FD3D198D5C5BE619EFB8AC4046EBAE5BFAC7C58BE59B679D50474B0F`; install / upgrade / rollback / uninstall passed |
| Ubuntu installer | artifact `PulseStudio-Linux-Package-fa2dbcb…`, `pulse-studio_0.29.0~rc2_amd64.deb` SHA-256 `19DB520100A384B0042548F6457C0D0AA4F8F11011F74CF6E144B36BC488BDD7`; executable `4F60243D9D668E14BFE6149010A59BA8E930FFF5C274E650573A54D742A165AD`; install / upgrade / rollback / uninstall passed |
| Native screenshots | CI artifact `PulseStudio-UI-Snapshots` (Windows, 864 / 1360 / 1700) and the Linux native captures in the project's `phase10/` deliverables folder |
| Packages | unsigned (credential-blocked); version string unchanged (0.29.0-rc2 line) |

Older qualified installers stay where they are: rc2 `6e50f62` (run 48221416544), rc1 (run 48011772762), 0.28.0.
CI artifacts expire on 2027-03-11; download and archive them before then if this candidate is to be kept.

## 7. Outstanding

Authoritative list: [OUTSTANDING.md](OUTSTANDING.md). For this candidate:

- Hardware: HARDWARE_ACCEPTANCE §12 (Phase 10 audio checks) and the open §1–§11 items; PH2-01 show-PC matrix.
- Operator: listening approval, keyboard-only walkthrough, visual approval of native captures.
- Owner decisions: merge `phase10-integration` into `development` / `release-candidate`; code signing; publication.
