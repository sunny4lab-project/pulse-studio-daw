# Git synchronization and build identification workflow

Owner rule set from 2026-12-15. It applies to every agent (Claude, Codex) and every
working copy of `https://github.com/sunny4lab-project/pulse-studio-daw`.
GitHub is the shared source of truth; a local working tree is never the only copy of verified work.

## Standing rules

- Never delete branches, tags or checkpoints, locally or on GitHub. Never force-push a shared branch.
- No merge to `main`, no tag, no release and no paid compute without the owner's separate approval.
- Claude and Codex never modify the same working tree at the same time. Each task gets its own
  `git worktree` (or clone) and its own branch; a dedicated corrective branch is used when a fix must
  be prepared while another agent owns the development branch.
- Before changing a branch that another agent is working on, coordinate with that agent and
  integrate through a merge or cherry-pick on your own branch; never check out, reset or commit in
  their worktree. `tools/git-sync-check.ps1` lists every worktree and whether it has uncommitted edits.
- The audited checkpoint must stay an ancestor of the active development branch. Current checkpoint:
  `1f423ad660261cefef0e0d26ae54ba57c79b959e` (`audit/phase3-independent`, PH2-01 paired results;
  contains the previously tested source `97d0918`).

## Before beginning any development task

1. Fetch and compare: `powershell -ExecutionPolicy Bypass -File tools\git-sync-check.ps1`
   (read-only: fetches every branch and tag, reports ahead/behind, uncommitted files, worktrees,
   checkpoint ancestry and remote commits missing from HEAD, with their authors).
2. Check the missing commits for Codex or owner corrections. Commits that exist in HEAD under another id
   (rebased or cherry-picked with the same subject) are reported as already integrated.
3. Integrate approved corrections (merge or cherry-pick, resolving conflicts without removing
   functionality) before modifying any file they touch.
4. Confirm the branch contains the latest accepted architecture: the checkpoint check passes and the
   handoff's "Latest verified commit" is an ancestor of HEAD.

## After completing each development checkpoint

1. Commit, then compile locally on Windows from the clean commit:
   `powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1 [-JuceSource <JUCE 8.0.11>] [-Installer]`
   It builds with the CI flags, runs CTest, `--test-asio` and `--test-stems`, and writes
   `build-manifest.json` / `build-manifest.md` next to the executable (outside the repository).
2. Record the exact source commit, test results and hashes in
   [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md) and the current-state table in
   [PROJECT_HANDOFF.md](PROJECT_HANDOFF.md); keep the issue register, roadmap, changelog and hardware
   checklist current. Failed, blocked and hardware-dependent checks are recorded as such.
3. Push the verified commit to the task's branch on GitHub and record the CI run for that SHA.
   GitHub skips the whole push when its newest commit says `[skip ci]`, so never end a push that
   changes code with a `[skip ci]` commit.

## Build identification

Every build names the commit it came from. `cmake/PulseBuildInfo.cmake` regenerates
`PulseBuildInfo.cpp` before every build, so a rebuild never keeps a stale revision.

| Where | What it shows |
| --- | --- |
| `"Pulse Studio.exe" --build-info [file]` | JSON: version, `source_sha`, branch, `source_modified`, commit date, build date (UTC), platform, compiler. Default file `PulseStudio-build-info.json`. |
| `PulseStudio-native-tests.log` first line | `BUILD Pulse Studio <version>, source <sha>, built <date> sha <full sha> platform <os>` |
| Settings, About | `Installed: Pulse Studio <version> (source <short sha>)`, plus `modified` for a dirty build |
| Installer (`/DSourceSha`, `/DBuildInfo`) | Setup file description and Programs and Features comments name the SHA; `{app}\docs\BUILD_INFO.json` |
| CI `build.json` (all platforms) | `source_sha`, `embedded_source_sha`, `build_date`, `product_version`, `compiler`, `regression_tests`, `executable_sha256`, `installer_sha256` / `package_sha256` |
| Local `build-manifest.json` | the same fields for a local Windows build, plus the machine name |

CI fails if the executable's embedded SHA differs from the checked-out commit, if it was built from a
modified tree, or if the installed `BUILD_INFO.json` or native test report names another revision.
A build with uncommitted tracked changes reports `source_modified: true` and must not be distributed.
