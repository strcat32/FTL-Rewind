# Installing FTL: Rewind

FTL: Rewind runs beside your FTL, in a folder of its own. Your FTL, its saves and any Hyperspace or Multiverse setup
stay as they are. Each release has a bundle for Windows (`FTL-Rewind-<version>-<build>-windows.zip`) and one for
Linux (`FTL-Rewind-<version>-<build>-linux.tar.gz`, for Steam's Linux FTL). Both play alike: a demo recorded on one
plays on the other.

## The installer (Windows)

1. Unpack the zip (right-click it, "Extract All...").
2. Run `install.cmd` from the unpacked `FTLRewind` folder.
3. It says what it found (your FTL, its version, whether it is modded) and asks before it starts.

It then:

- copies FTL's own files into `FTLRewind` inside your FTL folder (your FTL folder is only read);
- runs that copy as it is when it is a version FTL: Rewind is built for: FTL 1.6.9, or Steam's 1.6.14 or 1.6.22;
- downgrades any other version to FTL 1.6.9, with the Hyperspace team's patch from FTL-Version-Rollback (downloaded
  from GitHub, applied by the package's own `bps-patch.exe`, which checks the patch and the result before it replaces
  anything);
- installs FTL: Rewind for that version (`FTLRewind.dll` and its loader, `dbghelp.dll`). The game data stays FTL's
  own: nothing is patched into it;
- asks whether to add a desktop shortcut and a Start menu entry.

Your profiles and demos live in `Documents\My Games\FTL-Rewind`. On the first start FTL: Rewind offers to import your
FTL progress, copying it into a profile of its own.

Options: `/ftl "<FTL folder>"` (when it isn't found), `/target "<folder>"` (another place), `/noshortcut`, `/yes`
(no questions), `/force` (an older version over a newer one).

Running the installer of a newer version updates the installation in place, on the FTL version it has. To move an
installation to the FTL you have now (one that was downgraded to 1.6.9, say, on a Steam FTL that runs as it is now):
delete its `FTLGame.exe` and run the installer again; it copies the game anew. Demos play on every version FTL: Rewind
runs on, whichever recorded them.

## The installer (Linux)

For Steam's Linux FTL, 1.6.13 (`FTL.amd64`). GOG's and Humble's Linux FTL (1.6.12) aren't supported.

1. Unpack the archive: `tar -xzf FTL-Rewind-<version>-<build>-linux.tar.gz` (or with your file manager).
2. In a terminal, in the unpacked `FTLRewind` folder: `./install.sh`
3. It says what it found (your FTL, whether it is modded) and asks before it starts.

It then:

- copies FTL's own files (`FTL.amd64`, `ftl.dat` and Steam's library) into `FTLRewind` inside your FTL folder
  (`steamapps/common/FTL Faster Than Light`; the installer finds it in each of your Steam libraries). Your FTL folder
  is only read;
- installs FTL: Rewind: `FTLRewind.so`, and `FTLRewind`, the script that starts the game with it. The game data stays
  FTL's own;
- asks whether to add it to your applications menu ("FTL Rewind") and to your desktop.

Start it from the applications menu, or with `FTLRewind` in its folder. To start it from Steam (and in a Steam Deck's
Game Mode), add that `FTLRewind` to Steam as a non-Steam game. FTL: Rewind runs apart from Steam: what you play in it
earns no Steam achievements.

If Steam runs your FTL through Proton (FTL's Windows version), the installer says so: switch FTL back to its Linux
version (FTL's Properties in Steam, Compatibility) and let Steam update it.

Your profiles and demos live in `~/.local/share/FTL-Rewind`. On the first start FTL: Rewind offers to import your
FTL progress (from `~/.local/share/FasterThanLight`), copying it into a profile of its own.

Options: `--ftl <FTL folder>` (when it isn't found), `--target <folder>` (another place), `--no-shortcut`, `--yes`
(no questions), `--force` (an older version over a newer one), `--uninstall`.

Running the installer of a newer version updates the installation in place.

## Uninstalling

- **Windows:** delete the `FTLRewind` folder and its shortcuts.
- **Linux:** run `./install.sh --uninstall` in the installation's folder. It removes the installation, its menu entry
  and its desktop shortcut; files of your own in that folder stay.

Your profiles and demos stay in `Documents\My Games\FTL-Rewind` (on Linux: `~/.local/share/FTL-Rewind`) until you
delete that folder too.

## Getting your progress back to FTL

A profile folder of FTL: Rewind (`Documents\My Games\FTL-Rewind\profiles\<the profile's name>\`) holds FTL's own
profile file, `ae_prof.sav` (unlocks, achievements, scores). FTL can take it as it is: close the game, back up your own
FTL's `ae_prof.sav` first (in `Documents\My Games\FasterThanLight\`), then copy the profile's over. That replaces your
FTL's progress. On Linux the folders are `~/.local/share/FTL-Rewind/profiles/<the profile's name>/` and
`~/.local/share/FasterThanLight/`.
