<#
.SYNOPSIS
  Local Windows checkpoint build for Pulse Studio with full build identification.

.DESCRIPTION
  Builds the checkout this script lives in with the same flags as CI
  (.github/workflows/build.yml), runs the regression tests and writes
  build-manifest.json and build-manifest.md next to the executable. The manifest records:
    source revision, branch, build date, application version, compiler,
    regression test results, executable SHA-256 and (with -Installer) installer SHA-256.
  The executable reports its own revision (--build-info); the script fails if
  that differs from the checkout, so a stale or mislabelled binary cannot pass.

  It refuses a checkout with uncommitted tracked changes unless -AllowModified is
  given, and then the manifest and the executable both say "modified".
  Nothing is installed, signed, uploaded or pushed. No audio device is opened
  except by the native self-tests, which never play sound.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1 -OutDir C:\Users\Sunny\Documents\PulseStudio-builds
  powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1 -OutDir D:\builds -JuceSource C:\src\JUCE-8.0.11 -Installer
#>
[CmdletBinding()]
param(
  # Where the build tree and outputs go: <OutDir>\<shortsha>\{build,dist}. Outside the repository by default.
  [string]$OutDir = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'PulseStudio-builds'),
  # Optional clean JUCE 8.0.11 checkout (FETCHCONTENT_SOURCE_DIR_JUCE) to avoid a network fetch.
  [string]$JuceSource,
  [switch]$Installer,
  [string]$ISCC = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
  [switch]$SkipTests,
  [switch]$AllowModified,
  # Seconds allowed for --test-stems (the plugin scan test alone can take minutes).
  [int]$TestTimeout = 1800
)
$ErrorActionPreference = 'Stop'
$Source = Split-Path -Parent $PSScriptRoot

function Invoke-Native([string]$Program, [string[]]$Arguments, [string]$Log) {
  # Windows PowerShell 5.1 turns native stderr into errors under 'Stop'; run with Continue and check the exit code.
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  try { & $Program @Arguments *>&1 | Tee-Object -FilePath $Log -Append | Out-Host } finally { $ErrorActionPreference = $old }
  if ($LASTEXITCODE -ne 0) { throw "$Program exited $LASTEXITCODE (log: $Log)" }
}
function Invoke-App([string]$Exe, [string[]]$Arguments, [string]$WorkDir, [int]$Timeout) {
  # GUI-subsystem executable: start it and wait, with a timeout so a hung driver cannot block the build.
  $quoted = $Arguments | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }
  $p = Start-Process -FilePath $Exe -ArgumentList $quoted -WorkingDirectory $WorkDir -PassThru -WindowStyle Hidden
  if (-not $p.WaitForExit($Timeout * 1000)) { Stop-Process -Id $p.Id -Force; return -1 }
  return $p.ExitCode
}

$old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
$sha = (& git -C $Source rev-parse HEAD).Trim()
$branch = (& git -C $Source rev-parse --abbrev-ref HEAD).Trim()
function Get-SourceChanges {
  & git -C $Source status --porcelain --untracked-files=no
  if ($LASTEXITCODE) { throw 'Cannot verify tracked files' }
  & git -C $Source ls-files --others --exclude-standard -- Source Resources tests cmake packaging tools
  if ($LASTEXITCODE) { throw 'Cannot verify untracked build inputs' }
}
$modified = @(Get-SourceChanges)
$ErrorActionPreference = $old
if (-not ($sha -match '^[0-9a-f]{40}$')) { throw "Not a git checkout: $Source" }
if ($modified.Count -and -not $AllowModified) { throw "Source files differ from $sha; commit first or pass -AllowModified:`n$($modified -join "`n")" }

$run = Join-Path $OutDir ($sha.Substring(0, 10) + $(if ($modified.Count) { '-modified' } else { '' }))
$build = Join-Path $run 'build'
$dist = Join-Path $run 'dist'
New-Item -ItemType Directory -Force -Path $build, $dist | Out-Null
$log = Join-Path $run 'build.log'
Write-Host "Source $sha ($branch)$(if ($modified.Count) { ', MODIFIED' }) -> $run"

$configure = @('-S', $Source, '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64',
  '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded', '-DBUILD_TESTING=ON')
if ($JuceSource) { $configure += "-DFETCHCONTENT_SOURCE_DIR_JUCE=$((Resolve-Path -LiteralPath $JuceSource).Path)" }
Invoke-Native 'cmake' $configure $log
Invoke-Native 'cmake' @('--build', $build, '--config', 'Release', '--parallel') $log

$exe = Get-ChildItem (Join-Path $build 'PulseStudio_artefacts\Release') -Filter 'Pulse Studio.exe' -Recurse | Select-Object -First 1
if (-not $exe) { throw 'Pulse Studio.exe was not produced' }
Copy-Item -LiteralPath $exe.FullName -Destination $dist -Force
$distExe = Join-Path $dist $exe.Name
# The SIL Open Font License must travel with the embedded fonts.
New-Item -ItemType Directory -Force -Path (Join-Path $dist 'licenses') | Out-Null
Copy-Item -Path (Join-Path $Source 'Resources\Fonts\*-OFL.txt') -Destination (Join-Path $dist 'licenses') -Force

$infoFile = Join-Path $dist 'build-info.json'
if (Test-Path -LiteralPath $infoFile) { Move-Item -LiteralPath $infoFile -Destination "$infoFile.bak" -Force }
if ((Invoke-App $distExe @('--build-info', $infoFile) $dist 60) -ne 0 -or -not (Test-Path -LiteralPath $infoFile)) { throw '--build-info failed' }
$info = Get-Content -LiteralPath $infoFile -Raw | ConvertFrom-Json
if ($info.source_branch -ne $branch -and $branch -ne 'HEAD') { throw 'Executable branch mismatch' }
if ($info.source_sha -ne $sha) { throw "Executable reports $($info.source_sha), checkout is $sha" }
if ([bool]$info.source_modified -ne [bool]$modified.Count) { throw 'Executable and checkout disagree about local modifications' }

$tests = [ordered]@{}
if ($SkipTests) { $tests.status = 'skipped (-SkipTests)' } else {
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  & ctest --test-dir $build -C Release --output-on-failure --no-tests=error --output-junit (Join-Path $dist 'ctest.xml') *>&1 | Tee-Object -FilePath $log -Append | Out-Host
  $tests.ctest = if ($LASTEXITCODE -eq 0) { 'passed' } else { "failed (exit $LASTEXITCODE)" }
  $ErrorActionPreference = $old
  $code = Invoke-App $distExe @('--test-asio') $dist 120
  $tests.asio_backend = if ($code -eq 0) { 'passed' } else { "failed (exit $code)" }
  $nativeLog = Join-Path $dist 'PulseStudio-native-tests.log'
  if (Test-Path -LiteralPath $nativeLog) { Move-Item -LiteralPath $nativeLog -Destination "$nativeLog.bak" -Force }
  $code = Invoke-App $distExe @('--test-stems') $dist $TestTimeout
  $lines = if (Test-Path -LiteralPath $nativeLog) { @(Get-Content -LiteralPath $nativeLog) } else { @() }
  $tests.native_suite = if ($code -eq 0) { 'passed' } elseif ($code -eq -1) { "timed out after $TestTimeout s" } else { "failed (exit $code)" }
  $tests.native_groups_passed = @($lines | Where-Object { $_ -match '^PASS ' }).Count
  $tests.native_groups_failed = @($lines | Where-Object { $_ -match '^FAIL ' } | ForEach-Object { $_.Substring(5) })
  $tests.native_report_build = [string]($lines | Select-Object -First 1)
  $passed = @($lines | Where-Object { $_ -match '^PASS ' } | Sort-Object -Unique)
  if ($tests.native_report_build -notmatch "^BUILD .* sha $sha platform Windows" -or
      $passed.Count -lt 166 -or $tests.native_groups_failed.Count -or $passed.Count -ne $tests.native_groups_passed) {
    $tests.native_suite = 'failed (incomplete, inconsistent or stale native report)'
  }
}

$manifest = [ordered]@{
  product = 'Pulse Studio'
  version = $info.version
  source_sha = $sha
  source_branch = $branch
  source_modified = [bool]$modified.Count
  commit_date = $info.commit_date
  build_date = $info.build_date
  built_on = $env:COMPUTERNAME
  compiler = $info.compiler
  configuration = 'Release x64, /MT, Visual Studio 17 2022 (same flags as CI)'
  regression_tests = $tests
  executable = $exe.Name
  executable_sha256 = (Get-FileHash -LiteralPath $distExe -Algorithm SHA256).Hash
  installer = $null
  installer_sha256 = $null
}
if ((& git -C $Source rev-parse HEAD) -ne $sha -or (!$modified.Count -and @(Get-SourceChanges).Count)) { throw 'Source changed during build' }
if ($Installer) {
  if ($SkipTests -or $modified.Count -or $tests.ctest -ne 'passed' -or $tests.asio_backend -ne 'passed' -or $tests.native_suite -ne 'passed') {
    throw 'Installer requires a clean checkout and complete passing tests'
  }
  if (-not (Test-Path -LiteralPath $ISCC)) { throw "Inno Setup not found at $ISCC" }
  Invoke-Native $ISCC @("/DAppExe=$distExe", "/DSourceSha=$sha", "/DBuildInfo=$infoFile", "/O$dist", (Join-Path $Source 'packaging\windows.iss')) $log
  $setup = Join-Path $dist 'PulseStudio-Setup.exe'
  $manifest.installer = 'PulseStudio-Setup.exe'
  $manifest.installer_sha256 = (Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash
}
$manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dist 'build-manifest.json') -Encoding utf8

$failedText = if ($tests.native_groups_failed) { $tests.native_groups_failed -join ', ' } else { 'none' }
@"
# Pulse Studio local Windows build

| Field | Value |
|---|---|
| Source revision | ``$sha`` $(if ($modified.Count) { '(**modified tree**)' }) |
| Branch | $branch |
| Commit date | $($info.commit_date) |
| Build date (UTC) | $($info.build_date) |
| Application version | $($info.version) |
| Built on | $env:COMPUTERNAME, $($info.compiler) |
| ctest | $($tests.ctest) |
| --test-asio | $($tests.asio_backend) |
| --test-stems | $($tests.native_suite); $($tests.native_groups_passed) groups passed; failed: $failedText |
| Executable SHA-256 | ``$($manifest.executable_sha256)`` |
| Installer SHA-256 | $(if ($manifest.installer_sha256) { '`' + $manifest.installer_sha256 + '`' } else { 'not built (pass -Installer)' }) |
"@ | Set-Content -LiteralPath (Join-Path $dist 'build-manifest.md') -Encoding utf8
Get-Content -LiteralPath (Join-Path $dist 'build-manifest.md') | Out-Host

$failed = $SkipTests -eq $false -and ($tests.ctest -ne 'passed' -or $tests.asio_backend -ne 'passed' -or $tests.native_suite -ne 'passed')
if ($failed) { Write-Host 'REGRESSION TESTS FAILED: do not distribute this build.'; exit 1 }
exit 0
