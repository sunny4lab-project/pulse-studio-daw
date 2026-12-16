# Phase 4A integration of the independent audit (2026-12-16)

`phase4-recording-arrangement-integration` was fast-forwarded from `ced7e3c` to the audit checkpoint
`16e6f9185b6d83f9c6bdc81c0b6ce9a055c000e4`. Its ancestry is linear (`ced7e3c` is an ancestor), and no local work was
lost: the worktree was clean and every earlier commit is contained. Codex's worktree (`audit/phase4a-independent`) was
only read, never modified. Nothing was merged into main, and no release was published.

## Corrective commits verified

| Commit | Content | Review |
| --- | --- | --- |
| `c461371` | Channel racks kept through delete, undo, redo and duplicate (`addChannels` / `removeChannel` take or hand back a prepared rack; `PluginProject::cloneChannel`); stable Broadcast counterpart identity; MIDI hold coverage; Windows evidence | Rack ownership moves only on the message thread, and publication goes through `runAtBlockBoundary`. Hardware inserts need their ports confirmed again. Restored channels stay disarmed. |
| `94d562f` | `LinkedReadAhead`: a preallocated stereo-lane ring on the existing disk thread, so the callback never takes the file-render lock. A linked lane with no live input is used directly. Short MIDI taps are kept during holds. Sandbox pending parameter edits are serialised. | The ring is single-producer and single-consumer, with a seek request flag and no wait in the callback. A miss clears the block and holds position. Unlinked, stem and loop paths are unchanged. |
| `16e6f91` | Audit report, sanitised evidence, and partial CI marker collection (`[skip ci]`) | Documentation and workflow only. Build inputs are identical to `94d562f` (`git diff 94d562f 16e6f91 -- Source CMakeLists.txt cmake tools packaging` is empty). |

## Clean Windows build

Built by `tools/build-windows.ps1` in a fresh build tree (JUCE 8.0.11, MSVC 19.44, VS 2022 x64 Release, static
runtime, CI flags). `--build-info` reports source `16e6f91…`, branch `phase4-recording-arrangement-integration` and
`source_modified: false`.

| Check | Result |
| --- | --- |
| CTest `pulse_dsp_tests` | Passed |
| `--test-asio` | Passed |
| `--test-stems` | **166 / 166** ([log](evidence/phase4a-integration/test-stems.txt)) |
| `--test-phase4a` | **19 / 19** ([log](evidence/phase4a-integration/test-phase4a.txt)) |
| Executable SHA-256 | `B18896DF520B9209D23FC444B4821EEFD99687745A39857FDD761F31D2B0E9B6` ([manifest](evidence/phase4a-integration/build-manifest.md)) |
| Installer | Not built here (no Inno Setup on this PC) |
| Hosted CI | Not run (no paid compute; last commit is `[skip ci]`) |

The executable hash differs from Codex's `94d562f` binary (`83A54B11…2A61`), as expected. Each binary embeds its
own source SHA and build date. Codex's recorded executable and installer hashes were re-read from its output folder
and match its report.

## Native interfaces

`--capture-phase4a` produced the Mixer and Arrangement at 800×600, 1366×768 and 1920×1080
([evidence/phase4a-integration](evidence/phase4a-integration)). The shared track identities, the arm control on
linked tracks only, the "Arrangement only" track, the compact strips and the Master layout all match the Phase 4A
captures. Device-free previews now ignore the saved Inspector preference (TEST-ISO-01 closed by the audit). I made no
UI change.

## Six historical patch differences

`tools/git-sync-check.ps1` lists six remote commits that are not in HEAD by id:

- `0d5d410`, `fee567e` (Phase 9 native instruments);
- `d0bd503` (UI responsiveness probe);
- `3b2d15e`, `76735e3`, `92ccd5c` (universal routing).

I compared each one with its same-subject commit in HEAD (`1b6e062`, `22b715e`, `6009854`, `8007725`, `0695126`,
`cc6f29e`):

- **Same content in every case.** The added and removed lines are identical, with the same file count and the same
  insertions and deletions.
- **What differs.** Only the unchanged context inside very long single-line statements in `Main.cpp`, which comes
  from rebasing onto a different parent, plus one trailing blank line in `92ccd5c`.
- **Result.** All six are already integrated, so none was merged.

## Still open

- PH2-01 callback qualification
- 128-channel playback deadline misses
- low-buffer sandbox helper performance
- the macOS native regression timeout
- licensed third-party plug-ins
- the physical ASIO round trip
- installer install, upgrade and uninstall
- production signing

Phase 4B is planned in [PHASE4B_PLAN.md](PHASE4B_PLAN.md) and has not been implemented.
