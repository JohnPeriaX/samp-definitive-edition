; samp-de setup: the SA-MP client for GTA San Andreas - The Definitive Edition, put into the game's folder with
; checks before and after, and the open.mp launcher that joins servers with it. As SA-MP's own setup did, it asks
; for the game's folder (found by itself when it can) and leaves the game's own files alone.
;
; installer\build.ps1 builds it and passes:
;   VERSION         the client's version, e.g. 1.1.0
;   VERSION4        the same as the four numbers Windows wants, e.g. 1.1.0.0
;   CLIENT_DLL      the client, build\client\version.dll
;   CLIENT_SHA256   its SHA-256 in lower case
;   CLIENT_SIZE     its size in bytes
;   OUTFILE         the setup to write
;   ART             the folder with the pictures of its pages
;   LAUNCHER_SETUP  the open.mp launcher's own setup (optional)
;   SIGN_COMMAND    signs the setup and its uninstaller, "%1" is the file (optional)
;   TEST            a build for automated tests: no administrator rights, HKCU instead of HKLM

Unicode true
SetCompressor /SOLID lzma
ManifestDPIAware true
ManifestSupportedOS all

!include MUI2.nsh
!include LogicLib.nsh
!include FileFunc.nsh
!include WordFunc.nsh
!include StrFunc.nsh
!include x64.nsh
!include WinVer.nsh
${StrLoc}
${StrCase}

!define GAME "GTA San Andreas - The Definitive Edition"
!define STEAM_APP 1547000
!define OWN_KEY "Software\samp-de"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\samp-de"
!define LAUNCHER_KEY "Software\open\Open Multiplayer Launcher"
!define KEPT_DLL "version.dll.before-samp-de"
!define UNINSTALLER "samp-de-uninstall.exe"
; SanAndreas.exe builds samp-de was made for (SHA-256).
!define KNOWN_GAME_STEAM "63e633bb51c35fe35ca98f503b62e7ddb8403abe4c9d501cfa9162892453846f"

!ifdef TEST
  RequestExecutionLevel user
  !define REG_ROOT HKCU
!else
  RequestExecutionLevel admin
  !define REG_ROOT HKLM
!endif

!ifdef SIGN_COMMAND
  !finalize '${SIGN_COMMAND}'
  !uninstfinalize '${SIGN_COMMAND}'
!endif

Name "samp-de ${VERSION}"
OutFile "${OUTFILE}"
BrandingText "samp-de ${VERSION}"
InstallDir ""
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "${VERSION4}"
VIAddVersionKey /LANG=0 "ProductName" "samp-de"
VIAddVersionKey /LANG=0 "FileDescription" "samp-de ${VERSION} setup"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" "samp-de"

Var GameWin64    ; the folder with SanAndreas.exe
Var LauncherExe  ; the open.mp launcher once it is installed, "" while it is not

; ---------------------------------------------------------------------------------------------------------------
; Pages

; The pictures: page.png and head.png beside this file, turned into bitmaps by build.ps1.
!define MUI_WELCOMEFINISHPAGE_BITMAP "${ART}\page-100.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "${ART}\head-100.bmp"
!define MUI_HEADERIMAGE_UNBITMAP "${ART}\head-100.bmp"
!define MUI_CUSTOMFUNCTION_GUIINIT PickPictures

!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "$(welcomeTitle)"
!define MUI_WELCOMEPAGE_TEXT "$(welcomeText)"
!insertmacro MUI_PAGE_WELCOME
!ifdef LAUNCHER_SETUP
  !insertmacro MUI_PAGE_COMPONENTS
!endif
!define MUI_DIRECTORYPAGE_TEXT_TOP "$(dirTop)"
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "$(dirDest)"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE DirLeave
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TEXT "$(finishText)"
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "$(runLauncher)"
!define MUI_FINISHPAGE_RUN_FUNCTION RunLauncher
!define MUI_PAGE_CUSTOMFUNCTION_SHOW FinishShow
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; ---------------------------------------------------------------------------------------------------------------
; Texts: one file for each language, all of them named after it. The setup takes the one of Windows. The first here is
; what everybody without a language of their own gets, see PickLanguage for the exceptions.
!include "lang\en.nsh"
!include "lang\ru.nsh"
!include "lang\uk.nsh"
!include "lang\de.nsh"
!include "lang\fr.nsh"
!include "lang\it.nsh"
!include "lang\es.nsh"
!include "lang\pt-BR.nsh"
!include "lang\pl.nsh"
!include "lang\ja.nsh"
!include "lang\ko.nsh"
!include "lang\zh-Hans.nsh"
!include "lang\zh-Hant.nsh"
!include "lang\th.nsh"
!include "lang\lt.nsh"
!include "lang\sr.nsh"
!include "lang\id.nsh"
!include "lang\ro.nsh"
!include "lang\tr.nsh"
!include "lang\vi.nsh"

; Windows in Belarusian: Russian is nearer than English. In Hong Kong and Macao Chinese is written as in Taiwan.
!macro PickLanguage
  System::Call 'kernel32::GetUserDefaultUILanguage() i .r0'
  ${If} $0 = 0x0C04
  ${OrIf} $0 = 0x1404
    StrCpy $LANGUAGE ${LANG_TRADCHINESE}
  ${EndIf}
  IntOp $0 $0 & 0x3FF
  ${If} $0 = 0x23
    StrCpy $LANGUAGE ${LANG_RUSSIAN}
  ${EndIf}
!macroend

; ---------------------------------------------------------------------------------------------------------------
; Checks, for setup and for the uninstaller

; Is SanAndreas.exe running? $0 = 1 when it is. tasklist's CSV line of it starts with a quote; its message that
; there is none, in the language of Windows, does not.
!macro GameFunctions prefix
Function ${prefix}GameRunning
  nsExec::ExecToStack '"$SYSDIR\tasklist.exe" /NH /FO CSV /FI "IMAGENAME eq SanAndreas.exe"'
  Pop $0
  Pop $1
  StrCpy $2 0
  skip:
  StrCpy $3 $1 1 $2
  ${If} $3 == "$\r"
  ${OrIf} $3 == "$\n"
  ${OrIf} $3 == " "
    IntOp $2 $2 + 1
    Goto skip
  ${EndIf}
  ${If} $3 == '"'
    StrCpy $0 1
  ${Else}
    StrCpy $0 0
  ${EndIf}
FunctionEnd

; Waits for the player to close the game; Abort when they cancel.
Function ${prefix}WaitForGameClosed
  retry:
  Call ${prefix}GameRunning
  ${If} $0 == 1
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(gameRunning)" /SD IDCANCEL IDRETRY retry
    Abort
  ${EndIf}
FunctionEnd

; $0: a DLL -> $0 = 1 when it is a samp-de client: it carries the client's pictures (RCDATA 101 and 103). Looked at
; in a copy, as data, so that nothing of it runs and the game's file stays free.
Function ${prefix}IsClient
  StrCpy $3 0
  Delete "$PLUGINSDIR\probe.dll"
  CopyFiles /SILENT "$0" "$PLUGINSDIR\probe.dll"
  System::Call 'kernel32::LoadLibraryExW(w "$PLUGINSDIR\probe.dll", p 0, i 0x22) p .r1'  ; as data and image resource
  ${If} $1 P<> 0
    System::Call 'kernel32::FindResourceW(p r1, p 101, p 10) p .r2'
    ${If} $2 P<> 0
      System::Call 'kernel32::FindResourceW(p r1, p 103, p 10) p .r2'
      ${If} $2 P<> 0
        StrCpy $3 1
      ${EndIf}
    ${EndIf}
    System::Call 'kernel32::FreeLibrary(p r1)'
  ${EndIf}
  Delete "$PLUGINSDIR\probe.dll"
  StrCpy $0 $3
FunctionEnd
!macroend
!insertmacro GameFunctions ""
!insertmacro GameFunctions "un."

; $0: a file -> $0: its SHA-256 in lower case, "" when it cannot be had. certutil comes with every Windows.
Function FileSha256
  nsExec::ExecToStack '"$SYSDIR\certutil.exe" -hashfile "$0" SHA256'
  Pop $1
  Pop $2
  StrCpy $0 ""
  ${If} $1 != 0
    Return
  ${EndIf}
  ; The hash is the second line; older Windows prints its bytes apart.
  ${StrLoc} $3 $2 "$\n" ">"
  ${If} $3 == ""
    Return
  ${EndIf}
  IntOp $3 $3 + 1
  StrCpy $2 $2 "" $3
  ${StrLoc} $3 $2 "$\r" ">"
  ${If} $3 != ""
    StrCpy $2 $2 $3
  ${EndIf}
  ${WordReplace} $2 " " "" "+" $2
  ${StrCase} $0 $2 "L"
  StrLen $3 $0
  ${If} $3 != 64
    StrCpy $0 ""
  ${EndIf}
FunctionEnd

; $INSTDIR as given: the game's own folder, its Gameface folder or its Win64 folder. Sets $GameWin64 and turns
; $INSTDIR into the game's own folder; $GameWin64 = "" when the game is not there.
Function ResolveGame
  StrCpy $GameWin64 ""
  ${If} ${FileExists} "$INSTDIR\Gameface\Binaries\Win64\SanAndreas.exe"
    StrCpy $GameWin64 "$INSTDIR\Gameface\Binaries\Win64"
  ${ElseIf} ${FileExists} "$INSTDIR\Binaries\Win64\SanAndreas.exe"
    StrCpy $GameWin64 "$INSTDIR\Binaries\Win64"
    ${GetParent} $INSTDIR $INSTDIR
  ${ElseIf} ${FileExists} "$INSTDIR\SanAndreas.exe"
    StrCpy $GameWin64 $INSTDIR
    ${GetParent} $INSTDIR $INSTDIR
    ${GetParent} $INSTDIR $INSTDIR
    ${GetParent} $INSTDIR $INSTDIR
  ${EndIf}
FunctionEnd

; Where the game is: the last install of samp-de, Steam's entry for it, Steam's own library, the usual folders.
!macro TryGameDir dir
  ${If} ${FileExists} "${dir}\Gameface\Binaries\Win64\SanAndreas.exe"
    StrCpy $INSTDIR "${dir}"
    Return
  ${EndIf}
!macroend
Function FindGame
  ReadRegStr $0 ${REG_ROOT} "${OWN_KEY}" "GamePath"
  ${If} $0 != ""
    !insertmacro TryGameDir "$0"
  ${EndIf}
  SetRegView 64
  ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App ${STEAM_APP}" "InstallLocation"
  SetRegView 32
  ${If} $0 == ""
    ReadRegStr $0 HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App ${STEAM_APP}" "InstallLocation"
  ${EndIf}
  ${If} $0 != ""
    !insertmacro TryGameDir "$0"
  ${EndIf}
  ReadRegStr $0 HKCU "Software\Valve\Steam" "SteamPath"
  ${If} $0 != ""
    ${WordReplace} $0 "/" "\" "+" $0
    !insertmacro TryGameDir "$0\steamapps\common\${GAME}"
  ${EndIf}
  !insertmacro TryGameDir "$PROGRAMFILES64\Rockstar Games\${GAME}"
  !insertmacro TryGameDir "$PROGRAMFILES64\Rockstar Games\GTA San Andreas - Definitive Edition"
  !insertmacro TryGameDir "$PROGRAMFILES64\Epic Games\GTA San Andreas - The Definitive Edition"
  !insertmacro TryGameDir "$PROGRAMFILES32\Steam\steamapps\common\${GAME}"
  StrCpy $INSTDIR "$PROGRAMFILES64\Rockstar Games\${GAME}"
FunctionEnd

; The build of the game: a known one goes on, another one only when the player wants it.
Function CheckGameBuild
  StrCpy $0 "$GameWin64\SanAndreas.exe"
  Call FileSha256
  ${If} $0 == "${KNOWN_GAME_STEAM}"
    StrCpy $R8 "$(buildKnown)"
    Return
  ${EndIf}
  StrCpy $R8 "$(buildOther) $0"
  MessageBox MB_YESNO|MB_ICONEXCLAMATION|MB_DEFBUTTON2 "$(unknownBuild)" /SD IDYES IDYES go_on
  Abort
  go_on:
FunctionEnd

Function .onInit
  !insertmacro PickLanguage
  !ifndef TEST
    ${IfNot} ${RunningX64}
    ${OrIfNot} ${AtLeastWin10}
      MessageBox MB_ICONSTOP "$(needWin10x64)" /SD IDOK
      Abort
    ${EndIf}
  !endif
  System::Call 'kernel32::CreateMutexW(p 0, i 0, w "samp-de-setup") p .r1 ?e'
  Pop $0
  ${If} $0 = 183  ; ERROR_ALREADY_EXISTS
    MessageBox MB_ICONEXCLAMATION "$(alreadyRunning)" /SD IDOK
    Abort
  ${EndIf}
  InitPluginsDir
  ${If} $INSTDIR == ""
    Call FindGame
  ${EndIf}
FunctionEnd

Function DirLeave
  Call ResolveGame
  ${If} $GameWin64 == ""
    MessageBox MB_ICONEXCLAMATION "$(noGameHere)" /SD IDOK
    Abort
  ${EndIf}
  Call CheckGameBuild
  Call WaitForGameClosed
FunctionEnd

; ---------------------------------------------------------------------------------------------------------------
; Install

Section "$(secClient)" SecClient
  SectionIn RO
  ; Silent installs have no pages: the same checks here.
  Call ResolveGame
  ${If} $GameWin64 == ""
    MessageBox MB_ICONSTOP "$(noGameHere)" /SD IDOK
    Abort
  ${EndIf}
  DetailPrint "$(detailGame) $INSTDIR"
  ${If} $R8 == ""
    Call CheckGameBuild
  ${EndIf}
  DetailPrint "$(detailBuild) $R8"
  Call WaitForGameClosed

  ClearErrors
  FileOpen $0 "$GameWin64\samp-de.setup-test" w
  ${If} ${Errors}
    MessageBox MB_ICONSTOP "$(cannotWrite)" /SD IDOK
    Abort
  ${EndIf}
  FileClose $0
  Delete "$GameWin64\samp-de.setup-test"

  ; The client, checked before it goes anywhere.
  SetOutPath "$PLUGINSDIR"
  File "/oname=client.dll" "${CLIENT_DLL}"
  StrCpy $0 "$PLUGINSDIR\client.dll"
  Call FileSha256
  ${If} $0 == ""
    ${GetSize} "$PLUGINSDIR" "/M=client.dll /S=0B /G=0" $0 $1 $2
    ${If} $0 != ${CLIENT_SIZE}
      MessageBox MB_ICONSTOP "$(damagedSetup)" /SD IDOK
      Abort
    ${EndIf}
  ${ElseIf} $0 != "${CLIENT_SHA256}"
    MessageBox MB_ICONSTOP "$(damagedSetup)" /SD IDOK
    Abort
  ${EndIf}

  ; What is in its place now: a client of ours, or another mod's version.dll to keep.
  StrCpy $R1 0
  ${If} ${FileExists} "$GameWin64\version.dll"
    StrCpy $0 "$GameWin64\version.dll"
    Call IsClient
    StrCpy $R1 $0
    ${If} $R1 == 1
      DetailPrint "$(detailUpdate)"
    ${ElseIfNot} ${FileExists} "$GameWin64\${KEPT_DLL}"
      DetailPrint "$(detailKeep)"
      CopyFiles /SILENT "$GameWin64\version.dll" "$GameWin64\${KEPT_DLL}"
      ${IfNot} ${FileExists} "$GameWin64\${KEPT_DLL}"
        MessageBox MB_ICONSTOP "$(cannotKeep)" /SD IDOK
        Abort
      ${EndIf}
      MessageBox MB_ICONINFORMATION "$(keptOther)" /SD IDOK
    ${EndIf}
  ${EndIf}

  ; Written beside, then put in place.
  Delete "$GameWin64\version.dll.new"
  CopyFiles /SILENT "$PLUGINSDIR\client.dll" "$GameWin64\version.dll.new"
  Delete "$GameWin64\version.dll"
  ${If} ${FileExists} "$GameWin64\version.dll"
    Delete "$GameWin64\version.dll.new"
    MessageBox MB_ICONSTOP "$(inUse)" /SD IDOK
    Abort
  ${EndIf}
  Rename "$GameWin64\version.dll.new" "$GameWin64\version.dll"

  ; An antivirus takes such files away right after they are written: look again a moment later.
  Sleep 1500
  StrCpy $0 "$GameWin64\version.dll"
  Call FileSha256
  ${If} $0 == ""
    ${GetSize} "$GameWin64" "/M=version.dll /S=0B /G=0" $0 $1 $2
    StrCpy $0 "size $0"
    StrCpy $1 "size ${CLIENT_SIZE}"
  ${Else}
    StrCpy $1 "${CLIENT_SHA256}"
  ${EndIf}
  ${If} $0 != $1
    Delete "$GameWin64\version.dll"
    ${If} ${FileExists} "$GameWin64\${KEPT_DLL}"
    ${AndIf} $R1 != 1
      Rename "$GameWin64\${KEPT_DLL}" "$GameWin64\version.dll"
    ${EndIf}
    MessageBox MB_ICONSTOP "$(verifyFailed)" /SD IDOK
    Abort
  ${EndIf}
  DetailPrint "$(detailVerified)"

  ; The release this client is, for the launcher's updates.
  FileOpen $0 "$GameWin64\samp-de.version" w
  FileWrite $0 "v${VERSION}"
  FileClose $0

  WriteUninstaller "$GameWin64\${UNINSTALLER}"
  WriteRegStr ${REG_ROOT} "${OWN_KEY}" "GamePath" "$INSTDIR"
  WriteRegStr ${REG_ROOT} "${OWN_KEY}" "Version" "${VERSION}"
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "DisplayName" "$(displayName)"
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "Publisher" "samp-de"
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "URLInfoAbout" "https://github.com/PainFrenemy2/samp-definitive-edition"
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "InstallLocation" "$GameWin64"
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "UninstallString" '"$GameWin64\${UNINSTALLER}"'
  WriteRegStr ${REG_ROOT} "${UNINST_KEY}" "QuietUninstallString" '"$GameWin64\${UNINSTALLER}" /S'
  WriteRegDWORD ${REG_ROOT} "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD ${REG_ROOT} "${UNINST_KEY}" "NoRepair" 1
  WriteRegDWORD ${REG_ROOT} "${UNINST_KEY}" "EstimatedSize" 6000
SectionEnd

!ifdef LAUNCHER_SETUP
Section "$(secLauncher)" SecLauncher
  DetailPrint "$(detailLauncher)"
  SetOutPath "$PLUGINSDIR"
  File "/oname=omp-launcher-setup.exe" "${LAUNCHER_SETUP}"
  ExecWait '"$PLUGINSDIR\omp-launcher-setup.exe" /S' $0
  ReadRegStr $1 HKLM "${LAUNCHER_KEY}" ""
  ${If} $0 != 0
  ${OrIf} $1 == ""
  ${OrIfNot} ${FileExists} "$1\omp-launcher.exe"
    MessageBox MB_ICONEXCLAMATION "$(launcherFailed)" /SD IDOK
    Return
  ${EndIf}
  StrCpy $LauncherExe "$1\omp-launcher.exe"
  DetailPrint "$(detailLauncherDone) $1"
SectionEnd
!endif

!ifdef LAUNCHER_SETUP
  !insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecClient} $(descClient)
    !insertmacro MUI_DESCRIPTION_TEXT ${SecLauncher} $(descLauncher)
  !insertmacro MUI_FUNCTION_DESCRIPTION_END
!endif

; The launcher from an earlier install counts too; without one there is nothing to start.
; Windows stretches a picture without smoothing it: a display with a larger scale gets larger pictures.
!macro PICTURES PERCENT
  File "/oname=$PLUGINSDIR\modern-wizard.bmp" "${ART}\page-${PERCENT}.bmp"
  File "/oname=$PLUGINSDIR\modern-header.bmp" "${ART}\head-${PERCENT}.bmp"
  SetBrandingImage /IMGID=1046 /RESIZETOFIT "$PLUGINSDIR\modern-header.bmp"
!macroend
Function PickPictures
  Push $0
  Push $1
  System::Call 'user32::GetDC(p 0) p .r0'
  System::Call 'gdi32::GetDeviceCaps(p r0, i 88) i .r1'
  System::Call 'user32::ReleaseDC(p 0, p r0)'
  ${If} $1 >= 168
    !insertmacro PICTURES 200
  ${ElseIf} $1 >= 132
    !insertmacro PICTURES 150
  ${ElseIf} $1 >= 108
    !insertmacro PICTURES 125
  ${EndIf}
  Pop $1
  Pop $0
FunctionEnd

Function FinishShow
  ${If} $LauncherExe == ""
    ReadRegStr $1 HKLM "${LAUNCHER_KEY}" ""
    ${If} $1 != ""
    ${AndIf} ${FileExists} "$1\omp-launcher.exe"
      StrCpy $LauncherExe "$1\omp-launcher.exe"
    ${EndIf}
  ${EndIf}
  ${If} $LauncherExe == ""
    ShowWindow $mui.FinishPage.Run 0
    ${NSD_Uncheck} $mui.FinishPage.Run
  ${EndIf}
FunctionEnd

; Started by Explorer, so that it runs as the player and not with this setup's administrator rights.
Function RunLauncher
  ${If} $LauncherExe != ""
    Exec '"$WINDIR\explorer.exe" "$LauncherExe"'
  ${EndIf}
FunctionEnd

; ---------------------------------------------------------------------------------------------------------------
; Uninstall: the client goes, another mod's version.dll comes back, the player's settings and logs stay.

Function un.onInit
  !insertmacro PickLanguage
  InitPluginsDir
FunctionEnd

Section "Uninstall"
  Call un.WaitForGameClosed
  ${If} ${FileExists} "$INSTDIR\version.dll"
    StrCpy $0 "$INSTDIR\version.dll"
    Call un.IsClient
    ${If} $0 == 1
      Delete "$INSTDIR\version.dll"
    ${EndIf}
  ${EndIf}
  ${If} ${FileExists} "$INSTDIR\${KEPT_DLL}"
  ${AndIfNot} ${FileExists} "$INSTDIR\version.dll"
    Rename "$INSTDIR\${KEPT_DLL}" "$INSTDIR\version.dll"
    DetailPrint "$(unRestored)"
  ${EndIf}
  Delete "$INSTDIR\samp-de.version"
  Delete "$INSTDIR\version.dll.new"
  ; samp-de's mods: SA-MP's script and population (on or off), the pictures of SA-MP's objects
  Delete "$INSTDIR\..\..\Content\Paks\~mods\zzz_sampde_world_P.pak"
  Delete "$INSTDIR\..\..\Content\Paks\~mods\zzz_sampde_world_P.pak.off"
  Delete "$INSTDIR\..\..\Content\Paks\~mods\zzz_sampde_world_P.pak.new"
  Delete "$INSTDIR\..\..\Content\Paks\~mods\zzz_sampde_textures_P.pak"
  Delete "$INSTDIR\${UNINSTALLER}"
  DeleteRegKey ${REG_ROOT} "${UNINST_KEY}"
  DeleteRegKey ${REG_ROOT} "${OWN_KEY}"
  DetailPrint "$(unRemoved)"
SectionEnd
