Unicode True
Name "$(AppName)"
OutFile "..\dist\SYA-Setup-win64.exe"
InstallDir "$LOCALAPPDATA\Programs\SetYourArk"
RequestExecutionLevel user
SetCompressor /SOLID lzma
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SetYourArk"
!include "MUI2.nsh"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"
LangString AppName ${LANG_ENGLISH} "SYA! - SetYourArk! (experimental)"
LangString AppName ${LANG_RUSSIAN} "SYA! - SetYourArk! (экспериментальная версия)"
!macro SelectUI
  System::Call 'kernel32::GetUserDefaultUILanguage() i .r0'
  IntOp $0 $0 & 0x3ff
  StrCpy $LANGUAGE ${LANG_ENGLISH}
  ${If} $0 == 25
    StrCpy $LANGUAGE ${LANG_RUSSIAN}
  ${EndIf}
!macroend
Function .onInit
  !insertmacro SelectUI
FunctionEnd
Function un.onInit
  !insertmacro SelectUI
FunctionEnd
Section
  SetOutPath "$INSTDIR"
  File "..\dist\SetYourArk.exe"
  File "pyserial-license.txt"
  File "..\.pio\sya\Python.txt"
  File "..\emulator\licenses\tcl.txt"
  File "..\LICENSE"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortCut "$SMPROGRAMS\SYA! - SetYourArk!.lnk" "$INSTDIR\SetYourArk.exe"
  WriteRegStr HKCU "${UNKEY}" "DisplayName" "$(AppName)"
  WriteRegStr HKCU "${UNKEY}" "DisplayIcon" "$INSTDIR\SetYourArk.exe"
  WriteRegStr HKCU "${UNKEY}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
SectionEnd
Section "Uninstall"
  Delete "$SMPROGRAMS\SYA! - SetYourArk!.lnk"
  Delete "$INSTDIR\SetYourArk.exe"
  Delete "$INSTDIR\pyserial-license.txt"
  Delete "$INSTDIR\Python.txt"
  Delete "$INSTDIR\tcl.txt"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${UNKEY}"
SectionEnd
