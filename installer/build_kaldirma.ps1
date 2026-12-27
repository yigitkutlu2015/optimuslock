# OptimusLock - Tam Kaldirma Araci (Windows) NSIS derleme betigi.
# Cikti: dist\OptimusLock Kaldirma Araci.exe
#
# Kullanim:
#   powershell -ExecutionPolicy Bypass -File installer\build_kaldirma.ps1
#   istege bagli: -Makensis <makensis.exe yolu>  -OutDir <cikti dizini>
param(
    [string]$Makensis = '',
    [string]$OutDir   = ''
)
$ErrorActionPreference = 'Stop'

$InstallerDir = $PSScriptRoot
$Root = Split-Path $InstallerDir -Parent
if (-not $OutDir) { $OutDir = Join-Path $Root 'dist' }

# --- makensis bul: parametre -> NSIS_MAKENSIS -> PATH -> Program Files -> electron-builder onbellek
$cands = @()
if ($Makensis)       { $cands += $Makensis }
if ($env:NSIS_MAKENSIS) { $cands += $env:NSIS_MAKENSIS }
$onPath = Get-Command 'makensis.exe' -ErrorAction SilentlyContinue
if ($onPath)         { $cands += $onPath.Source }
foreach ($pf in @($env:ProgramFiles, ${env:ProgramFiles(x86)})) {
    if ($pf) { $cands += (Join-Path $pf 'NSIS\Bin\makensis.exe') }
}
$eb = Join-Path $env:LOCALAPPDATA 'electron-builder\cache\nsis'
if (Test-Path $eb) {
    Get-ChildItem $eb -Directory -ErrorAction SilentlyContinue | ForEach-Object {
        $cands += (Join-Path $_.FullName 'Bin\makensis.exe')
        $cands += (Join-Path $_.FullName 'makensis.exe')
    }
}
$mk = $cands | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $mk) { throw 'makensis.exe bulunamadi (NSIS_MAKENSIS ortam degiskenini ayarlayin).' }
Write-Host "makensis: $mk"

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$out = Join-Path $OutDir 'OptimusLock Kaldirma Araci.exe'
$script = Join-Path $InstallerDir 'KaldirmaAraci.nsi'

Push-Location $InstallerDir
try {
    & $mk "/DOUTFILE=$out" $script
    if ($LASTEXITCODE -ne 0) { throw "makensis basarisiz (kod $LASTEXITCODE)" }
}
finally { Pop-Location }

if (-not (Test-Path $out)) { throw "Cikti olusmadi: $out" }
$hash = (Get-FileHash $out -Algorithm SHA256).Hash
$len  = (Get-Item $out).Length
Write-Host "OK    : $out"
Write-Host "SHA256: $hash"
Write-Host "Boyut : $([math]::Round($len/1KB,1)) KB"
