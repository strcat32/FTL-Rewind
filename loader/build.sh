#!/bin/sh
# Builds FTL: Rewind's loader (loader.c), dbghelp.dll, into the folder given, with the MinGW compiler of the build
# container (tools/build.sh runs it there, after FTLRewind.dll's build).
# It needs no C runtime: kernel32 only, and FTLRewind.dll, its import.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
out="$1"
mkdir -p "$out"
i686-w64-mingw32-dlltool -d "$here/rewind.def" -l "$out/librewind-import.a"
flags="-O2 -Wall -Werror -shared -nostdlib -e _DllMain@12 -Wl,--kill-at -Wl,--fatal-warnings -s"
i686-w64-mingw32-gcc $flags -o "$out/dbghelp.dll" "$here/loader.c" "$out/librewind-import.a" -lkernel32
rm -f "$out/librewind-import.a"
