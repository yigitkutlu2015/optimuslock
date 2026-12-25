; ==========================================================================
; OptimusLock — yardımcı programlar (Yönetim, Pano) için NSIS kurulumu
; ==========================================================================
; Tek şablon, iki kurulum dosyası: installer\build_yardimci.ps1
;   -DOL_APP_KEY=OptimusLockYonetim  ->  OptimusLock Yönetim Setup 1.0.0.exe
;   -DOL_APP_KEY=OptimusLockPano     ->  OptimusLock Pano Setup 1.0.0.exe
;
; Kurulum: kullanıcı başına ($LOCALAPPDATA\Programs\<ad>), UAC istemez.
; Masaüstü + Başlat Menüsü kısayolu, Denetim Masası kaydı ve kaldırıcı.
; ==========================================================================

!ifndef OL_APP_KEY
  !error "OL_APP_KEY tanimsiz"
!endif
!ifndef OL_ROOT
  !error "OL_ROOT tanimsiz"
!endif
!ifndef OL_PAYLOAD
  !error "OL_PAYLOAD tanimsiz"
!endif
!ifndef OL_OUT
  !error "OL_OUT tanimsiz"
!endif

Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 8

RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\${OL_DIRNAME}"
InstallDirRegKey HKCU "Software\${OL_APP_KEY}" "Install_Dir"
ShowInstDetails nevershow
ShowUninstDetails nevershow

VIProductVersion "1.0.0.0"
VIAddVersionKey /LANG=1033 "ProductName" "${OL_DISPLAY_NAME}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${OL_VERSION}"
VIAddVersionKey /LANG=1033 "FileVersion" "${OL_VERSION}"
VIAddVersionKey /LANG=1033 "FileDescription" "${OL_DESC}"
VIAddVersionKey /LANG=1033 "CompanyName" "OptimusLock"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Copyright (c) 2026 OptimusLock"

!include "MUI2.nsh"
!include "LogicLib.nsh"

!define MUI_ICON "${OL_ROOT}\resources\optimuslock.ico"
!define MUI_UNICON "${MUI_ICON}"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${OL_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Programı şimdi başlat"

Name "${OL_DISPLAY_NAME}"
OutFile "${OL_OUT}"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "Turkish"
!insertmacro MUI_LANGUAGE "English"

; --------------------------------------------------------------------------
; Kurulum
; --------------------------------------------------------------------------
Section "Kurulum" SecKurulum
  SectionIn RO

  SetOutPath "$INSTDIR"
  SetOverwrite on
  File /r "${OL_PAYLOAD}\*.*"

  WriteRegStr HKCU "Software\${OL_APP_KEY}" "Install_Dir" "$INSTDIR"

  WriteUninstaller "$INSTDIR\Uninstall.exe"

  CreateDirectory "$SMPROGRAMS"
  CreateShortCut "$SMPROGRAMS\${OL_LINK}.lnk" "$INSTDIR\${OL_EXE}"
  CreateShortCut "$DESKTOP\${OL_LINK}.lnk" "$INSTDIR\${OL_EXE}"

  ; Denetim Masası > Programlar ve Özellikler
  !define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${OL_APP_KEY}"
  WriteRegStr HKCU "${UNKEY}" "DisplayName" "${OL_DISPLAY_NAME}"
  WriteRegStr HKCU "${UNKEY}" "DisplayVersion" "${OL_VERSION}"
  WriteRegStr HKCU "${UNKEY}" "Publisher" "OptimusLock"
  WriteRegStr HKCU "${UNKEY}" "DisplayIcon" "$INSTDIR\${OL_EXE}"
  WriteRegStr HKCU "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNKEY}" "NoRepair" 1
SectionEnd

; --------------------------------------------------------------------------
; Kaldırma
; --------------------------------------------------------------------------
Section "Uninstall"
  Delete "$DESKTOP\${OL_LINK}.lnk"
  Delete "$SMPROGRAMS\${OL_LINK}.lnk"

  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\${OL_APP_KEY}"
  DeleteRegKey HKCU "Software\${OL_APP_KEY}"

  RMDir /r "$INSTDIR"
SectionEnd
