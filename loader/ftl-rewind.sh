#!/bin/sh
# FTL: Rewind on Linux: starts FTL.amd64 with FTLRewind.so preloaded. Installed as "FTLRewind" beside FTL.amd64, in
# FTL: Rewind's own copy of the game (FTL's data folder: ftl.dat, amd64/libsteam_api.so).
#
# The game runs from its own folder: FTL.amd64 finds libsteam_api.so through its RPATH ./amd64/, and FTL: Rewind
# writes its logs there. The locale settings are FTL's own script's: numbers read with a dot.
here="$(dirname "$(readlink -f "$0")")"
cd "$here" || exit 1

export LANG="${LC_ALL:-$LANG}"
export LC_ALL=
export LC_NUMERIC=C
# FTLRewind.so by a path from this folder, not the full one: the loader splits LD_PRELOAD at spaces (and colons), with
# no way to escape them, and Steam's FTL folder is "FTL Faster Than Light". (A name with a slash in it is a path, from
# the current folder.) Anything already preloaded (Steam's overlay) stays; FTL: Rewind takes LD_PRELOAD out again for
# programs the game starts.
export LD_PRELOAD="./FTLRewind.so${LD_PRELOAD:+:$LD_PRELOAD}"
exec "$here/FTL.amd64" "$@"
