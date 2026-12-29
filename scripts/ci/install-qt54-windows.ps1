# Installs Qt 5.4.2 for MinGW 4.9.1 (32-bit) plus the MinGW 4.9.1 toolchain without running the
# installer GUI: the official offline installer embeds its components as 7z archives, which are
# carved out with "7z -t#" and the Qt/MinGW ones extracted. A qt.conf makes the unpatched qmake
# relocatable.
#
#   powershell -File scripts\ci\install-qt54-windows.ps1 [-Target C:\Qt\Qt5.4.2]
param([string]$Target = "C:\Qt\Qt5.4.2")
$ErrorActionPreference = "Stop"

$url = "https://download.qt.io/archive/qt/5.4/5.4.2/qt-opensource-windows-x86-mingw491_opengl-5.4.2.exe"
$work = Join-Path $env:RUNNER_TEMP "qt542"
if (-not $env:RUNNER_TEMP) { $work = Join-Path $env:TEMP "qt542" }
New-Item -ItemType Directory -Force -Path $work | Out-Null
$exe = Join-Path $work "qt-installer.exe"

Write-Host "Downloading $url"
curl.exe -L --fail --retry 3 -o $exe $url
if ($LASTEXITCODE -ne 0) { throw "download failed" }

$payload = Join-Path $work "payload"
New-Item -ItemType Directory -Force -Path $payload | Out-Null
& 7z x "-t#" $exe "-o$payload" -y | Out-Null
if ($LASTEXITCODE -ne 0) { throw "could not split the installer" }

New-Item -ItemType Directory -Force -Path $Target | Out-Null
$used = 0
foreach ($f in Get-ChildItem -Path $payload -Filter *.7z) {
    $paths = & 7z l -slt $f.FullName | Select-String -Pattern '^Path = ' | Select-Object -Skip 1 -First 5
    $text = ($paths | ForEach-Object { $_.Line }) -join "`n"
    if ($text -match 'Path = (5\.4[\\/]mingw491_32|Tools[\\/]mingw491_32)[\\/]') {
        Write-Host "Extracting $($f.Name) ($([math]::Round($f.Length / 1MB)) MB)"
        & 7z x $f.FullName "-o$Target" -y | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "extract failed: $($f.Name)" }
        $used++
    }
}
if ($used -lt 2) { throw "Qt/MinGW archives not found in the installer" }

$qtBin = Join-Path $Target "5.4\mingw491_32\bin"
Set-Content -Path (Join-Path $qtBin "qt.conf") -Value "[Paths]`r`nPrefix=..`r`n" -Encoding Ascii
Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue

& (Join-Path $qtBin "qmake.exe") -v
if ($LASTEXITCODE -ne 0) { throw "qmake does not run" }
& (Join-Path $Target "Tools\mingw491_32\bin\g++.exe") --version
