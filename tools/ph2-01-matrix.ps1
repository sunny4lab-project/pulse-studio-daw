<#
.SYNOPSIS
  PH2-01 callback-timing matrix for the Windows show PC (synthetic, no audio device).

.DESCRIPTION
  Runs "Pulse Studio --benchmark" for 32 and 64 channels at 64, 128, 256, 512 and 1024
  samples, AI Auto Mix off and on, with the OS scheduling probe (--probe) and a raw
  per-callback CSV (--raw). Each configuration runs twice:
    - "message":  the loop on the normal-priority message thread, as showpc-check.ps1 does;
    - "realtime": the loop on a realtime-priority thread, paced to the buffer period, as an
                  audio driver callback runs (--realtime implies --paced, so these runs take
                  real time: about 40 minutes in total with the defaults).
  Then the six showpc-check configurations (64 ch, 128/256/512, in-process and sandboxed)
  are repeated -Repeat times on both threads.

  Everything (stdout, JSON, CSV) is kept in ph2-01-<date>\ next to this script, together
  with environment.json: Windows build, CPU, power plan, network adapters, audio devices,
  the exact binary hash and Pulse Studio version.

  Nothing opens an audio device, arms LIVE or changes routing or settings. This measures
  compute and scheduling only; the physical interface protocol is separate (PH2-01
  acceptance needs both).

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File .\ph2-01-matrix.ps1
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File .\ph2-01-matrix.ps1 -Exe "C:\path\Pulse Studio.exe" -Seconds 30 -Repeat 5
#>
[CmdletBinding()]
param(
  [string]$Exe,
  [int]$Seconds = 60,
  [int]$Repeat = 3,
  [int[]]$Channels = @(32, 64),
  [int[]]$Buffers = @(64, 128, 256, 512, 1024)
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3

if (-not $Exe) {
  foreach ($c in @((Join-Path $env:ProgramFiles 'Pulse Studio\Pulse Studio.exe'),
                   (Join-Path $PSScriptRoot '..\build\PulseStudio_artefacts\Release\Pulse Studio.exe'))) {
    if (Test-Path -LiteralPath $c) { $Exe = (Resolve-Path -LiteralPath $c).Path; break }
  }
}
if (-not $Exe -or -not (Test-Path -LiteralPath $Exe)) { throw 'Pulse Studio.exe not found; pass -Exe.' }

$out = Join-Path $PSScriptRoot ("ph2-01-" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $out | Out-Null

function Safe($block) { try { & $block } catch { "n/a: $($_.Exception.Message)" } }
$envInfo = [ordered]@{
  exe            = $Exe
  exeSha256      = (Get-FileHash -LiteralPath $Exe -Algorithm SHA256).Hash
  exeVersion     = (Get-Item -LiteralPath $Exe).VersionInfo.ProductVersion
  windows        = Safe { (Get-CimInstance Win32_OperatingSystem | Select-Object Caption, Version, BuildNumber | ConvertTo-Json -Compress) }
  cpu            = Safe { (Get-CimInstance Win32_Processor | Select-Object -First 1).Name }
  ramGb          = Safe { [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1) }
  powerPlan      = Safe { (powercfg /getactivescheme) -join ' ' }
  onBattery      = Safe { (Get-CimInstance Win32_Battery | Select-Object -First 1).BatteryStatus }
  netAdapters    = Safe { Get-NetAdapter | Select-Object Name, InterfaceDescription, Status, DriverVersion | ConvertTo-Json -Compress }
  audioDevices   = Safe { Get-PnpDevice -Class MEDIA,AudioEndpoint -PresentOnly | Select-Object FriendlyName, Status | ConvertTo-Json -Compress }
  started        = (Get-Date).ToString('o')
}
$envInfo | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $out 'environment.json')

$results = New-Object System.Collections.ArrayList
$n = 0
function Run-Bench([string]$label, [string[]]$extra) {
  $script:n++
  $dir = Join-Path $out ('{0:D3}-{1}' -f $script:n, $label)
  New-Item -ItemType Directory -Path $dir | Out-Null
  $benchArgs = @('--benchmark', '--probe', '--raw=raw.csv') + $extra
  $p = Start-Process -FilePath $Exe -ArgumentList $benchArgs -WorkingDirectory $dir -Wait -PassThru -NoNewWindow `
         -RedirectStandardOutput (Join-Path $dir 'stdout.txt') -RedirectStandardError (Join-Path $dir 'stderr.txt')
  $jf = Join-Path $dir 'PulseStudio-benchmark.json'
  if (Test-Path $jf) {
    $j = Get-Content $jf -Raw | ConvertFrom-Json
    $c = $j.callbackPercentOfDeadline
    $row = [pscustomobject]@{ label = $label; thread = $j.callbackThread; p50 = $c.p50; p99 = $c.p99; p999 = $c.p99_9; max = $c.max
      over = $c.overDeadline; stallOverlap = $j.schedulingProbe.overDeadlineDuringStall; probeLate1ms = $j.schedulingProbe.late1ms
      probeMaxMs = [math]::Round($j.schedulingProbe.maxLateUs / 1000, 2); sandboxLate = $j.sandboxLateBlocks; exit = $p.ExitCode }
  } else { $row = [pscustomobject]@{ label = $label; exit = $p.ExitCode; error = 'no JSON' } }
  [void]$results.Add($row)
  $row | Format-Table -HideTableHeaders | Out-String | Write-Host -NoNewline
  $results | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $out 'results.json')
}

foreach ($ch in $Channels) { foreach ($b in $Buffers) { foreach ($ai in @($false, $true)) { foreach ($t in @('message', 'realtime')) {
  $extra = @("--channels=$ch", "--block=$b", '--plugins=1', "--seconds=$Seconds")
  if ($ai) { $extra += '--ai' }; if ($t -eq 'realtime') { $extra += '--realtime' }
  Run-Bench ("{0}-{1}ch-{2}-{3}" -f $t, $ch, $b, $(if ($ai) { 'ai' } else { 'noai' })) $extra
} } } }
for ($r = 1; $r -le $Repeat; $r++) { foreach ($b in @(128, 256, 512)) { foreach ($sb in @($false, $true)) { foreach ($t in @('message', 'realtime')) {
  $extra = @('--channels=64', "--block=$b", '--plugins=1', "--seconds=$Seconds")
  if ($sb) { $extra += '--sandbox' }; if ($t -eq 'realtime') { $extra += '--realtime' }
  Run-Bench ("showpc-r{0}-{1}-64ch-{2}{3}" -f $r, $t, $b, $(if ($sb) { '-sandbox' } else { '' })) $extra
} } } }
$envInfo['finished'] = (Get-Date).ToString('o')
$envInfo | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $out 'environment.json')
Write-Host "Done. Results: $out"
