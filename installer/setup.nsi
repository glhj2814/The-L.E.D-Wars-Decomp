; One setup program: the launcher, the build tools that are missing (only if the player agrees), and the game, made from the player's own copy.
; makensis -DPACKAGE=folder of the release package -DVERSION=v0.1.0-alpha -DOUT=file.exe installer\setup.nsi
Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include nsDialogs.nsh
!include FileFunc.nsh
!define NAME "The L.E.D. Wars HD Remaster"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LEDWarsHDRemaster"
Name "${NAME}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\LED Wars HD Remaster"
InstallDirRegKey HKCU "${KEY}" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ShowInstDetails show
Var Game
Var Renderer
Var Attrition
Var Missing
Var Get
Var hGame
Var hRender
Var hWoa
Var hGet
!define MUI_WELCOMEPAGE_TEXT "This sets up the launcher and then makes the game on this PC from your own copy of The L.E.D. Wars (LED.exe, version 1.15b).$\r$\n$\r$\nNo game files are included. This is an alpha and an unofficial fan project."
!define MUI_FINISHPAGE_RUN "$INSTDIR\ledwars-launcher.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open the launcher"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${PACKAGE}\LICENSE.md"
!insertmacro MUI_PAGE_DIRECTORY
Page custom GamePage GameLeave
Page custom ToolsPage ToolsLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!define PS '"$SYSDIR\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\setup.ps1"'

Function .onInit
  InitPluginsDir
  File "/oname=$PLUGINSDIR\setup.ps1" "setup.ps1"
  StrCpy $Renderer d3d11
  StrCpy $Attrition yes
  StrCpy $Get 0
  ${GetParameters} $0
  ${GetOptions} $0 "/GAME=" $Game
  ${GetOptions} $0 "/RENDERER=" $1
  ${If} $1 != ""
    StrCpy $Renderer $1
  ${EndIf}
  ClearErrors
  ${GetOptions} $0 "/NOWOA" $1
  ${IfNot} ${Errors}
    StrCpy $Attrition no
  ${EndIf}
  ClearErrors
  ${GetOptions} $0 "/GETTOOLS" $1
  ${IfNot} ${Errors}
    StrCpy $Get 1
  ${EndIf}
FunctionEnd

Function GamePage
  !insertmacro MUI_HEADER_TEXT "Your copy of the game" "The folder that holds LED.exe. The finished game goes there too."
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateDirRequest} 0 0 75% 13u "$Game"
  Pop $hGame
  ${NSD_CreateBrowseButton} 78% 0 22% 13u "Browse..."
  Pop $0
  ${NSD_OnClick} $0 Browse
  ${NSD_CreateLabel} 0 26u 100% 10u "Draw the game with:"
  Pop $0
  ${NSD_CreateDropList} 0 38u 60% 60u ""
  Pop $hRender
  ${NSD_CB_AddString} $hRender "Direct3D 11 (recommended)"
  ${NSD_CB_AddString} $hRender "Direct3D 12"
  ${NSD_CB_AddString} $hRender "OpenGL 4.3"
  ${NSD_CB_SelectString} $hRender "Direct3D 11 (recommended)"
  ${NSD_CreateCheckbox} 0 62u 100% 12u "Include War of Attrition, the extra mode with huge maps"
  Pop $hWoa
  ${NSD_Check} $hWoa
  ${NSD_CreateLabel} 0 84u 100% 30u "You can change both later in the launcher, by building the game again. Leave the folder empty to install only the launcher."
  Pop $0
  nsDialogs::Show
FunctionEnd
Function Browse
  nsDialogs::SelectFolderDialog "The folder that holds LED.exe" "$Game"
  Pop $0
  ${If} $0 != error
    ${NSD_SetText} $hGame $0
  ${EndIf}
FunctionEnd
Function GameLeave
  ${NSD_GetText} $hGame $Game
  ${NSD_GetText} $hRender $0
  StrCpy $Renderer d3d11
  ${If} $0 == "Direct3D 12"
    StrCpy $Renderer d3d12
  ${ElseIf} $0 == "OpenGL 4.3"
    StrCpy $Renderer opengl
  ${EndIf}
  ${NSD_GetState} $hWoa $0
  StrCpy $Attrition no
  ${If} $0 == ${BST_CHECKED}
    StrCpy $Attrition yes
  ${EndIf}
  ${If} $Game != ""
  ${AndIfNot} ${FileExists} "$Game\LED.exe"
    MessageBox MB_OK|MB_ICONEXCLAMATION "There is no LED.exe in this folder."
    Abort
  ${EndIf}
FunctionEnd

Function ToolsPage
  ${If} $Game == ""
    Abort
  ${EndIf}
  nsExec::Exec '${PS} -Do check'
  Pop $Missing
  ${If} $Missing == 0
    Abort
  ${EndIf}
  !insertmacro MUI_HEADER_TEXT "Tools that are still missing" "They turn your copy into the new game. Nothing is downloaded unless you agree."
  nsDialogs::Create 1018
  Pop $0
  StrCpy $1 ""
  IntOp $2 $Missing & 1
  ${If} $2 <> 0
    StrCpy $1 "Python 3.12, from python.org, about 26 MB (PSF licence)$\r$\n"
  ${EndIf}
  IntOp $2 $Missing & 2
  ${If} $2 <> 0
    StrCpy $1 "$1Visual Studio 2022 Build Tools with C++, from Microsoft, several GB. Windows will ask for permission. Microsoft's licence terms: visualstudio.microsoft.com/license-terms$\r$\n"
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 62u "$1The small Python package capstone (BSD licence), from pypi.org.$\r$\n$\r$\nThese stay on the PC when you remove the game, and can be removed in the Windows settings."
  Pop $0
  ${NSD_CreateCheckbox} 0 70u 100% 20u "Download and install these. I accept their licence terms."
  Pop $hGet
  ${NSD_CreateLabel} 0 96u 100% 24u "Without them only the launcher is installed. It can build the game later."
  Pop $0
  nsDialogs::Show
FunctionEnd
Function ToolsLeave
  ${NSD_GetState} $hGet $0
  StrCpy $Get 0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $Get 1
  ${EndIf}
FunctionEnd

Section
  SetOutPath "$INSTDIR"
  File /r "${PACKAGE}\*.*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortcut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\ledwars-launcher.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "${NAME}"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\ledwars-launcher.exe"
  WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  ${If} $Game == ""
    Return
  ${EndIf}
  ${IfNot} ${FileExists} "$INSTDIR\userdata\launcher.ini"
    CreateDirectory "$INSTDIR\userdata"
    FileOpen $0 "$INSTDIR\userdata\launcher.ini" w
    StrCpy $1 "game=$Game$\r$\n"
    System::Call 'kernel32::WideCharToMultiByte(i 65001, i 0, w r1, i -1, m .r2, i ${NSIS_MAX_STRLEN}, p 0, p 0) i .r3'
    FileWrite $0 $2
    FileClose $0
  ${EndIf}
  nsExec::Exec '${PS} -Do check'
  Pop $Missing
  ${If} $Missing != 0
    ${If} $Get == 0
      DetailPrint "The game was not built: tools are missing. The launcher can build it later."
      SetErrorLevel 3
      Return
    ${EndIf}
    DetailPrint "Getting the missing tools. This can take a while."
    nsExec::ExecToLog '${PS} -Do get'
    Pop $0
    ${If} $0 != 0
      SetErrorLevel 4
      MessageBox MB_OK|MB_ICONEXCLAMATION "The tools could not be installed, so the game was not built. The launcher is installed and tells you what is missing." /SD IDOK
      Return
    ${EndIf}
  ${EndIf}
  DetailPrint "Making the game from your copy. This takes a few minutes."
  nsExec::ExecToLog '${PS} -Do build -App "$INSTDIR" -Game "$Game" -Renderer $Renderer -Attrition $Attrition'
  Pop $0
  ${If} $0 != 0
    SetErrorLevel 5
    MessageBox MB_OK|MB_ICONEXCLAMATION "The game could not be built. The list behind this message says why. The launcher is installed, and you can try again on its page Build the game." /SD IDOK
  ${EndIf}
SectionEnd

Section Uninstall
  ; saves and settings in "userdata", and the game folder, are the player's: they stay
  RMDir /r "$INSTDIR\source"
  RMDir /r "$INSTDIR\tools"
  Delete "$INSTDIR\ledwars-launcher.exe"
  Delete "$INSTDIR\ledwars-smk.dll"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\LICENSE.md"
  Delete "$INSTDIR\battle_sounds.txt"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\${NAME}.lnk"
  DeleteRegKey HKCU "${KEY}"
SectionEnd
