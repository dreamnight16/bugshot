; Per-user NSIS installer for the Qt build. No elevation: the app, the
; uninstaller, and the Start Menu shortcuts all live in the current profile.
; Build with qt/installer/package-installer.ps1, which supplies the defines.

Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef PACKAGE_DIR
  !error "PACKAGE_DIR is not defined"
!endif
!ifndef LICENSE_FILE
  !error "LICENSE_FILE is not defined"
!endif
!ifndef OUT_FILE
  !error "OUT_FILE is not defined"
!endif

!define APP_NAME "Bugshot Qt"
!define APP_EXE "bugshot_qt.exe"
!define APP_VERSION "1.2.1"
!define APP_PUBLISHER "DreamNight"
!define APP_ID "BugshotQt"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_ID}"

Name "${APP_NAME}"
BrandingText "${APP_NAME} ${APP_VERSION}"
OutFile "${OUT_FILE}"
InstallDir "$LOCALAPPDATA\Programs\Bugshot"
InstallDirRegKey HKCU "${UNINST_KEY}" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
SetCompressorDictSize 64
CRCCheck on
XPStyle on

VIProductVersion "1.2.1.0"
VIAddVersionKey /LANG=1033 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=1033 "FileDescription" "${APP_NAME} installer"
VIAddVersionKey /LANG=1033 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1033 "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Copyright (c) 2025 DreamNight"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Run Bugshot"

!insertmacro MUI_PAGE_LICENSE "${LICENSE_FILE}"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; tasklist is the only process check available without shipping a plugin. The
; image name is ASCII, so the OEM code page of its output does not matter.
; A default uninstall.exe copies itself to %TEMP% before un.onInit runs, and
; the original process exits before this check, so a caller can see 0 even
; when the copied process aborts. The _?= form runs it in place and propagates 2.
!macro CheckRunning UN
Function ${UN}CheckRunning
  nsExec::ExecToStack 'cmd /c tasklist /FI "IMAGENAME eq ${APP_EXE}" /NH | findstr /I /C:"${APP_EXE}"'
  Pop $0
  Pop $1
  ${If} $0 == 0
    ${If} ${Silent}
      SetErrorLevel 2
    ${Else}
      MessageBox MB_OK|MB_ICONEXCLAMATION "${APP_NAME} is running. Close it before installing or uninstalling."
    ${EndIf}
    Quit
  ${EndIf}
FunctionEnd
!macroend

!insertmacro CheckRunning ""
!insertmacro CheckRunning "un."

Function .onInit
  SetShellVarContext current
  Call CheckRunning
FunctionEnd

Function un.onInit
  SetShellVarContext current
  Call un.CheckRunning
FunctionEnd

Section "Bugshot" SecInstall
  SetShellVarContext current
  ; An upgrade replaces the install tree, so files removed from the package do
  ; not survive. User session data lives in %APPDATA% and is untouched. A fresh
  ; install never deletes unrelated files in a directory the user chose.
  StrCpy $R0 "$INSTDIR" "" 1
  ${If} ${FileExists} "$INSTDIR\${APP_EXE}"
  ${AndIf} $R0 != ":\"
  ${AndIf} $EXEDIR != $INSTDIR
    RMDir /r "$INSTDIR"
  ${EndIf}
  CreateDirectory "$INSTDIR"
  SetOutPath "$INSTDIR"
  File /r "${PACKAGE_DIR}\*.*"

  WriteUninstaller "$INSTDIR\uninstall.exe"

  CreateDirectory "$SMPROGRAMS\Bugshot"
  CreateShortcut "$SMPROGRAMS\Bugshot\Bugshot.lnk" "$INSTDIR\${APP_EXE}"
  CreateShortcut "$SMPROGRAMS\Bugshot\Uninstall Bugshot.lnk" "$INSTDIR\uninstall.exe"

  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  Delete "$SMPROGRAMS\Bugshot\Bugshot.lnk"
  Delete "$SMPROGRAMS\Bugshot\Uninstall Bugshot.lnk"
  RMDir "$SMPROGRAMS\Bugshot"
  Delete "$INSTDIR\uninstall.exe"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "${UNINST_KEY}"
  ; %APPDATA%\DreamNight\Bugshot is user session data and is deliberately kept.
SectionEnd
