; Installer, made by build.ps1. Installs for the current user: no administrator rights needed.
[Setup]
AppId={{6C0B8C0E-5B0C-4B52-9C36-3D5D0B7F7A11}
AppName=Discord Compressor
AppVersion={#Version}
AppPublisher=jeremielud
AppPublisherURL=https://github.com/jeremielud/discord-compressor
DefaultDirName={autopf}\Discord Compressor
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
SetupIconFile=discord-compressor.ico
UninstallDisplayIcon={app}\discord-compressor.exe
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
OutputDir={#Out}
OutputBaseFilename=Discord_Compressor-{#Version}-windows-setup

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#App}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\Discord Compressor"; Filename: "{app}\discord-compressor.exe"
Name: "{autodesktop}\Discord Compressor"; Filename: "{app}\discord-compressor.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\discord-compressor.exe"; Description: "{cm:LaunchProgram,Discord Compressor}"; Flags: nowait postinstall skipifsilent
