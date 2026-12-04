#!/usr/bin/env bash
# FTL: Rewind installer for Linux. Sets FTL: Rewind up in a folder of its own, FTLRewind in your FTL folder, from a copy
# of Steam's Linux FTL (1.6.13). Your FTL folder, your saves and any Hyperspace setup stay as they are. Run it again to
# update.     Usage: ./install.sh ["<FTL folder>"]
set -e
# (A folder given or typed is meant from where the installer was started, not from the installer's own folder.)
START="$PWD"
absolute() { case "$1" in /* | "") printf '%s' "$1" ;; *) printf '%s' "$START/$1" ;; esac; }
cd "$(dirname "$(readlink -f "$0")")"
[ -f FTLRewind.so ] && [ -f FTLRewind ] || { echo "The installer can't find its own files (FTLRewind.so and FTLRewind beside install.sh). Unpack the whole archive first. Nothing was installed."; exit 1; }

# 1. Find FTL: the folder given, or Steam's usual places and each library Steam lists. Otherwise ask for it.
FTL="$(absolute "${1:-}")"
for steam in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
    [ -z "$FTL" ] && [ -f "$steam/steamapps/libraryfolders.vdf" ] || continue
    while read -r lib; do
        [ -f "$lib/steamapps/common/FTL Faster Than Light/data/FTL.amd64" ] && FTL="$lib/steamapps/common/FTL Faster Than Light"
    done < <(echo "$steam"; sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"/\1/p' "$steam/steamapps/libraryfolders.vdf")
done
if [ -z "$FTL" ]; then
    read -r -p "Where is FTL installed (the folder with data/FTL.amd64)? " FTL || true
    FTL="${FTL//[\"\']/}"
    FTL="$(absolute "$FTL")"
fi
FTL="${FTL//[\"\']/}"
[ -f "$FTL/data/FTL.amd64" ] || { echo "No data/FTL.amd64 in \"$FTL\". Nothing was installed."; exit 1; }
GAME="$FTL/data"
TARGET="$FTL/FTLRewind"
echo "Installing FTL: Rewind from \"$FTL\" into \"$TARGET\""

# 2. The game's data: ftl.dat as FTL plays it, FTL's own or modded (0.69 on). A mod's images, sound and translations
#    are used; modded rules (data/'s files) play their own demos. The game checks it has all of FTL's files.
DATA="$GAME/ftl.dat"
if [ ! -f "$DATA" ]; then
    echo "No ftl.dat, FTL's game data, in \"$GAME\". In Steam: FTL's Properties, Installed Files, Verify integrity"
    echo "of game files; then run this installer again. Nothing was installed."
    [ -t 0 ] && read -r -p "Press Enter to close. " _ || true
    exit 1
fi
# Which FTL this is, by FTL.amd64's SHA-256: FTL: Rewind runs Steam's Linux FTL 1.6.13 and no other. And whether
# ftl.dat is one FTL ships: any other (a mod's) is taken too, with a word about it.
echo "Checking FTL's files in \"$GAME\"..."
if [ "$(sha256sum "$GAME/FTL.amd64" | cut -d' ' -f1)" != "23897b7e7b538da7b5858e86aed87bd2a1e567d33d12d956761099628f557d80" ]; then
    echo "This FTL.amd64 is not one FTL: Rewind can run: it runs Steam's Linux FTL 1.6.13 as Steam installs it. In"
    echo "Steam: FTL's Properties, Installed Files, Verify integrity of game files; then run this installer again."
    echo "Nothing was installed."
    [ -t 0 ] && read -r -p "Press Enter to close. " _ || true
    exit 1
fi
case "$(sha256sum "$DATA" | cut -d' ' -f1)" in
    d7c4744f91f96303c0342b30c2dcb63843050e0f489426200c683d02fb8abc7d | 5a4c570d5d21c2cdb5919c8ffb0b067aac188d2ebe330a07f1ff824e267061cc) ;;
    *)
        echo
        if [ -f "$GAME/ftl.dat.vanilla" ]; then
            echo "A mod manager has patched FTL's ftl.dat: FTL: Rewind takes it as FTL plays it, the mod's images and sounds too."
        else
            echo "Note: this ftl.dat is not one FTL ships: a mod's, or a damaged file. FTL: Rewind takes it as it is."
        fi
        echo "If it lacks some of FTL's own files, the game says so at its main menu. If the mod changes the game's rules,"
        echo "its demos play only where the same rules are, and don't count in the rankings. If you didn't mod FTL, have"
        echo "Steam check FTL's files (Properties, Installed Files, Verify integrity) and run this installer again."
        echo
        ;;
esac

# 3. The game: its program, Steam's library and the licenses, and that data.
mkdir -p "$TARGET/amd64" "$TARGET/licenses"
cp -f "$GAME/FTL.amd64" "$TARGET/"
cp -f "$GAME/amd64/libsteam_api.so" "$TARGET/amd64/"
cp -f "$GAME"/licenses/* "$TARGET/licenses/" 2>/dev/null || true
cp -f "$GAME/exe_icon.bmp" "$TARGET/" 2>/dev/null || true
cp -f "$DATA" "$TARGET/ftl.dat"

# 4. FTL: Rewind: FTLRewind.so and its launch script, FTLRewind (it starts the game with it), and the documents.
cp -f FTLRewind.so "$TARGET/"
cp -f FTLRewind "$TARGET/" && chmod +x "$TARGET/FTLRewind"
for f in README.md INSTALL.md CHANGELOG.md LICENSE LICENSE-AGPL-3.0 COPYRIGHT.md; do [ -f "$f" ] && cp -f "$f" "$TARGET/"; done
if [ -f docs/usage.md ]; then mkdir -p "$TARGET/docs" && cp -f docs/usage.md "$TARGET/docs/"; fi

# 5. "FTL Rewind" in the applications menu and on the desktop. The folder's name as a desktop entry writes it: in a
#    value every \ doubled; in Exec's quoted argument also a \ before each " ` $ and \ (so a \ becomes four), and
#    every % doubled. A launcher then starts the file of that name, whatever characters the name has, and never
#    takes a part of it for a command or a field code.
case "$TARGET" in *$'\n'*) echo "FTL's folder has a line break in its name: no menu entry can name it. Nothing more was installed."; exit 1 ;; esac
entry_value() { printf '%s' "$1" | sed -e 's/\\/\\\\/g'; }
entry_exec() { printf '%s' "$1" | sed -e 's/\\/\\\\\\\\/g' -e 's/["`$]/\\\\&/g' -e 's/%/%%/g'; }
ENTRY="[Desktop Entry]
Type=Application
Name=FTL Rewind
Exec=\"$(entry_exec "$TARGET/FTLRewind")\"
Path=$(entry_value "$TARGET")
Icon=$(entry_value "$TARGET/exe_icon.bmp")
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
echo "${XDG_DATA_HOME:-~/.local/share}/FTL-Rewind. To uninstall, delete the FTLRewind folder above and the two"
echo "ftl-rewind.desktop files; your profiles and demos stay in FTL-Rewind until you delete that folder too."
[ -t 0 ] && read -r -p "Press Enter to close. " _ || true
