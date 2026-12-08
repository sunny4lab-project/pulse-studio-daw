# Outstanding requirements · authoritative checklist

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
| Arrangement visual parity (approved frame) | Implemented | MIDI parts and track kind; captured at three sizes in CI and compared by eye with the frame (no automated image comparison) |
| Context menus | Complete as specified | The approved Figma and HTML define only the Project menu, which exists. No further menus are specified; none were invented. |
| Visual parity of the other eleven Figma frames | Incomplete | Not re-compared in this pass. Recorded in `design/UI_PARITY.md`. |
| Broadcast automation for pan, buses and broadcast master | Incomplete | Only per-channel fader and mute lanes exist (BC-04). |
| More than one live instrument | Incomplete | One live instrument by design for now (MIDI-01). |
| Tempo changes in quantized transitions | Incomplete | Timing assumes one project tempo (LAUNCH-01). |

## Hardware and operator acceptance

| Requirement | Status | Procedure |
| --- | --- | --- |
| Driver discovery, sample rates, buffer sizes on the show's interface(s) | Hardware-blocked | [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §1 (any manufacturer; reference devices optional) |
| FOH / Broadcast physical isolation, AUX 1 and Broadcast 2/3 outputs | Hardware-blocked | §2 and BC-02 |
| Recording from physical inputs | Hardware-blocked | §3 |
| Real third-party plugins (state, parameters, crash isolation, true peak) | Hardware-blocked | PLUG-02, PLUG-03, MIX-03, BC-03 |
| Live instrument and keyboard, MIDI input latency | Hardware-blocked | MIDI-01 |
| Sustained CPU/RAM and dropouts on the show PC | Hardware-blocked | PERF-01, `--benchmark --gate` |
| Hung-helper and crash-moment timing on a physical Mac | Hardware-blocked | Hosted macOS VM only, with occasional stalls (PLUG-03, development status) |
| Operator trial of Broadcast automation and quantized cues | Hardware-blocked | BC-04, LAUNCH-01 |
| Keyboard-only walkthrough of the shell | Operator | UI-01 |

## Release

| Requirement | Status |
| --- | --- |
| Windows installer with install / upgrade / uninstall check | Verified in CI |
| Rollback (installing an older version over a newer one) | Verified in CI on Windows, macOS and Ubuntu |
| macOS `.dmg` and Ubuntu `.deb` with install / upgrade / rollback / uninstall check | Verified in CI |
| Online update (check, download, SHA-256 verification, install hand-off) | Verified with a local release feed; end-to-end from a published GitHub release pending the first publication |
| Code signing (Windows Authenticode, macOS Developer ID and notarization) | Credential-blocked |
| Production release | Not published; needs the hardware items above and signing |
