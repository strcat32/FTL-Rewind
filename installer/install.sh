#!/usr/bin/env bash
# FTL: Rewind installer for Linux. Sets FTL: Rewind up in a folder of its own, FTLRewind in your FTL folder, from a copy
# of Steam's Linux FTL (1.6.13). Your FTL folder, your saves and any Hyperspace setup stay as they are. Run it again to
# update.     Usage: ./install.sh ["<FTL folder>"]
set -e
cd "$(dirname "$(readlink -f "$0")")"

# 1. Find FTL: the folder given, or Steam's usual places and each library Steam lists. Otherwise ask for it.
FTL="${1:-}"
for steam in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
    [ -z "$FTL" ] && [ -f "$steam/steamapps/libraryfolders.vdf" ] || continue
    while read -r lib; do
        [ -f "$lib/steamapps/common/FTL Faster Than Light/data/FTL.amd64" ] && FTL="$lib/steamapps/common/FTL Faster Than Light"
    done < <(echo "$steam"; sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"/\1/p' "$steam/steamapps/libraryfolders.vdf")
done
[ -n "$FTL" ] || read -r -p "Where is FTL installed (the folder with data/FTL.amd64)? " FTL || true
FTL="${FTL//[\"\']/}"
[ -f "$FTL/data/FTL.amd64" ] || { echo "No data/FTL.amd64 in \"$FTL\". Nothing was installed."; exit 1; }
GAME="$FTL/data"
TARGET="$FTL/FTLRewind"
echo "Installing FTL: Rewind from \"$FTL\" into \"$TARGET\""

# 2. The game: its program, Steam's library and the licenses, and its data (the untouched copy a mod manager keeps,
#    if there is one).
mkdir -p "$TARGET/amd64" "$TARGET/licenses"
cp -f "$GAME/FTL.amd64" "$TARGET/"
cp -f "$GAME/amd64/libsteam_api.so" "$TARGET/amd64/"
cp -f "$GAME"/licenses/* "$TARGET/licenses/" 2>/dev/null || true
cp -f "$GAME/exe_icon.bmp" "$TARGET/" 2>/dev/null || true
DATA="$GAME/ftl.dat"
[ -f "$GAME/ftl.dat.vanilla" ] && DATA="$GAME/ftl.dat.vanilla"
cp -f "$DATA" "$TARGET/ftl.dat"

# 3. FTL: Rewind: FTLRewind.so and its launch script, FTLRewind (it starts the game with it), and the documents.
cp -f FTLRewind.so "$TARGET/"
cp -f FTLRewind "$TARGET/" && chmod +x "$TARGET/FTLRewind"
for f in README.md INSTALL.md LICENSE COPYRIGHT.md; do [ -f "$f" ] && cp -f "$f" "$TARGET/"; done

# 4. "FTL Rewind" in the applications menu and on the desktop.
ENTRY="[Desktop Entry]
Type=Application
Name=FTL Rewind
Exec=\"$TARGET/FTLRewind\"
Path=$TARGET
Icon=$TARGET/exe_icon.bmp
Categories=Game;"
mkdir -p "$HOME/.local/share/applications"
echo "$ENTRY" > "$HOME/.local/share/applications/ftl-rewind.desktop"
DESKTOP="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
if [ -d "$DESKTOP" ]; then
    echo "$ENTRY" > "$DESKTOP/ftl-rewind.desktop" && chmod +x "$DESKTOP/ftl-rewind.desktop"
    gio set "$DESKTOP/ftl-rewind.desktop" metadata::trusted true 2>/dev/null || true
fi

echo
echo "Done. FTL: Rewind is installed in:"
echo "  $TARGET"
echo "Start it with \"FTL Rewind\" in your applications menu or on your desktop. Your profiles and demos go to"
echo "~/.local/share/FTL-Rewind. To uninstall, delete that folder and the two ftl-rewind.desktop files."
[ -t 0 ] && read -r -p "Press Enter to close. " _ || true
