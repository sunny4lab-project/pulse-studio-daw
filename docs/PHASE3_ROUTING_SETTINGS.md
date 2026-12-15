# Phase 3 · Universal Audio Routing and Centralized Settings

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

Branch `phase3-universal-routing-settings`, created from `audit/phase2-independent` at `11ad502` (corrective source `119d46b`). Not merged into `main`, no release. The rollback checkpoints `phase1-audit`, `phase2-ultra-low-latency` and `audit/phase2-independent` are unchanged.

Status: software implemented, **simulated evidence only**. Phase 1 and Phase 2 physical acceptance stay open. Phase 2 is still not approved for unrestricted low-buffer FOH operation, and nothing here claims physical FOH or IEM readiness. The recording and Arrangement phase has not started.

## 1. What changed

### Settings window (P3-01, P3-02, P3-03)

- One gear button at the right of the header (tooltip names Ctrl+, / Cmd+,) opens Settings. The same shortcut toggles it, Esc or × closes it and returns to the workspace that was open before. The Settings rail icon opens it too.
- Settings is a navigator panel with a search field and 13 categories: General, Audio Devices, Input Configuration, Output Configuration, MIDI Devices, Routing and Patching, Monitor Mixes, Plugins, Recording, Performance and Latency, Appearance, Keyboard Shortcuts, Advanced.
- Categories reuse the existing pages, so no second configuration system exists: Audio Devices is the existing device page, Routing and Patching is the existing Routing workspace (matrix, input patch, output patch, buses, monitor mixes), Monitor Mixes is the Phase 2 page, General and Appearance are the two halves of the existing Settings page, Advanced is the existing broadcast/advanced page. New pages exist only where nothing existed: Input Configuration, Output Configuration, MIDI Devices, Plugins (a summary that opens the Plugin Manager), Recording (read-only), Performance and Latency (processing mode, the Phase 2 latency report and callback health), Keyboard Shortcuts.
- Search matches names, descriptions and keywords (for example "alias", "mono", "buffer", "IEM").
- Routing moved off the navigation rail into Settings; production workspaces (Mixer, Broadcast, Live, Arrangement) are unchanged. Channel strips and track menus have "Routing settings…" for quick access.
- Opening, closing and switching categories never restarts or reopens the audio device (`testPhase3Settings`).

### Hardware channel configuration (P3-04, P3-05, P3-06)

- Input Configuration and Output Configuration list every channel the driver enables, as Stereo pairs (1/2, 3/4, …) and Mono channels. Each row has an Offer switch, the driver's own channel name and an editable name.
- Offered Mono channels and Stereo pairs are what normal selectors show. Presets: Offer all, Stereo pairs only, Mono only. "Driver channels…" opens the existing channel selection panel (which channels the driver opens).
- The offer layout and pair names are saved per backend and device next to the existing channel aliases (`audio-channel-aliases.xml`), so a different device has its own layout and a reconnected device gets its layout back. Projects are not touched.
- Output Configuration also has the Main Master and Broadcast Master output selectors, each with No output (internal).
- No manufacturer, model or channel-count rules. Tested from 2 to 256 channels on separate-endpoint and single-driver backends, input-only and output-only devices (`testPhase3DeviceMatrix`).

### Simplified Mono / Stereo selection (P3-07, P3-08, P3-09)

- One Source list replaces the separate "Input L / Mono" and "Input R / Stereo" boxes in normal use: No input, then Mono (`Input 1 - Kick`), Stereo (`Input 3/4 - Keys`, or `Input 9/10 - Choir L / Choir R`), and Instruments (`Instrument 1 - Piano`).
- Applies to Main channel strips (route menu and inspector), Arrangement track input menus, Broadcast channel input menus, and the input patch.
- Custom nonconsecutive pairs remain under "Advanced (custom pair)", with the previous Left / Right lists.
- An assignment that is not in the offered list (hidden channel, disabled channel, custom pair, other device) is shown as "Current: … (not enabled)" and is never changed (`testPhase3ChannelLayout`, `testPhase3StripRouting`).
- Raw internal indexes are no longer shown (`In 257` for an instrument, `N | name`). Instruments are labelled as instruments; Broadcast inputs never offer instruments (unchanged behaviour).
- Output selectors (Main Master, Broadcast Master, AUX and monitor mixes, Broadcast copies) list Stereo pairs then Mono outputs, using the same names. A Mono output uses the existing custom-slot mechanism (L+R folded to one channel). Advanced custom pairs stay available.

### Masters and buses (P3-10, P3-11, P3-12)

- Main Master and Broadcast Master each pick their own output or No output; both process internally without one. No LIVE button, feed enable, arm/disarm, mandatory AUX outputs or mandatory Broadcast 1/2/3 destinations were added.
- Bus view (Routing and Patching > Buses & flow) shows only bus → Master by default. "Advanced routing" reveals direct outputs, pre-fader sends, insert keys, presets and loopbacks. It opens by itself if a project already uses any of them, so nothing in use is hidden. Reverb and delay sends are unchanged. The flexible grouping architecture was not implemented.

### Safety kept (P3-13)

Output conflict detection, feedback prevention, device recovery, the Main / Broadcast / Control Room independence, recording integrity, the callback gate for structural edits and latency measurement safety are unchanged. No audio-thread code changed. Unknown outputs are never assigned automatically, existing projects are never rerouted, and hiding a channel in the layout only removes it from future choices.

## 2. Before and after routing workflow

| Task | Before (11ad502) | After (Phase 3) |
| --- | --- | --- |
| Find device and channel settings | Audio Devices, Routing and Settings were separate rail entries with their own tabs | One gear button, one Settings panel with 13 searchable categories |
| Patch a mono mic | Strip route menu: choose Input L / Mono, then make sure Input R / Stereo is None | Source: Mono > `Input 1 - Kick` |
| Patch a stereo keyboard | Choose Input L = 5, Input R = 6 in two lists | Source: Stereo > `Input 5/6 - Keys` |
| Patch L = 3, R = 8 | Two lists | Source > Advanced (custom pair) > same two lists |
| Limit what operators see | Not possible; every enabled channel in every list | Input/Output Configuration: Offer switch per Mono channel and Stereo pair |
| Name a stereo pair | Name each side | Pair name (`PA`, `Stream`) or both side names |
| Route Main / Broadcast to a mono speaker | Custom output dialog | Output list > Mono > `Output 6 (mono)` |
| Bus routing | Output, direct out and four send buttons on every bus row | Output only; Advanced routing on demand |

Screenshots: "before" in `docs/evidence/phase3/screenshots/before-*.png` (custom pair picker and channel names dialog at 11ad502); "after" in the same folder. The complete sets (35 after, 8 before) are in the project files under `phase3/screenshots/`. Popup menus cannot be captured by the headless capture tool; the menu structure is covered by `testPhase3StripRouting`.

## 3. Regression results (Linux, VM)

| Check | Result |
| --- | --- |
| Baseline `--test-stems` at 11ad502 | 132/132 pass |
| `--test-stems` at Phase 3 | **138/138 pass** (132 existing + 6 new), exit 0 |
| `--test-phase3` | 6/6 pass |
| CTest `pulse_dsp_tests` | pass |
| `--capture-settings` | 35 images, exit 0 |

New groups: `testPhase3ChannelLayout`, `testPhase3DeviceMatrix`, `testPhase3StripRouting`, `testPhase3Outputs`, `testPhase3BusDefaults`, `testPhase3Settings`. One existing expectation changed text only (`testUniversalRouting`: the mono output item now reads `Output 7 (mono)`); `testWorkspaceNavigation` now opens Routing through the navigator. No latency, performance or isolation test was weakened.

Acceptance list coverage: settings navigation, expansion and collapse, search, responsive layouts at 864 / 1360 / 1700 (`testPhase3Settings`); device configuration and 2-256 channel matrix, reconnection, input-only / output-only (`testPhase3DeviceMatrix`); mono / stereo input activation, aliases, pair names (`testPhase3ChannelLayout`); input patching (`testPhase3StripRouting`); mono / stereo outputs, Main / Broadcast independent routing, No output, output conflict (`testPhase3Outputs`); virtual instrument routing (`testPhase3StripRouting`, `testPhase3ChannelLayout`); optional monitor mixes (Phase 2 groups plus mono outputs in `testPhase3Outputs`); project save / recall and legacy load (`testPhase3Settings`, `testPhase3BusDefaults`); audio continuity (no device restart while using Settings, `testPhase3Settings`).

Windows, macOS and Ubuntu CI: 138/138 on each, see section 8.

## 4. CPU and RAM

Audio engine benchmark, same VM, interleaved runs of the 11ad502 and Phase 3 binaries, 5 s each (`docs/evidence/phase3/ab.txt`):

| Workload | Callback mean % of deadline, before → after | Process CPU before → after | RSS before → after |
| --- | --- | --- | --- |
| 48 ch, 256 smp | 7.56 / 7.71 → 7.33 / 7.07 | 10.3 % → 9.8 % | 15 → 17 MB |
| 48 ch, 32 smp | 8.22 / 8.35 → 8.53 / 8.35 | 11.2 % → 11.4 % | 15 → 16 MB |
| 64 ch, 64 smp, 8 monitor mixes (6 runs) | 10.35-13.21 → 10.56-11.67 | 14.0-17.5 % → 14.2-15.3 % | 15 → 17 MB |
| 32 ch, 128 smp, Broadcast mix | 7.78 / 8.12 → 7.83 / 7.70 | 9.5-10.0 % → 9.5 % | 15 → 17 MB |

No audio-thread code changed, so differences are VM noise. In the 64-channel monitor case the median callback was 1-2 % higher in every Phase 3 run (10.2-10.3 % vs 10.0-10.1 % of deadline); deadline misses happened in both binaries and were all classified "pre-empted". RSS is about 2 MB higher because the binary is larger (new pages).

UI cost (`testPhase3Settings`): 0.03 ms per category switch over 130 switches, no resident-memory growth while switching, message-thread timer tick 0.004-0.009 ms with Mixer, Input Configuration or Performance open. Building a 256-channel source list takes 0.14-0.29 ms (message thread only).

## 5. Project migration

- Projects keep their routes exactly: the channel layout and pair names are device settings, not project data, and hiding a channel never changes a saved route (`testPhase3Settings` saves, reloads and loads a legacy project and compares every source, right source and output).
- Legacy bus outputs load on Main; buses route to their Master by default (`testPhase3BusDefaults`).
- The Phase 1 migration (legacy AUX 1 pair → Broadcast Master, owner decision P1-AUD-04) is unchanged.
- No project format change, and nothing new is saved in the project, so projects still open in the previous builds.

## 6. Remaining limitations

- Settings is a panel inside the main window (navigator over the workspace area), not a separate OS window, so it never covers the meters of another window and closes without interrupting audio. A detachable window can be added if preferred.
- Recording settings are read-only in this phase (take management belongs to the next phase, which waits for Phase 3 review).
- UNI-IO-02 remains: instruments use virtual inputs 256-271, so devices with more than 256 physical inputs cannot use instruments.
- The header Broadcast status in the screenshots reads "Output Unavailable" because the preview device does not process audio; the status is set by the running callback.
- All evidence is simulated with virtual devices on Linux; physical devices, Windows and macOS hardware and the show PC are not verified.
- Phase 2 limitations remain open: PH2-01, low-buffer FOH qualification, insert warning before insertion, cross-platform requalification.
- These screens are design previews for review before being finalised.

## 7. Files

New: `Source/ChannelLayout.h`, `Source/UI/SourceMenu.h`, `Source/UI/SettingsNavigator.h`, `Source/Pages/HardwareChannelsPage.h`, `Source/Pages/SettingsCategoryPages.h`, `Source/Phase3Tests.h`, this report, `docs/evidence/phase3/`.

Modified: `Source/AudioEngine.h` (layout and pair-name accessors, `layoutSerial`), `Source/UniversalRouting.h` (layout and pair-name storage), `Source/Main.cpp` (Settings wiring, tests, `--test-phase3`, `--capture-settings`), `Source/MixerStrip.h`, `Source/Pages/InputPatchPage.h`, `Source/Pages/BroadcastPage.h`, `Source/Pages/OutputTargetPicker.h`, `Source/Pages/MonitorMixPage.h`, `Source/Pages/SignalFlowPage.h`, `Source/Pages/SettingsPage.h`, `Source/Pages/RoutingPage.h`, `Source/Pages/AudioDevicePage.h`, `Source/UI/HeaderBar.h`, `Source/UI/NavigationRail.h`, `Source/UI/WorkspaceManager.h`, `Source/UniversalRoutingTests.h`, and the documents listed in the commit.

Run: `"Pulse Studio" --test-phase3`, `--test-stems`, `--capture-settings` (writes PNGs to the working folder; use `xvfb-run` on Linux).

## 8. CI

CI run [49402064629](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49402064629) at `574296c`: Windows, macOS and Ubuntu green, 138/138 native groups on each (all six `testPhase3*` pass on all three). Earlier run [49398015972](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/49398015972) at `3476194` also green. Windows test installer (unsigned) SHA256 `4D002956C2CB76FB89D7CCFF78B1155B9CBEE2393D33B735D4034AF8E351AFA8`, executable `0C2CA29F073715FFF1020F17707F760C731A2A359E77523734966520A4BE40B5`. This is a test build, not a release.
