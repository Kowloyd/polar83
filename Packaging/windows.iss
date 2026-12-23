; Inno Setup script. Called by GitHub Actions: iscc /DArtefacts=<Release folder> /DOutDir=<folder> windows.iss
[Setup]
AppName=POLAR 83
AppVersion=1.0.0
AppPublisher=POLAR 83 Project
AppId={{6B0C6C0E-7E1B-4B1F-9E53-0830A8300083}
DefaultDirName={autopf}\POLAR 83
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutDir}
OutputBaseFilename=POLAR83-1.0.0-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=POLAR 83

[Components]
Name: vst3; Description: "VST3 plugin"; Types: full compact custom
Name: app; Description: "Standalone application"; Types: full

[Files]
Source: "{#Artefacts}\VST3\POLAR 83.vst3\*"; DestDir: "{commoncf64}\VST3\POLAR 83.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#Artefacts}\Standalone\POLAR 83.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app

[Icons]
Name: "{autoprograms}\POLAR 83"; Filename: "{app}\POLAR 83.exe"; Components: app
