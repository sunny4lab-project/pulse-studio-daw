# Development status

**2026-12-19 — Design Bridge** at `cbd0919`: Inter 3.19 bundled; Figma mean difference 1.04 Graphite, 0.79 Midnight, 0.69 Silver. Local build: ctest and ASIO passed; native groups 167/168 in the build run (`testTempoTransitions`), then 168/168 in four reruns of the same executable and with the bridge off ([evidence](evidence/design-bridge/README.md)).

**2026-12-18 — Design Bridge** at `5fa74e4`: Figma mean difference 1.28 Graphite, 1.03 Midnight, 0.93 Silver (was 1.76 / 1.51 / 1.76 at `b272bde`). Local build: ctest, ASIO and 168/168 native groups with the bridge on and off; performance within noise ([evidence](evidence/design-bridge/README.md)). Exe `ED6C733E...0C8E`. Submitted for Codex verification and owner approval.

**2026-12-18 — Design Bridge design freeze** at `b272bde` (owner rule: the Main Mixer exactly as Figma 4:60, nothing added or changed without approval). The seven differences listed at `18df710` now follow Figma (see [DESIGN_BRIDGE.md](DESIGN_BRIDGE.md#design-freeze-owner-2026-12-18)). Local build: ctest, ASIO and 168/168 native groups with the bridge on and off; click-to-engine probe 0 mismatches; Figma mean difference 3.88 → 1.76 (Graphite), edge overlap 89.9 → 96.2 %; CPU and callback timing unchanged ([evidence](evidence/design-bridge/README.md)). Exe `D0D12B77...69D7`. Waiting for Codex verification and owner approval before other screens.

**2026-12-18 — [Pulse Design Bridge](DESIGN_BRIDGE.md): Main Mixer proof of concept** on `claude/project-thread-gvv20s` at `18df710`, from `phase4a-approved-ui` `d2317e1`. A deterministic Figma-to-JUCE generator (`tools/design-bridge/generate.py`) turns the approved Figma snapshot into tokens, styles, original vectors and layout rules (`Source/UI/Generated`); the header, rail, channel and bus strips, compact Master, Sections menu and Inspector chrome draw from them on the same native components. `--design-bridge off` restores the earlier drawing. Local build: ctest, ASIO and 168/168 native groups with the bridge on and off; click-to-engine probe 0 mismatches; Figma mean difference 10.1 → 3.9 (Graphite), edge overlap 49 → 90 %; CPU, callback timing and memory within noise of `fa7dfb1` ([evidence](evidence/design-bridge/README.md)). Exe `CC6298A8...08A2`. No engine change. Not merged; Phase 4B not started; waiting for Codex verification and owner visual approval before other pages.

**2026-12-18 — Approved UI Figma pass** on `phase4a-approved-ui` at `fa7dfb1` ([the Figma pass](APPROVED_UI_IMPLEMENTATION.md#figma-pass-owner-brief-of-2026-12-18)): implements the Figma file as the specification. Plugin Manager origin groups (Native Stock / Third-Party, manufacturers, real counts, Built-in status), Figma header typography, Settings margins, Arrangement dock sample meters in captures, matrix at 1024 x 768 and 1440 x 900. Verified build: CTest, ASIO, native 168/168 (after a load-related timing failure in the script's own run, see the record), Phase 4A 19/19, approved UI passed. Exe SHA-256 `F5588BB516DEB249D4429F84D0BCB5A6F73F1C2D9BCE4B2112447FC4BF4E4FBA`, unsigned, no installer. Not merged; Phase 4B on hold.

**2026-12-17 — Approved UI corrective pass** on `phase4a-approved-ui` at `2d31fd1` ([the corrective pass](APPROVED_UI_IMPLEMENTATION.md#corrective-pass-owner-brief-after-review-of-428111c)): corrects the review findings against `428111c`. Main and Broadcast strips are the image's compact 483 px (about 225 px fader travel at 1672 x 941), bottom-aligned and never stretched; the Program Master is at strip proportions; the Inspector leaves only whole strips and matches the image's EQ and value layout; Sections, Plugin Manager, Arrangement and Live text match the images' sizes; the insert rack handle drags to reorder. Local Release x64 build: CTest, ASIO, native 168/168, Phase 4A 19/19. Owner visual approval and Codex Local verification are pending. Phase 4B stays on hold.

**2026-12-17 — Approved native UI implemented** on `phase4a-approved-ui` at `ba4f383` (implementation record and UI-001…083 table: [APPROVED_UI_IMPLEMENTATION.md](APPROVED_UI_IMPLEMENTATION.md)). It covers all 10 checkpoints: the shell and Sections menu; the Main and Broadcast mixers; Arrangement; the Inspector; Plugin Manager; Input / Output and Routing; Live Performance; the System / Midnight / Silver / Custom appearance; and consistency across the application. A clean Windows build passed CTest, ASIO, 168/168 native groups and 19/19 Phase 4A groups (exe `63C7B94D…F447EB`, unsigned, no installer). The 5-size, 3-scale capture matrix has a layout audit with 0 findings. Performance is within noise of `951eb99`. No engine or callback changes. Awaiting independent verification by Codex Local. Not merged into main. Phase 4B stays on hold and PH2-01 stays open.

**2026-12-17 — Owner-approved UI design lock:** [Mandatory native implementation contract and exact approved image files](../design/approved-ui/README.md). Branch `phase4a-approved-ui` begins at `36999dc` (source `951eb99`). Design assets and checklist only; no new native implementation, build, tests, CI or hardware acceptance. Claude Local implements and builds; Codex Local independently audits. Phase 4B remains on hold. PH2-01 remains open.

**2026-12-17** Phase 4A.1 follow-up at `951eb99` on `phase4a-ui-refinement`: the compact Main Master no longer shows LUFS, true peak or output text (expanded view only), master column 170 to 136 px, navigation starts collapsed. Clean build 167/167 native, 19/19 Phase 4A, CTest, ASIO; exe `6766CAEE...E99C`. No engine change; awaiting owner approval. [Report](PHASE4A1_MIXER_REFINEMENT.md)

**2026-12-17** [Phase 4A.1 Main Mixer visual correction](PHASE4A1_MIXER_REFINEMENT.md) on local branch `phase4a-ui-refinement` at `42a9e6e`, from `16e6f91`. Fader scale legibility, Mixer toolbar wrap at small sizes and high scaling, width buttons scoped to the Mixer, Design C bus alignment, new `testUiCorrection` group. Clean Windows build: 167/167 native, 19/19 Phase 4A, CTest, ASIO. Strip A stays the default until the owner chooses strip A or Design C. Broadcast Mixer and audio architecture unchanged; no hosted CI. Phase 4B stays paused (local commit `6f7395c` on `phase4b-multitrack-recording-transport`, unbuilt).

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — Requalification retained the period-change and shutdown fixes and added deadline, fallback and EQ tests. Both performance experiments were withdrawn. PH2-01 remains open.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

[Independent Phase 2 audit](PHASE2_INDEPENDENT_AUDIT.md) · `audit/phase2-independent` at `119d46b`. **Software NO-GO for unrestricted use.** The original Phase 2 report and CI describe the earlier checkpoint. PH2-01, show hardware, cross-platform requalification and the missing owner register remain open. Preserve both rollback branches and hold Phase 3.


## Earlier Phase 4A · unified Mixer and Arrangement tracks · 2026-12-15

Branch `phase4-recording-arrangement-integration` from `1f423ad`, report [Phase 4A unified Mixer and Arrangement tracks](PHASE4A_TRACKS.md). Windows show PC, synthetic devices: `--test-phase4a` 16/16; `--test-stems` 162/163 (TEST-ISO-01 only, same as `1f423ad` 146/147); intermittent once each in four full runs: `testMidiRecording`, `testSandboxProject` (both 5/5 isolated on this build and on `1f423ad`). Benchmarks: no change without arrangement playback; linked playback costs more than Arrangement-only playback (128 tracks: mean 33.6 % vs 26.4 % of the deadline). Evidence: [evidence/phase4a](evidence/phase4a). Software only; PH2-01 open; hardware NO-GO.

## Build identification and Git sync · 2026-12-15

Branch `claude/project-thread-l8qvjo` from the audited checkpoint `1f423ad` (no product behaviour change). Sync check: all remote branches and tags fetched; every development line is an ancestor of `1f423ad` or integrated under another id (phase 9, universal routing, UI probe, channel-count fix); the only Codex-authored commit (`de1705a`) and the owner commits through `97d0918` are in `1f423ad`; `copilot-source-export-v0.9.2` is a v0.9.2 text export, not a correction. Local uncommitted Phase 11 / 12 show-PC reports in the main clone (`docs/PHASE11_QUALIFICATION.md`, `docs/acceptance/`) were left in place, not pushed.

Local Windows build of `ef348c0` (DESKTOP-12KUPVM, VS 2022 MSVC 19.44, `/MT`, JUCE 8.0.11, `tools/build-windows.ps1`): CTest passed; `--test-asio` passed; `--test-stems` 146/147, failed `testUnifiedMixer` (TEST-ISO-01, also fails at `1f423ad` on this PC); `--build-info` reported `ef348c0c29f64aed55bc47a2dca06b9b9b61effb`, not modified, built 2026-12-15T16:57:49Z, 0.29.0-rc2. Executable SHA-256 `C666F67935F13A697B962B352748B3E4DB96D0A4A2268E173CE621FAF0794089`. Installer not built locally (no Inno Setup on this PC); installer SHA-256 comes from CI. Hardware: not exercised. CI: pending for the pushed SHA.

## Phase 3 independent corrective audit · 2026-12-15

Branch `audit/phase3-independent` from `dc3f2a7` (with owner commit `6b9b571`). Defects P3A-01..12 and the corrections are in [PHASE3_INDEPENDENT_AUDIT.md](PHASE3_INDEPENDENT_AUDIT.md). Linux VM: baseline 138/138 at `dc3f2a7`; audit `913f9af` `--test-stems` **147/147**, `--test-phase3-audit` 9/9, CTest pass. CI run 49440463911 at `913f9af` green Windows / macOS / Ubuntu, 147/147 each (push run 49440450567: one intermittent Ubuntu `testControlRoom` failure). Evidence: [evidence/phase3-audit/](evidence/phase3-audit/). The earlier software GO has been superseded by the follow-up. Hardware and production: NO-GO (Phase 1-3 physical acceptance, PH2-01, signing open). Simulated only.

## Phase 3 · universal routing and Settings · 2026-12-14

Branch `phase3-universal-routing-settings` from `11ad502`. Linux VM: baseline 132/132 at 11ad502; Phase 3 `--test-stems` 138/138, `--test-phase3` 6/6, CTest pass, `--capture-settings` 35 images. Benchmarks A/B in [evidence/phase3/ab.txt](evidence/phase3/ab.txt): no audio-thread change, differences within VM noise. CI run [49402064629](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49402064629) at `574296c`: Windows, macOS and Ubuntu green, 138/138 native groups on each (all six `testPhase3*` pass on all three). Earlier run [49398015972](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49398015972) at `3476194` also green. Windows test installer (unsigned) SHA256 `4D002956C2CB76FB89D7CCFF78B1155B9CBEE2393D33B735D4034AF8E351AFA8`, executable `0C2CA29F073715FFF1020F17707F760C731A2A359E77523734966520A4BE40B5`. This is a test build, not a release. Simulated only; no hardware.

## Audit baseline · 2026-11-30

Source reviewed at `0d28fb1806ed113b2662c7edf62a19c69cf7f90d` on `feature/exact-ui-broadcast-console`. This checkout has no tracked `AGENTS.md` or `PROJECT_HANDOFF.md`. The project-specific handoff is distributed across the README files, [native overhaul status](../design/NATIVE_OVERHAUL_STATUS.md), [UI parity contract](../design/UI_PARITY.md), and [arrangement and mixer refinement](ARRANGEMENT_MIXER_REFINEMENT.md).

## Verification

| Check | Actual result |
| --- | --- |
| Windows x64 CMake configure and Release build | Blocked. The fallback NMake generator rejected `-A x64` and CMake found no Visual Studio 2022 instance when explicitly selecting that generator. Compilation never started. |
| CTest against this checkout | Attempted after configure failed. No tests were registered in the build tree. |
| Installed Pulse Studio 0.28.0, `--test-asio` | Exit 0. Verifies backend registration in that binary. |
| Installed Pulse Studio 0.28.0, `--test-stems` | Exit 0. All 12 reported groups passed, covering stems, output mixes, production, project recall, mixer topology, device policy, consolidated behavior, track recording, timeline, music, production upgrades and plugin scanning. |
| Installed Pulse Studio 0.28.0, `--capture-ui` | Exit 0. Generated 18 images at 864 px, 18 at 1360 px, and three mixer samples. Generated zero at 1700 px. Visual design approval remains pending. |
| Hosted Actions, macOS/Linux, Windows installer | Unverified for this revision. The PR-triggered workflow lookup returned no runs for the baseline SHA. |

The installed executable has no confirmed source SHA. Its results apply only to that executable. No feature is marked complete against the checkout.

## Source findings

- The native C++17 app uses JUCE 8.0.11, with device, mixer, arrangement, recording, plugin and project paths in `Source/`. CMake defines the DSP test executable. The Windows Actions job also checks startup, ASIO registration, the application’s native regression groups, UI capture, and Inno Setup compilation.
- Source contains a pinned master strip, insert names and bypass indicators, adjustable arrangement lanes, broadcast processing and physical output controls. These need current-build verification. Mixer insert shortcuts open the rack. Dedicated arrangement-track strips and deeper browser and inspector integration remain pending.
- File-backed timeline thumbnails are bounded and processed asynchronously. Third-party effects run inside the live process and callback, so their CPU, memory and timing impact remains unmeasured. The app has deadline counters for those measurements.
- CI references actions by major-version tags and has no explicit workflow token permissions. Dependencies and plugin/project input handling still need a full defensive review. No vulnerability is confirmed by these observations.
- The Windows installer script requires an elevated install and contains no signing configuration. Build output, clean install, launch, upgrade, uninstall, and compatibility checks remain pending.
- Hardware acceptance is pending on the show's own audio interface(s) (any compatible driver; WING, Dante DVS and Focusrite are optional reference devices, not requirements), FOH and broadcast isolation, physical stereo return and A/V sync, licensed plugin chains, true-peak measurement, and CPU/RAM and callback deadline testing. Use the [hardware checklist](HARDWARE_ACCEPTANCE.md).

## Changes under verification

### Phase 1 hosted result · 2026-12-01

GitHub Actions run [46589276445](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46589276445) passed on Windows, macOS, and Ubuntu at `de1705a1d9b4265ff03d9d53bf793a417480a6eb`. All three ran CTest. Windows also passed startup, ASIO registration, native regression, required UI captures at 864, 1360, and 1700 px, and installer payload and uninstall validation. The run publishes JUnit reports, native logs, screenshots, and a Windows installer manifest carrying source and executable hashes. Physical audio and exact design parity remain separate checks.

### Phase 2 changes

- Phase 2A moves timeline gain, pan, mute, and solo to lock-free parameter storage. The render thread applies 480-frame ramps to the summed stereo track while playback continues. The existing read-ahead buffer affects when edits become audible and when meter values appear. Transport and structural edits retain their existing guarded paths.
- Regressions cover gain and pan changes across consecutive render blocks, mute and solo transitions, bounded sample steps, continuous cursor position, overlapping clips, mixer synchronization while LIVE is flagged, and project recall of updated mixer values.
- Each timeline strip has two smoothed post-fader sends into the existing master reverb and delay returns. The returns still use their existing enable switch. Project files persist the sends, with zero defaults for older sessions. Offline timeline export retains its dry path.
- Automated tracks expose a live gain trim and pan offset over the existing curves, with neutral defaults for older projects. Regression tests cover signal changes and persistence of the trims and sends. Editing envelope points while playing is implemented (`testLiveAutomationEdit`). Send delay compensation is verified end to end (`testSendCompensation`).
- Playback-safe controls passed CI at [62bd5fe](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46600896033), and automation trims and sends passed the Windows, macOS and Ubuntu matrix at [4b5a347](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46602007972).
- Phase 2B adds dedicated stereo track FX. Structural changes suspend the idle timeline reader before changing plugin ownership. Process exceptions return dry signal and mark the track rack bypassed. Projects use format 10 for track plugin state and still load previous versions. Dry export retains its existing route.
- In compensated mode the timeline aligns track signals to the longest planned track rack before bus routing. The engine includes that latency in its downstream alignment plan, including the direct track send returns. Delayed effects are skipped in low-latency mode. Zero-latency bypass crossfades during playback. The first rack commit failed to compile because of an invalid preset-handler edit. The follow-up fixes it and adds synthetic alignment and bypass tests.
- Plugin-parameter automation, out-of-process crash isolation, and third-party plugin state acceptance remain open. Physical device timing and load measurements are separate from synthetic alignment results.
- Native regressions exercise the selected strip's Track FX shortcut and use an in-process test format to save and reload a synthetic plugin's state, latency, bypass and rack position.
- Revision `aa0d2f9437435210f972edead6927cb0b1f9c364` passed [Windows, macOS and Ubuntu CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46604194140). Windows passed all 13 native groups, installer verification and the three capture sizes. Checked the native Arrangement captures against the existing visual reference work. Full design parity and exhaustively exercising every context menu remain separate acceptance work.

### Figma GUI overhaul

- The approved page contains 12 wide frames. The first native pass adopts the palette, the 220 px wide navigation rail, the 58 px studio bar, the 78 px transport and the 32 px status bar. Existing JUCE navigation, menus, DSP and Broadcast control bindings are retained.
- Arrangement adopts the reference track-number column, header, clip and playhead styling. The library uses a vertical category list at the wide size and compact filters when space is limited.
- Revision `3c42f0653523d8c181ab4bbbb21a5f0023b7b11d` passed the Windows, macOS and Ubuntu Release matrix with CTest 1/1 and native regressions 13/13 on each. Reviewed the Windows Arrangement renders against Figma and the preceding native revision at 864×648, 1360×800 and 1700×1000. The wide shell geometry matched the reference measurements. The capture exposed remaining differences in transport information and navigation footer, the wide library categories, track header actions, device, fader and spectrum areas, and the independent Broadcast body. The original Figma frames use preview session data. The native captures retain real engine bindings and show their offline states. [CI and the 60 PNG captures](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46676348460)
- Library opens by default in wide Arrangement only, matching the approved frame inventory. Files still opens it in every workspace and Broadcast retains its own Browser shortcut.
- The next pass adds keyboard-focusable live Mute and Solo actions in Arrangement headers, a larger wide transport readout and project block, and the recessed fader bed and two live insert rows for wide timeline mixer strips. Meter changes invalidate the meter bounds and selection changes invalidate the strip. Engineering performance needs a separate measured comparison.
- Windows and Ubuntu built `a77eeb3` but the native regression caught an incorrect rack identifier from the second timeline insert row. Both rows now use the existing dedicated track rack callback. [Failed native run](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46680223843)
- Remaining visual acceptance includes Inter typography, approved icon assets, the studio menu and project hierarchy, complete Arrangement tools, device and master panels, clip and meter proportions, and the per-workspace body layouts. Broadcast keeps its independent operating console while its presentation is reconciled with the simpler Figma frame.

### Phase 3 isolation

- Explicit broadcast input patches have their own rendering path if the configured FOH output pair is missing. AUX 1 still requires a valid separate pair and explicit arming. A global device fault still silences output. FOH-following broadcast sources still depend on the house path.
- The synthetic output regression removes the FOH output pointers while preserving AUX 1, verifies both broadcast channels, then restores FOH and changes its master, trim, input and pan. The broadcast signal must remain unchanged.
- Broadcast Add Channel creates independent muted tracks with their own hardware patch and bus, fader, pan, mute, solo, colour and automation role. Legacy links remain available in the broadcast workspace. Project format 11 stores the new inventory and restores it disarmed. Scenes include the new tracks and their solo state. Native regressions exercise track creation via the GUI, FOH deletion with a dedicated broadcast path, and standalone broadcast project recall.
- The first independent-inventory build failed because the legacy follow-mixer meter still read a field from the old channel type. The follow-up corrects that lookup and adds independent zero-latency FX for each dedicated broadcast track and all ten broadcast buses. Version 12 persists their plugin state. Synthetic tests verify FOH output stays unchanged when those effects are added, and verify track/bus plugin-state recall.
- Revision `6044f33e4b1d7385f003a0a57983939de086e5b5` passed the [Windows, Ubuntu and macOS matrix](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46607897959), including the native synthetic FX and recall tests on Windows.
- Broadcast buses have smoothed post-fader reverb and delay sends into a separate return processor before the broadcast master EQ. Return levels and sends are project-persistent. Returns initialize with audio stopped and never arm AUX 1. Dedicated-only scenes retain track matching after FOH inventory changes, and recall the broadcast bus and master mix levels without changing routes or safety arming. Synthetic tests exercise both the wet signal and scene recall.
- Revision `6e7ec7aa0a05bd2f6daa19d9678e42ab2e8ce322` passed the [Windows, Ubuntu and macOS matrix](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46608773797), including Windows native wet-signal isolation and scene recall tests.
- Dedicated Broadcast track context menus open post-fader reverb and delay sends. Sends use the broadcast-only return buffers and are stored in projects and scenes. Older projects default to zero and older scenes leave those settings alone. At revision `e5ed91943143b95b0536d5659cd2059b279b17ce`, macOS and Ubuntu passed their build and CTest jobs. Windows built and its native output-mix test failed on an incorrect track-send expectation. The revised stereo assertion accounts for the send branching before the bus insert and fader. [Track-send CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46610500967)
- Assisted Broadcast mode now shows a role- and profile-based gain suggestion from the selected track's measured signal. The operator applies it explicitly. Manual mode is the default, and the existing Autonomous and Hybrid modes remain opt-in. The Windows native regression verifies it leaves the FOH fader unchanged. Windows and Ubuntu passed at revision `66ec0af780ecbd198dba79f88cb663c40734398f`. macOS was still queued when the track-send follow-up was ready. [Assisted-mode CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46609580274)
- Exact source revision `c051d04b6a7238ae5226f4a54816a6462da5d28a` passed Release builds, CTest (1/1 each), and the native suite (13/13 each) on Windows x64, macOS ARM64 and Ubuntu x64. Coverage includes broadcast track and bus sends, FOH isolation, project and scene recall, and applying an Assisted gain suggestion. Windows also passed startup, ASIO backend, snapshot capture, installer payload hash and uninstall checks. Arrangement captures measure 864×648, 1360×800 and 1700×1000. Hardware acceptance and full visual parity remain open. [Exact-source CI and artifacts](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46611417454)
- Broadcast true-peak monitoring now measures the delivered stereo output after the master fader and A/V delay, alongside the existing K-weighted loudness meter. The Broadcast loudness meter skips its redundant cubic peak estimate. The native regression exercises the delay fill, output gain and peak reset on disarm.
- Broadcast Setup exposes project-persistent cut and boost limits for Assisted, Autonomous and Hybrid gain changes. Assisted gain undo is scoped to the selected track and is invalidated by manual fader changes or scene recall. Continuous autonomous rides still use the existing lock and history controls.
- At `9d7bb7a2df7fe3c49272d939a1429e622c1bb60c`, Windows and Ubuntu passed Release builds, CTest and all 13 native regression groups. The native output test verifies that the Broadcast peak stays at zero while the A/V delay fills, follows the output fader and resets on disarm. The workspace test verifies gain limits and Assisted undo without changing FOH. Windows also passed installer verification. Check the linked run for the macOS result. [Exact-source CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46671160332)
- Real third-party plugin and physical-device behavior still need acceptance. Additional stereo destinations and standardized loudness and true-peak conformance remain open.

- Arrangement and Mixer share a timeline strip bank. The hardware console remains accessible from both views. Gain, pan, mute and solo commit into the existing timeline model while audio is idle. Tracks with gain or pan automation show that the corresponding manual control is unavailable.
- Each stereo strip meter measures the summed track signal before destination effects, including overlaps. Timeline-only views reserve space for those strips and the master. The FX shortcut opens the assigned bus or master insert rack. Dedicated inserts per timeline track remain open.
- Native tests exercise the linked strip controls and verify rendered stereo meter readings. Capture mode produces populated Arrangement screenshots at all three widths.
- The first linked-mixer commit `d6a74582f0c1efbf57c1411942be01bc6187e829` passed the [Windows, macOS, and Ubuntu matrix](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46595443065), including all 13 Windows native groups. Inspected populated images at 864×648 and 1700×1000 and checked dimensions of the third capture. The follow-up [run 46596549036](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46596549036) compiled on all three platforms. Windows caught reuse of the original timeline output buffer by the overlap test. The test now uses its own buffer.
- Corrected revision `3bcc0f1d11ff585f659398e44ef7e7f69a96fb97` passed the [matrix](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46597471280), with all 13 Windows native groups, installer validation, and populated captures at 864×648, 1360×800 and 1700×1000. The linked bank now adjusts strip widths within a bounded range so more channels fit at a narrow size and wider dashboards use the available space.

- Added a live Audio Devices summary below the Arrangement asset browser and a post-master spectrum in the mixer at wider layouts. The audio callback only copies an on-demand stereo frame. FFT processing runs on the UI thread.
- Routed Broadcast Patch / I/O to Routing Matrix, which contains input patch and output tabs, and kept the Arrangement timeline visible when mixer Details is enabled.
- Added a CTest regression for frame assembly, sample-rate changes, stereo preservation, and consumer handoff.
- Added native regression checks for all 16 workspace navigation handlers across three capture sizes and three sidebar modes, the Broadcast routing shortcut, Arrangement Details, and stereo spectrum capture from the actual master output. Wide captures now use expanded navigation for design comparison.
- Restored expanded, compact, and hidden monitor visibility in the six monitoring workspaces. The native navigation regression also exercises these three sizes.
- The first Phase 2 run [46590430556](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46590430556) passed on all three platforms at `86dfd7762ccda4de14f08693ec1e568c993aa473`. Checked the exact-run images against Arrangement frame 2:2 and the HTML reference. The audio-device card and offline spectrum are visible in the wide Arrangement capture. The native inspector and instrument-linked mixer layout still differ from the reference. Verified the dimensions of all 54 workspace images and found the three mixer samples present.
- Run [46591750102](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46591750102) passed Windows, macOS, and Ubuntu at `dd86637b745ebc67cec151c1667206e0998520bd`. All 13 Windows native groups passed. Checked 18 workspace PNGs at each required size and distinct hashes for the three mixer monitor snapshots. The runner also verified the installer payload and uninstall.
- Arrangement track headers now offer Mute and Solo for a committed timeline while audio is idle. The menu preserves the lane layout and ignores stale selections after project changes. Full track-linked mixer strips and per-control acceptance remain open.

- The arrangement Delete dialog retains the original track and clip and cancels if the arrangement model is replaced while confirmation is pending. Native GUI regression is pending.
- Windows CI now requires all 18 UI captures at 1700 px as well as the existing two widths. Hosted verification is pending.
- CI now writes revision and workflow provenance, retains CTest JUnit output, and checks the installed Windows executable hash and uninstall before uploading the installer. The hosted workflow has yet to run with these changes.
- Comparing the installed binary’s Arrangement capture against Figma frame 2:2 showed a different shell and mixer layout, with no separate device panel or master spectrum. The HTML reference marks simulated actions and audio data as design-only. Exact-revision visual comparison and per-control acceptance remain open. See [the issue register](KNOWN_ISSUES.md).

### Navigation correction · 2026-12-05

- Removed numeric workspace prefixes in the full native rail, grouped all 16 existing workspaces by task, moved Dashboard and Mixer into Studio, reduced vertical spacing, and muted the scrollbar. Added selected-item reveal and keyboard-focus styling. Workspace dispatch IDs and audio paths remain unchanged.
- Extended the native navigation test to require exact unnumbered names, nonempty bounds and active state. Source review only; compilation, native tests, screenshots and operator approval remain pending. Hosted CI is intentionally skipped to avoid unauthorized compute while Codex may have local changes.

- Follow-up: implemented independently collapsible navigation groups, keyboard-accessible headings, chevron states, active-group indication, compact-mode access to every shortcut, and local group-state persistence. Extended native navigation coverage to exercise the actual group callbacks at all three window sizes. No DSP changes. Exact-revision build, runtime regression and visual acceptance remain pending; hosted CI skipped.

- Operator selected Option B (Professional Console). Added a shared native vector icon vocabulary for all 16 workspaces, matching full and compact rail icons, restrained active indicators and accessible workspace names. Engineering now groups Plugin Manager, AI Engineer and Routing Matrix. Collapse persistence is retained. Extended the existing navigation regression to validate workspace identity and labels in compact mode. Exact-revision compilation and screenshots remain pending; hosted CI deliberately skipped.

- Operator corrected the sidebar approval to Option C (Control Room); supersedes Option B. Native grouped card surfaces, category icons and active-session card with real audio-engine status added. Broadcast input strips revised to wider 133px controls, minimum 420px height, rotary pan, relocated FX access, tall fader bed and stereo meters. Existing audio callbacks and independent routing remain unchanged. Added geometry assertions to Broadcast native regression. Compilation and visual acceptance pending; hosted CI skipped.

- Broadcast strip footer correction: removed ambiguous one-letter captions, adopted a scoped compact rectangular control style, differentiated muted/solo/lock states, kept the peak readout independent of manual hold and retained Select and Inserts above the fader. Extended native geometry assertions for the five controls. Source review only; compile, interaction and native visual checks pending. Hosted CI skipped to conserve compute.

### Performance baseline · 2026-12-07 (PERF-01)

Run with `"Pulse Studio" --benchmark [--seconds=60] [--channels=32] [--block=256] [--rate=48000] [--plugins=N] [--gate]`. It writes `PulseStudio-benchmark.json`. `--gate` exits 1 if p99 is above 50% of the deadline, any callback is over the deadline, resident memory grows more than 4 MB, or output is non-finite.

Measured locally on branch `backend-markers` (Linux, Intel Xeon 2.1 GHz, 2 logical cores, Release, 256 samples at 48 kHz, 30 s of audio, 32 channels with HPF, EQ, dynamics, de-esser, bus sends, limiter and mix analysis):

| Load | mean | p50 | p95 | p99 | p99.9 | max | over deadline | RSS growth |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| No plugins | 6.2% | 5.9% | 8.4% | 9.2% | 10.1% | 15.2% | 0 | 0.09 MB |
| 1 synthetic plugin per channel | 6.7% | 6.3% | 9.4% | 10.3% | 38.5% | 62.9% | 0 | 0.09 MB |

Percentages are callback time as a share of the buffer deadline. The engine ran about 11–12× faster than real time. UI main-thread CPU with this branch (Xvfb, 1700×1000): 0.25–1.0% idle on every page; 3.3–3.5% on Mixer and 5.4% on AI Engineer with a live test tone. These are compute costs on one machine. Driver, real-plugin and dropout behaviour still need the hardware checklist.

### Cross-platform CI · 2026-12-07

[Run 47927686472](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/47927686472) at `0ca0d22` (branch `plugin-automation-isolation`) passed Release builds, CTest and all 20 native groups on Windows (AMD EPYC 7763), macOS 26 (Apple M1, virtual) and Ubuntu 24.04. Windows also passed startup, the ASIO check, UI captures and the installer install/uninstall check. Fixes needed on the way:

- Windows build: `<windows.h>` reached `Main.cpp` through the benchmark header (global `Rectangle` and the `min`/`max` macros). OS calls now live only in `Source/Platform.cpp`.
- Windows sandbox waits: timed `WaitForSingleObject` rounds up to the timer tick (up to 15.6 ms), so the audio side yield-spins through the last 20 ms instead.
- macOS sandbox waits: `os_sync_wait_on_address` (macOS 14.4+) replaces sleep-based waiting. Older systems use bounded sleeps.
- Native timing checks use the median of 5 blocks and log the measured waits.

Measured on the hosted runners:

| | Hung sandbox block (budget 2.67 ms, block 5.33 ms) | Two hung in one callback (budget 3.73 ms) | Benchmark 32 ch, 1 plugin/ch: p99 / max / misses / RSS growth |
| --- | --- | --- | --- |
| Windows | 2.67–2.68 ms | 3.73–3.74 ms | 12.6% / 14.0% / 0 / +0.02 MB |
| macOS (virtual M1) | 3.1–4.2 ms | 3.8–4.1 ms | 42.9% / 2181% / 11 of 3750 / −2.3 MB |
| Linux (local) | 2.74–2.76 ms | 3.82–3.85 ms | 10.3% / 62.9% / 0 / +0.09 MB |

On the macOS VM, timed wake-ups overshoot by up to about 1.5 ms. That stays inside the block deadline, but the benchmark recorded 11 deadline misses from multi-millisecond stalls. These come from the shared virtual machine, where the benchmark thread has no realtime priority, but they must be re-measured on physical Mac hardware before macOS is used live.

### Show readiness and release candidate · 2026-12-08 (branch `show-readiness`, PR #5)

Implemented on this branch and covered by native groups (all with synthetic signals and synthetic plugins): send delay compensation (`testSendCompensation`), playback-safe automation editing (`testLiveAutomationEdit`), crash-safe Arrangement track effects (`testSandboxTimeline`), per-channel FFT (`testAiSpectrum`), recording round trip (`testRecordingRoundTrip`), scenes saved with the project and checked after reopening (`testScenePersistence`), Broadcast 2 and 3 output destinations (`testBroadcastCopies`), crash-safe live instrument (`testSandboxInstrument`), overdub of sustain, pitch bend and controllers (`testLiveInstrument`). Universal hardware acceptance: any interface and driver qualifies; WING, Dante and Focusrite are optional references.

CI failures found and fixed on the way (test limits unchanged):

| Run | Revision | Failure | Cause and fix |
| --- | --- | --- | --- |
| 47983845962 (PR) | `d952969` | macOS hung-helper waits 3.4–5.7 ms against a 2.67 ms budget | Timed `os_sync` waits and yields overslept. Final stretch now spins (`c1c4a23`, `de88aa4`). |
| 47994145195 | `de88aa4` | Windows build | MSVC did not capture a `constexpr` in a lambda (`1f1ca93`). |
| 47997692760 (push) | `e774b82` | Windows `testLiveInstrument`: note-off 511 samples early | When the transport waited for its read-ahead, the live instrument still advanced. The engine now owns the read-ahead and tells the instrument before rendering whether the transport will hold; notes ending in a catch-up window are found (`9d09163`). Locally under heavy CPU load: 10 failures in 12 runs before, 0 in 40 after. |
| 48002981751 (PR) | `9d09163` | macOS `testSandboxInstrument`: one 6.52 ms callback when the helper crashed | Locally up to 22 ms, all inside the response wait. Linux: a timed futex wait on the shared mapping stalls while the other process exits, so precise waits spin through the last 5 ms. The test now measures on an audio-priority thread, as a device callback runs (`a2c6e40`). |

**Result at `a2c6e40`** – push run [48005774161](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48005774161) and PR run [48005783457](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48005783457): Windows, macOS and Ubuntu passed the Release build, CTest and all 31 native groups; Windows passed startup, ASIO, captures, install, upgrade over a running copy, rollback (0.29.0.1 → 0.29.0) and uninstall; the Ubuntu `.deb` and macOS `.dmg` passed install, upgrade, rollback and uninstall with the payload hash checked at each step.

| Measured on hosted runners at `a2c6e40` | Windows | macOS (virtual M1) | Ubuntu 24.04 |
| --- | --- | --- | --- |
| Crashing instrument, worst callback (limit 4.8 ms) | 2.69 ms | 2.77–2.83 ms | 2.69–2.70 ms (realtime not permitted; highest priority) |
| Hung helper waits, budget 2.67 ms (median of 5 must pass) | 2.67 ms | 2.68–2.72 ms; one push run had two outliers (9.3 and 51.8 ms) | 2.67–2.68 ms |
| Arrangement notes on the live instrument vs expected sample | exact | within 1 sample | exact |

The macOS outliers come from the shared virtual machine; re-measure on a physical Mac before using macOS live (OUTSTANDING.md).

### Release candidate 0.29.0 rc1 · 2026-12-08 (branch `release-candidate`)

**Qualified revision `198fd4136e7f3a4290bd9d5264d8592aa07760f1`**, run [48011772762](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48011772762). Integration: PRs #2, #3, #4 and #5 merged in that order into `corrective-audit` (`ab00aa8`, tree identical to `show-readiness`), then `release-candidate` was created from it; after that, two commits: diagnostics and device-like scheduling for the crash test (`d1919c0`, `300124e`) and release notes (`198fd41`). PR #1 (older v0.2 alpha line) was not merged: its head is already an ancestor of the release candidate. No branches were deleted.

| Platform | Build, CTest, native groups | Packaging check | Artifact SHA-256 (this run only) |
| --- | --- | --- | --- |
| Windows (windows-latest) | Passed; 31/31 groups | Install with payload hash, upgrade over a running copy, rollback 0.29.0.1 → 0.29.0, uninstall: passed | `PulseStudio-Setup.exe` F434D95A09D8F2A536B292829598CD7BEBE21DB0BA3FB503C3FD6A30F408F9D9; `Pulse Studio.exe` 1C80461F874D8C1F4AB2C8AB81E9D7829BB80303489FAA140486F5B6C580842D |
| macOS (macos-latest, virtual M1) | Passed; 31/31 groups | Install, upgrade, rollback, removal: passed | `PulseStudio-0.29.0-macOS.dmg` E7E490F569D15B09775102393C926778DFF6BD31DCD544369FEB53862A37DBC3; executable B1AD78DD9FBE558C594B4315E0C84B9B12BDA6EDC8BB46E310E3161F9DE521E1 |
| Ubuntu 24.04 | Passed; 31/31 groups | Install, upgrade, rollback, removal: passed | `pulse-studio_0.29.0_amd64.deb` 9E8E4E4C7655B054DCBA796181821C2732897244D40526CCC2F11344ABD54E1A; executable 1854C1FB401A85AF8C55EE0A10B8402118C37D4B328AE9175A9974FB053B502E |

All packages are unsigned (`code_signed: false`). Each artifact carries `build.json` with the source SHA, run, attempt, runner and these hashes.

**Open timing observation (macOS VM).** At `ab00aa8` the corrective-audit push run 48007185471 failed `testSandboxInstrument` on macOS with one 5.05 ms callback at the moment the instrument helper crashed (limit 4.8 ms); the release-candidate run of the same SHA (48007202768) passed. Diagnostics added since show the time is spent inside the bounded spin for the helper's reply, so the thread was not running; the test now runs on a thread scheduled like a device callback (period = block). Four further hosted runs passed (worst 2.69–3.26 ms). The limit was not changed. Treat crash-moment timing on macOS as unqualified until measured on a physical Mac.

### Release candidate 0.29.0 rc2 · 2026-12-08 (branch `rc2`, on `online-update` 65c1750)

PR #6 (online update) passed Windows, macOS and Ubuntu CI at `65c175014e211da277393f16fb5f7ff35bafee7e`; it is prepared for integration into `release-candidate` but not merged (merging needs the owner's authorization). rc2 builds on it:

| Commit | Change | Local evidence (Ubuntu, Xvfb) |
| --- | --- | --- |
| `eef94a8` | Tempo-aware transitions (tempo map, project format 16) | `testTempoTransitions`, `testCueLaunch`, `testSessionMarkers`, DSP tests |
| `8a43fee` | Broadcast automation: pan, buses, master, lane editor | `testBroadcastAutomation`, DSP tests |
| `ee87f0a` | Instrument rack (8 independent crash-safe instruments) | `testInstrumentRack`, `testLiveInstrument`, `testSandboxInstrument` |
| `c861672` | Arrangement context menus, shortcuts, undo | `testArrangementContextMenus` |
| `cb00121` | AI Control Room commands | `testAiControlRoom`, DSP `testMixCommands` |
| `4a58588` | UI parity with the eleven outstanding frames | `--capture-ui` at 864, 1360 and 1700 px |

Full local native suite: 36/36 groups passed; CTest passed.

**Qualified revision `4a3050eaa7d1032105ec406c9632eaf52d6713ab`**, run [48186606400](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48186606400) (push to `rc2`):

| Platform | Build, CTest, native groups | Packaging check | Artifact SHA-256 (this run only) |
| --- | --- | --- | --- |
| Windows (windows-latest) | Passed; 36/36 groups | Install, upgrade in place, rollback to release, uninstall: passed | `PulseStudio-Setup.exe` A8FDE1F509A1DFE0BCFEC23A6580051FD36919476B98937AEFDFEE3EFBDE92B8; `Pulse Studio.exe` 583E734CED62E024317A23A181A333A593BB80279C8C8A8EA8367546A6C195B1 |
| macOS (macos-latest, virtual M1) | Passed; 36/36 groups | Install, upgrade, rollback, removal: passed | `PulseStudio-0.29.0-macOS.dmg` 345FE4D3EB66616E46DC66E980BE95409D15E44F069D20E7A25BB097AC71B06F; executable 53D4C5167B0AEE3142A365C585A174E972A1313619DDB1048DC7430AD15631FD |
| Ubuntu 24.04 | Passed; 36/36 groups | Install, upgrade, rollback, removal: passed | `pulse-studio_0.29.0~rc2_amd64.deb` B1FF75603A8822704998DCEDCB8846AFF3285B6162BEC529F22C4FB666B84ECB; executable BB73D38DA2785C341753B497B703A90FFEC9F89ADE5394D01D85F949E9F5E996 |

Hashes were read from the run's job logs (the build.json manifests inside the artifacts carry the same values). Packages are unsigned. Rollback packages: rc1 from run [48011772762](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48011772762) (`198fd41`) and 0.28.0. Artifacts expire with the run's retention period; download and archive them before then. Nothing was tagged or published.

**Requalified at `30e9034` with the remaining software acceptance work**, run [48191498663](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48191498663): `2b39a98` plugin scanning test (PLUG-01), mixer controls test (MIX-01), `testArrangementControls` (UI-02), `30e9034` output spectrum styling (UI-04).

| Platform | Native groups | Packaging check | Artifact SHA-256 (this run only) |
| --- | --- | --- | --- |
| Windows | 39/39 passed | Install, upgrade in place, rollback to release, uninstall: passed | `PulseStudio-Setup.exe` 77DF81A10457878DDDA2BE876A104B17070F2C52A8996018304EBCB7FE2A30AC; `Pulse Studio.exe` D16E5AF109461A0CCBECA40FB54DEF8E144B0030A5D348ED7B940FAA5FD88C33 |
| macOS (virtual M1) | 39/39 passed | Install, upgrade, rollback, removal: passed | `PulseStudio-0.29.0-macOS.dmg` AFD5E25DCE85E78FE1AA60A214365EFFA5B2AD533DE4AD62CCC5ECA9B5AABD1B; executable 7214CD1A5A3CDA9CAE58CA356B15757D46CF1EAFFB6C24728F05C1FD02080AF7 |
| Ubuntu 24.04 | 39/39 passed | Install, upgrade, rollback, removal: passed | `pulse-studio_0.29.0~rc2_amd64.deb` 5B108DADE61CA00DC171AEFB4748F8A8B41D610D5E66BB3AE8CEA389872F2391; executable 21C476B5870690AE321D813F3A0B176F67927FE6DA1CE8BBAAB70963A929A277 |

This run's packages supersede those of run 48186606400 as the rc2 candidate. Unsigned; nothing tagged or published.

**Requalified at `fb2e5cd`** (keyboard-operated ruler, MIDI input latency measurement), run [48216507845](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48216507845): 40/40 native groups and the package checks passed on all three platforms.

| Platform | Artifact SHA-256 (this run only) |
| --- | --- |
| Windows | `PulseStudio-Setup.exe` EC8B3BF26F8EE3EFE897119397C16F1DF642678295CE6B9B5258796BA7BD9EA2; `Pulse Studio.exe` A2B21E6BA591243DDDB983C2CE786C308BBA4C5E407A823E371181B5EC16DD74 (install, upgrade, rollback to release: passed) |
| macOS | `PulseStudio-0.29.0-macOS.dmg` 44687AA223685FFE6B3CF21D658A440903BAFC4AD234C7A6DF6B015C55673AFA; executable C8FD5AFE27300CE8C60A7FC209BC11C0FE1AB086C0A7F632D8FD3AECA6252711 (install/upgrade/rollback/removal: passed) |
| Ubuntu 24.04 | `pulse-studio_0.29.0~rc2_amd64.deb` 5F13A85C7052991B7D3281B775A203B76D30B8261505E49463C762F0A1995766; executable 3BF6437FD7580397FF19043AC3A617E3F9E95B862D80AA09EDBB19E370ACF707 (install/upgrade/rollback/removal: passed) |

These packages are now the rc2 candidate (they supersede runs 48191498663 and 48186606400). Unsigned; nothing tagged or published.

### Integrated release candidate 0.29.0 rc2 · release-candidate freeze (2026-12-08)

With the owner's authorization: PR #6 (`online-update` at `65c1750`) merged into `release-candidate` as `90f89e0`; `rc2` (qualified `fb2e5cd`, plus tempo-relative Broadcast lanes `4bcee3a`) merged as `452562d`; freeze documentation `6e50f62`. The integrated tree is identical to `rc2` apart from the documentation commit.

**Final qualified revision `6e50f62672d41559d286dc497aa78e3ff1186371`**, run [48221416544](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48221416544) (push to `release-candidate`): 41/41 native groups (40 earlier groups plus `testTempoBroadcastAutomation`), CTest and package checks passed on all three platforms.

| Platform | Package checks | Artifact (run 48221416544) | SHA-256 |
| --- | --- | --- | --- |
| Windows | Install, upgrade in place, rollback to release, uninstall: passed | `PulseStudio-Windows-Installer-6e50f62…` → `PulseStudio-Setup.exe` | 099A5CC7737B49025218ACC1F1A8DBF4686346CD8084D529F9F62882F5E44366 (exe 4360C57E8BE7B76A4D79A0F67C946851CECE625BBD4BA9E1DEFEB3FD308E5B93) |
| macOS | Install, upgrade, rollback, removal: passed | `PulseStudio-macOS-Package-6e50f62…` → `PulseStudio-0.29.0-macOS.dmg` | 7F11A4A590202472B14EC74157FF5F7851760CFC1BEEDA4E4B760E072687C188 (exe 889874A1A08A0056B543563F41057B388B133FC457E6B95BC74495E97169CEDE) |
| Ubuntu 24.04 | Install, upgrade, rollback, removal: passed | `PulseStudio-Linux-Package-6e50f62…` → `pulse-studio_0.29.0~rc2_amd64.deb` | 433AD5747C68109011E77F36071EF0C32990A1316D15BC97BC9FDAE96777C247 (exe D8B54111F3D1C2977B9BDEBE036D14850E20F9EA48C8102CB29ADAB3C3CA1C88) |

These are the release-candidate packages for supervised acceptance. Artifacts expire on 2027-03-09; the rc2 packages of run 48216507845 (`fb2e5cd`) and the rc1 rollback packages of run 48011772762 are kept as earlier evidence. Packages are unsigned. Nothing is tagged or published. The branch is frozen: acceptance fixes, signing and documentation only.

### Phase 3 Control Room monitoring · 2026-12-10 (branch `phase3-control-room`, from `release-candidate` `3ebe3ee`)

Extends the existing Control Room and monitoring engine (CR-P3-01, details in [BROADCAST_OUTPUT.md](BROADCAST_OUTPUT.md)).
Local Ubuntu 24.04 Release build: native 48/48 groups (new `testControlRoom`; `testBroadcastProgramMaster` extended),
`--capture-ui` Control Room captures at 1360 and 1700 px checked by eye. CI green on Windows, macOS and Ubuntu:
run [48586909463](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48586909463) at `c4d9f5b`; run [48593669949](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48593669949) at `1f9bc4e` (PFL independent of mute, fader and routing). `main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) are unchanged; physical hardware
acceptance remains separate (HARDWARE_ACCEPTANCE §5). PH2-01 is tracked separately and is not affected by this work.

### Integration branch and Phase 4 advanced routing · 2026-12-10

`development` = `release-candidate` `3ebe3ee` + `audio-device-channel-config` `6bf8a6a` (which contains
`phase3-control-room` `1f9bc4e`) + `dashboard-getting-started-top` `a4a89e1` + `ph2-01-callback-timing` `4b31ff1`,
merged without conflicts at `5b3fb4d`. CI on Windows, macOS and Ubuntu passed at `5b3fb4d` (runs 48628660744 and
48628663791). The Phase 3 docs commit `bf61191` was then merged at `5715e6d` (docs only; table conflicts resolved by
keeping the DEV-02 rows and the CI-verified Phase 3 rows). Local Ubuntu 24.04 Release: native 50/50 before Phase 4.

Phase 4 (RT-P4-01, [ROUTING.md](ROUTING.md)) on branch `phase4-advanced-routing` from `development`: local Ubuntu 24.04
Release build, native 59/59 groups (nine new), CTest pass, `--capture-ui` Buses & flow captures at 1360 and 1700 px
checked by eye. CI on Windows, macOS and Ubuntu passed at `70b2100` (run [48637190647](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48637190647); Windows 59/59 native); `development` at `5715e6d` passed too (run 48637179054). LIVE routing block with the Allow live routing edits override (owner decision) passed at `233b3c2` (run [48647635705](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48647635705)). `main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) unchanged.
PH2-01 remains open; nothing in this work changes its evidence.

`development` was fast-forwarded to `phase4-advanced-routing` on 2026-12-10 (`9bfc1b3`, then `a22a129` with the LIVE routing block; Phase 4 consolidated).
Phase 5 (AI-P5-01, [AI_PHASE5_REPORT.md](AI_PHASE5_REPORT.md)) on branch `phase5-ai-mixing` from it: local Ubuntu 24.04
Release, native 60/60 groups (59 existing + `testProMix`), CTest pass, synthetic signals only; CI run [48661818975](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48661818975) at `441fd75` green on Windows, macOS and Ubuntu (60/60 native each). Benchmark AI on/off on the
cloud VM shows no change in callback mean or p99. Real-recording validation not done (no recordings available).
`main` and `release-candidate` unchanged; PH2-01 open.

`development` was fast-forwarded to `phase5-ai-mixing` on 2026-12-10 (`e75f206`; Phase 5 consolidated, verified by CI).
Phase 6 (BC-P6-01, [BROADCAST_PDC.md](BROADCAST_PDC.md)) on branch `phase6-broadcast-pdc` from it: local Ubuntu 24.04
Release, native 66/66 groups (60 existing + six impulse-based Phase 6 groups), CTest pass, `--capture-ui` Broadcast
Processing capture checked by eye; synthetic signals and test effects only. CI run [48676717637](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48676717637) at `e57515b`
(with the Windows `testPluginScanning` fix) green on Windows, macOS and Ubuntu, 66/66 native each. `development` was
fast-forwarded to `phase6-broadcast-pdc` on 2026-12-11 (Phase 6 consolidated, verified by CI).
`main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) unchanged; PH2-01 open; hardware acceptance evidence untouched.

Phase 7 (ED-P7-01, [AUDIO_EDITING.md](AUDIO_EDITING.md)) on branch `phase7-audio-editing` from `development` `0c2980a`:
local Ubuntu 24.04 Release, native 78/78 groups (66 existing + twelve Phase 7 groups), CTest pass, Timeline editor
capture `PulseStudio-UI-AudioEdit.png` checked by eye; synthetic signals only. CI run 48689014252 at `378bb4d`: green on Windows, macOS and Ubuntu, 78/78 native groups on each (render 60 s stereo 15.9x / 12.1x / 10.2x realtime on macOS / Windows / Ubuntu; no RSS growth on repeat renders).
`main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) unchanged; PH2-01 open; hardware acceptance evidence untouched.
`development` fast-forwarded to `phase7-audio-editing` `7281558` on 2026-12-11 (Phase 7 consolidated, verified by CI).

Phase 8 (MIDI-P8-01, [MIDI_PRODUCTION.md](MIDI_PRODUCTION.md)) on branch `phase8-midi-production` from `development` `7281558`:
local Ubuntu 24.04 Release, native 93/93 groups (78 existing + fifteen Phase 8 groups), CTest pass; synthetic
instrument only. CI run [48724731363](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48724731363) at `ba45c57`: green on Windows, macOS and Ubuntu, 93/93 native groups on each.
`main` (`6478b8c`) and `release-candidate` (`3ebe3ee`) unchanged; PH2-01 open; hardware acceptance evidence untouched.
`development` fast-forwarded to `9f59ee2` on 2026-12-11 (Phase 8 consolidated, verified by CI).

Phase 9 (INST-P9-01, [NATIVE_INSTRUMENTS.md](NATIVE_INSTRUMENTS.md)) on branch `phase9-native-instruments` from `development` `9f59ee2`:
local Ubuntu 24.04 Release, native 107/107 groups (93 existing + fourteen Phase 9 groups); generated sounds only.
CI run [48734346124](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48734346124) at `b2ddf0f`: green on Windows, macOS and Ubuntu, 107/107 native groups on each.
Not merged: waits for the audio device channel correction in `development`, then rebased onto it.

Phase 10 integration candidate ([PHASE10_INTEGRATION.md](PHASE10_INTEGRATION.md)) on branch `phase10-integration`:
`development` `9f59ee2` + DEV-02b (`3409e12`, `f50b4e9`, probe hardening `fa2dbcb` from `c84e9b0`) + Phase 9 (cherry-picked as `1b6e062`, `1b9200d`, `22b715e`) + AUD-P10-01 (`bb7869f`).
CI run [48811397580](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48811397580) at `22b715e` (pure integration): green on all three.
CI run [48815778224](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48815778224) at **`fa2dbcb`**: green on Windows, macOS and Ubuntu, 109/109 native groups each, CTest pass, packages install / upgrade / rollback / uninstall passed.
Installer SHA-256: Windows `PulseStudio-Setup.exe` `2EF6FB298B27AA526D66AEC7FBB7BD8CA4A619B00F1148BB9F1F67F215F46119`; macOS `PulseStudio-0.29.0-macOS.dmg` `71497487A3F9D8749EB995E2A8B765331E49EDE39D374432DDCF631BB7662766`; Ubuntu `pulse-studio_0.29.0~rc2_amd64.deb` `19DB520100A384B0042548F6457C0D0AA4F8F11011F74CF6E144B36BC488BDD7`. Unsigned.
Benchmark vs release-candidate `3ebe3ee` on the same Linux VM: p50 about 5-15 % higher (0.3 % of the deadline), p99 within run-to-run spread, overruns on both builds from VM stalls; AI Auto Mix about +1-1.5 CPU points; no memory growth trend. Not merged; `main` 6478b8c and `release-candidate` 3ebe3ee unchanged. Feature freeze.

## Phase 2 ultra-low-latency FOH and IEM · 2026-12-14

Branch `phase2-ultra-low-latency` from `phase1-audit` `4936992`. Report [PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md).

| Check | Result |
| --- | --- |
| Baseline (`phase1-audit` binary, Linux) | `--test-stems` 120/120 |
| Linux native after Phase 2 | 132/132 (`--test-stems`), `--test-phase2` 12/12, `--test-phase1-audit` 7/7, CTest pass |
| CI | Run [49216548328](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49216548328) at `3a1ed00` green on Windows, macOS and Ubuntu: Release build, CTest, 132/132 native on each. Windows test installer (unsigned): `PulseStudio-Windows-Installer-3a1ed00…` artifact, installer SHA256 `CB61C39D397AC110091FC45AE0D3511C76E953CFB92304B1E1E29664C8B24A8C`, executable `A01F2745EE30E8691D61C1C24285AE90A3497A52BA147F9434A2438827C3A2E1`. Earlier run 49214764925 (`a9165f4`) failed Windows (gate test timing, test stack) and macOS (elided allocation); fixed in test code only |
| Benchmarks | Interleaved A/B (3 runs, medians): no regression (48 ch @ 32: 76.3 → 76.0 µs; 128 ch @ 256: 1131 → 1122 µs). 0 allocating audio blocks in every run. JSON in `docs/evidence/phase2/` |
| Evidence class | All simulated (Linux VM and hosted CI). No physical FOH or IEM qualification |

