# Installing FTL: Rewind

FTL: Rewind runs on **Steam's FTL**: on Windows 1.6.14 and 1.6.22 (the current beta), and 1.6.9, which is what
Hyperspace's downgrade leaves in your FTL folder; on Linux Steam's 1.6.13. On Windows it also runs on **GOG's FTL**
(FTL: Advanced Edition, 1.6.13) and **the Epic Games Store's FTL** (1.6.12). It installs into a folder of its own,
`FTLRewind` inside your FTL folder, from a copy of the game. Your FTL installation and a Hyperspace or Multiverse setup
stay as they are. By default it plays your FTL profile, in FTL's own folder, as FTL does (it backs it up first): see
"Your FTL profile" below.

## With the installer

1. Download the bundle from [Releases](https://github.com/strcat32/FTL-Rewind/releases) and unpack it:
   `FTL-Rewind-<version>-<build>-windows.zip`, or `FTL-Rewind-<version>-<build>-linux.tar.gz` for Linux.
2. **Windows:** in the unpacked `FTLRewind` folder, run the installer for the store your FTL is from:
   `install_steam.cmd`, `install_gog.cmd` or `install_epic.cmd`.
   **Linux:** run `./install.sh` there, in a terminal.

The installer finds FTL (in your Steam libraries; where GOG Galaxy or GOG's installer put it; where the Epic Games
Launcher put it), or asks where it is,
copies the game into `FTLRewind`, adds FTL: Rewind and a desktop shortcut "FTL Rewind" (on Linux also an applications
menu entry), and shows the folder. If your FTL folder can't be written without an administrator, `FTLRewind` goes
into your own `%LOCALAPPDATA%` instead. You can also give it the FTL folder:
`install_steam.cmd "D:\Steam\steamapps\common\FTL Faster Than Light"`. Run a newer version's installer to update.
The first install takes FTL's settings along (`settings.ini`: the screen, the sound and your key bindings); an
update keeps FTL: Rewind's as they are.

It checks FTL's files first. `FTLGame.exe` (`FTL.amd64` on Linux) must be one of the builds above, as the store
installs it: FTL: Rewind runs on no other, so another one stops the installer. If it is another store's FTL than the
installer's, it is installed as that store's. `ftl.dat` may be modded: when it isn't one FTL ships, the installer
says so and takes it as it is.

## By hand

**Windows:**

1. Make a folder, for example `FTLRewind` in your FTL folder.
2. Copy from your FTL folder into it: `FTLGame.exe`, `ftl.dat` (FTL's own or a mod manager's: it needs all of FTL's
   files; a mod's images and sounds are used), `bass.dll`, `bassmix.dll`, and the store's DLLs: Steam's
   `steam_api.dll` and `steam_wrapper.dll`, or GOG's `Galaxy.dll` and `galaxy_wrapper.dll` (Epic's FTL has none).
3. Copy FTL: Rewind's `dbghelp.dll` into it (from the bundle, or `build\` when you built it).
4. Start `FTLGame.exe` in that folder.

**Linux:**

1. Make a folder, for example `FTLRewind` in your FTL folder.
2. Copy from your FTL's `data` folder into it: `FTL.amd64`, `ftl.dat` (FTL's own or modded) and the `amd64`
   folder.
3. Copy FTL: Rewind's `FTLRewind.so` and `FTLRewind` into it (from the bundle, or `build/linux` when you built it).
4. Start `./FTLRewind` in that folder.

## Building from source

You need Windows 10 or 11 with WSL and Docker. The build runs in FTL: Hyperspace's Docker container
(`hs-devcontainer`: clang with MinGW's libraries, CMake, vcpkg, Lua).

1. Once: install WSL with Ubuntu 24.04 (`wsl --install -d Ubuntu-24.04`) and Docker in it (`sudo apt install
   docker.io`, or Docker Desktop with its WSL integration).
2. In a command prompt:

   ```
   git clone https://github.com/strcat32/FTL-Rewind.git
   cd FTL-Rewind
   build
   ```

`build` makes `build\dbghelp.dll` (Windows, all five FTL versions); `build -Platform linux` makes
`build\linux\FTLRewind.so` and `FTLRewind`; `build -Platform all` both. The first build downloads the container, which
takes a while; later ones take a minute or two. Install the result by hand (above), or pack bundles with installers
as a release has them: `powershell -ExecutionPolicy Bypass -File tools\package-release.ps1` (into `dist\`).

## Uninstalling

Delete the `FTLRewind` folder and the shortcut (on Linux the two `ftl-rewind.desktop` files: on the desktop and in
`~/.local/share/applications`). Your profiles and demos stay in `Documents\My Games\FTL-Rewind` (on Linux
`~/.local/share/FTL-Rewind`) until you delete that folder too.

## Your FTL profile

On the first start FTL: Rewind plays your FTL profile, the one vanilla FTL plays (`Documents\My Games\FasterThanLight`,
on Linux `~/.local/share/FasterThanLight`): what you unlock with either counts for both. It copies that folder's files
into `Documents\My Games\FTL-Rewind\backups\` first. A welcome asks whether to play on with it or to make a new
profile of FTL: Rewind's in the profile manager (PROFILES), where SWITCH changes between them and IMPORT copies your
FTL progress into a new one.

## Getting progress from a profile of FTL: Rewind's back to FTL

EXPORT in PROFILES writes the active profile's progress (not a run in progress) as FTL's own profile file, `ae_prof.sav`, in
a folder of its own in `Documents\My Games\FTL-Rewind\exports\`. Close FTL, copy your FTL's `ae_prof.sav` (in
`Documents\My Games\FasterThanLight\`) aside, then copy the export over it. On Linux the folders are
`~/.local/share/FTL-Rewind/exports/` and `~/.local/share/FasterThanLight/` (or under `$XDG_DATA_HOME`).
