# FTL: Rewind

**FTL: Rewind** is a mod for *FTL: Faster Than Light* that records every run you play and lets you watch it again,
exactly as it happened. Pause anywhere in a replay and take over with **REWIND** to try a different choice: a "what
if", just for learning, which never counts toward your saves, scores, achievements or unlocks.

- **Every run recorded:** automatically, in a small file of your inputs that the game replays exactly. A run you save
  and continue later stays one demo. F11 writes a note into the demo as you play, shown when it's watched.
- **A demo browser** (DEMOS in the main menu): date, ship, result, sector, seed, play time, whether the demo holds the
  whole run, your own comments and notes. FROM shows another profile's demos, demos from elsewhere, or all of them:
  put demos you download into the `external` folder (`Documents\My Games\FTL-Rewind\external`, on Linux
  `~/.local/share/FTL-Rewind/external`; subfolders too).
- **A precise player:** pause, speed up, step single ticks, jump between beacons and seek anywhere. See the enemy ship
  with full sensors and the star map with full information (every beacon's store, ship, hazard and distress signal,
  the whole sector map). Look into the ship's screens and tooltips while paused. Skip stores, event boxes, pauses and
  idle stretches. A log panel follows the run's choices, store visits, equipment, crew and upgrades, and, as an
  option, its keys and clicks.
- **REWIND:** the REWIND button under the scrap count (or Enter) takes over at that moment, and you play on from
  there as in a normal game. REWIND again (or Escape) brings you back to the replay where you took over, and can keep
  your play as a fragment with a name and a comment: a small demo of its own, under FRAGMENTS in the demo browser.
- **Clips:** CLIP above the player's controls (or C) marks where a clip begins, and again where it ends: that stretch
  of the demo is kept as a fragment with a name and a comment, watched from where it begins.
- **A run timer** for speedruns, to the millisecond, the same while playing and while watching.
- **Cycle and tournament runs:** RUN CODE in the hangar takes a run's code from the demo server (ftlrewind.link),
  a cycle's or the weekly tournament's, and sets the run up as it says: the ship, the difficulty, Advanced Edition
  and the seed.
- **A summary of the run** in every demo, sector by sector: scrap gained and spent, jumps, fights, the hull, and dives
  (jumps into beacons the rebels hold, following the flagship aside): how many, how they ended, the most in a row.
  The time line marks them.
- **Profiles** (PROFILES): import your progress from FTL, and export it back.

The game plays and looks as vanilla FTL does, vanilla bugs included; a few that would hang or crash a run, or carry
one run into the next, are fixed. FTL: Rewind runs on Steam's FTL: on Windows 1.6.14, 1.6.22 and 1.6.9 (what
Hyperspace's downgrade leaves), on Linux 1.6.13. All of them play alike: a demo recorded on one plays on the others.

## Installing

FTL: Rewind installs into its **own folder**, `FTLRewind` in your FTL folder, from a copy of the game. It never changes
your FTL installation, your saves or a Hyperspace or Multiverse setup: those keep working beside it.

1. Download the latest release from [Releases](https://github.com/strcat32/FTL-Rewind/releases) and unpack it.
2. Windows: run `install.cmd`. Linux: run `./install.sh` in a terminal.

It finds FTL, copies it, adds FTL: Rewind and a desktop shortcut, and shows the folder. On the first start you can
import your progress (ships, achievements, scores, a run in progress) from FTL, or start fresh; EXPORT in PROFILES
writes it out for FTL again. [INSTALL.md](installer/INSTALL.md) says how to install by hand, how to build from source, and how to
uninstall.

## How it is built

FTL: Rewind is one DLL that FTL loads by itself: FTLGame.exe imports `dbghelp.dll` and Windows looks for it in the
game's folder first, so FTL: Rewind is that `dbghelp.dll` (it passes FTL's few calls of the real one through). It
hooks FTL's functions with FTL: Hyperspace's hook runtime (`base/`), compiled once for each FTL version it runs on
(the versions lay FTL's structures out differently) and picks the copy for the game that started. On Linux it is
`FTLRewind.so`, which the launch script `FTLRewind` preloads.
## More

- [Using FTL: Rewind](docs/usage.md): recording, the demo browser, watching, REWIND, notes (F11), profiles
- [Changelog](CHANGELOG.md)
- [Installing, in detail](installer/INSTALL.md)
- [The demo file format](docs/demo-format.md)

## Credits

FTL: Rewind stands on [FTL: Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace): its hook runtime and its
description of FTL's executable are what lets FTL: Rewind reach into the game at all.

The run statistics in a demo, and those on [ftlrewind.link](https://ftlrewind.link), are heavily inspired by
[FTL Stats Tracker](https://github.com/ejms116/ftl-stats-tracker) by ejms116 and
[FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight) by jicka.

The weekly tournament's T-Score (tournament score) is adapted from Crow Revell's
[FTL Tournament Rating Formula Explained](https://www.youtube.com/watch?v=9Dw9QkA6fWE).

## License

[GPL-3.0-or-later](LICENSE). FTL: Rewind is built on [FTL: Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace)'s
hook runtime and its description of FTL's executable (`base/`); [COPYRIGHT.md](COPYRIGHT.md) lists the code it
includes and their licenses. FTL itself is © Subset Games and not part of this project; you need your own copy of the
game.
