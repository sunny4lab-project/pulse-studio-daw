# Approved UI parity contract

## 2026-12-17 — Mandatory newer owner-approved layout

The [new approved native UI implementation contract](approved-ui/README.md) and its exact PNGs take precedence over all conflicting historical visual instructions for those screens. Preserve this historical document and existing engine/functionality requirements. System/Midnight/Silver/Custom appearance, with Graphite custom preset, supersedes earlier palette instructions. The new mixer design supersedes legacy A/B/C selection. No prior functional acceptance is lost; new native visual acceptance is still pending.

The [approved Figma file](https://www.figma.com/design/iv9yuqKYCgO6PBKiqD4iVv/Untitled?node-id=0-1) is the primary visual reference. Use the original `Pulse_Studio_UI_Broadcast_Console.html` as a secondary reference for native behaviors and states absent from Figma. Preserve both references without edits. No page, panel, control, or existing native functionality may be removed merely to simplify implementation. Sample values and preview labels must become truthful engine-backed values and connection states; do not display simulated audio as real.

## Workspace inventory (16)
Dashboard; Arrangement; Mixer; Live Performance; Plugin Manager; Instruments; AI Engineer; Broadcast Control; Routing Matrix; Audio Devices; External Audio; Setlist Manager; Snapshots & Scenes; Mastering; Analytics; Settings.

Apply the approved charcoal and lime design tokens, transport/header, navigation rail, collapsible searchable sound/asset browser, status bar, inspector, timeline, channel colors, fader geometry, banks and scrollable content. Retain existing native workflows and test small and large desktop layouts against the HTML.

## Operator-approved navigation override (2026-12-05)

The original numbered Figma sidebar is superseded by the operator's request for a professional, unnumbered navigation. Use plain workspace names, logical Studio / Live & Broadcast / Engineering / System groups, restrained active states, compact spacing and a neutral scrollbar. Each group is independently collapsible using its heading and subtle chevron; remember its state locally. A newly selected workspace from another navigation control reveals its group, while collapsing a group does not close the active workspace. Compact navigation always exposes all workspace shortcuts. Keep all 16 workspace IDs and actions, plus full, compact and hidden modes. Option C (Control Room) is operator-approved and supersedes Option B: separate charcoal category panels, category and workspace outline icons, a real active-session/device-state card, restrained lime active indicators, and icon-only compact mode with full accessible names and tooltips. Routing Matrix belongs to Engineering. Do not reintroduce decorative sequence numbers or placeholder UI. Preserve the original Figma file as a reference, but this override takes priority for navigation.

## Operator-approved settings and appearance override (2026-12-07)

- Audio Devices and External Audio are set-up pages and now live under **Settings** as tabs (General | Audio devices | External audio) instead of on the navigation rail. The System group shows Analytics and Settings; the Settings entry stays active while either tab is open. Both workspace IDs, pages, callbacks and shortcuts are unchanged (e.g. the Arrangement device panel's open action and the status bar's engine/device text both open Settings > Audio devices). This supersedes "compact navigation always exposes all workspace shortcuts" for these two pages only; all 16 workspaces remain reachable.
- Routing Matrix stays on the rail (Engineering): it is mixing work used during soundcheck and shows.
- Phase 4 (2026-12-10, pending operator review): Routing Matrix gains a fourth tab, **Buses & flow** (`Source/Pages/SignalFlowPage.h`): bus output / direct output / arm / pre-post sends per bus, a signal-flow card for the selected channel (sidechain keys, meters, paths) and a latency, warnings and presets card. Captures `PulseStudio-UI-Routing-Flow-{1700,1360}.png`. No new rail item.
- Appearance: "3D console" (default) draws bevels, shadows, recessed wells, knob bodies and fader caps from cached images (`Source/UI/ChromeCache.h`); values that change at runtime are drawn live on top. "Flat" keeps the plain look. Both must stay within measurement noise of each other on UI-thread CPU; periodic refreshes repaint only what changed (`Source/UI/RepaintGate.h`).

## Broadcast must be a dedicated mixer, not a stage view
- Operator rejected the cramped input-strip design. Use a wider native console strip, slim channel-color accent, readable input and bus selectors, rotary pan, visible FX access, a long recessed fader and adjacent stereo meters, and horizontal/vertical scrolling rather than squeezing the controls. This first revised strip requires operator visual approval.
- Dedicated input device selection and input patch per channel (mono/stereo, shared bus when explicitly selected); add channels; separate input and ten-bus banks; channel color/name, gain, pan, mute, solo, channel selection and insert slots.
- Ten broadcast buses: Drums, Instruments, Vocals, Pastor, FX Reverb, FX Delay, Music, Speech, Ambience, Other. Keep bus routing and processing independent of FOH.
- Broadcast master: source selection, hardware stereo output pair, independent gain, mute, master insert chain, A/V delay; explicit safe arming and routing checks.
- Separate metering and checks view: actual post-master L/R peak, short-term and integrated LUFS, true peak, stereo balance, loudness history, selectable targets, playback profiles, mix balance, signal flow and stream readiness checks. No sample meter values in production.
- Live Performance remains its own stage workspace with setlist, cue launcher, loop/click, FOH/in-ear assignments, DCA controls and safety.

## Native integration status
Initial change in BroadcastPage.h converts existing independent broadcast gain controls to a scrollable vertical console, adds independent pan using the existing engine state, shows the existing input patch and actual combined channel peak, and retains existing mute/lock, mode, scene recall, output arming and change log. It is not yet full parity: existing engine shares the input source/channel processing and uses AUX 1 for broadcast; independent patch, ten broadcast buses, stereo meters, solo, independent inserts, master processing and remaining visual controls still need engine and UI work. The exact HTML remains a preview, not a functional native audio engine.

## Acceptance
Compare screenshots of all 16 workspaces against the reference at desktop resolutions. Verify no controls disappear when resizing (scroll/collapse instead). Test independent broadcast vs stage gain, pan, mute, solo, patch, bus and output isolation, real stereo meters, routing/arming safety, device disconnect, plugin scanning cancellation, recording and scene/project recall. Preserve low-latency realtime constraints: no UI allocations or blocking in audio callback, no automatic output arming, and safe migration of old sessions. Run Windows/macOS/Linux builds and native regression tests before distributing an installer.

### Broadcast strip footer correction (operator feedback)
Use legible, aligned Mute / Solo / Lock controls with distinct active states, not identical green pill buttons. Keep the post-fader peak readout numeric even during manual hold; indicate lock via its own control. Select and Inserts remain available without truncated labels. Avoid changes outside the rejected channel controls. Native screenshot approval remains required.

### Header and rail actions (2026-12-07)

- The header is one 64 px row on windows 1000 px and wider: logo menu, project name, transport, timecode/bar.beat.tick, tempo/meter/click, output meter, then **Project**, **Files** and **LIVE**. Narrow windows keep two rows.
- The duplicate "PULSE STUDIO DAW" title and the Files/Arrangement/Mixer/Live/AI Engineer shortcuts (which repeated the navigation rail) were removed.
- Save, Load, Load FX and Bypass M1 moved from the rail to the header's **Project** menu (Save project, Load project, Load master effect, Bypass master effect). The rail now holds only pages.

### Channel strips (2026-12-07)

Applies to input channels, buses, master and the Arrangement timeline mixer (shared code in `UI/StripParts.h`, `UI/VerticalStereoMeter.h`, `UI/InsertButton.h` and `ConsoleLook`).

- **Fader:** dB scale between track and meter (labels from 76 px strip width, ticks only when narrower); recessed mono readout without the " dB" suffix ("-12.0", "+3.5", "-inf"); typing a value still works.
- **Meters:** 1.5 s peak-hold line per side; clip light above the meter latches at 0 dBFS until the meter is clicked. Repaints only when a lit segment, hold segment or clip state changes.
- **Insert slots:** empty = dashed outline "+ Insert"; loaded and active = lit with a lime edge; loaded but bypassed = dark with an amber edge.
- **Input channels:** channel number badge (kept after renaming), input → bus line (click for Input / Right input / Bus menus), M / S / R row (R uses the same guard as the track menu's Arm recording), stronger selected-strip highlight.
- **Widths:** Settings > Channel density is now Narrow 58 px / Standard 84 px / Detailed 118 px; the Mixer toolbar's **Narrow** button toggles the same setting.
- **Mixer page:** Output spectrum is hidden while audio is offline; inspector EQ heading reads "EQ CURVE".

### Collapsible left panels (2026-12-07)

- Navigation rail footer: **« Collapse** (expanded → icons); **»** expand and **«** hide (icons). Hidden shows a 12 px edge tab that restores the last visible mode; Ctrl/Cmd+B still toggles. Modes persist as before.
- File browser: the close button is now a **«** collapse chevron; the header's **Files** button reopens it.

### Page polish (2026-12-07)

- **Empty states** (`UI/EmptyState.h`): Broadcast console (+ Add broadcast channel), Live/Setlist (Manage setlist / + Add song), AI Engineer channel analysis, Plugin library (Scan installed / Clear filters / Scanning...).
- **Plugin Manager:** insert-rack rows use the strip slot language (dashed empty slot; lime / amber / red status pip with name and state). "< Back to Mixer" appears only when opened from the Mixer.
- **Arrangement:** Timeline / Stem playback / Record inputs / Stop inputs / Hide mixer share the page-title row (three rows of controls become two). Track-header M / S are 22 x 20 px, 10.5 px bold, with the strip mute/solo colours.
- **Broadcast:** Selected channel, Broadcast analysis and Signal flow are standard cards.
- **Dashboard:** Getting started card (connect interface → create mixer inputs → mix or arrange), steps tick when done. Placement: first card, full width (see "Operator-approved Dashboard placement", 2026-12-10).
- **Text:** `PulseTheme::font()` has a 10 px floor; remaining fixed 9 px text raised to 10 px. Page titles are 15 px bold.
- **Status bar:** driver field is blank while offline (the left field already says so); offline hint reads "Connect an audio interface to monitor".

### Arrangement against the approved frame (2026-12-08)

Compared the native Arrangement sample capture (1360 × 800) with Figma node 2:2 at the same size.

- MIDI parts are now drawn like the frame's parts: notes are grouped into regions (a gap of more than one bar starts a new one), each with the track colour, the top accent line, its label, and the notes scaled to the part's pitch range. Audio clips were already drawn this way.
- Track headers show the track kind under the name, as the frame does ("Electric keys | 0.0 dB", "Audio | -3.0 dB"); the level stays because operators use it.
- Context menus: the approved Figma file and HTML specify only the header **Project** menu. The operator also asked for Ableton-style context menus; the Arrangement now has clip, track-header and lane menus with Live's shortcuts and undo (`testArrangementContextMenus`), alongside the existing marker, ruler, insert slot, channel and broadcast channel menus.
- Not changed on purpose: the frame's numbered sidebar, studio menu bar, Collaborate/Export buttons, select/pencil/scissors tool row and zoom slider are superseded by the operator-approved Option C navigation and header, or map to existing native controls (Split, Delete, Height, Snap). The frame's record-arm dot in the track header has no Arrangement-track recording function to bind to; overdub targets are chosen on the Instruments page.
- The other eleven frames: see the next section.

### The eleven remaining frames (2026-12-08)

Compared Figma frames 02-12 (Live Performance, Plugin Manager, AI Engineer, Broadcast Control, Routing Matrix, Audio Devices, External Audio, Setlist Manager, Snapshots & Scenes, Mastering, Settings) at 1700 × 1000 with native `--capture-ui` captures of the same size.

- **Corrected (shared by every frame):** the page title is larger and followed by a one-line description of the workspace. Native: 18 px title with the description on the same 35 px row (no content height lost); descriptions describe what the native page actually does. Arrangement keeps its shared control row.
- **Corrected (AI Engineer frame):** the review flow — proposed changes with their reason, **Preview changes** (lime) / **Keep current mix**, an ask box with **Send** at the bottom, "read-only until approved" — is now the AI Control Room card. The native mode, loudness, frequency balance, recommendations and channel analysis cards stay.
- **Not changed, by approval:** the frames' numbered rail, FORM studio header, File/Edit/View/Track menu, Collaborate/Export, session selector and key display are superseded by Option C navigation and the approved header (2026-12-05, 2026-12-07); Audio Devices and External Audio are Settings tabs.
- **Not changed, truthful content:** frame sample content (Live clip-launch grid and macros, Mastering waveform with glue/tape/true-peak cards and delivery menus, scene thumbnails) shows features the native pages implement differently (setlist and cue launcher with DCA and stage outputs; master chain with sends and limiter; scene list with recall guards). Replacing them would remove working functions or show sample values, which this contract forbids. Native cards, channel strips and collapsible sections keep the approved styling.

### Operator-approved Dashboard placement (2026-12-10)

- **Requirement:** the **Getting started** card is the first card on the Dashboard, directly below the page title row and above every other panel. It spans the full content width at every supported window size (verified at 864, 1360 and 1700 px windows with `--capture-ui`) and in the narrow single-column layout.
- The card keeps its three steps (Connect an audio interface → Create mixer inputs → Mix or arrange), their buttons (Open audio devices, Create mixer inputs, Open mixer), the completion dots and the same actions. Card height is unchanged (124 px, 150 px below 540 px content width).
- The other panels keep their relative order and sizes below it: Session overview and Output & live state, then Bus overview and Session markers (stacked in that order in the narrow layout). Total Dashboard content height is unchanged; the page scrolls as before when the window is shorter.
- This supersedes the earlier placement of Getting started at the bottom of the Dashboard (Page polish, 2026-12-07). Do not move it back without operator approval.
