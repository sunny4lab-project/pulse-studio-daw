# Phase 6: professional broadcast plug-in delay compensation (BC-P6-01)

Branch `phase6-broadcast-pdc` from `development` (`e75f206`, which now contains Phase 5). Not merged into
`release-candidate` or `main`. `main` stays at `6478b8c`; PH2-01 stays open.

Everything below was verified with synthetic signals and synthetic or crash-safe test effects on the virtual driver,
impulse by impulse. Real plug-ins, real outboard gear and real camera / encoder paths still need the hardware run in
[HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) section 8.

## What already existed (audited, kept)

| Area | Before Phase 6 |
| --- | --- |
| Main PDC | Low latency / Compensated (`setCompensated`), alignment over the bus graph (`AdvancedRouting.h` `planBusAlignment`), Arrangement and track-send alignment, latency report, 8192-sample limit turns LIVE off. |
| Broadcast | FOH-following Broadcast channels tap the strip **before** its inserts, so Main PDC never reached Broadcast. Broadcast track, bus and Program Master racks refused any effect reporting latency. "Quality" mode existed only for the Program Master rack and could not be used (loading was refused). |
| A/V delay | Manual 0 to 500 ms on the Broadcast output only. |
| Crash-safe hosting | A crashed, hung or late helper passed its input through **undelayed**, so a compensated mix lost alignment by the effect's latency. |
| Sidechain | Keys came straight from the inputs; under compensation a key was early by the latency in front of the keyed effect. |
| Subgroup sends | AUX / FX sends of a bus feeding another bus left earlier than the buses feeding Main (the AUX mix heard the subgroup twice, offset). |
| Hardware inserts | None. |

## What Phase 6 adds

- **Broadcast modes.** The Broadcast dock button now reads **Broadcast: Low latency** (default, as before: latency
  effects are bypassed, and each one is listed) or **Broadcast: Compensated**. It is independent of the Main mode.
  Changing either is refused while LIVE, so no latency appears mid-show. The project attribute is the old
  `bcQualityMode`, so older projects load unchanged.
- **Broadcast alignment** (Compensated). Latency effects are now accepted in Broadcast track, bus and Program Master
  racks (4096 samples per rack). Each block the engine reads every effect's reported latency and plans:
  own-patch Broadcast tracks align at `channelAlign` (the longest track chain), Broadcast buses at `busAlign` (the
  longest bus rack), track-level reverb / delay sends with bus-level sends. FOH-following channels and zero-latency
  tracks wait `channelAlign` as a group. The Program Master rack delays the whole programme and is reported. Serial
  chains, parallel tracks, bypassed and reordered effects and latency changes while running are all re-planned.
- **Isolation.** Broadcast alignment uses its own delay lines and buffers. Main never reads them, and Broadcast reads
  Main only at the pre-insert tap. Main PDC changes leave Broadcast bit-identical, and Broadcast changes leave Main and
  Control Room bit-identical (tested). Above 8192 samples, or if alignment memory was not prepared, Broadcast drops
  to Low latency for that block and flags it. LIVE and Main are not touched (unlike Main, which turns LIVE off).
- **Main sends and sidechain.** Subgroup and send-only buses now delay their AUX / FX sends to the Main reference
  time (pre- and post-fader alike). Sidechain keys on channel and bus inserts are delayed by the latency already in
  front of the keyed effect: the bus's arrival time plus the effects before it in the rack.
- **Crash-safe latency.** A sandboxed effect that crashes, hangs or misses its deadline now passes its input through
  delayed by its reported latency (a preallocated history ring), so the path stays aligned. A runaway effect bypassed
  by the guard drops out of the plan, and the mix re-aligns at the next block.
- **Hardware inserts.** With LIVE off, **round-trip measurement** plays a fixed -20 dBFS pseudo-random burst on the
  insert send pair and cross-correlates the return. It reports samples, ms, a confidence figure and the return level,
  and refuses no return, a noisy return, more than 4096 samples, ports in use, or LIVE on. **Hardware insert slots**
  (`Engine::addExternalInsert`) on mixer, bus, master and Broadcast racks send the rack signal to the output pair and
  return the input pair. The measured round trip is reported as latency, so both compensations align them like
  plug-ins. They send only while LIVE. When LIVE is off, when the return is missing or non-finite or above +24 dBFS,
  and after a project reload until the operator confirms the ports, they pass audio through delayed by the same
  latency. Send pairs are reserved against Main, AUX, Broadcast copies, Control Room and direct outs. Return inputs
  must feed nothing else (feedback protection).
- **A/V sync.** Manual mode is unchanged. Auto mode: the operator enters the video path delay. The engine sets
  A/V delay = video - (device input + output latency + Broadcast processing latency), sample-exact, and shows the
  residual. While LIVE, a change is **held** (no gap on air) until **Re-sync** or LIVE ends. If audio is already later
  than the video, the delay stays 0 and the report asks for video delay.
- **Reports and indicators.** `Engine::broadcastLatencyReport()` gives per track (plug-in, compensation, total) and
  per bus, the Program Master, limiter, look-ahead, alignment, A/V delay, device latencies and A/V residual, in samples
  and ms. The Main `latencyReport()` gained ms and the shared Phase 6 notes. The Broadcast dock's Processing line shows
  the totals, and Diagnostics lists every uncompensated or unavailable path: bypassed latency effects in Low latency,
  a compensation fault, audio later than video, A/V held, crashed effects on their aligned fallback, hardware inserts
  unconfirmed / not sending / bad return, unaligned keys or sends.

## Realtime safety

Nothing allocates, locks or blocks in the callback. Delay lines are allocated on the message thread with audio
detached (`prepareAlignment`, `setBroadcastCompensated`, rack `prepare`, sandbox and hardware-insert construction).
The callback only reconfigures them. A change of delay clears that line, so a path is silent for the new delay
length, never wrong audio. The measurement burst and capture buffers are preallocated; the correlation runs on the
message thread.

## Verification (impulse based)

Six new native groups (66 in total). Each injects a single 0.5 sample and locates it on the output through the real
callback:

| Group | Checks |
| --- | --- |
| `testBroadcastPdc` | Low latency: all paths together and 4 bypass notes. Compensated: FOH channel, 100-sample track, 30+20 serial track on a 64-sample bus all arrive at +164 samples. Main arrival unchanged. Bypass, reorder, 100 to 20 latency change while running, Program Master +48, over-limit fallback with LIVE and Main intact. Report values in samples and ms. |
| `testPdcIsolation` | 120 blocks bit-identical Broadcast outputs with Main PDC and Main latency effects, and bit-identical Main + Control Room with Broadcast Compensated and Broadcast effects. Nothing arms. Mode changes refused while LIVE. CPU per block. |
| `testPdcSendsSidechain` | Subgroup AUX sends pre and post fader arrive with Main and as one peak. Bus key after 64 samples and channel key after 32 samples arrive with the programme. Low latency mode: keys undelayed. |
| `testPdcCrashSafe` | Sandboxed 64-sample effect aborting after 30 blocks, on a Main channel and on a Broadcast track: same arrival before and after the crash. Runaway effect bypassed by the guard: plan back to 0. |
| `testHardwareInsert` | Synthetic 300-sample loopback measured as exactly 300 (also with noise on the return). No return refused, LIVE / AUX pair / used input / odd channel refused. Insert on Drums aligned with Instruments at +300. Silent send with LIVE off. Gear unplugged keeps alignment. Port conflicts refused. Identifier parse. Restored insert needs confirmation. |
| `testBroadcastAvSync` | Video 100 ms, device 64 + 96: applied delay and arrival exact, residual 0. Hold while LIVE, re-sync. Video too short: 0 delay and note. Manual mode unchanged. |

### Measured latency (synthetic, 48 kHz, from the test log)

| Path | Samples | ms |
| --- | --- | --- |
| Broadcast fixed processing (true-peak limiter 276 + compressor look-ahead) | 516 | 10.75 |
| Test alignment: tracks 100 / 50, bus 64 | 164 | 3.417 |
| Hardware-insert loopback (synthetic) | 300 | 6.250 |
| Main through crash-safe 64-sample effect, before and after its crash | 64 | 1.333 |

### CPU and memory

CPU: the `testPdcIsolation` log line `pdc cpu:` gives the callback time per 256-sample block with and without
Broadcast Compensated on each CI runner (VM figures; the show-PC numbers come from HARDWARE_ACCEPTANCE section 8).
Local Ubuntu 24.04 VM (Release, 3-channel test session, 2000 blocks): 157.1 us/block without Broadcast PDC,
195.4 us/block with Broadcast Compensated (three delay effects, 310 samples of alignment), against a 5333 us block
budget. Most of the difference is the three test effects themselves. Alignment costs one ring read/write per sample
per delayed stereo path; a path whose delay is 0 costs nothing.

Memory added (48 kHz, allocated only where noted):

| Item | When | Size |
| --- | --- | --- |
| Broadcast bus-input, send and bus-rack delay lines (10 + 4 + 10 x 2 x 8193 floats) | Broadcast Compensated | about 1.57 MB |
| Per own-patch Broadcast track delay line | Broadcast Compensated | 64 KB each |
| Main subgroup send delay lines (10) | Main Compensated | 640 KB |
| Sidechain key delay line | per keyed slot | 64 KB each |
| Late accumulators, send scratch | always | about 0.2 MB |
| Crash-safe history ring | per sandboxed effect | 64 KB each |
| Hardware insert pass-through ring | per hardware insert | 96 KB each |
| Round-trip measurement burst and capture | always | 0.22 MB |

### CI

Run [48676717637](https://github.com/sunny4lab-project/pulse-studio-daw/actions/runs/48676717637) at `e57515b` is green on Windows, macOS and Ubuntu, 66/66 native groups on each, all six Phase 6 groups
included. The first Phase 6 CI (runs 48671686500 / 48671689918 at `a6fc8b5`) failed only in tests outside Phase 6:

- Windows `testPluginScanning` (recurring, PLUG-01): the scan helper that deliberately aborts was reported as
  *Timed out* instead of *crashed*. Cause: `abort()` in the helper went to Windows Error Reporting (MSVC's
  `_CALL_REPORTFAULT` uses `__fastfail`), and WerFault held the dying process about 2 s, past the Plugin Manager's
  1.5 s scan timeout (the show PC measured 2.1 s). Fix `e57515b`: helper processes (plugin scan, plugin sandbox,
  instrument render) call `platform::exitImmediatelyOnCrash()` first, which on Windows suppresses the fault box and
  report-fault and terminates the process at once on `SIGABRT` or an unhandled exception, and on macOS / Linux
  `_exit`s on fatal signals so the crash reporter does not run. The scan timeout and the test's assertions are
  unchanged. `testPluginScanHelper` now also launches a crashing helper directly and requires a failure exit within
  1.2 s: Windows 15 ms, macOS 372 ms, Linux 10 ms in run 48676717637.
- macOS `testSandboxInstrument`: one crashing-instrument block took 6.31 ms (helper wait 2.70 ms) against the 4.8 ms
  limit on the VM, the rest being the crash reporter loading the 3-core runner. With the helper no longer reported
  by ReportCrash the same block took 2.81 ms in run 48676717637. The limit is unchanged.

## Limitations

- Synthetic only. No real plug-in, outboard device, converter, camera or encoder was measured here.
- Broadcast buses are flat (no Broadcast bus-to-bus subgroups), so Broadcast alignment has two stages. Broadcast
  effects receive no sidechain key (keys are silent, as before).
- Broadcast alignment uses the longest track chain for every track (not per bus), so a track can wait for a longer
  chain on another bus. This is simpler and keeps the track-level sends coherent.
- A latency change while running re-plans at the next block. The re-timed paths are silent for the new delay length
  (a short gap, never misaligned audio). Do it off air.
- Bus direct outputs of subgroups are not delayed to the Main reference time (they are separate feeds).
- Hardware inserts: stereo only, even output pairs, no UI yet (engine API, saved in the project, restored
  unconfirmed). The measurement assumes a linear, time-invariant device: a device with its own variable latency (for
  example a network or USB device) must be re-measured. Arrangement track racks cannot hold hardware inserts.
- A/V auto sync trusts the driver's reported input and output latency, and the operator-entered video delay.
- UI: the Broadcast dock Processing tab has the mode button, **A/V: Manual / Auto**, the video delay and **Re-sync**,
  the latency totals and the first note; Diagnostics lists every note. Hardware-insert measurement and placement have
  no UI yet (engine API and project format only).
