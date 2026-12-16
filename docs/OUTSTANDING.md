# Outstanding requirements · authoritative checklist

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — Keep PH2-01 open for driver, callback and helper timing on the intended hardware.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

[Independent Phase 2 audit](PHASE2_INDEPENDENT_AUDIT.md) · `audit/phase2-independent` at `119d46b`. **Software NO-GO for unrestricted use.** The original Phase 2 report and CI describe the earlier checkpoint. PH2-01, show hardware, cross-platform requalification and the missing owner register remain open. Preserve both rollback branches and hold Phase 3.


**2026-12-14:** the owner authorised Phase 3 software development while Phase 1 and Phase 2 physical acceptance remain pending. Phase 3 is on `phase3-universal-routing-settings`; the Phase 2 limitations above stay open.

This is the one list of what is still open. Other documents link here instead of
keeping their own lists. Evidence for each item is in the
[issue register](KNOWN_ISSUES.md); run IDs and SHAs are in
[development status](DEVELOPMENT_STATUS.md).

Status words:

- **Verified** – implemented and passing an automated test on Windows, macOS and Ubuntu CI at a recorded SHA (synthetic signals and synthetic plugins).
- **Implemented** – code exists, tested locally, not yet confirmed by CI at the latest SHA.
- **Incomplete** – part of the requirement is missing; the missing part is named.
- **Hardware-blocked** – needs a physical audio interface, licensed plugins, real instruments or an operator; cannot be done in CI.
- **Credential-blocked** – needs something only the owner can supply.

## Software requirements

| Requirement | Status | Evidence / what is missing |
| --- | --- | --- |
| Send delay compensation (FOH and Arrangement) | Verified | `testSendCompensation` |
| Playback-safe automation editing | Verified | `testLiveAutomationEdit` |
| Crash-safe Arrangement track effects | Verified | `testSandboxTimeline` |
| Crash-safe mixer inserts | Verified | `testPluginSandbox`, `testSandboxProject` |
| Crash-safe live virtual instrument | Verified | `testSandboxInstrument` |
| Per-channel FFT for AI Engineer | Verified | `testAiSpectrum`, CTest `testChannelSpectrum` |
| Quantized transitions (cues, markers, scenes) | Verified | `testCueLaunch` |
| Recording round trip | Verified | `testRecordingRoundTrip` |
| Full project and scene persistence | Verified | `testScenePersistence` (reopened in a second instance) |
| Additional independent Broadcast destinations | Verified | `testBroadcastCopies` (Broadcast 2 and 3) |
| MIDI overdub of sustain, pitch bend and controllers | Verified | `testLiveInstrument` |
| Arrangement visual parity (approved frame) | Verified | MIDI parts and track kind; captured at three sizes in CI and compared by eye with the frame (no automated image comparison) |
| House mixer controls end to end (MIX-01) | Verified | `testMixerControls` |
| Arrangement control acceptance (UI-02) | Verified | `testArrangementControls` |
| Plugin scanning: crash, timeout, cancellation, clean-up (PLUG-01) | Verified | `testPluginScanning` |
| Output spectrum reference styling (UI-04) | Verified | Approved-frame bars; `PulseStudio-UI-Spectrum.png` capture |
| Tempo-relative Broadcast automation lanes (BC-04) | Verified | DSP `testTempoRelativeLanes`; native `testTempoBroadcastAutomation` (recording, playback, tempo and meter changes, jumps, scene recall, project) |
| Keyboard-only ruler operation (MRK-01) | Verified | `testArrangementControls` |
| MIDI input latency measurement (MIDI-01) | Verified in software; hardware measurement pending | Instruments **Latency...**; `testMidiLatency`; physical measurement in HARDWARE_ACCEPTANCE §3b |
| Context menus (Ableton-style) | Verified | Arrangement clip, track-header and lane menus with edit shortcuts and undo: `testArrangementContextMenus`. Project, ruler, marker, insert, channel and broadcast menus as before. |
| Visual parity of the other eleven Figma frames | Verified | Compared at 1700 × 1000 with native captures (`design/UI_PARITY.md`, 2026-12-08). Corrected: page title with description; AI Engineer review layout. Remaining differences are operator-approved overrides or truthful engine content, listed there. |
| Broadcast automation for pan, buses and broadcast master | Verified | Channel pan, ten buses, broadcast master and lane editing: `testBroadcastAutomation` (BC-04). |
| Multiple independent virtual instruments | Verified | Eight-slot rack: MIDI assignment, tracks, routing, gain/pan/mute/solo, editors, state recall, automation, crash isolation: `testInstrumentRack` (MIDI-01). |
| Tempo changes in quantized transitions | Verified | Tempo map for cues, markers, scenes and click: `testTempoTransitions`, DSP tests (LAUNCH-01). |
| Channel-count correction (DEV-02b) | Verified | `testChannelCountMatrix`; CI run 48730784657 at `3409e12` (branch `audio-channel-counts-fix`); integrated in `phase10-integration` `fa2dbcb` (CI 48815778224, 109/109 on all three). Real-driver probe done 2026-12-11 (Focusrite USB ASIO: all tested configurations exact). Remaining: listening check on the show PC. |
| Flexible audio device channel configuration (DEV-02) | Verified | `testAudioDeviceChannels`, `testHardwareAssignment`; CI run 48595485727 at `010ff98` (branch `audio-device-channel-config`, not merged). Remaining: real-driver check (HARDWARE_ACCEPTANCE §1b). |
| Independent Control Room monitoring (Phase 3) | Verified on branch `phase3-control-room` | `testControlRoom`, `testBroadcastProgramMaster` (CR-P3-01); CI runs [48586909463](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48586909463) (`c4d9f5b`) and [48593669949](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48593669949) (`1f9bc4e`). Not merged. |
| Advanced routing and signal inspection (Phase 4) | Verified on branch `phase4-advanced-routing` | RT-P4-01, `ROUTING.md`: nine native groups; CI run [48637190647](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48637190647) at `70b2100` (59/59 native on Windows); LIVE routing block and override at `233b3c2`, run [48647635705](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48647635705). Not merged. Remaining: HARDWARE_ACCEPTANCE §6, operator review. |
| Professional AI mixing (Phase 5) | Verified on branch `phase5-ai-mixing` (synthetic tests only) | AI-P5-01, `AI_PHASE5_REPORT.md`: native `testProMix`, DSP tests; CI run [48661818975](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48661818975) at `441fd75` (60/60 native on Windows, macOS, Ubuntu). Not merged. Default mode Assisted (owner decision). Remaining: real-recording validation, listening. |
| Professional broadcast plug-in delay compensation (Phase 6) | Verified (synthetic tests only); in `development` | BC-P6-01, `BROADCAST_PDC.md`: six native impulse groups, 66/66 native, CI green on all three platforms (run 48676717637). Remaining: HARDWARE_ACCEPTANCE §8, hardware-insert UI. |
| Advanced audio editing (Phase 7) | Verified (synthetic tests only); in `development` | ED-P7-01, `AUDIO_EDITING.md`: twelve native groups, 78/78 native, CI 48689014252 green on all three. Remaining: HARDWARE_ACCEPTANCE §9 (real recordings, listening, show-PC render while LIVE). |
| Advanced MIDI production (Phase 8) | Implemented on branch `phase8-midi-production` (synthetic instrument only) | MIDI-P8-01, `MIDI_PRODUCTION.md`: fifteen native groups, 93/93 native, CI run 48724731363 green on all three. Not merged. Remaining: HARDWARE_ACCEPTANCE §10 (keyboard, real instruments, MPE hardware). |
| Professional native instruments (Phase 9) | Implemented on branch `phase9-native-instruments` (generated sounds only) | INST-P9-01, `NATIVE_INSTRUMENTS.md`: fourteen native groups, 107/107 native, CI run [48734346124](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48734346124) green on Windows, macOS and Ubuntu. Integrated with the channel correction in `phase10-integration` `fa2dbcb` (CI 48815778224, 109/109 on all three); not merged into `development`. Remaining: HARDWARE_ACCEPTANCE §11 (keyboard and pedals, listening review, rehearsal switching, CPU while LIVE). |
| Phase 10 integration candidate | Verified (synthetic tests) on branch `phase10-integration` | `fa2dbcb`: development + DEV-02b + Phase 9 + AUD-P10-01; CI run [48815778224](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48815778224) green on Windows, macOS and Ubuntu, 109/109 native each; installers built and install/upgrade/rollback/uninstall checked. See `PHASE10_INTEGRATION.md`. Not merged into `development` or `release-candidate` (owner decision). Feature freeze. |
| Explicit No output, mono pair entries, conflict messages naming the holder (AUD-P10-01) | Verified (synthetic) | `testOutputAssignment`, `testMainStereoMaster`; CI 48815778224. Remaining: HARDWARE_ACCEPTANCE §12. |
| Phase 1 corrective: independent Main and Broadcast mixers (P1-ARCH-01) | Implemented on branch `phase1-corrective-independent-mixers` (simulated); waiting for review | `PHASE1_CORRECTIVE.md`, `FEEDBACK_TRACEABILITY.md`: Broadcast Master with its own output, no arming / feed switch, unmuted defaults, legacy migration; `testIndependentMixers`, 113/113 native locally. Remaining: CI at the pushed SHA, HARDWARE_ACCEPTANCE §13 (WING first), owner review before Phase 2. |
| Phase 1 independent audit (P1-AUDIT) | Done on branch `phase1-audit` (from 89f7475): 4 defects fixed (P1-AUD-01..03, P1-AUD-06 in 78b769f), 120/120 native on Linux | [PHASE1_AUDIT.md](PHASE1_AUDIT.md). Remaining: physical acceptance ([PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md), §13). Phase 1 not complete; Phase 2 not started |
| AI Control Room (command-driven mixing) | Verified | Preview / review / Apply / Undo with live approval: `testAiControlRoom`, DSP `testMixCommands`. |

| Universal routing and centralized Settings (Phase 3) | Implemented on branch `phase3-universal-routing-settings` | `testPhase3*`, 138/138 Linux; [report](PHASE3_ROUTING_SETTINGS.md). CI and operator review pending. Not merged. |

## Hardware and operator acceptance

| Requirement | Status | Procedure |
| --- | --- | --- |
| Driver discovery, sample rates, buffer sizes on the show's interface(s) | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §1 (any manufacturer; reference devices optional) |
| FOH / Broadcast physical isolation, AUX 1 and Broadcast 2/3 outputs | Hardware-blocked | §2 and BC-02 |
| Recording from physical inputs | Hardware-blocked | §3 |
| Real third-party plugins (state, parameters, crash isolation, true peak) | Hardware-blocked | PLUG-02, PLUG-03, MIX-03, BC-03 |
| Live instrument and keyboard, MIDI input latency | Hardware-blocked | MIDI-01 |
| Phase 3 routing and Settings with real interfaces | Hardware-blocked | §15 |
| Sustained CPU/RAM and dropouts on the show PC | Hardware-blocked | PERF-01, `--benchmark --gate` |
| PH2-01 callback deadline misses: show-PC matrix (Balanced and High performance) and physical workload | Hardware-blocked | PH2-01, `tools/ph2-01-matrix.ps1`, `PH2-01_INVESTIGATION.md` |
| Hung-helper and crash-moment timing on a physical Mac | Hardware-blocked | Hosted macOS VM only, with occasional stalls (PLUG-03, development status) |
| Operator trial of Broadcast automation and quantized cues | Hardware-blocked | BC-04, LAUNCH-01 |
| Control Room listening, SPL reference and reconnect checks | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §5, CR-P3-01 |
| Advanced routing on real interfaces (direct outputs, sidechain, loopback, latency) | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §6, RT-P4-01 |
| AI mixing with real sources: AI on/off callback deadlines on the show PC, modes in rehearsal, real multitrack comparison against manual reference mixes | Hardware-blocked / recordings needed | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §7, AI-P5-01 |
| Broadcast PDC with real plug-ins, outboard gear (insert round trip) and camera / encoder A/V sync | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §8, BC-P6-01 |
| Audio editing with real recordings: stretch / pitch / noise reduction listening, takes from a physical input, background render while LIVE on the show PC | Hardware-blocked / recordings needed | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §9, ED-P7-01 |
| MIDI production with real hardware: keyboard through live MIDI effects, cycle takes, controllers, MPE, MIDI exchange with another DAW, panic while LIVE on the show PC | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §10, MIDI-P8-01 |
| Native instruments on the show PC: listening review by the music team, pedals, licensed sample import, split / set switching in rehearsal, CPU and deadlines while LIVE | Hardware-blocked / operator | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §11, INST-P9-01 |
| Keyboard-only walkthrough of the shell | Operator | UI-01 |
| Phase 10 audio device and routing checks on the show interface: counts, recording / playback only, mono, Main No output, internal AUX / Broadcast, conflict messages, ASIO shared device, hot-plug | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §12, AUD-P10-01 |
| Phase 2 ultra-low latency on the show interface: buffers offered, measured round trip, FOH without added latency, monitor mixes, deadline cause split, edits while playing | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §14, [PHASE2_HARDWARE_PROCEDURE.md](PHASE2_HARDWARE_PROCEDURE.md), P2-ARCH-01, P2-IEM-01, P2-LAT-01 |
| Listening approval of the integrated candidate (Main, Broadcast, Control Room, native instruments) | Operator | No synthetic test substitutes for it |

## Release

| Requirement | Status |
| --- | --- |
| Windows installer with install / upgrade / uninstall check | Verified in CI |
| Rollback (installing an older version over a newer one) | Verified in CI on Windows, macOS and Ubuntu |
| macOS `.dmg` and Ubuntu `.deb` with install / upgrade / rollback / uninstall check | Verified in CI |
| Online update (check, download, SHA-256 verification, install hand-off) | Verified with a local release feed; end-to-end from a published GitHub release pending the first publication |
| Code signing (Windows Authenticode, macOS Developer ID and notarization) | Credential-blocked |
| Release candidate 2 (0.29.0-rc2) | Integrated into `release-candidate` and qualified at `6e50f62` (run 48221416544); branch frozen. Earlier rc2 runs: 48216507845 (`fb2e5cd`), 48191498663, 48186606400 on Windows, macOS and Ubuntu; rc1 packages (run 48011772762) kept as rollback packages |
| Production release | Not published; needs the hardware items above and signing |
