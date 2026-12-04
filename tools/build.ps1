<#
.SYNOPSIS
    Builds FTL: Rewind from source: build\dbghelp.dll, one DLL for FTL 1.6.9, 1.6.12 (Epic), 1.6.13 (GOG), 1.6.14 and 1.6.22 on Windows; for Steam's
    Linux FTL (1.6.13), build\linux\FTLRewind.so and its launch script (FTLRewind).

.DESCRIPTION
    The build runs in Docker, in WSL (tools/build.sh). build.cmd in the repository's root folder runs this script.

.PARAMETER Platform
    windows (the default), linux, or all (both, as a release needs: tools\package-release.ps1). web: the web player's
    build (build\web\dbghelp.dll); web-dev: the windows build with the web build's compared pages
    (build\web-dev\dbghelp.dll), to try them in the game.
.PARAMETER Distro
    The WSL distribution to build in. Default: Ubuntu-24.04.
#>
param(
    [ValidateSet("windows", "linux", "all", "web", "web-dev")][string]$Platform = "windows",
    [string]$Distro = "Ubuntu-24.04"
)
$ErrorActionPreference = "Stop"

$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

# wsl.exe lists its distributions in UTF-16; Windows PowerShell reads that with a NUL after every character.
$distros = @(wsl.exe --list --quiet) | ForEach-Object { ($_ -replace "`0", "").Trim() } | Where-Object { $_ }
if ($distros -notcontains $Distro) {
    throw "WSL has no distribution named $Distro. Install it with: wsl --install -d $Distro"
}

$wslRoot = (wsl.exe -d $Distro -e wslpath -u ($Root -replace "\\", "/")).Trim()
$platforms = if ($Platform -eq "all") { @("windows", "linux") } else { @($Platform) }
foreach ($p in $platforms) {
    # (The build's messages on stderr are no errors to PowerShell: its exit code says how it went.)
    $ErrorActionPreference = "Continue"
    wsl.exe -d $Distro -u root -e env "REWIND_PLATFORM=$p" bash "$wslRoot/tools/build.sh" 2>&1 | ForEach-Object { "$_" }
    $ErrorActionPreference = "Stop"
    if ($LASTEXITCODE) { throw "tools/build.sh for $p failed (exit code $LASTEXITCODE)" }
    $out = switch ($p) { "linux" { "build\linux" } "web" { "build\web" } "web-dev" { "build\web-dev" } default { "build" } }
    Write-Host "Built for ${p}: $(Join-Path $Root $out)"
}
