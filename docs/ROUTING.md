# Advanced routing and signal inspection (Phase 4, RT-P4-01)

Branch `phase4-advanced-routing`, built on the integration branch `development`. Engine code in
`Source/AdvancedRouting.h` (pure graph, alignment and preset logic) and `Source/AudioEngine.h` (the "Phase 4 advanced
routing" block); project attributes in `Source/RoutingProject.h`; UI in **Routing Matrix → Buses & flow**
(`Source/Pages/SignalFlowPage.h`); tests in `Source/AdvancedRoutingTests.h`.

## What already existed (inspected, kept unchanged)

| Requirement | Existing implementation |
| --- | --- |
| Physical input patching, mono and stereo channels | Input patch page, strip selectors: left / right physical (or virtual instrument) input per channel; physical channel numbering since DEV-02 |
| Physical output patching | Output patch page: Main pair, AUX 1-3 pairs, Broadcast 2/3 copies, Control Room pairs, with conflict refusal |
| Channel-to-bus | Routing Matrix crosspoints and strip bus selector (one of ten buses) |
| Multiple hardware destinations | Main, AUX 1-3, Broadcast 1-3, Control Room speakers A/B/C and headphones |
| Plug-in delay compensation | Compensated mode (channels at their bus, buses at Main, Arrangement and sends) |
| Main / Broadcast / Control Room isolation, safe arming | Phase 1-3 engine and tests (`testMasterOutputIsolation`, `testControlRoom`, ...) |

## What Phase 4 adds

| Requirement | Implementation | Test |
| --- | --- | --- |
| Bus-to-bus | Each Main bus feeds Main (default), another bus (subgroup) or nothing (direct output only). The audio thread processes buses sources-first, so a subgroup's inserts, fader, sends, cue and solo see its children. Solo follows the graph (a soloed child keeps its parents audible). | `testBusRouting` |
| Bus-to-output, more hardware destinations | **Direct output** per bus: a post-fader copy on a stereo pair or a single mono output (L+R)/2. Never active until armed with LIVE off and then LIVE on; disarmed with the auxiliaries and on every device change; yields to Main, AUX, Broadcast and Control Room outputs; their setters refuse outputs a direct output uses. | `testBusRouting` |
| Independent mono and stereo routing | Mono and stereo channels on separate buses and direct outputs, left and right inputs independent | `testBusRouting` |
| Pre-/post-fader sends | Per bus and per AUX mix, and per bus for reverb/delay: pre-fader sends ignore the bus fader and pan, follow its mute. Post-fader stays the default. | `testRoutingSends` |
| Sidechain | Channel compressor key: any input (hardware or virtual), or the channel itself. Effects with an aux input bus on channel and bus inserts: the key layout is enabled when a key is chosen; a missing key is silence. Keys move with their effect when reordered. | `testRoutingSidechain` |
| Latency reporting and PDC | Compensation now runs over the bus graph (children align at their parent, parents at Main, direct-only buses are not delayed). Report: mode, Main path latency in samples and ms, device input/output latency, per-channel inserts + alignment + buses, latency plug-ins bypassed in Low latency mode. Over 8192 samples LIVE turns off and the fault is reported. | `testRoutingGraph`, `testRoutingLatency` |
| Feedback detection and prevention | A signal graph (inputs, channels, buses, Main, AUX, Broadcast, outputs, Control Room) plus operator-declared **loopback inputs** (an output that returns on an input). Bus loops, and any patch, bus route, direct output, loopback or preset that would close a loop, are refused with the loop named. Send levels and the monitor source can change during a show, so those paths always count. The audio thread re-checks every block and sends any bus loop to Main. | `testRoutingFeedback` |
| Presets | Eight routing presets: channel inputs, buses, broadcast patches, keys, bus outputs, direct outputs, send pre/post, Main/AUX/Broadcast pairs. Recall never touches levels, LIVE or the device; disarms every output; drops outputs that now collide (reported); refuses a preset that would close a loop. | `testRoutingPresets` |
| Activity indicators | Per-input block peak (256 inputs), bus and direct-output meters, input → channel → Main meters in the signal-flow card | `testBusRouting` |
| Signal-flow inspection | Every path from a channel's input to its outputs, using the current send levels and monitor source | `testBusRouting` |
| Warnings | No device; channel, right and key inputs unavailable; Main/AUX/Broadcast/Control Room/direct outputs unavailable or shared; buses that end nowhere; loops; a loop broken by the audio thread; compensation over limit | `testBusRouting`, `testRoutingFeedback`, `testRoutingLatency` |

## Safety rules

- Routing edits in the engine and on the Routing page are refused while LIVE is on, during playback or recording, and
  while the **Routing lock** is on. Channel input patch and bus assignment (mixer
  strips, Matrix grid, Input patch page) are refused while LIVE is on by default (owner decision 2026-12-10); the
  selector reverts and a message explains why.
- **Allow live routing edits** (Routing > Buses & flow) is an operator override for services that need channel input
  or bus changes while LIVE. It is off at startup, never saved in a project and never turned on automatically. While
  it is on, the button turns orange and reads "Live routing edits ALLOWED", the Monitor panel shows "LIVE ROUTING
  EDITS ALLOWED" ("RTE EDIT" when collapsed), and the routing warnings list it. It covers only channel input patch and
  bus assignment: bus outputs, direct outputs, sends, keys and presets stay locked while LIVE, and feedback prevention,
  output-conflict checks, the routing lock and the recording safeguard always apply. Gain, fader, pan, mute, solo, EQ,
  dynamics and PFL/AFL are never affected. Tests: `testMixerControls`, `testRoutingIsolation`, `testRoutingFeedback`.
- Nothing in Phase 4 arms an output or turns LIVE on. Direct outputs load disarmed; presets and project load disarm everything.
- Main-side routing never changes Broadcast 1-3 or the Control Room: `testRoutingIsolation` changes bus outputs,
  direct outputs and send modes on every block for 240 blocks and compares those outputs bit for bit with a twin engine.
- Audio thread: the bus snapshot, cycle check, ordering and alignment use fixed arrays; sidechain buffers are sized when
  the device starts; no locks or allocation were added to the callback.

## Project format

Attributes on `<PulseProject>` (`rtBusOut*`, `rtDirect*`, `rtAuxPre*`, `rtFxPre*`, `rtKey*`, `rtInsKey*`,
`rtLoopbacks`, `rtLock`, `rtPreset*`); the project version stays 16. A project without them loads with the earlier
routing. Damaged values are repaired on load and reported (bus loops to Main, colliding direct outputs cleared, invalid
presets skipped, looping loopbacks discarded). `testRoutingPresets` (attribute round trip, legacy, damaged) and
`testRoutingRecall` (full save and reopen through the app).

## Limits

- Sends are per bus (as before), not per channel.
- Sidechain effects are not available in crash-safe (sandboxed) slots, on the master, Broadcast or Arrangement racks.
- Physical loopbacks are found only when declared; the app cannot see a cable.
- Direct outputs are silent when the Main output pair is missing (the Main mix is not rendered then).

## Hardware acceptance

See [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §6.
