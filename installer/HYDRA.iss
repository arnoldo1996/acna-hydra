; ACNA HYDRA VST3 installer
; Build with:
;   "C:\Users\Arnold Chinaka\AppData\Local\Programs\Inno Setup 6\ISCC.exe" HYDRA.iss

#define MyAppName "ACNA HYDRA"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "ACNA Audio"
#define MyAppId "{{E7C0CE51-6A3C-4F4F-94F9-F2F5254C145E}"

[Setup]
WizardImageFile=..\Assets\acna-wizard.bmp
WizardSmallImageFile=..\Assets\acna-wizard-small.bmp
SetupIconFile=..\Assets\acna-audio.ico
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={commonpf}\Common Files\VST3
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=no
UsePreviousAppDir=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
OutputDir=..\dist
OutputBaseFilename=ACNA-HYDRA-{#MyAppVersion}-x64-VST3-Setup
SetupLogging=yes
UninstallDisplayName={#MyAppName} VST3
UninstallDisplayIcon={app}\ACNA HYDRA.vst3\Contents\x86_64-win\ACNA HYDRA.vst3
UninstallFilesDir={app}\.acna-hydra-uninstall
VersionInfoVersion=1.0.0.0
VersionInfoCompany={#MyAppPublisher}
VersionInfoDescription={#MyAppName} VST3 Installer
VersionInfoProductName={#MyAppName}
VersionInfoProductVersion={#MyAppVersion}

[Messages]
WelcomeLabel2=This will install ACNA HYDRA {#MyAppVersion} VST3 for all users.%n%nThe default VST3 folder is C:\Program Files\Common Files\VST3. You can choose a different VST3 folder on the next page.%n%nHYDRA is an audio effect. It is not a synthesiser. Close your DAW before continuing.
SelectDirDesc=Select the folder that contains your VST3 plugins. Setup will create ACNA HYDRA.vst3 inside it. The default is C:\Program Files\Common Files\VST3.
SelectDirLabel3=Setup will create ACNA HYDRA.vst3 in the following folder.
FinishedLabel=Setup has finished installing ACNA HYDRA. Rescan plugins in your DAW if it does not appear.

[Files]
Source: "..\build\HYDRA_artefacts\Release\VST3\ACNA HYDRA.vst3\*"; DestDir: "{app}\ACNA HYDRA.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

Source: "..\docs\*.docx"; DestDir: "{app}\docs"; Flags: ignoreversion skipifsourcedoesntexist

[Dirs]
Name: "{app}\.acna-hydra-uninstall"; Attribs: hidden

[Code]
procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectDir then
  begin
    WizardForm.PageNameLabel.Caption := 'Select VST3 Folder';
    WizardForm.PageDescriptionLabel.Caption := 'Setup will create ACNA HYDRA.vst3 inside the folder you choose.';
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;

  if CurPageID = wpSelectDir then
  begin
    if CompareText(ExtractFileExt(WizardDirValue), '.vst3') = 0 then
    begin
      MsgBox('Select the folder that contains your VST3 plugins, not the ACNA HYDRA.vst3 bundle itself.' + #13#10 + #13#10 +
             'ACNA HYDRA.vst3 will be created inside the selected folder.', mbError, MB_OK);
      Result := False;
    end;
  end;
end;

