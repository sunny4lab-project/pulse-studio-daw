# Pulse Studio DAW repository instructions

- Start with [the handoff](docs/PROJECT_HANDOFF.md), [development status](docs/DEVELOPMENT_STATUS.md), and [issue register](docs/KNOWN_ISSUES.md).
- Keep development in corrective mode until critical issues are resolved and documented. Preserve existing native workflows, supported platform paths, project compatibility, and the approved [UI contract](design/UI_PARITY.md).
- Verify each control from its event handler to engine state and visible feedback. Exercise state guards, keyboard and menu alternatives, and cancellation. Preserve safe device arming and realtime callback constraints.
- Use the feature classifications in the handoff. Attach evidence to the source SHA and record blocked, failed, and hardware-dependent checks explicitly.
- Before distribution, verify the exact source revision, CI test evidence, platform coverage, and installer hash. Record actual hardware evidence separately using the hardware checklist.
- Keep the issue register, development status, roadmap, changelog, and hardware checklist current. Obtain authorization before modifying production deployments or databases.
