# Phase 4A.1: Main Mixer visual correction

Branch `phase4a-ui-refinement`, from the independently audited checkpoint `16e6f9185b6d83f9c6bdc81c0b6ce9a055c000e4`. The code checkpoint is `42a9e6e`.

Scope is the Main Mixer only (owner brief, 2026-12-17). The Broadcast Mixer, the audio architecture and Phase 4B are untouched. Nothing was merged into main, and hosted CI was not run.

## Strip A or Design C: owner decision pending

The source defaults to strip A (`stripStyle=1`, PH12-07 "A Console"). Earlier owner feedback approved Design C (PH12-07 "C Rail", `stripStyle=3`). The default is not changed on this branch. The owner chooses from the native comparisons; switching is a one-line change (`int stripStyle=...` in `Main.cpp`).

The two designs differ only in the strip header:

| | Strip A (current default) | Design C |
| --- | --- | --- |
| Colour identification | Colour bar across the top of the strip | Colour edge down the left of the name |
| Source chip | HW / INST / INT / VIRT, plus a mono / stereo chip (MO / ST) | One A (audio) / I (instrument) chip; mono / stereo is in the tooltip and the Inspector |
| Name | Centred | Left-aligned beside the colour edge |
| Everything below the header | Same: insert block, pan, fader, stereo meter, M / S / R, width modes | Same |

Both designs use the Right drawer layout, the fixed two-row insert block and the same fader travel on channel and bus strips.

## Corrections

| Area | Before (`16e6f91`) | After (`42a9e6e`) |
| --- | --- | --- |
| Fader scale | The monospaced face drew a slashed zero, so 0 / 20 / 30 / 40 read as 9 / 28 / 38 / 48 (strip A and C) | Proportional UI font; labels read 0, 6, 12, 20, 30, 40, inf |
| Mixer toolbar | At 864 x 648 (125 and 150 %) Inputs, Buses, All, + Channel, AI Mix and Inserts shrank to 1-3 px and disappeared | The bank and channel buttons wrap onto a second toolbar row. Every button keeps at least 30 x 16 px and whole labels |
| Width buttons | Compact / Standard / Expanded stayed visible on other pages after leaving the Mixer | Shown on the Mixer only |
| Design C bus strips | Bus faders sat 16-30 px lower than the channel faders in the same bank. Bus strips kept the older layout, and after a style switch kept a collapsed insert block | Bus strips use the unified channel geometry; every output strip is laid out again after a style switch. Fader top and travel match the channel strips |

Engine bindings are unchanged: no handler, slider attachment or engine call was modified. The toolbar test drives the bank, width and Inspector buttons through their handlers and checks the resulting state.

## Verification

| Check | Result |
| --- | --- |
| `testUiCorrection` (new, group 167) | Passed. Mixer page at 864 x 648, 1280 x 720, 1366 x 768, 1920 x 1080 and 2560 x 1440, each at 100, 125 and 150 % scaling, in the Inputs, Buses and All banks. It found 0 overlapping, clipped, collapsed or unreachable controls and no truncated toolbar labels. The test also checks the toolbar handlers, and that the last strip of 28, 48 and 64 channels scrolls into view in all three widths with the Main Stereo Master pinned |
| Display scaling | Simulated in-process: logical window as for a maximized window, rendered at the scale factor. The Windows display setting was not changed on this PC |

Results for the `42a9e6e` clean build:

| Check | `42a9e6e` (MSVC 19.44, `tools/build-windows.ps1`) |
| --- | --- |
| CTest | Passed |
| `--test-asio` | Passed |
| `--test-stems` | 167 / 167 passed: the 166 existing groups and `testUiCorrection` |
| `--test-phase4a` | 19 / 19 passed |
| Executable SHA-256 | `EBA2D83BC559CEF407434C921347489E7DCA8EFC0407415FEF999674C50CDE04` (unsigned, local build, no installer: Inno Setup is not installed on this PC) |

## Performance compared with the audited baseline

The `--audit-ui --callback` run times a synthetic 32-channel engine callback for 10 s with the UI idle, then for 10 s while full-window renders run at 150 %. The baseline is the `16e6f91` source with only the audit tool added.

Same audit workload (Mixer and every page at 1366 x 768 and 1920 x 1080, 100 and 150 %), run one after the other on the same PC:

| Measure | Baseline `16e6f91` | This branch `42a9e6e` |
| --- | --- | --- |
| Callback p99, 64 frames, UI idle / rendering | 0.076 / 0.072 ms | 0.080 / 0.070 ms |
| Callback p99, 128 frames, idle / rendering | 0.111 / 0.085 ms | 0.111 / 0.083 ms |
| Callback p99, 256 frames, idle / rendering | 0.221 / 0.143 ms | 0.189 / 0.130 ms |
| Worst callback, any block size | 0.450 ms | 0.447 ms |
| Deadline misses | 0 | 0 |
| Full-window renders at 150 % in 10 s (UI responsiveness) | 477 / 510 / 521 (about 20 ms each) | 519 / 513 / 509 (about 19.6 ms each) |
| Peak working set of the audit process | 269.1 MB | 269.3 MB |
| Process CPU time for the whole run | 32.9 s | 33.7 s |

The differences are within run-to-run noise: the changes affect layout and one font, not the meter or repaint paths. The callback is synthetic (no audio device), so it measures interference from UI work, not driver latency. Physical ASIO latency remains a hardware check.

## Comparison images

Evidence folder `docs/evidence/phase4a1-mixer/`. Each sheet shows strip A and Design C, before (`16e6f91`) and after (`42a9e6e`): at 1920 x 1080 and 1366 x 768, with 28, 48 and 64 channels, in the Compact, Standard and Expanded widths, scrolled to the start and the end, and in Standard with the Inspector open.

## Outstanding visual discrepancies

| Item | State |
| --- | --- |
| Default strip design | Waiting for the owner's choice between strip A and Design C |
| Header at 1000-1400 px | The timecode and BAR.BEAT read "00:00:00.0..." and "BAR.BEA...", and the output meter value is cut. The header is outside this Mixer brief. A tested fix exists on the local branch `phase4a1-ui-correction` (`bd59254`, not pushed) and was not carried over |
| Long channel names and routes | "Pastor Handheld Mic", "Grand Piano → Other" end in an ellipsis in Compact; full text in the tooltip and the Inspector. Accepted as inherent to the strip width |
| Main Stereo Master width | The pinned master is wider than a strip, mainly for its meter and loudness readouts. Kept as approved (PH12 Right drawer) |
| Channel meter scale | The stereo meter beside each fader has no scale of its own; the scale beside the fader is the fader's dB. As approved |
| Inspector | Collapsible (toolbar button and edge), resizable by dragging its edge between 260 and 460 px. No discrepancy found |
| Timeline Mixer | Uses the older strip look; outside this brief |
