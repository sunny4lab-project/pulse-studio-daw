# Phase 1 qualification: Main Stereo Master, Broadcast Program Master and output isolation

| | |
|---|---|
| Implementation commit | `271809a3033bad608265230f90747aee60d15b4c` on `phase1-master-outputs` |
| Integrated heads | `ai-automix` 479ee488bfb6b863ff511970879df4821d1732c7, `broadcast-output-quality` bfa646e94b944fd083a0d19be05228c713b4732e (both ancestors of the implementation commit) |
| Frozen release candidate | `release-candidate` 6478b8c, unchanged; nothing merged into it |
| Environment | Ubuntu 24.04 container, Linux 6.18 x86_64, 2 vCPU, g++ 13.3, JUCE 8 Release build, Xvfb :99 (no audio device) |
| Hosted CI | Not run (pushed with `[skip ci]`) |
| Evidence status | Local only. Physical audio-interface checks are not covered (see Open items). |

All logs and screenshots here were produced by the Release build of the implementation commit; this evidence commit adds files under `docs/evidence/phase1-master-outputs/` only.

## Test results

| Suite | Result | Raw log |
|---|---|---|
| Native application tests (`Pulse Studio --test-stems`) | 47/47 pass, 0 fail: every regression group from `ai-automix` and `broadcast-output-quality`, plus `testMasterOutputIsolation` and `testMainStereoMaster` | `native-tests.log` |
| DSP tests (`pulse_dsp_tests`) | pass, including AI Auto Mix, broadcast limiter, bus dynamics and loudness-range tests | `dsp-tests.log` |
| Output isolation and measurements (extract) | all pass | `performance-and-isolation.txt` |

## Mandatory isolation

Two engines run in lockstep on identical input; one has the setting changed. Outputs are compared bit for bit (`Source/MasterIsolationTests.h`).

| Requirement | Result |
|---|---|
| Main Master adjustments do not affect independently sourced Broadcast | Main fader, mute, limiter on/ceiling/release changed over 96 blocks: Broadcast 1-3 bit-identical (also with the broadcast feed following FOH) |
| Broadcast Master adjustments do not affect Main | Output gain, input gain, ceiling, quality mode, dynamics, EQ, A/V delay, destination trim/mute/mono changed over 128 blocks: Main bit-identical (both feed types) |
| Broadcast latency does not delay Main | Impulse reaches Main at sample 2065 with Broadcast off, live, and quality mode + dynamics + 120 ms A/V delay |
| AI Auto Mix remains independent | FOH AI offset leaves Broadcast bit-identical; broadcast AI offset leaves Main bit-identical |
| Hardware output conflicts are rejected | Broadcast copy or AUX pair set onto the Main pair is never written and Main stays bit-identical; a duplicate copy pair is rejected; a colliding saved monitor pair is dropped on project load; pair setters refuse without a device; the Main output selector refuses pairs in use and changes while audio runs |
| Destination trims do not defeat final peak protection | Trims x8 and +inf with +12 dB input: worst sample peak -1.25 dBFS at a -1 dBTP ceiling, all samples finite |

Main master insert plug-ins: not exercised with a plug-in in the isolation test. In `AudioEngine.h` the broadcast output is finished (`finishBroadcastOutput`) before `masterInserts.process`, which processes the Main mix buffers only.

## Measurements

| Measure | Result |
|---|---|
| CPU | Broadcast callback 177-181 us per 256-sample block, 1 channel, 3 destinations, with and without monitor + AFL cue (5333 us deadline, about 3.4 %). Main Stereo Master refresh 3.3 us per update on the message thread. |
| RAM | Phase 1 adds no audio-thread memory or buffers. Main Stereo Master component 8.6 KB. Program Master buffers ~48 KB (earlier work). Whole application peak RSS during the new tests 22.5-26.4 MB (headless, no device). |
| Latency | Main: no added latency (impulse onset unchanged). Broadcast 1: +516 samples = 10.75 ms at 48 kHz, equal to the latency the app reports (limiter 276 + bus dynamics 240 look-ahead), plus A/V delay and any quality-mode plug-in latency. |
| Audio quality | Program Master sample peaks -1.25 / -3.25 dBFS at -1 / -3 dBTP ceilings with +12 dB input. Control Room PFL 0.200, AFL 0.050, programme 0.050; 64 monitor settings leave transmitted and FOH outputs bit-identical. Earlier limiter correction (not repeated): 60 Hz THD while limiting 1.197 % -> 0.000 %, worst true peak +0.59 -> -1.06 dBTP. |

## Native screenshots (`screenshots/`)

Captured with `Pulse Studio --capture-ui` on Xvfb. There is no audio device, so meter and loudness values are representative sample values; the Main section is labelled SAMPLE.

| Section | Expanded (1700x1000) | Compact (1360x800) |
|---|---|---|
| Main Stereo Master (Mixer) | `PulseStudio-UI-MainMaster-1700.png` | `PulseStudio-UI-MainMaster-1360.png` |
| Broadcast Program Master + Outputs | `PulseStudio-UI-Broadcast-Outputs-1700.png` | `PulseStudio-UI-Broadcast-Outputs-1360.png` |
| Control Room, Processing, Signal flow, Diagnostics | `PulseStudio-UI-Broadcast-{ControlRoom,Processing,SignalFlow,Diagnostics}-1700.png` | `...-1360.png` |

## Open items (kept open for review)

1. At 1360x800 the Program Master meter is short while the Broadcast dock is expanded; collapsing the dock gives a full-height meter. (KNOWN_ISSUES P1-MAIN-01)
2. The Main master limiter is sample-peak only (zero latency); its peak readout is labelled as an estimate, not true peak. (KNOWN_ISSUES P1-MAIN-01)
3. No physical audio-interface, hardware-output or long-run checks in this evidence; those are Phase 2.
