<#
.SYNOPSIS
  Pulse Studio show-PC readiness check.

.DESCRIPTION
  Runs everything that can be checked without touching the live signal path:
    1. System facts (Windows build, CPU, RAM, power plan, audio services).
    2. Driver discovery   (Pulse Studio --list-devices, ASIO backend present).
    3. Native self-tests  (Pulse Studio --test-stems, 166 groups).
    4. Performance runs   (Pulse Studio --benchmark at the show buffer sizes,
                           in-process and with crash-safe plugin hosting).
  Results go to a timestamped folder under the current user's local application data, with a summary
  report (report.md) you can attach to the hardware acceptance sign-off.

  Nothing here opens an audio device, arms LIVE or changes routing. The
  hands-on device steps are in docs/SHOW_PC_RUNBOOK.md.

.PARAMETER Exe
  Path to "Pulse Studio.exe". Defaults to the standard install location,
  then to a build folder next to the repository.

.PARAMETER Seconds
  Seconds of audio rendered per benchmark run (60 by default). The
  benchmark renders as fast as the CPU allows, so 600 (ten minutes of
  audio) usually finishes in well under a minute. It is not a substitute
  for the 10-minute live-device stability pass in the runbook.

.PARAMETER Channels
  Mixer channels for the synthetic load. Defaults to 64 (a 64-input show).

.PARAMETER ExpectDevice
  Name (or part of the name) of an audio device this show depends on, for
  example the console or interface you will connect. Repeat for several. Any
  brand works; nothing is expected unless you list it here.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File .\showpc-check.ps1
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File .\showpc-check.ps1 -Seconds 600 -Channels 32
#>
[CmdletBinding()]
param(
  [string]$Exe,
  [int]$Seconds = 60,
  [int]$Channels = 64,
  [int[]]$Buffers = @(128, 256, 512),
  [int]$Rate = 48000,
  [string[]]$ExpectDevice = @()
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3

function Find-PulseExe {
  $candidates = @(
    (Join-Path $env:ProgramFiles 'Pulse Studio\Pulse Studio.exe'),
    (Join-Path $PSScriptRoot '..\build\PulseStudio_artefacts\Release\Pulse Studio.exe'),
    (Join-Path $PSScriptRoot '..\build\PulseStudio_artefacts\Release\Pulse Studio\Pulse Studio.exe')
  )
  foreach ($c in $candidates) { if (Test-Path -LiteralPath $c) { return (Resolve-Path -LiteralPath $c).Path } }
  return $null
}

if (-not $Exe) { $Exe = Find-PulseExe }
if (-not $Exe -or -not (Test-Path -LiteralPath $Exe)) {
  Write-Error 'Pulse Studio.exe not found. Pass -Exe "C:\path\to\Pulse Studio.exe".'
}

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) "PulseStudio\Diagnostics\showpc-report-$stamp"
New-Item -ItemType Directory -Path $out | Out-Null
$results = [System.Collections.Generic.List[object]]::new()

function Add-Result([string]$Check, [string]$Status, [string]$Detail) {
  $results.Add([pscustomobject]@{ Check = $Check; Status = $Status; Detail = $Detail })
  $colour = switch ($Status) { 'PASS' { 'Green' } 'WARN' { 'Yellow' } 'FAIL' { 'Red' } default { 'Gray' } }
  Write-Host ("[{0}] {1} - {2}" -f $Status, $Check, $Detail) -ForegroundColor $colour
}

# Runs Pulse Studio with arguments in the report folder (it writes its
# JSON/log files to the working directory) and returns exit code + output.
function Invoke-Pulse([string[]]$Arguments, [int]$TimeoutSeconds, [string]$LogName) {
  $psi = [System.Diagnostics.ProcessStartInfo]::new()
  $psi.FileName = $Exe
  $psi.Arguments = ($Arguments | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }) -join ' '
  $psi.WorkingDirectory = $out
  $psi.UseShellExecute = $false
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true
  $p = [System.Diagnostics.Process]::Start($psi)
  $stdout = $p.StandardOutput.ReadToEndAsync()
  $stderr = $p.StandardError.ReadToEndAsync()
  if (-not $p.WaitForExit($TimeoutSeconds * 1000)) {
    try { $p.Kill() } catch { }
    $text = $stdout.Result + $stderr.Result
    Set-Content -LiteralPath (Join-Path $out $LogName) -Value $text
    return [pscustomobject]@{ Code = -1; Output = $text; TimedOut = $true }
  }
  $p.WaitForExit()
  $text = $stdout.Result + $stderr.Result
  Set-Content -LiteralPath (Join-Path $out $LogName) -Value $text
  return [pscustomobject]@{ Code = $p.ExitCode; Output = $text; TimedOut = $false }
}

Write-Host "Pulse Studio show-PC check -> $out" -ForegroundColor Cyan
Write-Host "Executable: $Exe"

# ---------------------------------------------------------------- 1. System
$os = Get-CimInstance Win32_OperatingSystem
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$ramGb = [math]::Round($os.TotalVisibleMemorySize / 1MB, 1)
$version = (Get-Item -LiteralPath $Exe).VersionInfo.ProductVersion
$system = [ordered]@{
  computer   = $env:COMPUTERNAME
  windows    = "$($os.Caption) $($os.Version) (build $($os.BuildNumber))"
  cpu        = $cpu.Name.Trim()
  cores      = "$($cpu.NumberOfCores) cores / $($cpu.NumberOfLogicalProcessors) threads"
  ramGb      = $ramGb
  pulse      = $version
  checkedAt  = (Get-Date).ToString('s')
}
$system | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $out 'system.json')
Add-Result 'Pulse Studio version' 'INFO' ($(if ($version) { $version } else { 'unknown' }))

if ([int]$os.BuildNumber -ge 17763) { Add-Result 'Windows version' 'PASS' "$($system.windows) (Windows 10 1809 or later required)" }
else { Add-Result 'Windows version' 'FAIL' "$($system.windows) - Pulse Studio needs Windows 10 1809 or later" }
if ($os.ProductType -ne 1) { Add-Result 'Windows edition' 'INFO' 'server edition (fine for testing; show PCs normally run a desktop edition)' }

if ($ramGb -ge 16) { Add-Result 'Memory' 'PASS' "$ramGb GB" } else { Add-Result 'Memory' 'WARN' "$ramGb GB - 16 GB or more recommended" }

$plan = (powercfg /getactivescheme) 2>$null
if ($plan -match 'High performance|Ultimate Performance') { Add-Result 'Power plan' 'PASS' ($plan -replace '^.*\(|\)$', '') }
else { Add-Result 'Power plan' 'WARN' "$plan - switch to High/Ultimate Performance for the show" }

foreach ($svc in 'Audiosrv', 'AudioEndpointBuilder') {
  $s = Get-Service -Name $svc -ErrorAction SilentlyContinue
  if ($s -and $s.Status -eq 'Running') { Add-Result "Service $svc" 'PASS' 'running' }
  else { Add-Result "Service $svc" 'FAIL' 'not running' }
}
# Network audio is optional; list any such services found, whatever the vendor.
$dvs = Get-Service -ErrorAction SilentlyContinue | Where-Object { $_.DisplayName -match 'Dante|AES67|Ravenna|AVB|Audinate' }
if ($dvs) { foreach ($d in $dvs) { Add-Result "Service $($d.DisplayName)" ($(if ($d.Status -eq 'Running') { 'PASS' } else { 'WARN' })) "$($d.Status)" } }
else { Add-Result 'Network audio services' 'INFO' 'none installed (only needed if the show uses network audio)' }

# ---------------------------------------------------------------- 2. Drivers
$asio = Invoke-Pulse @('--test-asio') 60 'test-asio.log'
if ($asio.Code -eq 0) { Add-Result 'ASIO backend compiled in' 'PASS' 'ASIO device type available' }
else { Add-Result 'ASIO backend compiled in' 'FAIL' "exit $($asio.Code) - this build cannot open ASIO drivers" }

$dev = Invoke-Pulse @('--list-devices') 120 'list-devices.log'
$devJson = Join-Path $out 'PulseStudio-devices.json'
if ($dev.Code -eq 0 -and (Test-Path -LiteralPath $devJson)) {
  $devices = Get-Content -LiteralPath $devJson -Raw | ConvertFrom-Json
  foreach ($b in $devices.backends) {
    $names = @($b.outputs) + @($b.inputs) | Sort-Object -Unique
    Add-Result "Backend $($b.backend)" 'INFO' ($(if ($names) { $names -join '; ' } else { 'no devices' }))
  }
  # Any interface qualifies. Live work wants a low-latency driver (ASIO or WASAPI
  # exclusive/low-latency); shared-mode only is a warning, nothing at all a failure.
  $lowLatency = @($devices.backends | Where-Object { $_.backend -match 'ASIO|Exclusive|Low Latency|CoreAudio|JACK|ALSA' -and @($_.outputs).Count -gt 0 })
  $anyOutput = @($devices.backends | Where-Object { @($_.outputs).Count -gt 0 })
  if ($lowLatency.Count -gt 0) { Add-Result 'Usable audio device' 'PASS' ("low-latency: " + (($lowLatency | ForEach-Object { "$($_.backend): " + (@($_.outputs) -join ', ') }) -join '; ')) }
  elseif ($anyOutput.Count -gt 0) { Add-Result 'Usable audio device' 'WARN' 'only shared-mode devices - install the interface''s ASIO driver (or use WASAPI exclusive) for live work' }
  else { Add-Result 'Usable audio device' 'FAIL' 'no audio output device found - connect the interface and start its driver' }
  $all = @($devices.backends | ForEach-Object { @($_.inputs) + @($_.outputs) })
  foreach ($want in $ExpectDevice) {
    $hit = @($all | Where-Object { $_ -like "*$want*" } | Select-Object -Unique)
    if ($hit.Count -gt 0) { Add-Result "Expected device '$want'" 'PASS' ($hit -join '; ') }
    else { Add-Result "Expected device '$want'" 'FAIL' 'not visible - connect it and start its driver' }
  }
} else { Add-Result 'Device discovery' 'FAIL' "exit $($dev.Code)$(if ($dev.TimedOut) { ' (timed out - a driver may be hanging)' })" }

# ---------------------------------------------------------------- 3. Self-tests
$tests = Invoke-Pulse @('--test-stems') 900 'test-stems.log'
$testLog = Join-Path $out 'PulseStudio-native-tests.log'
$passed = 0
$failed = @()
$detail = "exit $($tests.Code)"
if (Test-Path -LiteralPath $testLog) {
  $lines = Get-Content -LiteralPath $testLog
  $passed = @($lines | Where-Object { $_ -match '^PASS ' } | Sort-Object -Unique).Count
  $failed = @($lines | Where-Object { $_ -match '\bFAIL\b' })
  $detail = "$passed groups passed" + $(if ($failed) { "; failed: " + (($failed | ForEach-Object { $_.Trim() }) -join ', ') } else { '' })
}
Add-Result 'Native self-tests' ($(if ($tests.Code -eq 0 -and $passed -ge 166 -and !$failed) { 'PASS' } else { 'FAIL' })) $detail

# ---------------------------------------------------------------- 4. Performance
$perf = [System.Collections.Generic.List[object]]::new()
foreach ($sandbox in $false, $true) {
  foreach ($block in $Buffers) {
    $label = "$block samples" + $(if ($sandbox) { ', crash-safe hosting' } else { '' })
    $benchArgs = @('--benchmark', "--seconds=$Seconds", "--channels=$Channels", "--block=$block", "--rate=$Rate", '--plugins=1')
    if ($sandbox) { $benchArgs += '--sandbox' }
    $log = "benchmark-$block$(if ($sandbox) { '-sandbox' }).log"
    $r = Invoke-Pulse $benchArgs ($Seconds + 180) $log
    $json = Join-Path $out 'PulseStudio-benchmark.json'
    if ($r.Code -ne 0 -or -not (Test-Path -LiteralPath $json)) { Add-Result "Benchmark $label" 'FAIL' "exit $($r.Code)"; continue }
    $dest = Join-Path $out ($log -replace '\.log$', '.json')
    Move-Item -LiteralPath $json -Destination $dest -Force
    $b = Get-Content -LiteralPath $dest -Raw | ConvertFrom-Json
    $p = $b.callbackPercentOfDeadline
    $row = [pscustomobject]@{
      Run = $label; P50 = [math]::Round($p.p50, 1); P99 = [math]::Round($p.p99, 1); Max = [math]::Round($p.max, 1)
      Missed = $p.overDeadline; RssMb = [math]::Round($b.residentMemory.peakKb / 1024, 0)
      GrowthKb = $b.residentMemory.growthKb
    }
    $perf.Add($row)
    $status = if ($row.Missed -gt 0 -or $row.P99 -ge 70 -or $row.GrowthKb -gt 8192) { 'FAIL' } elseif ($row.P99 -ge 50) { 'WARN' } else { 'PASS' }
    Add-Result "Benchmark $label" $status ("p99 {0}% of deadline, max {1}%, {2} missed, {3} MB (+{4} KB)" -f $row.P99, $row.Max, $row.Missed, $row.RssMb, $row.GrowthKb)
  }
}

# ---------------------------------------------------------------- Report
$fails = @($results | Where-Object Status -eq 'FAIL').Count
$warns = @($results | Where-Object Status -eq 'WARN').Count
$verdict = if ($fails) { "NOT READY - $fails failed check(s)" } elseif ($warns) { "READY WITH WARNINGS - review $warns item(s)" } else { 'READY for hands-on device checks' }

$md = [System.Text.StringBuilder]::new()
[void]$md.AppendLine("# Pulse Studio show-PC check - $($system.computer)")
[void]$md.AppendLine()
[void]$md.AppendLine("**Result:** $verdict  ")
[void]$md.AppendLine("Checked $($system.checkedAt) - Pulse Studio $version - $($system.windows) - $($system.cpu), $($system.cores), $ramGb GB")
[void]$md.AppendLine()
[void]$md.AppendLine('| Check | Status | Detail |')
[void]$md.AppendLine('| --- | --- | --- |')
foreach ($r in $results) { [void]$md.AppendLine("| $($r.Check) | $($r.Status) | $(($r.Detail -replace '\|', '/')) |") }
[void]$md.AppendLine()
[void]$md.AppendLine("## Synthetic load ($Channels channels, 1 effect each, $Rate Hz, $Seconds s of audio per run)")
[void]$md.AppendLine()
[void]$md.AppendLine('| Run | p50 % | p99 % | max % | Missed | Peak RAM MB |')
[void]$md.AppendLine('| --- | ---: | ---: | ---: | ---: | ---: |')
foreach ($r in $perf) { [void]$md.AppendLine("| $($r.Run) | $($r.P50) | $($r.P99) | $($r.Max) | $($r.Missed) | $($r.RssMb) |") }
[void]$md.AppendLine()
[void]$md.AppendLine('Percentages are of the audio callback deadline. These are synthetic DSP loads with no audio device open;')
[void]$md.AppendLine('they do not replace the real-plugin and physical-latency measurements in docs/SHOW_PC_RUNBOOK.md.')
Set-Content -LiteralPath (Join-Path $out 'report.md') -Value $md.ToString()

Write-Host ''
Write-Host $verdict -ForegroundColor ($(if ($fails) { 'Red' } elseif ($warns) { 'Yellow' } else { 'Green' }))
Write-Host "Report: $(Join-Path $out 'report.md')"
exit ($(if ($fails) { 1 } else { 0 }))
