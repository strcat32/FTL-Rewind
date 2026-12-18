#!/usr/bin/env bash
# FTL: Rewind installer for Linux. Finds Steam's Linux FTL (1.6.13) in your Steam libraries, or asks where it is, and
# sets FTL: Rewind up in a folder of its own, FTLRewind in your FTL folder, from a copy of the game. Your FTL folder,
# your saves and any Hyperspace setup stay as they are. Run it again to update.
#     Usage: ./install.sh ["<FTL folder>"]      (with a folder given, nothing is asked)
set -e
# (A folder given or typed is meant from where the installer was started, not from the installer's own folder.)
START="$PWD"
absolute() { case "$1" in /* | "") printf '%s' "$1" ;; *) printf '%s' "$START/$1" ;; esac; }
cd "$(dirname "$(readlink -f "$0")")"
HERE="$PWD"
[ -f FTLRewind.so ] && [ -f FTLRewind ] && [ -f builds.txt ] || { echo "The installer can't find its own files (FTLRewind.so, FTLRewind and builds.txt beside install.sh). Unpack the whole archive first. Nothing was installed."; exit 1; }
close() { [ -t 0 ] && read -r -p "Press Enter to close. " _ || true; }

# builds.txt, one table for this installer and Windows': the programs FTL: Rewind runs and the game data FTL ships,
# by SHA-256. build_name: which FTL an FTL.amd64 is (nothing for one FTL: Rewind doesn't run).
build_name() { tr -d '\r' < "$HERE/builds.txt" | sed -n "s/^$(sha256sum "$1" | cut -d' ' -f1) linux [^ ]* \(.*\)\$/\1/p" | head -n 1; }
data_shipped() { tr -d '\r' < "$HERE/builds.txt" | grep -q "^$(sha256sum "$1" | cut -d' ' -f1) data "; }

# 1. Which FTL: the folder given; else every FTL in Steam's usual places and the libraries Steam lists, to choose
#    from, or the folder typed.
FTL="$(absolute "${1:-}")"
FTL="${FTL//[\"\']/}"
if [ -z "$FTL" ]; then
    echo "Looking for FTL..."
    FOUND=()
    NAMES=()
    add() {
        local dir known name
        dir="$(readlink -f "$1" 2>/dev/null)" || return 0
        [ -f "$dir/data/FTL.amd64" ] || return 0
        for known in "${FOUND[@]}"; do
            if [ "$known" = "$dir" ]; then return 0; fi
        done
        name="$(build_name "$dir/data/FTL.amd64")"
        if [ -z "$name" ]; then
            echo "(Not a program FTL: Rewind runs: data/FTL.amd64 in \"$dir\".)"
            return 0
        fi
        FOUND+=("$dir")
        NAMES+=("$name")
    }
    for steam in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
        [ -d "$steam/steamapps" ] || continue
        add "$steam/steamapps/common/FTL Faster Than Light"
        [ -f "$steam/steamapps/libraryfolders.vdf" ] || continue
        while read -r lib; do
            add "$lib/steamapps/common/FTL Faster Than Light"
        done < <(sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"/\1/p' "$steam/steamapps/libraryfolders.vdf")
    done
    another=""
    if [ "${#FOUND[@]}" -eq 1 ]; then
        echo "Found FTL, ${NAMES[0]}:"
        echo "  ${FOUND[0]}"
        # (No input, the installer started by a script: as Enter.)
        if ! read -r -p "Install FTL: Rewind for it?  [Enter] yes   [C] another folder   [N] no : " answer; then answer=""; echo; fi
        case "${answer,,}" in
            "" | y | yes) FTL="${FOUND[0]}" ;;
            c) another=1 ;;
            *) echo "Nothing was installed."; close; exit 1 ;;
        esac
    elif [ "${#FOUND[@]}" -gt 1 ]; then
        echo "Found FTL in ${#FOUND[@]} places:"
        for i in "${!FOUND[@]}"; do printf '  [%d] %-14s %s\n' "$((i + 1))" "${NAMES[$i]}" "${FOUND[$i]}"; done
        echo "  [C] another folder"
        while [ -z "$FTL" ] && [ -z "$another" ]; do
            if ! read -r -p "Which one is FTL: Rewind for? (run the installer again for another) : " answer; then
                echo; echo "None was chosen. Nothing was installed."; exit 1
            fi
            case "${answer,,}" in
                c) another=1 ;;
                *[!0-9]* | "") ;;
                *) if [ "$answer" -ge 1 ] && [ "$answer" -le "${#FOUND[@]}" ]; then FTL="${FOUND[$((answer - 1))]}"; fi ;;
            esac
        done
    else
        echo "No FTL was found in Steam's libraries."
        another=1
    fi
    if [ -n "$another" ]; then
        read -r -p "Where is FTL installed (the folder with data/FTL.amd64)? " FTL || { FTL=""; echo; }
        FTL="${FTL//[\"\']/}"
        FTL="$(absolute "$FTL")"
    fi
fi
[ -f "$FTL/data/FTL.amd64" ] || { echo "No data/FTL.amd64 in \"$FTL\". Nothing was installed."; close; exit 1; }
GAME="$FTL/data"
TARGET="$FTL/FTLRewind"

# 2. Its files. FTL.amd64 must be a program FTL: Rewind runs (by its SHA-256: Steam's Linux FTL 1.6.13, and no
#    other); ftl.dat may be any: one FTL doesn't ship (a mod's) is taken as it is, with a word about it. A mod's
#    images, sound and translations are used; modded rules (data/'s files) play their own demos. The game checks it
#    has all of FTL's files.
DATA="$GAME/ftl.dat"
if [ ! -f "$DATA" ]; then
    echo "No ftl.dat, FTL's game data, in \"$GAME\". In Steam: FTL's Properties, Installed Files, Verify integrity"
    echo "of game files; then run this installer again. Nothing was installed."
    close
    exit 1
fi
echo "Checking FTL's files in \"$GAME\"..."
NAME="$(build_name "$GAME/FTL.amd64")"
if [ -z "$NAME" ]; then
    echo "This FTL.amd64 is not one FTL: Rewind can run: it runs Steam's Linux FTL 1.6.13 as Steam installs it. In"
    echo "Steam: FTL's Properties, Installed Files, Verify integrity of game files; then run this installer again."
    echo "Nothing was installed."
    close
    exit 1
fi
echo "Installing FTL: Rewind for $NAME into \"$TARGET\""
# (FTL: Hyperspace's data, by its file's name among the package's names, which are in the file's first megabyte.)
if ! data_shipped "$DATA" && head -c 1048576 "$DATA" | grep -aq "data/hyperspace.xml"; then
    echo
    echo "This FTL's ftl.dat holds the data of FTL: Hyperspace. Mods made for Hyperspace don't play in FTL: Rewind."
    if [ -f "$GAME/ftl.dat.vanilla" ] && data_shipped "$GAME/ftl.dat.vanilla"; then
        DATA="$GAME/ftl.dat.vanilla"
        echo "FTL's own game data, which your mod manager kept beside it (ftl.dat.vanilla), is taken instead: FTL: Rewind"
        echo "plays FTL as it is. Your modded FTL stays as it is."
    else
        echo "It is taken as it is, and the game may fail or play wrong with it. For FTL as it is: take the mods out with"
        echo "your mod manager, or have Steam check FTL's files (Properties, Installed Files, Verify integrity), and run"
        echo "this installer again."
    fi
    echo
elif ! data_shipped "$DATA"; then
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
fi

# 3. The game: its program, Steam's library and the licenses, and that data.
if ! mkdir -p "$TARGET/amd64" "$TARGET/licenses" 2>/dev/null || [ ! -w "$TARGET" ] || [ ! -w "$TARGET/amd64" ]; then
    echo "FTL: Rewind's folder can't be written: $TARGET"
    echo "Nothing was installed. Check the folder's permissions, or run the installer with another FTL folder."
    close
    exit 1
fi
# put <file> <to>: a copy; one that fails says which file and why (no permission, a full disk), and ends the installer.
put() {
    local why
    why="$(cp -f "$1" "$2" 2>&1)" && return 0
    echo "\"$(basename "$1")\" can't be copied to \"$TARGET\": ${why##*: }."
    echo "FTL: Rewind isn't installed completely. If it is running, close it; check the folder's permissions and that its"
    echo "disk has room; then run this installer again."
    close
    exit 1
}
put "$GAME/FTL.amd64" "$TARGET/"
put "$GAME/amd64/libsteam_api.so" "$TARGET/amd64/"
cp -f "$GAME"/licenses/* "$TARGET/licenses/" 2>/dev/null || true
cp -f "$GAME/exe_icon.bmp" "$TARGET/" 2>/dev/null || true
put "$DATA" "$TARGET/ftl.dat"

# 4. FTL: Rewind: FTLRewind.so and its launch script, FTLRewind (it starts the game with it), and the documents.
put FTLRewind.so "$TARGET/FTLRewind.so.new"
mv -f "$TARGET/FTLRewind.so.new" "$TARGET/FTLRewind.so"
put FTLRewind "$TARGET/"
chmod +x "$TARGET/FTLRewind"
for f in README.md INSTALL.md CHANGELOG.md LICENSE LICENSE-AGPL-3.0 COPYRIGHT.md; do if [ -f "$f" ]; then put "$f" "$TARGET/"; fi; done
if [ -f docs/usage.md ] && mkdir -p "$TARGET/docs" 2>/dev/null; then
    for f in docs/*.md; do put "$f" "$TARGET/docs/"; done
fi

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
# (An entry that can't be written: the game is installed all the same.)
MENU="$HOME/.local/share/applications"
START_WITH="Start it with \"FTL Rewind\" in your applications menu or on your desktop."
if ! mkdir -p "$MENU" 2>/dev/null || ! { echo "$ENTRY" > "$MENU/ftl-rewind.desktop"; } 2>/dev/null; then
    START_WITH="Start it with the file FTLRewind in that folder (\"$MENU\" can't be written: no menu entry)."
fi
DESKTOP="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
if [ -d "$DESKTOP" ] && { echo "$ENTRY" > "$DESKTOP/ftl-rewind.desktop"; } 2>/dev/null; then
    chmod +x "$DESKTOP/ftl-rewind.desktop"
    gio set "$DESKTOP/ftl-rewind.desktop" metadata::trusted true 2>/dev/null || true
fi

echo
echo "Done. FTL: Rewind is installed in:"
echo "  $TARGET"
echo "$START_WITH Your profiles and demos go to"
echo "${XDG_DATA_HOME:-~/.local/share}/FTL-Rewind. To uninstall, delete the FTLRewind folder above and the two"
echo "ftl-rewind.desktop files; your profiles and demos stay in FTL-Rewind until you delete that folder too."
# (The folder, shown: where a player started the installer and there is a desktop to show it on.)
if [ -t 0 ] && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; } && command -v xdg-open >/dev/null 2>&1; then
    (xdg-open "$TARGET" >/dev/null 2>&1 &) || true
fi
close
