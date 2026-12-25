; ==========================================================================
; OptimusLock — Windows kurulum sihirbazı (NSIS)
; ==========================================================================
; Bu dosya SADECE OptimusLock'a ait tanımları, makensis komutlarını ve
; electron-builder'ın "sharedHeader" bloğunu içerir.
;
; ÖNEMLİ: Bu dosya tek başına derlenmez. build_nsis.ps1 bu başlığı
;   nsis-templates\installer.nsi
; dosyasının ÖNÜNE ekleyerek şunu üretir:
;   nsis-templates\_combined.nsi     <- makensis bu dosyayı derler
;
; Birleştirme "nsis-templates" klasöründe yapılmalıdır: NSIS görece
; (!include) yollarını önce KÖK SCRIPT DİZİNİNDE, sonra NSIS kendi
; Include dizininde, sonra !addincludedir dizinlerinde arar. Kök script
; nsis-templates içinde olmadığı takdirde şablonların "multiUser.nsh"
; dosyası NSIS'in kendi "MultiUser.nsh" dosyasıyla çakışır.
; (electron-builder da tam olarak bunu yapar: sharedHeader + script'i
;  templates dizininden, aynı çalışma diziniyle derler.)
;
; Şablon kaynağı (MIT — atıf):
;   electron-builder 25.1.8  ->  app-builder-lib/templates/nsis
;   Komşu "gorev-panosu" projesinden salt okunur olarak kopyalanmıştır;
;   komşu proje değiştirilmemiştir.
;   nsis-templates\LICENSE-attribution.txt dosyasına bakın.
;
; LangString dosyaları (TR 1055 / EN 1033):
;   installer\regen_nsis_messages.js  ->  nsis-templates\generated\*.nsh
;
; Derleme:  installer\build_nsis.ps1   (electron-builder ile aynı iki geçiş)
; ==========================================================================

!ifndef OL_ROOT
  !error "OL_ROOT tanimsiz. Kurulumu installer\build_nsis.ps1 ile derleyin (-DOL_ROOT=<proje kok>)."
!endif

; --------------------------------------------------------------------------
; 1) makensis komutları  (electron-builder'ın "-X" bayraklarının karşılığı)
; --------------------------------------------------------------------------
; electron-builder sırasıyla: OutFile, VIProductVersion, VIAddVersionKey,
; Unicode, SetCompressor zlib çalıştırır. Burada aynı komutlar script
; başında, PowerShell argüman kaçış derdi olmadan veriliyor.
Unicode true
SetCompressor zlib

; 1. geçiş (BUILD_UNINSTALLER): yalnızca kaldırma programını üretmek için
;    derlenen geçici dosya. 2. geçiş asıl kurulumu bunun üzerine yazar.
!ifdef BUILD_UNINSTALLER
  OutFile "${OL_ROOT}\installer\_build\stub.exe"
!else
  OutFile "${OL_ROOT}\dist\OptimusLock Setup 1.0.0.exe"
!endif

; Windows dosya özellikleri (VIProductVersion X.X.X.X formatında olmalı)
VIProductVersion "1.0.0.0"
VIAddVersionKey /LANG=1033 ProductName "OptimusLock"
VIAddVersionKey /LANG=1033 ProductVersion "1.0.0"
VIAddVersionKey /LANG=1033 FileVersion "1.0.0"
VIAddVersionKey /LANG=1033 FileDescription "OptimusLock Sınıf Yönetim ve İzleme Aracı"
VIAddVersionKey /LANG=1033 LegalCopyright "Copyright © 2026 OptimusLock"
VIAddVersionKey /LANG=1033 CompanyName "OptimusLock"

; --------------------------------------------------------------------------
; 2) Uygulama tanımları  (NsisTarget.configureDefines* ile birebir)
; --------------------------------------------------------------------------
!define APP_ID "com.optimuslock.desktop"
; APP_GUID = UUIDv5(APP_ID, electron-builder NSIS UUID)
!define APP_GUID "3b60ac46-f214-588b-9292-7fc004689832"
; Uninstall anahtarında \ olamayacağı için GUID'ın kendisi kullanılır
!define UNINSTALL_APP_KEY "3b60ac46-f214-588b-9292-7fc004689832"

!define PRODUCT_NAME "OptimusLock"
!define PRODUCT_FILENAME "OptimusLock"
; Kurulum klasörünün adı (Program Files\OptimusLock / %LOCALAPPDATA%\Programs\OptimusLock)
!define APP_FILENAME "OptimusLock"
!define APP_DESCRIPTION "OptimusLock Sınıf Yönetim ve İzleme Aracı"
!define VERSION "1.0.0"

!define PROJECT_DIR "${OL_ROOT}"
!define BUILD_RESOURCES_DIR "${OL_ROOT}\resources"

; Denetim Masası > Programlar ve Özellikler satırı
!define COMPANY_NAME "OptimusLock"
!define UNINSTALL_DISPLAY_NAME "OptimusLock 1.0.0"

; Masaüstü ve Başlat menüsü kısayol adı
!define SHORTCUT_NAME "OptimusLock"

; 64-bit uygulama: SetRegView 64 + Program Files varsayılanı için gerekli.
; (İçeriği APP_BUILD_DIR ile gömüldüğü için değeri kullanılmaz; tanımlı olmalı.)
!define APP_64 ""

; Kaldırma programı iki geçişte üretilir ve kuruluma gömülür
!define UNINSTALLER_OUT_FILE "${OL_ROOT}\installer\_build\uninstaller.exe"

; --------------------------------------------------------------------------
; 3) MUI2 görselleri
; --------------------------------------------------------------------------
!define MUI_ICON "${OL_ROOT}\resources\optimuslock.ico"
!define MUI_UNICON "${MUI_ICON}"
; electron-builder varsayılan kenar çubuğu (installerSidebar.bmp verilmemişse)
!define MUI_WELCOMEFINISHPAGE_BITMAP "${NSISDIR}\Contrib\Graphics\Wizard\nsis3-metro.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "${MUI_WELCOMEFINISHPAGE_BITMAP}"

; --------------------------------------------------------------------------
; 4) Assisted (sihirbaz) kurulum seçenekleri
; --------------------------------------------------------------------------
;    package.json:  "nsis": { "oneClick": false, "allowToChangeInstallationDirectory": true,
;                             "createDesktopShortcut": true }
!define MULTIUSER_INSTALLMODE_ALLOW_ELEVATION   ; "Tüm kullanıcılar" seçeneği UAC ile yükseltilebilir
!define allowToChangeInstallationDirectory      ; dizin seçimi sayfası
!define INSTALL_MODE_PER_ALL_USERS_REQUIRED     ; setInstallModePerAllUsers makrosu tanımlansın
!define RECREATE_DESKTOP_SHORTCUT               ; createDesktopShortcut: true

; --------------------------------------------------------------------------
; 5) electron-builder "sharedHeader"  (NsisTarget.computeCommonInstallerScriptHeader)
; --------------------------------------------------------------------------
;    - StdUtils.nsh (komut satırı parametre testleri, çalıştırma)
;    - include dizinleri (şablonların kendi !include yolları)
;    - NSIS eklentileri (UAC, StdUtils, WinShell, nsProcess)
;    - messages.nsh / assistedMessages.nsh (TR+EN LangString)
;    - parametre bayrakları (nsisScriptGenerator.flags)
;    - addLangs makrosu (nsisLang.createAddLangsMacro)
!include "${OL_ROOT}\installer\nsis-templates\include\StdUtils.nsh"
!addincludedir "${OL_ROOT}\installer\nsis-templates"
!addincludedir "${OL_ROOT}\installer\nsis-templates\include"
!addplugindir /x86-unicode "${OL_ROOT}\installer\nsis-plugins\x86-unicode"
!include "${OL_ROOT}\installer\nsis-templates\generated\messages.nsh"
!include "${OL_ROOT}\installer\nsis-templates\generated\assistedMessages.nsh"

; --- bayraklar: ${isUpdated}, ${isForceRun}, ...  (nsisScriptGenerator.flags) ---
!macro _isUpdated _a _b _t _f
  ${StdUtils.TestParameter} $R9 "updated"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isUpdated `"" isUpdated ""`

!macro _isForceRun _a _b _t _f
  ${StdUtils.TestParameter} $R9 "force-run"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isForceRun `"" isForceRun ""`

!macro _isKeepShortcuts _a _b _t _f
  ${StdUtils.TestParameter} $R9 "keep-shortcuts"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isKeepShortcuts `"" isKeepShortcuts ""`

!macro _isNoDesktopShortcut _a _b _t _f
  ${StdUtils.TestParameter} $R9 "no-desktop-shortcut"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isNoDesktopShortcut `"" isNoDesktopShortcut ""`

!macro _isDeleteAppData _a _b _t _f
  ${StdUtils.TestParameter} $R9 "delete-app-data"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isDeleteAppData `"" isDeleteAppData ""`

!macro _isForAllUsers _a _b _t _f
  ${StdUtils.TestParameter} $R9 "allusers"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isForAllUsers `"" isForAllUsers ""`

!macro _isForCurrentUser _a _b _t _f
  ${StdUtils.TestParameter} $R9 "currentuser"
  StrCmp "$R9" "true" `${_t}` `${_f}`
!macroend
!define isForCurrentUser `"" isForCurrentUser ""`

; --- diller (nsisLang.createAddLangsMacro): TR birincil, EN yedek ---
!macro addLangs
  !insertmacro MUI_LANGUAGE "Turkish"
  !insertmacro MUI_LANGUAGE "English"
!macroend

; --------------------------------------------------------------------------
; 6) Şablon uzantı noktaları (electron-builder "installer.nsh" ile aynı)
; --------------------------------------------------------------------------
; Uygulama, açılışta başlatma girdisini kendisi yazar
; (HKCU veya HKLM ...\CurrentVersion\Run -> "OptimusLock"). Kaldırma
; programında bu girdi ve bileşenlerin eklediği kısayollar silinir;
; bkz. aşağıdaki "9) Kaldırma" — customUnInstall orada tanımlanır.

; --------------------------------------------------------------------------
; 7) Derleme için zorunlu komut satırı tanımları (build_nsis.ps1 verir)
; --------------------------------------------------------------------------
!ifndef APP_BUILD_DIR
  !error "APP_BUILD_DIR tanımsız. Kurulumu installer\build_nsis.ps1 ile derleyin."
!endif

; --------------------------------------------------------------------------
; 8) Kurulum bileşenleri — Öğretmen Konsolu / Öğrenci Modu
; --------------------------------------------------------------------------
;    Sihirbaza (assisted installer) bir "Bileşenler" sayfası ekler. Sayfa,
;    nsis-templates\assistedInstaller.nsh içindeki customPageAfterChangeDir
;    kancasıyla insert edilir — kancanın MUI2'yi dahil ettikten SONRA
;    çağrılması gerekir, bu yüzden makro gövdesi burada tanımlanır.
;
;    Bölümler bu başlık dosyasında, yani installer.nsi içindeki
;    Section "install"'tan ÖNCE tanımlanır. Böylece şablondaki customInit ve
;    customInstall kancaları bölüm indekslerini (${SEC_...}) görebilir.
;
;    Bileşen listesi sırası:
;      Öğretmen Konsolu / Öğrenci Modu / Temel Dosyalar
;
;    Varsayılanlar: Öğretmen seçili, Öğrenci (/o) seçili değil.
;    Temel bölüm SectionIn RO ile zorunlu işaretlenir.
;
;    Sections.nsh: ${SectionIsSelected}, UnselectSection, SF_* tanımları.
!include Sections.nsh

LangString olSecCore    1055 "Temel Dosyalar"
LangString olSecCore    1033 "Core Files"
LangString olSecTeacher 1055 "Öğretmen Konsolu"
LangString olSecTeacher 1033 "Teacher Console"
LangString olSecStudent 1055 "Öğrenci Modu"
LangString olSecStudent 1033 "Student Mode"

LangString olDescCore    1055 "OptimusLock program dosyaları. Bu bileşen kaldırılamaz."
LangString olDescCore    1033 "OptimusLock program files. This component cannot be removed."
LangString olDescTeacher 1055 "Panel, canlı ekran izleme, cihaz yönetimi, dosya paylaşımı ve görev kilidi. Masaüstü kısayolu oluşturulur."
LangString olDescTeacher 1033 "Console, live screen viewing, device management, file sharing and task lock. Creates a desktop shortcut."
LangString olDescStudent 1055 "Gizli çalışır: masaüstü kısayolu oluşturulmaz, uygulama açılışta otomatik başlatılır ve tepsi simgesinde kalır."
LangString olDescStudent 1033 "Runs hidden: no desktop shortcut, the app starts automatically at login and stays in the tray."

!define OL_RUN_KEY "Software\Microsoft\Windows\CurrentVersion\Run"
!define OL_RUN_VALUE "OptimusLock"

; ---- bölümler (başlık dosyasında: installer.nsi'den önce) ------------------
Section "$(olSecTeacher)" SEC_OL_TEACHER
SectionEnd

Section /o "$(olSecStudent)" SEC_OL_STUDENT
SectionEnd

; ---- bileşen sayfası (customPageAfterChangeDir kancası) --------------------
!macro customPageAfterChangeDir
  ; UYARI: assistedInstaller.nsh bu kancadan ÖNCE
  ;   !define MUI_PAGE_CUSTOMFUNCTION_PRE instFilesPre
  ; yapmıştır. MUI_PAGE_COMPONENTS bu tanımı tüketir (Call + !undef), bu yüzden
  ; MUI_PAGE_INSTFILES için geri tanımlıyoruz. instFilesPre idempotenttir
  ; ($INSTDIR'e uygulama adı eklenmediyse ekler), iki kez çalışması zararsızdır.
  !insertmacro MUI_PAGE_COMPONENTS

  !ifdef allowToChangeInstallationDirectory
    !define MUI_PAGE_CUSTOMFUNCTION_PRE instFilesPre
  !endif
!macroend

; ---- bileşen açıklıkları (installer.nsi'deki kancadan insert edilir) -------
;    installer.nsi'deki Section "install" bölümünden SONRA çağrılır; aksi hâlde
;    ${INSTALL_SECTION_ID} henüz tanımlanmamış olur.
!macro customComponentDescriptions
  !insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_OL_TEACHER} "$(olDescTeacher)"
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_OL_STUDENT} "$(olDescStudent)"
    !insertmacro MUI_DESCRIPTION_TEXT ${INSTALL_SECTION_ID} "$(olDescCore)"
  !insertmacro MUI_FUNCTION_DESCRIPTION_END
!macroend

; ---- kurulum eylemleri (installSection.nsh içinde, addDesktopLink'ten sonra)
!macro customInstall
  ; Şablon her kurulumda masaüstü kısayolunu oluşturur; bileşen seçimine göre
  ; burada düzeltiyoruz.
  ${if} ${SectionIsSelected} ${SEC_OL_STUDENT}
    ; Öğrenci modu: masaüstü simgesi olmaz, açılışta otomatik başlatılır.
    ; (Kaldırma programı customUnInstall ile bu girdiyi siler.)
    Delete "$newDesktopLink"
    ${if} $installMode == "all"
      WriteRegStr HKLM "${OL_RUN_KEY}" "${OL_RUN_VALUE}" '"$appExe"'
    ${else}
      WriteRegStr HKCU "${OL_RUN_KEY}" "${OL_RUN_VALUE}" '"$appExe"'
    ${endIf}
  ${else}
    ${ifNot} ${SectionIsSelected} ${SEC_OL_TEACHER}
      ; Öğretmen seçilmediyse masaüstü kısayolu bırakılmaz.
      Delete "$newDesktopLink"
    ${endIf}
  ${endIf}
!macroend

; --------------------------------------------------------------------------
; 9) Kaldırma kilidi: customUnInit kancası  (un.onInit içine insert edilir)
; --------------------------------------------------------------------------
;    uninstaller.nsh içindeki un.onInit, initMultiUser'dan HEMEN SONRA bu
;    makroyu insert eder. Burada kurulum değil, KALDIRMA doğrulanır.
;
;    OptimusLock yalnızca uygulama içindeki "Ayarlar → Kaldır" bölümünden
;    kaldırılabilir:
;
;      1) Uygulama, optimuslock-kurulum.json içindeki anahtarı (Supabase
;         adresi, anon anahtar, kurum kodu, kurum adı) kurulu yapılandımayla
;         karşılaştırır. Eşleşmezse kaldırma reddedilir.
;      2) Doğrulama başarılıysa kurulum klasörüne tek kullanımlık rastgele
;         bir izin belirteci (.ol-uninstall) yazılır.
;      3) Kaldırma programı "--ol-permit=<belirteç>" bayrağıyla başlatılır.
;
;    Kaldırma programı belirteci hem komut satırından hem de dosyadan okuyup
;    eşleştirir. Hiçbiri yoksa / eşleşmiyorsa HİÇBİR koşulda çalışmaz ve
;    izin dosyasını derhal siler (yeniden kullanılamaz). Denetim Masası,
;    "Programlar ve Özellikler" ve doğrudan Uninstall*.exe çalıştırması da
;    aynı engelle karşılaşır.
!macro customUnInit
  Push $R0
  Push $R1
  Push $R2
  Push $R3

  StrCpy $R3 "0"

  ; 1) komut satırı izin belirteci
  ClearErrors
  ${GetParameters} $R0
  ${GetOptions} $R0 "--ol-permit=" $R1
  IfErrors ol_noPermit
  StrCmp $R1 "" ol_noPermit

  ; 2) tek kullanımlık izin dosyası
  IfFileExists "$INSTDIR\.ol-uninstall" 0 ol_noPermit
  FileOpen $R0 "$INSTDIR\.ol-uninstall" r
  StrCmp $R0 "" ol_noPermit
  FileRead $R0 $R2
  FileClose $R0

  ; dosya sonundaki olası satır sonu karakterlerini temizle
ol_trimEol:
  StrLen $R0 $R2
  IntCmp $R0 0 ol_trimDone ol_trimDone 0
  IntOp $R0 $R0 - 1
  StrCpy $R0 $R2 1 $R0
  StrCmp $R0 "$\r" ol_trimCut
  StrCmp $R0 "$\n" ol_trimCut
  Goto ol_trimDone
ol_trimCut:
  StrLen $R0 $R2
  IntOp $R0 $R0 - 1
  StrCpy $R2 $R2 $R0
  Goto ol_trimEol
ol_trimDone:

  ; izin dosyası tek kullanımlıktır: okunduğu anda silinir
  Delete "$INSTDIR\.ol-uninstall"
  StrCmp $R2 $R1 0 ol_noPermit
  StrCpy $R3 "1"

ol_noPermit:
  StrCmp $R3 "1" ol_permitOk
  MessageBox MB_OK|MB_ICONSTOP \
    "OptimusLock kaldırılamaz.$\r$\n$\r$\nBu program yalnızca uygulama içindeki$\r$\nAyarlar - Kaldır bölümünden kaldırılabilir.$\r$\nOrada optimuslock-kurulum.json anahtarı doğrulanır ve$\r$\nyalnızca o bölümden kaldırma yetkisi verilir.$\r$\n$\r$\nKaldırma iptal edildi."
  SetErrorLevel 1
  Quit

ol_permitOk:
  Pop $R3
  Pop $R2
  Pop $R1
  Pop $R0
!macroend

; --------------------------------------------------------------------------
; 10) Kaldırma: bileşenlerin eklediği kısayollar ve Run girdisi
; --------------------------------------------------------------------------
;    NSIS 3.0.4.1'de $USERDESKTOP / $COMMONDESKTOP gibi takma adlar yok; bu
;    yüzden SetShellVarContext ile önce current sonra all denenir — kurulum
;    hangi bağlamda yazdıysa kısayol oradan silinir, sonra bağlam geri konur.
!macro customUnInstall
  ; Eski sürümlerden kalma Akıllı Tahta kısayollarını da temizle.
  SetShellVarContext current
  Delete "$DESKTOP\Akıllı Tahta.lnk"
  Delete "$SMPROGRAMS\Akıllı Tahta.lnk"
  SetShellVarContext all
  Delete "$DESKTOP\Akıllı Tahta.lnk"
  Delete "$SMPROGRAMS\Akıllı Tahta.lnk"

  ${if} $installMode == "all"
    SetShellVarContext all
    DeleteRegValue HKLM "${OL_RUN_KEY}" "${OL_RUN_VALUE}"
  ${else}
    SetShellVarContext current
    DeleteRegValue HKCU "${OL_RUN_KEY}" "${OL_RUN_VALUE}"
  ${endIf}
!macroend

; ==========================================================================
; BURADA BİTER. nsis-templates\installer.nsi dosyası build_nsis.ps1
; tarafından bu dosyanın sonuna eklenir (bkz. dosya başlığı).
; ==========================================================================
