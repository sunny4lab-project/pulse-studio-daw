# Development roadmap

What is still open is listed once, in [OUTSTANDING.md](OUTSTANDING.md). This page orders the work.

**Current priorities.** The software requirements for the show are implemented and verified with synthetic signals and plugins on Windows, macOS and Ubuntu CI. The remaining gates are physical: the show's own audio hardware, licensed plugins, real instruments and an operator trial. Keep real-plugin and physical-device evidence separate from CI evidence.

1. **P0 · Qualify the release candidate.** Build the consolidated `release-candidate` branch on hosted Windows, macOS and Ubuntu from one SHA; record CTest, native groups, captures and the installer, package and payload hashes in [development status](DEVELOPMENT_STATUS.md).
2. **P0 · Hardware acceptance on the show PC.** Run `tools/showpc-check.ps1`, then follow [HARDWARE_ACCEPTANCE.md](HARDWARE_ACCEPTANCE.md) on whatever interface(s) the show uses (any manufacturer and driver; WING, Dante and Focusrite are optional references): isolation of FOH and Broadcast outputs including Broadcast 2/3, recording from physical inputs, A/V delay, limiter and true peak, sustained CPU/RAM with `--benchmark --gate`.
3. **P0 · Real plugins and instruments.** Load the licensed plugin chains in process and in a separate process; check state recall, parameter automation, a forced crash, and the live instrument with a keyboard (notes, sustain, pitch bend).
4. **P1 · Signing.** Windows Authenticode and macOS Developer ID/notarization once the owner supplies credentials. No production release before this and items 2–3.
5. **P2 · Remaining incomplete software items** from the checklist (other Figma frames, Broadcast automation for pan/buses/master, tempo changes in quantized timing, more than one live instrument), each verified alongside existing routing, project recall and platform support before closing it.
