# 本地机器依赖只有一个来源，与 CMakeUserPresets.json 共用。
$presetFile = Join-Path (Split-Path $PSScriptRoot -Parent) 'CMakeUserPresets.json'
if (!(Test-Path -LiteralPath $presetFile)) {
    throw 'Copy CMakeUserPresets.json.example to CMakeUserPresets.json and set local dependency paths.'
}
$userPresets = Get-Content -LiteralPath $presetFile -Raw | ConvertFrom-Json
$dependencies = $userPresets.configurePresets | Where-Object name -eq 'local-dependencies'
if (!$dependencies) { throw 'Missing local-dependencies preset in CMakeUserPresets.json.' }
foreach ($property in $dependencies.environment.PSObject.Properties) {
    [Environment]::SetEnvironmentVariable($property.Name, [string]$property.Value, 'Process')
}
$env:EM_CONFIG = Join-Path $env:EMSDK '.emscripten'
$env:PATH = "$(Split-Path $env:NINJA_EXE -Parent);$env:QT_DESKTOP_ROOT/bin;$env:EMSDK/upstream/emscripten;$env:PATH"
