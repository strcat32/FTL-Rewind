# Changelog

## 0.73 (2026-12-25)

### Enhancements and new features

- **Outcomes window** while watching (**?** or E): what every choice of an event would have brought.
- **Hit probabilities window** while watching (**%** or L): the expected and the real hit rate of a fight, yours and
  the enemy's, and how lucky that was. Drag both windows where you want them.
- **More in run reports:** highlights, hits and damage by weapon, an event book, where the time went, hands on the keys,
  and the map ceiling of each sector.
- **Play again:** right-click a demo for a new run with its ship, difficulty and seed.
- **Faster jumps in demos:** the first jump into a long fight takes 10 to 20% less time, the next ones in that fight are
  nearly instant. While you pause, the demo gets the next stretch ready.
- **Speed keys while watching:** they work on demos too. The new **=** button goes back to the recorded speed.
- **FTL's own options while watching:** Escape, then FTL OPTIONS. Volumes, full screen, keys and more.
- **One tick back:** "," while paused, beside "." for one tick on.
- **Smooth mouse pointer** during a jump and at high speeds.
- **UPLOAD** in the demo browser opens the upload page, with the demo marked in its folder.
- **New demos** hold a save every minute instead of every two, for shorter jumps. Their files are 5 to 9% larger.

### Bugfixes

- Dismissed crew counted as lost. It has a number of its own now.
- The number of jumps was one too high for each new sector.
- A fight left by a jump to the next sector stood in the log twice.
- A held speed key could stay on when a window opened.
- The music stuttered while watching with the skip options on, most of all at high speeds.
- The countdown to the enemy's jump could lie under the speed display.
- Linux: demos and profiles could not be deleted with the game on another drive than the home folder.

## 0.721 (2026-12-19)

### Enhancements and new features

- **Run reports look like the run's page on the site:** each box has its own "Compare with" switch.
- **The game's own yardsticks** are in every report: mean shortest route, mean best route and mean ceiling for each
  kind of sector. They replace the community numbers.
- **Compare with your own runs:** counted from your demos when the report is made. Choose every profile or one, and
  how far back.

## 0.72 (2026-12-18)

### Enhancements and new features

- **Run reports:** REPORT in the demo browser writes a run as one HTML file: its numbers, sectors, systems, fights,
  stores and log, with the demo inside the file if you choose.
- **Compare a run:** the report sets the run beside community numbers or beside your own, made from your demos.
  Sectors are compared with the same kind of sector, in rewards. The numbers are CSV files you can change.
- **Demo browser:** COLUMNS shows, hides and orders the columns, with a new RULES column. Right-click a demo for its
  report, its folder, to move it to another profile or to delete it.
- **Watch at the speed it was played:** an option for demos of 0.72 and later. The log says which speed key was used
  and how fast it was.
- **The run's time is real time:** Alt+Tab, a sleeping computer and the time between Save + Quit and Continue
  count. The timer stops where the run is lost.
- **The player's bar** shows the demo's whole length, idle stretches in grey.
- **Impact bars:** one to the shields, one to the hull.

### Bugfixes

- A quest beacon's event or store could change at a checkpoint.
- A checkpoint could change the power of damaged systems, asteroids and dying crew.
- Renamed crew counted as dismissed and gained.
- "Scrap spent" counted store purchases only.
- A long note was cut off while watching.

Demos and fragments of 0.6 and later play in 0.72 as they were recorded.

## 0.71 (2026-12-12)

### Hotfix

- Out of step after FTL's event text size was changed with its hotkeys.
- A demo checked or watched a second time in the same game could go out of step.
- A demo could fail to verify where a checkpoint fell while an item waited over capacity.
- After Escape on the New Game warning, DEMOS and PROFILES were gone from the main menu.
- DEMOS and PROFILES weren't drawn behind FTL's options or its New Game warning.

### Enhancements and new features

- **Speed keys:** eight of them on a new SPEED tab in Options > Controls, each HOLD or TOGGLE with its own speed,
  1.25x to 32x. The demo's log says where a speed went on and off.
- **Your keys stay yours:** a control of FTL: Rewind's whose key FTL uses while playing is left without a key. The
  REWIND page has headings for watching, playing and the main menu.
- **Out of step notice:** an option switches it off. A demo watched under other rules (WATCH ANYWAY) writes no
  report and its seeks don't start over.
- **VERIFY ANYWAY** checks a demo of other rules for its report. It is never "verified".
- **Oxygen numbers** show without full sensors, in every room.
- **Profiles:** SWITCH to a profile whose game file is missing asks first.
- **Run details:** an item waiting over capacity counts once.

Demos and fragments of 0.6 and later play in 0.71 as they were recorded.

## 0.70 (2026-12-11)

### Enhancements and new features

- **Mods:** the new MODS tab in PROFILES plays `.ftl` and `.zip` mods. Switch them on, click APPLY. Your `ftl.dat` is
  never changed. Mods are applied as ftlman applies them. APPLY can make a new profile for the mods.
- **Game files:** the new GAME FILES tab plays any other complete `ftl.dat`. A profile can have its own.
- **Demos and mods:** a demo says which game file and mods it was recorded with, and WATCH offers to load or make
  the game file it needs.
- **Speed keys while playing:** Up and Down run the game at 2x to 32x, Backspace switches the speed on and off, Tab
  holds it. Demos stay exact.
- **Your keys:** a REWIND page in FTL's Options > Controls for all of FTL: Rewind's keys.
- **Crash-safe recording:** after a crash, Continue goes on in the same demo.
- **One installer** per system, for Steam's, GOG's and Epic's FTL.
- **DETAILS** in the demo browser: the run's summary, sectors, ship and everything that came and went.
- **Demo browser:** an optional File column; drag the line between two headings to resize a column; scroll bars
  can be dragged.
- **Fragments and clips** carry their part of the time line and the log: markers, the log panel and skips work in
  them.
- **Skips** never pass a decision unseen, and a jump picked on the star map counts as one.
- **Notes** also show when you seek into their time.
- **Out of step:** the notice has CLOSE and says when the next checkpoint comes.
- **Hindsight export** of a demo that doesn't verify, on request (FORCE EXPORT).
- **Options and hotkeys changed during a run** play back as they were; watching never changes yours.
- **Faster seeks.**

### Bugfixes

- Out of step with FTL's "Dynamic Backgrounds" switched off.
- Out of step at a beam shot after a run was continued in a newly started game.
- Out of step where Shift or Ctrl and another key were pressed at the same moment (a key macro).
- At frame rates other than 60, animations ran at the wrong speed and the hover sound stacked.
- A crash after an event while another program (a run tracker) read the save file.
- A demo could switch the watcher's game between fullscreen and windowed.
- A demo recorded with no language set played in the watcher's language.
- The shot flight bar jumped where a shot entered the other ship's space.

Demos and fragments of 0.6 and later play in 0.70 as they were recorded.

## 0.69 (2026-12-04)

### Enhancements and new features

- **GOG and Epic Games Store** versions of FTL are supported, with one installer per store.
- **Your own FTL profile** is used by default (backed up first); FTL: Rewind's profiles are optional.
- **Export to FTL Hindsight:** HINDSIGHT in the demo browser adds a demo's run to Hindsight's database.
- **Modded game data:** any `ftl.dat` that has all of FTL's files works.
- **Escape menu while watching,** with OPTIONS you can change on the spot.
- **Skips and fast forward:** skip idle stretches, events, stores, pauses and jumps, or fast-forward through them at
  up to 16x.
- **Step size** for Left/Right, from 1 frame to 5 seconds; hold the key to keep stepping.
- **Auxiliary info:** weapon timing bars and each room's oxygen while watching.
- **Full sensors** also show the enemy's FTL countdown, missiles and drone parts.
- **Full Info maps:** every beacon connection, and each sector's type on the sector map.
- **Paused playback** is clearly marked; the map and ship screens open while paused.
- **Clips and fragments** have their own tabs in the demo browser.
- **VERIFY** lists every place a demo goes out of step.
- **Cheat Engine's speedhack** is fine: demos stay exact.
- OPTIONS is split into sections, with DEFAULTS; the run timer is under View.
- Left/Right step; Ctrl+Left/Right jump by beacon.

### Bugfixes

- Out of step where a run unlocks a ship.
- Full sensors now show enemy crew tooltips.

Demos and fragments of 0.6 and later play in 0.69 as they were recorded.

## 0.68 (2026-11-28)

### Enhancements and new features

- **A clip or fragment has a player, a title and a comment.** KEEP THE CLIP and KEEP THE FRAGMENT ask for the
  player's name (a clip's filled in with its demo's player, a fragment's with yours), a title (what NAME was) and a
  comment, as a run's demo has its player and comment. DEMOS shows a fragment's or clip's TITLE and PLAYER.

### Bugfixes

- **The menu while watching always shows.** Opened while the demo had its star map or another screen open, it was
  open but hidden behind it; those screens now make way for it until you play on. While the ship jumps away, the
  menu button and SHIP do nothing until it has arrived.

Demos and fragments of 0.6 and later play in 0.68 as they were recorded.

## 0.67 (2026-11-27)

### Enhancements and new features

- **-1S:** while watching, -1S beside +1S goes one second back (as Ctrl+Left does).
- **A faster start.** FTL's pictures load the first time the game shows them instead of all at the start, so the
  game is up sooner and holds less.

### Bugfixes

- **KEEP THE CLIP no longer comes back.** After a clip was kept (or discarded, or BACK), the pointer over the game
  and then Escape opened the clip's dialog again, and KEEP there kept the clip a second time.

Demos and fragments of 0.6 and later play in 0.67 as they were recorded.

## 0.65 (2026-11-26)

### Enhancements and new features

- **Clips and fragments name their demo exactly.** Besides the demo's file name, which can change after the clip
  (a demo is renamed when its player is named), they keep the demo's own start and seed, so ftlrewind.link can link
  a clip or fragment with its full demo.

Demos and fragments of 0.6 and later play in 0.65 as they were recorded.

## 0.64 (2026-11-26)

Clips of the demos you watch.

### Enhancements and new features

- **CLIP:** while watching, CLIP above the controls (or C) marks where a clip begins: it turns red and shows the
  clip's length, and the time line marks the clip. CLIP again marks its end, pauses the demo and asks for the clip's
  name and a comment. KEEP keeps that stretch of the demo as a fragment under FRAGMENTS in the demo browser, watched
  from where the clip begins; DISCARD drops it, and BACK goes on with it.

Demos and fragments of 0.6 and later play in 0.64 as they were recorded.

## 0.63 (2026-11-26)

### Enhancements and new features

- **A fragment begins where you took over.** Watched, a fragment kept from REWIND starts at the moment you clicked
  REWIND; the demo's play before it, from the checkpoint the fragment's save is, runs unseen. This holds for
  fragments kept with earlier versions too.
- **F11 writes notes in REWIND's play.** They go into the fragment you keep, and show when it is watched.

### Bugfixes

- A fire, a hull breach or another of the run's sounds that played as you left a demo or a fragment went on playing
  in the main menu. Leaving now stops them.

Demos and fragments of 0.6 and later play in 0.63 as they were recorded.

## 0.62 (2026-11-24)

A demo's saves are checked whole before FTL loads them.

### Enhancements and new features

- **Every save of a demo is read by FTL: Rewind first,** all of it: each count within what a ship or a sector can
  hold, each text within the file, each ship, weapon, drone and augment one the game has, each room and square one
  of a ship in the save, the rooms and doors as the ship's layout has them, and the file to its exact end. Only then
  is it written for FTL, whose own loader checks nothing. A demo with a save that fails can't be watched or verified
  (VERIFY: not checked, exit code 2). 0.61 looked at a save's first numbers only: a save cut off or changed further
  in still reached FTL and could crash it.
- While a run is recorded, each save the game writes goes through the same check, and the log says so if one ever
  fails (`SAVE CHECK`): such a demo couldn't be watched, and a report of it helps.

## 0.61 (2026-11-23)

The fixes of a security review: what a crafted demo could do to the game, and what a crafted demo could get past
VERIFY.

### Enhancements and new features

- **A demo is read within limits:** a file of 16 MB, a chunk of 4 MB, a summary of 256 KB, a save of 1 MB at most,
  and what a compressed chunk says it unpacks to is checked before any memory is taken for it. A real demo of hours
  is a few MB.
- **A demo's saves are looked at before FTL loads them:** each must begin as a save of FTL 1.6 does (its format, the
  run's settings, the ship). FTL reads the rest of a save unchecked, as it reads its own: watch demos from people
  you would take a save file from.
- **A demo's input is its run's only:** nothing of it reaches FTL's main menu (a crafted demo could press Quit or
  open the options there), and its keys, clicks and options must be ones the game has.
- **VERIFY** fails a demo whose HEAD or META comes twice or gives a value twice (a reader could show one and check
  the other), whose checkpoints aren't where the recorder takes them (no fight, box, pause or jump) or load an
  earlier save again, whose first save holds more than a new run's ship, or whose input runs far beyond its length.
  A game that closes while it checks a demo ends as not verified, with exit code 1.
- **The run saved for Continue** is known by the profile's own list (`rewind_waiting.txt` in its folder), not by a
  mark inside the demo: a stranger's demo carrying the mark is a demo to watch, never gone on with or finished.
- The log, and with it a report of a demo out of step, writes your folders as `<rewind>`, `<game>` and `<home>` and
  a tournament code without its personal part; `report.txt` and usage.md list what a report holds.
- Steam's FTL 1.6.14 and 1.6.22 are known by their file's checksum too: a changed `FTLGame.exe` is refused.
- The demo browser keeps no cache file in the `external` folder, and believes none it finds there.

### Bugfixes

- A crafted demo in the demos folder ended the game as the demo browser opened, and at New Game and Continue: a
  chunk declaring gigabytes, or a small one unpacking to millions of empty values.
- A demo could carry a profile file that FTL then loaded, which hung or ended the game. Nothing reads it now.
- Demos with a save cut to nothing, of another format or of random bytes, a save's size of a gigabyte, the hangar's
  events in the middle of a run, or millions of markers or log lines ended or hung the game. They are refused.
- A demo whose start date no calendar has ended the game where its run was gone on with.
- Linux: files in a demo folder are read and written as files only, never through symbolic links; a demo checked
  from the command line gets a folder of its own that nobody else can prepare.
- `profiles.ini` can't name a folder outside FTL: Rewind's own: such an entry is left out, and the file as it was is
  kept as `profiles.ini.rejected`.
- The installers: folders with `!`, `&`, `%`, `^` or parentheses (Windows), and with `%`, `$`, backticks or
  backslashes or given as a relative path (Linux).
- Profile names `CONIN$`, `CONOUT$`, `COM0` and `LPT0`; a profile whose folder can't be made no longer stops the game
  from starting; DELETE PROFILE says when the Recycle Bin is switched off or too small for it.

## 0.6 (2026-11-23)

The first public release: demos of 0.6 and later, demo files named for the ship's type, a red notice and a report
when a watched demo goes out of step, and the fixes of a review before the release.

### Enhancements and new features

- **Out of step, on screen:** if a demo you watch ever goes out of step with its run, a red OUT OF STEP notice says
  so until the demo's next checkpoint puts it right, and REWIND waits until then. A report for the developers (the
  demo, the log and where it happened) goes into the `reports` folder: REPORT in the notice opens it, and
  docs/usage.md says where to send it.
- **The demo's language:** a demo plays in the language it was recorded in, so its clicks land where they did. Your
  own language comes back when you stop watching.
- **DELETE PROFILE asks first,** with NO as Enter's answer, and says so where there is no Recycle Bin to take it.
- **Demos of 0.6 and later only:** demos of the test versions before it can't be watched or verified.
- **Demo files are named for the ship's type,** not the name it was given: `2026-11-10_21-04-33_Kestrel-A_Ace.dem`.
- **Vanilla data only:** the installers refuse an `ftl.dat` a mod manager has patched, and say how to get FTL's own
  back. A demo records whether its data was vanilla, and plays only where the data is the same.
- **A run continued after an update of FTL: Rewind** goes on in a demo of its own, which keeps the run's code; the
  browser shows the earlier demo as "Went on".
- **An FTL that FTL: Rewind doesn't know** is refused with a message, on Windows and on Linux.
- **The installers** also copy CHANGELOG.md and docs/usage.md, and say what uninstalling leaves behind.
- **IMPORT** no longer copies FTL's settings.ini into the profile: the game's settings are every profile's.

### Bugfixes

- A damaged or crafted demo could crash the game as the demo browser opened. Demos are checked as they are read.
- Quitting after a seek could crash the game on Windows.
- From sector 4 on, a sector's preview while watching could show the wrong beacon map. A run's sector maps no longer
  depend on where its checkpoints came.
- AltGr in text fields (Polish "ą", the "@" of Czech keyboards) acted as Ctrl.
- VERIFY now checks where the run's time starts and how the run began, and fails a demo whose state hashes it couldn't
  check. A no-pause code's run that paused is no longer "not verified": ftlrewind.link decides what it counts for.
- profiles.ini is replaced in one step: a failed write could hide every profile.
- While a demo was being prepared, the arrow keys jumped to its end, and an out-of-step there ended it at its end.
- Quick seeks anywhere could stop working a few seconds into some demos: when drawing the game took a little more
  memory than the prepared pass had, the pass's keyframes were thrown away.
- A sector preview or the watch menu could stay stuck after a seek through a checkpoint.
- A run saved while a crew clone was pending failed VERIFY.
- Long comments made the demo browser stutter.
- The STOP WATCHING question came back after a seek; Ctrl could stay held after Alt+Tab while watching.
- A failed RETURN after REWIND left the next demo without its input.
- A friend's partial demo copied into your demos folder was taken for your own run.
- A demo recovered after a crash could replace a finished demo of the same name.
- Linux: seeks are silent, and the notices show Linux paths.
- FTL 1.6.9: a second game from the same folder is refused, as with the other versions.
- Profile names such as "Aux. Team" or "con.1" stopped FTL: Rewind from starting.
- The FROM list scrolls when there are more profiles than fit; long profile and mod names fit their boxes.

## 0.59 (2026-11-22)

Any sector's beacons while watching, the ship's screens and a short menu while watching, and REWIND under the scrap
count.

### Enhancements and new features

- **Any sector's beacons while watching:** on the sector map, click any sector, one the run never entered too, to see
  its beacon map as the run would have found it on entering it from where it is. BACK TO SECTOR goes back to the
  demo's own sector, and playing on puts everything back.
- **SHIP while watching:** opens the ship's screens to look at, even where the run had SHIP switched off.
- **The menu button while watching** shows the run's seed and difficulty with two buttons only: CONTINUE WATCHING and
  MAIN MENU.
- **REWIND sits under the scrap count**, as tall as the fuel, missiles and drone parts boxes beside it. At the top,
  the flagship's window covered it.

## 0.58 (2026-11-20)

Hull and kills in the run's summary, the demo's clicks shown while watching, quick seeks by default, and VERIFY
right after a run fixed.

### Enhancements and new features

- **Hull and kills in the run's summary:** each sector's hull lost and hull repaired, and how many enemy ships were
  beaten by destroying their hull or by killing their crew (whichever came first; the flagship isn't counted).
  ftlrewind.link charts them. VERIFY checks them for demos that have them.
- **Clicks while watching:** where the demo's player clicks, a ring springs out and fades (blue for the left button,
  orange for the right). "Clicks" in OPTIONS switches them off.
- **Quick seeks are on by default:** a demo runs through once as it opens, and then every seek is quick. Switch it
  off in OPTIONS.

### Bugfixes

- **VERIFY right after a run said NOT VERIFIED** when that run had its reactor at full: the replay ignored the
  verified run's reactor upgrades. Seeks and quick seeks after watching such a run could go out of step the same way.
- **Achievement flags no longer carry over** from an earlier run into a continued run or a replay.
- **PREPARING THE TIME LINE:** its box is wide enough for its text and title. Rewind's other windows grow with their
  text the same way.

## 0.57.1 (2026-11-15)

A fix: a run started paused after its first message.

### Bugfixes

- **A run no longer starts paused** after its first message when the game had been started behind another window.
  With a no-pause cycle code's pause key disabled, such a run couldn't go on; the disabled key now still takes away
  a pause the game made itself (the window losing its focus, say).

## 0.57 (2026-11-15)

RUN CODE in the hangar, a PASTE button, and a simpler window to start a code's run.

### Enhancements and new features

- **RUN CODE** is the hangar's button for ftlrewind.link's codes (it was CYCLE CODE): a code may be a cycle's or the
  weekly tournament's. Its window has a **PASTE** button, which puts the copied code in place of what the field holds.
- **A code's run in one window:** "Tournament run:" or "Cycle run:", then the difficulty, the ship and the seed in
  bold. START RUN sets the hangar up as the code says and starts the run; CANCEL leaves the hangar as it was. A
  no-pause cycle code adds a checkbox that disables the pause key for the run.

## 0.56 (2026-11-14)

Tournament codes for ftlrewind.link's weekly tournament, a question before START, text fields that work as in an editor.

### Enhancements and new features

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

### Enhancements and new features

- **VERIFY:** checks that a demo is a real, unedited run. It replays the demo unseen from its start and compares
  every state hash, save and end value. Use VERIFY in the demo browser, or `FTLGame.exe -verify <demo>` from the
  command line (see "Verifying a demo" in the usage guide).
- **The run's log says what a thing is:** a weapon, a drone, an augment, a crew member, a system.
- **The crew in the log:** a crew member who dies is "died", one back from the clone bay "cloned", one sent away
  "dismissed", one an event took "lost". Boarders beamed to the enemy's ship are no longer "lost" and "gained".

### Bugfixes

- **OUT OF STEP after a seek:** a seek back or far on that left while the ship's upgrade screen was open went out of
  step right after it landed, from every save it tried. The seek closes the ship's screens first.
- **Out of step, recovered:** when a playback does go out of step, the player goes there again by itself from the
  demo's save before. If that doesn't help, it plays on with a line in the log panel, and is back in step at the
  demo's next checkpoint. No more OUT OF STEP notice.
- **REWIND, the ship lost:** the question after your play is over no longer offers PLAY ON.

## 0.54 (2026-11-10)

Watching fixes, hazards on the star map, a FROM list in the demo browser.

### Enhancements and new features

- **Hazards on the star map:** with FULL INFO, each beacon's sun, ion storm, asteroids, pulsar or anti-ship
  batteries is named under it.
- **FROM** in the demo browser is a list that drops down: ALL, EXTERNAL, this profile, then the other profiles.
- **The DIVES column** is gone from the demo browser (the time line still marks dives).
- **The end of a run:** SAVE is marked yellow (Enter). SKIP asks first: the demo is kept, without your name and a
  comment. DELETE for a given-up run asks first too. The name you gave last is filled in, also in a new profile.
- **Demo file names** say when the run began, the ship and the player: `2026-11-10_21-04-33_The-Kestrel_Ace.dem`
  (`unnamed` until a name is given). A fragment's say `fragment` and its name in place of the player's.

### Bugfixes

- **OUT OF STEP at once:** a demo could go out of step in its first seconds when the mouse, as WATCH was clicked,
  stood where the recorded game's didn't: the demo's first click then went to the wrong place. Watching now starts
  with the recorded mouse.
- **A selection box after looking around:** pausing while the demo held a mouse button down left that button held for
  the look, so the mouse dragged a selection box. The look lets it go first.
- **OUT OF STEP's choices:** PLAY ON watches on; STOP WATCHING leaves the demo (STOP HERE stayed in it with nothing
  to do). The notice says what being out of step means.
- **NEXT SECTOR** at a sector's exit beacon is no longer covered by PLAYER'S VIEW, FULL INFO and SECTOR MAP.
- **Dives:** following the flagship in the last sector, a jump to the rebels' beacon it holds, is no longer a dive.

## 0.53 (2026-11-09)

Hyperspace's ship unlocks can be imported.

### Enhancements and new features

- **Import from Hyperspace:** FTL: Hyperspace's progress can be imported now, its ship unlocks only (layouts A and C,
  and the ships' achievements that unlock layout B). A warning says why first: runs under Hyperspace and vanilla FTL
  aren't comparable.
- **Notices:** the choice Enter takes (SWITCH after an import, for one) is on the right and marked yellow.

## 0.52 (2026-11-08)

Simpler: one DLL, a short installer, Steam's FTL only.

### Enhancements and new features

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

### Enhancements and new features

- **Linux:** FTL: Rewind runs on Steam's Linux FTL (1.6.13), with a bundle of its own
  (`FTL-Rewind-<version>-<build>-linux.tar.gz`) and an installer, `install.sh`, that works as the Windows one does:
  it copies the game into a folder of its own and leaves your FTL as it is. It plays exactly as on Windows: a demo
  recorded on Linux plays on Windows and the other way round, and ftlrewind.link takes demos from both. Profiles and
  demos are in `~/.local/share/FTL-Rewind`. GOG's and Humble's Linux FTL (1.6.12) aren't supported. Tested under
  WSL (Ubuntu 24.04); not yet on a Linux PC or a Steam Deck.
- **The Windows bundle** is now called `FTL-Rewind-<version>-<build>-windows.zip`. It holds the same files as before.

### Bugfixes

- **Leaving a demo in an idle stretch:** STOP WATCHING while the demo stood still in an idle stretch (the recorded game
  left paused for ten seconds or more, or running for a minute without input) never got back to the main menu. The
  same happened to a seek back from such a stretch when no keyframe could take it there (`keyframes off` in
  rewind.cfg).
- **Seeking over a Continue:** in the demo of a run that was saved and continued, a seek or REWIND back to before the
  Continue left the main menu's memory as it was later, and it could be freed twice. Linux crashed when you left the
  demo; Windows mostly didn't notice.

## 0.5 (2026-11-04)

The first release.

### Enhancements and new features

- **Demos from elsewhere:** a folder of its own, `Documents\My Games\FTL-Rewind\external`, for demos you download or
  get from a friend. It belongs to no profile, and subfolders work too.
- **FROM in the demo browser:** shows your profile's demos, another profile's, the external folder's, or all of them.
  When the list mixes them, a PROFILE column says where each demo is from.
- **Dive stats:** every demo's summary counts its dives (jumps into beacons the rebels held): how many, how each
  ended (won, fled or lost), the most in a row, and the dives in each sector. The demo browser's DIVES column shows
  them and adds them up over the demos listed; the time line marks each dive in red.
- **A usage guide:** [docs/usage.md](docs/usage.md), with the keys for recording and watching (F11 writes a note into
  the demo as you play).
- **Demos keep playing after an update:** a newer FTL: Rewind watches the demos of older versions, so updating
  doesn't leave your demos behind. A demo of a newer version than yours is listed as one you can't watch yet.

### Bugfixes

- **Sound after a seek:** looped sounds (fires, repairs, fistfights, healing, an air leak, a nebula, a distress
  beacon) could stay silent after a seek, or one from the moment you left could keep playing. Seeking from a fight
  back to before it could keep the fight's music playing until the next fight came and went.
