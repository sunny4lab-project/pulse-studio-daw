# Windows builds, signing and upgrades

## Getting a Windows build

The reliable route is the CI build. Every push and pull request runs
`.github/workflows/build.yml` on a hosted Windows runner. Open the run in the
**Actions** tab and download:

- `PulseStudio-Windows-Installer-<sha>`: `PulseStudio-Setup.exe` plus
  `build.json` (source SHA, executable and installer SHA-256, signing state).
- `PulseStudio-windows-latest`: the bare `Pulse Studio.exe`.

To build a branch without pushing a change, use **Actions → Build →
Run workflow** (workflow_dispatch).

### Building locally

Requirements: Visual Studio 2022 with **Desktop development with C++**
(MSVC v143 and a Windows 10/11 SDK), CMake 3.22 or later, Git, and an internet
connection for the first configure (JUCE 8.0.11 is downloaded).

From a **x64 Native Tools Command Prompt for VS 2022**:

```bat
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
cmake --build build --config Release --parallel 2
```

Use the same options as CI. Common failures: building from a 32-bit prompt or
without `-A x64`; an older Visual Studio; a path with very long folder names
(clone near the drive root, e.g. `C:\src\pulse-studio-daw`); a stale `build`
folder from a different generator (delete it); and running out of memory on
`Source/Main.cpp` (keep `--parallel 2` or lower).

## Upgrades

The installer's `AppId` (`PulseStudioDAW`) must never change: it is how an
installation is recognised.

- Installing over an existing copy reuses its folder, closes a running Pulse
  Studio and replaces the files. Settings, plugin lists, quarantine files and
  projects are stored outside the install folder and are untouched.
- Installing an older version over a newer one asks for confirmation in an
  interactive install. A silent install (`/VERYSILENT`) proceeds, so a show
  computer can be rolled back by script.
- Minimum OS: Windows 10 version 1809 (build 17763), x64.

CI proves this on each run: it installs, starts the installed app, runs the
installer again silently, and checks the app was closed, the same folder was
used, there is one uninstall entry with the right version, and the
uninstaller removes everything.

## Code signing

Unsigned installers work but Windows SmartScreen shows "Windows protected your
PC" until the file gains reputation. To sign, add these to the repository
(**Settings → Secrets and variables → Actions**):

| Name | Kind | Value |
| --- | --- | --- |
| `WINDOWS_CERT_PFX` | Secret | The code-signing certificate and private key as a `.pfx`, base64-encoded (`[Convert]::ToBase64String([IO.File]::ReadAllBytes('cert.pfx'))`) |
| `WINDOWS_CERT_PASSWORD` | Secret | The `.pfx` password |
| `WINDOWS_TIMESTAMP_URL` | Variable (optional) | RFC 3161 timestamp server; defaults to `http://timestamp.digicert.com` |

With the secrets present, CI signs `Pulse Studio.exe` before packaging, then
the installer and uninstaller (through Inno Setup's `SignTool`), checks each
signature with `Get-AuthenticodeSignature`, and writes `"code_signed": true`
to `build.json`. Without them the build is unsigned and says so.

Certificates whose private key lives on a hardware token or a cloud HSM (most
new OV/EV certificates since 2023) cannot be exported as a `.pfx`. For those,
replace the `signtool sign /f ...` arguments with the vendor's signing tool
(for example Azure Trusted Signing or DigiCert KeyLocker); the rest of the
pipeline is unchanged. Secrets from pull requests opened from forks are not
available, so those builds are always unsigned.

## Before distributing a build

Follow the repository rule: confirm the exact source SHA, the CI run that
passed for it on all platforms, and the installer SHA-256 in `build.json`.
Record hardware evidence separately with [SHOW_PC_RUNBOOK.md](SHOW_PC_RUNBOOK.md).
