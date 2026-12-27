; Instalador do add-on Armaduras (Inno Setup 6). O caminho do .apx chega por /DApx=...
[Setup]
AppName=Armaduras para Archicad 30
AppVersion=0.1.0
AppPublisher=Fabio
DefaultDirName={commonpf64}\GRAPHISOFT\Archicad 30\Add-Ons\Armaduras
DisableDirPage=no
AppendDefaultDirName=no
DirExistsWarning=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\Saida
OutputBaseFilename=Instalar-Armaduras-AC30
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "pt"; MessagesFile: "compiler:Languages\Portuguese.isl"

[Messages]
pt.SelectDirLabel3=Escolha a pasta Add-Ons do Archicad 30. Feche o Archicad antes de continuar.

[Files]
Source: "{#Apx}"; DestDir: "{app}"; Flags: ignoreversion
