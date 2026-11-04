# FTL: Rewind

**FTL: Rewind** is a mod for *FTL: Faster Than Light* that records every run you play and lets you watch it again,
exactly as it happened. Pause anywhere in a replay and take over with **REWIND** to try a different choice: a "what
if", just for learning, which never counts toward your saves, scores, achievements or unlocks.

- **Every run recorded:** automatically, in a small file of your inputs that the game replays exactly. A run you save
  and continue later stays one demo. F11 writes a note into the demo as you play, shown when it's watched.
- **A demo browser** (DEMOS in the main menu): date, ship, result, sector, seed, play time, whether the demo holds the
  whole run, your own comments and notes. FROM shows another profile's demos, demos from elsewhere, or all of them:
  put demos you download into the `external` folder (`Documents\My Games\FTL-Rewind\external`, subfolders too).
- **A precise player:** pause, speed up, step single ticks, jump between beacons and seek anywhere. See the enemy ship
  with full sensors and the star map with full information (every beacon's store, ship, hazard and distress signal,
  the whole sector map). Look into the ship's screens and tooltips while paused. Skip stores, event boxes, pauses and
  idle stretches. A log panel follows the run's choices, store visits, equipment, crew and upgrades, and, as an
  option, its keys and clicks.
- **REWIND:** the REWIND button at the top of a replay (or Enter) takes over at that moment, and you play on from
  there as in a normal game. REWIND again (or Escape) brings you back to the replay where you took over, and can keep
  your play as a fragment with a name and a comment: a small demo of its own, under FRAGMENTS in the demo browser.
- **A run timer** for speedruns, to the millisecond, the same while playing and while watching.
- **Cycle runs:** CYCLE CODE in the hangar takes a run's code from the demo server (ftlrewind.link) and sets the run
  up as it says: the ship, the difficulty, Advanced Edition and the seed.
- **A summary of the run** in every demo, sector by sector: scrap gained and spent, jumps, fights, the hull, and dives
  (jumps into beacons the rebels hold): how many, how they ended, the most in a row. The browser's DIVES column adds
  them up over the demos it lists.
- **Profiles** (PROFILES): import your progress from FTL, and export it back.

The game plays and looks as vanilla FTL does, vanilla bugs included; a few that would hang or crash a run, or carry
one run into the next, are fixed. FTL: Rewind runs on Windows, on FTL 1.6.9 and on Steam's FTL 1.6.14 and 1.6.22 as
they are; the installer brings any other version to 1.6.9. All three play alike: a demo recorded on one plays on the
others.

## Installing

FTL: Rewind installs into its **own folder**, from a fresh copy of the game. It never changes your FTL installation,
your saves or profile, or a Hyperspace or Multiverse setup: those keep working beside it. You need FTL from Steam, GOG
or Epic.

### With the installer

1. Download the latest release (`FTL-Rewind-<version>-<build>.zip` from
   [Releases](https://github.com/strcat32/FTL-Rewind/releases)) and unpack it.
2. Run `install.cmd` from the unpacked `FTLRewind` folder.

The installer finds FTL, shows what it found (its version, and whether that installation is modded), sets up FTL:
Rewind in its own folder for that version, and asks before adding a desktop shortcut and a Start menu entry.
[INSTALL.md](installer/INSTALL.md) says more, with its options.

On the first start you can import your progress (unlocked ships, achievements, scores, a run in progress) from FTL,
or start fresh. Importing only reads those files. You can also export your progress back to FTL (EXPORT in
PROFILES).

### Building it yourself

You need Windows 10 or 11 with WSL and Docker. The build runs in a Docker container (`hs-devcontainer`, FTL:
Hyperspace's: clang for 32-bit Windows with MinGW's libraries, CMake, vcpkg, Lua).

1. Once: install WSL with Ubuntu 24.04 (`wsl --install -d Ubuntu-24.04`), and Docker in it (`sudo apt install
   docker.io` in Ubuntu, or Docker Desktop with its WSL integration).
2. In a command prompt:

   ```
   git clone https://github.com/strcat32/FTL-Rewind.git
   cd FTL-Rewind
   build -Version all
   powershell -ExecutionPolicy Bypass -File tools\package-release.ps1
   dist\FTLRewind\install.cmd
   ```

- `build -Version all` builds FTL: Rewind for each FTL it runs on: 1.6.9 into `build\`, 1.6.14 and 1.6.22 into
  `build\1.6.14\` and `build\1.6.22\` (`build` alone builds 1.6.9's). The first build downloads the container, which
  takes a while; later ones take about a minute each.
- `tools\package-release.ps1` packs the build into `dist\FTLRewind\` (and a zip beside it), as a release is packed.
- `dist\FTLRewind\install.cmd` is the installer with your build in it.

### By hand

1. Copy your FTL folder (with `FTLGame.exe`) to a new folder, for example `C:\Games\FTL-Rewind`. Work only in the
   copy.
2. Steam's FTL 1.6.14 and 1.6.22 run as they are: skip to step 3. Any other version: bring the copy to FTL 1.6.9 with
   the patch for your version from [FTL-Version-Rollback](https://github.com/FTL-Hyperspace/FTL-Version-Rollback).
   The package's `rewind\bps-patch.exe` applies it: `bps-patch.exe FTLGame.exe <the patch>.bps`, which checks the
   patch and the result before it replaces the file.
3. Copy the loader, `dbghelp.dll` (it loads `FTLRewind.dll` into the game), into the copy, and `FTLRewind.dll` and
   `rewind_memory.txt` for your FTL:

   | | From a release (its `rewind` folder) | From your build |
   |---|---|---|
   | The loader | `rewind\` | `build\` |
   | FTL 1.6.9 | `rewind\` | `build\` |
   | FTL 1.6.14 | `rewind\1.6.14\` | `build\1.6.14\` |
   | FTL 1.6.22 | `rewind\1.6.22\` | `build\1.6.22\` |

4. Start `FTLGame.exe` in the copy.

### Uninstalling

Delete the FTL: Rewind folder and its shortcuts. Your demos and profiles stay in `Documents\My Games\FTL-Rewind` until
you delete that folder too.

## More

- [Using FTL: Rewind](docs/usage.md): recording, the demo browser, watching, REWIND, notes (F11), profiles
- [Changelog](CHANGELOG.md)
- [Installing, in detail](installer/INSTALL.md)
- [The demo file format](docs/demo-format.md)

## License

[GPL-3.0-or-later](LICENSE). FTL: Rewind is built on [FTL: Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace)'s
hook runtime and its description of FTL's executable (`base/`); [COPYRIGHT.md](COPYRIGHT.md) lists the code it
includes and their licenses. FTL itself is © Subset Games and not part of this project; you need your own copy of the
game.
