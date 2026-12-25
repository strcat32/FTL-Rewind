#!/bin/bash
# Builds FTL: Rewind. build.cmd runs it in WSL:
#
#   wsl -d Ubuntu-24.04 -u root -e bash /mnt/<drive>/<path>/tools/build.sh
#
# REWIND_PLATFORM: windows (the default): build/dbghelp.dll, one DLL for FTL 1.6.9, 1.6.12 (Epic), 1.6.13 (GOG), 1.6.14 and 1.6.22. linux: Steam's
# Linux FTL (FTL.amd64, 1.6.13): build/linux/FTLRewind.so and its launch script, FTLRewind. web: the web player's
# build (CMakeLists.txt, REWIND_WEB): build/web/dbghelp.dll. web-dev: the windows build with the web build's compared
# pages, to try them in the game: build/web-dev/dbghelp.dll.
#
# The repository is mirrored to WSL's file system (compiling from /mnt/<drive> is slow; REWIND_MIRROR) and built there in
# the hs-devcontainer image: clang for i686-w64-windows-gnu with MinGW's libraries, CMake and vcpkg, with the toolchain
# files in base/toolchain.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MIRROR="${REWIND_MIRROR:-$HOME/rewind-build/FTL-Rewind}"
PLATFORM="${REWIND_PLATFORM:-windows}"
# (Each its own build folder: CMake keeps a build's options in it.)
OPTIONS=""
case "$PLATFORM" in
    windows) TRIPLET=x86-windows-ftl; BUILD=build-windows; OUT="$ROOT/build" ;;
    linux) TRIPLET=amd64-linux-ftl; BUILD=build-linux; OUT="$ROOT/build/linux" ;;
    web) TRIPLET=x86-windows-ftl; BUILD=build-web; OUT="$ROOT/build/web"; OPTIONS="-DREWIND_WEB=ON" ;;
    web-dev) TRIPLET=x86-windows-ftl; BUILD=build-web-dev; OUT="$ROOT/build/web-dev"
             OPTIONS="-DREWIND_PAGE_COMPARE=ON" ;;
    *) echo "Unknown platform: $PLATFORM (windows, linux, web or web-dev)" >&2; exit 1 ;;
esac
# The build container by its digest, not by its tag: a tag can be pointed at another image, and whatever it then names
# would compile the release (the compiler, MinGW's and GCC's libraries that go into the binaries, vcpkg, Lua). This is
# hs-devcontainer:v2 as pulled for FTL: Rewind's releases. For a newer image: pull it, look it over, and put its digest
# here (docker image inspect --format '{{index .RepoDigests 0}}' ghcr.io/ftl-hyperspace/hs-devcontainer:<tag>).
IMAGE="ghcr.io/ftl-hyperspace/hs-devcontainer@sha256:647d99b23c819394480f2b0be52e386c723a9799c3e12f3b9c8f57ede198cbd8"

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

echo "Building FTL: Rewind $REWIND_BUILD for $PLATFORM in $MIRROR"
start=$(date +%s)
docker image inspect "$IMAGE" >/dev/null 2>&1 || docker pull "$IMAGE"
# vcpkg's telemetry off: its upload can hang, and CMake then waits for it forever.
docker run --rm -e VCPKG_DISABLE_METRICS=1 -e BUILD="$BUILD" -e TRIPLET="$TRIPLET" -e OPTIONS="$OPTIONS" \
    -v "$MIRROR:/workspaces/FTL-Rewind" "$IMAGE" bash -c '
    set -e
    cd /workspaces/FTL-Rewind
    cp base/toolchain/$TRIPLET.cmake /vcpkg/scripts/toolchains/$TRIPLET.cmake
    cp base/toolchain/triplet-$TRIPLET.cmake /vcpkg/triplets/$TRIPLET.cmake
    cmake -DCMAKE_TOOLCHAIN_FILE=/vcpkg/scripts/buildsystems/vcpkg.cmake \
        -DVCPKG_HOST_TRIPLET=$TRIPLET -DVCPKG_TARGET_TRIPLET=$TRIPLET \
        -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=/vcpkg/scripts/toolchains/$TRIPLET.cmake \
        -DCMAKE_BUILD_TYPE=Release $OPTIONS -S . -B "$BUILD" -G Ninja >/dev/null
    ninja -k 0 -C "$BUILD"
'
echo "Build took $(( $(date +%s) - start ))s"

mkdir -p "$OUT"
if [ "$PLATFORM" = linux ]; then
    SO="$MIRROR/$BUILD/FTLRewind.so"
    [ -f "$SO" ] || { echo "Build finished but $SO is missing" >&2; exit 1; }
    cp -f "$SO" "$OUT/"
    # The launch script, installed beside FTL.amd64 as "FTLRewind" (installer/ftl-rewind.sh).
    cp -f "$ROOT/installer/ftl-rewind.sh" "$OUT/FTLRewind" && chmod +x "$OUT/FTLRewind"
    sha256sum "$OUT/FTLRewind.so"
else
    DLL="$MIRROR/$BUILD/dbghelp.dll"
    [ -f "$DLL" ] || { echo "Build finished but $DLL is missing" >&2; exit 1; }
    cp -f "$DLL" "$OUT/"
    if [ "$PLATFORM" = windows ] && [ "${SYMBOLS:-}" != keep ]; then
        # Nothing in the game reads the DLL's symbols, and they are a third of it: the DLL goes without them (SYMBOLS=keep leaves
        # them in). The one that has them stays in symbols/, to read the addresses in a crash's log.
        mkdir -p "$OUT/symbols" && cp -f "$DLL" "$OUT/symbols/"
        docker run --rm --network none -v "$MIRROR/$BUILD:/build" "$IMAGE" i686-w64-mingw32-strip --strip-all -o /build/stripped.dll /build/dbghelp.dll
        cp -f "$MIRROR/$BUILD/stripped.dll" "$OUT/dbghelp.dll"
    fi
    sha256sum "$OUT/dbghelp.dll"
fi
