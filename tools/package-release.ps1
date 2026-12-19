<#
.SYNOPSIS
    Packs the release bundles of FTL: Rewind: dist\FTL-Rewind-<version>-<build>-windows.zip and
    dist\FTL-Rewind-<version>-<build>-linux.tar.gz, and beside them dist\FTL-Rewind-<version>-<build>-source.zip: the
    source of what the bundles ship (GPL-3.0, section 6), this repository at its commit, so that whoever gets a bundle
    can get its source.

.DESCRIPTION
    Each bundle's root folder, FTLRewind, holds its installer, FTL: Rewind itself, README, INSTALL, CHANGELOG, the
    usage guide (docs\usage.md and its pages), LICENSE, LICENSE-AGPL-3.0 (the code adapted from FTL Hindsight), COPYRIGHT and SOURCE:
    - Windows (installer\install.cmd, plain batch; builds.txt, the FTL builds it knows): dbghelp.dll, one
      DLL for FTL 1.6.9, 1.6.12 (Epic), 1.6.13 (GOG), 1.6.14 and 1.6.22.
    - Linux (installer/install.sh and builds.txt, for Steam's Linux FTL 1.6.13): FTLRewind.so and its launch script (FTLRewind, from
      installer/ftl-rewind.sh). A .tar.gz, which keeps the scripts executable (tools\pack-tar.py).

    Run build.cmd -Platform all first. The version is Rewind's (VERSION in src\Rewind.h), the build the repository's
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
    "LICENSE" = Join-Path $Repo "LICENSE"
    "LICENSE-AGPL-3.0" = Join-Path $Repo "LICENSE-AGPL-3.0"
    "COPYRIGHT.md" = Join-Path $Repo "COPYRIGHT.md"
}
# The guide: usage.md lists its pages. (The installers copy every docs\*.md of the bundle.)
foreach ($page in "usage", "recording", "keys", "demo-browser", "watching", "rewind", "profiles", "gamefiles", "mods", "runs",
                  "sharing", "reports", "sector-numbers", "verifying", "hindsight", "trackers", "files") {
    $common["docs\$page.md"] = Join-Path $Repo "docs\$page.md"
}

# Releases are packed from the public repository only, which has the release's code and nothing else. A tree whose
# CMakeLists.txt defines the development build is refused: its binaries have code no release has, and its source
# archive would be the development repository. (The names are put together here, so that this file has neither.)
$devDefine = "REWIND" + "_DEV"
$devMark = "Harn" + "ess: "
if ((Get-Content -LiteralPath (Join-Path $Repo "CMakeLists.txt") -Raw) -match $devDefine) {
    throw "This tree builds the development build (CMakeLists.txt defines $devDefine): release bundles are packed in the public repository."
}

# A bundle's binary must be this build's: it carries the commit id it was built at (tools/build.sh, REWIND_BUILD). A
# build made before the commit carries the one before, and would be packed under the new name. And it must be a release
# build: a development build's binary has lines for its log that no release binary has.
function Check-Build([string]$binary) {
    if (-not (Test-Path -LiteralPath $binary)) { throw "Missing $binary (run build.cmd -Platform all first)" }
    $bytes = [IO.File]::ReadAllBytes($binary)
    $text = [Text.Encoding]::ASCII.GetString($bytes)
    if ($text.Contains($devMark)) {
        throw "$binary is a development build: build the release in the public repository (build.cmd -Platform all)"
    }
    if (-not $committed) { return }
    if (-not $text.Contains("$buildId$([char]0)")) {
        throw "$binary wasn't built at $buildId (build it again after the commit: build.cmd -Platform all)"
    }
}

# Stages a bundle's files in dist\<platform>\FTLRewind; returns that folder.
function Stage([string]$folder, $files, [string[]]$sourceText) {
    foreach ($f in $files.Values) { if (-not (Test-Path -LiteralPath $f)) { throw "Missing $f (run build.cmd -Platform all first)" } }
    $stage = Join-Path $dist "$folder\FTLRewind"
    Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    foreach ($n in $files.Keys) {
        $to = Join-Path $stage $n
        New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
        Copy-Item -LiteralPath $files[$n] -Destination $to
    }
    # A bundle keeps INSTALL.md beside README.md; the repository has it in installer\. The links between the
    # pages follow, so that they lead somewhere in both.
    $plain = New-Object Text.UTF8Encoding($false)
    foreach ($fix in @(@("README.md", "](installer/INSTALL.md)", "](INSTALL.md)"),
                       @("INSTALL.md", "](../docs/", "](docs/"),
                       @("docs\usage.md", "](../installer/INSTALL.md)", "](../INSTALL.md)"))) {
        $page = Join-Path $stage $fix[0]
        if (-not (Test-Path -LiteralPath $page)) { continue }
        $text = [IO.File]::ReadAllText($page)
        if (-not $text.Contains($fix[1])) { throw "$($fix[0]) has no link $($fix[1]) to set right for the bundle" }
        [IO.File]::WriteAllText($page, $text.Replace($fix[1], $fix[2]), $plain)
    }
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
    $files = [ordered]@{}
    foreach ($f in "install.cmd", "builds.txt") { $files[$f] = Join-Path $Repo "installer\$f" }
    foreach ($k in $common.Keys) { $files[$k] = $common[$k] }
    $files["dbghelp.dll"] = Join-Path $build "dbghelp.dll"
    Check-Build $files["dbghelp.dll"]
    $stage = Stage "windows" $files @(
        "FTL: Rewind $version (build $buildId) for Windows is free software under GPL-3.0-or-later (LICENSE):",
        "dbghelp.dll, FTL: Rewind itself (FTL loads it from its own folder). It is built on FTL: Hyperspace's hook runtime and its description of FTL's executable (base\ in the",
        "source; base\README.md says what comes from where). Its export into FTL Hindsight's database is adapted from FTL Hindsight,",
        "under AGPL-3.0 (LICENSE-AGPL-3.0; COPYRIGHT.md says which files).")
    $zip = Join-Path $dist "$name-windows.zip"
    Remove-Item -LiteralPath $zip -ErrorAction SilentlyContinue
    Compress-Archive -Path $stage -DestinationPath $zip
    Report $zip $stage
}

if ($Platform -ne "windows") {
    $linux = Join-Path $build "linux"
    $files = [ordered]@{ "install.sh" = Join-Path $Repo "installer\install.sh"; "builds.txt" = Join-Path $Repo "installer\builds.txt" }
    foreach ($k in $common.Keys) { $files[$k] = $common[$k] }
    $files["FTLRewind.so"] = Join-Path $linux "FTLRewind.so"
    $files["FTLRewind"] = Join-Path $linux "FTLRewind"
    Check-Build $files["FTLRewind.so"]
    $stage = Stage "linux" $files @(
        "FTL: Rewind $version (build $buildId) for Linux is free software under GPL-3.0-or-later (LICENSE):",
        "FTLRewind.so and its launch script (FTLRewind, installer/ftl-rewind.sh in the source).",
        "FTLRewind.so is built on FTL: Hyperspace's hook runtime and its description of FTL's executable (base/ in the",
        "source; base/README.md says what comes from where). Its export into FTL Hindsight's database is adapted from FTL Hindsight,",
        "under AGPL-3.0 (LICENSE-AGPL-3.0; COPYRIGHT.md says which files).")
    $tgz = Join-Path $dist "$name-linux.tar.gz"
    Remove-Item -LiteralPath $tgz -ErrorAction SilentlyContinue
    & python -I (Join-Path $PSScriptRoot "pack-tar.py") $stage $tgz FTLRewind install.sh FTLRewind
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
