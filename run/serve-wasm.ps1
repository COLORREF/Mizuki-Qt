[CmdletBinding()]
param(
    [ValidateSet('singlethread', 'multithread')][string]$Kit = 'singlethread',
    [int]$Port = 0
)
$ErrorActionPreference = 'Stop'
if (!$Port) { $Port = if ($Kit -eq 'singlethread') { 8001 } else { 8002 } }
$repo = Split-Path $PSScriptRoot -Parent
$site = Join-Path $repo "build\wasm-$Kit\site"
if (!(Test-Path "$site\Mizuki-Qt.wasm")) { throw "Build $Kit first: ./run/build-wasm.ps1 -Kit $Kit" }
$previousRoot = $env:MIZUKI_WWW_ROOT
try {
    $env:MIZUKI_WWW_ROOT = $site
    Write-Host "$Kit : http://127.0.0.1:$Port/ (Ctrl+C to stop)"
    & "$PSScriptRoot\server\.venv\Scripts\python.exe" "$PSScriptRoot\server\manage.py" runserver "127.0.0.1:$Port" --noreload --nostatic
    if ($LASTEXITCODE) { throw "Django exited: $LASTEXITCODE" }
} finally { $env:MIZUKI_WWW_ROOT = $previousRoot }
