#define MyAppName "LowerThird"
#ifndef MyAppVersion
  #define MyAppVersion "0.1.2"
#endif
[Setup]
AppId={{F79387F4-23E1-4EB1-9049-1CA1F4F2A030}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=Falti-cro
AppPublisherURL=https://github.com/Falti-cro/obs-lower-thirds
DefaultDirName={code:GetOBSDir}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
WizardStyle=modern
Uninstallable=yes
OutputDir=installer-output
OutputBaseFilename=LowerThird-Setup-v{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
SetupLogging=yes
[Files]
Source: "stage\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Code]
function IsOBSInstallDir(const Dir: string): Boolean;
begin
  Result := FileExists(AddBackslash(Dir) + 'bin\64bit\obs64.exe') or FileExists(AddBackslash(Dir) + 'bin\obs64.exe');
end;
function GetOBSDir(Param: string): string;
var Dir: string;
begin
  Result := ExpandConstant('{autopf}\obs-studio');
  if RegQueryStringValue(HKLM64,'Software\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio_is1','InstallLocation',Dir) and IsOBSInstallDir(Dir) then begin Result:=Dir; exit; end;
  if RegQueryStringValue(HKCU,'Software\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio_is1','InstallLocation',Dir) and IsOBSInstallDir(Dir) then begin Result:=Dir; exit; end;
  if RegQueryStringValue(HKLM,'Software\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio_is1','InstallLocation',Dir) and IsOBSInstallDir(Dir) then begin Result:=Dir; exit; end;
end;
function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result:=True;
  if CurPageID=wpSelectDir then begin
    if not IsOBSInstallDir(WizardDirValue) then begin
      MsgBox('Select the OBS folder containing bin\64bit\obs64.exe.',mbError,MB_OK);
      Result:=False;
    end;
  end;
end;
