# Corrective issue and feature register

The table records the current review. Grouped rows cover inspected entry points. Individual control runtime coverage is incomplete.

| ID | Priority | Scope | Classification | Evidence and remaining check |
| --- | --- | --- | --- | --- |
| CI-01 | P0 | Exact revision builds and tests | Broken | Local Windows configuration fails without MSVC. Run Windows, macOS and Linux builds in CI and retain their results. |
| CI-02 | P0 | Capture coverage and release provenance | Implemented but unverified | CI now requires 1700 px captures, records the exact checkout and attempt, and hashes Windows payloads. Execute hosted jobs to validate. |
| PKG-01 | P0 | Windows x64 installer | Implemented but unverified | Inno Setup config includes the executable and shortcuts. New hosted smoke check compares installed payload and tests uninstall. Upgrade, signature and minimum supported OS remain open. |
| UI-01 | P1 | Navigation, transport and shell | Implemented but unverified | Native workspace enum and button callbacks exist. Runtime dispatch, keyboard navigation, focus, compact and hidden layouts still need per-control checks. |
| UI-02 | P1 | Arrangement clip selection, delete and mixer | Partially implemented | Delete target protection is in the corrective patch. Timeline-linked mixer strips and the reference device panel remain outstanding. Native regression and visual comparisons at matching sizes are pending. |
| UI-03 | P1 | Native visual parity | Partially implemented | Figma Arrangement frame includes a numbered rail, separate device panel, arrangement-linked mixer, dedicated master processing and spectrum. Installed 0.28.0 capture has a different shell and inspector. The branch adds rail and master changes in source. Obtain exact-revision native captures with equivalent session content. |
| MIX-01 | P1 | House faders, buses, mute, solo, pan and insert controls | Implemented but unverified | Native callbacks and engine state exist. Exercise each control, insert bypass, rack selection, master pinning and recall on the branch. |
| BC-01 | P0 | Broadcast inventory and insert topology | Partially implemented | Tracks share the house channel inventory. Source has independent per-channel input overrides and ten broadcast bus accumulators, with a dedicated broadcast master insert rack. Dedicated inventory and per-channel broadcast racks are outstanding. |
| BC-02 | P0 | Broadcast routing and outputs | Requires physical hardware testing | Source has independent broadcast input/pan/bus handling and AUX 1 output. Verify stereo pairs, house isolation, disconnected devices, arming, physical send/return and A/V timing. |
| BC-03 | P0 | Broadcast plugins and true peak | Requires physical hardware testing | Broadcast master rack accepts zero-reported-latency stereo effects. Verify plugin load, bypass, recall, actual output latency and external true-peak measurements. |
| PERF-01 | P0 | Callback latency, sustained CPU/RAM and leaks | Requires physical hardware testing | Engine reports deadline and device metrics. No controlled sustained-load or process-memory measurements are recorded. Run the existing hardware protocol and add repeatable synthetic measurements with an exact-SHA baseline. |
| PLUG-01 | P1 | Plugin discovery and scanning | Implemented but unverified | Helper-process regression passed for the installed binary. Test current code with real plugin discovery, crash, timeout, cancellation and cleanup. |
| MIDI-01 | P1 | Native MIDI and external instruments | Partially implemented | Source has basic note/envelope editing and offline external instrument bounce. Live third-party instruments and transport-locked overdubs remain outstanding. |
| REC-01 | P1 | Recording, setlist, scenes and project storage | Partially implemented | Existing code covers recording, cue editing, scene recall and project data. Real capture and full round-trip tests are pending. Quantized transitions and full scene persistence remain open in the handoff. |
| DSP-01 | P1 | DSP unit and native regression suite | Implemented but unverified | CMake and native entry points exist. The legacy installed app passed 12 groups. The corrective revision still needs its own results. |
| UI-04 | P2 | Master spectrum analyzer | Not implemented | Reference spectrum remains outstanding in the native overhaul notes. |
