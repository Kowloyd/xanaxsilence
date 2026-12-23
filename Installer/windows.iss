; Inno Setup script. Build: ISCC.exe /DArtefacts=<path to XahaxSilence_artefacts\Release> Installer\windows.iss
#ifndef Artefacts
  #define Artefacts "..\build\XahaxSilence_artefacts\Release"
#endif
[Setup]
AppId={{6B0D6D0E-6E0B-4B63-9E0E-5A1C7F0A51CE}
AppName=XAHAX SILENCE
AppVersion=1.0.0
AppPublisher=XAHAX
DefaultDirName={autopf}\XAHAX\XAHAX SILENCE
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=XAHAX-SILENCE-1.0.0-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
[Types]
Name: "full"; Description: "VST3 plugin and standalone app"
Name: "custom"; Description: "Custom"; Flags: iscustom
[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "app"; Description: "Standalone app"; Types: full custom
[Files]
Source: "{#Artefacts}\VST3\XAHAX SILENCE.vst3\*"; DestDir: "{commoncf64}\VST3\XAHAX SILENCE.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#Artefacts}\Standalone\XAHAX SILENCE.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
[Icons]
Name: "{autoprograms}\XAHAX SILENCE"; Filename: "{app}\XAHAX SILENCE.exe"; Components: app
