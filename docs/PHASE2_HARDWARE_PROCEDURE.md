# Phase 2 hardware procedure · ultra-low-latency FOH and IEM

Run sheet for HARDWARE_ACCEPTANCE §14 on the show PC with the show's interface (any manufacturer, any driver).
Use a verified test build of audit source `119d46b`. Record SHA, installer hash, OS, backend, driver, firmware and physical wiring. CI 49216548328 covers the older `3a1ed00` only. Run Phase 1 (§13,
[PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md)) first or in the same session; Phase 2 does not replace it.

Record for every step: interface and driver, sample rate, buffer, result, and attach the exported diagnostics report.
Everything here is the **physical** evidence; the simulated figures are in
[PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md).

Equipment: the show interface; one short cable from a spare output to a spare input (loopback); headphones or an in-ear
pack on a spare output pair; a microphone; a second person to talk while you listen if possible.

## A. Buffers

1. Close the app, set the interface's own control panel to its lowest buffer, open Pulse Studio, open Audio device.
2. Note the buffer sizes offered. Only sizes the driver supports must appear while the device runs. Choose 16 (or the
   smallest offered), then 32, 64, 128, 256 and 512 where offered. If the driver picks another size, the notice must say so and list its sizes.
3. Pass: every offered size opens and plays; no size is offered that the driver refuses.

## B. Measured round trip (P2-LAT-01)

1. Schedule an offline test. Calibration pauses every programme output. Stop playback and all recorders, unassign Broadcast and copies. Disconnect PA, wedges and IEM transmitters on **both** legs of the spare pair. Disable interface direct monitoring, hardware loopback, phantom power and any console or software returns to listeners. Verify patch labels with an external meter. Use line-level ports. Do not proceed if the paths cannot be isolated.
2. Cable the left spare output to the left spare input. Verify **both** channels of each pair are enabled and unused. In Audio device > Diagnostics choose Measure round trip. Cancel once and verify silence. Choose both pairs explicitly. A -20 dBFS burst plays on both outputs. Capture all connectors independently. Only the intended pair may carry the burst.
3. Take three readings per offered size. Log raw samples, ms and confidence, driver input and output, and buffer duration separately. Compare the raw cable path with the driver sum. Avoid adding the buffer again. Use a separate external reference for processed paths. Fail unstable, ambiguous or missing returns.
4. With listeners disconnected check refusal of occupied outputs and used returns. Reassign the test pair to a monitor during a run and verify abort. Restart the device, change rate, buffer or compensation and confirm the old measurement is no longer current. Recheck routing before restoring programme feeds.

## C. FOH has no added latency

1. Low latency mode (default). Microphone on a channel to Main on Out 1/2. Talk; FOH sound has no echo or comb filter
   with the direct sound in the room, at the lowest stable buffer.
2. Insert a plug-in that reports latency (for example a linear-phase EQ or a lookahead limiter) on that channel: the
   warning appears, says Low latency mode skips it. Choose **Keep**: FOH unchanged. Repeat on the Main master: the
   warning must say the effect is skipped. Keep and Escape preserve the slot. Check the saved project reopens with its original bypass flag and notice. Select Compensated off air. Use external synchronized capture to verify the serial delay and explicit bypass. Check zero-latency effects still run. Record any click during transitions.
3. Broadcast Master on another pair with Broadcast processing on: FOH timing does not change (simultaneous external reference and Main capture before and after).

## D. Musician monitor mix (P2-IEM-01)

1. Routing > Monitor mixes > Add. Test all eight with No output, independent levels and opposite pans. Confirm internal metering and no physical writes. Name one and choose an isolated pair. Add sends for the microphone and a playback
   channel; pan them.
2. Listen on the in-ear output: the musician hears their own voice without echo at the lowest stable buffer.
3. Switch Main to Compensated mode with a latency plug-in on a Main channel: the monitor mix timing does not change
   (external reference capture before and after, same value).
4. Change Main faders: pre-fader mix unchanged; switch the mix to post-fader: it follows Main.
5. Tap Input vs Channel: Input ignores channel EQ and dynamics.
6. Try to put the mix on the Main pair or the Broadcast Master pair: refused, naming the user.
7. Save, close, reopen: mix, sends and pans come back. Remove the mix: its output stops without a click.
8. Hardware direct monitoring: if the interface has its own zero-latency monitor mixer, note it; Pulse Studio does
   not control it (expected).

## E. Deadline and stability (PH2-01 / P2-PERF-01)

1. Screen 16, 32, 48, 64 and 128 channels where supported at each offered size. Then use the show count with Main + Broadcast + 2 monitor mixes, AI Auto Mix off, at the lowest
   buffer that passed A. Play 20 minutes. Then AI on, 20 minutes. Then the show's real plug-ins, 20 minutes.
2. After each: Export diagnostics. Record callbacks, deadline misses, the cause split (CPU-bound / pre-empted / mixed /
   with allocation), late starts, max callback, CPU, RAM.
3. Run `tools/ph2-01-matrix.ps1` on Balanced and High performance power plans (about 40 minutes each).
4. Require zero deadline misses, gated blocks, late helper responses and audible dropouts, stable RSS and zero callback heap events. Capture mean, P95, P99, P99.9, max, x-runs and output waveforms. Repeat failures with effects removed and AI off. Align wall and thread CPU with OS scheduling, DPC/ISR, power, thermal, disk and driver traces. A low CPU share alone does not establish a cause.

## F. Structural edits while playing

1. While playing at the lowest stable buffer: add and delete Main channels, add / remove a monitor mix, insert and
   remove a plug-in. Pass: no click, no dropout longer than one buffer, nothing refused unless the driver is hung.
2. Unplug and replug the interface (or restart its driver): audio and monitor mixes return without restarting the app.

## Evidence to keep

Exported diagnostics report per step, the benchmark/matrix JSON, the buffer list, the measured round trip per buffer,
and a short note of what was heard. Put them with the acceptance record; mark each item Pass / Fail / Not run.
