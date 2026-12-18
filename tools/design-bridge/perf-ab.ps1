<#
.SYNOPSIS
  Pulse Design Bridge, Phase 4: alternate performance runs of two or more configurations on the same PC.

.DESCRIPTION
  Each configuration is an executable plus extra arguments. Every round runs each configuration once, in turn, with the
  same workload as the approved UI performance evidence (docs/evidence/approved-ui/performance.md):
    --audit-ui <folder> --callback
  (every page at 1280x720, 1366x768 and 1920x1080 at 100 % and 150 %, then 10 s of a synthetic 32-channel callback idle
  and 10 s while full-window renders run, at 64, 128 and 256 frames). No audio device is opened.
  For each run it records process CPU time, peak working set (sampled every 200 ms) and the callback report.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools\design-bridge\perf-ab.ps1 -Out C:\temp\perf -Rounds 2 `
    -Config "base=C:\builds\fa7dfb15d7\dist\Pulse Studio.exe", "bridge=C:\builds\dev\Pulse Studio.exe", "bridge-off=C:\builds\dev\Pulse Studio.exe|--design-bridge off"
#>
param(
  [Parameter(Mandatory)][string]$Out,
  [Parameter(Mandatory)][string[]]$Config,
  [int]$Rounds = 2,
  [int]$TimeoutSeconds = 900
)
$ErrorActionPreference = 'Stop'
# powershell -File passes "a,b,c" as one string: split it here (paths must not contain commas).
$Config = @($Config | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$rows = @()
for ($round = 1; $round -le $Rounds; $round++) {
  foreach ($c in $Config) {
    $label, $rest = $c -split '=', 2
    $exe, $extra = $rest -split '\|', 2
    $dir = Join-Path $Out "$label-run$round"
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $arguments = "--audit-ui `"$dir`" --callback"
    if ($extra) { $arguments += " $extra" }
    $p = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $dir -PassThru
    $peak = 0; $start = Get-Date
    while (-not $p.HasExited) {
      try { $p.Refresh(); if ($p.WorkingSet64 -gt $peak) { $peak = $p.WorkingSet64 } } catch {}
      if (((Get-Date) - $start).TotalSeconds -gt $TimeoutSeconds) { $p.Kill(); throw "$label run $round timed out" }
      Start-Sleep -Milliseconds 200
    }
    $cpu = $p.TotalProcessorTime.TotalSeconds
    $report = Join-Path $dir 'callback-under-ui.txt'
    $text = if (Test-Path $report) { Get-Content $report -Raw } else { '' }
    $rows += [pscustomobject]@{ label = $label; round = $round; exit = $p.ExitCode; cpuSeconds = [math]::Round($cpu, 1); peakMB = [math]::Round($peak / 1MB, 1); wallSeconds = [math]::Round(((Get-Date) - $start).TotalSeconds, 1); callback = $text.Trim() }
    Write-Host ("{0} run {1}: exit {2}, CPU {3:N1} s, peak {4:N1} MB" -f $label, $round, $p.ExitCode, $cpu, ($peak / 1MB))
  }
}
$rows | ConvertTo-Json -Depth 3 | Set-Content -Encoding utf8 (Join-Path $Out 'perf-ab.json')
