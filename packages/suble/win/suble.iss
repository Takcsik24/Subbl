; Suble's installer, made from Aegisub's: packages/win_installer/aegisub3.iss and the fragments it
; includes, with Suble's names and files. What Aegisub's has and Suble's does not: the automation scripts
; and DependencyControl (Suble runs no scripts yet), the video codecs, the update checker, the
; installer_config.json for the first start, and the migration from old Aegisub installations.
;
; Built by packages/suble/win/create-installer.ps1 (meson compile suble-win-installer), which stages
; the program as the portable copy has it and passes BUILD_ROOT and SOURCE_ROOT.

#ifdef ARM64
#define ARCH "arm64"
#else
#define ARCH "x64"
#endif

#define CURRENT_YEAR GetDateTimeString('yyyy', '', '');
#define BUILD_ROOT GetEnv('BUILD_ROOT')
#define SOURCE_ROOT GetEnv('SOURCE_ROOT')
#define AEGISUB_INSTALLER_DIR SOURCE_ROOT + "\packages\win_installer"
#define ICONS_DIR SOURCE_ROOT + "\packages\suble\icons"
#define PICTURES_DIR SOURCE_ROOT + "\packages\suble\win"
#define STAGED_DIR BUILD_ROOT + "\suble-portable"
#define DEPS_DIR BUILD_ROOT + "\installer-deps"
#define UNOFFICIAL_LANGUAGES

#include BUILD_ROOT + "\git_version.h"

[Setup]
AppID={{6409CCF5-41B3-4176-96BA-B91E8A1F5EFA}
AppName=Suble
AppVerName=Suble {#BUILD_GIT_VERSION_STRING}
AppVersion={#INSTALLER_VERSION}
AppPublisher=Suble
AppPublisherURL=https://github.com/Takcsik24/Suble
AppSupportURL=https://github.com/Takcsik24/Suble/issues
AppCopyright=2005-{#CURRENT_YEAR} Suble and Aegisub contributors
VersionInfoVersion={#INSTALLER_VERSION}
DefaultGroupName=Suble
DefaultDirName={commonpf}\Suble
PrivilegesRequired=poweruser
#ifdef ARM64
ArchitecturesInstallIn64BitMode=arm64
ArchitecturesAllowed=arm64
#else
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
#endif
AllowNoIcons=true
OutputDir={#BUILD_ROOT}
Compression=lzma/ultra64
SolidCompression=true
MinVersion=10.0.17763
ShowLanguageDialog=yes
LanguageDetectionMethod=none
DisableProgramGroupPage=yes
UsePreviousGroup=yes
UsePreviousSetupType=no
UsePreviousAppDir=yes
UsePreviousTasks=no
UsedUserAreasWarning=no
UninstallDisplayIcon={app}\suble.exe
; the installer wears Suble's icon, from where every package takes it; the wizard pictures are Suble's,
; made with it from packages/suble/art (the side panel on the last page, the corner logo on the others)
SetupIconFile={#ICONS_DIR}\suble.ico
WizardImageFile={#PICTURES_DIR}\wizard-large.bmp
WizardSmallImageFile={#PICTURES_DIR}\wizard-small-large.bmp
OutputBaseFilename=Suble-{#BUILD_GIT_VERSION_STRING}-{#ARCH}
VersionInfoDescription=Suble {#BUILD_GIT_VERSION_STRING}

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
; The first language loaded affects the the initial window, English can't be alphabetized
Name: "bg"; MessagesFile: "compiler:Languages\Bulgarian.isl"
Name: "ca"; MessagesFile: "compiler:Languages\Catalan.isl"
Name: "cz"; MessagesFile: "compiler:Languages\Czech.isl"
Name: "da"; MessagesFile: "compiler:Languages\Danish.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "fi"; MessagesFile: "compiler:Languages\Finnish.isl"
Name: "fr_FR"; MessagesFile: "compiler:Languages\French.isl"
Name: "hu"; MessagesFile: "compiler:Languages\Hungarian.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"
Name: "ko"; MessagesFile: "compiler:Languages\Korean.isl"
Name: "nl"; MessagesFile: "compiler:Languages\Dutch.isl"
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "pt_BR"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "pt_PT"; MessagesFile: "compiler:Languages\Portuguese.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "sv"; MessagesFile: "compiler:Languages\Swedish.isl"
Name: "tr"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "uk_UA"; MessagesFile: "compiler:Languages\Ukrainian.isl"
#ifdef UNOFFICIAL_LANGUAGES
; These languages are not shipped with InnoSetup by default and would need to be fetched from https://jrsoftware.org/files/istrans/
Name: "el"; MessagesFile: {#DEPS_DIR}\innosetup-langs\Greek.isl
Name: "eu"; MessagesFile: {#DEPS_DIR}\innosetup-langs\Basque.isl
Name: "gl"; MessagesFile: {#DEPS_DIR}\innosetup-langs\Galician.isl
Name: "id"; MessagesFile: {#DEPS_DIR}\innosetup-langs\Indonesian.isl
Name: "sr_RS"; MessagesFile: {#DEPS_DIR}\innosetup-langs\SerbianCyrillic.isl
Name: "sr_RS_latin"; MessagesFile: {#DEPS_DIR}\innosetup-langs\SerbianLatin.isl
Name: "zh_CN"; MessagesFile: {#DEPS_DIR}\innosetup-langs\ChineseSimplified.isl
Name: "zh_TW"; MessagesFile: {#DEPS_DIR}\innosetup-langs\ChineseTraditional.isl
#endif

[CustomMessages]
; Aegisub's own, which do not name it (packages/win_installer/fragment_strings.iss)
InstallRuntime=Installing runtime libraries...
pt_PT.InstallRuntime=A instalar livrarias de runtime...
sv.InstallRuntime=Installerar körningsbibliotek…
uk_UA.InstallRuntime=Встановлюю бібліотеки реального часу...
#ifdef UNOFFICIAL_LANGUAGES
el.InstallRuntime=Εγκατάσταση βιβλιοθηκών...
eu.InstallRuntime=Runtime liburutegiak ezartzen...
id.InstallRuntime=Memasang runtime libraries...
zh_CN.InstallRuntime=正在安装运行库……
zh_TW.InstallRuntime=正在安裝運行庫……
#endif

StartMenuIcon=Create a start menu icon
pt_PT.StartMenuIcon=Criar ícone no menu iniciar
sv.StartMenuIcon=Skapa en genväg i Start-menyn
uk_UA.StartMenuIcon=Створити піктограму в меню Запустити
#ifdef UNOFFICIAL_LANGUAGES
el.StartMenuIcon=Δημιουργία εικονιδίου στο μενού έναρξης
eu.StartMenuIcon=Sortu hasiera menuko ikur bat
id.StartMenuIcon=Buat ikon di menu awal
zh_CN.StartMenuIcon=创建开始菜单图标
zh_TW.StartMenuIcon=創建開始功能表圖示
#endif

[Messages]
; Aegisub replaces the licence page with a word on the licence and the source in its welcome text;
; Suble's says the same of Suble. The other languages keep Inno Setup's own welcome text, since
; Aegisub's translations of this one speak of Aegisub and the GPL.
en.WelcomeLabel2=This will install Suble {#BUILD_GIT_VERSION_STRING} on your computer.%n%nSuble is free software under the 3-clause BSD licence. This means you may use the application for any purpose without charge, but that no warranties of any kind are given either. The licences of the libraries it includes are in NOTICES.txt in its folder.%n%nSuble's source code is at https://github.com/Takcsik24/Suble.

[Types]
Name: "basic"; Description: "Standard installation"
Name: "full"; Description: "Full installation"
Name: "compact"; Description: "Compact installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "main"; Description: "Main Files"; Types: full compact custom basic; Flags: fixed
Name: "macros"; Description: "Automation Scripts"; Types: full basic
Name: "macros\bundled"; Description: "Bundled macros"; Types: full basic
Name: "dictionaries"; Description: "Spellcheck Dictionaries"; Types: full basic
Name: "dictionaries\en_US"; Description: "English (US)"; Types: full basic
Name: "translations"; Description: "Suble Translations"; Types: full basic

[Tasks]
Name: "startmenuicon"; Description: "{cm:StartMenuIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; small bitmaps (used by Aegisub's beautify code, which asks for them by Aegisub's names)
DestDir: {tmp}; Flags: dontcopy; Source: {#PICTURES_DIR}\wizard.bmp; DestName: welcome.bmp
DestDir: {tmp}; Flags: dontcopy; Source: {#PICTURES_DIR}\wizard-small.bmp; DestName: aegisub.bmp
; the program as the portable copy has it, without what makes that copy portable
Source: "{#STAGED_DIR}\*"; DestDir: {app}; Excludes: "\config.ini,\portable.txt,\locale,\dictionaries,\automation,vc_redist*.exe"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: main
; Automation as Aegisub's fragment_automation.iss installs it: the include files with the program, read-only,
; and the bundled macros as their own component
Source: "{#STAGED_DIR}\automation\include\*"; DestDir: {app}\automation\include; Flags: ignoreversion overwritereadonly uninsremovereadonly recursesubdirs createallsubdirs; Attribs: readonly; Components: main
Source: "{#STAGED_DIR}\automation\autoload\*"; DestDir: {app}\automation\autoload; Flags: ignoreversion overwritereadonly uninsremovereadonly; Attribs: readonly; Components: macros\bundled
Source: "{#STAGED_DIR}\dictionaries\catalog.json"; DestDir: {app}\dictionaries; Flags: ignoreversion; Components: main
Source: "{#STAGED_DIR}\dictionaries\en_US.*"; DestDir: {app}\dictionaries; Flags: ignoreversion; Components: dictionaries\en_US
Source: "{#STAGED_DIR}\dictionaries\README_en_US.txt"; DestDir: {app}\dictionaries; Flags: ignoreversion; Components: dictionaries\en_US
Source: "{#STAGED_DIR}\locale\*"; DestDir: {app}\locale; Flags: ignoreversion; Components: translations
; the Visual C++ runtime, as Aegisub's installer runs it
DestDir: {tmp}; Source: "{#DEPS_DIR}\VC_redist\VC_redist.{#ARCH}.exe"; Flags: nocompression deleteafterinstall

[Icons]
Name: {commonprograms}\Suble; Filename: {app}\suble.exe; WorkingDir: {app}; IconIndex: 0; Tasks: startmenuicon; Comment: Typeset and translate comics, manga and webtoons

[Registry]
Root: HKLM; Subkey: "SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\suble.exe"; ValueType: string; ValueName: ""; ValueData: "{app}\suble.exe"; Flags: uninsdeletekey
; Suble's project files, as Aegisub's fragment_associations.iss registers its own types: the program,
; the type with its shell name and icon, and the extension, which is made to open in Suble only when
; nothing else opens it already
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe"; ValueType: none; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "@{app}\suble.exe,-10000"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe"; ValueType: string; ValueName: "ApplicationCompany"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe\shell"; ValueType: none; Flags: uninsdeletekey
Root: HKLM; SubKey: "SOFTWARE\Classes\Applications\suble.exe\shell\open"; ValueType: none; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe\shell\open"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "@{app}\suble.exe,-10000"; Flags: uninsdeletekey
Root: HKLM; SubKey: "SOFTWARE\Classes\Applications\suble.exe\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\suble.exe"" ""%1"""; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe\SupportedTypes"; ValueType: none; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Applications\suble.exe\SupportedTypes"; ValueType: string; ValueName: ".suble"; ValueData: ""; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Suble.Project.1"; ValueType: string; ValueName: ""; ValueData: "Suble project"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Suble.Project.1"; ValueType: dword; ValueName: "EditFlags"; ValueData: $af0; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Suble.Project.1"; ValueType: string; ValueName: "FriendlyTypeName"; ValueData: "@{app}\suble.exe,-10101"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Suble.Project.1\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\suble.exe,0"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\Suble.Project.1\shell"; ValueType: string; ValueName: ""; ValueData: "open"; Flags: uninsdeletekey
Root: HKLM; SubKey: "SOFTWARE\Classes\Suble.Project.1\shell\open"; ValueType: none; Flags: uninsdeletekey
Root: HKLM; SubKey: "SOFTWARE\Classes\Suble.Project.1\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\suble.exe"" ""%L"""; Flags: uninsdeletekey
Root: HKLM; SubKey: "SOFTWARE\Classes\.suble"; ValueType: string; ValueData: "Suble.Project.1"; Flags: createvalueifdoesntexist
Root: HKLM; Subkey: "SOFTWARE\Classes\.suble\OpenWithProgids"; ValueType: string; ValueName: "Suble.Project.1"; Flags: uninsdeletevalue

[Run]
Filename: {tmp}\VC_redist.{#ARCH}.exe; StatusMsg: {cm:InstallRuntime}; Parameters: "/install /quiet /norestart"
Filename: {app}\suble.exe; Description: {cm:LaunchProgram,Suble}; Flags: nowait postinstall skipifsilent

[Code]
#include AEGISUB_INSTALLER_DIR + "\fragment_beautify_code.iss"

procedure InitializeWizard;
begin
  InitializeWizardBeautify;
end;
