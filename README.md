# FTL: Rewind

**FTL: Rewind** is a mod for *FTL: Faster Than Light* that records every run you play and lets you watch it again,
exactly as it happened. Pause anywhere in a replay and take over with **REWIND** to try a different choice: a "what
if", just for learning, which never counts toward your saves, scores, achievements or unlocks.

**The guide:** [ftlrewind.link/docs](https://ftlrewind.link/docs/), also here in [docs/usage.md](docs/usage.md).

- **Every run recorded:** automatically, in a small file of your inputs that the game replays exactly. A run you save
  and continue later stays one demo, after a crash too. F11 writes a note into the demo as you play, shown when it's
  watched.
- **Speed keys** while you play: up to eight keys, each with its own speed from 1.25x to 32x, held or switched on.
  The demo is the same at any speed.
- **A demo browser** (DEMOS in the main menu): date, ship, result, sector, seed, play time, whether the demo holds the
  whole run, your own comments and notes. FROM shows another profile's demos, demos from elsewhere, or all of them:
  put demos you download into the `external` folder (`Documents\My Games\FTL-Rewind\external`, on Linux
  `~/.local/share/FTL-Rewind/external`; subfolders too).
- **A precise player:** pause, speed up, step (from one frame to five seconds; hold Left/Right to keep stepping), jump
  between beacons and seek anywhere. See the enemy ship with full sensors (its crew, FTL countdown, missiles and drone
  parts) and the star map with full information (every beacon's store, ship, hazard and distress signal, every
  connection between beacons, each sector's type). Weapon timing bars and each room's oxygen, as an option. A paused
  playback is clearly marked; look into the ship's screens, the map and tooltips while paused. Skip stores, event
  boxes, pauses, jumps and idle stretches, or fast-forward through them at up to 16x. Escape opens a menu whose
  OPTIONS change on the spot. A log panel follows the run's choices, store visits, equipment, crew and upgrades, and,
  as an option, its keys and clicks.
- **REWIND:** the REWIND button under the scrap count (or Enter) takes over at that moment, and you play on from
  there as in a normal game. REWIND again (or Escape) brings you back to the replay where you took over, and can keep
  your play as a fragment with a name and a comment: a small demo of its own, under FRAGMENTS in the demo browser.
- **Clips:** CLIP above the player's controls (or C) marks where a clip begins, and again where it ends: that stretch
  of the demo is kept as a clip with a name and a comment, under CLIPS in the demo browser, watched from where it
  begins.
- **VERIFY** in the demo browser plays a demo through and checks that it is a real, unedited run, listing every place
  it goes out of step.
- **Export to FTL Hindsight:** HINDSIGHT in the demo browser adds a demo's run to
  [FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight)'s database, after a backup.
- **A run's report:** REPORT in the demo browser writes a demo's run as one HTML file: its numbers, sectors, systems,
  fights, stores and log on one page that opens in any web browser, without internet, and can be passed on. Other
  players' numbers beside the run's, and the demo itself in the file, as you choose.
- **A run timer** for speedruns, to the millisecond, the same while playing and while watching.
- **Cycle and tournament runs:** RUN CODE in the hangar takes a run's code from the demo server (ftlrewind.link),
  a cycle's or the weekly tournament's, and sets the run up as it says: the ship, the difficulty, Advanced Edition
  and the seed.
- **A summary of the run** in every demo, sector by sector: scrap gained and spent, jumps, fights, the hull, and dives
  (jumps into beacons the rebels hold, following the flagship aside): how many, how they ended, the most in a row.
  The time line marks them.
- **Profiles** (PROFILES): your FTL profile by default, as vanilla FTL plays it; profiles of FTL: Rewind's own beside
  it, with your progress imported from FTL and exported back.
- **Mods and game files** (PROFILES, the MODS and GAME FILES tabs): put `.ftl` or `.zip` mods into the `mods` folder,
  switch them on and APPLY; or play another complete `ftl.dat`. Your FTL's own file is never changed. A demo says
  which mods it was recorded with and plays where the rules are the same.
- **Your keys:** FTL: Rewind's keys have a REWIND page of their own in FTL's Options > Controls.

The game plays and looks as vanilla FTL does, vanilla bugs included; a few that would hang or crash a run, or carry
one run into the next, are fixed. FTL: Rewind runs on Steam's FTL (on Windows 1.6.14, 1.6.22 and 1.6.9, what
Hyperspace's downgrade leaves; on Linux 1.6.13), GOG's FTL (1.6.13) and the Epic Games Store's FTL (1.6.12). All of
them play alike: a demo recorded on one plays on the others.

## Installing

FTL: Rewind installs into its **own folder**, `FTLRewind` in your FTL folder, from a copy of the game. It never changes
your FTL installation or a Hyperspace or Multiverse setup: those keep working beside it.

1. Download the latest release from [Releases](https://github.com/strcat32/FTL-Rewind/releases) and unpack it.
2. Windows: run `install.cmd`. Linux: run `./install.sh` in a terminal.

It finds your FTL (Steam's, GOG's or the Epic Games Store's; with several, you choose), copies it, adds FTL: Rewind and
a desktop shortcut, and shows the folder. The first start plays your FTL profile (ships, achievements, scores, a run in
progress) where FTL keeps it, after a backup; a welcome lets you make a new profile of FTL: Rewind's instead.
[INSTALL.md](installer/INSTALL.md) says how to install by hand, how to build from source, and how to uninstall.

## How it is built

FTL: Rewind is one DLL that FTL loads by itself: FTLGame.exe imports `dbghelp.dll` and Windows looks for it in the
game's folder first, so FTL: Rewind is that `dbghelp.dll` (it passes FTL's few calls of the real one through). It
hooks FTL's functions with FTL: Hyperspace's hook runtime (`base/`), compiled once for each FTL version it runs on
(the versions lay FTL's structures out differently) and picks the copy for the game that started. On Linux it is
`FTLRewind.so`, which the launch script `FTLRewind` preloads.

## More

- **[Using FTL: Rewind](docs/usage.md):** the whole guide in one page.
- **Short pages,** one per topic: [installing](installer/INSTALL.md), [recording](docs/recording.md),
  [keys](docs/keys.md), [the demo browser](docs/demo-browser.md), [watching](docs/watching.md),
  [REWIND](docs/rewind.md), [profiles](docs/profiles.md), [game files](docs/gamefiles.md), [mods](docs/mods.md),
  [cycle and tournament runs](docs/runs.md), [sharing](docs/sharing.md), [reports](docs/reports.md),
  [verifying](docs/verifying.md),
  [FTL Hindsight](docs/hindsight.md), [run trackers](docs/trackers.md), [where things are](docs/files.md)
- [Changelog](CHANGELOG.md)
- [The demo file format](docs/demo-format.md)

## Special Thanks and Credits

Thanks for bug reports, ideas, enhancement proposals and testing to:

- **\_ralden**
- **Zeso Dzleasa**
- **th/thrrb**
- Every player who sent in a demo, a problem or an idea.

FTL: Rewind stands on [FTL: Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace): its hook runtime and its
description of FTL's executable are what lets FTL: Rewind reach into the game at all.

The run statistics in a demo, and those on [ftlrewind.link](https://ftlrewind.link), are heavily inspired by [FTL Stats
Tracker](https://github.com/ejms116/ftl-stats-tracker) by **ejms116** and [FTL
Hindsight](https://codeberg.org/jicka/FTL-Hindsight) by **jicka**. The export to FTL Hindsight adapts Hindsight's own
save reader and run tracker (AGPL-3.0; see [COPYRIGHT.md](COPYRIGHT.md)).

The weekly tournament's T-Score (tournament score) is adapted from **Crow Revell**'s
[FTL Tournament Rating Formula Explained](https://www.youtube.com/watch?v=9Dw9QkA6fWE).

The weapon timing bars while watching build on **Mike Hopley**'s earlier work.

The community numbers a run's report compares with are **MxSadie4**'s: 131 runs on Hard with every ship, from the
r/ftlgame thread [Sector data from 100+ Hard
wins](https://www.reddit.com/r/ftlgame/comments/111n928/sector_data_from_100_hard_wins_scrap_rewards_drop/) and its
[spreadsheet](https://docs.google.com/spreadsheets/d/1y40TrpSDvdHL5MQi2qZzJGhtNxPaAbOMcLbnlHaHoNY/edit?gid=0#gid=0).
The mean rewards a report counts a sector's scrap in are from **Mike Hopley**'s [FTL
rewards](https://mikehopley.github.io/ftl-scrap/) page, based on **Hexagon**'s findings in the game's code.

Mods are applied the way [ftlman](https://github.com/afishhh/ftlman) by **afishhh** applies them, in the mod format
of [Slipstream Mod Manager](https://github.com/Vhati/Slipstream-Mod-Manager) by **Vhati**: a game file built in
FTL: Rewind is the file ftlman writes for the same mods. FTL: Rewind's mod engine is written anew to give ftlman's
results; it holds no code of either.

## License

[GPL-3.0-or-later](LICENSE). FTL: Rewind is built on [FTL:
Hyperspace](https://github.com/FTL-Hyperspace/FTL-Hyperspace)'s hook runtime and its description of FTL's executable
(`base/`); [COPYRIGHT.md](COPYRIGHT.md) lists the code it includes and their licenses. FTL itself is © Subset Games and
not part of this project; you need your own copy of the game.
