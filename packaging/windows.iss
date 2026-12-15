; Pulse Studio Windows installer (Inno Setup 6).
;
; ISCC defines:
;   /DAppExe=<path>   verified "Pulse Studio.exe" to package (required)
;   /DAppVersion=x.y.z  optional; defaults to the executable's version resource
;   /DSourceSha=<sha> optional; full commit id the executable was built from, shown
;                     in Programs and Features and the installer file properties
;   /DBuildInfo=<path> optional; build-info.json to install as {app}\docs\BUILD_INFO.json
;   /DSign            sign the installer and uninstaller with the "pulsesign"
;                     tool, which the caller supplies with /Spulsesign=...
;
; Upgrades: AppId must never change. Installing over an existing copy keeps
; its folder, closes a running Pulse Studio first (Restart Manager) and
; replaces the files; user settings, plugin lists and projects live outside
; {app} and are untouched.

#ifndef AppExe
  #error AppExe is required: ISCC /DAppExe="...\Pulse Studio.exe" packaging\windows.iss
#endif
#ifndef AppVersion
  ; ProductVersion ("0.28.0") so the uninstall entry matches what the app reports;
  ; fall back to the numeric file version.
  #define AppVersion GetStringFileInfo(AppExe, "ProductVersion")
  #if AppVersion == ""
    #undef AppVersion
    #define AppVersion GetVersionNumbersString(AppExe)
  #endif
#endif

[Setup]
AppId=PulseStudioDAW
AppName=Pulse Studio
AppVersion={#AppVersion}
AppVerName=Pulse Studio {#AppVersion}
AppPublisher=Pulse Studio
VersionInfoVersion={#AppVersion}
VersionInfoProductName=Pulse Studio
#ifdef SourceSha
VersionInfoDescription=Pulse Studio setup, source {#SourceSha}
AppComments=Built from source revision {#SourceSha}
#endif
DefaultDirName={autopf}\Pulse Studio
DefaultGroupName=Pulse Studio
UsePreviousAppDir=yes
UsePreviousGroup=yes
DisableDirPage=auto
DisableProgramGroupPage=auto
OutputBaseFilename=PulseStudio-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Windows 10 1809 or later (the oldest build the CI toolchain targets).
MinVersion=10.0.17763
PrivilegesRequired=admin
CloseApplications=force
CloseApplicationsFilter=*.exe
RestartApplications=no
UninstallDisplayIcon={app}\Pulse Studio.exe
UninstallDisplayName=Pulse Studio {#AppVersion}
Compression=lzma2
SolidCompression=yes
#ifdef Sign
SignTool=pulsesign
SignedUninstaller=yes
#endif

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\tools\showpc-check.ps1"; DestDir: "{app}\tools"; Flags: ignoreversion
Source: "..\docs\SHOW_PC_RUNBOOK.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\docs\HARDWARE_ACCEPTANCE.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\docs\OUTSTANDING.md"; DestDir: "{app}\docs"; DestName: "KNOWN_LIMITATIONS.md"; Flags: ignoreversion
#ifdef BuildInfo
Source: "{#BuildInfo}"; DestDir: "{app}\docs"; DestName: "BUILD_INFO.json"; Flags: ignoreversion
#endif

[InstallDelete]
; Reports written by earlier runs of the check script inside {app}\tools.
Type: filesandordirs; Name: "{app}\tools\showpc-report-*"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Icons]
Name: "{group}\Pulse Studio"; Filename: "{app}\Pulse Studio.exe"
Name: "{group}\Show-PC check"; Filename: "powershell.exe"; Parameters: "-NoExit -ExecutionPolicy Bypass -File ""{app}\tools\showpc-check.ps1"""; WorkingDir: "{app}\tools"
Name: "{autodesktop}\Pulse Studio"; Filename: "{app}\Pulse Studio.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Pulse Studio.exe"; Description: "Launch Pulse Studio"; Flags: nowait postinstall skipifsilent

[Code]
// Compares dotted versions ("0.28.0" vs "0.29.1"); returns <0, 0 or >0.
function CompareVersions(A, B: String): Integer;
var
  PA, PB, NA, NB: Integer;
begin
  Result := 0;
  while (Result = 0) and ((A <> '') or (B <> '')) do
  begin
    PA := Pos('.', A); PB := Pos('.', B);
    if PA = 0 then begin NA := StrToIntDef(A, 0); A := ''; end
    else begin NA := StrToIntDef(Copy(A, 1, PA - 1), 0); Delete(A, 1, PA); end;
    if PB = 0 then begin NB := StrToIntDef(B, 0); B := ''; end
    else begin NB := StrToIntDef(Copy(B, 1, PB - 1), 0); Delete(B, 1, PB); end;
    Result := NA - NB;
  end;
end;

function InstalledVersion(): String;
begin
  Result := '';
  RegQueryStringValue(HKLM64, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\PulseStudioDAW_is1', 'DisplayVersion', Result);
end;

// Going back to an older build is allowed (a show may need to roll back) but
// never silently by accident in an interactive install.
function InitializeSetup(): Boolean;
var
  Installed: String;
begin
  Result := True;
  Installed := InstalledVersion();
  if (Installed <> '') and (CompareVersions(Installed, '{#AppVersion}') > 0) and not WizardSilent() then
    Result := MsgBox('Pulse Studio ' + Installed + ' is installed. Replace it with the older version {#AppVersion}?'
      + #13#10#13#10 + 'Projects saved by the newer version may not open in the older one.',
      mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
end;
