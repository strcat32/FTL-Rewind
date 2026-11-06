#!/bin/bash
# Builds FTL: Rewind for one FTL build: FTLRewind.dll, its loader (dbghelp.dll), the memory map FTLRewind.dll reads
# (rewind_memory.txt) and the installer's patch tool (bps-patch.exe). build.cmd runs it in WSL:
#
#   wsl -d Ubuntu-24.04 -u root -e bash /mnt/<drive>/<path>/tools/build.sh
#
# REWIND_FTL_VERSION: the FTL build, 1.6.9 (the default), 1.6.14 or 1.6.22. The results go to build/ (1.6.9) or
# build/<version>/. 1.6.13 is Steam's Linux FTL (FTL.amd64): FTLRewind.so, its memory map (rewind_memory.txt) and its
# launch script (FTLRewind), into build/linux-1.6.13/ (installer/install.sh puts them in place).
#
# The repository is mirrored to WSL's file system (compiling from /mnt/<drive> is slow; REWIND_MIRROR) and built there in
# the hs-devcontainer image: clang for i686-w64-windows-gnu with MinGW's libraries, CMake and vcpkg, with the toolchain
# files in base/toolchain.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MIRROR="${REWIND_MIRROR:-$HOME/rewind-build/FTL-Rewind}"
VERSION="${REWIND_FTL_VERSION:-1.6.9}"
case "$VERSION" in
    1.6.9|1.6.14|1.6.22) PLATFORM=windows; TRIPLET=x86-windows-ftl ;;
    1.6.13) PLATFORM=linux; TRIPLET=amd64-linux-ftl ;;
    *) echo "Unknown FTL version: $VERSION" >&2; exit 1 ;;
esac
if [ "$PLATFORM" = linux ]; then BUILD="build-linux-release-$VERSION"; OUT="$ROOT/build/linux-$VERSION"
elif [ "$VERSION" = 1.6.9 ]; then BUILD=build-windows-release; OUT="$ROOT/build"
else BUILD="build-windows-release-$VERSION"; OUT="$ROOT/build/$VERSION"; fi
IMAGE="ghcr.io/ftl-hyperspace/hs-devcontainer:v2"

command -v docker >/dev/null || {
    echo "Docker is not installed in this WSL distribution. Install it with: sudo apt install docker.io" >&2
    echo "(or use Docker Desktop with its WSL integration for this distribution)" >&2
    exit 1
}
docker info >/dev/null 2>&1 || systemctl start docker
command -v rsync >/dev/null || { apt-get update -qq && apt-get install -y -qq rsync >/dev/null; }

mkdir -p "$MIRROR"
# Build outputs stay in the mirror, so later builds are incremental.
rsync -a --delete \
    --exclude '/.git/' \
    --exclude '/build/' \
    --exclude '/build-*/' \
    --exclude '/dist/' \
    --exclude '/vcpkg_installed/' \
    --exclude '/compile_commands.json' \
    --exclude '/src/RewindBuild.h' \
    "$ROOT/" "$MIRROR/"

# The build's stamp (shown beside FTL: Rewind's version): this repository's commit, with "-modified" when tracked files
# have changes. Written only when it changes, so it doesn't make the next build compile again.
git_in() { git -c safe.directory='*' -C "$ROOT" "$@"; }
REWIND_BUILD="$(git_in rev-parse --short HEAD 2>/dev/null || echo unknown)"
[ -n "$(git_in status --porcelain --untracked-files=no 2>/dev/null)" ] && REWIND_BUILD="$REWIND_BUILD-modified"
STAMP="$MIRROR/src/RewindBuild.h"
LINE="#define REWIND_BUILD \"$REWIND_BUILD\""
[ "$(cat "$STAMP" 2>/dev/null)" = "$LINE" ] || echo "$LINE" > "$STAMP"

echo "Building FTL: Rewind $REWIND_BUILD for FTL $VERSION in $MIRROR"
start=$(date +%s)
docker image inspect "$IMAGE" >/dev/null 2>&1 || docker pull "$IMAGE"
# vcpkg's telemetry off: its upload can hang, and CMake then waits for it forever.
docker run --rm -e VCPKG_DISABLE_METRICS=1 -e BUILD="$BUILD" -e VERSION="$VERSION" -e PLATFORM="$PLATFORM" \
    -e TRIPLET="$TRIPLET" -v "$MIRROR:/workspaces/FTL-Rewind" "$IMAGE" bash -c '
    set -e
    cd /workspaces/FTL-Rewind
    cp base/toolchain/$TRIPLET.cmake /vcpkg/scripts/toolchains/$TRIPLET.cmake
    cp base/toolchain/triplet-$TRIPLET.cmake /vcpkg/triplets/$TRIPLET.cmake
    cmake -DCMAKE_TOOLCHAIN_FILE=/vcpkg/scripts/buildsystems/vcpkg.cmake \
        -DVCPKG_HOST_TRIPLET=$TRIPLET -DVCPKG_TARGET_TRIPLET=$TRIPLET \
        -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/vcpkg/scripts/toolchains/$TRIPLET.cmake \
        -DCMAKE_BUILD_TYPE=Release -DREWIND_FTL_VERSION="$VERSION" -S . -B "$BUILD" -G Ninja >/dev/null
    ninja -k 0 -C "$BUILD"
    if [ "$PLATFORM" = windows ]; then
        sh loader/build.sh "$BUILD/loader"
        sh installer/build.sh "$BUILD/installer"
    fi
'
echo "Build took $(( $(date +%s) - start ))s"

if [ "$PLATFORM" = linux ]; then
    SO="$MIRROR/$BUILD/FTLRewind.so"
    [ -f "$SO" ] || { echo "Build finished but $SO is missing" >&2; exit 1; }
    mkdir -p "$OUT/generated"
    cp -f "$SO" "$OUT/"
    # The launch script, installed beside FTL.amd64 as "FTLRewind" (loader/ftl-rewind.sh).
    cp -f "$ROOT/loader/ftl-rewind.sh" "$OUT/FTLRewind" && chmod +x "$OUT/FTLRewind"
    # The memory map: FTL.amd64's part, kept in tools/memory-maps/, and FTLRewind.so's, from its linker's map.
    python3 "$ROOT/tools/memory-map.py" "$ROOT/tools/memory-maps/linux-$VERSION.txt" "$OUT/FTLRewind.so" \
        "$OUT/rewind_memory.txt" "$MIRROR/$BUILD/FTLRewind.map" >/dev/null
    sha256sum "$OUT/FTLRewind.so" "$OUT/rewind_memory.txt"
    cp -f "$MIRROR/$BUILD"/generated/FTLGameELF64.h "$MIRROR/$BUILD"/generated/FTLGameELF64.cpp "$OUT/generated/" 2>/dev/null || true
    exit 0
fi

DLL="$MIRROR/$BUILD/FTLRewind.dll"
[ -f "$DLL" ] || { echo "Build finished but $DLL is missing" >&2; exit 1; }

mkdir -p "$OUT"
cp -f "$DLL" "$MIRROR/$BUILD/loader/dbghelp.dll" "$MIRROR/$BUILD/installer/bps-patch.exe" "$OUT/"
# The memory map: FTLGame.exe's part, kept for each FTL build in tools/memory-maps/, and FTLRewind.dll's, from its
# symbols.
python3 "$ROOT/tools/memory-map.py" "$ROOT/tools/memory-maps/$VERSION.txt" "$OUT/FTLRewind.dll" "$OUT/rewind_memory.txt" >/dev/null
sha256sum "$OUT/FTLRewind.dll" "$OUT/dbghelp.dll" "$OUT/bps-patch.exe" "$OUT/rewind_memory.txt"

# FTL's definitions as generated for this build, for reading alongside the source.
mkdir -p "$OUT/generated"
cp -f "$MIRROR/$BUILD"/generated/FTLGameWin32.h "$MIRROR/$BUILD"/generated/FTLGameWin32.cpp "$OUT/generated/" 2>/dev/null || true
