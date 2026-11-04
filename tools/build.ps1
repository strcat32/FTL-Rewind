<#
.SYNOPSIS
    Builds FTL: Rewind from source: FTLRewind.dll, its loader (dbghelp.dll), its memory map (rewind_memory.txt) and
    the installer's patch tool (bps-patch.exe).

.DESCRIPTION
    The build runs in Docker, in WSL (tools/build.sh). build.cmd in the repository's root folder runs this script.
    Results go to build\ for FTL 1.6.9 and to build\<version>\ for the other FTL builds.

.PARAMETER Version
    The FTL build to build FTL: Rewind for: 1.6.9 (the default), 1.6.14, 1.6.22, or all (each in turn, as a release
    needs: tools\package-release.ps1).
.PARAMETER Distro
    The WSL distribution to build in. Default: Ubuntu-24.04.
#>
param(
    [ValidateSet("1.6.9", "1.6.14", "1.6.22", "all")][string]$Version = "1.6.9",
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
$versions = if ($Version -eq "all") { @("1.6.9", "1.6.14", "1.6.22") } else { @($Version) }
foreach ($ftl in $versions) {
    # (The build's messages on stderr are no errors to PowerShell: its exit code says how it went.)
    $ErrorActionPreference = "Continue"
    wsl.exe -d $Distro -u root -e env "REWIND_FTL_VERSION=$ftl" bash "$wslRoot/tools/build.sh" 2>&1 | ForEach-Object { "$_" }
    $ErrorActionPreference = "Stop"
    if ($LASTEXITCODE) { throw "tools/build.sh for FTL $ftl failed (exit code $LASTEXITCODE)" }
    Write-Host "Built for FTL ${ftl}: $(if ($ftl -eq '1.6.9') { Join-Path $Root 'build' } else { Join-Path $Root "build\$ftl" })"
}
