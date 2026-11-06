<#
.SYNOPSIS
    Builds FTL: Rewind from source: FTLRewind.dll, its loader (dbghelp.dll), its memory map (rewind_memory.txt) and
    the installer's patch tool (bps-patch.exe); for Steam's Linux FTL, FTLRewind.so, its memory map and its launch
    script (FTLRewind).

.DESCRIPTION
    The build runs in Docker, in WSL (tools/build.sh). build.cmd in the repository's root folder runs this script.
    Results go to build\ for FTL 1.6.9, to build\<version>\ for the other Windows builds, and to build\linux-1.6.13\
    for Linux's.

.PARAMETER Version
    The FTL build to build FTL: Rewind for: 1.6.9 (the default), 1.6.14, 1.6.22, 1.6.13 (Steam's Linux FTL), or all
    (each in turn, as a release needs: tools\package-release.ps1).
.PARAMETER Distro
    The WSL distribution to build in. Default: Ubuntu-24.04.
#>
param(
    [ValidateSet("1.6.9", "1.6.14", "1.6.22", "1.6.13", "all")][string]$Version = "1.6.9",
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
$versions = if ($Version -eq "all") { @("1.6.9", "1.6.14", "1.6.22", "1.6.13") } else { @($Version) }
foreach ($ftl in $versions) {
    # (The build's messages on stderr are no errors to PowerShell: its exit code says how it went.)
    $ErrorActionPreference = "Continue"
    wsl.exe -d $Distro -u root -e env "REWIND_FTL_VERSION=$ftl" bash "$wslRoot/tools/build.sh" 2>&1 | ForEach-Object { "$_" }
    $ErrorActionPreference = "Stop"
    if ($LASTEXITCODE) { throw "tools/build.sh for FTL $ftl failed (exit code $LASTEXITCODE)" }
    $out = switch ($ftl) { "1.6.9" { "build" } "1.6.13" { "build\linux-1.6.13" } default { "build\$ftl" } }
    Write-Host "Built for FTL ${ftl}: $(Join-Path $Root $out)"
}
