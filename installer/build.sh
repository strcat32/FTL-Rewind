#!/bin/sh
# Builds the installer's patch tool (bps-patch.c, with its manifest) as bps-patch.exe into the folder given, with the
# MinGW compiler of the build container (tools/build.sh runs it there, after FTLRewind.dll's build).
# It needs no C runtime: kernel32 and shell32 only (and libgcc, for 64-bit division).
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
out="$1"
mkdir -p "$out"
i686-w64-mingw32-windres -I "$here" -o "$out/bps-patch-manifest.o" "$here/bps-patch.rc"
i686-w64-mingw32-gcc -O2 -Wall -Werror -ffreestanding -fno-tree-loop-distribute-patterns -nostdlib -mconsole \
    -e _Start@0 -Wl,--fatal-warnings -s -o "$out/bps-patch.exe" "$here/bps-patch.c" "$out/bps-patch-manifest.o" \
    -lkernel32 -lshell32 -lgcc
rm -f "$out/bps-patch-manifest.o"
