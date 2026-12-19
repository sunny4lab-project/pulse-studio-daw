# Project handoff

**2026-12-17 — Owner-approved UI design lock:** [Mandatory native implementation contract and exact approved image files](../design/approved-ui/README.md). Branch `phase4a-approved-ui` begins at `36999dc` (source `951eb99`). Design assets and checklist only; no new native implementation, build, tests, CI or hardware acceptance. Claude Local implements and builds; Codex Local independently audits. Phase 4B remains on hold. PH2-01 remains open.

**2026-12-17** Phase 4A.1 follow-up at `951eb99` on `phase4a-ui-refinement`: the compact Main Master no longer shows LUFS, true peak or output text (expanded view only), master column 170 to 136 px, navigation starts collapsed. Clean build 167/167 native, 19/19 Phase 4A, CTest, ASIO; exe `6766CAEE...E99C`. No engine change; awaiting owner approval. [Report](PHASE4A1_MIXER_REFINEMENT.md)

**2026-12-17** [Phase 4A.1 Main Mixer visual correction](PHASE4A1_MIXER_REFINEMENT.md) on local branch `phase4a-ui-refinement` at `42a9e6e`, from `16e6f91`. Fader scale legibility, Mixer toolbar wrap at small sizes and high scaling, width buttons scoped to the Mixer, Design C bus alignment, new `testUiCorrection` group. Clean Windows build: 167/167 native, 19/19 Phase 4A, CTest, ASIO. Strip A stays the default until the owner chooses strip A or Design C. Broadcast Mixer and audio architecture unchanged; no hosted CI. Phase 4B stays paused (local commit `6f7395c` on `phase4b-multitrack-recording-transport`, unbuilt).

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

## Current state (keep this table current at every checkpoint)

Workflow, agent coordination and build identification rules: [GIT_WORKFLOW.md](GIT_WORKFLOW.md).
Run `tools\git-sync-check.ps1` before starting and `tools\build-windows.ps1` after each checkpoint.

| Item | State (2026-12-18) |
| --- | --- |
| Current development branch | `claude/project-thread-gvv20s`: the [Pulse Design Bridge](DESIGN_BRIDGE.md) Main Mixer under the owner's design freeze (`cbd0919`), from `phase4a-approved-ui` `d2317e1` (the owner-approved native UI, [APPROVED_UI_IMPLEMENTATION.md](APPROVED_UI_IMPLEMENTATION.md)). Neither is merged into main. |
| Latest verified commit | Windows `18df7105f533b43801791dd5c7d1576ccd1cc661` (design bridge Main Mixer checkpoint, local build: Claude Local). Independent verification by Codex Local is pending for it and for `fa7dfb1`. |
| Completed work | Phases 1-3 corrective work and audits, PH2-01 requalification (`97d0918`), universal routing, build identification (`--build-info`, test-log header, installer and CI manifest, `tools/build-windows.ps1`) and the sync check (`tools/git-sync-check.ps1`).; Phase 4A unified tracks (software, simulated evidence). |
| Outstanding defects | PH2-01, macOS timeout, licensed effect recall, P12-PLUG-1, and physical checks. See [issue register](KNOWN_ISSUES.md). |
| Next development task | Codex Local verifies the design bridge checkpoint (`tools/design-bridge/generate.py --check`, build, `--test-stems` with the bridge on and `--design-bridge off`, `compare.py` against `design/figma/frames/main-mixer-graphite.png`; see [the evidence](evidence/design-bridge/README.md)). The owner approves the Main Mixer visually (`docs/evidence/design-bridge/compare-*/bridge-side.png`). Only after acceptance: the remaining pages through the bridge. Phase 4B stays paused. |
| Local compilation status | MSVC 19.44 Release x64 at `18df710` (version 0.29.0-rc2): ctest and ASIO passed; native 168/168 with the bridge on (build script run) and 168/168 with `--design-bridge off`; approved UI and UI correction passed. Exe `CC6298A873746F96ABE3DB1210D8B17340B1AA4A40E6B8A2AE4394128FA008A2`, `Documents\PulseStudio-builds\18df7105f5\dist`. No installer. Earlier: `fa7dfb1` exe `F5588BB5...4FBA`. |
| Hardware acceptance status | Not passed. Phase 1, 2 and 3 physical procedures ([HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §13-§17) and the Phase 12 GUI steps remain pending; no hardware evidence was recorded for this checkpoint. |

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — Use the retained revision for show-computer trials. Keep Phase 4 on hold. The two experimental revisions in the timing report are superseded.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

[Independent Phase 2 audit](PHASE2_INDEPENDENT_AUDIT.md) · `audit/phase2-independent` at `119d46b`. **Software NO-GO for unrestricted use.** The original Phase 2 report and CI describe the earlier checkpoint. PH2-01, show hardware, cross-platform requalification and the missing owner register remain open. Preserve both rollback branches and hold Phase 3.


Pulse Studio is a native C++17 JUCE DAW. Continue on `release-candidate`, the consolidated branch that integrates `corrective-audit` → `lean-ui-perf` (PR #2) → `backend-foundations` (PR #3) → `plugin-automation-isolation` (PR #4) → `show-readiness` (PR #5) → `online-update` (PR #6, merged 2026-12-08) → `rc2` (release candidate 2, merged 2026-12-08). PR #1 (`feature/pulse-studio-v0.2-alpha` → `main`) is the older v0.2 alpha line and is not part of this integration. Development branches are kept until the integration is verified. The original audited starting point was `0d28fb1806ed113b2662c7edf62a19c69cf7f90d`.

**Release-candidate freeze (from 2026-12-08).** `release-candidate` holds 0.29.0-rc2. Only fixes for defects found in hardware or operator acceptance, signing and release documentation go in; no new features. The current checkpoint, CI run and installer hashes are in [development status](DEVELOPMENT_STATUS.md), section *Release candidate 0.29.0 rc2*. rc1 (`198fd41`, run 48011772762) and 0.28.0 are the rollback packages.

**Phase 10 (2026-12-11).** All nine development phases, the audio channel-count correction and the Phase 10 output-assignment fixes are consolidated on `phase10-integration`, qualified at `fa2dbcb` (CI run 48815778224, 109/109 native on Windows, macOS and Ubuntu). See [PHASE10_INTEGRATION.md](PHASE10_INTEGRATION.md). It is a development candidate: not merged into `development`, `release-candidate` or `main`, not signed, not published. Feature freeze: only reproducible defects are corrected. Next gate is the physical acceptance in [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) (§12 for the audio device checks).

**Phase 1 corrective (2026-12-13).** Owner programme "Professional Corrective Development". Phase 1 (Core Audio Architecture: independent Main and Broadcast mixers, Broadcast Master with its own output, no LIVE / feed switch / arming, unmuted defaults) is on branch `phase1-corrective-independent-mixers`, based on `phase12-unified-strips` `2ad75fb`. See [PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md) and [FEEDBACK_TRACEABILITY.md](FEEDBACK_TRACEABILITY.md). Waiting for independent review; **do not start Phase 2 until it is approved.** Not merged, not released.

**Phase 1 independent audit (2026-12-13).** Branch `phase1-audit` from `89f7475`. Decision: 89f7475 NO-GO (P1-AUD-01 reproduced the WING symptom: Broadcast silent after a channel is added and then patched); `phase1-audit` fixes P1-AUD-01..03 and, in `78b769f` (2026-12-14), P1-AUD-06 (structural edits never overlap the audio callback; refused with a message if the driver hangs > 2 s), and is ready for physical acceptance ([PHASE1_HARDWARE_PROCEDURE.md](PHASE1_HARDWARE_PROCEDURE.md); HARDWARE_ACCEPTANCE.md §13 including items 10-13). Legacy AUX 1 migration kept as implemented (owner decision 2026-12-13, P1-AUD-04). See [PHASE1_AUDIT.md](PHASE1_AUDIT.md).

**Phase 2 ultra-low-latency FOH and IEM (2026-12-14).** Branch `phase2-ultra-low-latency` from `phase1-audit` `4936992` (kept unchanged as the rollback checkpoint). Main adds 0 samples on its clean path at 16-512 sample buffers; optional musician monitor mixes (up to 8, 0 samples added, never wait for Main or Broadcast compensation); plug-in latency inventory and insert warning; measured round trip; per-figure latency report; 16/32 buffers; bounded callback gate wait; deadline-miss classification. All evidence simulated. See [PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md) and [PHASE2_HARDWARE_PROCEDURE.md](PHASE2_HARDWARE_PROCEDURE.md) (HARDWARE_ACCEPTANCE §14). Not merged, not released; Phase 1 physical acceptance is still open, and Phase 3 waits for Phase 2 review.

**Phase 3 universal routing and centralized Settings (2026-12-14).** Branch `phase3-universal-routing-settings` from `audit/phase2-independent` `11ad502` (kept unchanged). One Settings button with 13 searchable categories built on the existing pages; Input / Output Configuration (offered Mono channels and Stereo pairs, names, Main and Broadcast Master outputs); one Mono / Stereo Source list on strips, tracks, Broadcast and the input patch with custom pairs under Advanced; simple bus view. 138/138 native groups on Linux; simulated only. Report: [PHASE3_ROUTING_SETTINGS.md](PHASE3_ROUTING_SETTINGS.md). Phase 1 and 2 physical acceptance and the Phase 2 latency limitations stay open; the recording and Arrangement phase waits for Phase 3 review.

## Current priorities

The authoritative list of open work is [OUTSTANDING.md](OUTSTANDING.md).

1. Keep CI green on Windows, macOS and Ubuntu at the exact SHA being shipped.
2. Supervised hardware, real-plugin and instrument acceptance on the show PC with any compatible interface ([HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md); reference devices optional).
3. Signing when credentials are available. Do not tag or publish a production release without the owner's separate approval.

Preserve the approved Option C navigation, independent Broadcast processing, project compatibility (format 16 loads every earlier format; files saved in format 16 do not open in rc1 or 0.28.0) and universal audio-interface support. Native tests: `"Pulse Studio" --test-stems` (filter with `PULSE_TEST_ONLY=group1,group2`), CTest `pulse_dsp_tests`, `--benchmark [--gate]`. See [development status](DEVELOPMENT_STATUS.md) for run IDs and [the roadmap](ROADMAP.md) for order.

## Feature classifications

| Classification | Evidence needed |
| --- | --- |
| Implemented and verified | The implementation exists and passed a relevant test on the identified source revision. |
| Implemented but unverified | The implementation exists and exact-revision verification is pending. |
| Partially implemented | Some required behavior exists and the missing cases are recorded. |
| Broken | An expected behavior has a recorded failure with reproduction steps or direct source evidence. |
| Not implemented | The required behavior has no implementation in the inspected scope. |
| Requires physical hardware testing | The claim depends on a real audio interface, driver, external return, or hardware timing. |

## Release evidence

Every executable embeds the commit it was built from, its build date and version (`--build-info`, the first line of the native test log, Settings, the installer's `BUILD_INFO.json`); see [GIT_WORKFLOW.md](GIT_WORKFLOW.md). CI fails when the embedded SHA differs from the checkout. CI records its source SHA, workflow run and attempt, runner platform, build date, regression test counts and CTest XML. The Windows installer artifact carries a manifest with the verified executable and installer SHA-256 hashes. Preserve the artifact, manifest, native-test log and platform results together. For tagged releases require the tag to point to the verified source SHA and compare the distributed installer against the recorded hash. Add signing and hardware evidence before approval.

- [Approved HTML reference](../design/Pulse_Studio_UI_Broadcast_Console.html)
- [Approved Arrangement frame](https://www.figma.com/design/iv9yuqKYCgO6PBKiqD4iVv?node-id=2-2)
- [Issue and feature register](KNOWN_ISSUES.md)
- [Outstanding checklist](OUTSTANDING.md)
- [Release candidate notes](RELEASE_CANDIDATE.md)
- [Hardware acceptance](HARDWARE_ACCEPTANCE.md)
