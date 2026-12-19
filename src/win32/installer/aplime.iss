; Copyright 2026, Dyalog Ltd.
; SPDX-License-Identifier: BSD-3-Clause
;
; The APL IME's Windows installer, built with Inno Setup 7 by
; build_tools/aplime/package_windows.ps1, which defines:
;   AppVersion  e.g. 0.1.0
;   StageDir    folder with aplime_tip64.dll, aplime_tip32.dll,
;               aplime_settings.exe, aplime_register.exe, LICENSE and
;               credits_en.html
;   OutputDir   where the setup program goes
;   Sign        (optional) sign the setup program and uninstaller with the
;               "aplime" sign tool, given to ISCC as /Saplime=...
;
; What it does, in order:
; 1. Installs the files in Program Files\APL IME (needs administrator rights:
;    a text service is registered for the whole machine).
; 2. Registers the text service with aplime_register: the 64-bit DLL for
;    64-bit apps, the 32-bit DLL for 32-bit apps, and a profile under each
;    supported language, switched off. It does not touch anyone's keyboard
;    list (see TsfRegistrar::RegisterProfiles).
; 3. On a fresh install, switches the IME on for the installing person's
;    languages (aplime_settings --repair, as that person), and for everyone
;    else at their next sign-in (Active Setup runs the same command once per
;    person). Upgrades leave everyone's choice alone.
; Uninstalling unregisters the text service and removes the files.
;
; Apps that are running keep the DLL they loaded: an upgrade renames the old
; DLLs out of the way (Windows allows renaming a DLL in use) and deletes them
; at the next restart, so it never asks for a restart or to close apps.

#ifndef AppVersion
  #error Define AppVersion, e.g. /DAppVersion=0.1.0
#endif
#ifndef StageDir
  #error Define StageDir
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

; Never change: Windows identifies the installed program by it.
#define AppGuid "{A0BA796C-3453-4157-9CE6-129AB478DBC4}"
#define ActiveSetupKey "Software\Microsoft\Active Setup\Installed Components\" + AppGuid

[Setup]
AppId={{#AppGuid}
AppName=APL IME
AppVersion={#AppVersion}
AppPublisher=Dyalog Ltd.
AppPublisherURL=https://www.dyalog.com/
AppCopyright=Copyright 2026, Dyalog Ltd.
VersionInfoVersion={#AppVersion}
VersionInfoProductName=APL IME
VersionInfoDescription=APL IME Setup
DefaultDirName={autopf}\APL IME
DisableDirPage=auto
DisableProgramGroupPage=yes
PrivilegesRequired=admin
; A 64-bit installer for 64-bit Windows on x64. ARM64 Windows needs an ARM64
; text service, which is not built yet.
SetupArchitecture=x64
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
; Windows 11.
MinVersion=10.0.22000
WizardStyle=modern
SetupIconFile=..\..\data\images\win\product_icon.ico
UninstallDisplayIcon={app}\aplime_settings.exe
UninstallDisplayName=APL IME
LicenseFile={#StageDir}\LICENSE
; Only our own programs: every app that types has the text service DLL
; loaded, and must not be offered for closing.
CloseApplications=yes
CloseApplicationsFilter=aplime_settings.exe,aplime_register.exe
RestartApplications=no
OutputDir={#OutputDir}
OutputBaseFilename=aplime-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
#ifdef Sign
SignTool=aplime
SignedUninstaller=yes
#endif

[Files]
Source: "{#StageDir}\aplime_tip64.dll"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete
Source: "{#StageDir}\aplime_tip32.dll"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete
Source: "{#StageDir}\aplime_settings.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\aplime_register.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"
Source: "{#StageDir}\credits_en.html"; DestDir: "{app}"

[Icons]
Name: "{autoprograms}\APL IME Settings"; Filename: "{app}\aplime_settings.exe"

[Run]
Filename: "{app}\aplime_settings.exe"; Description: "Open the APL IME settings"; Flags: postinstall nowait skipifsilent runasoriginaluser unchecked

[UninstallRun]
Filename: "{app}\aplime_register.exe"; Parameters: "unregister"; Flags: runhidden waituntilterminated; RunOnceId: "UnregisterTextService"

[Code]
const
  TextServiceDlls = 'aplime_tip64.dll,aplime_tip32.dll';

// Renames {app}\<name> out of the way if it exists, and deletes the renamed
// file now if no app has it loaded, or else at the next restart.
procedure MoveAside(const Name: String);
var
  Path, Old: String;
begin
  Path := ExpandConstant('{app}\' + Name);
  if not FileExists(Path) then
    exit;
  Old := Path + '.' + GetDateTimeString('yyyymmddhhnnss', #0, #0) + '.old';
  if not RenameFile(Path, Old) then begin
    Log('Could not rename ' + Path);
    exit;
  end;
  if not DeleteFile(Old) then
    RestartReplace(Old, '');
end;

procedure MoveTextServiceDllsAside;
var
  Names: TArrayOfString;
  I: Integer;
begin
  Names := StringSplit(TextServiceDlls, [','], stAll);
  for I := 0 to GetArrayLength(Names) - 1 do
    MoveAside(Names[I]);
end;

// Active Setup runs StubPath once for each person, at their next sign-in,
// when its Version is newer than the one recorded in their profile. The
// version is set on a fresh install only, so an upgrade does not switch the
// IME back on for people who switched it off, but a reinstall after an
// uninstall does reach everyone again. Returns whether this is a fresh
// install.
function WriteActiveSetup: Boolean;
begin
  Result := not RegKeyExists(HKLM64, '{#ActiveSetupKey}');
  if Result then begin
    RegWriteStringValue(HKLM64, '{#ActiveSetupKey}', '', 'APL IME');
    RegWriteStringValue(HKLM64, '{#ActiveSetupKey}', 'Version',
      GetDateTimeString('yyyy,mmdd,hhnn,ss', #0, #0));
  end;
  RegWriteStringValue(HKLM64, '{#ActiveSetupKey}', 'StubPath',
    '"' + ExpandConstant('{app}\aplime_settings.exe') + '" --repair');
  RegWriteDWordValue(HKLM64, '{#ActiveSetupKey}', 'IsInstalled', 1);
end;

procedure RegisterTextService;
var
  ResultCode: Integer;
  Params: String;
begin
  Params := 'register "' + ExpandConstant('{app}\aplime_tip64.dll') + '" "' +
    ExpandConstant('{app}\aplime_tip32.dll') + '"';
  if not Exec(ExpandConstant('{app}\aplime_register.exe'), Params, '',
      SW_HIDE, ewWaitUntilTerminated, ResultCode) or (ResultCode <> 0) then
    SuppressibleMsgBox('The APL IME could not be registered with Windows ' +
      '(aplime_register exited with ' + IntToStr(ResultCode) + ').',
      mbError, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
begin
  if CurStep = ssInstall then
    MoveTextServiceDllsAside
  else if CurStep = ssPostInstall then begin
    RegisterTextService;
    // On a fresh install, switch the IME on for the installing person's
    // languages now. (Under a deployment tool that runs Setup as SYSTEM,
    // this reaches SYSTEM's profile, and people get it at their next
    // sign-in through Active Setup.)
    if WriteActiveSetup then
      ExecAsOriginalUser(ExpandConstant('{app}\aplime_settings.exe'),
        '--repair', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    MoveTextServiceDllsAside
  else if CurUninstallStep = usPostUninstall then begin
    RegDeleteKeyIncludingSubkeys(HKLM64, '{#ActiveSetupKey}');
    // Left only if apps still had the DLLs loaded: the folder then holds
    // the renamed DLLs, deleted at the next restart, and goes after them.
    if DirExists(ExpandConstant('{app}')) then
      RestartReplace(ExpandConstant('{app}'), '');
  end;
end;
