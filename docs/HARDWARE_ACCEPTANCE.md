# Pulse Studio - hardware acceptance checklist

This checklist covers the device-dependent checks that CI cannot perform.
Use a test project and a low monitor level. Do not make routing changes during
a live service. A screenshot of the Figma prototype is **not** device evidence.

## Equipment and connection

- Windows 11 computer with the Behringer WING and/or Dante Virtual Soundcard
  drivers installed; WING USB and Dante are separate tests.
- For the Dante test, configure DVS at 48 kHz with the intended 64x64 mode,
  then confirm the actual enabled channel count in Pulse Studio. Do not assume
  64 channels are enabled merely because DVS supports that mode.
- A physically separate stereo output pair for the broadcast return, if the
  interface exposes one. Keep the FOH route unchanged while checking it.
- Optional Focusrite interface as a conventional ASIO/Core Audio reference.

## 1. Driver discovery and setup

1. Open **Audio Devices**, stop transport and turn LIVE off.
2. Click **Refresh devices** and check **Discovered devices**.
3. Choose the actual backend and named input/output device in the setup card.
4. Select 48,000 Hz and start at 256 samples. Connect, then inspect the active
   input/output lists. Repeat at 128 and 512 only if the driver offers them.
5. Check that the app does not claim a connected device when the driver is
   offline and that setup survives a safe restart.

**Pass:** device and backend names match the OS driver; sample rate, buffer,
enabled channel names and counts are correct. No silent device substitution or
unexpected LIVE activation occurs.

## 2. Input channels and independent routing

1. With LIVE off, use **Create mixer inputs** to create muted strips for enabled
   input slots. Check the first, a middle, and the last available input.
2. Unmute one known-safe test input at a low level and confirm the source meter
   follows it without appearing in unrelated strips.
3. In **Routing Matrix**, send test audio to the intended bus; check that Mute,
   Solo and pan have the expected scope.
4. In **Broadcast Control**, create an independent broadcast channel, patch its
   input, select a broadcast bus, then choose the dedicated hardware stereo
   return pair.
5. Adjust a broadcast fader while watching the FOH/master path. Confirm the
   house path is not unintentionally changed by broadcast-only adjustments.
6. Verify left and right independently, including the physical return into the
   ATEM/OBS path, with any redundant ATEM audio processing disabled.
7. With LIVE off, open **Broadcast Control → Setup** and set **A/V sync** to
   120 ms; then resume the test feed. Measure the output against a matching
   zero-delay recording or clap/slate reference. Confirm only AUX 1 is delayed,
   FOH timing stays unchanged, and disarming/rearming produces silence during
   the delay's initial fill rather than old audio. Restore 0 ms afterwards.

8. With a known broadcast test mix, use **Setup → Save scene** (slot 1),
   close and reopen Pulse Studio, restore the same project and press
   **Recall scene**. Confirm only broadcast fader, pan, mute, lock and mix mode
   change; no output becomes armed and routing does not move. Then modify one
   channel name, house/broadcast input assignment or broadcast bus patch and
   confirm Recall refuses to apply the old scene. Save it again only after
   verifying the revised patch. Saved slots are user-local, not part of the
   project file; no scene is applied automatically at startup.

9. With LIVE off, open **Broadcast Control → Setup → EQ**, enable the
   broadcast EQ and apply a controlled +3 dB change to the 1 kHz band.
   Restart the test feed and compare the physical AUX 1 return against the
   FOH output. Only broadcast should change. Stop LIVE, press **Flat**, and
   confirm the default 0 dB/bypassed signal path is neutral. Save the `.pulse`
   project, reopen it, and confirm the EQ values and enabled state are restored
   without arming a live output. Finally bypass EQ before normal operation.

   Positive delay makes broadcast audio **later**; it cannot correct audio
   that is already later than the video. Change it only with LIVE off.

**Pass:** distinct house and broadcast levels/routes; correct stereo assignment,
no right-only output, no accidental feedback loop, and no broadcast signal
when the selected hardware pair is unavailable.

## 3. Buffer and stability check

1. Capture the idle CPU and memory footprint before loading plugins.
2. Record actual rates, buffers, driver CPU load, peak levels, dropouts and
   write-error counts after a 10-minute controlled audio pass.
3. Load one known installed plugin at a time while LIVE is off; confirm the
   plugin scanner does not freeze the audio process.
4. Recheck 128/256/512 sample operation and compare the same signal path.
   Include a run at 0 ms and 120 ms broadcast A/V delay, watching CPU and
   audio deadline misses to confirm the delay stays low overhead.
5. Measure physical round-trip latency with an external loopback procedure if
   needed. The displayed buffer duration is **not** measured round-trip delay.

**Pass:** no audio-engine fault, unexpected disconnect, deadline miss, dropout
or escalating memory usage under the agreed test load. Record the exact
hardware/driver/plugin versions alongside the measurements.

## 4. Save a diagnostic report

Open **Audio Devices → Diagnostics → Export diagnostics** and save the generated
`.txt` file. It includes the selected backend, discovered endpoints, enabled
channel names, sample rate, buffer size, engine faults and write errors. No
audio content is captured. Review the report before sharing it if your device
names include private information.

For an operator handoff, open **Broadcast Control → Export log** and choose a
location for the current session's last 100 broadcast events. This is not a
complete audit trail, and the event history is not automatically preserved
when Pulse Studio closes. Check the text for sensitive channel names before
sharing it.

## Evidence to attach to the acceptance result

| Scenario | Device/backend | Rate | Buffer | Inputs/outputs | Result |
| --- | --- | --- | --- | --- | --- |
| WING USB | | | | | Pending physical test |
| WING Dante / DVS | | | | | Pending physical test |
| Focusrite reference | | | | | Pending physical test |
| Independent broadcast return | | | | | Pending physical test |
| Broadcast A/V sync +120 ms | | | | | Pending physical test |
| 10-minute plugin load | | | | | Pending physical test |

CI verifies compilation, non-hardware unit tests and UI snapshots. It cannot
substitute for any of the hardware tests above.
