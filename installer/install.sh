#!/usr/bin/env bash
# ============================================================================================================
#  FTL: Rewind installer (Linux). Run it in a terminal, from the unpacked archive:  ./install.sh
#
#  Installs FTL: Rewind into its own folder, FTLRewind in your FTL folder (Steam's "FTL Faster Than Light"):
#    - copies the game's own files there (your FTL folder is only read, never changed),
#    - runs that copy as it is: FTL: Rewind is built for Steam's Linux FTL, 1.6.13 (FTL.amd64),
#    - installs FTL: Rewind: FTLRewind.so and its launch script, FTLRewind, which starts the game with it.
#  The game data stays FTL's own. Hyperspace or Multiverse in your FTL folder, and your saves, stay as they are.
#  FTL: Rewind keeps its profiles and demos in ~/.local/share/FTL-Rewind; it offers to import your progress on its
#  first start.
#
#  Updating: run the installer of a newer version. It finds the installation (through its menu entry, or in FTL's
#  FTLRewind folder) and updates it in place. Replacing a newer version with an older one needs --force.
#
#  Options:  --ftl <FTL folder>   --target <install folder>
#            --no-shortcut   --force   --yes (no questions, for scripts: a menu entry, no desktop shortcut)
#            --uninstall (removes the installation, its menu entry and shortcut; your profiles and demos stay)
# ============================================================================================================
set -u
umask 022

PKG="$(cd "$(dirname "$(readlink -f "$0")")" && pwd -P)"
VERSION=dev
[ -f "$PKG/VERSION" ] && VERSION="$(head -n 1 "$PKG/VERSION")"
# The build (the repository's commit): development builds share a version.
BUILD=""
[ -f "$PKG/BUILD" ] && BUILD="$(head -n 1 "$PKG/BUILD")"
# (The copy an installation keeps, for --uninstall: the installation's own.)
if [ ! -f "$PKG/VERSION" ] && [ -f "$PKG/ftl-rewind-install.txt" ]; then
    VERSION="$(sed -n 's/^version=//p' "$PKG/ftl-rewind-install.txt" | head -n 1)"
    BUILD="$(sed -n 's/^build=//p' "$PKG/ftl-rewind-install.txt" | head -n 1)"
fi
[ -n "$VERSION" ] || VERSION=dev
BUILDNOTE=""
[ -n "$BUILD" ] && BUILDNOTE=" (build $BUILD)"

# Steam's Linux FTL 1.6.13 (depot 221002): the one Linux build FTL: Rewind is built for.
EXE_1613="23897b7e7b538da7b5858e86aed87bd2a1e567d33d12d956761099628f557d80"
# Unmodded ftl.dat files we have tested (others still work; they only get a note): 1.6.9 to 1.6.14's (Linux 1.6.13's
# is Windows 1.6.9's, byte for byte), and 1.6.22's.
VANILLA_DATA="d7c4744f91f96303c0342b30c2dcb63843050e0f489426200c683d02fb8abc7d 5a4c570d5d21c2cdb5919c8ffb0b067aac188d2ebe330a07f1ff824e267061cc"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
MENU_FILE="$DATA_HOME/applications/ftl-rewind.desktop"
MARKER=ftl-rewind-install.txt

AUTO="" NOSHORTCUT="" FORCE="" UNINSTALL="" FTL="" FTL_ROOT="" TARGET=""
while [ $# -gt 0 ]; do
    case "$1" in
        --yes|-y) AUTO=1 ;;
        --no-shortcut) NOSHORTCUT=1 ;;
        --force) FORCE=1 ;;
        --uninstall) UNINSTALL=1 ;;
        --ftl) [ $# -ge 2 ] || { echo "--ftl needs a folder"; exit 1; }; FTL="$2"; shift ;;
        --ftl=*) FTL="${1#--ftl=}" ;;
        --target) [ $# -ge 2 ] || { echo "--target needs a folder"; exit 1; }; TARGET="$2"; shift ;;
        --target=*) TARGET="${1#--target=}" ;;
        -h|--help) sed -n '3,18s/^#  \{0,1\}//p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1 (see ./install.sh --help)"; exit 1 ;;
    esac
    shift
done

fail() {
    [ $# -gt 0 ] && echo "ERROR: $*"
    echo
    if [ -n "$UNINSTALL" ]; then echo " Nothing was removed."; else echo " Installation stopped. Your FTL folder was not changed."; fi
    exit 1
}
# Asks a yes/no question; $2 is the answer on Enter (y or n). With --yes, that answer is taken.
ask() {
    local answer
    [ -n "$AUTO" ] && { [ "$2" = y ]; return; }
    while :; do
        if [ "$2" = y ]; then read -r -p "  $1 [Y/n] " answer || return 1; else read -r -p "  $1 [y/N] " answer || return 1; fi
        case "${answer:-$2}" in [Yy]|[Yy][Ee][Ss]) return 0 ;; [Nn]|[Nn][Oo]) return 1 ;; esac
    done
}
# (From standard input: sha256sum marks the line of a file name with a backslash in it with a backslash of its own.)
sha256() { sha256sum 2>/dev/null < "$1" | cut -d ' ' -f 1; }
# "1.2.3" -> 10020031; a pre-release ("1.2.3-dev") sorts just before it.
version_code() {
    local v="$1" m n p r=1 x
    case "$v" in *-*) r=0 ;; esac
    IFS=.-+ read -r m n p _ <<< "$v"
    for x in m n p; do case "${!x:-}" in ''|*[!0-9]*) eval "$x=0" ;; esac; done
    echo $(( ((10#$m * 1000 + 10#$n) * 1000 + 10#$p) * 10 + r ))
}
# A value from the installation's marker file.
marker_value() { sed -n "s/^$1=//p" "$TARGET/$MARKER" 2>/dev/null | head -n 1; }
# A path given on the command line or typed (maybe quoted, as a folder dragged into the terminal is).
unquote() {
    local s="$1"
    case "$s" in \"*\") s="${s#\"}"; s="${s%\"}" ;; \'*\') s="${s#\'}"; s="${s%\'}" ;; esac
    case "$s" in "~") s="$HOME" ;; "~"/*) s="$HOME/${s#"~/"}" ;; esac
    printf '%s' "$s"
}

# --------------------------------------------------------------------------------------------- FTL's folder ---
# FTL is the folder with FTL.amd64 (Steam's "FTL Faster Than Light/data"), FTL_ROOT the game's folder around it.
normalize_ftl() {
    local f
    f="$(unquote "$FTL")"
    [ -n "$f" ] || { echo "ERROR: No FTL folder was given."; return 1; }
    [ -f "$f" ] && f="$(dirname "$f")"
    [ -f "$f/data/FTL.amd64" ] && f="$f/data"
    if [ ! -f "$f/FTL.amd64" ]; then
        if [ -f "$f/FTLGame.exe" ] || [ -f "$f/../FTLGame.exe" ]; then
            echo "ERROR: \"$f\" holds FTL's Windows version (Steam runs it through Proton)."
            echo "  FTL: Rewind for Linux runs Steam's Linux FTL: in Steam, open FTL's Properties, Compatibility,"
            echo "  untick \"Force the use of a specific Steam Play compatibility tool\", and let Steam update the game."
        else
            echo "ERROR: There is no FTL.amd64 in \"$f\" (nor in its data folder)."
        fi
        return 1
    fi
    FTL="$(cd "$f" && pwd -P)"
    FTL_ROOT="$FTL"
    [ "$(basename "$FTL")" = data ] && FTL_ROOT="$(dirname "$FTL")"
    return 0
}
check_ftl_dir() { [ -z "$FTL" ] && [ -f "$1/data/FTL.amd64" ] && FTL="$1"; return 0; }
check_steam_root() {
    local root="$1" library
    [ -n "$FTL" ] && return 0
    [ -d "$root/steamapps" ] || return 0
    check_ftl_dir "$root/steamapps/common/FTL Faster Than Light"
    [ -f "$root/steamapps/libraryfolders.vdf" ] || return 0
    # Every Steam library: "path"  "<folder>" (a backslash doubled).
    while IFS= read -r library; do
        check_ftl_dir "${library//\\\\/\\}/steamapps/common/FTL Faster Than Light"
    done < <(sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$root/steamapps/libraryfolders.vdf")
}
find_ftl() {
    local root
    # The package may sit inside the FTL folder (FTL Faster Than Light/FTLRewind/install.sh).
    [ -f "$PKG/../data/FTL.amd64" ] && FTL="$PKG/.."
    # Steam: its usual places (native, the old ~/.steam links, Flatpak's and Snap's).
    for root in "$DATA_HOME/Steam" "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.steam/root" \
                "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/snap/steam/common/.local/share/Steam"; do
        check_steam_root "$root"
    done
    if [ -z "$FTL" ]; then
        if [ -n "$AUTO" ] || [ ! -t 0 ]; then
            echo "ERROR: FTL was not found. Pass its folder: ./install.sh --ftl \"<...>/steamapps/common/FTL Faster Than Light\""
            return 1
        fi
        echo " FTL was not found automatically."
        read -r -p "Type your FTL folder (the one with data/FTL.amd64) and press Enter: " FTL || return 1
    fi
    normalize_ftl
}
# The installation the menu entry leads to (its Path=), if it is one.
find_menu_install() {
    local dir
    [ -f "$MENU_FILE" ] || return 0
    dir="$(sed -n 's/^Path=//p' "$MENU_FILE" | head -n 1)"
    dir="${dir//\\\\/\\}"
    [ -n "$dir" ] && [ -f "$dir/$MARKER" ] && TARGET="$dir"
    return 0
}
describe_ftl() {
    local sum
    sum="$(sha256 "$FTL/FTL.amd64")"
    if [ "$sum" = "$EXE_1613" ]; then
        echo "              Steam's FTL 1.6.13 for Linux (FTL: Rewind runs it as it is)"
    else
        echo "              an FTL.amd64 we don't know (SHA-256 $sum)"
    fi
    ls "$FTL"/Hyperspace*.so >/dev/null 2>&1 \
        && echo "              Hyperspace is installed there (maybe Multiverse): it stays as it is, beside FTL: Rewind."
    [ -f "$FTL/ftl.dat.vanilla" ] \
        && echo "              Its game data is modded (ftlman): FTL: Rewind starts from the untouched copy ftlman keeps."
    return 0
}
# The game, started from this folder, running?
running_in() {
    local exe
    for exe in /proc/[0-9]*/exe; do
        [ "$(readlink "$exe" 2>/dev/null)" = "$1/FTL.amd64" ] && return 0
    done
    return 1
}

# ------------------------------------------------------------------------------------------- desktop entries ---
# A path as a desktop entry's string value (a backslash doubled), and as Exec's quoted argument (", `, $ and \
# escaped inside the quotes, then the string rule on top; % doubled).
desktop_string() { local s="$1"; s="${s//\\/\\\\}"; printf '%s' "$s"; }
desktop_exec() {
    local s="$1"
    s="${s//\\/\\\\}"; s="${s//\"/\\\"}"; s="${s//\`/\\\`}"; s="${s//\$/\\\$}"
    s="\"$s\""; s="${s//\\/\\\\}"; s="${s//%/%%}"
    printf '%s' "$s"
}
# Writes a desktop entry for the installation; prints its path.
write_desktop() {
    local file="$1"
    mkdir -p "$(dirname "$file")" || return 1
    {
        echo "[Desktop Entry]"
        echo "Type=Application"
        echo "Name=FTL Rewind"
        echo "Comment=FTL: Rewind: watch, rewind and replay your FTL runs"
        echo "Exec=$(desktop_exec "$TARGET/FTLRewind")"
        echo "Path=$(desktop_string "$TARGET")"
        [ -f "$TARGET/exe_icon.bmp" ] && echo "Icon=$(desktop_string "$TARGET/exe_icon.bmp")"
        echo "Terminal=false"
        echo "Categories=Game;"
    } > "$file" || return 1
    chmod 755 "$file"
    printf '%s' "$file"
}
desktop_folder() {
    local d=""
    command -v xdg-user-dir >/dev/null 2>&1 && d="$(xdg-user-dir DESKTOP 2>/dev/null)"
    { [ -n "$d" ] && [ "$d" != "$HOME" ]; } || d="$HOME/Desktop"
    [ -d "$d" ] && printf '%s' "$d"
}
refresh_menus() {
    command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$DATA_HOME/applications" 2>/dev/null
    return 0
}

# ---------------------------------------------------------------------------------------- where to install ---
echo
echo " FTL: Rewind $VERSION installer$BUILDNOTE"
echo " ==============================="
echo
if [ -z "$UNINSTALL" ]; then
    [ -f "$PKG/rewind/FTLRewind.so" ] && [ -f "$PKG/rewind/FTLRewind" ] \
        || fail "The package is incomplete: rewind/FTLRewind.so is missing. Unpack the whole archive, then run install.sh from it."
fi
if [ -n "$FTL" ]; then
    normalize_ftl || fail
    [ -n "$TARGET" ] || TARGET="$FTL_ROOT/FTLRewind"
fi
# (The package unpacked into the installation, or the copy of install.sh it keeps for --uninstall.)
[ -z "$TARGET" ] && [ -f "$PKG/$MARKER" ] && TARGET="$PKG"
[ -n "$TARGET" ] || find_menu_install
if [ -z "$TARGET" ]; then
    find_ftl || fail
    TARGET="$FTL_ROOT/FTLRewind"
fi
TARGET="$(unquote "$TARGET")"
TARGET="$(realpath -m -- "$TARGET")" || fail "\"$TARGET\" is not a folder name."

# ---------------------------------------------------------------------------------------------- uninstalling ---
if [ -n "$UNINSTALL" ]; then
    [ -f "$TARGET/$MARKER" ] || fail "\"$TARGET\" is not an FTL: Rewind installation (no $MARKER in it).
  Name its folder: ./install.sh --uninstall --target <folder>"
    running_in "$TARGET" && fail "FTL: Rewind is running. Close the game first."
    echo " Removing FTL: Rewind $(marker_value version) from:"
    echo "   $TARGET"
    echo " Your profiles, demos and settings stay in $DATA_HOME/FTL-Rewind."
    echo
    [ -n "$AUTO" ] || ask "Remove it now?" n || { echo; echo " Nothing was removed."; exit 1; }
    for entry in "$(marker_value shortcut)" "$(marker_value menu)"; do
        [ -n "$entry" ] && [ -f "$entry" ] && grep -qxF "Path=$(desktop_string "$TARGET")" "$entry" && rm -f "$entry"
    done
    refresh_menus
    # What the installer put there, and what the game writes beside it (its logs); anything else stays.
    (
        cd "$TARGET" || exit 1
        rm -f FTL.amd64 ftl.dat exe_icon.bmp FTLRewind FTLRewind.so rewind_memory.txt install.sh README.md INSTALL.md \
            LICENSE COPYRIGHT.md SOURCE.txt FTL.log zhl.log zhl.log.bak rewind_log.txt rewind_log.1.txt rewind_log.2.txt \
            "$MARKER"
        rm -f amd64/libsteam_api.so licenses/README-FreeType.txt licenses/README-RapidXML.txt licenses/README-zlib.txt
        rmdir amd64 licenses 2>/dev/null
    )
    rmdir "$TARGET" 2>/dev/null
    echo
    if [ -d "$TARGET" ]; then
        echo " Done. FTL: Rewind is removed. These files in its folder are not its own, so they stay:"
        ls -A "$TARGET" | sed 's/^/   /'
    else
        echo " Done. FTL: Rewind is removed."
    fi
    exit 0
fi

UPDATE="" REPAIR="" OLDVERSION="" OLDFTL="" OLDLNK="" OLDMENU=""
if [ -f "$TARGET/$MARKER" ]; then
    UPDATE=1
    OLDVERSION="$(marker_value version)"
    OLDFTL="$(marker_value ftl)"
    OLDLNK="$(marker_value shortcut)"
    OLDMENU="$(marker_value menu)"
fi

# The game files come from your FTL: needed for a new installation, or to repair a damaged one.
NEEDGAME=""
for f in FTL.amd64 ftl.dat amd64/libsteam_api.so; do [ -f "$TARGET/$f" ] || NEEDGAME=1; done
if [ -n "$NEEDGAME" ] && [ -z "$FTL" ]; then
    if [ -n "$OLDFTL" ] && [ -f "$OLDFTL/FTL.amd64" ]; then FTL="$OLDFTL"; normalize_ftl || fail; fi
    [ -n "$FTL" ] || find_ftl || fail
fi
if [ -n "$FTL" ] && { [ "$TARGET" = "$FTL" ] || [ "$TARGET" = "$FTL_ROOT" ]; }; then
    fail "FTL: Rewind must go into its own folder, not into the FTL folder itself."
fi

if [ -z "$UPDATE" ]; then
    echo " Your FTL:    $FTL"
    echo "              (only read - nothing in it is changed)"
    describe_ftl
    echo " Installing:  $TARGET"
    echo " Profiles and demos: $DATA_HOME/FTL-Rewind"
else
    [ -n "$OLDVERSION" ] || OLDVERSION=unknown
    if [ "$(version_code "$OLDVERSION")" -gt "$(version_code "$VERSION")" ]; then
        if [ -z "$FORCE" ]; then
            echo " FTL: Rewind $OLDVERSION is installed in:"
            echo "   $TARGET"
            echo " That is newer than this package ($VERSION), so nothing was changed."
            echo " To install $VERSION anyway, run:  ./install.sh --force"
            fail
        fi
        echo " Replacing FTL: Rewind $OLDVERSION with the older version $VERSION (--force)."
    elif [ "$OLDVERSION" = "$VERSION" ]; then
        # Same version: a different FTLRewind.so means a newer development build.
        if [ "$(sha256 "$TARGET/FTLRewind.so")" = "$(sha256 "$PKG/rewind/FTLRewind.so")" ]; then
            REPAIR=1
            echo " FTL: Rewind $VERSION is already installed - installing it again (repair)."
        else
            echo " Updating FTL: Rewind $VERSION to a new build."
        fi
    else
        echo " Updating FTL: Rewind $OLDVERSION to $VERSION."
    fi
    echo " Folder:      $TARGET"
    echo "              Your profiles, demos and settings are kept ($DATA_HOME/FTL-Rewind)."
fi
# Only Steam's 1.6.13: checked before anything is copied.
not_1613() {
    echo "ERROR: This FTL.amd64 is not Steam's FTL 1.6.13 for Linux (its SHA-256 is $1)."
    echo "  FTL: Rewind for Linux is built for Steam's 1.6.13 only: GOG's and Humble's Linux FTL (1.6.12) aren't"
    echo "  supported. If it is Steam's: use \"Verify integrity of game files\" in Steam, then run this again."
    fail
}
if [ -n "$NEEDGAME" ]; then
    sum="$(sha256 "$FTL/FTL.amd64")"
    [ "$sum" = "$EXE_1613" ] || not_1613 "$sum"
fi
if [ "$(id -u)" = 0 ]; then
    echo " Note: you run this as root: the files and the menu entry will be root's. To install it for yourself,"
    echo " run it without sudo."
fi
echo
if [ -z "$AUTO" ]; then
    [ -t 0 ] || fail "No terminal to answer in: run ./install.sh in a terminal, or pass --yes."
    ask "Install now?" y || { echo; echo " Nothing was installed."; exit 1; }
    echo
fi

# -------------------------------------------------------------------------------------- the install folder ---
{ mkdir -p "$TARGET" 2>/dev/null && touch "$TARGET/.write-test" 2>/dev/null; } \
    || fail "You may not write to \"$TARGET\". Install somewhere else: ./install.sh --target ~/Games/FTLRewind"
rm -f "$TARGET/.write-test"
if [ -z "$UPDATE" ]; then
    other="$(ls -A "$TARGET" | grep -vxE 'install\.sh|README\.md|INSTALL\.md|CHANGELOG\.md|LICENSE|COPYRIGHT\.md|VERSION|BUILD|SOURCE\.txt|rewind|docs' | head -n 1)"
    [ -z "$other" ] || fail "\"$TARGET\" already contains other files and is not an FTL: Rewind installation.
  Empty it, or choose another folder with --target."
fi
# A running game would keep the version it started with: close it first.
tries=0
while running_in "$TARGET"; do
    echo " FTL: Rewind is running. Close the game first."
    tries=$((tries + 1))
    { [ -n "$AUTO" ] || [ $tries -gt 20 ]; } && fail
    read -r -p "Close it, then press Enter to continue." _ || fail
done

# Copies a file into place: written beside it, then renamed over it (a program running it keeps the file it has, and
# a file linked elsewhere is not written through).
put() {
    local from="$1" to="$2" mode="$3"
    [ "$from" -ef "$to" ] && return 0
    mkdir -p "$(dirname "$to")" || return 1
    cp -f "$from" "$to.new.$$" && chmod "$mode" "$to.new.$$" && mv -f "$to.new.$$" "$to" \
        || { rm -f "$to.new.$$"; return 1; }
}
copy_failed() { fail "Copying files failed (see above)."; }

# ------------------------------------------------------------------------------------ game files (read-only) ---
if [ -z "$NEEDGAME" ]; then
    echo " [1/3] Game files are already there"
else
    echo " [1/3] Copying the game files"
    put "$FTL/FTL.amd64" "$TARGET/FTL.amd64" 755 || copy_failed
    # A mod manager (ftlman) keeps an untouched copy of the game data when it patches mods in; prefer that.
    DATA="$FTL/ftl.dat"
    [ -f "$FTL/ftl.dat.vanilla" ] && DATA="$FTL/ftl.dat.vanilla"
    put "$DATA" "$TARGET/ftl.dat" 644 || copy_failed
    # A stale backup would be taken as the base game data.
    rm -f "$TARGET/ftl.dat.vanilla"
    # Steam's library: FTL.amd64 needs it to start (FTL: Rewind keeps the game from starting Steam).
    put "$FTL/amd64/libsteam_api.so" "$TARGET/amd64/libsteam_api.so" 755 || copy_failed
    if [ -f "$FTL/exe_icon.bmp" ]; then put "$FTL/exe_icon.bmp" "$TARGET/exe_icon.bmp" 644 || copy_failed; fi
    for f in "$FTL"/licenses/*; do
        if [ -f "$f" ]; then put "$f" "$TARGET/licenses/$(basename "$f")" 644 || copy_failed; fi
    done
    sum="$(sha256 "$TARGET/ftl.dat")"
    case " $VANILLA_DATA " in
        *" $sum "*) ;;
        *) echo "       Note: your ftl.dat is not a version we have tested. If FTL was modded with Slipstream"
           echo "       before, use \"Verify integrity of game files\" in Steam and run this installer again." ;;
    esac
fi

# --------------------------------------------------------------------------------------------- FTL as it is ---
sum="$(sha256 "$TARGET/FTL.amd64")"
[ "$sum" = "$EXE_1613" ] || not_1613 "$sum"
echo " [2/3] The copy is Steam's FTL 1.6.13 for Linux - FTL: Rewind runs it as it is"

# ------------------------------------------------------------------------------------------------ FTL: Rewind ---
echo " [3/3] Installing FTL: Rewind"
put "$PKG/rewind/FTLRewind.so" "$TARGET/FTLRewind.so" 644 || copy_failed
# The launch script: it starts FTL.amd64 with FTLRewind.so preloaded, from its own folder.
put "$PKG/rewind/FTLRewind" "$TARGET/FTLRewind" 755 || copy_failed
# What FTL: Rewind reads as it starts, for its keyframes (instant seeking): without it, it runs without them.
# (It is the build's own: a map of FTL's memory for that FTL.)
rm -f "$TARGET/rewind_memory.txt"
if [ -f "$PKG/rewind/rewind_memory.txt" ]; then put "$PKG/rewind/rewind_memory.txt" "$TARGET/rewind_memory.txt" 644 || copy_failed; fi
for f in README.md INSTALL.md LICENSE COPYRIGHT.md SOURCE.txt; do
    if [ -f "$PKG/$f" ]; then put "$PKG/$f" "$TARGET/$f" 644 || copy_failed; fi
done
# The installer itself: "install.sh --uninstall" in the installation.
put "$PKG/install.sh" "$TARGET/install.sh" 755 || copy_failed
# The game's libraries (libGL, libX11, libasound): every desktop has them, a minimal system may not.
missing="$(cd "$TARGET" && ldd ./FTL.amd64 2>/dev/null | sed -n 's/^[[:space:]]*\([^ ]*\) => not found.*/\1/p' | tr '\n' ' ')"
if [ -n "$missing" ]; then
    echo "       Note: the game needs libraries this system lacks: $missing"
    echo "       Install them with your package manager (on Debian and Ubuntu: libgl1 libx11-6 libasound2)."
fi

# ------------------------------------------------------------------------------- menu entry, shortcut, marker ---
# A new installation asks for an entry in the applications menu and a desktop shortcut. An update refreshes the ones
# it made before, if they still exist; one you deleted stays deleted.
MENU="" LNK=""
if [ -n "$UPDATE" ]; then
    if [ -n "$OLDMENU" ] && [ -f "$OLDMENU" ]; then MENU="$(write_desktop "$OLDMENU")"; fi
    if [ -n "$OLDLNK" ] && [ -f "$OLDLNK" ]; then LNK="$(write_desktop "$OLDLNK")"; fi
elif [ -z "$NOSHORTCUT" ]; then
    [ -z "$AUTO" ] && echo
    if ask "Add FTL Rewind to your applications menu?" y; then MENU="$(write_desktop "$MENU_FILE")"; fi
    if [ -z "$AUTO" ] && ask "Add a desktop shortcut?" n; then
        desktop="$(desktop_folder)"
        if [ -n "$desktop" ]; then
            LNK="$(write_desktop "$desktop/ftl-rewind.desktop")"
            # GNOME starts a launcher on the desktop only once it is marked trusted.
            command -v gio >/dev/null 2>&1 && timeout 5 gio set "$LNK" metadata::trusted true >/dev/null 2>&1
        else
            echo "       (No desktop folder found: no shortcut.)"
        fi
    fi
fi
[ -n "$MENU" ] && refresh_menus

[ -n "$FTL" ] || FTL="$OLDFTL"
{
    echo "version=$VERSION"
    echo "build=$BUILD"
    echo "ftl=$FTL"
    echo "ftlversion=1.6.13"
    echo "installed=$(date '+%Y-%m-%d %H:%M:%S')"
    echo "shortcut=$LNK"
    echo "menu=$MENU"
} > "$TARGET/$MARKER" || copy_failed

echo
if [ -n "$REPAIR" ]; then echo " Done. FTL: Rewind $VERSION is repaired in:"
elif [ -n "$UPDATE" ]; then echo " Done. FTL: Rewind is updated to $VERSION in:"
else echo " Done. FTL: Rewind $VERSION is installed in:"; fi
echo "   $TARGET"
if [ -n "$MENU" ]; then echo " Start it from your applications menu: \"FTL Rewind\" (or run FTLRewind in that folder)."
elif [ -n "$LNK" ]; then echo " Start it with the \"FTL Rewind\" shortcut on your desktop (or run FTLRewind in that folder)."
else echo " Start it with FTLRewind in that folder."; fi
echo " In Steam: Add a Non-Steam Game to your library, and choose that FTLRewind."
echo " Your normal FTL is unchanged and keeps its own saves. On its first start, FTL: Rewind offers to import them."
echo " To uninstall: \"$TARGET/install.sh\" --uninstall. Your profiles and demos stay in"
echo " $DATA_HOME/FTL-Rewind until you delete it."
exit 0
