[Setup]
AppName=Warm Drive
AppVersion=1.0
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
Uninstallable=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=out
OutputBaseFilename=WarmDrive-Kurulum

[Files]
Source: "b\WarmDrive_artefacts\Release\VST3\Warm Drive.vst3\*"; DestDir: "{commoncf64}\VST3\Warm Drive.vst3"; Flags: recursesubdirs ignoreversion
