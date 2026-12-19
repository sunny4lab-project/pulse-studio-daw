# Changelog

**2026-12-19 — Design Bridge** at `cbd0919`. Changed: the bundled typeface is Inter 3.19, the version the Figma design uses, as released by rsms/inter (was an Inter 4.0 subset); it applies to every page. Added: the Windows build and installer ship the font licences; `testApprovedUi` checks text widths against Figma ([evidence](evidence/design-bridge/README.md)).

**2026-12-18 — Design Bridge** at `5fa74e4`. Changed (bridge on): text drawn from outlines at Figma's positions and baselines; M / S / R and the Master knob on Figma's half-pixel boxes; Midnight and Silver literals from their own Figma frames (`theme-frames.json`); selected rail icon in Figma's ink; fader cap shadow not clipped; meter gaps drawn once. No engine change.

**2026-12-18 — Design Bridge design freeze** at `b272bde`. Changed (Main Mixer, bridge on): the Master shows Figma's pan knob (inactive, reserved, no audio effect) and M only, its name opens the full Master; the header draws Figma's window buttons and the main window drops the OS title bar (`findControlAtPoint` keeps move, snap and resize native); no engine dot; no "View options" row in the Main Mixer Sections menu (right-click Sections for the view actions); fader caps at Figma's positions (position law only, values in dB); meter tops, project and tempo chevrons at Figma's offsets. Added `tools/design-bridge/fader-law.py`. No engine change.

**2026-12-18 — [Pulse Design Bridge](DESIGN_BRIDGE.md)** on `claude/project-thread-gvv20s` at `18df710`. Added: Figma extraction scripts, snapshot and hashes (`design/figma`), the deterministic generator with `--check`, generated tokens / styles / vectors / layout / component map (`Source/UI/Generated`), the bridge renderer (`Source/UI/DesignBridge`), `tools/design-bridge/compare.py` (overlay, heatmap, metrics) and `perf-ab.ps1`, `--design-bridge off`, and `chrome-cache.txt` in `--audit-ui`. Changed: Main Mixer header, rail, channel and bus strips, compact Master, Sections menu and Inspector chrome follow Figma; the chrome cache is also bounded by bytes (24 MB). No engine change.

**2026-12-18 — Approved UI Figma pass** on `phase4a-approved-ui` at `fa7dfb1` ([the Figma pass](APPROVED_UI_IMPLEMENTATION.md#figma-pass-owner-brief-of-2026-12-18)). Changed: Plugin Manager navigation (All Plugins, Favorites, collapsible Native Stock Plugins and Third-Party Plugins, Manufacturers), origin section rows and Built-in status in the list, stock and third-party counts in the footer; header brand, project, timecode and tempo at the Figma sizes; Settings panel margins. Tests: testApprovedUi §6 follows the new labels with stricter count checks. Capture matrix adds 1024 x 768 and 1440 x 900.

**2026-12-17 — Approved UI corrective pass** on `phase4a-approved-ui` at `2d31fd1` ([the corrective pass](APPROVED_UI_IMPLEMENTATION.md#corrective-pass-owner-brief-after-review-of-428111c)). Changed: compact bottom-aligned Main and Broadcast mixers (fixed 483 px strips, no stretching), Program Master proportions, Inspector whole-strip bank, EQ fill and value formats, design typography on the mixers, Sections, Plugin Manager, Arrangement and Live, a readable Broadcast bus Sends pill, and drag-to-reorder in the insert rack. Tests added: compact geometry, rack load / bypass / reorder / remove, Main / Broadcast output independence. The UI matrix adds 1280 x 720 and 1366 x 800.

**2026-12-17 — Approved native UI implemented** on `phase4a-approved-ui` at `ba4f383` (implementation record and UI-001…083 table: [APPROVED_UI_IMPLEMENTATION.md](APPROVED_UI_IMPLEMENTATION.md)). It covers all 10 checkpoints: the shell and Sections menu; the Main and Broadcast mixers; Arrangement; the Inspector; Plugin Manager; Input / Output and Routing; Live Performance; the System / Midnight / Silver / Custom appearance; and consistency across the application. A clean Windows build passed CTest, ASIO, 168/168 native groups and 19/19 Phase 4A groups (exe `63C7B94D…F447EB`, unsigned, no installer). The 5-size, 3-scale capture matrix has a layout audit with 0 findings. Performance is within noise of `951eb99`. No engine or callback changes. Awaiting independent verification by Codex Local. Not merged into main. Phase 4B stays on hold and PH2-01 stays open.

**2026-12-17 — Owner-approved UI design lock:** [Mandatory native implementation contract and exact approved image files](../design/approved-ui/README.md). Branch `phase4a-approved-ui` begins at `36999dc` (source `951eb99`). Design assets and checklist only; no new native implementation, build, tests, CI or hardware acceptance. Claude Local implements and builds; Codex Local independently audits. Phase 4B remains on hold. PH2-01 remains open.

**2026-12-17** Phase 4A.1 follow-up at `951eb99` on `phase4a-ui-refinement`: the compact Main Master no longer shows LUFS, true peak or output text (expanded view only), master column 170 to 136 px, navigation starts collapsed. Clean build 167/167 native, 19/19 Phase 4A, CTest, ASIO; exe `6766CAEE...E99C`. No engine change; awaiting owner approval. [Report](PHASE4A1_MIXER_REFINEMENT.md)

**2026-12-17** [Phase 4A.1 Main Mixer visual correction](PHASE4A1_MIXER_REFINEMENT.md) on local branch `phase4a-ui-refinement` at `42a9e6e`, from `16e6f91`. Fader scale legibility, Mixer toolbar wrap at small sizes and high scaling, width buttons scoped to the Mixer, Design C bus alignment, new `testUiCorrection` group. Clean Windows build: 167/167 native, 19/19 Phase 4A, CTest, ASIO. Strip A stays the default until the owner chooses strip A or Design C. Broadcast Mixer and audio architecture unchanged; no hosted CI. Phase 4B stays paused (local commit `6f7395c` on `phase4b-multitrack-recording-transport`, unbuilt).

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

Retained deleted insert racks, cloned effect state on both duplicate paths, suppressed extra Broadcast counterparts, isolated preview preferences and preserved short MIDI passes. Linked playback now uses a preallocated read-ahead ring. Tightened local packaging, Git checks and diagnostic privacy.

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — Reset stale helper timing estimates on period changes, corrected the shutdown doorbell and added tests covering dry delay wrap, wait policy and all EQ masks. Restored the original steady-state signal processing and IPC handoff after A/B comparisons.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open. The callback shares one absolute deadline. A timed-out helper retains its payload until acknowledgment. Physical routing again covers 4096 inputs. Large source menus, old presets, sidechain validation and ambiguous project loading have dedicated checks.

## Build identification and Git workflow (branch `claude/project-thread-l8qvjo` from 1f423ad, not merged)

- Every build embeds its source commit, branch, commit date, build date and modified flag (`cmake/PulseBuildInfo.cmake`, regenerated before each build). New `--build-info [file]` command (JSON, no window, no audio device). The native test log starts with a `BUILD` line; Settings shows the short SHA.
- Installer: optional `/DSourceSha` and `/DBuildInfo` put the revision in the setup properties, Programs and Features and `{app}\docs\BUILD_INFO.json`.
- CI: checks the embedded SHA against the checkout and adds `embedded_source_sha`, `build_date`, `compiler` and `regression_tests` to `build.json` on all three platforms.
- `tools/build-windows.ps1` (local CI-equivalent build, tests and hash manifest) and `tools/git-sync-check.ps1` (read-only start-of-task sync check). Workflow: [GIT_WORKFLOW.md](GIT_WORKFLOW.md).

## Phase 4A unified Mixer and Arrangement tracks (branch `phase4-recording-arrangement-integration` from 1f423ad, not merged)

- Report: [PHASE4A_TRACKS.md](PHASE4A_TRACKS.md). All evidence simulated.
- One track identity: every Main channel has one Arrangement track linked by its stable uid; Broadcast-only channels, buses, returns, DCAs and masters have none.
- Linked Arrangement audio plays once through its channel strip (trim, EQ, dynamics, inserts, fader, pan, mute, solo, buses); WAV export applies the channel mix.
- Create, rename, colour, arm, move, duplicate and delete from either view, with undo; record-arm button on Arrangement track headers.
- Deterministic migration of earlier projects (never by name; Arrangement-only tracks keep their clips) with a load report; channel uids saved on each Channel node.
- The Arrangement view reloads when its source is replaced, even at the same address (P4A-02).
- Benchmark `--arrangement` / `--arrangement-only`; `--test-phase4a` (16 groups); `--capture-phase4a`.

## Phase 3 independent corrective audit (branch `audit/phase3-independent` from dc3f2a7, not merged)

- Report: [PHASE3_INDEPENDENT_AUDIT.md](PHASE3_INDEPENDENT_AUDIT.md). All evidence simulated.
- Typed stable source ids (hardware 0..4095, instruments 4096..4111, Main-shared): instruments no longer dropped or leaked above 256 inputs (P3A-01, closes UNI-IO-02); typed `*Id` attributes in projects, scenes and presets (`v2t`) with legacy integers kept (P3A-02).
- Virtual instruments selectable as Broadcast sources (P3A-03).
- Settings can be detached into a resizable, modeless window and docked again (P3A-08).
- Per-stage callback profile with miss attribution, benchmark `--profile` (P3A-10).
- Plug-in latency measured before activation; Main inserts that would delay FOH are published bypassed; latency cache shown in the browser (P3A-11).
- Adaptive crash-safe helper budget, 40-70 % of the block (P3A-12).
- 9 native groups `testP3A*` (147 in total); `--test-phase3-audit`, `--capture-phase3-audit`.

## Phase 3 · Universal audio routing and centralized Settings (branch `phase3-universal-routing-settings` from 11ad502, not merged)

- Report: [PHASE3_ROUTING_SETTINGS.md](PHASE3_ROUTING_SETTINGS.md). All evidence simulated.
- Settings button (header gear, Ctrl/Cmd+,) opens one searchable Settings panel with 13 categories that reuse the existing pages; Routing moved from the rail into Settings.
- Input Configuration and Output Configuration: offer each Mono channel and Stereo pair, edit channel and pair names, Main and Broadcast Master outputs. Saved per device with the channel aliases.
- One Source list (No input, Mono, Stereo, Instruments) on Main strips, Arrangement tracks, Broadcast channels and the input patch; custom pairs under Advanced; unlisted assignments shown as Current and never changed.
- Output lists show Stereo pairs and Mono outputs with names.
- Bus view shows bus → Master only; Advanced routing reveals direct outputs, pre sends, keys, presets and loopbacks (opens by itself when in use).
- 6 native groups `testPhase3*` (138 in total); `--test-phase3`, `--capture-settings`.

## Independent Phase 2 audit · 119d46b

[Independent Phase 2 audit](PHASE2_INDEPENDENT_AUDIT.md). Low latency now skips delayed Main master slots without changing saved bypass. Internal IEMs meter with no assigned output. Calibration pauses programme audio and checks physical routes. Callback timing includes monitoring and gate failures. The structural gate never waits on the audio thread.


## Phase 2 ultra-low-latency FOH and IEM (branch `phase2-ultra-low-latency` from `phase1-audit` 4936992, not merged)

- Report: [PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md); run sheet [PHASE2_HARDWARE_PROCEDURE.md](PHASE2_HARDWARE_PROCEDURE.md). All evidence simulated.
- Musician monitor mixes (Routing > Monitor mixes): up to 8 optional mixes with per-channel send and pan, level, mute, Channel or Input tap, pre / post fader, own output pair; 0 samples added; saved in the project as attributes (older builds ignore them).
- Plug-in latency: warning after inserting a latency plug-in on a Main channel, bus or the Main master (Keep / Bypass it / Remove it); rack rows show which path a plug-in delays; latency inventory and per-figure latency (buffer, hardware in / out, internal per path, plug-ins, driver estimate) in diagnostics; **Measure round trip** by loopback cable.
- Buffers 16 and 32 offered; while a device runs only the driver's sizes; notice when the driver picks another size. Benchmark accepts blocks from 8 (was clamped to 32); `--monitors=N`.
- Callback gate: a short structural edit makes the callback wait up to min(¼ block, 250 µs) instead of a silent block.
- Deadline misses classified by cause (thread CPU vs wall time, allocation) in Export diagnostics and the benchmark JSON.
- 12 native groups `testPhase2*` (132 in total); `--test-phase2`.

## Phase 1 independent audit (branch `phase1-audit` from 89f7475, not merged)

- Audit report: [PHASE1_AUDIT.md](PHASE1_AUDIT.md). Decision: 89f7475 NO-GO; `phase1-audit` ready for physical acceptance.
- P1-AUD-01 (High): Auto Sync / Selective Sync Broadcast counterparts now follow a Main input chosen after the channel was created (add a channel, then patch it). Before, Broadcast stayed silent while Main had the microphone. An operator-chosen Broadcast input is kept.
- P1-AUD-02 (Medium): assigning or moving the Broadcast Master output while the programme runs ramps in instead of stepping to full level; also after a device start.
- P1-AUD-03 (Low): a Broadcast copy on a physical output counts as on air, so latency-mode and channel-selection restarts no longer interrupt it.
- New native groups `testPhase1Isolation`, `testPhase1BroadcastPath`, `testPhase1Transients`, `testPhase1RealtimeSafety`, `testPhase1Latency` (118 in total); `--test-phase1-audit`.
- P1-AUD-06 (Medium, pre-existing): a structural edit (Main channel add / delete, insert change) no longer runs on the message thread while an audio callback is inside the mixer after a driver stall. A callback gate serialises them; an edit the audio thread cannot take within 400 ms is applied under the gate, and refused with "The audio driver is not responding ... Nothing was changed" after 2 s. New groups `testPhase1StructuralStall` (fails on the old engine) and `testPhase1StructuralRecovery` (120 in total).
- Concise physical run sheet: [PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md).

## Phase 1 corrective: Core Audio Architecture (branch `phase1-corrective-independent-mixers`, not merged; waiting for review)

- P1-BC-01 (owner report, WING ASIO 48 x 48): Broadcast audio could not be obtained. The Broadcast mix rendered only into AUX 1 and only with the hidden, unsaved "Enable broadcast feed" switch on and AUX 1 armed, while the header said "Broadcast Output Active" without checking the switch. Fixed in the signal path, not the labels.
- P1-ARCH-01: Main Master and Broadcast Master are the two primary masters, each with its own output (any pair, custom pair, mono or No output). The global LIVE mode, the broadcast feed switch and all output arming are removed; both mixers process as soon as the device runs, and with No output they keep processing internally. AUX 1-3 are optional AUX mixes and the former Broadcast 2/3 are optional "Broadcast copy 1/2"; all start on No output. Nothing is assigned automatically on startup or reconnect.
- New projects and channels: Main and Broadcast channels unmuted (counterparts and Broadcast-only channels at −12 dB), both masters unmuted, solo off. Supersedes the 2026-12-12 muted-Broadcast default. Saved mute states load as saved.
- Legacy projects: AUX 1's pair and level become the Broadcast Master's; unused default AUX 2/3 outputs are released; collisions dropped; all reported in the load notes. Routing snapshots v1 migrate to v2.
- Status: "Broadcast Output Active" only when the assigned Broadcast pair reaches a physical channel; otherwise "Broadcast Output Unavailable", "Broadcast Master Muted" or "Broadcast: No output (internal)". A Main PDC alignment fault no longer silences Broadcast.
- True-peak oversampling skips exact silence (bit-identical); benchmark option `--broadcast-mix`.
- New native group `testIndependentMixers` (113 in total).

## Universal audio device and channel routing (branch `universal-audio-routing`, not merged)

- UNI-IO-01: Main, AUX, Broadcast destinations and Control Room outputs can use any two physical outputs as a stereo pair (nonconsecutive, either order) or any single output as a true mono output (**Custom pair or mono...** in every output selector, with conflict and disabled-channel notes before applying). Conflicts and feedback are checked on physical channels. Channel aliases (right-click in Channels...) replace driver names in every channel list and are kept per device. Devices are tagged physical / virtual / network from generic words, overridable per device. Single-driver backends show one Device selector instead of a disabled input box. New native group `testUniversalRouting` and `--test-io`; `--capture-io` writes the new views. See docs/UNIVERSAL_ROUTING.md. Physical show-PC checks pending.
## Phase 12 Broadcast channel management and LIVE removal (branch `phase12-broadcast-channel-sync`, not merged)

- PH12-BC (owner request): independent Broadcast channel management. Sync modes Independent, Auto Sync, Copy from Mixer and Selective Sync, saved per project; Add Channel, Import from Mixer, Channel Sync, Sync Settings, Unlink, Remove; stable ids, so repeated sync or import never duplicates; sync copies only existence, names, colours, order and initial input. Channels are added, removed and imported while audio runs (published at block boundaries, new channels muted, removals fade). Rename by double-click or menu, own Broadcast colours, status chips (SYNC / LINKED / BC ONLY / UNLINKED / NO SOURCE). Legacy projects keep the pre-Phase-12 behaviour. Report: `BROADCAST_CHANNEL_SYNC.md`.
- PH12-LIVE (owner request): the global LIVE button and mode are removed. The engine runs as soon as the device is connected; the header shows Audio Engine Connected / Disconnected, Recording, Playing, Broadcast Armed, Broadcast Output Active, Routing Locked or Device Fault. Safety now comes from individual controls: output arming, routing lock, recording protection, and refusal of disruptive device or latency changes while the Broadcast output is armed (controlled engine restart for latency modes). "Allow live routing edits" is gone. Test assertions that encoded LIVE gating were converted (list in the report).
- PH12-BM (owner request): Program Master layout A is the default (owner-approved 2026-12-12); new projects default to Auto Sync with muted new Broadcast channels (owner-approved). Refined Broadcast strip still pending approval; proposals: refined Broadcast strip (compact / standard / expanded) and three Program Master layouts (A console column 170 px, B meter-first 160 px, C section rail 180 px, each expandable), behind switches; the approved design stays the default. Captures: `--capture-broadcast-proposals`.
- New native group `testBroadcastInventory` (110 in total).

## Phase 12 operator experience audit (branch `phase12-operator-audit`, not merged)

- PH12-01: with the 10-minute per-bundle scan limit (PH11-01) a genuinely hung plugin could still be stopped, but Stop scan did not skip it, so the next scan waited on it again for up to 10 minutes, and the status line gave no sign of progress. The status now shows elapsed time against the limit (`2:13 of 10:00`) and, after 10 s, that Stop scan skips the plugin. Stop scan while a bundle is scanning adds it to the skipped list (`Stopped by operator after m:ss`); **Retry skipped** scans it again. Closing the window or losing insert access mid-scan stops without skipping. Covered by `testPluginScanning`.
- PH12-03 (reported by the owner): on the Instruments page the MIDI input selector shared one row with the MIDI channel, Latency and Mixer channel buttons, so a long name such as "KL Essential 88 mk3 MIDI" was shown as "..." after it was chosen. The page is reorganized: library and piano roll on the left, the instrument rack card full height on the right in labelled sections (Instrument, MIDI input, Audio routing, Recording). The MIDI input device has its own labelled full-width row with the full name in its tooltip; Instrument slot and MIDI channel are labelled; **Refresh** looks for MIDI devices again; an activity light and message count show MIDI arriving from the selected input and channel (counted whether or not an instrument is loaded). Covered by `testInstrumentRack` (activity, and the selector fitting that name at 800x600, 1366x768 and 1700x1000).
- PH12-04: a reopened project (or a restart) restored each instrument's MIDI input assignment but did not open that MIDI device, so a keyboard reached nothing (no MIDI, no sound, no meter) until the device setup was saved again. Loading a project now opens the assigned input (or every input for "All MIDI inputs") for each restored instrument. Physical check on the show PC pending.
- PH12-05: clicking **Mixer channel** again added another channel for the same instrument; it now selects the existing channel and says so. Strips fed by an instrument show its name (e.g. `Grand Piano → Keys`) instead of the internal input number (`In 259`). Covered by `testInstrumentRack`.
- PH12-06 (show PC captures): AI Control Room approval buttons (Preview / Keep current mix / Apply / Undo) were about 9 px tall at 864x648 and 800x600; the page now keeps at least 150 px for the Control Room. The header is opaque, so a scrolled page no longer shows through the gap under the transport. Plugin categories read `Fx / Dynamics` instead of `Fx|Dynamics`; rows that would look identical (181 Waves plugins from WaveShell 11.0 and 16.7) name their bundle in the Format column, and every row has a tooltip with version and path. Covered by `testPluginScanning`.
- PH12-07 (owner request, pending approval): three channel-strip alternatives for the Mixer header and inserts, behind a style switch; the approved strip stays the default until the owner picks one. All three hide the channel number, show a type chip (A audio, I instrument), name instrument sources, and replace the dashed `+ Insert` buttons with a compact insert list (plugin name, bypass light that bypasses on click, `e` opens the editor, name opens the rack, tooltips with full name and state) on channel, bus and master strips. A Console: colour bar on top, insert list open. B Studio plate: tinted name plate with the type chip, three insert rows always visible. C Rail: colour edge on the left, insert list collapsed to an `FX n` summary. `--capture-strip-styles` writes each at standard, compact and expanded widths; `testMixerControls` checks the list and bypass in every style.
- PH12-08 (owner-approved 2026-12-12, layout 1 "Right drawer"): the Mixer now defaults to layout 1 with strip A. Main Stereo Master is the single master section (the separate Master strip is folded into it) with a collapsible Spectrum above it; the Channel Inspector is a resizable, collapsible right drawer; Compact / Standard / Expanded strip widths; flat toolbar buttons. Fader, meters, palette, Option C navigation and Main/Broadcast independence unchanged. Below 420 px of Mixer width (800x600) the pinned Master strip is shown instead. Layout 0 (previous design) and layouts 2/3 stay behind Main::mixerLayout for captures. Fixed: the hidden Master strip was re-shown by the bank pass. testMixerControls and testMainStereoMaster cover layout 1 and layout 0.
- PH12-09 (owner spec "Unified Professional Mixer Layout", 2026-12-12; pending visual approval): Main and Broadcast mixers share one strip geometry (pulse::strip in UI/StripParts.h): Compact 84 / Standard 110 / Expanded 140 px pitch, saved as mixer-strip-width.state; identical fader and meter size within each bank; fixed insert block (header + 2 rows, one toggle for every strip of both mixers); source-kind chip (HW / INS / INT / VRT) and mono / stereo chip. Broadcast strip: no Select button (header selects), double-click rename, source / right input / bus in one popup on the source line, sync status in the insert header. Bus and Broadcast bus strips use the same geometry. Main Stereo Master and Program Master: Option A console column, 170 px compact, More to about 300 px (spectrum and advanced controls inside). Channel Inspector: collapsed to a 32 px rail by default, 260-460 px resizable, collapsible sections (channel, routing, EQ, dynamics, inserts, sends, automation, AI). Broadcast dock starts collapsed; the input-device line (repeated in the status bar) is dropped from the unified layout. New native group testUnifiedMixer; capture flags --measure-mixer-fit, --measure-mixer-paint, --capture-unified-mixer. Layout only: no engine, routing or sync changes.
- PH12-02: on an 800x600 screen (maximized work area about 800x529) pages were laid out into about 390 px and clipped or overlapped their own controls (Audio Devices output channels and connection status, Routing Matrix empty state over the crosspoint banner, Broadcast Program Master fader over its labels, AI Control Room hint under its text box, Live, Snapshots and Mastering footers). Below a 500 px work area the page now keeps 500 px and scrolls vertically (scroll bar and mouse wheel) under the fixed header, rail and status bar. 864x648 and larger are laid out exactly as before. Covered by `testWorkspaceNavigation`; `--capture-ui-sizes 800x600,1366x768,...` captures every workspace at screen sizes (and the scrolled end where a page scrolls).

## Phase 11 hardware qualification (branch `claude/project-thread-bh6e9d`, not merged)

- PH11-01: the plugin scan gave each bundle 90 s, but a large shell bundle needs longer. On the show PC WaveShell1-VST3 16.7 lists 716 Waves plugins and its helper takes about 253 s, so every scan marked it Timed out and none of its plugins could be used. The per-bundle limit is now 10 minutes; Stop scan still ends a helper at once.

## Phase 10 integration candidate (branch `phase10-integration`, not merged)

- One candidate from `development` `9f59ee2` + audio channel-count correction (DEV-02b, incl. hardened `--probe-channels`) + Phase 9 native instruments. All earlier phase branches are contained. Qualified source `fa2dbcb`, CI run 48815778224 green on Windows, macOS and Ubuntu, 109/109 native groups each.
- Main output can be set to **No output (internal only)**: Main keeps mixing, metering, limiting and recording internally and never reaches a physical output. On a 2-output interface this lets Broadcast 1 use Out 1/2.
- Broadcast 1 in the Broadcast dock has **Not routed** (choosing nothing used to keep the old pair silently).
- Output selectors list an odd last output as `Out N (mono)`.
- Route refusals say which destination holds the pair (Main, AUX, Broadcast, Control Room, bus direct out, hardware insert), that the pair is not on the device, or that LIVE must be off.
- New native group `testOutputAssignment` (109 in total). Report: `PHASE10_INTEGRATION.md`; physical checks: HARDWARE_ACCEPTANCE §12. Feature freeze from here.

## Native instruments, Phase 9 (branch `phase9-native-instruments`, not merged)

- `development` consolidated with Phase 8 (fast-forward to `9f59ee2`, CI run 48724731363 green).
- Eight native rack instruments ("Pulse Native" plug-in format): acoustic piano, electric piano, tonewheel organ with drawbars, percussion, click and rotary, poly synth, bass synth, drum sampler, multisample player, strings and pads.
- Controls: ADSR, filter and envelopes, velocity, bend, mod wheel, sustain / sostenuto / soft, expression, channel and poly aftertouch, polyphony and stealing, mono / glide, chorus, delay, reverb, drive.
- Sampler: WAV / AIFF / FLAC import, name-based key / velocity / round-robin mapping, loop and trim, choke groups, waveform and preview.
- Sound library: 29 original worship and live presets, search, categories, favourites, user presets, library import. Generated sounds only, no third-party samples.
- Live performance: per-slot splits, velocity windows, transpose, volume; performance sets, templates, program change recall; preset switches keep tails and sustain.
- CI run 48734346124 at `b2ddf0f` green on Windows, macOS and Ubuntu (107/107 native each).
- Project format 19 only when splits or performance sets are used. Fourteen new native groups (107 in total); `--test-phase9`. See `NATIVE_INSTRUMENTS.md`.

## Audio device channel counts, DEV-02b corrective (branch `audio-channel-counts-fix`, from `development` `9f59ee2`)

- Setup card: the ambiguous **In / out** control is replaced by two labelled controls, **Input channels** and **Output channels**. Both start at 0. Their lists come from the connected interface (0 up to its channel total, read from the running driver or remembered per device); before a device has ever been connected the common counts are offered and the field stays editable. A side whose device is `<none>` shows 0 and is disabled. Requests above the interface's total are clamped.
- No forced stereo output: one physical output is accepted; Main, AUX or Broadcast routed to a pair with one enabled channel plays a mono fold (L+R)/2 on it. Pairs can be assigned to any pair the interface has (pair setters previously counted only enabled channels).
- Main, AUX 1-3 and Broadcast 1-3 are mixed and processed (meters, loudness, limiter, programme recording) even when their pair has no enabled physical output: the missing channels are internal buffers that never reach the driver. Recording-only (0 outputs), playback-only (0 inputs) and full duplex are named as such.
- Outputs a driver keeps open without being requested are reported and cleared every block. Control Room still needs both physical channels of a pair. Conflict protection between Main, AUX, Broadcast copies, Control Room, bus direct outs and external inserts is unchanged.
- Hardware channel assignment → Outputs lists each logical destination and where it plays (stereo, mono fold, internal only).
- `--probe-channels [backend]` opens and closes 0/2, 2/0, 1/0, 0/1, 2/2 and all/all on every real device without starting audio and writes `PulseStudio-channel-probe.txt` (driver refusals verbatim, channels actually enabled).
- New native group `testChannelCountMatrix` (0/2, 2/0, 1/0, 0/1, 2/2, 1/1, 3/5, 8/8 on a separate-endpoint backend; 0/2, 2/0, 1/0, 0/1, 2/2, 16/16 and a 2x2 Focusrite-like driver on an ASIO-style backend; internal processing; driver keeping outputs open; mono interface). Native 94/94 locally.

## Advanced MIDI production, Phase 8 (branch `phase8-midi-production`, not merged)

- `development` consolidated with Phase 7 (fast-forward to `phase7-audio-editing` `7281558`, CI run 48689014252 green).
- Piano roll: selection, group move / resize / duplicate / delete, keyboard commands, triplet grids and snap, velocity and controller lanes, zoom and scroll, ghost notes of other tracks, key-column audition.
- Quantise (straight / triplet, swing, groove templates, strength, starts / ends, capture window), non-destructive quantise on play, tempo-map aware.
- Scales with highlight and lock, chords and inversions, progressions with voice leading, transpose / octave / in-scale, humanise, legato.
- MIDI effect chain (arpeggiator, chord generator, note repeater, transpose, velocity, channel filter) with order and bypass, offline for playback and realtime for live input.
- Step sequencer with drum lanes, accent, velocity, probability, variations and Arrangement pattern clips.
- Replace and cycle recording with takes; controller lanes (sustain, modulation, expression, pitch bend, pressure, poly aftertouch); per-track channel, rack layers, MPE; MIDI file export and full import (channels, controllers, tempo map); Panic.
- Fixes found by the new tests: note-offs from flushing the live chain on a transport stop were discarded (stuck arpeggio note); voice leading overflowed a 32-bit `long` on Windows.
- CI run 48724731363 at `ba45c57` green on Windows, macOS and Ubuntu (93/93 native each).
- Project format 18 only when Phase 8 data is used. Fifteen new native groups (93 in total); `--test-phase8`. See `MIDI_PRODUCTION.md`.

## Advanced audio editing, Phase 7 (branch `phase7-audio-editing`, not merged)

- `development` consolidated with Phase 6 (fast-forward to `phase6-broadcast-pdc` `0c2980a`, CI run 48676717637 green, Windows `testPluginScanning` fixed).
- Non-destructive clip edits; original files are never written. Processed edits render in the background to a cache keyed by original and parameters and are re-created on project load.
- Elastic audio: high-quality time stretch (25-400 %) and independent pitch (+/-24 st), warp markers, sync to the project tempo map, quantise transients to the grid.
- Transient detection and split; cycle recording to takes and comping with equal-power seams; automatic (equal power + 2 ms de-click) and manual crossfades, linear / equal-power / S-curve fades; clip gain envelopes.
- Normalise, reverse, silence removal; audio to MIDI (melody, drums); spectral band edits and noise reduction (profiled or automatic).
- One labelled undo / redo history shared by the Arrangement page and Timeline editor (100 entries, 32 MB).
- Timeline editor **Audio edit** menu; edited clips drawn as they play; Arrangement shows reversed clips mirrored and edit tags.
- Project format 17 only when Phase 7 edits are used (16 otherwise).
- Twelve new native groups (78 in total); `--test-phase7`. See `AUDIO_EDITING.md`.

## Professional broadcast plug-in delay compensation, Phase 6 (branch `phase6-broadcast-pdc`, not merged)

- `development` consolidated with Phase 5 (fast-forward to `phase5-ai-mixing` `e75f206`).
- Broadcast modes **Low latency** (default, latency effects bypassed and listed) and **Compensated** (latency effects in Broadcast track, bus and Program Master racks run, sample-aligned), independent of the Main mode; both refused while LIVE. Broadcast alignment never delays Main; Main PDC never changes Broadcast.
- Main: AUX / FX sends of subgroups and send-only buses aligned (pre and post fader); sidechain keys on channel and bus inserts delayed by the latency in front of the keyed effect.
- Crash-safe effects keep their reported latency when the helper crashes, hangs or is late (aligned pass-through).
- Hardware inserts: round-trip measurement (burst + cross-correlation, LIVE off) and hardware insert slots compensated like plug-ins; send only while LIVE; restored inserts send only after the ports are confirmed (engine and project format; no UI yet).
- Broadcast A/V sync: Manual, or Auto from the video path delay (sample-exact, held while LIVE until Re-sync).
- Latency reports in samples and ms for Main and Broadcast; Broadcast dock Processing and Diagnostics show uncompensated or unavailable paths.
- PLUG-01 fix: helper processes (plugin scan, sandbox, instrument render) exit at once on a crash without the OS crash reporter; fixes the recurring Windows `testPluginScanning` *Timed out* failure (`e57515b`).
- Six new native groups (`testBroadcastPdc`, `testPdcIsolation`, `testPdcSendsSidechain`, `testPdcCrashSafe`, `testHardwareInsert`, `testBroadcastAvSync`); 66 in total. See `BROADCAST_PDC.md`.

## Professional AI mixing, Phase 5 (branch `phase5-ai-mixing`, not merged)

- `development` consolidated with Phase 4 (`phase4-advanced-routing` `9bfc1b3`).
- Operating modes per mix (Main Stereo, Broadcast): Manual (analysis only), Assisted (approve each proposal), Autonomous (within limits), Hybrid (only channels handed to the AI). New sessions start in Assisted (owner decision): Live auto mix needs Autonomous or Hybrid.
- Analysis (`ProMix.h`): source recognition, gain staging, competing-frequency detection, EQ / compressor / de-esser / gate proposals, vocal clarity index, clipping / noise / inconsistent-level checks, eight worship and genre profiles, reference-track analysis (BS.1770 loudness, LRA, tonal balance), real-time quality score.
- Operator controls: approval queue, smooth processing glides, operator edits always win, Undo, Bypass AI, Restore, adjustable max gain change and speed, max trim and EQ change, allow AI processing (never automatic on channels that also feed Broadcast).
- AI Mix Assistant: AI mode, Proposals, Bypass AI, quality in the footer; Hybrid hand-over in the AI column; four more limits.
- Projects: optional `<AIPro>` section (written only when used; RC2 export strips it; project version unchanged).
- `--benchmark --ai` includes the Phase 5 analysis; `--automix-compare` reports clarity, masking, tonal error, PLR, clipped samples and role-free recognition, and reads an optional `reference-mix.wav`.
- New native group `testProMix`; DSP tests `tests/ProMixTests.h`.

## Advanced routing and signal inspection, Phase 4 (branch `phase4-advanced-routing`, not merged)

- Integration branch `development` (from `release-candidate` `3ebe3ee`) consolidates `phase3-control-room`, `audio-device-channel-config`, `dashboard-getting-started-top` and `ph2-01-callback-timing` (merges only; no history rewritten, no branch deleted). PH2-01 stays open.
- Routing Matrix → **Buses & flow**: each bus goes to Main, another bus or no output; bus direct outputs on a stereo pair or a mono output, armed separately and never by themselves; pre/post-fader switches for each AUX send and the reverb/delay sends.
- Sidechain: channel compressor key from any input; sidechain-capable effects on channel and bus inserts receive a key input.
- Plug-in delay compensation follows bus-to-bus routing; latency report (Main path, device, per channel, bypassed latency plug-ins).
- Feedback-loop prevention: bus loops and any route through a declared loopback input are refused with the loop named; the audio thread also breaks any bus loop it meets.
- Eight routing presets (routes only; recall disarms everything and keeps LIVE off), routing lock, channel input/bus changes blocked while LIVE with an operator **Allow live routing edits** override (off by default, never saved, shown in orange), routing warnings, input/bus/direct activity meters, signal-flow paths.
- Project attributes only; project version unchanged; older projects load as before.
- Nine new native groups (`testRoutingGraph` … `testRoutingRecall`); `--capture-ui` writes `PulseStudio-UI-Routing-Flow-{1700,1360}.png`.

## Audio device channel configuration, DEV-02 (branch `audio-device-channel-config`, not merged)

- Audio devices: zero inputs or zero outputs are allowed (input-only, output-only, full duplex); either device can be `<none>` on backends with separate endpoints, and input and output devices can differ.
- **Channels...** in the Audio interface card switches individual physical input and output channels on or off on the running device, including independent inputs and outputs inside one ASIO driver. Keyboard: arrows and Return.
- The setup card states backend limits (one driver for both directions on ASIO), shows driver refusals verbatim, names channels a driver did not enable and outputs without a stereo partner. If a channel change is refused, the previous selection is reopened with LIVE off.
- Hardware channel assignment lists every enabled input with its mixer channel(s), strips whose input is switched off, and the enabled outputs with names and counts (previously empty until mixer channels existed).
- Each interface remembers its own channels, rate and buffer (`audio-device-preferences.xml`).
- Routes now address physical channels: switching other channels on or off never moves a route; a route on a disabled channel stays assigned and silent. Opening or reconfiguring never enables LIVE or arms an output.
- New native groups `testAudioDeviceChannels` and `testHardwareAssignment` (virtual test backends). Native 50/50 locally.

## Phase 3: Independent Control Room monitoring (branch `phase3-control-room`, not merged)

- Extends the existing Control Room (Broadcast Control → Control Room tab): Main Stereo before / after the master as sources besides Broadcast before / after mastering, destinations 1-3 and the external return; speaker sets A / B / C (one plays at a time) and a dedicated headphone pair with its own level and mute; PFL / AFL of Main channels and buses besides the broadcast ones; cue to headphones only or to speakers too; PFL independent of channel mute, fader, bus assignment and Main / Broadcast routing (cue-only processing, mix untouched); Solo Clear; dim depth; correlation and mono-compatibility meter; reference listening level; six monitoring presets; route status (Ready / Missing / In use / No device) on named hardware channels.
- The Control Room now runs last in the callback; FOH, AUX and Broadcast setters refuse every Control Room pair; projects save the new settings as attributes and open safely (no cue, no mute carried over, level no louder than the reference, disarmed).
- New native group `testControlRoom` (384-setting twin-engine isolation including the recorded programme, routing, cue, metering, presets, conflicts, unavailable routes, device restart, project recall); `testBroadcastProgramMaster` extended. Native 48/48 locally. See `BROADCAST_OUTPUT.md`.

## Phase 1 integration: Main Stereo Master and output isolation (branch `phase1-master-outputs`, not merged)

- Integrates `ai-automix` (479ee48) and `broadcast-output-quality` (bfa646e) with the Broadcast Program Master work; all regression groups from both branches kept.
- Mixer: a Main Stereo Master section at the right of the Mixer, beside the unchanged pinned master strip. Full-length fader (the same control as the master strip fader), graduated stereo meters with peak hold, limiter on/off, ceiling and release with a gain-reduction bar, independent Main mute, master insert rack and Mastering access, Main output pair with real device channel names, FOH M/S/I LUFS and peak estimate, status and processing latency. No new DSP: it drives the existing Main engine state.
- Program Master: bus-compressor gain-reduction bar and readout beside the limiter's, and B1-B3 arming buttons that stay visible (same rules as the Outputs tab).
- New native tests `testMasterOutputIsolation` (bit-exact output isolation both ways, AI Mix isolation, Main latency unchanged by Broadcast processing, output-conflict rejection, trim clamping under the ceiling) and `testMainStereoMaster` (layout at 1360x800 and 1700x1000, control wiring). Native 47/47, DSP tests pass locally.

## Broadcast Program Master, Output Manager and Control Room (branch `broadcast-program-master`, not merged)

- Broadcast Control: a permanently visible Program Master strip (full fader, large meters with peak hold, input and output gain, mute, rack and EQ/dynamics access, limiter ceiling and gain reduction, M/S/I loudness, loudness range, true peak, loudness target and meter reset, AI Mix effective gain, A/V delay and total latency, programme recording, destination status) and a collapsible dock with Outputs (Broadcast 1-3: name, device and channels, mono/stereo, trim, mute, arming, meters, status), Control Room (independent monitor pair, pre/post mastering, destination and external return sources, PFL/AFL, dim, mono, mute), Processing (EQ, bus compressor, Live/Quality mode), Signal flow and Diagnostics. EQ and compressor moved from Setup to Processing.
- Live (zero-latency) mode unchanged; Quality mode allows latency plug-ins on the Program Master rack only, with the latency reported.
- AI Mix: broadcast loudness is read without the Program Master output gain, and the AI holds its loudness share while the limiter or bus compressor is working hard.
- Native 45/45, DSP tests pass locally. See `BROADCAST_OUTPUT.md`.

## Broadcast limiter fix and bus compressor (branch `broadcast-output-quality`, not merged)

- Broadcast true-peak limiter: the gain ramps over 4 ms and holds 10 ms instead of stepping and recovering inside bass cycles; 96-tap peak detector. Bass distortion when limiting 1.2 % → 0.000 % (60 Hz), true peak now stays at or below −1 dBTP in all measured cases (worst −1.06; old worst +0.59). Broadcast latency 48 → 276 samples (5.75 ms at 48 kHz). Broadcast analysis shows the limiter's gain reduction. See `BROADCAST_LIMITER.md`.
- Broadcast bus compressor (off by default): two bands split at 120 Hz with 5 ms look-ahead, ahead of the limiter, so kick and bass are controlled on their own instead of pulling the vocals down; gentle 2:1 glue above 120 Hz. Broadcast → Setup row (Comp, Low, Glue, Makeup), usable during LIVE; reduction shown in Broadcast analysis; saved with the project. Voice dip under kicks at similar loudness 9.7 → 7.0 dB in the kick/voice test. Broadcast latency now 516 samples (10.75 ms at 48 kHz).

## AI Auto Mix test candidate (branch `ai-automix`, not merged)

- AI Mix Assistant: automatic fader balancing and gain riding through a separate AI gain offset per channel (faders never move, no added latency), independent engines for FOH (off by default), Broadcast and their buses; Suggest only, Learn and balance, Live, Hold, Manual override, Restore, Undo; profiles, Gentle/Balanced/Strong, priorities, locks, exclusion, speech/singing detection with confidence and operator classification; AI Control Room commands. See `docs/AI_AUTOMIX_REPORT.md`.
- Final qualification round: configurable manual hold (1–600 s or until released) and a per-channel Manual override; loudness correction shared only by AI-owned channels (locked, excluded, manual and automation-owned channels keep theirs); scene recalls on FOH and Broadcast count as automation, DCA moves as manual; separate instrument-ducking and balance limits; channel + bus AI gain capped at +6 / −18 dB in total; compact AI pill on strips and Broadcast rows (offset and effective level, ownership colours, lime bar on channels being adjusted) with an AI on / Lock / Manual / Release menu.
- **Project → Export RC2-compatible copy…** and **Make an RC2-compatible copy of a project file…**: removes only the AI Mix section; the original is never changed. Verified to open in the 0.29.0-rc2 code.
- `--automix-compare <stems> [out]`: manual, AI-balanced and reference mixes from recorded stems, loudness-matched blind files, metrics and a listening sheet. Only synthetic stems have been run; listening approval is open.
- `--benchmark` gains `--ai` (AI engines on a 15 Hz side thread, identical workload otherwise), `--paced` (device-paced callbacks), context-switch counts and the time of each over-deadline callback.

## 0.29.0 release candidate 2 (unreleased)

- Instrument rack: up to eight independent instruments, each crash-safe in its own helper process when chosen. Each slot has its own MIDI input (device and channel), its own pair of virtual mixer inputs (**Mixer channel** creates the strip), Arrangement tracks (voices *Instrument 1-8*) with gain, pan, mute, solo and automation, automation of the instrument's own parameters, its plugin editor and overdub. A crash in one slot leaves the others playing. The rack, MIDI assignments and plugin state are saved with the project. Slot 1 is the previous live instrument, so existing projects behave as before.
- Tempo changes: right-click the Arrangement ruler to set a tempo or meter change at a bar. Quantized cues, marker jumps and scene recall, the click, the bar grid, snapping and bar/beat displays follow the tempo map. Projects with one tempo behave exactly as before.
- Tempo-relative Broadcast lanes: **Follow tempo (bars)** in the lane editor keeps a lane's points on their bars when tempo or meter changes (stored in bars, `tempo="1"`). Time-based lanes and older projects are unchanged.
- Broadcast automation now covers channel pan, the ten broadcast buses and the broadcast master, with a lane editor (row menu *Edit automation lane...*, Setup *Edit lanes...*): add, move and delete points.
- Arrangement context menus in the style of Live: clip (Cut, Copy, Paste, Duplicate, Delete, Split here, Split at playhead), track header (Mute, Solo, Rename, Duplicate, Delete, Insert audio or MIDI track) and empty lane (Paste here, insert tracks, Add marker here), with Cmd/Ctrl+C, X, V, D, E, R, T, Shift+T, Delete and 32-step Undo/Redo.
- AI Control Room on the AI Engineer page: type a request (vocal processing, instrument balance, EQ corrections, dynamics, broadcast mix, mastering). **Preview changes** lists bounded changes to the built-in processors with the measured reason and recommends installed plugins by name; reject rows, **Apply**, **Undo**. Nothing changes before Apply; while live, playing or recording, Apply asks for approval. Rule-based and local.
- Page headers show the workspace description beside a larger title, as in the approved frames.
- Output spectrum bars styled like the approved frame (narrow rounded bars, quieter bands dimmer, short release).
- Arrangement ruler from the keyboard: Left/Right move one bar (tempo-aware), Shift+Left/Right jump between markers, Home/End, Alt+Left/Right move the marker at the playhead, F2 renames it, Shift+F10 opens the ruler menu.
- **Latency...** on the Instruments page measures MIDI input latency with a MIDI loopback cable and estimates key-to-sound time at the current buffer.
- New end-to-end tests: house mixer controls (`testMixerControls`), Arrangement controls (`testArrangementControls`) and plugin scanning with a crashing, hanging and cancelled helper (`testPluginScanning`). The Arrangement Delete dialog now goes through one guarded path that ignores a confirmation for an arrangement that changed meanwhile.
- Project format 16 (tempo map, instrument rack, broadcast pan/bus/master lanes). Format 15 and older projects open unchanged; format 16 projects do not open in rc1.

## 0.29.0 release candidate 1

- Online update: **Settings → About Pulse Studio → Check for updates** looks for a newer published release of this project on GitHub, shows its notes, downloads the package for this platform and checks it against the release's SHA-256 list before offering **Install**. Windows runs the installer (Pulse Studio closes through its normal quit path); macOS opens the disk image; Ubuntu copies the `apt install` command. Nothing runs while LIVE is on, audio is playing or recording, nothing is downloaded or installed without a click, and release candidates are offered only if **Include release candidates** is ticked. **Check when Pulse Studio starts** (off by default) only reports. `--check-update [--candidates]` prints the result from the command line. The app now reports its full version (0.29.0-rc1).

- Packaging: Ubuntu `.deb` (installs to /opt/pulse-studio with a `pulse-studio` launcher) and a macOS drag-to-install disk image, alongside the Windows installer. Every package carries the hardware checklist, the show-PC runbook and check script, and the known limitations. CI installs, upgrades, rolls back and uninstalls each package and records the package and executable SHA-256. All packages are unsigned until credentials are supplied.
- Version 0.29.0, so it installs as an upgrade over 0.28.0.
- Fix (Linux): a crash-safe effect or instrument could make one audio callback run past its deadline at the moment its helper crashed (seen locally at up to 22 ms on a 5.3 ms block). A timed futex wait on the shared audio memory stalls in the kernel while the other process exits; precise waits now block only while more than 5 ms is left and spin through the final stretch, as on Windows and macOS. Hung-helper waits now end at 2.67-2.71 ms for a 2.67 ms budget (previously up to about 3.0 ms). The instrument crash test measures the callback on an audio-priority thread, as the device does; its limit is unchanged.
- Fix: Arrangement notes on the live instrument could sound up to a few blocks early, or a note-off could be lost, when the transport waited for its read-ahead (seen on a hosted Windows run). The engine now owns the read-ahead buffer and tells the instrument before it renders whether the transport will hold this block, and notes that end inside a catch-up window are found correctly. Under heavy CPU load locally, `testLiveInstrument` went from 10 failures in 12 runs to none in 40.
- Status documents: one outstanding-requirements checklist (`docs/OUTSTANDING.md`); the issue register now reflects crash-safe Arrangement effects and instruments, quantized transitions, recording round trip, scene persistence and the latest exact-revision CI.

- Arrangement: MIDI is drawn as labelled, track-coloured parts like audio clips (matching the approved frame), and track headers show the track kind (instrument or Audio) next to the level.

- MIDI overdub now records the sustain pedal, pitch bend and other controllers along with the notes. They are saved with the project and played back through the live instrument on the exact sample; stopping or jumping releases the sustain pedal and re-centres pitch bend.

- Crash-safe live instruments: on the Instruments page, **Load in a separate process (crash-safe)** hosts the live instrument in a helper process, with MIDI passed through shared memory. If it crashes or stops responding, only the instrument goes silent, the audio callback stays within its deadline, and the page says so; load it again to restart. Its editor opens in its own window.

- Additional broadcast destinations: **Routing → Output patch** has Broadcast 2 and Broadcast 3. Each copies the finished broadcast output (AUX 1, after A/V delay and limiter) to another hardware pair, for example a stream encoder or a recorder, with its own level and arming. They never carry FOH, are disarmed with the auxiliaries, refuse a pair that is already in use, and are saved with the project (always disarmed on load).
- Scenes are saved with the project and now hold the full FOH mix: levels, pan, every channel process, DCA, bus routing and levels, and the master. Recall still needs LIVE off and does not touch broadcast settings.
- Recording round trip verified: a native test records per-track takes and the raw multichannel file through the audio callback, saves, reopens and checks every sample.

- Hardware acceptance is device-neutral: the checklist, runbook and show-PC check qualify whatever interface and driver the show uses. Behringer WING, Dante Virtual Soundcard and Focusrite are listed only as optional reference devices. The show-PC check now passes on any low-latency output device, warns when only shared-mode devices exist, fails only when there is no output device, and confirms named devices only when you pass `-ExpectDevice`. Its OS check matches the installer (Windows 10 1809 or later).

- AI Engineer per-channel frequency analysis: while analysis is on and the AI Engineer page is open, channels with signal are measured one at a time with an FFT (nine bands from 20 Hz to 20 kHz) and the results are cached and reused. Suggestions now name the actual range (below 80/160 Hz, 5-10 kHz, 1.25-5 kHz) and no longer mistake a bright but non-sibilant voice for sibilance. The audio callback copies one channel's samples at a time instead of filtering every channel on every block. The page's Analysis line shows how many channels have a current measurement.

- Automation can be edited while the arrangement plays: in the MIDI and automation panel, **Apply** on gain, pan or effect-parameter lanes updates playback within one render block with a 10 ms glide, without stopping or moving the transport. Note and instrument changes still need audio stopped.

- Send delay compensation verified: a new end-to-end test sends an impulse through channels, buses and Arrangement tracks with different plugin latencies and checks that the dry signal and the reverb/delay echo each arrive at a single sample in compensated mode, and immediately in low-latency mode. No code change was needed; the issue register entry that listed it as open was out of date.

- Crash-safe hosting for Arrangement track effects: **Load in a separate process (crash-safe)** now works on track racks too, and is saved with the project. If the effect crashes or keeps missing its render deadline, that slot passes audio through and shows how to restart it; exporting the arrangement refuses to render without it.

- Plugin automation is smoother: while a lane is moving, the effect is processed in 64-frame steps with the parameter updated for each, instead of once per render block.
- Live instrument scheduling holds steady when playback is briefly waiting for disk read-ahead, instead of cutting held notes.

- Live virtual instruments: the Instruments page can load a VST3/AU instrument. It plays from your MIDI keyboard (every enabled MIDI input) and from Arrangement tracks set to the new **Live instrument (plugin)** voice, on the exact sample. In the mixer, choose the input **Live instrument L/R** on a channel to hear it with EQ, inserts, buses and broadcast. The editor opens from the Instruments page.
- MIDI overdub: choose a track, press **Overdub**, and play while the transport runs; the notes are added to the track when the transport stops (existing notes are kept), placed where you heard them (output latency compensated). **Undo overdub** removes the last take.

- Broadcast timeline automation: the console header has **Auto: Off / Read / Touch / Write**. Write records every broadcast channel's fader and mute while the transport plays; Touch records a channel only while you hold its fader; Read plays the lanes back. Channels show an A/R/W badge; right-click a channel to clear its lane, and Setup has Clear all automation. Lanes follow channels by name when tracks are added or removed, and are saved in the project (format 15; older Pulse Studio versions will refuse these projects).
- Undo rides: in Autonomous and Hybrid modes, **Undo rides** puts unlocked faders back to 10 seconds, 30 seconds or 2 minutes ago, or to before automatic mixing started, and switches to Manual. Channels you locked by moving them by hand keep their level.

- Quantized transitions: Setlist stage view adds a jump timing control (Immediately, Next beat, Next bar, End of section). While the song is playing, Start cue queues the jump and the engine moves the transport on the exact boundary sample. The same timing applies to Arrangement marker jumps (with a dashed line where the jump will happen and a "Jump while playing" menu) and to Broadcast scene recall (Shift-click recalls immediately). Stop cancels a queued jump. The timing is saved with the project.

- Windows installer: installing over an existing copy now closes a running Pulse Studio, keeps its folder and replaces it in place; installing an older version asks first. Requires Windows 10 1809 or later. The installer adds the show-PC check (Start menu: Show-PC check) and the hardware runbook. CI signs the executable, installer and uninstaller when a code-signing certificate is configured as repository secrets, and records whether the build is signed in `build.json`.

- Show-PC check: `tools/showpc-check.ps1` records the Windows build, power plan and audio services, lists every audio device each backend can see (new `--list-devices`), runs the self-tests and a synthetic 64-channel load at 128/256/512 samples in-process and with crash-safe hosting, and writes a READY / NOT READY report. It never opens a device or arms LIVE. `docs/SHOW_PC_RUNBOOK.md` gives the order for the hands-on hardware checks. CI runs the script on Windows to keep it working.

- Plugin parameter automation on Arrangement tracks: the MIDI / Automation editor lists every automatable parameter of a track's effects (first 128 per effect) beside Gain and Pan. Draw points as for gain; values are applied at the start of each render block, only when they change. Project format 14 stores the lanes with the parameter name. On load a moved parameter is re-matched by name, and a missing one is dropped with a notice. Formats 1–13 still load.

- Out-of-process plugin hosting: tick "Load in a separate process" in Plugin Manager to run an effect in a helper copy of Pulse Studio. If the effect crashes or hangs, only its slot stops: it passes audio through and turns red, and Pulse Studio keeps running. Right-click the slot and choose Restart separate process to relaunch it with its last state. Editors open in their own window. Projects remember the hosting mode. One audio callback shares a single 70% budget across all sandboxed effects, so slow helpers cannot add up past the device deadline.

- Add `--benchmark` (PERF-01): device-free timing of the real audio callback under a 32-channel live-mix load, with percentiles against the deadline, process CPU and memory growth, a JSON report and an optional `--gate`. CI records it per platform (report only).

- Plugin safety: live and Arrangement racks bypass a plugin that outputs invalid or runaway audio (> +24 dBFS), restoring the dry signal for that block. Live racks also bypass a plugin that uses over 70% of the audio block for about 0.35 s. Plugin Manager shows the reason and per-plugin CPU, and mixer inserts turn red. A plugin that stops the app while loading is quarantined and skipped, so projects still open. After an unexpected exit, the next project opens with all plugins bypassed. Retry skipped releases quarantined plugins.

- AI Engineer suggestions: rule-based analysis of existing channel and master measurements flags clipping or very quiet inputs, low-end build-up on voices and keys, sibilant voices, vocal masking, master true peak over -1 dBTP and loudness off target. Each suggestion can be applied (Assisted, Hybrid or Autonomous mode) or dismissed, and the last change can be undone. Nothing changes without operator action. No extra audio-thread work.

- Add session markers: add with M, + Marker or a ruler double-click; drag to move, right-click to rename or delete; [ and ] jump between markers. The Dashboard lists sections with start bar and length and locates on click. Project format 13 stores markers; formats 1-12 still load.

- Lean 3D console UI (PR #2): gated repaints, cached chrome, new channel strips, Settings tabs, one-row header, collapsible left panels and page polish.

- Refine Broadcast strip controls with legible Mute, Solo, Lock, Select and Inserts labels, distinct active states and uninterrupted numeric peak readout.

- Supersede Option B with approved Option C Control Room navigation and revise Broadcast input channel strip spacing, faders, pan and routing readability.

- Adopt operator-approved Option B navigation: consistent workspace outline icons, Engineering grouping and icon-only compact rail with full tooltips.

- Make all four navigation groups independently collapsible with remembered state and selection-aware expansion. Keep compact shortcuts accessible.

- Replace numbered workspace navigation with compact, task-grouped labels, restrained selection and neutral scrolling; keep all native workspace actions.

- Add live Mute and Solo controls directly to Arrangement track headers, and align the wide transport deck and project identifier with Figma.

- Apply the approved Figma charcoal and lime tokens, flat controls, and wide studio shell dimensions across JUCE workspaces.
- Configure Broadcast automatic gain cut and boost limits per project and undo the last Assisted gain change on a track.
- Measure Broadcast true peak after the output fader and A/V delay.
- Added independent Broadcast track reverb and delay sends with smoothing, project recall and scene recall.
- Adjust Arrangement track gain, pan, mute, and solo without stopping playback. Track gain changes and mute or solo transitions use a 10 ms ramp. Projects save the current mixer values.
- Adjust per-track reverb and delay sends from the Arrangement mixer during playback.
- Trim gain and offset pan while automation plays, with the original envelopes preserved.
- Open dedicated Arrangement track insert racks with stereo effects, bypass, native editors, slot reordering, and project state recall.
- Align delayed timeline effects in compensated mode and crossfade bypass for zero-latency track effects.
- Keep an armed, explicitly patched broadcast mix running when its output pair is available and the FOH output pair is unavailable.
- Add, remove, patch and save dedicated broadcast tracks without creating or deleting house channels.
- Add independent, zero-latency stereo insert racks on dedicated broadcast tracks and all ten broadcast buses.
- Add smoothed broadcast bus sends and independent master reverb and delay returns.
- Recall dedicated broadcast scenes across unrelated FOH track edits, including bus levels, sends and master returns.
- Offer signal-based gain suggestions for the selected Broadcast track in Assisted mode. Apply them manually without moving FOH faders.

- Share an Arrangement track mixer between Arrangement and Mixer, with track selection, gain, pan, mute, solo, signal meters, and shortcuts to the assigned output rack.

- Add the Arrangement audio-device summary and real post-master spectrum.
- Open Routing Matrix from Broadcast Patch / I/O and keep the Arrangement timeline visible in mixer Details mode.
- Restore expanded, compact, and hidden monitor modes in monitoring workspaces.
- Add Mute and Solo actions to committed Arrangement track headers while audio is idle.

- Preserve the selected clip when confirming Arrangement deletion and cancel if the underlying arrangement changes.
- Require 1700 px native UI captures alongside the two existing sizes.
- Record source and CI provenance, preserve JUnit output, and verify the Windows installer's executable payload and uninstall on the build runner.
- Document corrective development requirements, open issues, and hardware acceptance.
