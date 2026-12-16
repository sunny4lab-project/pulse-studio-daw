<#
.SYNOPSIS
  Start-of-task Git synchronization check for Pulse Studio (docs/GIT_WORKFLOW.md).

.DESCRIPTION
  Read-only. Fetches every branch and tag from GitHub, then reports:
    - this checkout's branch, commit, upstream ahead/behind and uncommitted files
    - every worktree of the clone, its branch and whether it has uncommitted edits
      (another agent may be working there: never edit, reset or check it out)
    - whether the audited checkpoint is an ancestor of HEAD
    - remote branches holding commits HEAD lacks, split into commits whose change
      is already in HEAD (patch-equivalent per git cherry) and
      commits that are genuinely missing (candidate corrections, e.g. from Codex)
  It never checks out, merges, resets, commits or pushes.

  Exit code: 0 nothing to integrate; 1 missing commits, behind upstream or
  uncommitted changes; 2 the audited checkpoint is not an ancestor of HEAD.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools\git-sync-check.ps1
  powershell -ExecutionPolicy Bypass -File tools\git-sync-check.ps1 -Report sync-report.md -SinceDays 30
#>
[CmdletBinding()]
param(
  [string]$Repo,
  [string]$Remote = 'origin',
  # Audited checkpoint that every development branch must contain.
  [string]$Checkpoint = '1f423ad660261cefef0e0d26ae54ba57c79b959e',
  # Only report remote branches updated within this many days (0 = all).
  [int]$SinceDays = 0,
  [string]$Report,
  [switch]$NoFetch,
  # Archive branches that are not development lines (45dd7a6 is a plain-text export of v0.9.2 for review).
  [string[]]$Ignore = @('copilot-source-export-v0.9.2')
)
$ErrorActionPreference = 'Stop'
if (-not $Repo) { $Repo = Split-Path -Parent $PSScriptRoot }
function Invoke-GitText { $ErrorActionPreference = 'Continue'; $out = & git -C $Repo @args 2>$null; if ($LASTEXITCODE -ne 0) {
  if ($args[0] -eq 'rev-parse' -and ($args -contains '@{u}' -or $args -contains '--quiet')) { return $null }
  throw "Git query failed ($($args[0]), exit $LASTEXITCODE)"
 }; return $out }
$lines = [System.Collections.Generic.List[string]]::new()
function Say([string]$s) { $lines.Add($s); Write-Host $s }

if (-not $NoFetch) {
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  & git -C $Repo fetch $Remote --tags --prune 2>&1 | Out-Null
  $fetchCode = $LASTEXITCODE; $ErrorActionPreference = $old
  if ($fetchCode -ne 0) { throw "git fetch $Remote failed (exit $fetchCode); check the network and credentials" }
}
$head = Invoke-GitText rev-parse HEAD
$branch = Invoke-GitText rev-parse --abbrev-ref HEAD
$status = 0
Say "# Git sync check"
Say ""
Say "- Time: $((Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ'))"
Say "- Repository: $Repo"
Say "- Remote: $Remote"
Say "- Branch: $branch at $head"
$upstream = Invoke-GitText rev-parse --abbrev-ref --symbolic-full-name '@{u}'
if ($upstream) {
  $counts = (Invoke-GitText rev-list --left-right --count "HEAD...$upstream") -split '\s+'
  Say "- Upstream: $upstream (local ahead $($counts[0]), behind $($counts[1]))"
  if ([int]$counts[1] -gt 0) { $status = 1 }
} else { Say "- Upstream: none" }
$dirty = @(Invoke-GitText status --porcelain)
Say "- Uncommitted entries: $($dirty.Count)"
if ($dirty.Count) { $status = 1; $dirty | Select-Object -First 20 | ForEach-Object { Say "    $_" } }

$cp = Invoke-GitText rev-parse --verify --quiet "$Checkpoint^{commit}"
if (-not $cp) { Say "- Audited checkpoint ${Checkpoint}: NOT FOUND"; $status = 2 }
else {
  & git -C $Repo merge-base --is-ancestor $cp HEAD 2>$null
  if ($LASTEXITCODE -eq 0) { Say "- Audited checkpoint $($cp.Substring(0,10)): ancestor of HEAD (OK)" }
  else { Say "- Audited checkpoint $($cp.Substring(0,10)): NOT an ancestor of HEAD"; $status = 2 }
}

Say ""
Say "## Worktrees (do not edit one another agent is using)"
$wt = @(Invoke-GitText worktree list --porcelain)
$entry = @{}
foreach ($l in ($wt + '')) {
  if ($l -eq '') {
    if ($entry.path) {
      $d = @(& git --no-optional-locks -C $entry.path status --porcelain 2>$null).Count
      if ($LASTEXITCODE -ne 0) { throw "Cannot inspect worktree $($entry.path)" }
      $b = if ($entry.branch) { $entry.branch -replace '^refs/heads/', '' } else { '(detached)' }
      Say "- $($entry.path): $b at $($entry.head.Substring(0,10)), $d uncommitted entry/entries"
    }
    $entry = @{}
  } elseif ($l -match '^worktree (.+)$') { $entry.path = $Matches[1] }
  elseif ($l -match '^HEAD (.+)$') { $entry.head = $Matches[1] }
  elseif ($l -match '^branch (.+)$') { $entry.branch = $Matches[1] }
}

Say ""
Say "## Remote branches with commits HEAD does not contain"

$cutoff = if ($SinceDays -gt 0) { (Get-Date).AddDays(-$SinceDays) } else { [datetime]::MinValue }
$missingTotal = 0
foreach ($ref in @(Invoke-GitText for-each-ref --format='%(refname:short)|%(committerdate:iso-strict)' "refs/remotes/$Remote")) {
  $name, $date = $ref -split '\|', 2
  if ($name -eq "$Remote/HEAD" -or $name -eq $Remote) { continue }
  if ($Ignore -contains ($name -replace "^$Remote/", '')) { continue }
  if ([datetime]$date -lt $cutoff) { continue }
  $cherry = @(Invoke-GitText cherry -v HEAD $name)
  if (-not $cherry.Count) { continue }
  $missing = @(); $equivalent = 0
  foreach ($c in $cherry) {
    if ($c -match '^- ') { $equivalent++; continue }
    $sha = ($c -split ' ')[1]; $subject = ($c -split ' ', 3)[2]

    $author = Invoke-GitText log -1 --format=%an $sha
    $missing += "    - $($sha.Substring(0,10)) [$author] $subject"
  }
  if ($missing.Count) {
    $missingTotal += $missing.Count
    Say "- $name (updated $date): $($missing.Count) missing, $equivalent already integrated"
    $missing | ForEach-Object { Say $_ }
  } else {
    Say "- $name (updated $date): $equivalent commit(s), all already integrated under another id"
  }
}
if ($missingTotal) { $status = [math]::Max($status, 1) } else { Say "- none missing" }

Say ""
Say "Result: $(switch ($status) { 0 {'in sync, nothing to integrate'} 1 {'action needed (see above)'} 2 {'audited checkpoint missing from HEAD'} })"
if ($Report) { $lines | Set-Content -LiteralPath $Report -Encoding utf8 }
exit $status
