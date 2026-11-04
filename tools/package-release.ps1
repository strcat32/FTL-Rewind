<#
.SYNOPSIS
    Packs a release bundle of FTL: Rewind: dist\FTL-Rewind-<version>-<build>.zip. Its root folder FTLRewind holds the
    installer (installer\install.cmd), README, INSTALL, CHANGELOG, the usage guide (docs\usage.md), LICENSE, COPYRIGHT
    and SOURCE, and in rewind\ what the
    installer puts in place: FTLRewind.dll, its loader (dbghelp.dll, from loader\), the memory map
    it reads as it starts (rewind_memory.txt: its keyframes), and the installer's patch tool (bps-patch.exe, from
    installer\bps-patch.c). FTLRewind.dll and its memory map are FTL 1.6.9's in rewind\, and in rewind\1.6.14\ and
    rewind\1.6.22\ those builds' (FTL: Rewind is built for each; the installer takes the one for the player's FTL). Beside it, dist\FTL-Rewind-<version>-<build>-source.zip: the source of what the bundle
    ships (GPL-3.0, section 6), this repository at its commit, so that whoever gets the bundle can get its source.

.DESCRIPTION
    Run build.cmd -Version all first. The version is Rewind's (VERSION in src\Rewind.h), the build the repository's commit (with
    "-modified" when the working tree has changes). Nothing of FTL is in the bundle: the installer copies it from the
    player's own FTL. Without a commit yet, the bundle is "uncommitted" and has no source archive (for trying the
    installer only).
#>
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

$files = [ordered]@{
    "install.cmd" = Join-Path $Repo "installer\install.cmd"
    "INSTALL.md" = Join-Path $Repo "installer\INSTALL.md"
    "README.md" = Join-Path $Repo "README.md"
    "CHANGELOG.md" = Join-Path $Repo "CHANGELOG.md"
    "docs\usage.md" = Join-Path $Repo "docs\usage.md"
    "LICENSE" = Join-Path $Repo "LICENSE"
    "COPYRIGHT.md" = Join-Path $Repo "COPYRIGHT.md"
    "rewind\FTLRewind.dll" = Join-Path $build "FTLRewind.dll"
    "rewind\dbghelp.dll" = Join-Path $build "dbghelp.dll"
    "rewind\rewind_memory.txt" = Join-Path $build "rewind_memory.txt"
    "rewind\bps-patch.exe" = Join-Path $build "bps-patch.exe"
}
# The other FTL builds' FTLRewind.dll (their own loader is the same code: 1.6.9's goes for all).
foreach ($ftl in @("1.6.14", "1.6.22")) {
    $files["rewind\$ftl\FTLRewind.dll"] = Join-Path $build "$ftl\FTLRewind.dll"
    $files["rewind\$ftl\rewind_memory.txt"] = Join-Path $build "$ftl\rewind_memory.txt"
}
foreach ($f in $files.Values) { if (-not (Test-Path -LiteralPath $f)) { throw "Missing $f (run build.cmd -Version all first)" } }

$stage = Join-Path $dist "FTLRewind"
Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
foreach ($name in $files.Keys) {
    $to = Join-Path $stage $name
    New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    Copy-Item -LiteralPath $files[$name] -Destination $to
}
Set-Content -LiteralPath (Join-Path $stage "VERSION") -Encoding ascii -Value $version -NoNewline
Set-Content -LiteralPath (Join-Path $stage "BUILD") -Encoding ascii -Value $buildId -NoNewline
@("FTL: Rewind $version (build $buildId) is free software under GPL-3.0-or-later (LICENSE): FTLRewind.dll (rewind\ and,",
  "for FTL 1.6.14 and 1.6.22, rewind\<version>\), its loader",
  "(rewind\dbghelp.dll, built from loader\) and the installer's patch tool (rewind\bps-patch.exe,",
  "from installer\bps-patch.c). FTLRewind.dll is built on FTL: Hyperspace's hook runtime and its description of FTL's",
  "executable (base\ in the source; base\README.md says what comes from where).",
  "",
  "Their source is FTL-Rewind-$version-$buildId-source.zip, published with this bundle: FTL: Rewind's repository at",
  "this build's commit. Its README.md says how to build it.") |
    Set-Content -LiteralPath (Join-Path $stage "SOURCE.txt") -Encoding ascii

$zip = Join-Path $dist "FTL-Rewind-$version-$buildId.zip"
Remove-Item -LiteralPath $zip -ErrorAction SilentlyContinue
Compress-Archive -Path $stage -DestinationPath $zip
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLower()
Write-Host "Packed: $zip"
Write-Host "  version $version, build $buildId, $([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB, SHA-256 $hash"
Get-ChildItem -LiteralPath $stage -Recurse -File | ForEach-Object { Write-Host "  $($_.FullName.Substring($stage.Length + 1)) ($($_.Length) bytes)" }

# The source beside it (GPL-3.0, section 6): the commit's, which is the build's when nothing was changed after it.
if (-not $committed) {
    Write-Host "  (no commit yet: no source archive; this bundle is for trying the installer, not for release)"
    exit 0
}
if ($changes) { Write-Host "  (the build has changes not committed: the source archive is the commit's, not quite the build's)" }
$source = Join-Path $dist "FTL-Rewind-$version-$buildId-source.zip"
Remove-Item -LiteralPath $source -ErrorAction SilentlyContinue
& git @git archive --format=zip --prefix=FTL-Rewind-source/ -o $source HEAD
Write-Host "Source: $source, $([math]::Round((Get-Item $source).Length / 1MB, 1)) MB"
