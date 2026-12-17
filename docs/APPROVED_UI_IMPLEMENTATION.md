# Approved native UI implementation

This is the implementation record for the owner-approved design contract in
[design/approved-ui/README.md](../design/approved-ui/README.md), approved checkpoint `035a1be`.

- Branch: `phase4a-approved-ui`.
- Implementation: Claude Local.
- Independent verification: Codex Local (see [the handoff](#handoff-to-codex-local)).
- Status: implemented and locally verified on Windows. It is **not** accepted until Codex Local verifies it independently.
- Not in scope:
  - Phase 4B, which stays on hold.
  - PH2-01, which stays open.
  - Physical-device, licensed-plugin and 128-channel performance qualification, which stays open.
  - macOS requalification.

## Checkpoints

| # | Checkpoint | Commit | Approved image |
|---|---|---|---|
| 1 | Shared navigation, header and Sections menu | `61ee90e` | all |
| 2 | Main Mixer and Main Master | `61ee90e` | main-mixer.png |
| 3 | Broadcast Mixer and Program Master | `61ee90e` | broadcast-mixer.png |
| 4 | Arrangement | `61ee90e` | arrangement.png |
| 5 | Channel Inspector and EQ | `61ee90e` | inspector.png |
| 6 | Plugin Manager, Plugins group and insert rack | `671eee6` | plugin-manager.png |
| 7 | Audio Devices, Input / Output and Routing | `51f5eec` | input-output.png, routing.png |
| 8 | Live Performance | `725cec5` | live-performance.png |
| 9 | System, Midnight, Silver and Custom appearance | `ba4f383` | appearance-palettes.png |
| 10 | Application-wide visual consistency | `ba4f383` | (shared shell and palette) |

## Corrective pass (owner brief after review of `428111c`)

The independent review found that `428111c` passed its functional tests but did not match the images closely enough. The images in `design/approved-ui/` are the specification. This pass corrects the geometry and typography; it adds no new layout. Results are measured against the images at 1672 x 941.

| Brief item | What changed | How it is checked |
|---|---|---|
| 1 Main Mixer | Strips are a fixed compact height (483 px with no optional sections, matching the image), bottom-aligned 34 px above the window edge. The fader track is about 225 px (the slider control is 249 px including the handle overhang). Taller windows keep the same strips: the space above is the workspace for optional sections. Strip name, readout, pan-label and M/S/R text are at the image's sizes (about 20 % larger than before). The bank shows no scroll bar when every strip fits. | `testApprovedUi` 1b: strip height, fader length, bottom alignment, same geometry at 1366 x 768, 1920 x 1080 and 2560 x 1440. Capture `main-mixer.png`. |
| 2 Broadcast Mixer | Same compact geometry and bottom alignment. The Program Master uses the strip pitch plus the master extra width, as the image does, instead of the taller block. Bus Sends buttons use the approved pill text. | `testApprovedUi` 1b (Broadcast row no taller than the Main strip), `testUnifiedMixer`. Capture `broadcast-mixer.png`. |
| 3 Channel Inspector | Opening the Inspector leaves only whole strips beside it (no partial 9th strip), and the strips keep their compact geometry. EQ curve filled with a channel-coloured gradient; gain shown signed (`+3.6 dB`) and Q with two decimals; band row, knob and value spacing as in the image; tab, label and insert text at the image's sizes. Knob columns never overlap the band buttons at narrow widths. | `testApprovedUi` 1b (no partial strip, geometry unchanged with the Inspector open), section 5. Capture `inspector.png`. |
| 4 Sections menu | Heading 43 px, rows 33 px, the image's text size. All nine sections (Input/Output, Inserts/FX, Sends, Returns, AI Mix, Faders, Metering, Inspector, Browser) are present and work; Main and Broadcast keep independent settings. Hidden sections remove their controls and space. | `testApprovedUi` sections 2–3. Captures `*-sections.png`. |
| 5 Plugin Manager | Three-panel layout, Plugins group and vendor groups built from the detected library (no hardcoded names or counts). Typography raised to the image's sizes. The rack's drag handle now reorders slots by dragging onto another slot (the same engine call as Move up / down). | `testApprovedUi` section 6 adds: load two effects, bypass and re-enable from the power icon, drag-reorder slot 1 to slot 4, remove with the close icon, each checked against the engine rack. Capture shows five sample inserts (in-process stand-ins named "Sample …", never user plug-ins). |
| 6 Input / Output and Routing | Layout unchanged. Friendly names, mono / stereo pairs, enable / disable, search, Apply and Cancel are covered by section 7. New check: changing the Broadcast output never moves Main. The Output column is read only by design: see below. | `testApprovedUi` section 7, `testPhase3Settings` (output independence with a simulated device). |
| 7 Arrangement and Live | Layouts kept. Track names, dB readouts, ruler numbers, Snap / Bar, dock strip text and Live panel text raised to the image's sizes. | Captures `arrangement.png`, `live-performance.png`. |
| 8 Appearance | Unchanged from `ba4f383`: System follows Windows, Silver light, Midnight dark, Custom with the Graphite preset; save, rename, delete, restore, import and export. | `testApprovedUi` section 9. Captures `appearance-graphite.png`, `appearance-silver.png`, `appearance-midnight.png`. |
| 9 Responsive | The matrix now covers 864 x 648, 1280 x 720, 1366 x 768, 1366 x 800, 1672 x 941, 1920 x 1080 and 2560 x 1440, with 125 % and 150 % renders. Mixer strips do not stretch with window height. | `matrix/layout-audit.txt`; `testApprovedUi` 1b. |

### The read-only Output column (brief item 6)

The Routing page's Output column shows where each channel's audio actually leaves: the output of the bus it feeds (Main, a bus direct out, or None). It is read only because the engine routes every channel through a bus; there is no per-channel direct output path. Making the column editable would need a new output path in the audio callback, duplicating the bus routing and adding a second place where a channel can reach a physical output. That is outside this UI pass and would need its own design and realtime review. Channel output is changed with the Bus column; Main and Broadcast masters have their own output selectors.

### Windows display scaling (brief item 9)

The matrix renders each screen at 125 % and 150 % with the same logical size, which is how JUCE draws at those Windows scales. Changing the real Windows display scale is a system setting on the owner's PC and was not changed during this unattended run. The real 100 / 125 / 150 % check stays on the owner's checklist (HARDWARE_ACCEPTANCE section 18).


### 1. Shell
The shell is the same on every workspace:
- **Header:** one 54 px row.
- **Navigation rail:** compact, icon only, with tooltips and accessible names.
- **Sections button:** a single button that replaces the toolbar buttons and opens the panel for the current workspace.
- **Settings:** the gear opens centralized Settings.
- **Window chrome:** native to the OS.

Sections only change what is displayed, never audio. The Main and Broadcast mixers keep independent Sections preferences. These preferences persist in the sections preference file.

### 2–3. Main and Broadcast mixers
- **Strips:** approved strip style 4, with faders and meters shown by default.
- **Bank:** reflows to fill the available space.
- **Masters:** the Main Master and Program Master are pinned and proportional, with no duplicate meter.
- **Measurements:** LUFS, dBTP and unavailable-output detail stay hidden until you ask for them with More or analysis.
- **Broadcast independence:** the Broadcast console keeps its own channel state and processing.

### 4–5. Arrangement and Channel Inspector
These follow arrangement.png and inspector.png:
- The Arrangement has its integrated mixer and an optional pinned Master.
- The Inspector has its EQ and dynamics tabs, plus inserts from the channel's real rack.

### 6. Plugin Manager
The navigation lists:
- All, Effects, Instruments and Favorites.
- An automatically generated **Plugins** group with a subrow for each format.
- Vendor groups.

The plugin table supports:
- Sortable columns.
- Favorites.
- Status: Enabled, or Quarantined through the plugin safety record.
- Right-click actions.

These safeguards are unchanged:
- Scan, cache, quarantine, cancellation and the format safeguards.
- Exact plugin identity.

Display rules:
- Only detected plugins are shown.
- AU appears only where JUCE hosts AU. There is no AAX.
- The insert rack collapses and scrolls when space is small.

### 7. Settings, Input / Output and Routing
**Settings navigation:** follows the approved order. OutputConfig is merged into Input / Output.

**Device bar:**
- A rate or buffer change asks first.
- It then reopens the same endpoints through `Engine::openDevice`.
- `Engine::openDevice` refuses the change while audio is in use.

**Input / Output:**
- Input and output enables are independent.
- Each channel has an editable friendly name. Its physical identity never changes.
- Mono and Stereo pairs views, search, All/None and actionable counts.
- Every edit is staged until Apply; Cancel discards it.
- Nothing is routed automatically and the device is not reopened.

**Routing:**
- One row per channel with Source, Format, Bus and Output.
- Every change goes through the strip's own guarded calls: the routing lock, LIVE / recording state and feedback protection.
- The Main and Broadcast master outputs use the engine's conflict checks.

### 8. Live Performance
The top row has three cards built from real data:
- **Setlist:** the song list. Each duration is read once from the file header.
- **Now playing:**
  - Progress and seek.
  - Previous, play/pause, next and stop.
  - Repeat, which follows the header loop.
  - Click.
  - Cue chips taken from the song's section markers.
- **Destinations:**
  - FOH (Main) level and state.
  - Stage monitors (AUX 2) level and state.
  - The DCA group buttons.

The mixer bank (`UI/LiveBank.h`) shows:
- **Bus strips:** one for each bus that has a channel assigned.
  - Pan, fader, meter, M and S.
  - These drive the mixer's own bus sliders and bus strip handlers.
- **DCA strips:**
  - Fader, mute and a meter showing the loudest member channel.
  - These write `Engine::dcaGain` / `dcaMute`, as the Stage DCA controls did.
- **Master:**
  - Fader, meter and M.
  - Its fader is the Main Master's fader.

**Analysis** opens Analytics.

Existing stage controls stay available:
- Setlist Manager, Scenes & recall, Full mixer, Routing and Open arrangement are in the Setlist menu and in Live sections.
- Jump timing, load, remove and reordering are in the More menu.

Display preferences persist with the section preferences and are display only:
- Which DCA strips are shown.
- Whether the bank is shown.

### 9. Appearance
Settings > Appearance has a **Theme** card:
- System follows Windows: Silver in light mode, Midnight in dark mode.
- An explicit Midnight or Silver choice overrides the system setting.
- Custom.
- Preview tiles.

It also has a **Custom theme** card:
- **Presets:** the Graphite preset, plus saved themes.
- **Editable colours:**
  - Background, panels, toolbar, text, icons, accent, borders, fader, knob and selection.
  - An optional meter palette.
- **Editing:** colour pickers and hex fields.
- **Theme actions:** Save as, Rename, Delete, Import, Export and Restore.

Behaviour:
- **Contrast:** text needs 4.5:1, secondary text and icons 3:1. A failing colour is corrected and the correction is reported.
- **Preview:** applies at once, with no restart.
- **Persistence:** the mode, the custom palette and the saved themes are kept in `appearance.json`.
- **Imports:** only Pulse Studio theme files are accepted (`format: pulse-studio-theme-1`, `#RRGGBB` values for the known keys).
  - Any other key is ignored.
  - An invalid value, or a file over 64 KiB, is refused.
  - Nothing is executed.
- **Audio:** every change is visual only. The audio callback reads none of it.

Palette changes also reach the main component when it has no window, such as in capture or test modes, through `pulse::look::addRoot`.

The 3D console / Flat choice is now labelled **Rendering** so it is not confused with the theme.

### 10. Consistency
These areas have no approved image of their own:
- Dashboard, AI Engineer, Instruments / MIDI, Mastering, Analytics, Snapshots / Scenes, Setlist and External.
- The other Settings pages.

They keep their layouts and functions. They now share:
- The approved palette.
- Flat rounded cards (`pulseui::approvedCards`).
- The approved control style for combo boxes, text buttons and text fields (`pulse::approvedui::styleTree`).

`styleTree` only sets display properties: it never changes bounds, text, state or callbacks, and it undoes exactly what it set. Strip buttons (M / S / R), insert slots, timeline header actions and multi-line buttons keep their own look. Buttons with a status colour keep that colour, for example record and stop.

## Owner-approved amendments: how each is met

| Amendment | Implementation | Test |
|---|---|---|
| One Sections button replaces toolbar buttons; display only; Main and Broadcast independent | HeaderBar / SectionsPanel, mainSections / broadcastSections | testApprovedUi §1–3 |
| Settings gear opens centralized Settings | HeaderBar::onSettings → openSettings | testApprovedUi §1, §7 |
| Faders and meters visible by default; bank reflows | MixerSections defaults; fitPitch | testApprovedUi §2, testUiCorrection |
| Masters pinned, proportional, no duplicate meter; LUFS/dBTP/unavailable output hidden until More / analysis | MainStereoMaster, Program Master | testApprovedUi §2–3 |
| Mixer look follows the Main image (no green decoration, meter semantics, compact rail, no repeated title) | ConsoleLook approved properties, remap of the legacy green | testApprovedUi §1–2 |
| Plugins group (not hardcoded manufacturers); safeguards; favorites; categories; identity; scroll/collapse; no fake AAX | PluginBrowser approved mode | testApprovedUi §6, testPluginSafety, testPluginSandbox |
| Input / Output: independent enables, friendly names, Mono/Stereo pairs, search, All/None, counts, Apply/Cancel, staged, no auto routing, no silent restart | ApprovedIoPage | testApprovedUi §7, testP3ASettingsWindow |
| Routing separate; collision guards intact | ApprovedRoutingPage through strip / engine guarded calls | testApprovedUi §7, testPhase3StripRouting, testOutputAssignment |
| Appearance: System / Midnight / Silver / Custom, Graphite preset, no Obsidian, editor fields, contrast, preview, restore, save/rename/import/export with validation, persistence, no restart, no audio impact, no code in imports | ApprovedAppearancePage, AppearanceRuntime | testApprovedUi §9 |

## Test contract changes

Each change follows from the approved design. None of them weakens an assertion about engine state.

- **testP3ASettingsWindow:** reads the Input / Output and Routing pages through `pageForCategory`, which returns the approved pages in style 4.
- **testPhase3Settings:**
  - In style 4, `pageFor` is approval-aware.
  - The approved navigation merges Output into Input / Output, so it lists one category less.
  - The legacy Routing tab check is skipped when the approved Routing page is shown.
- **testWorkspaceNavigation:** Broadcast's Patch and the routing settings action expect the Routing *page* (`pageForCategory(Routing)`) to be visible, not the legacy matrix specifically.
- **testUnifiedMixer (corrective pass):** in the approved style only, closing the insert block must leave the fader at least as long as before instead of strictly longer, because the compact bank shrinks rather than stretching the fader (brief item 1). The equal-length check across strips is unchanged, and the legacy styles keep the strict check.
- **testApprovedUi:** a new group, registered in `--test-stems` and also run alone with `--test-approved-ui`. Its sections:
  - 1 Shell.
  - 1b Compact mixer geometry (corrective pass).
  - 2 Main.
  - 3 Broadcast.
  - 4 Arrangement.
  - 5 Inspector.
  - 6 Plugin Manager.
  - 7 Settings / I/O / Routing.
  - 8 Live Performance.
  - 9 Appearance.

## Documented differences from the images (not faked)

The README requires that unsupported sample controls are not faked. These differences are documented here.

| Screen | Image shows | Native build | Why |
|---|---|---|---|
| All captures | Sample meters, waveforms, plugins, devices, setlist | Synthetic sample data in the capture (see `UiAudit.h`) | Captures load no user audio, plugins or devices; the data is labelled sample in code |
| All captures | Device online | Device Offline / Not running | Captures open no audio device |
| Main / Broadcast | 9th strip partly visible behind the Inspector | Whole strips only when the Inspector is open; with more strips than fit, the bank scrolls | The image's own Inspector screen shows whole strips |
| Arrangement | Marquee tool | Not present | No marquee selection tool in the timeline editor |
| Plugin rack | Loaded plugins (Pulse EQ, …) | Capture-only in-process stand-ins named "Sample EQ", "Sample Dynamics", … | Captures never load the user's plug-ins; the stand-ins exist only during the capture |
| Broadcast buses | Pan knob | Sends button in the pan row | Broadcast buses have no pan in the engine |
| Program Master | Pan knob, L / R | Program input gain knob in the same place; "OFFLINE" when no device | No master pan in the engine |
| Main Master | Pan knob | Pan-row space kept empty | No master pan in the engine |
| Routing | Per-channel Output column | Read-only bus output (Main / None / bus name, bus direct out) | The engine routes channels to buses; there are no per-channel direct outputs |
| Input / Output | Footer about restarts; legacy presets | Footer explains that staged changes do not restart the device; Driver channels are in Sections; All/None replace Offer all / Stereo only / Mono only | Contract: never silently restart; actionable counts |
| Settings nav | Fewer categories | Also General, Monitor Mixes, Performance, Shortcuts, Advanced, search, Window / x | Existing settings must stay available |
| Live: bus strips | M S R | M S | Buses have no record arm in the engine |
| Live: DCA strips | Pan knob | No pan | DCAs are gain/mute groups; no DCA pan in the engine |
| Live: DCA names | Band / Vocals / Hosts / Music | Drums, Bass, Keys, Guitars, Lead, BGVs, Pastor, Other | The existing DCA names (the Stage DCA controls) |
| Live: transport | Link button | Click (metronome) button | No link feature exists; click is the existing stage control |
| Live: Analysis | Collapsed analysis bar | Analysis opens Analytics | Analytics holds the existing analysis views |
| Appearance image | Graphite labelled Default | System is the default (README final decision); Graphite is the Custom preset | README "Appearance final decision" supersedes the image label |
| Appearance page | No image of the Settings page | Settings shell card layout (Theme, Custom theme, Workspace preferences) | No new major geometry: same shell, cards and controls as Input / Output; owner visual review requested |

## Verification evidence

Evidence is in `docs/evidence/approved-ui/`:
- Native captures at 1672x941.
- The size and DPI matrix in `matrix/`.
- `layout-audit.txt`.
- `comparison.md`, which quantifies the differences against the approved images.
- The test logs.
- The performance comparison.
- The build manifest.

The source SHA for the evidence is recorded in the evidence README.

Results at `2d31fd1`, the corrective pass (clean `tools/build-windows.ps1` build, Windows 11, MSVC 19.44, version 0.29.0-rc2, built 2026-12-17 16:06 UTC):

- Executable: `C:\Users\<user>\Documents\PulseStudio-builds\2d31fd1a4b\dist\Pulse Studio.exe`, SHA-256 `7DB9CBDB7A5FF0CC1A7F2622E04FFE902FC637B2F82264C0CFF622FF724E36A6`. Unsigned. No installer was built.
- Tests: CTest passed, `--test-asio` passed, `--test-stems` 168/168, `--test-phase4a` 19/19 on the same executable. On the earlier dev build, three timing-sensitive groups (`testBroadcastInventory`, `testUniversalRouting`, `testKeyboardLayering`) failed once while other programs loaded the PC (a 2-channel callback took 3.9 ms instead of 0.2 ms) and passed on an immediate rerun; all three passed in the verified build.
- Layout audit over 113 matrix captures at 7 sizes: 0 findings.
- Compared with the images (`compare/comparison.md`): Main Mixer coarse difference 19.5 → 7.4 and edge overlap 26 % → 48 %; Broadcast 20.4 → 10.7 and 17 % → 37 %; Inspector 18.2 → 7.9 and 19 % → 40 %. The other screens changed little, as expected.
- Performance against `ba4f383` (`performance.md`): in clean runs 0 deadline misses for both, p99 0.07–0.16 ms, peak working set 264 MB against 267 MB. The PC was busy with other programs, so CPU-time differences are not resolvable; the pass changes no audio-engine file.

Earlier results at `ba4f383` (clean `tools/build-windows.ps1` build, Windows 11, MSVC 19.44):

- Tests: CTest passed, `--test-asio` passed, `--test-stems` 168/168 (167 existing groups plus `testApprovedUi`), `--test-phase4a` 19/19.
- Executable SHA-256: `63C7B94D4E204F3B213937605A3CBA256062FD892563546F1897D7A5E8F447EB`. Unsigned. No installer was built.
- Layout audit over 72 matrix captures: 0 findings.
- Performance against `951eb99` is within run-to-run noise:
  - 0 deadline misses.
  - Callback p99 0.075–0.175 ms against 0.067–0.174 ms.
  - Peak working set 273 MB against 285 MB.
- Comparison with the 8 images at 1672 x 941:
  - Coarse (1/8 scale) mean colour difference 12–20 of 255.
  - Mean colour within a few levels.
  - The per-pixel differences come mostly from sample content: meters, waveforms, names and device state. See `compare/comparison.md`.

Still open, and outside this work:
- PH2-01.
- macOS requalification.
- 128-channel performance.
- Physical-device acceptance, including real 125 / 150 % Windows scaling on the show PC.
- Licensed plug-ins.

## UI requirements UI-001 … UI-083

Status values:
- **Implemented**: implemented and locally verified by the named test or capture. Every item still needs Codex Local's independent verification.
- **Exception**: a difference that is documented above.

Evidence names refer to `docs/evidence/approved-ui/`.

| ID | Implementation | Evidence | Test | Status |
|---|---|---|---|---|
| UI-001 | Approved shell and palette on every screen | all captures | testApprovedUi §1 | Implemented |
| UI-002 | Approved images implemented as the native layout | captures vs design/approved-ui, comparison.md | testApprovedUi §1–9 | Implemented |
| UI-003 | Legacy decorative green remapped to the neutral accent | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-004 | Shared fonts, icons, cards and control style (styleTree) | sheet of all workspaces | testApprovedUi | Implemented |
| UI-005 | No dashboard tiles on approved screens; other workspaces keep their layout in the shared shell | dashboard.png | — | Implemented |
| UI-006 | Original layout per approved images | captures | — | Implemented |
| UI-007 | Collapsed rail, no titles/descriptions, bank reflow | main-mixer.png | testUiCorrection | Implemented |
| UI-008 | Workspace title/description hidden; Sections replaces toolbars | all captures | testApprovedUi §1 | Implemented |
| UI-009 | Rail starts compact | main-mixer.png | testApprovedUi §1 | Implemented |
| UI-010 | Icons with tooltips and titles | — | testApprovedUi §1 | Implemented |
| UI-011 | Navigation labels toggle in Sections; keyboard reachable | main-mixer-sections.png | testApprovedUi §1 | Implemented |
| UI-012 | Collapsible categories in labelled mode | — | testWorkspaceNavigation | Implemented |
| UI-013 | Compact rail width | captures | testApprovedUi §1 | Implemented |
| UI-014 | No decorative numbering | captures | — | Implemented |
| UI-015 | Navigation state persists | — | testWorkspaceNavigation | Implemented |
| UI-016 | Approved strip | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-017 | Densities retained (Narrow / Standard / Expanded) | matrix | testUiCorrection | Implemented |
| UI-018 | Fader and stereo meter aligned per strip layout | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-019 | dB readouts editable by double-click | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-020 | Channel colour bars | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-021 | Rotary pan | main-mixer.png | testMixerControls | Implemented |
| UI-022 | M / S / R | main-mixer.png | testMixerControls | Implemented |
| UI-023 | Inserts section in Sections | main-mixer-sections.png | testApprovedUi §2 | Implemented |
| UI-024 | Bank paging, pinned master | matrix | testUnifiedMixer | Implemented |
| UI-025 | Main image is the default strip (style 4) | main-mixer.png | testApprovedUi §1 | Implemented |
| UI-026 | No Mixer heading / description | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-027 | Neutral accent | main-mixer.png | — | Implemented |
| UI-028 | Approved fader caps | main-mixer.png | — | Implemented |
| UI-029 | Compact master | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-030 | Proportional master width | matrix | testApprovedUi §2 | Implemented |
| UI-031 | Master pinned while paging | — | testUnifiedMixer | Implemented |
| UI-032 | LUFS / dBTP / unavailable output hidden by default | main-mixer.png | testApprovedUi §2 | Implemented |
| UI-033 | More / analysis shows measurements and routing | — | testApprovedUi §2 | Implemented |
| UI-034 | Dedicated Broadcast console | broadcast-mixer.png | testApprovedUi §3 | Implemented |
| UI-035 | Same visual system | broadcast-mixer.png | testApprovedUi §3 | Implemented |
| UI-036 | Compact Program Master | broadcast-mixer.png | testApprovedUi §3 | Implemented |
| UI-037 | Independent Broadcast channel controls | — | Broadcast regression groups | Implemented |
| UI-038 | Independent Broadcast routing | routing.png | testApprovedUi §7 | Implemented |
| UI-039 | No mandatory LIVE / feed / arm switch | broadcast-mixer.png | testApprovedUi §3 | Implemented |
| UI-040 | Loudness diagnostics on demand | broadcast-mixer-sections.png | testApprovedUi §3 | Implemented |
| UI-041 | Collapsible analysis, no duplicate output meter | broadcast-mixer.png | testApprovedUi §3 | Implemented |
| UI-042 | No duplicate Main processing | — | Broadcast regression groups | Implemented |
| UI-043 | Approved timeline | arrangement.png | testApprovedUi §4 | Implemented |
| UI-044 | A track for each Main channel | arrangement.png | Phase 4A groups | Implemented |
| UI-045 | Shared names / colours / record states | arrangement.png | Phase 4A groups | Implemented |
| UI-046 | Readable track headers | arrangement.png | testApprovedUi §4 | Implemented |
| UI-047 | Waveforms and MIDI from real data (capture: generated sample audio) | arrangement.png | Phase 4A groups | Implemented |
| UI-048 | Track heights | — | Phase 4A groups | Implemented |
| UI-049 | Horizontal / vertical zoom | — | Phase 4A groups | Implemented |
| UI-050 | Collapsible library / Inspector | arrangement sections | testApprovedUi §4 | Implemented |
| UI-051 | Integrated collapsible mixer | arrangement.png | testApprovedUi §4 | Implemented |
| UI-052 | Clip / track context menus | — | Phase 4A groups | Implemented |
| UI-053 | Record to tracks; Phase 4B separate | — | Phase 4A groups | Implemented (4B on hold) |
| UI-054 | Collapsible Inspector | inspector.png | testApprovedUi §5 | Implemented |
| UI-055 | Inspector not permanent | main-mixer.png | testApprovedUi §5 | Implemented |
| UI-056 | EQ / dynamics / sends / effects tabs | inspector.png | testApprovedUi §5 | Implemented |
| UI-057 | Insert slots | plugin-manager.png | testApprovedUi §6 | Implemented |
| UI-058 | Empty / active / bypass state | plugin-manager.png | testApprovedUi §6, testHardwareInsert | Implemented |
| UI-059 | Quick plugin selection / editor | plugin-manager.png | testApprovedUi §6 | Implemented |
| UI-060 | Advanced controls in menus / Sections | plugin-manager-sections.png | testApprovedUi §6 | Implemented |
| UI-061 | Technical information on demand | — | testApprovedUi §6 | Implemented |
| UI-062 | Centralized Settings | settings-*.png | testApprovedUi §7, testPhase3Settings | Implemented |
| UI-063 | Backend / device selection | input-output.png, settings-audio-devices.png | testApprovedUi §7 | Implemented |
| UI-064 | Independent mono / stereo input configuration | input-output.png | testApprovedUi §7 | Implemented |
| UI-065 | Friendly physical channel names | input-output.png | testApprovedUi §7 | Implemented |
| UI-066 | Bus and signal routing | routing.png | testApprovedUi §7 | Implemented (Output column exception) |
| UI-067 | Hardware support unchanged (JUCE device types) | — | testHardwareAssignment | Implemented; physical devices open |
| UI-068 | Simple defaults, advanced in Sections | routing-sections.png | testApprovedUi §7 | Implemented |
| UI-069 | One header row | all captures | testApprovedUi §1 | Implemented |
| UI-070 | Play / Stop / Record / Loop / tempo | all captures | testApprovedUi §1 | Implemented |
| UI-071 | No duplicate shortcuts in the header | all captures | testApprovedUi §1 | Implemented |
| UI-072 | Compact title | all captures | — | Implemented |
| UI-073 | No workspace descriptions | all captures | testApprovedUi §1 | Implemented |
| UI-074 | Aligned timecode | all captures | — | Implemented |
| UI-075 | No header clipping 1000–1400 px | matrix 1366x768 | testUiCorrection | Implemented |
| UI-076 | Essential controls on small windows | matrix 864x648 | testUiCorrection | Implemented |
| UI-077 | Laptop and desktop layouts | matrix | layout-audit.txt | Implemented |
| UI-078 | 100 / 125 / 150 % | matrix @100/@125/@150 | layout-audit.txt | Implemented (rendered scale; physical DPI on the show PC open) |
| UI-079 | No overlap / clipping | matrix | layout-audit.txt | See layout-audit.txt |
| UI-080 | Scroll or collapse | matrix | testUiCorrection | Implemented |
| UI-081 | Low CPU / RAM | performance.md | — | See performance.md |
| UI-082 | Efficient meters / waveforms (RepaintGate, cached chrome) | performance.md | testUiCorrection | Implemented |
| UI-083 | No GUI disruption of audio (no callback changes) | performance.md | ASIO / CTest | Implemented |

## Handoff to Codex Local

Please verify independently, on branch `phase4a-approved-ui` at the final commit:

1. Run `tools/git-sync-check.ps1`, then `tools/build-windows.ps1`. Confirm the build manifest SHA matches.
   For the corrective pass, start from the side-by-side sheets in `docs/evidence/approved-ui/compare/` and `testApprovedUi` §1b.
2. Run the regression groups and confirm none of their assertions are weakened:
   - `--test-stems` (all groups), `--test-phase4a` and `--test-approved-ui`.
   - CTest.
   - The ASIO probe.
3. Run `--capture-approved <folder> --matrix`. Compare every capture with the exact image in `design/approved-ui/`.
4. Exercise each control from its handler to engine state and back to visible feedback, on a real device where possible:
   - Live bank faders and mutes against bus, master and DCA state.
   - Routing and Input / Output Apply and Cancel.
   - Appearance import, export and persistence.
5. Review the differences table above. The owner decides any visual exception.
6. Repeat the performance comparison with `ba4f383` on an idle PC (this run was disturbed by other programs).
7. Record your results separately. Do not merge into main.
