[CmdletBinding()]
param(
    [string]$QtRoot = '',
    [string]$VsDevCmd = '',
    [int]$Jobs = 4,
    [switch]$CaptureTool
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot/preset-env.ps1"
if (!$QtRoot) { $QtRoot = $env:QT_DESKTOP_ROOT }
if (!$VsDevCmd) { $VsDevCmd = $env:MSVC_DEVCMD }
$build = Join-Path $repo 'build/tests'
if (!(Test-Path -LiteralPath $VsDevCmd)) { throw "VS developer environment not found: $VsDevCmd" }
New-Item -ItemType Directory -Force -Path $build | Out-Null
$envScript = Join-Path $build 'msvc-env.cmd'
@('@echo off', ('call "{0}" -arch=x64 >nul' -f $VsDevCmd), 'if errorlevel 1 exit /b 1', 'set') | Set-Content $envScript
$sdkEnv = & $env:ComSpec /d /c $envScript
if ($LASTEXITCODE) { throw 'MSVC environment setup failed' }
foreach ($line in $sdkEnv) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($matches[1], $matches[2], 'Process')
    }
}
$ninja = $env:NINJA_EXE
if (!(Test-Path $ninja)) { $ninja = (Get-Command ninja -ErrorAction Stop).Source }
& cmake -S "$repo/tests" -B $build -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" `
    "-DCMAKE_PREFIX_PATH=$QtRoot" '-DCMAKE_BUILD_TYPE=Release' "-DMIZUKI_BUILD_CAPTURE_TOOL=$($CaptureTool.IsPresent)"
if ($LASTEXITCODE) { throw 'Test configure failed' }
& cmake --build $build --parallel $Jobs
if ($LASTEXITCODE) { throw 'Test build failed' }
$env:PATH = "$QtRoot/bin;$env:PATH"
& ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE) { throw 'Tests failed' }
