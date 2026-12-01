# Project handoff

Pulse Studio is a native C++17 JUCE DAW. Continue on `corrective-audit`. The original audited starting point on `feature/exact-ui-broadcast-console` was `0d28fb1806ed113b2662c7edf62a19c69cf7f90d`. The default branch contains the initial repository files.

## Current priorities

1. Build and run the corrective changes from their exact source SHA.
2. Complete source and native interaction checks for the approved workspace and control inventory.
3. Validate real-device broadcast routing, signal isolation, plugin stability, and performance.

Use GitHub Actions for exact-source Windows, macOS and Ubuntu builds and native tests. The current environment lacks the Windows C++ toolchain. The installed 0.28.0 binary has a different capture shape and no established source SHA. See [development status](DEVELOPMENT_STATUS.md) for actual results and [the roadmap](ROADMAP.md) for acceptance criteria.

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

CI records its source SHA, workflow run and attempt, runner platform, and CTest XML. The Windows installer artifact carries a manifest with the verified executable and installer SHA-256 hashes. Preserve the artifact, manifest, native-test log and platform results together. For tagged releases require the tag to point to the verified source SHA and compare the distributed installer against the recorded hash. Add signing and hardware evidence before approval.

- [Approved HTML reference](../design/Pulse_Studio_UI_Broadcast_Console.html)
- [Approved Arrangement frame](https://www.figma.com/design/iv9yuqKYCgO6PBKiqD4iVv?node-id=2-2)
- [Issue and feature register](KNOWN_ISSUES.md)
- [Hardware acceptance](HARDWARE_ACCEPTANCE.md)
