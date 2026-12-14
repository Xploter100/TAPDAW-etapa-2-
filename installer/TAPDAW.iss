; TAPDAW - por TAPELAB
; Instalador de Windows (Inno Setup 6). Lo genera automaticamente GitHub Actions.
; El usuario elige la carpeta de instalacion en el asistente.

#define MyAppName      "TAPDAW"
#define MyAppVersion   "0.2.0"
#define MyAppPublisher "TAPELAB"
#define MyAppExeName   "TAPDAW.exe"

[Setup]
AppId={{7B1E5C42-3A0D-4F6B-9C27-5D8E1A0F4B93}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
VersionInfoVersion={#MyAppVersion}

; Carpeta de instalacion: el asistente SIEMPRE pregunta donde instalar.
DefaultDirName={autopf}\{#MyAppName}
DisableDirPage=no
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes

; Pide permisos de administrador, pero deja elegir "solo para mi usuario".
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog

ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

OutputDir=output
OutputBaseFilename=TAPDAW-Setup
SetupIconFile=..\Assets\TAPDAW.ico
UninstallDisplayIcon={app}\TAPDAW.ico
UninstallDisplayName={#MyAppName}

Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "..\dist\TAPDAW.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\TAPDAW.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\TAPDAW.ico"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\TAPDAW.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#MyAppName}}"; Flags: nowait postinstall skipifsilent
