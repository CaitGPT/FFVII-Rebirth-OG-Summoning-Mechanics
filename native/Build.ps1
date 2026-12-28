param([string]$ModBase = '', [string]$BuildDirectory = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\mod'))
# Builds OG Summoning Mechanics: build\mod\OGSummoningMechanics.mod.dll, which goes in End\Mods\OGSummoningMechanics\.
# Needs Visual Studio 2022's C++ build tools and the Rebirth mod base (native\modbase, or its folder beside this repo's, or -ModBase).
# tools\build-config.local.json (not in git) may name the tools: { "vcvars": "...\\vcvars64.bat" }
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $ModBase) { $ModBase = @("$PSScriptRoot\modbase", "$root\..\FFVII-Rebirth-Mod-Base") | Where-Object { Test-Path "$_\CMakeLists.txt" } | Select-Object -First 1 }
if (-not $ModBase) { throw 'The Rebirth mod base was not found; give its folder with -ModBase.' }
$ModBase = (Resolve-Path $ModBase).Path -replace '\\', '/'
$configPath = "$root\tools\build-config.local.json"
$vcvars = if (Test-Path $configPath) { (Get-Content $configPath -Raw | ConvertFrom-Json).vcvars }
if (-not $vcvars) { $vcvars = Join-Path (& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath) 'VC\Auxiliary\Build\vcvars64.bat' }
New-Item -ItemType Directory -Force $BuildDirectory | Out-Null
$bat = Join-Path $BuildDirectory 'build.bat'
Set-Content -LiteralPath $bat -Encoding ascii -Value @"
@echo off
call "$vcvars" >nul 2>nul
cmake -S "$PSScriptRoot" -B "$BuildDirectory" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DMOD_BASE=$ModBase" || exit /b 1
cmake --build "$BuildDirectory" || exit /b 1
"@
& cmd.exe /c $bat
if ($LASTEXITCODE -ne 0) { throw 'build failed' }
Get-FileHash -Algorithm SHA256 -LiteralPath "$BuildDirectory\OGSummoningMechanics.mod.dll"
