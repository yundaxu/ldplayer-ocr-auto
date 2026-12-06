; 模拟器脚本 — Inno Setup 6 安装脚本
; 打包: 在 installer 目录运行 build_installer.bat（自动调用 ISCC.exe）
#define MyAppName "模拟器脚本"
#define MyAppVersion "1.0"
#define MyAppExeName "my_script.exe"
#define MyAppPublisher "my_script"

[Setup]
AppId={{5E9A1B7C-3D4F-4A6E-9C2B-1F8D6E3A0C57}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
OutputDir=.
OutputBaseFilename=模拟器脚本_Setup_v1.0
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
ArchitecturesInstallIn64BitMode=x64compatible
SetupIconFile=app_icon.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
CloseApplications=yes
RestartApplications=no
DisableProgramGroupPage=yes

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加图标:"

[Files]
Source: "..\build\my_script.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\onnxruntime.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\onnxruntime_providers_shared.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\models\ch_PP-OCRv4_det_infer.onnx"; DestDir: "{app}\models"; Flags: ignoreversion
Source: "..\build\models\ch_PP-OCRv4_rec_infer.onnx"; DestDir: "{app}\models"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\卸载 {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "立即运行 {#MyAppName}"; Flags: nowait postinstall skipifsilent unchecked

[UninstallRun]
Filename: "taskkill.exe"; Parameters: "/F /IM {#MyAppExeName}"; Flags: runhidden

[UninstallDelete]
Type: filesandordirs; Name: "{app}\logs"
Type: filesandordirs; Name: "{app}\screenshots"
Type: files; Name: "{app}\settings.ini"
