#Requires -Version 5.1
<#
.SYNOPSIS
    OptimusLock NSIS kurulum dosyasını derler.

.DESCRIPTION
    electron-builder 25.1.8'in NSIS hedefiyle birebir aynı "iki geçiş" akışını
    uygular:

      1. geçiş  - BUILD_UNINSTALLER tanımlanarak geçici bir "kurulum" (stub)
                  derlenir ve çalıştırılır; bu, kaldırma programını üretir.
      2. geçiş  - kaldırma programı, kurulum dosyasının içine gömülerek asıl
                  "OptimusLock Setup 1.0.0.exe" üretilir.

    Şablonlar: installer\nsis-templates\  (electron-builder templates\nis,
                MIT, atıf için LICENSE-attribution.txt'ye bakın)
    Başlık    : installer\OptimusLock.nsi
    Eklentiler: installer\nsis-plugins\x86-unicode\

.PARAMETER PayloadDir
    windeployqt ile hazırlanmış uygulama klasörü (varsayılan: C:\olbuild\OptimusLock-build)

.PARAMETER StageDir
    Kuruluma gömülecek temiz klasör (varsayılan: C:\olbuild\OptimusLock-stage).
    Build klasöründeki derleme artıkları (CMakeFiles, ninja vb.) buraya kopyalanmaz.

.PARAMETER Makensis
    makensis.exe yolu. Verilmezse aranır: NSIS_MAKENSIS ortam değişkeni ->
    PATH -> C:\Program Files\NSIS -> electron-builder önbelleği.

.PARAMETER PackageDir
    Kurulum dosyasının kopyalanacağı dağıtım klasörü.
    Verilmezse Masaüstü'ndeki "OptimusLock-Kurulum" klasörü kullanılır.

.PARAMETER SkipStage
    Aşama (stage) kopyalamayı atlar; hız için yalnızca yeniden derler.

.PARAMETER SkipPackage
    Dağıtım klasörüne kopyalamaz.

.PARAMETER KeepTemps
    Geçici stub.exe ve uninstaller.exe dosyalarını silmez.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File installer\build_nsis.ps1
#>
[CmdletBinding()]
param(
    [string]$PayloadDir = 'C:\olbuild\OptimusLock-build',
    [string]$StageDir   = 'C:\olbuild\OptimusLock-stage',
    [string]$Makensis   = '',
    [string]$PackageDir = '',
    [switch]$SkipStage,
    [switch]$SkipPackage,
    [switch]$KeepTemps
)

$ErrorActionPreference = 'Stop'

function Write-Step([string]$Text) {
    Write-Host ''
    Write-Host ("==> " + $Text) -ForegroundColor Cyan
}
function Write-Note([string]$Text) {
    Write-Host ("    " + $Text) -ForegroundColor DarkGray
}
function Fail([string]$Text) {
    Write-Host ''
    Write-Host ("HATA: " + $Text) -ForegroundColor Red
    exit 1
}

# --------------------------------------------------------------------------
# 1) Yollar
# --------------------------------------------------------------------------
$InstallerDir   = $PSScriptRoot                        # ...\OptimusLock\installer
$ProjectDir     = Split-Path -Parent $InstallerDir     # ...\OptimusLock
$HeaderFile     = Join-Path $InstallerDir 'OptimusLock.nsi'
$TemplatesDir   = Join-Path $InstallerDir 'nsis-templates'
$TemplateScript = Join-Path $TemplatesDir 'installer.nsi'
# Baslik + sablon birlestirilerek KOK SCRIPT nsis-templates icinde olur;
# boylece sablon dosyalari NSIS'in kendi Include dizinindeki ayni isimli
# dosyalardan (orn. MultiUser.nsh) once bulunur.
$CombinedFile   = Join-Path $TemplatesDir '_combined.nsi'
$BuildDir       = Join-Path $InstallerDir '_build'
$DistDir        = Join-Path $ProjectDir 'dist'
$SetupName      = 'OptimusLock Setup 1.0.0.exe'
$SetupExe       = Join-Path $DistDir $SetupName
$StubExe        = Join-Path $BuildDir 'stub.exe'
$Uninstaller    = Join-Path $BuildDir 'uninstaller.exe'
$IconFile       = Join-Path $ProjectDir 'resources\optimuslock.ico'

if (-not (Test-Path $HeaderFile)) { Fail "NSIS baslik dosyasi yok: $HeaderFile" }
if (-not (Test-Path $TemplateScript)) { Fail "Sahlon dosyasi yok: $TemplateScript" }
if (-not (Test-Path (Join-Path $TemplatesDir 'generated\messages.nsh'))) {
    Fail "LangString dosyalari uretilmemis. once: node installer\regen_nsis_messages.js"
}
if (-not (Test-Path $IconFile)) { Fail "Ikon dosyasi yok: $IconFile" }

if ($PackageDir -eq '') {
    $desktop = [Environment]::GetFolderPath('Desktop')
    if ($desktop) { $PackageDir = Join-Path $desktop 'OptimusLock-Kurulum' }
}

# --------------------------------------------------------------------------
# 2) makensis.exe bul
# --------------------------------------------------------------------------
function Find-Makensis([string]$Explicit) {
    $candidates = @()
    if ($Explicit) { $candidates += $Explicit }
    if ($env:NSIS_MAKENSIS) { $candidates += $env:NSIS_MAKENSIS }

    $onPath = Get-Command 'makensis.exe' -ErrorAction SilentlyContinue
    if ($onPath) { $candidates += $onPath.Source }

    $pf  = $env:ProgramFiles
    $pf8 = ${env:ProgramFiles(x86)}
    if ($pf)  { $candidates += (Join-Path $pf  'NSIS\Bin\makensis.exe') }
    if ($pf8) { $candidates += (Join-Path $pf8 'NSIS\Bin\makensis.exe') }

    # electron-builder onbellek: nsis-3.x.x\Bin\makensis.exe
    $cache = Join-Path $env:LOCALAPPDATA 'electron-builder\Cache\nsis'
    if (Test-Path $cache) {
        $dirs = Get-ChildItem -Path $cache -Directory -Filter 'nsis-*' -ErrorAction SilentlyContinue |
                Sort-Object Name -Descending
        foreach ($d in $dirs) { $candidates += (Join-Path $d.FullName 'Bin\makensis.exe') }
    }

    foreach ($c in $candidates) {
        if ($c -and (Test-Path -LiteralPath $c)) { return (Resolve-Path -LiteralPath $c).Path }
    }
    return $null
}

# --------------------------------------------------------------------------
# 3) Hazirlik: payload dogrulama + temiz asama (stage) olusturma
# --------------------------------------------------------------------------
Write-Step 'Ortam hazirligi'

$makensis = Find-Makensis $Makensis
if (-not $makensis) {
    Fail 'makensis.exe bulunamadi. NSIS kurun veya -Makensis <yol> verin ya da NSIS_MAKENSIS ortam degiskenini ayarlayin.'
}
Write-Note "makensis : $makensis"

if (-not (Test-Path (Join-Path $PayloadDir 'OptimusLock.exe'))) {
    Fail "Payload yok veya eksik: $PayloadDir`nOnce uygulamayi derleyin (windeployqt dahil)."
}
Write-Note "payload  : $PayloadDir"

if (-not $SkipStage) {
    Write-Step "Temiz asama hazirlaniyor (stage): $StageDir"
    # Derleme artiklari asamaya girmez:
    $skipDirs  = @('.qt', 'CMakeFiles', 'OptimusLock_autogen')
    $skipFiles = @('.ninja_deps', '.ninja_log', 'build.ninja', 'CMakeCache.txt',
                   'cmake_install.cmake', 'compile_commands.json', '*.obj', '*.pdb')
    $rx = @($PayloadDir, $StageDir, '/MIR', '/NFL', '/NDL', '/NJH', '/NP', '/R:2', '/W:1',
            '/XD') + $skipDirs + @('/XF') + $skipFiles
    & robocopy @rx | Out-Null
    if ($LASTEXITCODE -ge 8) { Fail "robocopy basarisiz (kod $LASTEXITCODE)" }
    $global:LASTEXITCODE = 0   # robocopy 0-7 arasi basari sayilir
}
if (-not (Test-Path (Join-Path $StageDir 'OptimusLock.exe'))) {
    Fail "Asama klasorunde OptimusLock.exe yok: $StageDir"
}

$stageBytes = (Get-ChildItem -Path $StageDir -Recurse -File -ErrorAction Stop |
               Measure-Object -Property Length -Sum).Sum
$stageKb = [int][math]::Max(1, [math]::Ceiling($stageBytes / 1KB))
Write-Note ("payload boyutu : {0:N1} MB ({1} KB)" -f ($stageBytes / 1MB), $stageKb)

# --------------------------------------------------------------------------
# 4) cikti klasorleri + basligin sablonla birlestirilmesi
# --------------------------------------------------------------------------
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
New-Item -ItemType Directory -Force -Path $DistDir  | Out-Null
Remove-Item -LiteralPath $SetupExe, $StubExe, $Uninstaller, $CombinedFile -Force -ErrorAction SilentlyContinue

Write-Step 'Baslik + sablon birlestiriliyor'
# electron-builder: script = sharedHeader + computeFinalScript(installer.nsi)
# UTF-8 BOM ile yazilir (NSIS BOM'dan kodlamayi otomatik tespit eder).
$headerText = [System.IO.File]::ReadAllText($HeaderFile, [System.Text.UTF8Encoding]::new($false))
$scriptText = [System.IO.File]::ReadAllText($TemplateScript, [System.Text.UTF8Encoding]::new($false))
$combined   = $headerText.TrimEnd() + "`r`n`r`n" + $scriptText
[System.IO.File]::WriteAllText($CombinedFile, $combined, [System.Text.UTF8Encoding]::new($true))
Write-Note "uretilen   : $CombinedFile"
Write-Note ("satir sayisi: {0}" -f ($combined -split "`r?`n").Count)

$commonArgs = @(
    '-WX',
    '-INPUTCHARSET', 'UTF8',
    "-DOL_ROOT=$ProjectDir",
    "-DAPP_BUILD_DIR=$StageDir",
    "-DESTIMATED_SIZE=$stageKb",
    "-DAPP_64_UNPACKED_SIZE=$stageKb"
)

# Kok script nsis-templates klasorunde oldugundan calisma dizini de orasi olur.
Push-Location $TemplatesDir
try {
    # ----------------------------------------------------------------------
    # 5) 1. gecis: kaldirma programi (uninstaller) uretimi
    # ----------------------------------------------------------------------
    Write-Step '1. gecis: kaldirma programi uretiliyor'
    & $makensis @commonArgs '-DBUILD_UNINSTALLER' $CombinedFile
    if ($LASTEXITCODE -ne 0) { Fail "makensis 1. gecis basarisiz (kod $LASTEXITCODE)" }
    if (-not (Test-Path $StubExe)) { Fail "stub uretilmedi: $StubExe" }

    # Stub calistirilir -> WriteUninstaller kaldirma programini yazar.
    # (electron-builder ayni seyi "run installer once" ile yapar.)
    Write-Note "calistiriliyor: $StubExe"
    $p = Start-Process -FilePath $StubExe -WorkingDirectory $BuildDir -Wait -PassThru
    if ($p.ExitCode -ne 0) { Fail "stub calistirmasi basarisiz (kod $($p.ExitCode))" }
    if (-not (Test-Path $Uninstaller)) { Fail "kaldirma programi uretilmedi: $Uninstaller" }

    # ----------------------------------------------------------------------
    # 6) 2. gecis: kaldirma programi gomulu asil kurulum dosyasi
    # ----------------------------------------------------------------------
    Write-Step '2. gecis: kurulum dosyasi derleniyor'
    & $makensis @commonArgs $CombinedFile
    if ($LASTEXITCODE -ne 0) { Fail "makensis 2. gecis basarisiz (kod $LASTEXITCODE)" }
}
finally {
    Pop-Location
}

if (-not (Test-Path $SetupExe)) { Fail "kurulum dosyasi yok: $SetupExe" }

# --------------------------------------------------------------------------
# 7) Temizlik + dagitim
# --------------------------------------------------------------------------
if (-not $KeepTemps) {
    Remove-Item -LiteralPath $StubExe, $Uninstaller, $CombinedFile -Force -ErrorAction SilentlyContinue
}

if (-not $SkipPackage -and $PackageDir) {
    Write-Step "Dagitim klasoru guncelleniyor: $PackageDir"
    New-Item -ItemType Directory -Force -Path $PackageDir | Out-Null
    Copy-Item -LiteralPath $SetupExe -Destination $PackageDir -Force

    # Eski (saf Win32) paketi kaldir: Kurulum.exe + app\ klasoru artik gereksiz,
    # NSIS kurulum dosyasi her seyi icine gomuyor.
    $legacy = Join-Path $PackageDir 'Kurulum.exe'
    if (Test-Path $legacy) {
        Remove-Item -LiteralPath $legacy -Force
        Write-Note 'eski Kurulum.exe silindi'
    }
    $legacyApp = Join-Path $PackageDir 'app'
    if (Test-Path $legacyApp) {
        Remove-Item -LiteralPath $legacyApp -Recurse -Force
        Write-Note 'eski app\ klasoru silindi'
    }
}

# --------------------------------------------------------------------------
# 8) Ozet
# --------------------------------------------------------------------------
$info = Get-Item -LiteralPath $SetupExe
$hash = (Get-FileHash -LiteralPath $SetupExe -Algorithm SHA256).Hash

Write-Step 'Kurulum dosyasi hazir'
Write-Host ("    Dosya    : " + $SetupExe)
Write-Host ("    Boyut    : {0:N1} MB" -f ($info.Length / 1MB))
Write-Host ("    SHA256   : " + $hash)
if (-not $SkipPackage -and $PackageDir) {
    Write-Host ("    Paket    : " + (Join-Path $PackageDir $SetupName))
}
Write-Host ''
Write-Host '    Test icin:' -ForegroundColor DarkGray
Write-Host ('      sessiz kurulum   : "' + $SetupExe + '" /S') -ForegroundColor DarkGray
Write-Host ('      sessiz kaldirma : "C:\Users\<kullanici>\AppData\Local\Programs\OptimusLock\Uninstall OptimusLock.exe" /S /currentuser') -ForegroundColor DarkGray
Write-Host ''
