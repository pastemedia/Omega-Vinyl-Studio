[Setup]
AppId=OmegaVinylStudio-{#TargetArch}
AppName=Omega Vinyl Studio
AppVersion=10.2.1
AppVerName=Omega Vinyl Studio 10.2.1 ({#TargetArch})
DefaultDirName={localappdata}\Programs\OmegaVinylStudio-{#TargetArch}
PrivilegesRequired=lowest
MinVersion=6.1sp1
#if TargetArch == "x64"
ArchitecturesAllowed=x64compatible
#endif
WizardStyle=modern
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=yes
SetupIconFile=..\branding\omega.ico
UninstallDisplayIcon={app}\OmegaVinylStudio.exe
OutputDir=..\installers
OutputBaseFilename=OmegaVinylStudio-10.2.1-{#TargetArch}-Setup
Compression=lzma2
SolidCompression=yes

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Files]
Source: "..\package\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{userprograms}\Omega Vinyl Studio ({#TargetArch})"; Filename: "{app}\OmegaVinylStudio.exe"
Name: "{userdesktop}\Omega Vinyl Studio ({#TargetArch})"; Filename: "{app}\OmegaVinylStudio.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\OmegaVinylStudio.exe"; Description: "Launch Omega Vinyl Studio"; Flags: nowait postinstall skipifsilent
