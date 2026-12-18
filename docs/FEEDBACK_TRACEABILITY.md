# Feedback requirement traceability register

**2026-12-17 — Owner-approved UI design lock:** [Mandatory native implementation contract and exact approved image files](../design/approved-ui/README.md). Branch `phase4a-approved-ui` begins at `36999dc` (source `951eb99`). Design assets and checklist only; no new native implementation, build, tests, CI or hardware acceptance. Claude Local implements and builds; Codex Local independently audits. Phase 4B remains on hold. PH2-01 remains open.

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

| Requirement | Evidence at 94d562f | Status |
|---|---|---|
| Approved UI Figma brief items 1–9 (Figma file as specification) | testApprovedUi §6 (origin groups, real counts, collapse, section rows, footer, Built-in refusal in effect slots), §1b–3, §7, §9; testP4ASaveRecall (project save / reload), testSandboxProject (plug-in state recall); matrix 144 captures at the seven brief sizes; evidence/approved-ui at `fa7dfb1` with compare-figma/ | Implemented and verified locally; owner visual approval and Codex Local verification pending; installer not built (no Inno Setup); see [the Figma pass](APPROVED_UI_IMPLEMENTATION.md#figma-pass-owner-brief-of-2026-12-18) |
| Approved UI corrective brief items 1–12 (review of `428111c`) | testApprovedUi §1b (compact geometry, no stretch, whole strips with the Inspector), §6 (rack load / bypass / reorder / remove), §7 (Main / Broadcast output independence), testUnifiedMixer; evidence/approved-ui at `2d31fd1` | Implemented and verified locally; owner visual approval and Codex Local verification pending; see [the corrective pass](APPROVED_UI_IMPLEMENTATION.md#corrective-pass-owner-brief-after-review-of-428111c) |
| UI-001…UI-083 and the owner amendments (approved UI) | testApprovedUi §1–9, testUiCorrection, testWorkspaceNavigation, evidence/approved-ui (native, matrix, compare, performance) at `ba4f383` | Implemented and verified locally; Codex Local verification pending; see [APPROVED_UI_IMPLEMENTATION.md](APPROVED_UI_IMPLEMENTATION.md) |
| P4A-TRACKS-01 | testP4AMainToArrangement, testP4AReorderIdentity, testP4AArmSync and testP4ANoDuplicateProcessing | Implemented and verified locally |
| P4A-LIM-02 and Broadcast | testP4ARackHistory, testP4ADeleteUndo and testP4ABroadcastIndependence | Verified with synthetic effects |
| TEST-ISO-01 and CI-FLAKE-P4A | testUnifiedMixerSynced, testMidiRecording and testSandboxProjectSynced | Passed locally, monitor recurrence |
| P4A-LIM-01 and PH2-01 | testP4AScale, Phase 2 impulses, CPU, memory and deadline measurements | Timing gate open, requires physical hardware testing |
| CI-MAC-P4A and packaging | Windows payload compared byte for byte. macOS prior timeout lacks group evidence. | Cross-platform retest pending |

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — PH2-01 and P3A-R09 are covered by testP3AHelperBudget, testPluginSandbox, testSandboxInstrument, the DSP cascade comparison and the paired runs. Functional coverage passes locally. Physical timing acceptance is pending.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

| Follow-up | Implementation | Regression coverage |
| --- | --- | --- |
| Phase 4A unified tracks (owner spec 2026-12-15) | `ProductionTracks.h`, `TimelineTrack::channelUid`, channel playback lanes, Main.cpp production sync | `testP4AMainToArrangement` … `testP4AScale` (16 groups, `--test-phase4a`) |
| PH2-01 deadline and ownership | Callback entry time, bounded reply polling, one outstanding payload, aligned fallback | `testPluginSandbox`, `testSandboxInstrument`, `testP3AHelperBudget` |
| P3A-R02 hardware and menus | 4096 physical inputs, distinct menu commands, v2t wire compatibility | `testP3ASourceIds`, `testP3ALargeDeviceInstruments` |
| P3A-R04 ambiguous project | `LegacySourceReview.h` and staged XML choices | `testP3AProjectSourceIds` |

Each row is one owner requirement, where it is implemented, how it is checked, and whether the evidence is
**simulated** (virtual devices or synthetic engines on Linux/CI) or **physical** (a real interface on the show PC).
Nothing here is marked physical until it has been heard or measured on real hardware.

Source of the requirements: owner request "Professional Corrective Development, Phase 1: Core Audio Architecture"
(2026-12-13). IDs: `P1-xx`. Branch `phase1-corrective-independent-mixers`.

| ID | Requirement (owner feedback) | Implementation | Check | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| P1-01 | Broadcast audio could not be obtained on the WING over ASIO (48 in / 48 out) while the Main Mixer received audio; Program Master showed FEED OFF while other indicators said "Broadcast Output Active" | Root cause and fix in [PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md) §2: the Broadcast mix rendered only into AUX 1's pair and only with a hidden, unsaved feed switch on plus AUX 1 armed; the status ignored the switch. The Broadcast Master now has its own output and no switch or arming | `testIndependentMixers` §1 (48 x 48 "WING-like ASIO" virtual device: Broadcast on its pair, status "Broadcast Output Active" only when the pair is physically written) | Simulated | Fixed (simulated); physical check §13.1 pending |
| P1-02 | Main and Broadcast fully independent mixers (inputs, inventories, faders, pan, mute, solo, buses, EQ/dynamics, plug-ins, FX, automation, AI, master processing, routing, PDC); shared driver and engine only | Existing independent Broadcast path kept; the shared AUX 1 dependency removed; Main PDC alignment failure no longer silences Broadcast | `testIndependentMixers` §2: 160 blocks of Main changes (fader, mute, pan, EQ, solo, bus, trim, Main Master fader/mute/limiter) leave Broadcast output samples bit-identical; 160 blocks of Broadcast changes (fader, mute, pan, solo, source, bus, Broadcast Master fader/mute) leave Main bit-identical. Existing `testMasterOutputIsolation`, `testRoutingIsolation`, `testPdcIsolation`, `testControlRoom` | Simulated | Implemented and verified (simulated) |
| P1-03 | Remove the global LIVE button, "Enable Broadcast Feed", physical-output Arm/Disarm and any other manual activation | Feed switch (`broadcastDirectEnabled`), output arming (`auxArmed`, `broadcastCopyArmed`, bus-direct `armed`) and `disarmAux()` removed from engine and UI (Program Master, Broadcast page, Output mixes, Broadcast dock, Signal flow) | Build; `testMainStereoMaster`, `testBroadcastProgramMaster`, `testOutputMixes`, `testBusRouting` updated: an assigned output plays without any further step | Simulated | Implemented |
| P1-04 | No replacement mandatory operating mode; both mixers process once a device is connected | Broadcast processes whenever the engine runs (physical pair or internal pair with No output) | `testIndependentMixers` §1 (No output: Broadcast meters and loudness run, nothing written physically) | Simulated | Implemented and verified (simulated) |
| P1-05 | Keep recording arm | Unchanged (`Channel::recordArm`) | Existing recording groups | Simulated | Kept |
| P1-06 | Keep feedback protection, output conflict detection, safe device recovery, real-time safety | Conflict checks extended to the Broadcast Master pair everywhere (Main, AUX, copies, Control Room, bus direct outs, hardware inserts, custom slots, presets); on-air protection kept for latency-mode and channel-selection restarts ("Set the Broadcast Master to No output ...") | `testIndependentMixers` §3; `testOutputAssignment`, `testUniversalRouting`, `testRoutingFeedback`, `testControlRoom`, `testHardwareInsert` | Simulated | Implemented and verified (simulated) |
| P1-07 | No auto-assignment of unknown physical destinations on startup or reconnect; respect saved and explicit assignments | Broadcast Master, AUX and Broadcast copies default to No output; reconnect keeps assignments; device notices rewritten | `testIndependentMixers` §5 (64-output console: only Main written; reconnect resumes the saved Broadcast pair), `testAudioDeviceChannels` (`nothingActive`) | Simulated | Implemented and verified (simulated) |
| P1-08 | Two primary masters, Main Master and Broadcast Master, each with its own output or No Output | `Engine::broadcastPair`, `setBroadcastPair`, `broadcastMasterGain`, `broadcastMasterMute`; selectors on the Program Master, Broadcast page, Output mixes and Broadcast dock | `testIndependentMixers` §1, §3; `testMainStereoMaster` | Simulated | Implemented and verified (simulated) |
| P1-09 | Remove Broadcast's dependency on AUX 1 (not a rename); remove default AUX outputs and Broadcast 1/2/3 destinations from the normal workflow; keep FX sends and optional monitor mixes | AUX 1 is an ordinary AUX again; AUX defaults are No output; Broadcast 2/3 are now optional "Broadcast copy 1/2" of the Broadcast Master, No output by default | `testOutputMixes` (AUX 1 as a real AUX), `testBroadcastCopies` | Simulated | Implemented |
| P1-10 | Migrate legacy projects safely, without silent loss | `Source/OutputProject.h`: AUX 1 pair and level become the Broadcast Master's; unused default AUX 2/3 outputs released; collisions dropped; every change listed in the load notes. Routing snapshots v1 -> v2 | `testIndependentMixers` §6 | Simulated | Implemented and verified (simulated) |
| P1-11 | Source -> channel -> bus -> master -> output per mixer; both keep processing with No Output | Main and Broadcast each bind a distinct internal pair when on No output | `testIndependentMixers` §1 (No output / No output) | Simulated | Implemented and verified (simulated) |
| P1-12 | New projects and channels: Main and Broadcast channels unmuted, both masters unmuted, solo off (supersedes the earlier muted-Broadcast approval); saved mute states preserved | `Channel::mute` default false; counterparts and Broadcast-only channels unmuted; masters unmuted; saved states loaded as saved | `testIndependentMixers` §1, `testBroadcastInventory`, `testDevicePolicy` | Simulated | Implemented and verified (simulated) |
| P1-13 | Prevent clicks and pops with internal safety, not mutes | Existing gain ramps on channels, removal fades, Broadcast Master gain/mute ramp per block | `testBroadcastInventory` (live removal: largest step 0.0353, same as baseline) | Simulated | Implemented |
| P1-14 | Auto Sync default; counterpart copies initial source, name, colour, mono/stereo; independent dry source; unmuted at -12 dB; to a Broadcast bus or the Broadcast Master; never copies Main processing or fader changes | `BroadcastInventory.h` newGain -12 dB unmuted; `initCounterpart` | `testIndependentMixers` §1 and §4 (mono/stereo), `testBroadcastInventory` | Simulated | Implemented and verified (simulated) |
| P1-15 | Keep Independent, Selective Sync, Import from Mixer; no duplicates; Broadcast channels created, deleted, renamed, reordered independently; deleting a Broadcast channel never deletes Main | Existing Phase 12 inventory | `testIndependentMixers` §4, `testBroadcastInventory` | Simulated | Kept and verified (simulated) |
| P1-16 | Real-time safety: no audio-thread allocation, blocking locks, unnecessary restarts, unsafe graph mutation, dropouts or clicks | No new allocation or locks on the audio thread (one per-block ramp, flags read atomically) | `testBroadcastInventory` live edits (p99 under budget), benchmarks in [PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md) §5 | Simulated | Implemented; physical timing pending |
| P1-17 | Universal (not WING- or Focusrite-specific); Windows, macOS, Linux; input-only, output-only, internal | No device-specific code; virtual devices 2 x 2 to 64 x 64 | `testIndependentMixers`, `testChannelCountMatrix`, `testOutputAssignment`, CI on three platforms | Simulated | Implemented (CI pending at push) |
| P1-18 | Accurate status indicators | Program Master: OFFLINE / OUT N/A / MUTED / ON AIR / INTERNAL; header "Broadcast Output Active" only when the assigned pair reaches a physical channel, else "Broadcast Output Unavailable" | `testIndependentMixers` §1, §3; `testMainStereoMaster` | Simulated | Implemented and verified (simulated) |
| P1-19 | Performance: no unnecessary CPU, memory or latency increase; no Broadcast delay added to Main | Broadcast now always processes (it was idle at the baseline because the feed was off) | Benchmarks 16/32/48/64 in [PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md) §5; `testPdcIsolation` | Simulated (Linux VM) | Measured; show-PC numbers pending |
| P1-20 | Keep the approved compact Mixer and collapsed navigation; change only what the architecture needs | Only the output/arming controls and status texts changed | Captures in `/mnt/project-files/phase1-corrective/` (project files) | Simulated | Implemented |

## Independent audit (P1-AUDIT, branch `phase1-audit`)

No requirement row above was removed or re-scoped. The audit ([PHASE1_AUDIT.md](PHASE1_AUDIT.md)) adds evidence and
three corrections against them:

| Row | Audit result |
| --- | --- |
| P1-01, P1-14 | P1-AUD-01: a counterpart did not follow a Main input chosen after the channel existed, so Broadcast could still be silent with the microphone on Main. Fixed; `testPhase1BroadcastPath` (fails on 89f7475). |
| P1-02 | `testPhase1Isolation`: 26 kinds of Main change and 26 kinds of Broadcast change, distinct frequency per input, sample-exact both ways. |
| P1-06, P1-16 | P1-AUD-03 (copies count as on air), `testPhase1RealtimeSafety` (0 audio-thread allocations during live channel edits). P1-AUD-06 fixed in 78b769f (`testPhase1StructuralStall`, `testPhase1StructuralRecovery`). |
| P1-10 | P1-AUD-04: AUX 1 with sends handed to the Broadcast Master on migration; owner decision. |
| P1-13 | P1-AUD-02: Broadcast Master assignment clicked; fixed, `testPhase1Transients`. |
| P1-19 | Callback time, CPU and RSS for 16-128 channels and 32-256 sample buffers; Broadcast fixed latency 516 samples, Main 0 (`testPhase1Latency`). |

## Phase 2 · Ultra-low-latency FOH and IEM

Source: owner request "Phase 2 — Ultra-Low-Latency FOH and IEM" (2026-12-14). Branch `phase2-ultra-low-latency`.
Report: [PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md). All evidence simulated.

| ID | Requirement | Implementation | Check | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| P2-01 | Ultra-low latency is the default architecture, not an activation mode; zero added latency on the clean Main path | Native Main DSP inspected: no algorithmic latency; Low latency mode stays default; no new buffer or copy on Main | `testPhase2MainLatency` (0 samples at 16-512) | Simulated | Implemented; physical §14 C pending |
| P2-02 | Audio before UI; no audio-thread allocation or blocking | Per-block allocation counter; no new locks; gate never waits, helper waits remain | `testPhase2AllocationSafety`, benchmarks (0 allocating blocks) | Simulated | Partial, see audit |
| P2-03 | Optional IEM / musician mixes, independently configurable, not inheriting Broadcast latency, lowest-latency path | Monitor mixes (`MonitorMix.h`, Routing > Monitor mixes), pre-insert taps, same-block output | `testPhase2MonitorLatency`, `testPhase2PdcIsolation`, `testPhase2MonitorPanel` | Simulated | Implemented; physical §14 D pending |
| P2-04 | Hardware direct monitoring where exposed; no manufacturer hard-coding | No uniform driver API exposes it; UI points to the interface's own control; nothing hard-coded | Review | n/a | Documented limitation |
| P2-05 | Do not clutter Main / Broadcast workflow with physical AUX outputs | Monitor mixes are optional, none in a new project, start on No output | `testPhase2MonitorPanel` | Simulated | Implemented |
| P2-06 | Plug-in latency: per plug-in, cumulative, high-latency identification, warning before insertion, bypass/exclude | `pluginLatencyInventory`, `insertLatencyAdvice` (Keep / Bypass / Remove), `bypassMainLatencyPlugins`, rack row latency text | `testPhase2LatencyReport` | Simulated | See audit limitations |
| P2-07 | Independent PDC; Broadcast PDC never delays Main or IEM | Unchanged Broadcast compensation; monitor taps before inserts | `testPhase2Isolation`, `testPhase2PdcIsolation` | Simulated | Verified (simulated) |
| P2-08 | Preserve Broadcast independence | No Broadcast path changes; Phase 1 groups unchanged | `testPhase1*`, `testIndependentMixers` | Simulated | Preserved |
| P2-09 | Buffers 16-512, only driver-supported sizes; remove benchmark 32 clamp | Device panel offers driver sizes; notice when driver picks another; clamp 8..4096 | `testPhase2SmallBuffers`, `testPhase2DeviceRecovery` | Simulated | Implemented; physical §14 A pending |
| P2-10 | Latency report separating hardware in/out, buffer, internal, plug-in, driver estimate, measured round trip; buffer never shown as round trip | `latencyBreakdown()`, Measure round trip | `testPhase2LatencyReport` (loopback 300 samples measured as 300) | Simulated | Implemented; physical §14 B pending |
| P2-11 | Classify deadline misses (DSP, driver, OS, contention, plug-ins, GUI, allocation, VM) | Thread CPU vs wall time per miss: CPU-bound / pre-empted / mixed / allocation | `testPhase2CallbackDeadline`, benchmark JSON | Simulated | Implemented; PH2-01 open |
| P2-12 | Structural editing safety without unsafe concurrency or latency | Block handoff with immediate fail-closed gate on actual contention (119d46b) | `testPhase2CallbackDeadline`, `testPhase1StructuralStall`, `testPhase1StructuralRecovery`, `testPhase2ChannelEdits` | Simulated | Implemented |
| P2-13 | Performance qualification Main + Broadcast, 16-128 channels, AI on/off, effects, plug-ins | Benchmark matrix §3 of the report | `testPhase2Workload`, `docs/evidence/phase2/` | Simulated | Simulated only; show PC §14 E pending |
| P2-14 | Universal compatibility | No device-specific code; virtual devices; CI on Windows, macOS, Ubuntu | CI | Simulated | Implemented |
| P2-15 | No LIVE, Feed Enable or Arm/Disarm; compact Mixer unchanged; no unrelated redesign | None added; Mixer untouched; one Routing tab and one Diagnostics button added | Review | n/a | Preserved |

## Independent review · 119d46b

The complete 153-item owner register is missing. Obtain the original IDs, wording and acceptance criteria before reconciliation. Only supplied P1 and P2 rows are tracked. All pending phases retain their prior scope and status.

- P2-01, 06, 07 and 08 are covered by Main impulse, inventory, PDC and two-engine isolation tests. Insert advice appears after loading. A pre-insertion warning remains open.
- P2-03 to 05 cover eight optional mixes, internal meters, conflict checks and project attributes. Hardware direct control remains external.
- P2-02 and 09 to 14 have Linux evidence only for this revision. See [audit](PHASE2_INDEPENDENT_AUDIT.md) for CPU, memory, callback scope, calibration and open PH2-01. No hardware or cross-platform sign-off.
- P2-15 retains the compact layout and independent outputs. No activation control introduced.

## Phase 3 · Universal Audio Routing and Centralized Settings (owner, 2026-12-14)

Branch `phase3-universal-routing-settings` from `11ad502`. Report: [PHASE3_ROUTING_SETTINGS.md](PHASE3_ROUTING_SETTINGS.md). Evidence is simulated (virtual devices, Linux); physical checks are [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §15.

| ID | Requirement | Implementation | Test | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| P3-01 | One clearly accessible Settings button opening a professional configuration window | Header gear, Ctrl/Cmd+,, Esc; navigator panel with 13 categories | `testPhase3Settings` | Simulated | Implemented (in-window panel, not a separate OS window) |
| P3-02 | Reuse existing functionality; no duplicate configuration systems | Categories host the existing device, routing, monitor-mix, settings and advanced pages; new pages only where none existed | Review, `testPhase3Settings` | n/a | Implemented |
| P3-03 | Searchable, responsive, technical configuration separate from production workspaces; quick routing from channels | Search over names / descriptions / keywords; 864 / 1360 / 1700 layouts; Routing off the rail; "Routing settings…" on strips and tracks | `testPhase3Settings`, `testWorkspaceNavigation` | Simulated | Implemented |
| P3-04 | Universal devices: shared / separate I/O, input-only, output-only, internal, mono to multichannel, consoles, virtual, network; dynamic discovery | Layout derived from whatever the driver enables; no device rules | `testPhase3DeviceMatrix` (2-256 channels, both backend kinds, reconnection) | Simulated | Implemented; physical §15.2 pending |
| P3-05 | Editable input and output names | Existing per-device aliases plus Stereo pair names | `testPhase3ChannelLayout` | Simulated | Implemented |
| P3-06 | Dedicated hardware channel configuration to enable Mono channels and Stereo pairs | Input / Output Configuration pages, saved per device | `testPhase3ChannelLayout`, `testPhase3DeviceMatrix` | Simulated | Implemented |
| P3-07 | Normal routing shows Mono (Input 1) and Stereo (Input 1/2); no Input L/Mono + Input R/Stereo | One Source list on strips, tracks, Broadcast channels, input patch | `testPhase3StripRouting` | Simulated | Implemented |
| P3-08 | Custom nonconsecutive L / R under Advanced; only enabled valid sources in normal selectors | Advanced (custom pair) submenu / toggle; unlisted assignments shown as Current, never changed | `testPhase3ChannelLayout`, `testPhase3StripRouting` | Simulated | Implemented |
| P3-09 | Routing on Main and Broadcast channels, tracks, groups, buses, FX returns, masters; meaningful names; no raw indexes; physical / virtual / instrument / internal distinguished | Source and output lists with names and kinds; instruments labelled; outputs Stereo / Mono | `testPhase3StripRouting`, `testPhase3Outputs`, `testUniversalRouting` | Simulated | Implemented; UNI-IO-02 (instrument inputs at 256-271) open |
| P3-10 | Main and Broadcast Masters each with own output or No output; no LIVE, feed enable, arm / disarm, mandatory AUX or Broadcast 1/2/3 | Output Configuration master selectors; nothing reintroduced | `testPhase3Outputs`, `testIndependentMixers` | Simulated | Implemented |
| P3-11 | Buses route to their Master by default; advanced controls only when needed; keep reverb / delay sends; no flexible grouping | Simple bus view, Advanced routing toggle (auto when in use) | `testPhase3BusDefaults` | Simulated | Implemented |
| P3-12 | Keep approved compact strips and collapsed icon navigation; Settings opens / closes without interrupting audio; design previews | Strips unchanged; rail order only lost Routing; no device restart; 35 previews | `testPhase3Settings`, `--capture-settings` | Simulated | Implemented; previews awaiting owner review |
| P3-13 | Preserve safety: conflicts, feedback, recovery, isolation, recording, structural edit protection, latency measurement; no automatic assignment; no silent reroute | No audio-thread or safety code changed; lists never change routes | Full 138 groups | Simulated | Preserved |
| P3-14 | Performance: no added buffering; Broadcast latency isolated; low CPU / RAM; tests not weakened | No callback change; A/B benchmark; UI cost measured | Benchmarks, `testPhase2*`, `testPhase3Settings` | Simulated | Preserved; Phase 2 limitations open |
| P3-15 | Windows / macOS / Linux; 2-256 channels; keep 132 groups and add targeted tests | 138 groups; CI on three platforms | CI | Simulated | See report §8 |

## Phase 3 independent corrective audit (owner, 2026-12-15)

Branch `audit/phase3-independent` from `dc3f2a7`. Report: [PHASE3_INDEPENDENT_AUDIT.md](PHASE3_INDEPENDENT_AUDIT.md). All evidence is simulated; physical checks are in [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §16.

| ID | Owner requirement | Implementation | Test | Status |
| --- | --- | --- | --- | --- |
| P3A-R01 | Replace physical / virtual input indexing with stable, typed source identifiers | `SourceIdCore.h` / `SourceId.h`; engine resolves typed ids | `testP3ASourceIds` | Implemented (P3A-01) |
| P3A-R02 | No collisions between multichannel hardware, instruments and internal sources | Disjoint ranges for 4096 inputs and 16 rack sides | `testP3ALargeDeviceInstruments` | Implemented (P3A-01, P3A-05) |
| P3A-R03 | Virtual instruments routable to the independent Broadcast mixer | Broadcast source filter removed | `testP3AInstrumentBroadcast` | Implemented (P3A-03) |
| P3A-R04 | Preserve ids, assignments and compatibility across save, load and device changes | Legacy int + typed `*Id` attributes; presets `v2` / `v2t` | `testP3AProjectSourceIds`, `testP3ADeviceChanges` | Implemented (P3A-02); limitation P3A-LIM-01 |
| P3A-R05 | Verify mono, stereo, custom-pair and internal routing | Existing behaviour | `testPhase3StripRouting`, `--test-io` groups | Verified |
| P3A-R06 | Verify aliases, disabled channels, disconnected devices, reconnection | Existing behaviour | `testP3ADeviceChanges`, `testPhase3ChannelLayout` | Verified |
| P3A-R07 | No unintended feedback, output conflicts or signal leakage | Leakage above 256 inputs fixed; pair overlap refused | `testP3ALargeDeviceInstruments`, `testP3AInstrumentBroadcast` | Corrected / verified |
| P3A-R08 | Resizable, modeless Settings window without interrupting audio | Detach / Dock window | `testP3ASettingsWindow` | Implemented (P3A-08) |
| P3A-R09 | All 138 groups pass; targeted tests for every correction | 9 `testP3A*` groups | `--test-stems` 147/147 | Verified |
| P3A-R10 | Investigate PH2-01 and sandboxed plug-in deadline problems | Stage profile; adaptive helper budget | `testP3AStageProfile`, `testP3AHelperBudget` | Simulated root cause; open on show PC (P3A-10, P3A-12) |
| P3A-R11 | Profile the real-time engine; root causes, not average CPU | Per-stage, per-miss attribution | `--benchmark --profile` | Implemented |
| P3A-R12 | Better plug-in latency assessment before activation | Measured before publish; hold bypassed; cache | `testP3APluginLatency` | Implemented (P3A-11) |
| P3A-R13 | Complete traceability register; missing requirements explicit | This section | — | Done |
| P3A-R14 | Preserve Main, Broadcast and monitor independence | No change to the separation | `testP3AInstrumentBroadcast`, `testPhase2*` | Verified |
| P3A-R15 | Preserve project files and rollback branches; no test weakening; no Phase 4 recording; no merge to main; no release; no paid compute | Constraints followed | — | Complied |

### Missing or undefined owner requirements (not invented)

| ID | Question | What the audit did meanwhile |
| --- | --- | --- |
| P3A-M01 | Maximum number of device inputs / outputs | 4096 physical inputs per device configuration |
| P3A-M02 | Policy for ambiguous legacy integer routes (P3A-LIM-01) | Interactive project review per route, instrument fallback for headless reads |
| P3A-M03 | Settings window: remember position / size, always-on-top, multi-monitor | Not remembered; normal window |
| P3A-M04 | Scope and threshold of "hold before activation" | Main racks, Compensated mode, any latency that delays FOH |
| P3A-M05 | PH2-01 acceptance criteria (buffer sizes, run length, allowed misses, whether late dry helper blocks count) | Both reported |
| P3A-M06 | Do Broadcast counterparts of instrument channels follow Main sync modes? | Unchanged behaviour |
| P3A-M07 | Which "internal audio sources" beyond instruments and Main-shared | None added |
