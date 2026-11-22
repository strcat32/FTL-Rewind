# Changelog

## 0.59 (2026-11-22)

Any sector's beacons while watching, the ship's screens and a short menu while watching, and REWIND under the scrap
count.

### New

- **Any sector's beacons while watching:** on the sector map, click any sector, one the run never entered too, to see
  its beacon map as the run would have found it on entering it from where it is. BACK TO SECTOR goes back to the
  demo's own sector, and playing on puts everything back.
- **SHIP while watching:** opens the ship's screens to look at, even where the run had SHIP switched off.

### Changed

- **The menu button while watching** shows the run's seed and difficulty with two buttons only: CONTINUE WATCHING and
  MAIN MENU.
- **REWIND sits under the scrap count**, as tall as the fuel, missiles and drone parts boxes beside it. At the top,
  the flagship's window covered it.

## 0.58 (2026-11-20)

Hull and kills in the run's summary, the demo's clicks shown while watching, quick seeks by default, and VERIFY
right after a run fixed.

### New

- **Hull and kills in the run's summary:** each sector's hull lost and hull repaired, and how many enemy ships were
  beaten by destroying their hull or by killing their crew (whichever came first; the flagship isn't counted).
  ftlrewind.link charts them. VERIFY checks them for demos that have them.
- **Clicks while watching:** where the demo's player clicks, a ring springs out and fades (blue for the left button,
  orange for the right). "Clicks" in OPTIONS switches them off.

### Changed

- **Quick seeks are on by default:** a demo runs through once as it opens, and then every seek is quick. Switch it
  off in OPTIONS.

### Fixed

- **VERIFY right after a run said NOT VERIFIED** when that run had its reactor at full: the replay ignored the
  verified run's reactor upgrades. Seeks and quick seeks after watching such a run could go out of step the same way.
- **Achievement flags no longer carry over** from an earlier run into a continued run or a replay.
- **PREPARING THE TIME LINE:** its box is wide enough for its text and title. Rewind's other windows grow with their
  text the same way.

## 0.57.1 (2026-11-15)

A fix: a run started paused after its first message.

### Fixed

- **A run no longer starts paused** after its first message when the game had been started behind another window.
  With a no-pause cycle code's pause key disabled, such a run couldn't go on; the disabled key now still takes away
  a pause the game made itself (the window losing its focus, say).

## 0.57 (2026-11-15)

RUN CODE in the hangar, a PASTE button, and a simpler window to start a code's run.

### New

- **RUN CODE** is the hangar's button for ftlrewind.link's codes (it was CYCLE CODE): a code may be a cycle's or the
  weekly tournament's. Its window has a **PASTE** button, which puts the copied code in place of what the field holds.
- **A code's run in one window:** "Tournament run:" or "Cycle run:", then the difficulty, the ship and the seed in
  bold. START RUN sets the hangar up as the code says and starts the run; CANCEL leaves the hangar as it was. A
  no-pause cycle code adds a checkbox that disables the pause key for the run.

## 0.56 (2026-11-14)

Tournament codes for ftlrewind.link's weekly tournament, a question before START, text fields that work as in an editor.

### New

- **Tournament runs:** CYCLE CODE in the hangar takes the codes of ftlrewind.link's weekly tournament too (20
  characters, `XXXXX-XXXXX-XXXXX-XXXXX`). A tournament code is your own; its run's demo keeps it. FTL's Restart
  keeps the run the code's.
- **START asks first** when a code was entered and the ship, the difficulty, Advanced Edition or the seed was changed
  afterwards: that run would not be the code's and would count for nothing on the site.
- **Text fields work as in a text editor:** a key held down repeats; Ctrl+A selects all; Shift with the arrow keys,
  Home and End, a drag of the mouse and a double click select; Ctrl+C, Ctrl+X and Ctrl+V copy, cut and paste; Ctrl
  with the arrow keys, Backspace and Delete goes by words; a click places the caret. The hangar's seed box repeats
  held keys, pastes digits, copies the seed and replaces it after Ctrl+A.

## 0.55 (2026-11-11)

VERIFY checks a demo, a playback that goes out of step finds its way back, the run's log says what each thing is.

### New

- **VERIFY:** checks that a demo is a real, unedited run. It replays the demo unseen from its start and compares
  every state hash, save and end value. Use VERIFY in the demo browser, or `FTLGame.exe -verify <demo>` from the
  command line (see "Verifying a demo" in the usage guide).

### Fixed

- **OUT OF STEP after a seek:** a seek back or far on that left while the ship's upgrade screen was open went out of
  step right after it landed, from every save it tried. The seek closes the ship's screens first.
- **Out of step, recovered:** when a playback does go out of step, the player goes there again by itself from the
  demo's save before. If that doesn't help, it plays on with a line in the log panel, and is back in step at the
  demo's next checkpoint. No more OUT OF STEP notice.
- **REWIND, the ship lost:** the question after your play is over no longer offers PLAY ON.

### Changed

- **The run's log says what a thing is:** a weapon, a drone, an augment, a crew member, a system.
- **The crew in the log:** a crew member who dies is "died", one back from the clone bay "cloned", one sent away
  "dismissed", one an event took "lost". Boarders beamed to the enemy's ship are no longer "lost" and "gained".

## 0.54 (2026-11-10)

Watching fixes, hazards on the star map, a FROM list in the demo browser.

### Fixed

- **OUT OF STEP at once:** a demo could go out of step in its first seconds when the mouse, as WATCH was clicked,
  stood where the recorded game's didn't: the demo's first click then went to the wrong place. Watching now starts
  with the recorded mouse.
- **A selection box after looking around:** pausing while the demo held a mouse button down left that button held for
  the look, so the mouse dragged a selection box. The look lets it go first.
- **OUT OF STEP's choices:** PLAY ON watches on; STOP WATCHING leaves the demo (STOP HERE stayed in it with nothing
  to do). The notice says what being out of step means.
- **NEXT SECTOR** at a sector's exit beacon is no longer covered by PLAYER'S VIEW, FULL INFO and SECTOR MAP.
- **Dives:** following the flagship in the last sector, a jump to the rebels' beacon it holds, is no longer a dive.

### Changed

- **Hazards on the star map:** with FULL INFO, each beacon's sun, ion storm, asteroids, pulsar or anti-ship
  batteries is named under it.
- **FROM** in the demo browser is a list that drops down: ALL, EXTERNAL, this profile, then the other profiles.
- **The DIVES column** is gone from the demo browser (the time line still marks dives).
- **The end of a run:** SAVE is marked yellow (Enter). SKIP asks first: the demo is kept, without your name and a
  comment. DELETE for a given-up run asks first too. The name you gave last is filled in, also in a new profile.
- **Demo file names** say when the run began, the ship and the player: `2026-11-10_21-04-33_The-Kestrel_Ace.dem`
  (`unnamed` until a name is given). A fragment's say `fragment` and its name in place of the player's.

## 0.53 (2026-11-09)

Hyperspace's ship unlocks can be imported.

### Changed

- **Import from Hyperspace:** FTL: Hyperspace's progress can be imported now, its ship unlocks only (layouts A and C,
  and the ships' achievements that unlock layout B). A warning says why first: runs under Hyperspace and vanilla FTL
  aren't comparable.
- **Notices:** the choice Enter takes (SWITCH after an import, for one) is on the right and marked yellow.

## 0.52 (2026-11-08)

Simpler: one DLL, a short installer, Steam's FTL only.

### Changed

- **One file:** FTL: Rewind on Windows is now a single `dbghelp.dll` that runs on FTL 1.6.9, 1.6.14 and 1.6.22 alike
  (it tells them apart as it loads). There is no `FTLRewind.dll` and no `rewind_memory.txt` any more: the memory map
  is built in. Installing by hand is copying one file next to the game's.
- **Steam's FTL only:** 1.6.14, 1.6.22 (the beta), and 1.6.9 as Hyperspace's downgrade leaves it in your FTL folder.
  The installer no longer downgrades other versions, and the patch tool `bps-patch.exe` is gone. Linux: Steam's 1.6.13
  as before.
- **The installers** are a page each, with no questions: they find FTL in your Steam libraries, install into
  `FTLRewind` in your FTL folder, add a desktop shortcut (on Linux also a menu entry) and show the folder. Updating is
  running a newer installer; uninstalling is deleting the folder and the shortcut (`install.sh --uninstall` is gone).
- **INSTALL.md** says how to install by hand and how to build from source (`build`, `build -Platform linux`).

## 0.51 (2026-11-06)

FTL: Rewind on Linux.

### New

- **Linux:** FTL: Rewind runs on Steam's Linux FTL (1.6.13), with a bundle of its own
  (`FTL-Rewind-<version>-<build>-linux.tar.gz`) and an installer, `install.sh`, that works as the Windows one does:
  it copies the game into a folder of its own and leaves your FTL as it is. It plays exactly as on Windows: a demo
  recorded on Linux plays on Windows and the other way round, and ftlrewind.link takes demos from both. Profiles and
  demos are in `~/.local/share/FTL-Rewind`. GOG's and Humble's Linux FTL (1.6.12) aren't supported. Tested under
  WSL (Ubuntu 24.04); not yet on a Linux PC or a Steam Deck.

### Changed

- **The Windows bundle** is now called `FTL-Rewind-<version>-<build>-windows.zip`. It holds the same files as before.

### Fixed

- **Leaving a demo in an idle stretch:** STOP WATCHING while the demo stood still in an idle stretch (the recorded game
  left paused for ten seconds or more, or running for a minute without input) never got back to the main menu. The
  same happened to a seek back from such a stretch when no keyframe could take it there (`keyframes off` in
  rewind.cfg).
- **Seeking over a Continue:** in the demo of a run that was saved and continued, a seek or REWIND back to before the
  Continue left the main menu's memory as it was later, and it could be freed twice. Linux crashed when you left the
  demo; Windows mostly didn't notice.

## 0.5 (2026-11-04)

The first release.

### New

- **Demos from elsewhere:** a folder of its own, `Documents\My Games\FTL-Rewind\external`, for demos you download or
  get from a friend. It belongs to no profile, and subfolders work too.
- **FROM in the demo browser:** shows your profile's demos, another profile's, the external folder's, or all of them.
  When the list mixes them, a PROFILE column says where each demo is from.
- **Dive stats:** every demo's summary counts its dives (jumps into beacons the rebels held): how many, how each
  ended (won, fled or lost), the most in a row, and the dives in each sector. The demo browser's DIVES column shows
  them and adds them up over the demos listed; the time line marks each dive in red.
- **A usage guide:** [docs/usage.md](docs/usage.md), with the keys for recording and watching (F11 writes a note into
  the demo as you play).

### Changed

- **Demos keep playing after an update:** a newer FTL: Rewind watches the demos of older versions, so updating
  doesn't leave your demos behind. A demo of a newer version than yours is listed as one you can't watch yet.

### Fixed

- **Sound after a seek:** looped sounds (fires, repairs, fistfights, healing, an air leak, a nebula, a distress
  beacon) could stay silent after a seek, or one from the moment you left could keep playing. Seeking from a fight
  back to before it could keep the fight's music playing until the next fight came and went.
