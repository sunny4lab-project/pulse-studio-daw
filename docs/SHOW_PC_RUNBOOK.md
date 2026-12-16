# Show-PC runbook

This runbook is the order of work for qualifying a show computer (Windows, or a
Mac / Linux machine with the notes below) before Pulse Studio is used in a
service. It is **supervised**: an engineer runs it with the operator present,
and both sign the record in [ACCEPTANCE_RECORD.md](ACCEPTANCE_RECORD.md). It has two parts: an automated check that
anyone can run, and hands-on device steps that need the console, an engineer
and a low monitor level. The detailed pass criteria for every hands-on step are
in [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md). This page tells you which
order to do them in and what to write down.

Allow about two hours the first time. Do **not** do any of this during a live
service.

## Before you start

- Install Pulse Studio from the CI installer for the exact commit you are
  qualifying: the `release-candidate` head recorded in DEVELOPMENT_STATUS.md
  (section *Release candidate 0.29.0 rc2*). Write down the commit SHA and the
  installer SHA-256 (both are in `build.json` next to the installer) and check
  the hash against the one recorded there.
- Keep the rollback package at hand (rc1 or 0.28.0) and a copy of the show
  projects: projects saved by rc2 (format 16) do not open in older versions.
- **Mac / Linux:** there is no automated script; do step 1 by hand (driver
  listed, rate and buffer set, no other audio applications) and continue with
  step 2. Install from the `.dmg` (Control-click → Open the first time) or the
  `.deb`.
- Install and start the driver(s) for the audio hardware the show uses (any
  ASIO/WASAPI interface or network audio virtual soundcard) at 48 kHz, set to the
  channel count you intend to use. No specific brand is required; WING, Dante
  and Focusrite are only optional reference devices.
- Set the Windows power plan to **High performance** or **Ultimate
  Performance**. Turn off Wi-Fi/Bluetooth if they are not needed for the show.
- Close other audio applications (OBS can stay closed until step 4).
- Have the plugins you plan to use installed, with their versions noted.

## Step 1 - Automated check (10 minutes, no audio is played)

Open PowerShell in the `tools` folder of the installation (or the repository)
and run:

```powershell
powershell -ExecutionPolicy Bypass -File .\showpc-check.ps1
```

Options: `-Exe "C:\path\Pulse Studio.exe"` if Pulse Studio is not in the
default location, `-Channels 32` to match a smaller input count,
`-Seconds 600` for a longer synthetic run, and `-ExpectDevice "name"` (repeatable)
to confirm that the specific interface(s) this show uses are visible.

The script does not open an audio device, arm LIVE or change routing. It:

1. records the Windows build, CPU, RAM, power plan and audio services;
2. confirms the ASIO backend is present and lists every device each backend
   can see, and checks that at least one usable input/output device exists
   (it does not look for any particular brand);
3. runs the built-in self-tests (20 groups);
4. renders a synthetic 64-channel load at 128, 256 and 512 samples, once with
   effects in-process and once with crash-safe (separate process) hosting.

Keep the raw diagnostics private. The check writes `%LOCALAPPDATA%\PulseStudio\Diagnostics\showpc-report-<date>\report.md` plus the raw logs. The verdict at
the top is:

| Verdict | Meaning | What to do |
| --- | --- | --- |
| READY for hands-on device checks | Everything passed | Continue to step 2 |
| READY WITH WARNINGS | Something is not ideal (power plan, only shared-mode devices, an optional named device not found, p99 above 50%) | Fix it or note why it is acceptable, then continue |
| NOT READY | A self-test failed, no usable audio device was found, or the synthetic load missed deadlines | Stop. Send the report folder to development |

Synthetic numbers are a floor, not a sign-off: they contain no real plugins and
no driver. They tell you whether the computer is fit to continue.

## Step 2 - Driver and channel discovery (checklist section 1)

1. Open **Settings → Audio devices**, stop transport, LIVE off.
2. Select the backend and device that the report listed; 48 kHz; 256 samples.
3. Check the enabled input and output counts against the driver's own panel.
4. Repeat at 128 and 512 if the driver offers them.
5. Restart Pulse Studio and confirm the setup is restored and LIVE is still off.

Record: backend, device name, rate, buffer, input/output counts.

## Step 3 - Inputs and routing (checklist section 2, steps 1-3)

Create muted mixer inputs, unmute one safe test input at a low level, check the
first, a middle and the last input, then check Mute/Solo/pan on the intended
bus in the Routing Matrix.

## Step 4 - Broadcast path (checklist section 2, steps 4-11)

Do these with the ATEM/OBS feed connected and its own audio processing turned
off: independent broadcast channel, dedicated stereo return, left/right check,
A/V sync at 120 ms then back to 0, scene save/recall and the refusal case,
broadcast EQ, Broadcast FX and latency refusal, and the external true-peak
measurement.

## Step 5 - Real plugins (checklist section 3, step 6)

Load the show's real effects one at a time with LIVE off. For each one, try it
in-process first. If it misbehaves (crash, freeze, very high CPU), turn on
**Load in a separate process (crash-safe)** in the rack and try again; if it
still misbehaves, keep it bypassed and note it.

Fill in the real plugin-load table in the checklist for 0, 1, 4 and 8 effects
and for the intended chain. Use the process CPU and RAM from Task Manager and
the deadline figures from **Export diagnostics**.

## Step 5b - Instruments and MIDI (checklist section 3b)

If the show uses virtual instruments: load each one in its Instruments slot
(crash-safe if offered), assign its MIDI input and channel, create its mixer
channel, play it from the keyboard (notes, sustain, pitch bend), then measure
MIDI latency with **Latency...** and a MIDI loopback cable. Record the result
line in the section 3b table.

## Step 6 - Ten-minute stability pass (checklist section 3, steps 1-5)

With the intended real chain, run controlled audio for 10 minutes at the show
buffer size, then at 128 and 512. Record dropouts, deadline misses, write
errors and whether process memory keeps growing. Measure round-trip latency
with an external loopback if the show depends on it.

## Step 7 - Save the evidence

1. **Settings → Audio devices → Diagnostics → Export diagnostics**.
2. **Broadcast Control → Export log**.
3. Put the exported files, the `showpc-report-<date>` folder and the filled-in
   checklist tables in one folder named after the computer and the date.
4. Note any plugin left bypassed or moved to separate-process hosting.

The computer is qualified for the commit you tested. Repeat steps 1, 2 and 6
after a Pulse Studio upgrade, a driver update or a Windows feature update.
