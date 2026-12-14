# Phase 1 hardware acceptance procedure (independent Main and Broadcast mixers)

Short, device-agnostic run sheet for physical acceptance of Phase 1 on the `phase1-audit` build. The checks are the
same for any interface and driver (ASIO, WASAPI, Core Audio, ALSA/JACK, network audio). Named devices (Behringer WING,
Focusrite 2 x 2, show-PC interfaces) are **test cases**, not requirements: run the procedure on every interface used in
the show, one result row each. Detail behind each step: [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) section 13 and
[PHASE1_AUDIT.md](PHASE1_AUDIT.md). Every simulated result in those documents stays "simulated" until this is done.

## Before you start

- Install the test build; record the installer and `Pulse Studio.exe` SHA-256, the source commit and the CI run.
- Close any other Pulse Studio instance (an installed copy holding the driver blocks the test build).
- Have: one microphone, one stereo source (playback or keyboard), headphones or monitors on two separate output pairs,
  one loopback cable (any output to any spare input), and a recorder or second meter for the Broadcast output.
- Use a **new project** unless a step says otherwise.

## Procedure

| # | Check | Steps | Pass when |
| --- | --- | --- | --- |
| 1 | Device connection | Audio Devices: choose driver and device, enable the inputs and outputs you need, 48 kHz, 256 samples. | Header shows Audio Engine Connected; inputs meter; no error. Unplug and replug once: both mixers stop and come back on their saved outputs, nothing else becomes assigned, no click. |
| 2 | Microphone on Main and Broadcast | Main Master on Out 1/2, Broadcast Master on another pair. Add a channel, then choose the microphone input on the Main strip. | Microphone heard / metered on both outputs with no other action (no arming, no feed switch, no AUX). The Broadcast strip shows the same input (Auto Sync). |
| 3 | Independent Master outputs | Move the Broadcast Master to a third pair, then back. Move Main to another pair. | Each signal follows only its own Master; no click or pop when assigning or moving (record the outputs). A pair used by the other Master is refused with a message naming it. |
| 4 | Main-only and Broadcast-only | Broadcast Master to **No output**; then Broadcast back and Main to **No output**. | The Master on No output is silent on every physical output while its meters still move; the other output is unchanged. |
| 5 | Independent mute controls | Mute / unmute the Main channel, then the Main Master; then the Broadcast channel, then the Broadcast Master. | Each mute silences only its own mixer. New channels and both Masters start **unmuted**; Broadcast counterparts start at -12 dB. |
| 6 | Mono and stereo sources | Microphone as mono (one input); stereo source as an input pair on a second channel. | Mono centred on both mixers; stereo keeps left/right on both mixers, no channel swap or doubling. |
| 7 | Automatic Broadcast input sync | Change the Main input of the microphone channel. Then give its Broadcast strip its own input and change Main again. | Broadcast follows the first change; after its own input is chosen it keeps that input. |
| 8 | Physical output reassignment | Reassign Main, Broadcast Master, one AUX and one Broadcast copy to different pairs while audio runs. | Every destination plays on its new pair only; conflicts refused with a clear message; a pair the device lacks shows Broadcast Output Unavailable and nothing moves. |
| 9 | Channel creation and removal during processing | With programme running on both outputs: add 4 channels, delete 2, add a Broadcast-only channel and remove it, add hardware inputs. | No dropout, click or level change on the channels that were not touched (listen and record both outputs). Each edit applies at once. If the driver ever stops responding, the edit is refused with "The audio driver is not responding ... Nothing was changed"; nothing else may change. |
| 10 | Buffer sizes | Repeat steps 2 and 9 at 32, 64, 128 and 256 samples where the driver offers them (skip sizes it does not offer and note it). | No dropouts in 2 minutes at each size; record callback time and deadline misses from the diagnostic report (HARDWARE_ACCEPTANCE section 4). |
| 11 | Round-trip latency | Loopback cable from a spare output to a spare input. Measure at 64 and 256 samples (and 32 / 128 if offered) with a round-trip utility on the same driver and settings, or by recording the loopback input in Pulse Studio while a click plays and measuring the offset. | Record the measured round trip and the driver-reported input + output latency. Expected in Pulse Studio: Main adds 0 samples; Broadcast adds a fixed 516 samples (10.75 ms at 48 kHz) for its limiter and look-ahead. |
| 12 | Legacy project | Open a project saved before Phase 1 with Broadcast on AUX 1 (with and without sends). | Broadcast Master takes AUX 1's old pair and level (owner decision P1-AUD-04, also with sends); load notes list each change. |

## Recording the result

One row per interface and driver. Status is "Pass", "Fail (describe)" or "Not offered by driver".

| Interface / driver | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 (32/64/128/256) | 11 (round trip ms @ 64 / 256) | 12 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| | | | | | | | | | | | | |

Attach: diagnostic reports, output recordings for steps 3 and 9, CPU/RAM with both mixers loaded
(`--benchmark --broadcast-mix --channels=48`). Phase 1 is accepted only when every row passes; until then the build
is a test build, not a production release.
