# Phase 4A evidence: source `8b9e49c49bbe8de178815d1e2b8045c1543dfcbf`

Local Windows build on the show PC with `tools/build-windows.ps1` (CI flags, MSVC 19.44), 2026-12-15. Synthetic devices
and test plug-ins only: no audio interface, no licensed plug-in, no physical check. Executable SHA-256
`EDB19214C6D52781F8BD05DFB2C275EA884821DD995BB55842E64C78600F721A` ([manifest](build-manifest-8b9e49c.md)). Installer
not built (no Inno Setup on this PC). Hosted CI has not run for this SHA.

| Check | Result |
| --- | --- |
| CTest `pulse_dsp_tests` | Passed |
| `--test-asio` | Passed |
| `--test-stems` | 162 of 163 groups pass. The only failure is `testUnifiedMixer` (TEST-ISO-01, this PC's saved Inspector preference), which also fails at `1f423ad` (146/147). Logs: [8b9e49c](logs/8b9e49c-test-stems.txt), [1f423ad](logs/1f423ad-test-stems.txt) |
| `--test-phase4a` | 16 of 16 groups pass ([log with measurements](logs/8b9e49c-test-phase4a.txt)) |
| Intermittent | Four full runs of the near-final build each had one timing failure: `testMidiRecording` once and `testSandboxProject` once (CI-FLAKE-P4A). Each group passed 5 of 5 isolated runs, on this build and on `1f423ad`. |
| 28 Main channels → 28 tracks | Reproduced (`testP4AMainToArrangement`) |
| Track counts 2, 8, 16, 32, 48, 64, 128 | All linked, lanes = tracks, 0 audio-thread allocations; sync 0.6 ms to 20.7 ms (`testP4AScale`) |
| Screenshots | `--capture-phase4a`: Mixer and Arrangement at 800×600, 1366×768, 1920×1080 (this folder) |
| Benchmarks | [bench](bench): `1f423ad-*` is the baseline, `8b9e49c-*` is Phase 4A; 30 s, 256 samples, 48 kHz |
