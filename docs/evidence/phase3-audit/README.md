# Phase 3 independent audit evidence

Report: [../../PHASE3_INDEPENDENT_AUDIT.md](../../PHASE3_INDEPENDENT_AUDIT.md). All simulated (Linux VM, virtual devices, xvfb).

- `repro-p3a-01-on-dc3f2a7.log`: the collision reproduced on the audited commit (audit-only repro, not committed).
- `native-tests-dc3f2a7.log` 138/138 · `native-tests-03d7ae8.log` 144/144 · `native-tests-1715407.log` 146/146 · `native-tests-913f9af.log` **147/147** · `p3a-tests-96b00f0.log` early P3A run.
- `benchmark.md` and `bench/`: A/B benchmarks, raw JSON.
- `screenshots/`: `--capture-phase3-audit` at 1360 and the detached Settings window at 760×480, 1100×720, 1400×900.

## CI

GitHub Actions `build.yml` on `audit/phase3-independent`: run 49436486666 at `1715407` green (Windows, macOS, Ubuntu).
Run 49440463911 at `913f9af`: green on all 3, 147/147 each. Run 49440450567 (push, same SHA): Windows and macOS green, Ubuntu 146/147 (`testControlRoom` recording-length flake, see report).
