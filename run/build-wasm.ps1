[CmdletBinding()]
param(
    [ValidateSet('singlethread', 'multithread')][string]$Kit = 'multithread',
    [string]$QtRoot = 'D:\ProgramFiles\Qt\6.12.1',
    [string]$EmsdkRoot = 'D:\ProgramFiles\emsdk',
    [string]$HostQt = '',
    [string]$Python = '',
    [ValidateRange(1, 64)][int]$Jobs = 4
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
if (!$HostQt) { $HostQt = Join-Path $QtRoot 'msvc2022_64' }
if (!$Python) { $Python = Join-Path $PSScriptRoot 'server\.venv\Scripts\python.exe' }
if (!(Test-Path $Python)) { throw "Python not found: $Python. Create run/server/.venv and install requirements.txt." }
if (!(Test-Path "$EmsdkRoot\emsdk_env.bat")) { throw "Install Emscripten 5.0.5 in $EmsdkRoot first." }

# Import the SDK's process environment without changing global/user PATH.
$sdkEnv = & $env:ComSpec /d /c "set EMSDK_QUIET=1&& `"$EmsdkRoot\emsdk_env.bat`" >nul && set"
if ($LASTEXITCODE) { throw 'emsdk_env.bat failed' }
foreach ($line in $sdkEnv) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($matches[1], $matches[2], 'Process')
    }
}
$version = & emcc --version
if ($LASTEXITCODE -or ($version -join "`n") -notmatch '\b5\.0\.5\b') {
    throw 'Qt 6.12 requires Emscripten 5.0.5; run emsdk install 5.0.5 and emsdk activate 5.0.5.'
}
$ninja = Join-Path (Split-Path $QtRoot -Parent) 'Tools\Ninja\ninja.exe'
if (!(Test-Path $ninja)) { $ninja = (Get-Command ninja -ErrorAction Stop).Source }
$kits = @($Kit)
foreach ($variant in $kits) {
    $qtKit = Join-Path $QtRoot "wasm_$variant"
    $build = Join-Path $repo "build\wasm-$variant"
    $site = Join-Path $PSScriptRoot 'server\www'
    & cmake -S $repo -B $build -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" `
        "-DCMAKE_TOOLCHAIN_FILE=$qtKit/lib/cmake/Qt6/qt.toolchain.cmake" `
        "-DQT_HOST_PATH=$HostQt" "-DCMAKE_PREFIX_PATH=$qtKit" `
        '-DCMAKE_BUILD_TYPE=Release' '-DMIZUKI_BUILD_TESTS=OFF'
    if ($LASTEXITCODE) { throw "Configure failed: $variant" }
    & cmake --build $build --parallel $Jobs
    if ($LASTEXITCODE) { throw "Build failed: $variant" }
    & $Python "$PSScriptRoot\server\build_static.py" --output $site
    if ($LASTEXITCODE) { throw "Static export failed: $variant" }
    Write-Host "Published $variant -> $site"
}
