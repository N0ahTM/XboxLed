; Inno Setup script for XboxLed. Installs for the current user only, so it needs no administrator rights.
;
;   ISCC /DAppVersion=1.2.3 Installer\XboxLed.iss
;
; Output: build\installer\XboxLed-<version>-Setup.exe

#ifndef AppVersion
  #define AppVersion "0.0.1"
#endif
#ifndef SourceExecutable
  #define SourceExecutable "..\build\x64\Release\xboxled.exe"
#endif

#define AppName "XboxLed"
#define AppExecutable "xboxled.exe"
#define AutostartKey "Software\Microsoft\Windows\CurrentVersion\Run"

[Setup]
AppId={{6F0B8E0C-5E0B-4E0F-9C55-7B1E3D2A9F41}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Noah Meyer
AppPublisherURL=https://github.com/N0ahTM/XboxLed
AppSupportURL=https://github.com/N0ahTM/XboxLed/issues
VersionInfoVersion={#AppVersion}
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\{#AppName}
DisableProgramGroupPage=yes
DisableDirPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile=..\LICENSE
SetupIconFile=..\Resources\XboxLed.ico
UninstallDisplayIcon={app}\{#AppExecutable}
OutputDir=..\build\installer
OutputBaseFilename=XboxLed-{#AppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; XboxLed has no window, so Setup cannot ask it to close. StopRunningInstance below ends it instead.
CloseApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "autostart"; Description: "Start {#AppName} when I sign in to Windows"

[Files]
Source: "{#SourceExecutable}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Registry]
Root: HKCU; Subkey: "{#AutostartKey}"; ValueType: string; ValueName: "{#AppName}"; ValueData: """{app}\{#AppExecutable}"""; Tasks: autostart; Flags: uninsdeletevalue
; Unticking the task on a later install must remove an autostart entry from an earlier one.
Root: HKCU; Subkey: "{#AutostartKey}"; ValueType: none; ValueName: "{#AppName}"; Tasks: not autostart; Flags: deletevalue

[Run]
Filename: "{app}\{#AppExecutable}"; Description: "Start {#AppName} now"; Flags: nowait postinstall

[Code]
procedure StopRunningInstance();
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM {#AppExecutable}', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  StopRunningInstance();
  Result := '';
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    StopRunningInstance();
end;
