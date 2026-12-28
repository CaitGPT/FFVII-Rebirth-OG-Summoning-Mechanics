param([string]$ModBase = '', [string]$BuildDirectory = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\tests'))
# Builds and runs the offline tests (tests\*.cpp) with the CMake named in tools\build-config.local.json.
# sites_test runs the mod's resolver over the game executables named there as steamExe and epicExe (either may be left
# out); it reads the files and runs nothing in them. manifest_test.py checks reLink's settings page with the Python
# named there. Exit code 0 when every check passes.
$ErrorActionPreference = 'Stop'
$config = Get-Content -LiteralPath (Join-Path (Split-Path $PSScriptRoot -Parent) 'tools\build-config.local.json') -Raw | ConvertFrom-Json
if (-not $ModBase) { $ModBase = @("$PSScriptRoot\..\native\modbase", "$PSScriptRoot\..\..\FFVII-Rebirth-Mod-Base") | Where-Object { Test-Path "$_\CMakeLists.txt" } | Select-Object -First 1 }
if (-not $ModBase) { throw 'The Rebirth mod base was not found; give its folder with -ModBase.' }
$ModBase = (Resolve-Path $ModBase).Path -replace '\\', '/'
& $config.cmake "-DMOD_BASE=$ModBase" -S $PSScriptRoot -B $BuildDirectory -G 'Visual Studio 17 2022' -A x64 | Out-Host
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }
& $config.cmake --build $BuildDirectory --config Release -- /m:2 /nodeReuse:false /v:minimal | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
$failed = 0
foreach ($test in 'logic_test') {
    & (Join-Path $BuildDirectory "Release\$test.exe")
    if ($LASTEXITCODE -ne 0) { $failed++ }
}
if ($config.PSObject.Properties['python']) {
    & $config.python (Join-Path $PSScriptRoot 'manifest_test.py')
    if ($LASTEXITCODE -ne 0) { $failed++ }
} else {
    Write-Host 'manifest test: skipped (no python in tools\build-config.local.json)'
}
$exes = @()
if ($config.PSObject.Properties['steamExe'] -and (Test-Path -LiteralPath $config.steamExe)) { $exes += "steam=$($config.steamExe)" }
if ($config.PSObject.Properties['epicExe'] -and (Test-Path -LiteralPath $config.epicExe)) { $exes += "epic=$($config.epicExe)" }
if ($exes.Count -gt 0) {
    & (Join-Path $BuildDirectory 'Release\sites_test.exe') @exes
    if ($LASTEXITCODE -ne 0) { $failed++ }
    foreach ($exe in $exes) {   # find_test: the same with the mod base, one EXE per run
        Write-Host "== $exe"
        & (Join-Path $BuildDirectory 'Release\find_test.exe') $exe.Substring($exe.IndexOf('=') + 1)
        if ($LASTEXITCODE -ne 0) { $failed++ }
    }
    $global:LASTEXITCODE = 0
    if ($LASTEXITCODE -ne 0) { $failed++ }
} else {
    Write-Host 'sites test: skipped (no steamExe or epicExe in tools\build-config.local.json)'
}
exit $failed
