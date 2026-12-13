# Phase 1 corrective: Core Audio Architecture (P1-ARCH-01)

Status: **implemented, waiting for independent review.** Phase 2 does not start until Phase 1 is reviewed and approved.
Branch `phase1-corrective-independent-mixers`. Not merged into `development`, `release-candidate` or `main`; nothing
published or signed. Every result below is **simulated** (virtual devices / synthetic engines on a Linux VM, and CI)
unless it says physical. Requirement by requirement: [FEEDBACK_TRACEABILITY.md](FEEDBACK_TRACEABILITY.md).

## 1. Baseline

- Integration baseline: `phase12-unified-strips` `2ad75fb`. It contains `universal-audio-routing-r2` `db61ecf`
  (which contains `phase12-broadcast-channel-sync` and Mixer layout 1 `9251df5`), `phase12-operator-audit` and
  `development` `fb9611f`. The `phase12-broadcast-channel-sync` tip `7be62fd` only merges `9251df5`, already in `2ad75fb`.
- Baseline regression (Linux VM): 112/112 native groups, CTest 1/1.

## 2. Root cause of the missing Broadcast audio (WING, ASIO 48 x 48)

The Main Mixer worked because Main writes its own pair. The Broadcast mix had no output of its own:

1. The Broadcast programme was rendered only into **AUX 1's** physical pair: `broadcastActive = auxActive[0] &&
   broadcastDirectEnabled`, with `auxActive[0] = AUX 1 pair present && auxArmed[0] && enabled`.
2. `broadcastDirectEnabled` ("Enable broadcast feed", buried in Broadcast → Setup) defaulted to **off and was never
   saved**, so every session started with Broadcast not rendered. The Program Master showed **FEED OFF**.
3. The header status computed "Broadcast Output Active" from `auxArmed[0] && engine on && AUX 1 available` and
   **ignored the feed switch**. Arming AUX 1 therefore said "Broadcast Output Active" while AUX 1 played its own,
   empty AUX send mix and the Broadcast channels were never rendered.
4. Secondary: in legacy (unmanaged) projects the Broadcast counterparts defaulted to level 0; a Main PDC alignment
   failure called `disarmAux()` and returned early, silencing Broadcast too, and the fault never cleared (the reset was
   commented out by accident).

Fix: the Broadcast Master is a primary master with its own output (`Engine::broadcastPair`, physical pair, custom
pair/mono target, or No output). There is no feed switch, no output arming and no LIVE mode. Broadcast renders whenever
the engine runs; with No output it renders into its own internal pair (meters, loudness, recording). "Broadcast Output
Active" is shown only when the assigned pair actually reaches a physical channel; an assigned pair that is switched off
or not on the device is "Broadcast Output Unavailable". A Main alignment fault silences Main only.

## 3. Architecture changes

- **Two primary masters.** Main Master (`masterPair`) and Broadcast Master (`broadcastPair`, `broadcastMasterGain`,
  `broadcastMasterMute`), each with any output or No output; distinct internal pairs when on No output
  (`mainBoundPair`, `broadcastBoundPair`). Broadcast Master gain/mute is ramped per block.
- **AUX 1 is no longer Broadcast.** AUX 1-3 are ordinary optional AUX mixes, No output by default. The former
  Broadcast 2/3 destinations are optional "Broadcast copy 1/2" of the Broadcast Master, No output by default.
- **Removed:** `broadcastDirectEnabled`, `auxArmed`, `broadcastCopyArmed`, bus-direct `armed`, `disarmAux()`,
  `armBusDirect()` and every UI control for them. Recording arm is unchanged.
- **Kept protections:** the Broadcast pair takes part in every conflict check (Main, AUX, copies, Control Room, bus
  direct outs, hardware inserts, custom slots, routing presets, signal graph and warnings). Latency-mode and
  channel-selection changes (which restart the engine) are refused while the Broadcast Master is on a physical output
  ("Set the Broadcast Master to No output ..."). Disconnect / reconnect keeps the saved assignments; nothing is assigned
  automatically.
- **Defaults (new projects and channels):** Main and Broadcast channels unmuted, both masters unmuted, solo off; Auto
  Sync counterparts and Broadcast-only channels unmuted at −12 dB with their own dry input. Saved mute states load as
  saved. This supersedes the earlier approval of muted Broadcast channels.
- **Project format:** still version 16, plain attributes (`bcMasterPair`, `bcMasterGain`, `bcMasterMute`). Legacy
  projects (no `bcMasterPair`) migrate in `Source/OutputProject.h`: AUX 1's pair and level become the Broadcast
  Master's; AUX 1 keeps its sends with no output; AUX 2/3 still on their old default pair with no sends are released;
  collisions are dropped; every change is listed in the load notes. Routing snapshots v1 (AUX 1 = Broadcast) decode
  into v2.
- **Performance:** true-peak oversampling skips exact digital silence (bit-identical), so an idle mixer costs almost
  nothing. Benchmark option `--broadcast-mix` loads both mixers fully.

## 4. Modified files

Engine: `AudioEngine.h`, `AdvancedRouting.h`, `BroadcastInventory.h`, `BroadcastOutputProject.h`, `RoutingProject.h`,
`DeviceMonitor.h`, `BroadcastTruePeakLimiter.h`, `PerformanceBench.h`, new `OutputProject.h`. UI: `Main.cpp`,
`MixerStrip.h`, `SetlistPanel.h`, `AutoMixHost.h`, `UI/WorkspaceManager.h`, `Pages/BroadcastProgramMaster.h`,
`Pages/BroadcastPage.h`, `Pages/BroadcastDock.h`, `Pages/BroadcastFlow.h`, `Pages/OutputMixPage.h` (rewritten),
`Pages/RoutingPage.h`, `Pages/SignalFlowPage.h`, `Pages/AudioDevicePage.h`, `Pages/AIControlRoom.h`,
`Pages/AutomationLaneEditor.h`, `Pages/ChannelSelectionPanel.h`, `Pages/DeviceConnectPanel.h`, `Pages/InputPatchPage.h`.
Tests: new `IndependentMixerTests.h`; updated `OutputTests.h`, `ControlRoomTests.h`, `AdvancedRoutingTests.h`,
`BroadcastPdcTests.h`, `BroadcastProgramTests.h`, `BroadcastInventoryTests.h`, `DeviceChannelTests.h`,
`DeviceCountTests.h`, `DeviceTests.h`, `OutputAssignmentTests.h`, `UniversalRoutingTests.h`, `ConsolidatedTests.h`,
`AudioEditingTests.h`, `MasterIsolationTests.h`.

## 5. Results (Linux VM, simulated)

**Regression:** 113/113 native groups (112 existing + `testIndependentMixers`), CTest 1/1. Existing tests that encoded
arming, the feed switch, AUX 1 as Broadcast or muted defaults were rewritten to the new behaviour; none was skipped.

**`testIndependentMixers`:** 16, 32, 48, 64-channel consoles and a 48 x 48 WING-like ASIO layout; Main-only,
Broadcast-only, simultaneous, No output / No output; 160 blocks of Main changes leave Broadcast output samples
bit-identical and 160 blocks of Broadcast changes leave Main bit-identical; independent master mutes; conflict refusal;
unavailable-pair status; mono/stereo counterparts; Broadcast channel add/delete without touching Main; reconnect;
legacy migration and routing snapshot v1 → v2.

**Benchmarks** (20 s, 256 samples, 48 kHz, live-mix load; callback time as % of the deadline; same VM session):

| Channels | Baseline `2ad75fb` mean / p99 | Phase 1 mean / p99 | Phase 1 both mixers loaded (`--broadcast-mix`) mean / p99 | Process CPU base / P1 / loaded | RSS |
| --- | --- | --- | --- | --- | --- |
| 16 | 2.91 / 4.11 | 3.39 / 5.54 | 6.03 / 9.36 | 3.9 / 4.4 / 7.0 % | 16 → 17 MB |
| 32 | 5.35 / 9.10 | 5.69 / 8.14 | 9.25 / 14.15 | 7.4 / 7.7 / 11.4 % | 16 → 17 MB |
| 48 | 7.73 / 12.30 | 7.35 / 10.61 | 11.52 / 19.73 | 10.9 / 10.1 / 14.6 % | 16 → 18 MB |
| 64 | 9.75 / 14.33 | 10.97 / 15.94 | 14.60 / 27.60 | 13.8 / 15.1 / 18.7 % | 16 → 18 MB |

The baseline never processed Broadcast (feed off), so its numbers are one mixer. "Phase 1" is the same load with
Broadcast running but idle; "both mixers loaded" is a full second mix of every channel, which the baseline could not do.
No deadline was missed; memory growth during the run was 0.1-0.2 MB in every case. VM timing is noisy (max values vary
by run). No latency is added to Main (`testPdcIsolation`). These are not show-PC figures.

## 6. Known limitations

- All evidence is simulated. Physical checks: [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §13.
- An assigned output pair that is not on the device leaves the Broadcast Master processing internally and reported as
  unavailable; it is not moved anywhere else (by design).
- Changing the Broadcast latency mode or the device channel selection still requires the Broadcast Master on No output
  (on-air protection; a controlled engine restart would interrupt the programme).
- Hardware-acceptance sections 2-12 still name AUX 1 / arming / LIVE in places; §13 states what replaces them.
- Captures are staged (no audio device in the VM): the Program Master "ON AIR" sample is synthetic.

## 7. Physical verification still required

See [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §13: the WING ASIO 48 x 48 case first, then a stereo interface
(e.g. Focusrite 2 x 2), disconnect/reconnect, legacy project migration on the show PC, and CPU/RAM on the show PC.
