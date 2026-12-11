# Supervised acceptance record

One record per show computer and per qualified build. Fill it in during the
supervised run of [SHOW_PC_RUNBOOK.md](SHOW_PC_RUNBOOK.md); the pass criteria are in
[HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md). Attach the exported diagnostics,
Broadcast log and `showpc-report-<date>` folder. CI evidence is not hardware
evidence: leave a row "Pending" rather than copying a CI result into it.

| Item | Value |
| --- | --- |
| Computer / OS version | |
| Pulse Studio commit (from `build.json`) | |
| Installer SHA-256 (matches DEVELOPMENT_STATUS.md?) | |
| Audio interface(s) and driver version(s) | |
| Sample rate / show buffer | |
| Rollback package available (rc1 / 0.28.0) | |
| Engineer | |
| Operator | |
| Date | |

| Runbook step | Checklist section | Result (Pass / Fail / Not used) | Notes |
| --- | --- | --- | --- |
| 1 Automated check (Windows) or manual pre-check | Before you start | | |
| 2 Driver and channel discovery | 1 | | |
| 3 Inputs and routing | 2.1-2.3 | | |
| 4 Broadcast path: FOH/Broadcast isolation, A/V delay, limiter, true peak | 2.4-2.11 | | |
| 5 Real plugins (in process and crash-safe) | 3.6 | | |
| 5b Instruments and MIDI latency | 3b | | |
| 6 Ten-minute stability at show buffer, 128 and 512 | 3.1-3.5 | | |
| 5c Native instruments (Phase 9) | 11 | | |
| 5d Audio device and output assignment (Phase 10): counts, recording / playback only, mono, Main No output, internal AUX / Broadcast, conflict messages, ASIO, hot-plug | 1b, 12 | | |
| 7 Evidence saved | 4 | | |

Plugins left bypassed or moved to separate-process hosting:

Defects found (one line each, with the step, so they can be fixed on the frozen branch):

Decision: ☐ Qualified for this computer and build   ☐ Not qualified

Engineer signature: ____________________   Operator signature: ____________________
