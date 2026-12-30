; COGG Windows installer (Inno Setup 6.3 or newer)
;
; Put the built Windows plugin in a folder called "payload" next to this file:
;     payload\Cogg.vst3        (a folder, or a single .vst3 file)
; Then compile this script with Inno Setup, or use the GitHub Actions workflow.
; The installer is written to the "dist" folder.

#define PluginName    "Cogg"
#ifndef AppVersion
  #define AppVersion  "1.5.0"
#endif
#define AppPublisher  "Plasmatic"
#define AppURL        "https://plasma-hype.itch.io/cogg"

[Setup]
; Fixed ID so that future versions upgrade this one. Do not change it after release.
AppId={{6F2D9C1E-4B7A-4E55-9A31-C0661A5D2E01}
AppName=COGG
AppVersion={#AppVersion}
AppVerName=COGG {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}
VersionInfoVersion={#AppVersion}
; Only the uninstaller lives here. The plugin goes to the shared VST3 folder.
DefaultDirName={autopf}\Plasmatic\COGG
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=dist
OutputBaseFilename=COGG-{#AppVersion}-Windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=COGG

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel2=This will install the COGG VST3 plugin on your computer.%n%nClose your DAW before continuing.
FinishedHeadingLabel=Thank you for installing COGG!
FinishedLabel=Restart your DAW and rescan your plugins.%n%nIf you enjoy COGG, please leave a rating or review on itch.io, or send feedback and bug reports there. It helps a lot.

[Files]
; Handles both layouts: a .vst3 folder (bundle) or a single .vst3 file.
#if DirExists("payload\" + PluginName + ".vst3")
Source: "payload\{#PluginName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#PluginName}.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
#else
Source: "payload\{#PluginName}.vst3"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion
#endif

[Run]
Filename: "{#AppURL}"; Description: "Open the COGG page on itch.io to leave a review"; Flags: postinstall shellexec skipifsilent unchecked
