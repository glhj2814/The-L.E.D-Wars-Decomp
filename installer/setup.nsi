; One setup program: the launcher, the build tools that are missing (only if the player agrees), and the game, made from the player's own copy.
; makensis -DPACKAGE=folder of the release package -DVERSION=v0.1.0-alpha -DOUT=file.exe installer\setup.nsi
Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include nsDialogs.nsh
!include FileFunc.nsh
!include TextFunc.nsh
!define NAME "The L.E.D. Wars HD Remaster"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LEDWarsHDRemaster"
Name "${NAME}"
OutFile "${OUT}"
BrandingText " "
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
; The look. The setup program holds no picture of the game: the launcher, unpacked to a temporary folder, finds the player's copy and paints
; the logo, the soldier and the metal buttons from it on this PC. Without a copy the same colours are used, plain.
!define BG 0E0C0A
!define GOLD FFC646
!define TEXT ECE6DA
!define MUI_BGCOLOR ${BG}
!define MUI_TEXTCOLOR ${GOLD}
!tempfile JOBS
!delfile "${JOBS}"
!system '"$%ComSpec%" /u /c "(echo ${JOBS}.head.bmp^|150^|57^|head^|&echo ${JOBS}.side.bmp^|164^|314^|side^|)>"${JOBS}""'
!system 'start /wait "" "${PACKAGE}\ledwars-launcher.exe" --game none --paint "${JOBS}"'
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "${JOBS}.head.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${JOBS}.side.bmp"
!define MUI_LICENSEPAGE_BGCOLOR ${BG}
!define MUI_INSTFILESPAGE_COLORS "${GOLD} ${BG}"
!define MUI_INSTFILESPAGE_PROGRESSBAR "colored smooth"
!define MUI_CUSTOMFUNCTION_GUIINIT Dress
!define MUI_WELCOMEPAGE_TEXT "This sets up the launcher and then makes the game on this PC from your own copy of The L.E.D. Wars (LED.exe, version 1.15b).$\r$\n$\r$\nNo game files are included. This is an alpha and an unofficial fan project."
!define MUI_FINISHPAGE_RUN "$INSTDIR\ledwars-launcher.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open the launcher"
!define MUI_PAGE_CUSTOMFUNCTION_SHOW ShowWelcome
!insertmacro MUI_PAGE_WELCOME
Page custom GamePage GameLeave
!define MUI_PAGE_CUSTOMFUNCTION_SHOW ShowLicense
!insertmacro MUI_PAGE_LICENSE "${PACKAGE}\LICENSE.md"
!define MUI_PAGE_CUSTOMFUNCTION_SHOW ShowPage
!insertmacro MUI_PAGE_DIRECTORY
Page custom ToolsPage ToolsLeave
!define MUI_PAGE_CUSTOMFUNCTION_SHOW ShowFiles
!insertmacro MUI_PAGE_INSTFILES
!define MUI_PAGE_CUSTOMFUNCTION_SHOW ShowFinish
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
  File "/oname=$PLUGINSDIR\look.exe" "${PACKAGE}\ledwars-launcher.exe"
  ${GetParameters} $0
  ${GetOptions} $0 "/GAME=" $Game
  ${If} $Game == ""        ; next to this program, or where it was the last time
    ${If} ${FileExists} "$EXEDIR\LED.exe"
      StrCpy $Game $EXEDIR
    ${Else}
      ClearErrors
      FileOpen $1 "$INSTDIR\userdata\launcher.ini" r
      ${IfNot} ${Errors}
        FileRead $1 $2
        FileClose $1
        StrCpy $3 $2 5
        ${If} $3 == "game="
          ${TrimNewLines} $2 $2
          StrCpy $2 $2 "" 5
          ${If} ${FileExists} "$2\LED.exe"
            StrCpy $Game $2
          ${EndIf}
        ${EndIf}
      ${EndIf}
    ${EndIf}
  ${EndIf}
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

; ---- painting ----
Var hJobs
Var hInner
Var hBrowse
!macro Job path w h kind word
  FileWriteUTF16LE $hJobs "$PLUGINSDIR\${path}|${w}|${h}|${kind}|${word}$\r$\n"
!macroend
!macro Size ctl w h      ; in pixels
  System::Call '*(i, i, i, i) p .r9'
  System::Call 'user32::GetClientRect(p ${ctl}, p r9)'
  System::Call '*$9(i, i, i .r${w}, i .r${h})'
  System::Free $9
!macroend
!macro Picture ctl file
  System::Call 'user32::LoadImageW(p 0, w "$PLUGINSDIR\${file}", i 0, i 0, i 0, i 0x10) p .r9'
  ${If} $9 P<> 0
    SendMessage ${ctl} 0x172 0 $9
  ${EndIf}
!macroend
!macro Metal ctl file     ; a button that shows a picture instead of its word
  System::Call 'uxtheme::SetWindowTheme(p ${ctl}, w " ", w " ")'
  System::Call 'user32::GetWindowLongW(p ${ctl}, i -16) i .r8'
  IntOp $8 $8 | 0x8080     ; BS_BITMAP, BS_FLAT
  System::Call 'user32::SetWindowLongW(p ${ctl}, i -16, i r8)'
  System::Call 'user32::LoadImageW(p 0, w "$PLUGINSDIR\${file}", i 0, i 0, i 0, i 0x10) p .r9'
  SendMessage ${ctl} 0xF7 0 $9
  !insertmacro Size ${ctl} 8 9
  IntOp $8 $8 - 2          ; without the border that Windows draws
  IntOp $9 $9 - 2
  System::Call 'gdi32::CreateRectRgn(i 2, i 2, i r8, i r9) p .r9'
  System::Call 'user32::SetWindowRgn(p ${ctl}, p r9, i 1)'
!macroend
Function RunJobs
  StrCpy $0 $Game
  ${If} $0 == ""
    StrCpy $0 none
  ${EndIf}
  ExecWait '"$PLUGINSDIR\look.exe" --game "$0" --paint "$PLUGINSDIR\jobs.txt"'
FunctionEnd
Function Paint
  Push $0
  Push $1
  Push $2
  Push $3
  Push $4
  Push $5
  Push $6
  Push $8
  Push $9
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Size $1 2 3
  IntOp $6 $2 * 219        ; the first page's picture is 109 units wide where a button is 50
  IntOp $6 $6 / 100
  IntOp $8 $3 * 1386       ; and 193 high where a button is 14
  IntOp $8 $8 / 100
  IntOp $2 $2 - 1
  IntOp $3 $3 - 1
  GetDlgItem $1 $HWNDPARENT 1046
  !insertmacro Size $1 4 5
  Delete "$PLUGINSDIR\*.bmp"
  FileOpen $hJobs "$PLUGINSDIR\jobs.txt" w
  FileWriteWord $hJobs 0xFEFF
  !insertmacro Job next.bmp $2 $3 button Next
  !insertmacro Job back.bmp $2 $3 button Back
  !insertmacro Job cancel.bmp $2 $3 button Cancel
  !insertmacro Job install.bmp $2 $3 button Install
  !insertmacro Job agree.bmp $2 $3 button "I agree"
  !insertmacro Job finish.bmp $2 $3 button Finish
  !insertmacro Job head.bmp $4 $5 head ""
  !insertmacro Job side.bmp $6 $8 side ""
  FileClose $hJobs
  Call RunJobs
  ClearErrors
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Metal $1 next.bmp
  GetDlgItem $1 $HWNDPARENT 2
  !insertmacro Metal $1 cancel.bmp
  GetDlgItem $1 $HWNDPARENT 3
  !insertmacro Metal $1 back.bmp
  GetDlgItem $1 $HWNDPARENT 1046
  !insertmacro Picture $1 head.bmp
  Pop $9
  Pop $8
  Pop $6
  Pop $5
  Pop $4
  Pop $3
  Pop $2
  Pop $1
  Pop $0
FunctionEnd
Function Browser          ; the button in $1 has a size of its own
  !insertmacro Size $1 2 3
  IntOp $2 $2 - 1
  IntOp $3 $3 - 1
  FileOpen $hJobs "$PLUGINSDIR\jobs.txt" w
  FileWriteWord $hJobs 0xFEFF
  !insertmacro Job browse.bmp $2 $3 button Browse
  FileClose $hJobs
  Call RunJobs
  !insertmacro Metal $1 browse.bmp
FunctionEnd
Function Dress            ; the window itself, once
  SetCtlColors $HWNDPARENT ${TEXT} ${BG}
  GetDlgItem $0 $HWNDPARENT 1028     ; the small text at the bottom, twice, and two white lines
  ShowWindow $0 0
  GetDlgItem $0 $HWNDPARENT 1256
  EnableWindow $0 1
  SetCtlColors $0 887F73 ${BG}
  GetDlgItem $0 $HWNDPARENT 1035
  ShowWindow $0 0
  GetDlgItem $0 $HWNDPARENT 1036
  ShowWindow $0 0
  StrCpy $1 1
  System::Call 'dwmapi::DwmSetWindowAttribute(p $HWNDPARENT, i 20, *i r1, i 4)'
  Call Paint
FunctionEnd
Function Dark             ; every control of the page
  FindWindow $hInner "#32770" "" $HWNDPARENT
  SetCtlColors $hInner ${TEXT} ${BG}
  StrCpy $1 0
  ${Do}
    FindWindow $1 "" "" $hInner $1
    ${If} $1 P= 0
      ${ExitDo}
    ${EndIf}
    System::Call 'uxtheme::SetWindowTheme(p r1, w " ", w " ")'
    SetCtlColors $1 ${TEXT} ${BG}
    System::Call 'user32::GetWindowLongW(p r1, i -20) i .r2'
    IntOp $3 $2 & 0x200
    ${If} $3 <> 0          ; a thin edge instead of the thick white one
      IntOp $2 $2 ^ 0x20200
      System::Call 'user32::SetWindowLongW(p r1, i -20, i r2)'
      System::Call 'user32::SetWindowPos(p r1, p 0, i 0, i 0, i 0, i 0, i 0x37)'
    ${EndIf}
  ${Loop}
FunctionEnd
Function ShowPage
  Call Dark
  GetDlgItem $1 $hInner 1001
  ${If} $1 P<> 0
    Call Browser
  ${EndIf}
  GetDlgItem $1 $HWNDPARENT 1
  ${If} $Game == ""
    !insertmacro Metal $1 install.bmp
  ${Else}
    !insertmacro Metal $1 next.bmp
  ${EndIf}
FunctionEnd
Function ShowWelcome
  SetCtlColors $mui.WelcomePage.Text ${TEXT} ${BG}
  !insertmacro Picture $mui.WelcomePage.Image side.bmp
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Metal $1 next.bmp
FunctionEnd
Function ShowLicense
  Call Dark
  GetDlgItem $1 $hInner 1000
  System::Call '*(&i92) p .r2'
  System::Call '*$2(i 92, i 0x40000000, i 0, i 0, i 0, i 0xDAE6EC)'
  SendMessage $1 0x444 4 $2
  System::Free $2
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Metal $1 agree.bmp
FunctionEnd
Function ShowFiles        ; nothing can be pressed while it works
  Call Dark
  GetDlgItem $1 $hInner 1016
  SetCtlColors $1 ${TEXT} ${BG}
  GetDlgItem $1 $HWNDPARENT 1
  ShowWindow $1 0
  GetDlgItem $1 $HWNDPARENT 2
  ShowWindow $1 0
  GetDlgItem $1 $HWNDPARENT 3
  ShowWindow $1 0
FunctionEnd
Function ShowFinish
  SetCtlColors $mui.FinishPage.Text ${TEXT} ${BG}
  System::Call 'user32::SetWindowLongW(p $mui.FinishPage.Title, i -20, i 0)'     ; see-through labels stay empty here
  System::Call 'user32::SetWindowLongW(p $mui.FinishPage.Text, i -20, i 0)'
  System::Call 'uxtheme::SetWindowTheme(p $mui.FinishPage.Run, w " ", w " ")'
  !insertmacro Picture $mui.FinishPage.Image side.bmp
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Metal $1 finish.bmp
  ShowWindow $1 5
  GetDlgItem $1 $HWNDPARENT 3
  ShowWindow $1 0
FunctionEnd

Function GamePage
  !insertmacro MUI_HEADER_TEXT "Your copy of the game" "The folder that holds LED.exe. The finished game goes there too."
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateDirRequest} 0 0 75% 13u "$Game"
  Pop $hGame
  ${NSD_CreateBrowseButton} 78% 0 22% 13u "Browse..."
  Pop $hBrowse
  ${NSD_OnClick} $hBrowse Browse
  ${NSD_CreateLabel} 0 26u 100% 10u "Draw the game with:"
  Pop $0
  ${NSD_CreateDropList} 0 38u 60% 60u ""
  Pop $hRender
  ${NSD_CB_AddString} $hRender "Direct3D 11 (recommended)"
  ${NSD_CB_AddString} $hRender "Direct3D 12"
  ${NSD_CB_AddString} $hRender "Vulkan 1.1"
  ${NSD_CB_AddString} $hRender "OpenGL 4.3"
  ${NSD_CB_SelectString} $hRender "Direct3D 11 (recommended)"
  ${NSD_CreateCheckbox} 0 62u 100% 12u "Include War of Attrition, the extra mode with huge maps"
  Pop $hWoa
  ${NSD_Check} $hWoa
  ${NSD_CreateLabel} 0 84u 100% 30u "You can change both later in the launcher, by building the game again. Leave the folder empty to install only the launcher."
  Pop $0
  Call ShowPage
  StrCpy $1 $hBrowse
  Call Browser
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Metal $1 next.bmp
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
  ${ElseIf} $0 == "Vulkan 1.1"
    StrCpy $Renderer vulkan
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
  ${If} $Game != ""
    Call Paint             ; now from the copy that was chosen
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
  Call ShowPage
  GetDlgItem $1 $HWNDPARENT 1
  !insertmacro Metal $1 install.bmp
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
