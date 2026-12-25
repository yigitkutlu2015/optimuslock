#Requires -Version 5.1
<#
.SYNOPSIS
    OptimusLock Yönetim ve Dijital Pano NSIS kurulum dosyalarını derler.

.DESCRIPTION
    installer\YardimciKurulum.nsi şablonunu iki kez (Yönetim, Pano) derler.
    Payload klasörleri windeployqt ile hazırlanmış olmalıdır:
      C:\olbuild\opt-yonetim\OptimusLockYonetim.exe  (+ Qt DLL'leri)
      C:\olbuild\opt-pano\OptimusLockPano.exe        (+ Qt DLL'leri)

    Çıktılar proje dist\ klasörüne yazılır:
      OptimusLock Yönetim Setup 1.0.0.exe
      OptimusLock Pano Setup 1.0.0.exe

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File installer\build_yardimci.ps1
#>
[CmdletBinding()]
param(
    [string]$Root = '',
    [string]$Makensis = '',
    [string]$DistDir = ''
)

$ErrorActionPreference = 'Stop'

$InstallerDir = $PSScriptRoot
if (-not $Root) { $Root = Split-Path -Parent $InstallerDir }
if (-not $DistDir) { $DistDir = Join-Path $Root 'dist' }
$script = Join-Path $InstallerDir 'YardimciKurulum.nsi'

function Fail([string]$t) { Write-Host "HATA: $t" -ForegroundColor Red; exit 1 }

if (-not (Test-Path -LiteralPath $script)) { Fail "NSIS şablonu yok: $script" }
if (-not (Test-Path -LiteralPath (Join-Path $Root 'resources\optimuslock.ico'))) {
    Fail "İkon yok: resources\optimuslock.ico"
}

if (-not $Makensis) {
    $c = @()
    if ($env:NSIS_MAKENSIS) { $c += $env:NSIS_MAKENSIS }
    $onPath = Get-Command 'makensis.exe' -ErrorAction SilentlyContinue
    if ($onPath) { $c += $onPath.Source }
    if ($env:ProgramFiles) { $c += (Join-Path $env:ProgramFiles 'NSIS\Bin\makensis.exe') }
    $cache = Join-Path $env:LOCALAPPDATA 'electron-builder\Cache\nsis'
    if (Test-Path $cache) {
        Get-ChildItem $cache -Directory -Filter 'nsis-*' -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending |
            ForEach-Object { $c += (Join-Path $_.FullName 'Bin\makensis.exe') }
    }
    $Makensis = $c | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
}
if (-not $Makensis) { Fail 'makensis.exe bulunamadı (NSIS_MAKENSIS ortam değişkenini ayarlayın).' }
Write-Host "makensis: $Makensis"

New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

$apps = @(
    @{
        Key     = 'OptimusLockYonetim'
        Exe     = 'OptimusLockYonetim.exe'
        DirName = 'OptimusLock Yönetim'
        Link    = 'OptimusLock Yönetim'
        Display = 'OptimusLock Yönetim'
        Desc    = 'OptimusLock Yönetim — ana yönetim programı'
        Payload = 'C:\olbuild\opt-yonetim'
        Out     = (Join-Path $DistDir 'OptimusLock Yönetim Setup 1.0.0.exe')
    },
    @{
        Key     = 'OptimusLockPano'
        Exe     = 'OptimusLockPano.exe'
        DirName = 'OptimusLock Pano'
        Link    = 'OptimusLock Pano'
        Display = 'OptimusLock Pano'
        Desc    = 'OptimusLock Dijital Pano — sınıf/ekran panosu'
        Payload = 'C:\olbuild\opt-pano'
        Out     = (Join-Path $DistDir 'OptimusLock Pano Setup 1.0.0.exe')
    }
)

foreach ($a in $apps) {
    if (-not (Test-Path -LiteralPath (Join-Path $a.Payload $a.Exe))) {
        Fail "Payload yok: $($a.Payload)\$($a.Exe)"
    }
    Remove-Item -LiteralPath $a.Out -Force -ErrorAction SilentlyContinue
    Write-Host ''
    Write-Host ("==> " + $a.Display + " kurulum dosyası derleniyor") -ForegroundColor Cyan

    $args = @(
        '-INPUTCHARSET', 'UTF8',
        '-WX',
        "-DOL_ROOT=$Root",
        "-DOL_APP_KEY=$($a.Key)",
        "-DOL_EXE=$($a.Exe)",
        "-DOL_DIRNAME=$($a.DirName)",
        "-DOL_LINK=$($a.Link)",
        "-DOL_DISPLAY_NAME=$($a.Display)",
        "-DOL_DESC=$($a.Desc)",
        "-DOL_VERSION=1.0.0",
        "-DOL_PAYLOAD=$($a.Payload)",
        "-DOL_OUT=$($a.Out)",
        $script
    )
    & $Makensis @args
    if ($LASTEXITCODE -ne 0) { Fail "makensis başarısız: $($a.Display) (kod $LASTEXITCODE)" }
    if (-not (Test-Path -LiteralPath $a.Out)) { Fail "Çıktı yok: $($a.Out)" }
    $f = Get-Item -LiteralPath $a.Out
    $h = (Get-FileHash -LiteralPath $a.Out -Algorithm SHA256).Hash
    Write-Host ("    " + $f.Name + "  ·  " + [math]::Round($f.Length / 1MB, 1) + " MB")
    Write-Host ("    SHA256: " + $h)
}
Write-Host ''
Write-Host 'OK: yardımcı kurulum dosyaları hazır.' -ForegroundColor Green
