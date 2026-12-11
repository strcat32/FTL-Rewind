# Installing FTL: Rewind

FTL: Rewind runs on Steam's FTL (Windows 1.6.14, 1.6.22 and 1.6.9; Linux 1.6.13), GOG's FTL (Windows, 1.6.13) and
the Epic Games Store's FTL (Windows, 1.6.12). It installs into a folder of its own, `FTLRewind` inside your FTL
folder, from a copy of the game. Your FTL installation and a Hyperspace or Multiverse setup stay as they are.

## With the installer

1. Download the bundle from [Releases](https://github.com/strcat32/FTL-Rewind/releases) and unpack it.
2. **Windows:** run `install.cmd` in the unpacked `FTLRewind` folder.
   **Linux:** run `./install.sh` there, in a terminal.

The installer finds your FTL (with several, you choose), copies it into `FTLRewind`, adds FTL: Rewind and a desktop
shortcut "FTL Rewind", and shows the folder. If it finds no FTL, type the folder, or give it:
`install.cmd "D:\Steam\steamapps\common\FTL Faster Than Light"`.

**Updating:** run the newer version's installer. Your profiles, demos and settings stay.

## By hand

**Windows:**

1. Make a folder, for example `FTLRewind` in your FTL folder.
2. Copy from your FTL folder into it: `FTLGame.exe`, `ftl.dat`, `bass.dll`, `bassmix.dll`, and the store's DLLs:
   Steam's `steam_api.dll` and `steam_wrapper.dll`, or GOG's `Galaxy.dll` and `galaxy_wrapper.dll` (Epic's FTL has
   none).
3. Copy FTL: Rewind's `dbghelp.dll` into it (from the bundle).
4. Start `FTLGame.exe` in that folder.

**Linux:**

1. Make a folder, for example `FTLRewind` in your FTL folder.
2. Copy from your FTL's `data` folder into it: `FTL.amd64`, `ftl.dat` and the `amd64` folder.
3. Copy FTL: Rewind's `FTLRewind.so` and `FTLRewind` into it (from the bundle).
4. Start `./FTLRewind` in that folder.

## The first start

FTL: Rewind plays your FTL profile (ships, achievements, scores, a run in progress) where FTL keeps it, after a
backup. A welcome lets you make a new profile of FTL: Rewind's instead.

## Uninstalling

Delete the `FTLRewind` folder and the shortcut (on Linux the two `ftl-rewind.desktop` files: on the desktop and in
`~/.local/share/applications`). Your profiles and demos stay in `Documents\My Games\FTL-Rewind` (on Linux
`~/.local/share/FTL-Rewind`) until you delete that folder too.

## Building from source

You need Windows 10 or 11 with WSL (Ubuntu 24.04) and Docker in it. The build runs in FTL: Hyperspace's Docker
container.

```
git clone https://github.com/strcat32/FTL-Rewind.git
cd FTL-Rewind
build
```

`build` makes `build\dbghelp.dll` (Windows, all FTL versions); `build -Platform linux` makes
`build\linux\FTLRewind.so` and `FTLRewind`; `build -Platform all` both. The first build downloads the container, which
takes a while. Install the result by hand (above), or pack bundles with installers:
`powershell -ExecutionPolicy Bypass -File tools\package-release.ps1` (into `dist\`).

More: [Installing in the full guide](../docs/usage.md#installing) (what the installer checks, several FTLs, modded
game data)
