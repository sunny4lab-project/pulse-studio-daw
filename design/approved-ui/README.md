# Owner-approved Pulse Studio native UI — mandatory implementation contract
Approved in the owner conversation on 2026-12-17. The image files in this directory are the **actual agreed designs**, not suggestions or approximate inspiration. The final native JUCE UI must implement these layouts. Preserve source images byte-for-byte. The old Figma/HTML and previous A/B/C strips remain historical; for the screens below, these new designs supersede visual conflicts. Preserve all actual functionality, stable project identifiers, independent Main/Broadcast paths and hardware guards.

| Workspace | Required visual design |
|---|---|
| Main Mixer | [main-mixer.png](main-mixer.png) |
| Broadcast Mixer | [broadcast-mixer.png](broadcast-mixer.png) |
| Arrangement | [arrangement.png](arrangement.png) |
| Channel Inspector and inserts | [inspector.png](inspector.png) |
| Routing | [routing.png](routing.png) |
| Input / Output configuration | [input-output.png](input-output.png) |
| Plugin Manager and browser | [plugin-manager.png](plugin-manager.png) |
| Live Performance | [live-performance.png](live-performance.png) |
| Palette designs | [appearance-palettes.png](appearance-palettes.png) (subsequent owner amendments below) |

These are visual specifications, not screenshots of a tested native binary. Do not claim illustrative meters, plugins, device assignments, sample values, connection states or formats as real. Functional values come from the engine; don't load unauthorized audio, plugins or output assignments. Use OS-native window chrome. Existing controls absent from a screenshot must stay available in context, Settings or the Sections menu, with no new mandatory activation switch. Where sample controls are not supported (e.g. master pan, Broadcast record arm, plugin formats), do not fake them: retain the actual existing functional controls with matching appearance; document any such difference. Remaining workspaces without their own approved image (Dashboard, AI Engineer, Instruments/MIDI, Mastering, Analytics, Snapshots/Scenes, Setlist and other Settings) retain existing functionality and share the approved shell and palette, not an invented new layout. Request visual approval for any new major screen geometry. Responsive layout adaptations must be proportional and must never hide access to a required action.

## Latest owner amendments
- One compact **Sections** button replaces separate permanently visible toolbar buttons for Patch / I/O, AI Mix, Broadcast FX, Browser, etc. Section visibility changes display only, never audio state. Independent Sections preferences for Main and Broadcast. Settings gear opens centralized Settings. Faders/meters default visible; other technical sections are on demand. Channel bank expands/reflows rather than leaving unusable space. Pinned proportional masters; no duplicate meter. Hide LUFS, dBTP and unavailable-output detail by default; More or analysis reveals truthful data and safety notices remain accessible.
- New native Mixer exactly follows the approved new Main image, not old Strip A/C alternatives. No green decoration. Meter green/yellow/red and actual status semantics are retained. Compact icon rail; no repetitive workspace title/description.
- Plugin Manager: the automatically generated manufacturer group is explicitly labeled **Plugins** (not hardcoded manufacturers). Preserve the scan/cache/quarantine/cancellation/format safeguards, favorites, categories and exact plugin identity. The vendor browser and channel insert rack must scroll/collapse at small sizes. Only detected/available plugins are shown; no fake AAX support. 
- Input / Output: independent input/output enablement; editable friendly names, Mono/Stereo pairs view, search, All/None, actionable counts, Apply/Cancel. Physical channel identity does not change when naming, filtering or disabling another channel. No device-specific hardcoding or automatic output routing. Stage changes until Apply; respect engine restart/route safety and do not silently restart an active show. Keep routing separate and output collision guards intact.
- **Appearance final decision:** default System follows operating system light/dark (Silver for light; Midnight for dark). Explicit Silver and Midnight selections override system. Custom theme includes Graphite as a preset, not an additional fixed built-in mode. Obsidian excluded. Custom editor allows editable background, panels, toolbar, text/icon, accent, borders, fader and knob colors, channel selection and optional meter palette with preserved clip/status semantics. Use safe contrast and readable text, instant preview, restore, save/rename/import/export validated themes; persist preferences, no restart or impact on audio. Theme changes only visual tokens, not geometry or DSP. No arbitrary external code in theme imports.

## Windows local implementation and verification
Starting checkpoint 36999dc217b79eb5262e3e0f83ceb6fdc1913d7e (tested source 951eb9960c; reported Windows 167 native groups, 19 focused, CTest and ASIO). The design lock branch is documentation/assets only; it is NOT native code completion. Claude Local owns native implementation and compiles on owner's Windows PC; Codex Local independently audits and corrects verified changes on a separate worktree. Do not reduce any regression assertions. Use tools/git-sync-check.ps1 before each task and tools/build-windows.ps1 for clean checkpoint builds; confirm full commit, exact binary source, test logs and hashes. 
1. Shared shell + sections, Main/Broadcast strips and masters; prove sections only affect visibility and all prior functions reachable.
2. Inspector and inserts; actual engine binding, EQ interactions and state.
3. Arrangement; preserve stable identifiers, sync, transport and existing project migration.
4. Plugin browser and dynamic Plugins folders; preserve isolated plugin scanning, safeguards; unsupported formats visibly truthful.
5. Input/Output and Routing; guarded changes, physical identity, separate Main and Broadcast output, rollback/cancel.
6. Live Performance, Appearance/system and custom editor, and common shell applied to remaining workspaces without removing workflows.
7. Native screenshots against each PNG at matching capture size (1672x941 design; also 864x648, 1366x768, 1920x1080 and 2560x1440, DPI 100/125/150). Compare side by side; quantify geometric deviations and report responsive adaptations. Test keyboard + accessible names, section persistence, clipping and layout. Review each tracked item. Return Windows executable and manifest. No installer if Inno Setup unavailable. Compare CPU, RAM, callback p99/p99.9, deadline misses and UI latency with prior source under like-for-like workload. No new callback allocations or blocking. Run all 167 existing native and 19 Phase 4A groups plus new UI regressions, CTest, ASIO. Report failures rather than weakening assertions.
8. Codex independent local audit must review exact implementation commit, repeat tests, verify audio isolation and appearance. Owner approves native visual evidence before acceptance. PH2-01, macOS exact-revision requalification, 128-channel performance, physical devices and licensed plugins remain open. No production release, merge main, paid compute or Phase 4B continuation. All pushed commits explicitly use [skip ci]; check no workflow runs. Do not pause implementation for routine design decisions that are already approved; document real functional blockers or major design conflicts rather than guessing.

## UI requirements tracking
All 83 items remain pending independent native visual/function verification on the new design. Prior implementation evidence is retained in earlier docs, not treated as acceptance of the new screen. Record for each: implementation SHA, native evidence, test, status, owner-approved exception when applicable.

| ID | Area | Requirement | New design status |
|---|---|---|---|
| UI-001 | Overall appearance | Professional minimalist native appearance | Pending native visual/function verification |
| UI-002 | Overall appearance | Implement approved images as the actual design, not an optional reference | Pending native visual/function verification |
| UI-003 | Overall appearance | Remove unapproved decorative green highlighting | Pending native visual/function verification |
| UI-004 | Overall appearance | Consistent type, icons, spacing and controls | Pending native visual/function verification |
| UI-005 | Overall appearance | No generic dashboard appearance | Pending native visual/function verification |
| UI-006 | Overall appearance | Professional DAW workflow without copying proprietary interfaces | Pending native visual/function verification |
| UI-007 | Overall appearance | Maximize usable workspace | Pending native visual/function verification |
| UI-008 | Overall appearance | Remove redundant headings, labels and descriptions | Pending native visual/function verification |
| UI-009 | Navigation | Starts collapsed | Pending native visual/function verification |
| UI-010 | Navigation | Compact recognizable icons and accessible tooltips | Pending native visual/function verification |
| UI-011 | Navigation | Expand, collapse or hide without loss of access | Pending native visual/function verification |
| UI-012 | Navigation | Collapsible workspace categories | Pending native visual/function verification |
| UI-013 | Navigation | No oversized panel | Pending native visual/function verification |
| UI-014 | Navigation | No decorative numbering | Pending native visual/function verification |
| UI-015 | Navigation | Persist user navigation state | Pending native visual/function verification |
| UI-016 | Main Mixer | Compact readable strips | Pending native visual/function verification |
| UI-017 | Main Mixer | Compact/Standard/Expanded density | Pending native visual/function verification |
| UI-018 | Main Mixer | Aligned faders and stereo meters | Pending native visual/function verification |
| UI-019 | Main Mixer | Readable editable fader values | Pending native visual/function verification |
| UI-020 | Main Mixer | Channel color accents | Pending native visual/function verification |
| UI-021 | Main Mixer | Rotary pan controls | Pending native visual/function verification |
| UI-022 | Main Mixer | Mute/Solo/Record | Pending native visual/function verification |
| UI-023 | Main Mixer | Collapsible insert sections | Pending native visual/function verification |
| UI-024 | Main Mixer | Horizontal bank scrolling and pinned master | Pending native visual/function verification |
| UI-025 | Main Mixer | Use newly approved Main Mixer image, superseding A/B/C default dispute | Pending native visual/function verification |
| UI-026 | Main Mixer | Remove redundant Mixer heading and description | Pending native visual/function verification |
| UI-027 | Main Mixer | Neutral accent with no decorative green | Pending native visual/function verification |
| UI-028 | Main Mixer | Proportionate fader caps and readable controls | Pending native visual/function verification |
| UI-029 | Main Master | Remove oversized master | Pending native visual/function verification |
| UI-030 | Main Master | Proportional compact master | Pending native visual/function verification |
| UI-031 | Main Master | Pinned when scrolling | Pending native visual/function verification |
| UI-032 | Main Master | Default view omits LUFS, dBTP, unavailable-output and detailed routing text | Pending native visual/function verification |
| UI-033 | Main Master | More/analysis retains actual measurements and routing access | Pending native visual/function verification |
| UI-034 | Broadcast Mixer | Dedicated independent console | Pending native visual/function verification |
| UI-035 | Broadcast Mixer | Same approved visual system | Pending native visual/function verification |
| UI-036 | Broadcast Mixer | Compact Program Master | Pending native visual/function verification |
| UI-037 | Broadcast Mixer | Independent channel faders, pan, mute, solo, buses and effects | Pending native visual/function verification |
| UI-038 | Broadcast Mixer | Independent input/output routing | Pending native visual/function verification |
| UI-039 | Broadcast Mixer | No mandatory LIVE/feed enable/arm switches | Pending native visual/function verification |
| UI-040 | Broadcast Mixer | Loudness diagnostics accessible on demand | Pending native visual/function verification |
| UI-041 | Broadcast Mixer | Collapsible technical/analysis panels without duplicate output meter | Pending native visual/function verification |
| UI-042 | Broadcast Mixer | No duplication of Main processing | Pending native visual/function verification |
| UI-043 | Arrangement | Clean professional timeline | Pending native visual/function verification |
| UI-044 | Arrangement | Corresponding tracks for every Main channel | Pending native visual/function verification |
| UI-045 | Arrangement | Shared track names/colors/record states | Pending native visual/function verification |
| UI-046 | Arrangement | Readable track headers | Pending native visual/function verification |
| UI-047 | Arrangement | Audio waveforms and MIDI regions from real data | Pending native visual/function verification |
| UI-048 | Arrangement | Adjustable track heights | Pending native visual/function verification |
| UI-049 | Arrangement | Horizontal and vertical zoom | Pending native visual/function verification |
| UI-050 | Arrangement | Collapsible library/Inspector | Pending native visual/function verification |
| UI-051 | Arrangement | Integrated collapsible Mixer | Pending native visual/function verification |
| UI-052 | Arrangement | Convenient clip/track context menus | Pending native visual/function verification |
| UI-053 | Arrangement | Record to corresponding tracks; Phase 4B recording functionality remains separate until authorized | Pending native visual/function verification |
| UI-054 | Inspector and plugin racks | Collapsible resizable Inspector | Pending native visual/function verification |
| UI-055 | Inspector and plugin racks | No oversized permanent Inspector | Pending native visual/function verification |
| UI-056 | Inspector and plugin racks | Organized EQ, dynamics, sends, effects tabs | Pending native visual/function verification |
| UI-057 | Inspector and plugin racks | Professional insert slots | Pending native visual/function verification |
| UI-058 | Inspector and plugin racks | Clear empty/active/bypass state | Pending native visual/function verification |
| UI-059 | Inspector and plugin racks | Quick plugin selection/editor access | Pending native visual/function verification |
| UI-060 | Inspector and plugin racks | Hide advanced controls until requested | Pending native visual/function verification |
| UI-061 | Inspector and plugin racks | Expand technical information on demand | Pending native visual/function verification |
| UI-062 | Audio devices and routing | Centralized Settings | Pending native visual/function verification |
| UI-063 | Audio devices and routing | Clear backend/device selection | Pending native visual/function verification |
| UI-064 | Audio devices and routing | Independent mono and stereo input configuration | Pending native visual/function verification |
| UI-065 | Audio devices and routing | Meaningful physical channel and destination names | Pending native visual/function verification |
| UI-066 | Audio devices and routing | Clear bus and signal routing | Pending native visual/function verification |
| UI-067 | Audio devices and routing | Universal compatible audio hardware support | Pending native visual/function verification |
| UI-068 | Audio devices and routing | Simple default configuration with advanced access | Pending native visual/function verification |
| UI-069 | Header and transport | Compact single row where possible | Pending native visual/function verification |
| UI-070 | Header and transport | Essential Play/Stop/Record/Loop/tempo controls | Pending native visual/function verification |
| UI-071 | Header and transport | No duplicated shortcuts | Pending native visual/function verification |
| UI-072 | Header and transport | No oversized application title | Pending native visual/function verification |
| UI-073 | Header and transport | No redundant workspace descriptions | Pending native visual/function verification |
| UI-074 | Header and transport | Aligned timecode and meter if enabled | Pending native visual/function verification |
| UI-075 | Header and transport | Fix clipping between 1000 and 1400 px | Pending native visual/function verification |
| UI-076 | Header and transport | Essential controls accessible on small windows | Pending native visual/function verification |
| UI-077 | Responsive and performance | Laptop and desktop layouts | Pending native visual/function verification |
| UI-078 | Responsive and performance | Windows 100/125/150 percent DPI | Pending native visual/function verification |
| UI-079 | Responsive and performance | No overlap, clipped or disappearing controls | Pending native visual/function verification |
| UI-080 | Responsive and performance | Scroll or collapse rather than squeeze | Pending native visual/function verification |
| UI-081 | Responsive and performance | Low CPU and RAM | Pending native visual/function verification |
| UI-082 | Responsive and performance | Efficient meters and waveforms | Pending native visual/function verification |
| UI-083 | Responsive and performance | No GUI-related disruption of audio processing | Pending native visual/function verification |
