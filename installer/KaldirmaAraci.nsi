; ============================================================
; OptimusLock - Tam Kaldirma Araci (Windows)
;
; Kurulum + calisma suresi boyunca birakilan TUM izleri siler:
;   - Program dosyalari (OptimusLock / Yonetim / Pano)
;   - Kayit defteri (ayarlar, kaldirma kayitlari, acilista
;     baslatma, DisableTaskMgr / NoClose politikalari)
;   - Hosts dosyasindaki "# BEGIN OptimusLock" engel blogu
;   - Kisayollar (masaustu + baslat menusu, tum kullanicilar)
;   - Gunlukler, temp, indirilen dosyalar, ekran goruntuleri
;
; Kurulumun kendi "Uninstall OptimusLock.exe" kilidi (ol-permit)
; bu araci baglamaz; tek basina calisir.
;
; Parametreler:
;   /S     sessiz calistir
;   /test  test modu - hicbir sey silmez, loga yazar
;
; Derleme: installer\build_kaldirma.ps1
; ============================================================
Unicode true

!include LogicLib.nsh
!include FileFunc.nsh
!insertmacro GetParameters
!insertmacro GetOptions

!ifndef OUTFILE
  !define OUTFILE "OptimusLock Kaldirma Araci.exe"
!endif

Name "OptimusLock Kaldirma Araci"
OutFile "${OUTFILE}"
Icon "..\resources\optimuslock.ico"
RequestExecutionLevel admin
ShowInstDetails show
AutoCloseWindow false

VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "OptimusLock Kaldirma Araci"
VIAddVersionKey "FileDescription" "OptimusLock tam kaldirma araci (Windows)"
VIAddVersionKey "FileVersion" "1.0.0.0"
VIAddVersionKey "LegalCopyright" "OptimusLock"

Var dryRun
Var logOk

; ---------- log makrosu ----------
!macro LOG txt
  ${If} $logOk == 1
    FileWrite $R9 "${txt}$\r$\n"
  ${EndIf}
  DetailPrint "${txt}"
!macroend

; ---------- yardimci makrolar ----------
!macro DELFILE f
  ${If} $dryRun == 0
    ClearErrors
    Delete "${f}"
    ${If} ${Errors}
      !insertmacro LOG "Yok/atlandi: ${f}"
    ${Else}
      !insertmacro LOG "Silindi: ${f}"
    ${EndIf}
  ${Else}
    !insertmacro LOG "[TEST] Silinecek: ${f}"
  ${EndIf}
!macroend

!macro RMDIRR d
  ${If} $dryRun == 0
    RMDir /r "${d}"
    !insertmacro LOG "Klasor silindi: ${d}"
  ${Else}
    !insertmacro LOG "[TEST] Klasor silinecek: ${d}"
  ${EndIf}
!macroend

!macro DELREGKEY root sub
  ${If} $dryRun == 0
    DeleteRegKey ${root} "${sub}"
    !insertmacro LOG "Kayit silindi: ${root}\${sub}"
  ${Else}
    !insertmacro LOG "[TEST] Kayit silinecek: ${root}\${sub}"
  ${EndIf}
!macroend

!macro DELREGVAL root sub val
  ${If} $dryRun == 0
    DeleteRegValue ${root} "${sub}" "${val}"
    !insertmacro LOG "Deger silindi: ${root}\${sub} -> ${val}"
  ${Else}
    !insertmacro LOG "[TEST] Deger silinecek: ${root}\${sub} -> ${val}"
  ${EndIf}
!macroend

!macro KILLPROC exe
  ${If} $dryRun == 0
    ExecWait 'taskkill.exe /F /IM "${exe}"'
    !insertmacro LOG "Durdurulmaya calisildi: ${exe}"
  ${Else}
    !insertmacro LOG "[TEST] Durdurulacak: ${exe}"
  ${EndIf}
!macroend

; ---------- baslangic ----------
Function .onInit
  StrCpy $dryRun 0
  StrCpy $logOk 0
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/test" $R1
  ${IfNot} ${Errors}
    StrCpy $dryRun 1
  ${EndIf}
  ClearErrors
  FileOpen $R9 "$TEMP\optimuslock-kaldirma.log" w
  ${If} ${Errors}
    StrCpy $R9 ""
  ${Else}
    StrCpy $logOk 1
    !insertmacro LOG "=== OptimusLock tam kaldirma araci ==="
    ${If} $dryRun == 1
      !insertmacro LOG "MOD: TEST - hicbir sey silinmeyecek"
    ${EndIf}
  ${EndIf}
FunctionEnd

Function .onGUIEnd
  ${If} $logOk == 1
    FileClose $R9
  ${EndIf}
FunctionEnd

Function .onInstSuccess
  ${IfNot} ${Silent}
    ${If} $dryRun == 1
      MessageBox MB_ICONINFORMATION|MB_OK \
        "TEST modu tamamlandi - hicbir sey silinmedi.$\r$\n$\r$\nDetayli log:$\r$\n$TEMP\optimuslock-kaldirma.log"
    ${Else}
      MessageBox MB_ICONINFORMATION|MB_OK \
        "OptimusLock tamamen kaldirildi.$\r$\n$\r$\nDetayli log:$\r$\n$TEMP\optimuslock-kaldirma.log"
    ${EndIf}
  ${EndIf}
FunctionEnd

; ---------- sayfalar ----------
Page components
Page instfiles

; ============================================================
; 1) Program dosyalari
; ============================================================
Section "Program dosyalari (OptimusLock / Yonetim / Pano)" secProg
  !insertmacro KILLPROC "OptimusLock.exe"
  !insertmacro KILLPROC "OptimusLockYonetim.exe"
  !insertmacro KILLPROC "OptimusLockPano.exe"
  !insertmacro KILLPROC "Uninstall OptimusLock.exe"
  Sleep 400

  !insertmacro RMDIRR "$LOCALAPPDATA\Programs\OptimusLock"
  !insertmacro RMDIRR "$LOCALAPPDATA\Programs\OptimusLock Yönetim"
  !insertmacro RMDIRR "$LOCALAPPDATA\Programs\OptimusLock Pano"
  !insertmacro RMDIRR "$PROGRAMFILES64\OptimusLock"
  !insertmacro RMDIRR "$PROGRAMFILES64\OptimusLock Yönetim"
  !insertmacro RMDIRR "$PROGRAMFILES64\OptimusLock Pano"
  !insertmacro RMDIRR "$PROGRAMFILES\OptimusLock"
  !insertmacro RMDIRR "$PROGRAMFILES\OptimusLock Yönetim"
  !insertmacro RMDIRR "$PROGRAMFILES\OptimusLock Pano"
SectionEnd

; ============================================================
; 2) Ayarlar ve kayit defteri
; ============================================================
Section "Ayarlar ve kayit defteri kayitlari" secReg
  ; kurulum/kaldirma kayitlari (GUID anahtari)
  !insertmacro DELREGKEY HKCU "Software\3b60ac46-f214-588b-9292-7fc004689832"
  !insertmacro DELREGKEY HKLM "Software\3b60ac46-f214-588b-9292-7fc004689832"
  !insertmacro DELREGKEY HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\3b60ac46-f214-588b-9292-7fc004689832"
  !insertmacro DELREGKEY HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\3b60ac46-f214-588b-9292-7fc004689832"

  ; uygulama ayarlari (QSettings) - OptimusLock / Yonetim / Pano
  !insertmacro DELREGKEY HKCU "Software\OptimusLock"
  !insertmacro DELREGKEY HKCU "Software\OptimusLockYonetim"
  !insertmacro DELREGKEY HKCU "Software\OptimusLockPano"
  !insertmacro DELREGKEY HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\OptimusLockYonetim"
  !insertmacro DELREGKEY HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\OptimusLockPano"

  ; acilista baslatma
  !insertmacro DELREGVAL HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "OptimusLock"
  !insertmacro DELREGVAL HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "OptimusLock"

  ; kilit sirasinda yazilan politikalar
  !insertmacro DELREGVAL HKCU "Software\Microsoft\Windows\CurrentVersion\Policies\System" "DisableTaskMgr"
  !insertmacro DELREGVAL HKCU "Software\Microsoft\Windows\CurrentVersion\Policies\Explorer" "NoClose"
SectionEnd

; ============================================================
; 3) Hosts dosyasindaki engel listesi
; ============================================================
Section "Hosts dosyasindaki web engel listesi" secHosts
  ${If} $dryRun == 1
    !insertmacro LOG "[TEST] $WINDIR\System32\drivers\etc\hosts icinden OptimusLock blogu kaldirilacak"
  ${Else}
    ClearErrors
    FileOpen $R0 "$WINDIR\System32\drivers\etc\hosts" r
    ${If} ${Errors}
      !insertmacro LOG "hosts dosyasi acilamadi (yok veya erisim yok)"
    ${Else}
      ClearErrors
      FileOpen $R1 "$TEMP\hosts-ol.tmp" w
      ${If} ${Errors}
        !insertmacro LOG "Gecici dosya olusturulamadi"
        FileClose $R0
      ${Else}
        StrCpy $R4 0
        StrCpy $R5 0
        hosts_loop:
          ClearErrors
          FileRead $R0 $R2
          ${If} ${Errors}
            Goto hosts_done
          ${EndIf}
          StrCpy $R3 $R2 19
          StrCmp $R3 "# BEGIN OptimusLock" 0 hosts_chk_end
            StrCpy $R4 1
            StrCpy $R5 1
            Goto hosts_loop
          hosts_chk_end:
          StrCpy $R3 $R2 17
          StrCmp $R3 "# END OptimusLock" 0 hosts_keep
            StrCpy $R4 0
            Goto hosts_loop
          hosts_keep:
          ${If} $R4 == 0
            FileWrite $R1 $R2
          ${EndIf}
          Goto hosts_loop
        hosts_done:
        FileClose $R0
        FileClose $R1
        ${If} $R5 == 0
          Delete "$TEMP\hosts-ol.tmp"
          !insertmacro LOG "hosts icinde OptimusLock blogu bulunamadi - degisiklik yok"
        ${Else}
          ClearErrors
          SetFileAttributes "$WINDIR\System32\drivers\etc\hosts" NORMAL
          Delete "$WINDIR\System32\drivers\etc\hosts"
          ClearErrors
          Rename "$TEMP\hosts-ol.tmp" "$WINDIR\System32\drivers\etc\hosts"
          ${If} ${Errors}
            !insertmacro LOG "HATA: hosts dosyasi yeniden yazilamadi"
            Delete "$TEMP\hosts-ol.tmp"
          ${Else}
            !insertmacro LOG "hosts guncellendi - OptimusLock engel blogu kaldirildi"
            ExecWait "ipconfig.exe /flushdns"
            !insertmacro LOG "DNS onbelligi temizlendi (ipconfig /flushdns)"
          ${EndIf}
        ${EndIf}
      ${EndIf}
    ${EndIf}
  ${EndIf}
SectionEnd

; ============================================================
; 4) Kisayollar
; ============================================================
Section "Kisayollar (masaustu ve baslat menusu)" secLnk
  SetShellVarContext all
  !insertmacro DELFILE "$DESKTOP\OptimusLock.lnk"
  !insertmacro DELFILE "$DESKTOP\OptimusLock Yönetim.lnk"
  !insertmacro DELFILE "$DESKTOP\OptimusLock Pano.lnk"
  !insertmacro DELFILE "$DESKTOP\Akıllı Tahta.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\OptimusLock.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\OptimusLock Yönetim.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\OptimusLock Pano.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\Akıllı Tahta.lnk"
  !insertmacro RMDIRR "$SMPROGRAMS\OptimusLock"

  SetShellVarContext current
  !insertmacro DELFILE "$DESKTOP\OptimusLock.lnk"
  !insertmacro DELFILE "$DESKTOP\OptimusLock Yönetim.lnk"
  !insertmacro DELFILE "$DESKTOP\OptimusLock Pano.lnk"
  !insertmacro DELFILE "$DESKTOP\Akıllı Tahta.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\OptimusLock.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\OptimusLock Yönetim.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\OptimusLock Pano.lnk"
  !insertmacro DELFILE "$SMPROGRAMS\Akıllı Tahta.lnk"
  !insertmacro RMDIRR "$SMPROGRAMS\OptimusLock"
SectionEnd

; ============================================================
; 5) Gunlukler, indirilenler, ekran goruntuleri
; ============================================================
Section "Gunlukler, indirilen dosyalar ve ekran goruntuleri" secData
  !insertmacro RMDIRR "$LOCALAPPDATA\OptimusLock"
  !insertmacro RMDIRR "$TEMP\optimuslock"
  !insertmacro RMDIRR "$PROFILE\Downloads\OptimusLock"
  !insertmacro DELFILE "$PROFILE\Downloads\optimuslock-kurulum.json"
  !insertmacro DELFILE "$DESKTOP\OptimusLock-Ekran-*.png"
SectionEnd
