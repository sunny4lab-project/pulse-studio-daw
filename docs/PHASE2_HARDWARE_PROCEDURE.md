# Phase 2 hardware procedure · ultra-low-latency FOH and IEM

Run sheet for HARDWARE_ACCEPTANCE §14 on the show PC with the show's interface (any manufacturer, any driver).
Build: the Windows test installer from CI run 49216548328 at `3a1ed00` (artifact
`PulseStudio-Windows-Installer-3a1ed00…`, installer SHA256 `CB61C39D…8B24A8C`; full hash in DEVELOPMENT_STATUS.md) (unsigned test build; SmartScreen will warn). Run Phase 1 (§13,
[PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md)) first or in the same session; Phase 2 does not replace it.

Record for every step: interface and driver, sample rate, buffer, result, and attach the exported diagnostics report.
Everything here is the **physical** evidence; the simulated figures are in
[PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md).

Equipment: the show interface; one short cable from a spare output to a spare input (loopback); headphones or an in-ear
pack on a spare output pair; a microphone; a second person to talk while you listen if possible.

## A. Buffers

1. Close the app, set the interface's own control panel to its lowest buffer, open Pulse Studio, open Audio device.
2. Note the buffer sizes offered. Only sizes the driver supports must appear while the device runs. Choose 16 (or the
   smallest offered), then 32, 64, 128. If the driver picks another size, the notice must say so and list its sizes.
3. Pass: every offered size opens and plays; no size is offered that the driver refuses.

## B. Measured round trip (P2-LAT-01)

1. Patch the loopback cable from Out X to In Y. Audio device > Diagnostics > **Measure round trip**, choose the output
   pair and input pair of the cable, start. Keep the room quiet; the test signal is short and quiet.
2. Read "Measured round trip" (samples and ms) at 32, 64 and 128 samples (and 16 if offered).
3. Compare with "Driver round-trip estimate". Pass: measured value is shown, stable within a few samples on repeat;
   note the smallest buffer at which it is below 3 ms (target, not a guarantee).
4. Check the wording: the buffer duration line says it is not the round trip.

## C. FOH has no added latency

1. Low latency mode (default). Microphone on a channel to Main on Out 1/2. Talk; FOH sound has no echo or comb filter
   with the direct sound in the room, at the lowest stable buffer.
2. Insert a plug-in that reports latency (for example a linear-phase EQ or a lookahead limiter) on that channel: the
   warning appears, says Low latency mode skips it. Choose **Keep**: FOH unchanged. Repeat on the Main master: the
   warning says it delays FOH; choose **Bypass it**: no delay. Pass: the dialog's figures match the plug-in's latency.
3. Broadcast Master on another pair with Broadcast processing on: FOH timing does not change (loopback measurement on
   the Main pair before and after; same value).

## D. Musician monitor mix (P2-IEM-01)

1. Routing > Monitor mixes > Add. Name it, choose the in-ear output pair. Add sends for the microphone and a playback
   channel; pan them.
2. Listen on the in-ear output: the musician hears their own voice without echo at the lowest stable buffer.
3. Switch Main to Compensated mode with a latency plug-in on a Main channel: the monitor mix timing does not change
   (loopback on the monitor pair before and after: same value).
4. Change Main faders: pre-fader mix unchanged; switch the mix to post-fader: it follows Main.
5. Tap Input vs Channel: Input ignores channel EQ and dynamics.
6. Try to put the mix on the Main pair or the Broadcast Master pair: refused, naming the user.
7. Save, close, reopen: mix, sends and pans come back. Remove the mix: its output stops without a click.
8. Hardware direct monitoring: if the interface has its own zero-latency monitor mixer, note it; Pulse Studio does
   not control it (expected).

## E. Deadline and stability (PH2-01 / P2-PERF-01)

1. Workload: 48 channels (or the show count) with Main + Broadcast + 2 monitor mixes, AI Auto Mix off, at the lowest
   buffer that passed A. Play 20 minutes. Then AI on, 20 minutes. Then the show's real plug-ins, 20 minutes.
2. After each: Export diagnostics. Record callbacks, deadline misses, the cause split (CPU-bound / pre-empted / mixed /
   with allocation), late starts, max callback, CPU, RAM.
3. Run `tools/ph2-01-matrix.ps1` on Balanced and High performance power plans (about 40 minutes each).
4. Pass: no audible dropout; misses recorded with their cause. CPU-bound misses point at DSP / plug-ins (raise the
   buffer or remove the plug-in); pre-empted misses point at drivers, power management or background software.

## F. Structural edits while playing

1. While playing at the lowest stable buffer: add and delete Main channels, add / remove a monitor mix, insert and
   remove a plug-in. Pass: no click, no dropout longer than one buffer, nothing refused unless the driver is hung.
2. Unplug and replug the interface (or restart its driver): audio and monitor mixes return without restarting the app.

## Evidence to keep

Exported diagnostics report per step, the benchmark/matrix JSON, the buffer list, the measured round trip per buffer,
and a short note of what was heard. Put them with the acceptance record; mark each item Pass / Fail / Not run.
