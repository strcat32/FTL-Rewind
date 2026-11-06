<#
.SYNOPSIS
    Packs the release bundles of FTL: Rewind: dist\FTL-Rewind-<version>-<build>-windows.zip and
    dist\FTL-Rewind-<version>-<build>-linux.tar.gz, and beside them dist\FTL-Rewind-<version>-<build>-source.zip: the
    source of what the bundles ship (GPL-3.0, section 6), this repository at its commit, so that whoever gets a bundle
    can get its source.

.DESCRIPTION
    Each bundle's root folder, FTLRewind, holds its installer, README, INSTALL, CHANGELOG, the usage guide
    (docs\usage.md), LICENSE, COPYRIGHT and SOURCE, and in rewind\ what the installer puts in place:
    - Windows (installer\install.cmd): FTLRewind.dll, its loader (dbghelp.dll, from loader\), the memory map it reads as
      it starts (rewind_memory.txt: its keyframes), and the installer's patch tool (bps-patch.exe, from
      installer\bps-patch.c). FTLRewind.dll and its memory map are FTL 1.6.9's in rewind\, and in rewind\1.6.14\ and
      rewind\1.6.22\ those builds' (FTL: Rewind is built for each; the installer takes the one for the player's FTL).
    - Linux (installer/install.sh, for Steam's Linux FTL 1.6.13): FTLRewind.so, its memory map and its launch script
      (FTLRewind, from loader/ftl-rewind.sh). A .tar.gz, which keeps the scripts executable (tools\pack-tar.py).

    Run build.cmd -Version all first. The version is Rewind's (VERSION in src\Rewind.h), the build the repository's
    commit (with "-modified" when the working tree has changes). Nothing of FTL is in a bundle: the installer copies it
    from the player's own FTL. Without a commit yet, the bundles are "uncommitted" and have no source archive (for
    trying the installers only).

.PARAMETER Platform
    windows, linux, or all (the default: both, as a release has).
#>
param([ValidateSet("all", "windows", "linux")][string]$Platform = "all")
$ErrorActionPreference = "Stop"
$Repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$build = Join-Path $Repo "build"
$dist = Join-Path $Repo "dist"

$header = Get-Content -LiteralPath (Join-Path $Repo "src\Rewind.h") -Raw
if ($header -notmatch 'VERSION = "([^"]+)"') { throw "No VERSION in src\Rewind.h" }
$version = $Matches[1]
$git = @("-c", "safe.directory=$($Repo -replace '\\', '/')", "-C", $Repo)
$commit = & { $ErrorActionPreference = "Continue"; & git @git rev-parse --short HEAD 2>$null }
$committed = $LASTEXITCODE -eq 0 -and $commit
if ($committed) {
    $changes = & git @git status --porcelain --untracked-files=no
    $buildId = if ($changes) { "$($commit.Trim())-modified" } else { $commit.Trim() }
} else {
    $buildId = "uncommitted"
}
$name = "FTL-Rewind-$version-$buildId"

# What both bundles have.
$common = [ordered]@{
    "INSTALL.md" = Join-Path $Repo "installer\INSTALL.md"
    "README.md" = Join-Path $Repo "README.md"
    "CHANGELOG.md" = Join-Path $Repo "CHANGELOG.md"
    "docs\usage.md" = Join-Path $Repo "docs\usage.md"
    "LICENSE" = Join-Path $Repo "LICENSE"
    "COPYRIGHT.md" = Join-Path $Repo "COPYRIGHT.md"
}

# Stages a bundle's files in dist\<platform>\FTLRewind; returns that folder.
function Stage([string]$folder, $files, [string[]]$sourceText) {
    foreach ($f in $files.Values) { if (-not (Test-Path -LiteralPath $f)) { throw "Missing $f (run build.cmd -Version all first)" } }
    $stage = Join-Path $dist "$folder\FTLRewind"
    Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    foreach ($n in $files.Keys) {
        $to = Join-Path $stage $n
        New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
        Copy-Item -LiteralPath $files[$n] -Destination $to
    }
    Set-Content -LiteralPath (Join-Path $stage "VERSION") -Encoding ascii -Value $version -NoNewline
    Set-Content -LiteralPath (Join-Path $stage "BUILD") -Encoding ascii -Value $buildId -NoNewline
    $sourceText + @("",
        "Their source is $name-source.zip, published with this bundle: FTL: Rewind's repository at this build's",
        "commit. Its README.md says how to build it.") |
        Set-Content -LiteralPath (Join-Path $stage "SOURCE.txt") -Encoding ascii
    return $stage
}
function Report([string]$archive, [string]$stage) {
    $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLower()
    Write-Host "Packed: $archive"
    Write-Host "  version $version, build $buildId, $([math]::Round((Get-Item $archive).Length / 1MB, 1)) MB, SHA-256 $hash"
    Get-ChildItem -LiteralPath $stage -Recurse -File | ForEach-Object { Write-Host "  $($_.FullName.Substring($stage.Length + 1)) ($($_.Length) bytes)" }
}

if ($Platform -ne "linux") {
    $files = [ordered]@{ "install.cmd" = Join-Path $Repo "installer\install.cmd" }
    foreach ($k in $common.Keys) { $files[$k] = $common[$k] }
    $files["rewind\FTLRewind.dll"] = Join-Path $build "FTLRewind.dll"
    $files["rewind\dbghelp.dll"] = Join-Path $build "dbghelp.dll"
    $files["rewind\rewind_memory.txt"] = Join-Path $build "rewind_memory.txt"
    $files["rewind\bps-patch.exe"] = Join-Path $build "bps-patch.exe"
    # The other FTL builds' FTLRewind.dll (their own loader is the same code: 1.6.9's goes for all).
    foreach ($ftl in @("1.6.14", "1.6.22")) {
        $files["rewind\$ftl\FTLRewind.dll"] = Join-Path $build "$ftl\FTLRewind.dll"
        $files["rewind\$ftl\rewind_memory.txt"] = Join-Path $build "$ftl\rewind_memory.txt"
    }
    $stage = Stage "windows" $files @(
        "FTL: Rewind $version (build $buildId) for Windows is free software under GPL-3.0-or-later (LICENSE):",
        "FTLRewind.dll (rewind\ and, for FTL 1.6.14 and 1.6.22, rewind\<version>\), its loader (rewind\dbghelp.dll,",
        "built from loader\) and the installer's patch tool (rewind\bps-patch.exe, from installer\bps-patch.c).",
        "FTLRewind.dll is built on FTL: Hyperspace's hook runtime and its description of FTL's executable (base\ in the",
        "source; base\README.md says what comes from where).")
    $zip = Join-Path $dist "$name-windows.zip"
    Remove-Item -LiteralPath $zip -ErrorAction SilentlyContinue
    Compress-Archive -Path $stage -DestinationPath $zip
    Report $zip $stage
}

if ($Platform -ne "windows") {
    $linux = Join-Path $build "linux-1.6.13"
    $files = [ordered]@{ "install.sh" = Join-Path $Repo "installer\install.sh" }
    foreach ($k in $common.Keys) { $files[$k] = $common[$k] }
    $files["rewind\FTLRewind.so"] = Join-Path $linux "FTLRewind.so"
    $files["rewind\rewind_memory.txt"] = Join-Path $linux "rewind_memory.txt"
    $files["rewind\FTLRewind"] = Join-Path $linux "FTLRewind"
    $stage = Stage "linux" $files @(
        "FTL: Rewind $version (build $buildId) for Linux is free software under GPL-3.0-or-later (LICENSE):",
        "FTLRewind.so (rewind/) and its launch script (rewind/FTLRewind, loader/ftl-rewind.sh in the source).",
        "FTLRewind.so is built on FTL: Hyperspace's hook runtime and its description of FTL's executable (base/ in the",
        "source; base/README.md says what comes from where).")
    $tgz = Join-Path $dist "$name-linux.tar.gz"
    Remove-Item -LiteralPath $tgz -ErrorAction SilentlyContinue
    & python -I (Join-Path $PSScriptRoot "pack-tar.py") $stage $tgz FTLRewind install.sh rewind/FTLRewind
    if ($LASTEXITCODE) { throw "tools\pack-tar.py failed (exit code $LASTEXITCODE)" }
    Report $tgz $stage
}

# The source beside them (GPL-3.0, section 6): the commit's, which is the build's when nothing was changed after it.
if (-not $committed) {
    Write-Host "  (no commit yet: no source archive; these bundles are for trying the installers, not for release)"
    exit 0
}
if ($changes) { Write-Host "  (the build has changes not committed: the source archive is the commit's, not quite the build's)" }
$source = Join-Path $dist "$name-source.zip"
Remove-Item -LiteralPath $source -ErrorAction SilentlyContinue
& git @git archive --format=zip --prefix=FTL-Rewind-source/ -o $source HEAD
Write-Host "Source: $source, $([math]::Round((Get-Item $source).Length / 1MB, 1)) MB"
