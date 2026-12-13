# Phase 12: Broadcast channel management, global LIVE removal, Broadcast mixer proposals

> **Superseded in part by Phase 1 corrective (2026-12-13, [PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md)):** new Broadcast channels and counterparts start **unmuted** at −12 dB (the 2026-12-12 muted default is replaced by the owner's later decision), the Broadcast Master has its own output instead of AUX 1, and there is no output arming.

Branch `phase12-broadcast-channel-sync` (from `phase12-operator-audit` `0b34eb6`). Not merged anywhere.
Owner requests of 2026-12-12: "Independent Broadcast Channel Management", "Remove Global LIVE Mode",
"Broadcast Mixer Professional Interface Correction".

## 1. Broadcast channel management

### Model

- Every Main channel still embeds its Broadcast counterpart, so pre-Phase-12 projects and tests are unchanged.
  Broadcast-only channels (and channels unlinked from Main) live in a separate pool of up to 256 channels.
- Every Broadcast channel has a stable id (`uid`). A channel unlinked from Main remembers where it came from in
  `originUid`. Duplicate detection, display order and save/recall use ids, never positions or names.
- `Engine::broadcastSync` holds the mode and settings. They are saved per project as root attributes (`bcSyncMode`,
  `bcSyncNames`, `bcSyncColours`, `bcSyncOrder`, `bcSyncInputs`, `bcKeepOnMainDelete`, `bcNewGain`, `bcNextUid`,
  `bcMain`, `bcOrder`). The project version stays 16, and the child-element count is unchanged.
- **Legacy projects** (with none of these attributes) stay *unmanaged*. They behave exactly as before Phase 12: every
  Main channel has a Broadcast counterpart that follows the mixer input.
- A project becomes *managed* as soon as the operator imports, picks a sync mode, uses selective sync or unlinks a
  channel. Managed projects use the safe defaults below.

### Modes (Broadcast page, **Sync: …** button)

| Mode | New Main channel | Names / colours / order / initial input | Notes |
|---|---|---|---|
| Independent | not added | not followed | Import from Mixer adds a channel on request |
| Auto Sync | counterpart created, unmuted, gain −12 dB (Phase 1 corrective) | followed for synced channels (each switchable in Sync Settings) | an operator-removed channel is not recreated |
| Copy from Mixer | not added | copied once, then independent | switching to it imports the missing Main channels once |
| Selective Sync | not added | followed only for the channels ticked in **Selective sync** | turning one off keeps it as an independent copy |

**What sync may copy:** channel existence, names, colours, order, and the initial input assignment.

**What sync never copies:**

- Broadcast faders, pan, mute or solo
- EQ or dynamics
- plug-in inserts
- FX sends or returns
- bus assignments
- automation
- AI Auto Mix
- master processing
- output routing

The `testBroadcastInventory` test (§5) checks this on every Main and Broadcast parameter involved.

### Controls

**Channels menu** (one button in the console header, so the toolbar stays uncrowded):

- Add Broadcast channel
- Import from Mixer: all, or one channel at a time (channels already in Broadcast are greyed out)
- Channel Sync (choose the mode)
- Selective sync
- Sync Settings: names, colours, order, initial input, and keep the Broadcast channel when Main is deleted
- Sync now
- Unlink or Remove the selected channel

**Row menu** (right-click a strip):

- Rename…
- Order: move left or right
- Unlink from Main (keep as a Broadcast-only channel)
- Sync with Main (in Selective mode)
- Remove from Broadcast
- Broadcast colour

**Other row controls:**

- Double-click the name to rename it. Renaming is allowed while audio runs. While name sync is on, a synced channel's name follows Main, and a rename tells the operator so.
- A colour set from the Broadcast page is stored on the Broadcast side only. Main's colour is never written.
- Each row shows a status chip:
  - **SYNC**: follows Main.
  - **LINKED**: a Main counterpart that no longer follows Main.
  - **BC ONLY**: created in Broadcast.
  - **UNLINKED**: came from Main and is now independent.
  - **NO SOURCE**: its source is missing. The channel is reported (it is silent because nothing feeds it; it is not muted).

### Processing and sources

- **Default source:** new and imported channels start as an *independent dry tap* of Main's input. That is the same hardware input, with Broadcast's own gain stage and processing.
- **Shared processing (optional):** this source is labelled **Shared: Main processed**. Its tooltip warns that it taps the Main channel after its tone and dynamics.
- **Unlinking a shared channel:** the unlinked copy switches to Main's dry input. If Main has no input, the copy becomes NO SOURCE (silent, not muted).

### Deletion

- Removing a Broadcast channel never deletes or changes its Main channel. Auto Sync does not bring the channel back; an explicit import does.
- When **Keep Broadcast channel when its Main channel is deleted** is on and the Main channel is deleted, its Broadcast counterpart is kept as an UNLINKED channel on Main's input.
  - If nothing can feed it, it shows NO SOURCE (silent, not muted).
  - The warning clears once the operator patches an input.

### Live operation

- **Adding a Broadcast-only channel:** it is built off the audio thread, then published with one atomic pointer swap (`PublishedList`, RCU-style). Old versions are freed only after the callback has moved past them.
- **Removing a Broadcast channel:** it fades to silence first, then it is erased. The test measures the largest sample step during removal (0.035 for a full-scale-ish tone, which is the tone's own slope).
- **Adding or removing a Main channel:**
  - Strips and racks are prepared off the audio thread.
  - The pointer-only edit runs at the start of the next audio block (`runAtBlockBoundary`).
  - A removed Main channel fades for 60 ms first.
  - Capacity for 1024 channels is reserved up front, so no edit reallocates while the callback reads.
- The callback is never removed or restarted for any of these.
- New channels start unmuted at −12 dB (Phase 1 corrective, owner decision 2026-12-13). Clicks are prevented by gain ramps, not mutes. A Broadcast-only channel starts with no input, so it is silent until patched.

## 2. Global LIVE mode removed

### What was removed

- The header LIVE button, the main-window LIVE toggle, and every LIVE ON / LIVE OFF text.
- "Allow live routing edits" override.

Nothing replaces them as a global mode.

### Engine

- `Engine::enabled` now means **Audio Engine Connected**. It is set when the device starts or opens, and cleared on stop or error. Normal operation therefore needs only a connected device:
  - input monitoring
  - instruments
  - Main processing
  - Broadcast
  - internal AUX
  - recording and playback
  - plug-ins
  - channel add/delete
  - internal routing
  - AI Auto Mix
- The header shows a read-only engine status, highest priority first:
  1. Device Fault
  2. Audio Engine Disconnected
  3. Recording
  4. Broadcast Output Active
  5. Broadcast Armed
  6. Playing
  7. Routing Locked
  8. Audio Engine Connected

  The tooltip lists every state that applies.

### What protects the show now

- **Arming:** arming a Broadcast destination, AUX, copy or bus direct out is the explicit on-air action. Arming needs a connected engine, no device fault and a free output pair. Opening a device, recalling a scene or preset, or loading a project disarms every output.
- **Routing lock:** refuses every routing change. Recording always locks routing.
  - Arrangement playback locks bus outputs, inserts and presets.
  - Channel input and bus assignment stay available during playback.
  - Feedback and output-conflict checks are mandatory.
- **Structural and insert edits:** refused during recording and arrangement playback (recording integrity).
- **Disruptive changes:** device change, channel selection, latency-mode changes and updates are refused while the Broadcast output is armed (`onAir()`), recording or playing.
  - Latency-mode changes (Broadcast/Main compensation, sends, A/V sync, delay) use a controlled engine restart (`ControlledRestart`), which keeps outputs armed state and device serials untouched.
- **Individual controls kept:**
  - master mute
  - channel mute
  - input monitoring
  - record arm
  - Broadcast output arming
  - routing lock
  - emergency mute
  - device connect/disconnect

### Test assertions converted

These tests encoded "refused while LIVE". Each was changed to the Phase 12 rule; no safety check was removed without a replacement.

| Test | Was | Now |
|---|---|---|
| DynamicMixerTests, DeviceTests | add/remove channel refused while LIVE | allowed while the engine runs; processed channel untouched |
| AdvancedRoutingTests (isolation, presets, sidechain, aux pre) | refused while LIVE / override | refused by the routing lock; recording protection unchanged; loops still refused |
| AdvancedRoutingTests (bus direct arm) | arm refused while LIVE | arming allowed; lock does not block disarm/arm |
| AdvancedRoutingTests (alignment fault) | LIVE dropped | Broadcast output silent and disarmed |
| AdvancedRoutingTests, recall preset | LIVE off after recall | every output disarmed after recall |
| OutputAssignmentTests, testMainStereoMaster | "turn LIVE off" | routing lock, "Routing is locked" |
| OutputTests | independent track add/remove refused while LIVE | allowed |
| DeviceChannelTests:531, ChannelSelection | refused while LIVE | refused while the Broadcast output is on air |
| DeviceChannelTests `nothingActive` | engine not LIVE after open | outputs disarmed after open (engine runs) |
| testHardwareAssignment (Main.cpp) | LIVE off after channel selection | Broadcast disarmed after channel selection |
| BroadcastPdcTests | measurement refused while LIVE | refused while on air or recording |
| AudioEditingTests, MidiProductionTests | refused while LIVE | refused during playback/recording (transport) |
| ControlRoomTests, ConsolidatedTests | LIVE dropped after restart/fault | engine connected, outputs disarmed; fault silences and disarms |
| UpdateTests | "turn LIVE off" | "Disarm the Broadcast output" |
| Program Master arm (Main.cpp) | arm refused with LIVE on | arm refused while the engine is disconnected |
| Routing/PDC benches | device open left LIVE off | benches set `enabled=false` explicitly and turn it on per test |

## 3. Broadcast Mixer interface (pending owner approval)

Owner decisions 2026-12-12: **Program Master layout A (console column, 170 px) is the default**, expandable with More; new projects start in **Auto Sync with new Broadcast channels muted** (loaded legacy projects keep their behaviour). The refined strip stays a proposal behind a switch:
`BroadcastPage::setProposalStyles(strip, width, master, expanded)`.

### Functional changes now in the default

These are part of the default because they were explicitly requested:

- Double-click rename, Rename in the context menu, and an own Broadcast colour.
- Status chips.
- The Channels menu.
- The "Shared: Main processed" label.
- Selecting a channel by clicking its header (this already worked; the Select button remains until the refined strip is approved).

### Refined strip (proposal)

- No Select button.
- 13.5 pt names with no numbering.
- L/R source selectors side by side.
- Bus and FX on one row.
- Tighter spacing.
- The approved fader and meter are unchanged.
- Widths: Compact 104 px, Standard 126 px, Expanded 156 px.

### Program Master (three proposals)

In each, the fader, stereo meters, short-term LUFS, true peak, master mute and Broadcast output status are always visible. In the collapsed view, the following move behind More / the rail:

- input gain
- loudness target
- limiter ceiling
- EQ/dynamics
- plug-in rack
- AI
- A/V and latency
- record
- the destinations list

| Layout | Width | Description |
|---|---|---|
| A, Console column | 170 px | Status, LUFS, TP / I, fader and meters, Mute + More, B1–B3 arms |
| B, Meter-first | 160 px | Centred status, LUFS and TP readouts, wide meters with a slim fader on the right, Mute + More |
| C, Section rail | 180 px | As A, with a slim rail (IN, EQ, FX, AI, OUT) instead of More |

**Expanded:** the full current Program Master (236 px) with a Less button.

**Captures:** `--capture-broadcast-proposals` writes `PulseStudio-Broadcast-*.png` at 1280x649, 1360x800 and 1920x1009. These are Linux (xvfb) renders; native Windows captures need the show PC.

## 4. Tests

The new native group **`testBroadcastInventory`** (110 groups in total) covers:

- 16, 32 and 64 Main channels in Auto Sync, with repeated sync and import creating 0.
- Independent and Copy from Mixer modes.
- Broadcast-only channels.
- Selective Sync.
- Independence of every Main mix parameter.
- Name and colour sync.
- Broadcast and Main deletion, with retention and the missing-source mute.
- Reorder.
- Save and recall, including legacy projects.
- 21 structural edits made while the callback runs on another thread. The Main and Broadcast outputs stay sample-identical to an untouched reference engine.
- An audible channel removed live fades out.
- CPU and memory figures.

`--test-broadcast-inventory` runs only this group.

**Linux VM figures** (256-sample blocks, 48 kHz, budget 5333 µs):

| Workload | p50 | p99 |
|---|---|---|
| Live edits on a running callback (8 Main + Broadcast) | 162 µs | 236 µs |
| 64 Main channels only | 159 µs | 202 µs |
| 64 Main + 64 Broadcast counterparts on air + 32 Broadcast-only | 388 µs | 466 µs |

Memory: 144 B per Broadcast channel; the pool holds pointers only.

## 5. Not yet verified (needs the show PC)

- Native Windows screenshots of the Broadcast mixer proposals.
- A physical Arturia KeyLab Essential 88 MK3: instruments, recording, meters, Broadcast channels, routing, and channel add/delete without callback interruption, now that there is no LIVE step.
