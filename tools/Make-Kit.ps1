param(
    [string]$Output = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\kit'),
    [string]$Dll = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\mod\OGSummoningMechanics.mod.dll'),
    [string]$Starter = (Join-Path (Split-Path $PSScriptRoot -Parent) '..\FFVII-Rebirth-Mod-Base\build\starter\d3d9.dll')
)
# Puts together the install folder, laid out from the game's folder, from package\ and the DLL native\Build.ps1 built:
#   <Output>\End\Binaries\Win64\d3d9.dll          the starter, from the Rebirth mod base, the same file in every mod
#   <Output>\End\Mods\OGSummoningMechanics\       OGSummoningMechanics.mod.dll, its .ini and reLink's reFramework.json
# and writes <Output>\SHA256SUMS.txt. <Output> is replaced as a whole, except its logs\ folder; it must be a folder this
# script made (it holds .ogsm-kit) or not exist yet.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not (Test-Path -LiteralPath $Starter)) { throw "No starter at ${Starter}: run the mod base's Build-Starter.ps1 first" }
if (-not (Test-Path -LiteralPath $Dll)) { throw "No DLL at ${Dll}: run native\Build.ps1 first" }
# This script does not build: a DLL without the settings page's version in it is an old one.
$version = (Get-Content -LiteralPath (Join-Path $root 'package\End\Mods\OGSummoningMechanics\reFramework.json') -Raw -Encoding UTF8 | ConvertFrom-Json).version
$text = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($Dll))
if (-not $text.Contains($version)) { throw "$Dll is not version ${version}: run native\Build.ps1 first" }
if (Test-Path -LiteralPath $Output) {
    if (-not (Test-Path -LiteralPath (Join-Path $Output '.ogsm-kit'))) { throw "$Output exists and is not a kit folder; not touching it" }
    Get-ChildItem -LiteralPath $Output -Force | Where-Object Name -ne 'logs' | Remove-Item -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $Output | Out-Null
Set-Content -LiteralPath (Join-Path $Output '.ogsm-kit') -Value 'OG Summoning Mechanics kit (made by tools\Make-Kit.ps1)' -Encoding ascii
Copy-Item -LiteralPath (Join-Path $root 'package\End') -Destination $Output -Recurse
Copy-Item -LiteralPath $Dll -Destination (Join-Path $Output 'End\Mods\OGSummoningMechanics\OGSummoningMechanics.mod.dll')
Copy-Item -LiteralPath (Join-Path (Split-Path $Dll) 'OGSummoningMechanics-reLink.dll') -Destination (Join-Path $Output 'End\Mods\OGSummoningMechanics')
$win64 = Join-Path $Output 'End\Binaries\Win64'
New-Item -ItemType Directory -Force -Path $win64 | Out-Null
Copy-Item -LiteralPath $Starter -Destination (Join-Path $win64 'd3d9.dll')
$sums = Get-ChildItem -LiteralPath (Join-Path $Output 'End') -Recurse -File | Sort-Object FullName | ForEach-Object {
    $rel = $_.FullName.Substring($Output.TrimEnd('\').Length + 1)
    '{0}  {1}' -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant(), $rel
}
$sums | Set-Content -LiteralPath (Join-Path $Output 'SHA256SUMS.txt') -Encoding ascii
$sums
