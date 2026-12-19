# Development roadmap

**2026-12-19 — Design Bridge** at `cbd0919`: Inter 3.19 is bundled, which closes the font question below. Next is unchanged: Codex Local verification and owner approval of the Main Mixer.

**2026-12-18 — Design Bridge design freeze** at `b272bde`. Next: Codex Local verification and owner approval of the Main Mixer; then the Broadcast strip (approved), and the remaining screens one at a time. Open question for the owner: whether to bundle Inter 3 (Figma's version) for exact letter spacing. Phase 4B stays paused.

**2026-12-18 — [Pulse Design Bridge](DESIGN_BRIDGE.md)** Main Mixer checkpoint at `18df710` ([evidence](evidence/design-bridge/README.md)). Next: Codex Local verifies it independently and the owner approves the Main Mixer visually. Only then: the Broadcast mixer, Arrangement, Plugin Manager, Settings and the remaining pages through the same bridge, one page at a time, each with the same comparison and performance evidence. Phase 4B stays paused.

**2026-12-18 — Approved UI Figma pass** at `fa7dfb1` ([the Figma pass](APPROVED_UI_IMPLEMENTATION.md#figma-pass-owner-brief-of-2026-12-18)). Next: the owner reviews the Figma side-by-sides (`evidence/approved-ui/compare-figma/`), Codex Local verifies independently, and an installer build needs Inno Setup on the build PC. Phase 4B stays on hold.

**2026-12-17 — Approved UI corrective pass** at `2d31fd1` ([the corrective pass](APPROVED_UI_IMPLEMENTATION.md#corrective-pass-owner-brief-after-review-of-428111c)). Next: the owner reviews the side-by-side screenshots, Codex Local verifies independently, then the owner decides on the documented differences. Phase 4B stays on hold.

**2026-12-17 — Approved native UI implemented** at `ba4f383` on `phase4a-approved-ui` ([record](APPROVED_UI_IMPLEMENTATION.md)). Next: Codex Local verifies it independently, then the owner gives visual acceptance and decides on the documented differences. After that comes the owner's merge decision. Phase 4B stays on hold until the owner resumes it.

**2026-12-17 — Owner-approved UI design lock:** [Mandatory native implementation contract and exact approved image files](../design/approved-ui/README.md). Branch `phase4a-approved-ui` begins at `36999dc` (source `951eb99`). Design assets and checklist only; no new native implementation, build, tests, CI or hardware acceptance. Claude Local implements and builds; Codex Local independently audits. Phase 4B remains on hold. PH2-01 remains open.

**2026-12-15** [Independent Phase 4A audit](PHASE4A_INDEPENDENT_AUDIT.md) at `94d562f` on `audit/phase4a-independent`. Windows Release passed 166/166 native groups, 19/19 focused groups, CTest and ASIO. Unsigned installer payload verified. PH2-01, macOS requalification and physical acceptance remain open. No production approval or Phase 4B.

[PH2-01 requalification at `97d0918`](PH2_01_REQUALIFICATION.md) — Phase 4 remains on hold. The next gate is a matched show-computer comparison with recorded callback and helper fallback counts.

**Phase 3 audit follow-up** — [Source, results and decision](PHASE3_AUDIT_FOLLOWUP.md) at `dbc218a`. All 147 native groups passed on Linux, Windows and macOS, including the original 138. Phase 4 remains on hold. PH2-01 and physical qualification remain open.

[Independent Phase 2 audit](PHASE2_INDEPENDENT_AUDIT.md) · `audit/phase2-independent` at `119d46b`. **Software NO-GO for unrestricted use.** The original Phase 2 report and CI describe the earlier checkpoint. PH2-01, show hardware, cross-platform requalification and the missing owner register remain open. Preserve both rollback branches and hold Phase 3.


What is still open is listed once, in [OUTSTANDING.md](OUTSTANDING.md). This page orders the work.

**Current priorities.** The software requirements for the show are implemented and verified with synthetic signals and plugins on Windows, macOS and Ubuntu CI. The remaining gates are physical: the show's own audio hardware, licensed plugins, real instruments and an operator trial. Keep real-plugin and physical-device evidence separate from CI evidence.

**Corrective programme (owner, 2026-12-13).** Phases run in order; each waits for independent review and approval.

- **Phase 1 · Core Audio Architecture** — implemented on `phase1-corrective-independent-mixers`, in review ([PHASE1_CORRECTIVE.md](PHASE1_CORRECTIVE.md)). Physical checks: [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §13. Independent audit: [PHASE1_AUDIT.md](PHASE1_AUDIT.md) (89f7475 NO-GO; `phase1-audit` ready for physical acceptance).
- **Phase 2 · Ultra-low-latency FOH and IEM** — implemented on `phase2-ultra-low-latency` (from `phase1-audit`), simulated evidence only, waiting for independent review ([PHASE2_ULTRA_LOW_LATENCY.md](PHASE2_ULTRA_LOW_LATENCY.md)). Physical checks: [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §14.
- **Phase 3 · Universal Audio Routing and Centralized Settings** — implemented on `phase3-universal-routing-settings` (from `audit/phase2-independent` 11ad502), simulated evidence only, waiting for review ([PHASE3_ROUTING_SETTINGS.md](PHASE3_ROUTING_SETTINGS.md)). Software development authorised by the owner while Phase 1 and 2 physical acceptance stay open. Physical checks: [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) §15.
- **Phase 3 independent corrective audit** — `audit/phase3-independent`, simulated evidence only, waiting for owner review ([PHASE3_INDEPENDENT_AUDIT.md](PHASE3_INDEPENDENT_AUDIT.md)); physical checks §16.
- **Workflow (owner, 2026-12-15)** — every task starts with `tools/git-sync-check.ps1` and every checkpoint ends with a local Windows build (`tools/build-windows.ps1`), recorded SHA and push ([GIT_WORKFLOW.md](GIT_WORKFLOW.md)). Build identification is on `claude/project-thread-l8qvjo`, to be merged into the Phase 4A branch after review.
- **Phase 4A · Unified Mixer and Arrangement tracks** — implemented on `phase4-recording-arrangement-integration`, simulated evidence only, waiting for independent review ([PHASE4A_TRACKS.md](PHASE4A_TRACKS.md)); physical checks §17.
- **Phase 4B · Recordings on their tracks** — not started; waits for the Phase 4A review.

1. **P0 · Qualify the release candidate.** Build the consolidated `release-candidate` branch on hosted Windows, macOS and Ubuntu from one SHA; record CTest, native groups, captures and the installer, package and payload hashes in [development status](DEVELOPMENT_STATUS.md).
2. **P0 · Hardware acceptance on the show PC.** Follow [SHOW_PC_RUNBOOK.md](SHOW_PC_RUNBOOK.md) (supervised; `tools/showpc-check.ps1` on Windows), then [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) on whatever interface(s) the show uses (any manufacturer and driver; WING, Dante and Focusrite are optional references): isolation of FOH and Broadcast outputs including Broadcast 2/3, recording from physical inputs, A/V delay, limiter and true peak, sustained CPU/RAM with `--benchmark --gate`.
3. **P0 · Real plugins and instruments.** Load the licensed plugin chains in process and in a separate process; check state recall, parameter automation, a forced crash, and the live instrument with a keyboard (notes, sustain, pitch bend).
4. **P1 · Signing.** Windows Authenticode and macOS Developer ID/notarization once the owner supplies credentials. No production release before this and items 2–3.
5. **Software scope is complete** (0.29.0-rc2): the Figma frames, Broadcast automation for pan, buses, master and tempo-relative lanes, tempo changes, the instrument rack, the AI Control Room and context menus are verified in CI. `release-candidate` is frozen; only acceptance fixes go in.
