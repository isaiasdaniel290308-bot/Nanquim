; Instalador do Nanquim para Windows x64 (Inno Setup 6)
; Compilado no CI: ISCC /DSourceDir=<pasta do pacote> /DBuildNum=<n> /DOutDir=<saída> /DIconFile=<.ico> nanquim.iss

#ifndef BuildNum
  #define BuildNum "0"
#endif

[Setup]
AppId={{6B2E1F7A-3C4D-4E8B-9A10-5F2C7D9E1A3B}
AppName=Nanquim
AppVersion=5.3.5.{#BuildNum}
AppVerName=Nanquim (build {#BuildNum})
AppPublisher=Nanquim
AppComments=Caderno de quadrinhos baseado no Krita 5.3.5
DefaultDirName={autopf}\Nanquim
DefaultGroupName=Nanquim
DisableProgramGroupPage=yes
; instala só para você, sem pedir administrador (dá para trocar para todos no início)
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutDir}
OutputBaseFilename=Nanquim-Instalador-Windows-x64-build-{#BuildNum}
SetupIconFile={#IconFile}
UninstallDisplayIcon={app}\nanquim.ico
UninstallDisplayName=Nanquim
Compression=lzma2/normal
SolidCompression=yes
LZMAUseSeparateProcess=yes
WizardStyle=modern
; Marca: painel de grafite com a gota azul (a cor só aparece antes de o app abrir)
WizardImageFile=imagens\assistente-100.bmp,imagens\assistente-125.bmp,imagens\assistente-150.bmp,imagens\assistente-200.bmp
WizardSmallImageFile=imagens\assistente-pequeno-100.bmp,imagens\assistente-pequeno-125.bmp,imagens\assistente-pequeno-150.bmp,imagens\assistente-pequeno-200.bmp
CloseApplications=yes

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[CustomMessages]
ptbr.AbrirComKra=Mostrar o Nanquim em "Abrir com" para arquivos .kra

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "abrircom"; Description: "{cm:AbrirComKra}"; GroupDescription: "{cm:AdditionalIcons}"

[InstallDelete]
; ao atualizar, tira as bibliotecas da versão anterior para não misturar versões
Type: filesandordirs; Name: "{app}\bin"
Type: filesandordirs; Name: "{app}\lib"
Type: filesandordirs; Name: "{app}\share"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#IconFile}"; DestDir: "{app}"; DestName: "nanquim.ico"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Nanquim"; Filename: "{app}\bin\krita.exe"; WorkingDir: "{app}\bin"; IconFilename: "{app}\nanquim.ico"
Name: "{autodesktop}\Nanquim"; Filename: "{app}\bin\krita.exe"; WorkingDir: "{app}\bin"; IconFilename: "{app}\nanquim.ico"; Tasks: desktopicon

[Registry]
; só aparece em "Abrir com": não toma o lugar do Krita se ele estiver instalado
Root: HKA; Subkey: "Software\Classes\Nanquim.kra"; ValueType: string; ValueName: ""; ValueData: "Desenho do Nanquim (Krita)"; Flags: uninsdeletekey; Tasks: abrircom
Root: HKA; Subkey: "Software\Classes\Nanquim.kra\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\nanquim.ico"; Tasks: abrircom
Root: HKA; Subkey: "Software\Classes\Nanquim.kra\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\bin\krita.exe"" ""%1"""; Tasks: abrircom
Root: HKA; Subkey: "Software\Classes\.kra\OpenWithProgids"; ValueType: none; ValueName: "Nanquim.kra"; Flags: uninsdeletevalue; Tasks: abrircom

[Run]
Filename: "{app}\bin\krita.exe"; Description: "{cm:LaunchProgram,Nanquim}"; WorkingDir: "{app}\bin"; Flags: nowait postinstall skipifsilent
