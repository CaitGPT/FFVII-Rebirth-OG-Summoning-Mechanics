param(
    [Parameter(Mandatory)] [string]$GameRoot,
    [string]$Kit = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\kit'),
    [switch]$Uninstall
)
# Installs the kit Make-Kit.ps1 made into a game copy for a test, or takes it out again (-Uninstall).
# $GameRoot is the folder with End\Binaries\Win64 (FINAL FANTASY VII REBIRTH\). The mod loads when the game starts, so
# this refuses while that copy's game is running. Logs and settings already in the installed folders are copied to
# <Kit>\logs\<time>\ first. Only the two OGSummoningMechanics folders are written or removed.
$ErrorActionPreference = 'Stop'
$win64 = Join-Path $GameRoot 'End\Binaries\Win64'
$exe = Join-Path $win64 'ff7rebirth_.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "No game at $GameRoot" }
if (-not (Test-Path -LiteralPath (Join-Path $win64 'ue4ss\UE4SS.dll'))) { throw "No UE4SS in $win64\ue4ss" }
$running = Get-Process -Name 'ff7rebirth_' -ErrorAction SilentlyContinue | Where-Object { $_.Path -and ($_.Path -ieq $exe) }
if ($running) { throw "The game in $GameRoot is running (process $($running.Id -join ', ')); close it first" }

$folders = 'End\Binaries\Win64\ue4ss\Mods\OGSummoningMechanics', 'End\Mods\OGSummoningMechanics'
$keep = Join-Path $Kit ('logs\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
foreach ($folder in $folders) {
    $target = Join-Path $GameRoot $folder
    if (-not (Test-Path -LiteralPath $target)) { continue }
    $files = Get-ChildItem -LiteralPath $target -File | Where-Object Extension -in '.log', '.ini'
    if ($files) {
        New-Item -ItemType Directory -Force -Path $keep | Out-Null
        $files | Copy-Item -Destination $keep
        Write-Host "Logs and settings kept in $keep"
    }
    Remove-Item -LiteralPath $target -Recurse -Force
    Write-Host "Removed $target"
}
if ($Uninstall) { return }

if (-not (Test-Path -LiteralPath (Join-Path $Kit (Join-Path $folders[0] 'dlls\main.dll')))) { throw "No kit at ${Kit}: run tools\Make-Kit.ps1 first" }
foreach ($folder in $folders) {
    $target = Join-Path $GameRoot $folder
    New-Item -ItemType Directory -Force -Path (Split-Path $target -Parent) | Out-Null
    Copy-Item -LiteralPath (Join-Path $Kit $folder) -Destination (Split-Path $target -Parent) -Recurse
}
foreach ($file in Get-ChildItem -LiteralPath (Join-Path $Kit 'End') -Recurse -File) {
    $rel = $file.FullName.Substring($Kit.TrimEnd('\').Length + 1)
    if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath (Join-Path $GameRoot $rel)).Hash) {
        throw "The installed $rel differs from the kit's"
    }
}
$dll = Join-Path $GameRoot (Join-Path $folders[0] 'dlls\main.dll')
Write-Host "Installed in $GameRoot (main.dll $((Get-FileHash -LiteralPath $dll).Hash.ToLowerInvariant()))"
