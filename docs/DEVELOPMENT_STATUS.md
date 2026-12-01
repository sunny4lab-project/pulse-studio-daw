# Development status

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
- Hardware acceptance is pending for WING USB, Dante DVS, a reference interface, FOH and broadcast isolation, physical stereo return and A/V sync, licensed plugin chains, true-peak measurement, and CPU/RAM and callback deadline testing. Use the [hardware checklist](HARDWARE_ACCEPTANCE.md).

## Changes under verification

### Phase 1 hosted result · 2026-12-01

GitHub Actions run [46589276445](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46589276445) passed on Windows, macOS, and Ubuntu at `de1705a1d9b4265ff03d9d53bf793a417480a6eb`. All three ran CTest. Windows also passed startup, ASIO registration, native regression, required UI captures at 864, 1360, and 1700 px, and installer payload and uninstall validation. The run publishes JUnit reports, native logs, screenshots, and a Windows installer manifest carrying source and executable hashes. Physical audio and exact design parity remain separate checks.

### Phase 2 changes

- Phase 2A moves timeline gain, pan, mute, and solo to lock-free parameter storage. The render thread applies 480-frame ramps to the summed stereo track while playback continues. The existing read-ahead buffer affects when edits become audible and when meter values appear. Transport and structural edits retain their existing guarded paths.
- Regressions cover gain and pan changes across consecutive render blocks, mute and solo transitions, bounded sample steps, continuous cursor position, overlapping clips, mixer synchronization while LIVE is flagged, and project recall of updated mixer values.
- Each timeline strip has two smoothed post-fader sends into the existing master reverb and delay returns. The returns still use their existing enable switch. Project files persist the sends, with zero defaults for older sessions. Offline timeline export retains its dry path.
- Automated tracks expose a live gain trim and pan offset over the existing curves, with neutral defaults for older projects. Regression tests cover signal changes and persistence of the trims and sends. Editing envelope points while playing, dedicated track inserts, their parameter controls and send delay compensation remain open.
- Playback-safe controls passed CI at [62bd5fe](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46600896033), and automation trims and sends passed the Windows, macOS and Ubuntu matrix at [4b5a347](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46602007972).
- Phase 2B adds dedicated stereo track FX. Structural changes suspend the idle timeline reader before changing plugin ownership. Process exceptions return dry signal and mark the track rack bypassed. Projects use format 10 for track plugin state and still load previous versions. Dry export retains its existing route.
- In compensated mode the timeline aligns track signals to the longest planned track rack before bus routing. The engine includes that latency in its downstream alignment plan, including the direct track send returns. Delayed effects are skipped in low-latency mode. Zero-latency bypass crossfades during playback. The first rack commit failed to compile because of an invalid preset-handler edit. The follow-up fixes it and adds synthetic alignment and bypass tests.
- Plugin-parameter automation, out-of-process crash isolation, and third-party plugin state acceptance remain open. Physical device timing and load measurements are separate from synthetic alignment results.
- Native regressions exercise the selected strip's Track FX shortcut and use an in-process test format to save and reload a synthetic plugin's state, latency, bypass and rack position.
- Revision `aa0d2f9437435210f972edead6927cb0b1f9c364` passed [Windows, macOS and Ubuntu CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46604194140). Windows passed all 13 native groups, installer verification and the three capture sizes. Checked the native Arrangement captures against the existing visual reference work. Full design parity and exhaustively exercising every context menu remain separate acceptance work.

### Phase 3 isolation

- Explicit broadcast input patches have their own rendering path if the configured FOH output pair is missing. AUX 1 still requires a valid separate pair and explicit arming. A global device fault still silences output. FOH-following broadcast sources still depend on the house path.
- The synthetic output regression removes the FOH output pointers while preserving AUX 1, verifies both broadcast channels, then restores FOH and changes its master, trim, input and pan. The broadcast signal must remain unchanged.
- Broadcast Add Channel creates independent muted tracks with their own hardware patch and bus, fader, pan, mute, solo, colour and automation role. Legacy links remain available in the broadcast workspace. Project format 11 stores the new inventory and restores it disarmed. Scenes include the new tracks and their solo state. Native regressions exercise track creation via the GUI, FOH deletion with a dedicated broadcast path, and standalone broadcast project recall.
- The first independent-inventory build failed because the legacy follow-mixer meter still read a field from the old channel type. The follow-up corrects that lookup and adds independent zero-latency FX for each dedicated broadcast track and all ten broadcast buses. Version 12 persists their plugin state. Synthetic tests verify FOH output stays unchanged when those effects are added, and verify track/bus plugin-state recall.
- Revision `6044f33e4b1d7385f003a0a57983939de086e5b5` passed the [Windows, Ubuntu and macOS matrix](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46607897959), including the native synthetic FX and recall tests on Windows.
- Broadcast buses have smoothed post-fader reverb and delay sends into a separate return processor before the broadcast master EQ. Return levels and sends are project-persistent. Returns initialize with audio stopped and never arm AUX 1. Dedicated-only scenes retain track matching after FOH inventory changes, and recall the broadcast bus and master mix levels without changing routes or safety arming. Synthetic tests exercise both the wet signal and scene recall.
- Revision `6e7ec7aa0a05bd2f6daa19d9678e42ab2e8ce322` passed the [Windows, Ubuntu and macOS matrix](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46608773797), including Windows native wet-signal isolation and scene recall tests.
- Dedicated Broadcast track context menus open post-fader reverb and delay sends. Sends use the broadcast-only return buffers and are stored in projects and scenes. Older projects default to zero and older scenes leave those settings alone.
- Assisted Broadcast mode now shows a role- and profile-based gain suggestion from the selected track's measured signal. The operator applies it explicitly. Manual mode is the default, and the existing Autonomous and Hybrid modes remain opt-in. The Windows native regression verifies it leaves the FOH fader unchanged. Windows and Ubuntu passed at revision `66ec0af780ecbd198dba79f88cb663c40734398f`. macOS was still queued when the track-send follow-up was ready. [Assisted-mode CI](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/46609580274)
- Real third-party plugin and physical-device behavior still need acceptance. Track-to-effect sends, additional stereo destinations and certified loudness/true-peak acceptance remain open.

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
