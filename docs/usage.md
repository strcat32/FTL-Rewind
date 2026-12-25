# Using FTL: Rewind

FTL: Rewind plays like FTL. This page is the whole guide: everything it adds, in detail. Each topic also has a short
page with just the essentials:

| Short page | What's in it |
|---|---|
| [Installing](../installer/INSTALL.md) | With the installer, by hand, updating, uninstalling |
| [Recording](recording.md) | Every run is recorded as a demo; notes; the speed keys |
| [Keys](keys.md) | Every key of FTL: Rewind's, and how to change them |
| [The demo browser](demo-browser.md) | Your demos: the list, search, details, the buttons |
| [Watching a demo](watching.md) | The controls while watching; skips; clips |
| [REWIND](rewind.md) | Taking over a demo and playing on |
| [Profiles](profiles.md) | Several players or playthroughs, each with its own progress |
| [Game files](gamefiles.md) | Playing another `ftl.dat` |
| [Mods](mods.md) | Playing with mods |
| [Cycle and tournament runs](runs.md) | Runs by a code from ftlrewind.link |
| [Sharing demos](sharing.md) | Sending, uploading, watching someone else's |
| [A run's report](reports.md) | A demo's run as one HTML file, to open in a web browser or to pass on |
| [How the sector numbers are made](sector-numbers.md) | A sector's scrap in rewards, and what a run is compared with |
| [Verifying a demo](verifying.md) | Checking that a demo is a real run; the command line |
| [FTL Hindsight](hindsight.md) | A demo's run in FTL Hindsight's database |
| [Run trackers](trackers.md) | Programs that follow your run while you play |
| [Where things are](files.md) | The folders and files FTL: Rewind writes |

On this page: [Installing](#installing) · [Recording](#recording) · [Keys](#keys) ·
[The demo browser](#the-demo-browser) · [Watching a demo](#watching-a-demo) · [REWIND](#rewind) ·
[Profiles](#profiles) · [Game files](#game-files) · [Mods](#mods) ·
[Cycle and tournament runs](#cycle-and-tournament-runs) · [Sharing demos](#sharing-demos) ·
[A run's report](#a-runs-report) · [How the sector numbers are made](#how-the-sector-numbers-are-made) ·
[Verifying a demo](#verifying-a-demo) ·
[Exporting a run to FTL Hindsight](#exporting-a-run-to-ftl-hindsight) · [Run trackers](#run-trackers) ·
[Where things are](#where-things-are)

On Linux, FTL: Rewind's folder is `~/.local/share/FTL-Rewind/` (or under `$XDG_DATA_HOME`): read it for
`Documents\My Games\FTL-Rewind\` throughout, and `~/.local/share/FasterThanLight/` for FTL's own
`Documents\My Games\FasterThanLight\`.

## Installing

FTL: Rewind runs on these builds of FTL, and a demo recorded on one plays on all the others:

| Store | System | FTL version |
|---|---|---|
| Steam | Windows | 1.6.14, 1.6.22 (the beta), and 1.6.9 (what Hyperspace's downgrade leaves in your FTL folder) |
| Steam | Linux | 1.6.13 |
| GOG | Windows | 1.6.13 |
| Epic Games Store | Windows | 1.6.12 |

It installs into a folder of its own, `FTLRewind` inside your FTL folder, from a copy of the game. Your FTL
installation and a Hyperspace or Multiverse setup stay as they are.

### With the installer

1. Download the bundle from [Releases](https://github.com/strcat32/FTL-Rewind/releases) and unpack it:
   `FTL-Rewind-<version>-<build>-windows.zip`, or `FTL-Rewind-<version>-<build>-linux.tar.gz` for Linux.
2. **Windows:** in the unpacked `FTLRewind` folder, run `install.cmd`.
   **Linux:** run `./install.sh` there, in a terminal.

What the installer does:

- **It looks for FTL** in your Steam libraries, where GOG Galaxy or GOG's installer put it, and where the Epic Games
  Launcher put it, and says which FTL each one is ("Steam 1.6.14", "GOG 1.6.13"). One found: it asks whether to
  install for it. Several: you choose one (run it again for another). None, or with `C`: you type the folder. You
  can also give it the FTL folder, and it asks nothing:
  `install.cmd "D:\Steam\steamapps\common\FTL Faster Than Light"`.
- **It checks FTL's files.** `FTLGame.exe` (`FTL.amd64` on Linux) must be one of the builds above, as the store
  installs it: another one stops the installer. `ftl.dat` may be modded: when it isn't one FTL ships, the installer
  says so and takes it as it is. One with FTL: Hyperspace's data doesn't play in FTL: Rewind: where your mod manager
  kept FTL's own file beside it (`ftl.dat.vanilla`), the installer takes that instead.
- **It copies the game** into `FTLRewind`, adds FTL: Rewind and a desktop shortcut "FTL Rewind" (on Linux also an
  applications menu entry), and shows the folder. With FTL: Rewind installed for two FTLs, the shortcuts are named
  by store: "FTL Rewind (Steam)", "FTL Rewind (GOG)". If your FTL folder can't be written without an administrator,
  `FTLRewind` goes into your own `%LOCALAPPDATA%` instead.
- **On Windows, the first install takes FTL's settings along** (`settings.ini`: the screen, the sound and your key
  bindings).

**Updating:** run a newer version's installer; it keeps FTL: Rewind's settings as they are. Run it again too when
your FTL has changed to another version (an update by its store, Steam's beta): FTL: Rewind plays its own copy of the
game, and says so once at the main menu when the FTL it was copied from has changed.

**The first start** plays your FTL profile (ships, achievements, scores, a run in progress) where FTL keeps it,
after a backup; a welcome lets you make a new profile of FTL: Rewind's instead. See [Profiles](#profiles).

### By hand

**Windows:**

1. Make a folder, for example `FTLRewind` in your FTL folder.
2. Copy from your FTL folder into it: `FTLGame.exe`, `ftl.dat` (FTL's own or a mod manager's: it needs all of FTL's
   files; a mod's images and sounds are used), `bass.dll`, `bassmix.dll`, and the store's DLLs: Steam's
   `steam_api.dll` and `steam_wrapper.dll`, or GOG's `Galaxy.dll` and `galaxy_wrapper.dll` (Epic's FTL has none).
3. Copy FTL: Rewind's `dbghelp.dll` into it (from the bundle).
4. Start `FTLGame.exe` in that folder.

**Linux:**

1. Make a folder, for example `FTLRewind` in your FTL folder.
2. Copy from your FTL's `data` folder into it: `FTL.amd64`, `ftl.dat` (FTL's own or modded) and the `amd64`
   folder.
3. Copy FTL: Rewind's `FTLRewind.so` and `FTLRewind` into it (from the bundle).
4. Start `./FTLRewind` in that folder.

### Uninstalling

Delete the `FTLRewind` folder and the shortcut (on Linux the two `ftl-rewind.desktop` files: on the desktop and in
`~/.local/share/applications`). Your profiles and demos stay in `Documents\My Games\FTL-Rewind` until you delete
that folder too.

## Recording

Every run is recorded on its own. You don't need to start or stop anything.

- **Where it starts:** a demo starts at the first beacon, once you have answered the mission briefing. That is also
  where the run's time starts. Time in the hangar doesn't count.
- **Saving and continuing:** if you leave a run with its save (Main Menu, Save and Quit, or by closing the game) and
  carry on with Continue later, the run stays one demo. Until the run is over, its demo shows as one that goes on.
- **The end of a run:** after a victory or a defeat, a window asks for your name and a comment for the demo. The
  name you gave last time is filled in. SAVE (Enter) keeps them; SKIP asks first, and keeps the demo without them.
  If you give up a run by starting a new one, you're asked whether to keep its demo, with a name and a comment, or
  delete it (asked again first: a deleted demo is gone).
- **Notes:** press **F11** while you play to write a note into the demo, such as "should have bought the defense
  drone here". A line opens at the bottom of the screen: type the note (up to 300 characters, on as many lines as it
  needs) and press Enter to keep it, or Escape to drop it. The game doesn't pause for it, so pause first if you want
  to. Each note shows whole at its moment when the demo is watched, longer the more there is to read (also when you
  seek into the seconds it shows for), is marked on the time line, and can be searched for in the demo browser. The
  key can be changed (see [Keys](#keys)).
- **Speed keys:** they make the game run faster while you play. There are eight, each with its own key, its own
  speed (1.25x to 32x in steps of 0.25) and one of two kinds: HOLD runs at its speed for as long as you hold the key,
  TOGGLE switches its speed on with one press and off with the next. At first **Tab** is a HOLD key at 2x and
  **Backspace** a TOGGLE key at 2x; the other six have no key yet. Set them on the SPEED tab (see [Keys](#keys)): for
  example one key as HOLD at 2.5x and another as HOLD at 5x. A held key goes before a speed that is switched on; of two held keys
  the one pressed last counts. **Up** and **Down** double and halve the speed that is on (Up from normal speed: 2x;
  Down below 1.25x: normal speed again); the keys' own speeds stay as you set them.
  SPEED and the factor show at the top right while it is on. The demo is the same at any speed, and the run's time is
  the game's own. The demo plays at normal speed when watched, or as fast as you played it (**Recorded speed** in
  [OPTIONS](#options)): its log says which key was used when, and how fast.
- **Speed keys while watching:** they work on a demo too, HOLD and TOGGLE, with the same keys and speeds. The demo then
  plays at the key's speed, whatever speed it had: with a 2x key held, a part played at 32x runs at 2x. A key that
  also steers the demo (S skips, for example) does only that while you watch.
- **The run timer:** OPTIONS in the demo browser can show the run's time at the top of the screen, to the
  millisecond, for speedruns, in steady digits that don't shift as they count. It counts the same way while you play
  and while you watch. While you play, the pause menu (Escape) has HIDE TIMER or SHOW TIMER under its buttons, to
  switch it without leaving the run. While you watch, T shows or hides it, and so does OPTIONS in the menu (Escape).
- **What the run's time is:** real time, from Continue in the mission briefing until the flagship breaks apart or the
  run is lost. Everything in between counts: pauses, menus, Alt+Tab, a sleeping computer, and the time from Save +
  Quit to Continue. Speed keys don't shorten it. The **demo's length** is another number: how long the demo plays, from
  its first moment to its last. It is a little longer than the run's time (the explosion, the game over screen), or
  shorter if you saved the run and went away in between.
- **Cheat Engine's speedhack** is fine: it only changes how fast the game runs. The demo replays and verifies
  exactly, and the run's time is the game's own, not shortened by the speedhack. Changing the game's values with it
  (scrap, hull, crew) is another matter: a demo can't replay that, and it fails VERIFY.
- **Turning recording off:** OPTIONS in the demo browser, "Record every run".

Demos are saved in `Documents\My Games\FTL-Rewind\demos\<profile>\` as `.dem` files, named for when the run began, the
ship's type and the player: `2026-11-10_21-04-33_Kestrel-A_Ace.dem` (`unnamed` until a name is given). The game writes
them as it goes. After a crash, Continue goes on from FTL's last save in the same demo: the run stays one demo.

## Keys

FTL: Rewind's own keys are on a page of their own in FTL's Options > Controls: the **REWIND** tab, left of FTL's
pages 1 to 4. The controls are in groups, each under its heading: WATCHING A DEMO, PLAYING, MAIN MENU. Click a
control's box and press its new key; a right click leaves it without a key. DEFAULTS, on this page, sets FTL: Rewind's
keys back (not FTL's), after asking. The page is there in the main menu's options, in a run's, and while you watch a
demo (Escape, then FTL OPTIONS).

- **Watching:** the keys that steer a demo (see [Watching a demo](#watching-a-demo)). FTL's own controls don't act while
  a demo plays, so these may be the same keys as FTL's: M shows the whole map here and powers mind control in a game.
- **Speed keys:** the **SPEED** tab, left of REWIND, has the eight speed keys, a line each: the key's box, HOLD or
  TOGGLE (a click changes it) and the speed. Drag the slider, click - or +, or turn the mouse wheel over the line.
  DEFAULTS sets the speeds and kinds back too. They are keys of the Playing group (next point).
- **Playing:** the note key, Speed up, Speed down and the speed keys. FTL's controls act at the same time, and a key
  of FTL's stays FTL's: the page doesn't give such a key to one of these controls. If one of FTL's controls has the
  key of one of these (you gave it that key, or it met one of FTL: Rewind's default keys), this control is left
  without a key: its box is empty, and the line below says whose the key is. Give FTL's control another key and this
  one has its own again. FTL's own controls are never changed.
- **Main menu:** F9, which watches your newest demo.

Within one of the three groups, a key belongs to one control: given to another, the first is left without one.
While the controls page is open none of these keys act. The keys are kept with the profile.

### Text fields

Rewind's text fields (a demo's name and comment, notes, the search field, profile names, the code) work as in a text
editor:

- A key held down repeats: letters, Backspace, Delete, the arrow keys.
- **Ctrl+A** selects all. Shift with the arrow keys, Home or End selects, as does dragging the mouse; a double click
  selects a word. Typing replaces what is selected.
- **Ctrl+C** copies, **Ctrl+X** cuts, **Ctrl+V** pastes (Shift+Insert too).
- Ctrl with Left or Right moves by words; Ctrl with Backspace or Delete deletes a word.
- A click puts the caret where you click.

The hangar's seed box takes digits only: a held key repeats there too, Ctrl+V pastes the digits of what you copied,
Ctrl+C copies the seed, and after Ctrl+A the next digit or Backspace replaces all of it.

## The demo browser

**DEMOS** in the main menu opens the browser. **F9** in the main menu watches your newest demo at once. Like every
window of FTL: Rewind's, it closes with the X at its top right, or Escape. Where a text is too long for its place, it
ends in "..." and shows whole under the mouse.

- **The list:** each demo shows its date, play time, length, player, comment, the ship's name and type, score, result,
  status (whether the demo holds the whole run), sector reached, rules (Vanilla, or Modded for a run played with a mod
  that changes the game's rules) and whether the run was paused. Click a column's heading to sort by it, and click
  again to reverse the order. Drag the line between two headings to make a column wider or narrower.
- **COLUMNS** lists all columns: a tick shows a column (the difficulty, the run's seed and the demo's file name are
  off at first; the date and the ship always show), and dragging one up or down moves it. RESET TO DEFAULT puts the
  columns, their order and their widths back, after asking. OK closes the window.
- **Searching:** the search field finds text in one column or in all of them. That includes each demo's whole
  comment, its notes and its file name.
- **Watching:** click a row to pick it, then click WATCH, click the row again, or press Enter. A demo that can't be
  watched here is grey and says why when you pick it: for example, one recorded with another version of FTL: Rewind.
- **Right-click a demo** for a menu: **Watch**, **Details**, **Report...**, **Play again...**, **Upload...**, **Open
  folder** (with the file marked), **Move to profile...** and **Delete...**. Delete asks first and puts the file into
  the Recycle Bin (on Linux the desktop's trash); where there is none, it says that the file is then gone for good. A
  demo that is still being recorded, or whose run waits for Continue, can't be moved or deleted.
- **Play again...** starts a new run with the demo's ship, difficulty and seed: it meets the same sectors, beacons and
  stores. A ship your profile hasn't unlocked works too, and stays locked. The demo stays as it is.
- **Upload...** opens [ftlrewind.link](https://ftlrewind.link)'s upload page in your web browser and the demo's folder
  beside it: drag the demo onto the page. The game itself sends nothing.
- **FROM:** a list that drops down: all demos (ALL), the demos from elsewhere (EXTERNAL), this profile's, then the
  other profiles'. With ALL and EXTERNAL, a SOURCE column says where each demo is from: `Profile: Ace`, `External:
  friend`. Sorted by it, the demos of one source are together, the newest first.
- **Demos from elsewhere:** put demos you download, or a friend's, into `Documents\My Games\FTL-Rewind\external`.
  Subfolders work too, for example one per player: the SOURCE column then shows the subfolder. These demos belong to no
  profile, and any profile can watch them.
- **FRAGMENTS** and **CLIPS:** the second tab (Tab switches) lists the fragments you kept from REWIND, the third the
  clips you kept with CLIP, as ftlrewind.link lists them apart too: with the name and comment you gave them, the demo
  they came from, where in its run they begin, and how long they play.
- **OPTIONS:** how demos are watched, and whether runs are recorded: see [OPTIONS](#options) below.
- **VERIFY:** checks the picked demo (see [Verifying a demo](#verifying-a-demo)). Escape stops the check.
- **HINDSIGHT:** puts the picked demo's run into FTL Hindsight's database (see
  [Exporting a run to FTL Hindsight](#exporting-a-run-to-ftl-hindsight)). Windows and Linux; not in the web player.
- **REPORT:** writes the picked demo's run as one HTML file, a page to open in a web browser or to pass on (see
  [A run's report](#a-runs-report)). Windows and Linux; not in the web player.
- **DETAILS:** what the picked demo says of its run, from the summary Rewind wrote into it, on six pages. **Run:** ship,
  difficulty, result, score, times, the whole comment, seed, whether the speed keys were used, the run's counters (ships
  defeated, jumps, fights, scrap spent and what it went into, ...), and the demo's file, version, game file, rules
  (Vanilla, or Modded with their fingerprint) and mods. **Sectors:** each sector's type (the first is the Starting
  sector, the eighth the Last Stand), when it was reached, the time in it, scrap, jumps, fights and hull. **Ship:** what
  it had at the end (hull, supplies, systems, weapons, drones, augments, crew), everything it held during the run, and
  the upgrades. **Came and went:** everything bought, sold, gained and lost, in order, and the crew renamed. **Fights:**
  our shots and the enemy's, each on their own: the expected hit rate, the real hit rate, the difference and how lucky
  that is, then the same for every weapon, with what the shields stopped and the damage to hull and systems.
  **Highlights:** the close calls of the run's fights, each with its time: the hull or the crew nearly gone, many
  systems damaged at once, an enemy beaten in the last 5 seconds before it jumped away. A click on one watches the demo
  from ten seconds before. These two pages need a demo recorded with 0.73 or later. A demo of an unfinished run, or of
  an older FTL: Rewind, has less to show. Names are the ones your game's data has for them.

A finished demo is never changed: nothing in the browser edits or rewrites it.

### OPTIONS

OPTIONS in the demo browser has two parts, **Watching demos** and **Playing**. **DEFAULTS** at the bottom puts every
option back as it was at first, after asking; **OK** closes the window. Most of the watching options can be changed
while watching too, from the menu (Escape).

**View**

- **Full sensors** as a demo begins (F switches while watching).
- **The star map's full information** as a demo begins (M switches).
- **No player bar:** keys only, to play, pause and seek (B switches).
- **The run's timer** at the top of the screen, while playing too (T switches while watching).

**Logs**

- **Log panel:** the run's choices, store visits, fights, equipment, crew, upgrades, speed keys and notes (on at
  first).
- **Input log:** every key, click and wheel turn of the demo as it plays.
- **Clicks:** a ring where each click lands, blue for the left button, orange for the right (on at first).

**Seeks and VERIFY**

- **Quick seeks anywhere:** a demo runs through once as it opens, and then every seek is quick (off at first).
- **Step back and on** is how far Left and Right and the player bar's two step buttons go: 1 frame, 10 frames,
  1 second (at first), 2 or 5 seconds. The buttons' labels say which (-1F, -10F, -1S, -2S, -5S).
- **VERIFY: a report folder always** (else only for a demo that isn't verified).

**Flow and pauses**

- **A shimmering frame** round the screen while you pause the demo (on at first).
- **Recorded speed:** the demo plays as fast as its player played it with the speed keys (off at first: it plays at
  normal speed). SPEED and the factor show at the top right then, as they did for the player. The player bar has one more
  button for it, **=**, right of the speed button; it is lit while the demo plays as recorded. The speed button (1x
  too), + and - and your speed keys set your own speed instead: at 1x the demo plays at 1x, however fast that part was
  played. **=** goes back to the recorded speed. While your own speed counts, both show at the top right: yours in blue,
  above it the recorded one in yellow, faded. A demo recorded before 0.72 with the speed keys doesn't say how fast it was, so the
  option is grey there.

**Autoskip and fast forward** (what a demo skips or fast forwards by itself as it comes to it; S skips by hand)

- **Idle stretches:** 5 seconds and more without a key or click and without a hit on either ship. A player without
  input isn't a game standing still: autofire and the enemy's weapons fire, asteroids strike. The skip goes from
  5 seconds in to just before the next input, or to 2 seconds before the next hit. A cut of less than 5 seconds
  isn't made, so a fight whose hits come a few seconds apart plays whole. The time the player spent in the game's
  pause menu counts as idle too.
- **Events:** on to shortly before each choice.
- **Store, ship's screens, map:** on to shortly before each of the player's decisions there (a purchase, a sale, an
  upgrade, the beacon picked for a jump), which then plays, so you can follow them; past the rest after the last
  one.
- **Pauses:** as if every order was given without one. A pause's skip also stops at an event box, the store, the
  ship's screens or the star map opened in it, unless you have those skipped too.
- **Jumps:** the ship's flight from beacon to beacon, until it has arrived.

No skip goes past a decision unseen: one made in a pause or after an idle stretch shows like any other, and what
plays before it in a pause is the player's pointer and keys, the game standing still. Skips that follow one another
go as one. A moment you seek to, or stop a skip or a fast forward at with Space, is shown, not skipped.

Two lists under the skips set how the fast forward goes:

- **Fast forward:** "Skipped at once" goes straight to each decision. "At 1x speed" (at first) skips to shortly
  before it and shows the player's last moments before it at your speed. 2x, 4x, 8x and 16x play the demo at that
  speed meanwhile, so you see it go by.
- **Shown before each decision: (Max.)** is how much of the player's own play before each decision plays at your
  speed, at most: half a second to 10 seconds (1 second at first), less where the decision comes sooner than that.
  It is greyed while the fast forward skips at once. **Everything** there skips nothing: event boxes, the store, the
  ship's screens, the star map and the jumps play whole at the fast forward's speed, decisions and all.
  "Everything" and "At 1x speed" together would be no fast forward at all, so each is greyed while the other is
  picked.

**Auxiliary info** (both on at first)

- **Weapon timing: shot flight progress.** Two bars, side by side, fill as a shot flies: the left one until it
  reaches the shields, the right one until it hits the hull. For the enemy's shots they stand beside each weapon's
  charge bar; for your own they lie over each of your weapon boxes. A shot shows until it hits the hull, misses or is
  stopped. With no shields up the left bar stays empty, and a missile, which passes shields, has only the right one
  (both where a Zoltan shield is up, which stops it). A
  weapon that fires several shots, a burst laser or a flak, fills the bars once for each shot in flight, each in a
  slightly different colour.
- **Oxygen:** the oxygen of each room below full, in percent at its bottom right, wherever a ship's rooms are shown:
  green, through orange, to red where the crew lose health (O switches). It needs no full sensors, and it shows in
  rooms the run's sensors left dark too.

**Playing**

- **Record every run** (on at first).

## Watching a demo

The demo plays exactly as the run was played, in real time. Your own mouse and keys don't reach the game while it
plays. Watching changes nothing of yours: the demo plays with the options and controls its player had (changes made
during the run too), but your window, your volumes and your own controls stay as they are, and afterwards
everything is yours again. These keys steer it (they can be changed: see [Keys](#keys)):

| Key | What it does |
|---|---|
| Space | Pause or play |
| + and - (or Up and Down) | Faster or slower: 1/4x, 1/2x, 1x, 2x, 4x, 8x, 16x |
| . (period) | One tick on, while paused |
| , (comma) | One tick back, while paused |
| Right, Left | A step on, a step back: one second, or what OPTIONS sets (1 or 10 frames, 2 or 5 seconds). Held down, it goes on step by step until you let go |
| Ctrl+Right, Ctrl+Left | The next or the previous beacon, as the ship arrives there |
| Home | Back to the start of the run |
| S | Skip the store or event box that is open, a pause, or an idle stretch |
| F | Switch between your view and full sensors |
| M | Switch the star map's full information on or off |
| O | Show or hide the rooms' oxygen numbers |
| E | Show or hide what the event's choices bring, or the last event's (the button **?**) |
| L | Show or hide both sides' hit probabilities (the button **%**) |
| T | Show or hide the run timer (if the demo's run has one) |
| H | Slide the controls away or bring them back |
| B | Hide the controls entirely, or show them again (keys only meanwhile) |
| Enter | REWIND: take over and play on from here |
| C | CLIP: begin a clip here; again: end it and keep it |
| Escape | The menu: CONTINUE WATCHING, OPTIONS, FTL OPTIONS, MAIN MENU |

- **The controls** sit along the bottom of the screen: the previous beacon, play/pause, the next beacon, a step
  back and a step on (-1S and +1S; with another step in OPTIONS, -1F and +1F, -10F and +10F, -2S and +2S, -5S and
  +5S), the speed, SKIP, and the **time line**. CLIP is under the crew list (see "Clips" below). Click anywhere on the time
  line to go to that moment. Its clock is the demo's: it runs from 0:00 to the demo's length and never stands still.
  Over the clock it says where the run is, "Sector 6 - Beacon 3": the beacons are counted as the ship jumps, and each
  sector's first is 1. (A fragment or clip kept before 0.70 has no markers, so it doesn't say.)
  Stretches where nothing happened for ten seconds or more are grey. It also marks
  the beacons (white), stores (green), fights (a red band along the top), dives (red) and notes.
- **Seeking** runs the game ahead without drawing it, as fast as it goes, and shows how far it has got. It's silent
  meanwhile. Seeking back starts from the nearest saved moment before the target, so it usually takes a moment, not
  the whole run. The first jump far into a long fight takes longest, since the game never saves in a fight; once you
  have been there, jumps within that fight are quick. While you pause the demo, it gets the next stretch ready, for up
  to a minute: jumps into that stretch are quick too. One processor core is busy meanwhile; if you don't want that,
  put the line `prepare_ahead off` in a text file `rewind.cfg` in the game's folder. With "Quick seeks" in OPTIONS
  (off unless you switch it on), a demo runs through once as it opens (about a minute per hour of play), and then
  every seek is quick; the controls show once it is done. Escape, a click or Space stops that pass early.
- **Clicks:** where the demo's player clicks, a ring springs out and fades: blue for the left button, orange for the
  right. "Clicks" in OPTIONS switches the rings off.
- **Full sensors:** the two buttons in the enemy window's header switch between what your sensors showed and the
  enemy ship's whole interior: its crew, rooms and power, and under the ship's class its missiles (if it has a weapon
  that fires them) and drone parts (if it has a drone system), in boxes like your own. This changes only what's drawn.
  When the enemy charges its FTL drive to jump away ("Enemy FTL charging", then "Jump imminent"), a bar above the
  message fills with the charge, its last 5 seconds (the "Jump imminent" part) in red, and beside it the exact time
  until the ship jumps. While the game says "Enemy FTL delayed" (its engines or piloting down), the drive doesn't
  charge: the time shown is the charging it still has to do. (With an FTL Jammer on your ship it charges at half
  speed, as the game does.) The
  rooms' oxygen shows only where the game draws the rooms: once a ship turns neutral, the game draws only its hull
  (unless your crew is aboard), and then no oxygen numbers either.
- **Outcomes of the choices:** while an event's box is open, a window beside it says what each choice brings: scrap,
  items, damage, a fight, a store, and what the next choices would bring. The one the run takes is marked. (What a won
  fight pays isn't known until it ends.) Only while you watch, never while you play. The button **?** under the crew
  list (or E) hides and shows it, its X hides it too; it stays so for the next demos. While no event is open, **?**
  shows the last event's outcomes, until you close them. After a jump past an event only the choice taken is known:
  SHOW ALL CHOICES looks the others up (the demo jumps there and back, which takes a moment).
- **Hit probabilities:** the button **%** under the crew list (or L) shows and hides a window with this fight's shots,
  ours and the enemy's, live; its X hides it too. Its first line names the enemy. Between fights it shows the last
  one's. Green is good for the player, red is bad.
  - **Expected hit rate:** how many of the shots should have hit. A shot's chance is 100% less the evasion that it met in
    that moment (engines, pilot, cloak).
  - **Real hit rate:** how many did hit. A shot that the shields stop has hit. Beams can't miss and aren't counted.
  - **Difference:** the real hit rate less the expected one.
  - **Luck:** how unusual the difference is for so many shots. Lucky is better than 3 of 4 tries with the same shots,
    very lucky better than 19 of 20; unlucky and very unlucky likewise. A difference of less than 1% is average.
- **Moving these two windows:** drag them with the mouse. They stay where you put them, for the next demos too. A
  double-click puts a window back to its own place. The outcomes keep two places: one beside an open event, one for the
  last event's. Both windows stay in front of everything, the ship's screens, a store and the map too. While one of
  those is open, their buttons can't be used, but the X on each window still can.
- **The star map:** FULL INFO shows every beacon's store, ship and distress signal, and names each hazard under its
  beacon: a sun, an ion storm, asteroids, a pulsar or anti-ship batteries. It draws every way between two beacons
  too: the ones the ship can't take from where it is as light solid lines, FTL's own dashed. On the sector map it
  writes every sector's kind by it (under it, or above or a row further where two would meet). SECTOR MAP and BEACON
  MAP switch between the two maps; at a sector's exit beacon FTL's NEXT SECTOR shows the sector map, and the two
  buttons sit left of it. While you have the star map open yourself, the controls slide away (Space still plays
  on), and their arrow at the left is greyed: they come back as you close it.
- **Any sector's beacons:** on the sector map, click any sector, one the run never entered too, to see its beacon
  map as the run would have found it on entering it from where it is. BACK TO SECTOR goes back to the demo's own
  sector. The sector map still shows the ship where the demo is. The demo pauses for it, and playing on puts
  everything back as it was.
- **Looking around:** while the demo is paused, your mouse and keys reach the game again. Open the ship's screens,
  read tooltips, look at the crew. Everything you change that way is undone as soon as the demo plays on. While the
  ship's screens, the store or the star map you opened are open, the controls slide away. SHIP opens
  the ship's screens even where the run had it switched off, to look at, and the FTL drive's button opens the star
  map even while the drive is charging. A paused demo says so: a shimmering frame round the screen (OPTIONS can switch
  it off), a pause sign at the top right, and a shimmer over the outlines of SHIP, the FTL drive's button and the
  windows you opened yourself. Opening one of those windows closes the other. Over an event box or a store the demo
  has open, SHIP and the FTL drive's button work too: the box steps aside while you look and comes back when you
  close your window. While the demo has its own ship's screens or star map open, they stay shut. They open while
  the ship jumps too, and their buttons and tabs work: from the moment the player clicked JUMP, the map shows the
  beacon the jump goes to. The game's pause menu, where the player had it open, is never shown: the game just stands
  still there, and your own menu (Escape) opens over it.
- **The menu button** (or Escape) shows the run's seed and difficulty, with four buttons: CONTINUE WATCHING closes
  the menu, OPTIONS changes how you watch on the spot (what you see, the logging, the paused frame, what is skipped
  or fast forwarded), FTL OPTIONS opens FTL's own options (volumes, full screen, all your keys and so on; what you set
  stays yours after the demo), and MAIN MENU leaves the demo. Only the language and the event choice selection are
  greyed out there: a demo needs those as they were recorded.
- **Following the demo's input:** while the demo plays, the game's cursor shows where the recorded mouse was, with a
  ring where it clicked, and your own pointer is the small dot, which moves smoothly during a seek and at 32x too.
  Paused, there is one cursor, the game's, at your pointer (the dot over the controls). The log panel lists the run's
  choices, store visits, equipment, crew, upgrades and notes. With "Input log" in OPTIONS, it also lists every key,
  click and wheel turn as the demo plays them, those in what OPTIONS skip too. Its lines stay while the demo is paused,
  and windows opened over them cover them. The times on the controls and in the logs are the time line's.
- **The end:** at its last tick the demo stops, paused. Seek back, or leave with the menu's MAIN MENU.
- **Out of step:** every two seconds, the game being watched is checked against the demo. If they ever differ, the
  player goes there again by itself, from the demo's save before. If they differ again, it plays on, and a red OUT OF
  STEP notice says so: what you see may differ from the run until the demo's next checkpoint puts it back in step (the
  notice says when). REWIND waits until then; the X puts the notice away, and OPTIONS can switch the notice off for
  good (**Out of step: a red notice**; the log panel's line still says so). If the ship is lost meanwhile, the player
  goes on from that checkpoint at once. A seek that meets this on its way starts over from further back, to show the
  run exactly: its bar begins anew and says so. This shouldn't happen, so FTL: Rewind writes a report for its developers into the
  `reports` folder in its folder: the demo, the log and where it went out of step. REPORT in the notice opens it. Zip
  that folder and post it under [Client bug
  reports](https://github.com/strcat32/FTL-Rewind/discussions/categories/client-bug-reports) in the project's
  Discussions, with a few words on what you did while watching. What you post there is public, so here is what the
  folder holds (its `report.txt` says so too): the demo that was watched, whole (the run, its player's name, comment and
  notes; someone else's demo is theirs); and this game's log since it started: what FTL: Rewind did, the names of your
  profiles and of the demos you opened, the names, comments and notes you typed, and the run codes you entered (without
  a tournament code's personal part). The log writes folders as `<rewind>`, `<game>` and `<home>`, without your user
  name. Look through it first if you like.

### Clips

A clip keeps a stretch of a demo as a fragment of its own, to watch again or to share: a fight, a close call, a
store visit.

1. While watching, click **CLIP** under the crew list (or press **C**) where the clip should begin. CLIP turns red and
   shows the clip's length; the time line marks it in red. The demo plays on, and you can pause and seek as usual.
2. Click CLIP (or press C) again where it should end. The demo pauses, and you're asked for the clip's name and a
   comment:
   - **KEEP** keeps it under CLIPS in the demo browser. Watched, it begins where you clicked CLIP first.
   - **DISCARD** drops it.
   - **BACK** (or Escape) goes on with the clip.

A fragment or clip kept since 0.70 has its stretch of the demo's time line and log with it, so it is watched as the
demo is: its markers, the log panel, and OPTIONS' skips of pauses, event boxes and the store. One kept before plays
the same, without those.

A clip is the demo's own play between your two clicks, whichever comes first. Leaving the demo before the second
click drops the clip (you're told when you leave). Your own play after REWIND isn't part of a clip: back at the
demo, the clip goes on.

## REWIND

REWIND lets you take over a demo at any moment and play on from there yourself. It's for trying a "what if": a
different choice at an event, another weapon, a jump you didn't take.

1. Pause the demo where you want to take over, then press **Enter** or click the **REWIND** button under the scrap
   count.
2. Play on as in a normal game: the demo's controls and log panel are gone meanwhile. You play with your own
   controls and your own event choice selection, not the demo's player's, and the speed keys work. F11 writes a
   note, as while recording: it goes into the fragment.
3. Press **Escape** or click REWIND again, or lose your ship. You're asked "Return to the demo at ...?", with the
   time where you took over:
   - **SAVE FRAGMENT** keeps what you played as a small demo of its own, with a name and a comment. It is listed
     under FRAGMENTS in the demo browser. Watched, it begins where you took over.
   - **RETURN** goes back to the demo, paused where you took over.
   - **PLAY ON** keeps playing.

Play after REWIND counts for nothing: it never changes your saves, scores, statistics, achievements or unlocked
ships.

## Profiles

**PROFILES** in the main menu manages your profiles. Each one has its own progress (unlocked ships, achievements,
scores), its own run in progress, its own FTL: Rewind options and its own demos. The game's settings (the screen, the
sound, the controls) are every profile's (on Linux, FTL's own profile plays with FTL's own settings).

**FTL's own profile** is the one vanilla FTL plays, in FTL's folder (`Documents\My Games\FasterThanLight`): the same
unlocks, scores and run in progress, not a copy. The first start plays it, and a welcome asks whether to play on with
it (Enter) or to open the profile manager and make a new one. Before FTL: Rewind first plays it, the files in FTL's
folder are copied into `backups\FTL <date>\`. It can't be renamed, deleted or exported (it already is FTL's), and
DUPLICATE copies it into a new profile of FTL: Rewind's. If you used an earlier version, it is added to your list:
SWITCH plays it.

- **NEW, RENAME, DUPLICATE, DELETE:** what they say. DUPLICATE copies the profile's progress, and its demos stay with
  the original. DELETE asks first (NO is Enter's answer), moves the profile and its demos to the Recycle Bin, and
  can't delete the active profile. Where there is no Recycle Bin (a network drive, for one), it says that they would
  be deleted for good.
- **SWITCH:** the game restarts with the picked profile.
- **IMPORT:** copies your progress from FTL (unlocked ships, achievements, scores, a run in progress) into a new
  profile. It only reads FTL's files and never changes them. From FTL: Hyperspace only the ship unlocks come along
  (layouts A and C, and the ships' achievements that unlock layout B), after a warning: runs under Hyperspace and
  vanilla FTL aren't comparable, so its scores, statistics, other achievements and run stay behind. Hyperspace mods'
  saves (Multiverse's, for one) are listed but can't be imported.
- **EXPORT:** writes the active profile's progress (not a run in progress) the way FTL writes it, as `ae_prof.sav` in
  a folder of its own in `Documents\My Games\FTL-Rewind\exports\`. To play with it in FTL: close FTL, copy FTL's
  own `ae_prof.sav` (in `Documents\My Games\FasterThanLight\`) aside, then copy the export over it.
- **OPEN FOLDER:** opens the profile's folder.
- **SHOW SAVE:** opens the folder where the game keeps the picked profile's saved run, with `continue.sav` marked
  while there is one: the file a [run tracker](#run-trackers) needs.

Your profiles live in your Documents folder (on Linux, in `~/.local/share`), not in the game's: if you install FTL:
Rewind for another FTL build (say Steam updates you from 1.6.9 to 1.6.22), you go on with the same profiles and demos,
and a run saved for Continue in one build continues in the other, in the same demo, which then plays on either build.
Updating FTL: Rewind itself is different: a run saved for Continue goes on, but its demo is finished where it stands
and the rest of the run gets a demo of its own.

## Game files

The **GAME FILES** tab of the PROFILES window lists the game data the game can play: its own `ftl.dat` (the one
the installer took from your FTL, never changed) and every `<name>.dat` you put into the `custom_gamefiles`
folder (OPEN FOLDER). A game file is a complete `ftl.dat`: FTL's own of another version, or one a mod manager
patched. The list says what each is: one FTL ships, vanilla rules with other looks (images, sounds, translations),
modded rules, incomplete (it lacks files FTL needs) or made for FTL: Hyperspace; the last two can't be played. RULES
is the short form of the rules' fingerprint, which demos compare; CHECKSUM that of the whole file.
To play mods, see [Mods](#mods): the game makes their game file itself.

- **LOAD:** the game starts again with the picked file, for this once. The next start plays the default again.
- **SET DEFAULT:** every start plays the picked file from now on (at first: the game's own `ftl.dat`).

A file that is gone, incomplete or Hyperspace's is never started with: the game plays its own `ftl.dat` and says
why at the main menu.

**A profile has its own game file**, shown in the profiles' list: the one it was made with (for your profiles so
far, the game's own `ftl.dat`). Its unlocked ships, scores and run in progress belong to that file's rules, so a
default with other rules doesn't play under it: the profile's own file does. LOAD of a file with other rules asks
first: LINK makes it the profile's game file from now on, ONCE plays it for this start alone. For modded rules a
profile of their own is the clean way (the MODS tab's APPLY, NEW PROFILE; or DUPLICATE and LINK), above all
instead of FTL's own profile, whose files are vanilla FTL's. A run saved under other rules than the game plays
can't be continued: the main menu says which file to load for it. If a profile's game file isn't in the game files'
folder any more, SWITCH says so before it switches: SWITCH ANYWAY starts the game with that profile and the default
game file, CANCEL changes nothing. Put the file back and the profile plays with it again.

**Demos and game files.** A demo plays where the rules are the ones it was recorded with, and says the custom game file
it was recorded with (its name and checksum). The demo browser leaves demos of other rules out of its list; **Show
demos with modded rules**, under the list, shows them and says how many there are (**Show demos with other rules**
while the game itself plays modded rules). WATCH on such a demo looks for a game file that has its rules, among
your custom game files and the game's own: the game starts again with it and offers the demo, and when you leave the
demo it starts again with the game file of before. If the demo was recorded with mods and they are all in your mods
folder, **WATCH WITH ITS MODS** offers MAKE: their game file is made (or found, if you made it before) and the demo is
watched with it. If no file here has the demo's rules, WATCH ANYWAY plays it under yours after a warning: it goes out of
step where the rules differ, and what shows from there on isn't the run that was played. Such a demo writes no
report and its seeks don't start over; the red OUT OF STEP notice shows unless OPTIONS has it off. VERIFY and
HINDSIGHT are for demos of the rules the game plays: load the demo's game file first. **VERIFY ANYWAY** (VERIFY on
such a demo, after a warning) checks it under your rules all the same, for the report: the report and a report
folder say where the replay goes out of step. Its result is never VERIFIED: NOT VERIFIED, or IN STEP, OTHER RULES
where the other rules never mattered (the report's `ok` stays false, with `other_rules` and `in_step`). A demo of the same rules recorded with another file
(other images, sounds or words) simply plays; the line under the list says which file it was. From the command line,
`-gamefile <file>` verifies with that game file: `-verify <demo> -gamefile <file>`.

## Mods

FTL: Rewind plays mods: `.ftl` and `.zip` files in Slipstream's format.

1. Open **PROFILES** in the main menu, then the **MODS** tab. **OPEN FOLDER** shows the `mods` folder: put your
   mods there.
2. Switch on the mods you want. **UP** and **DOWN** set their order: a later mod goes over an earlier one.
3. Click **APPLY**. The game makes a game file from its own `ftl.dat` and these mods, and starts again with it.
   If your profile was already played with other rules, APPLY asks first:
   - **NEW PROFILE:** a new profile plays the mods. Your profile stays as it is.
   - **THIS PROFILE:** your profile plays the mods from now on.
   - **CANCEL:** nothing changes, and the list shows the mods in use again.

Until you click APPLY, the mods you switched on aren't played: the tab says **NOT APPLIED YET** in red. The line
**IN USE** says what the game plays now.

Your `ftl.dat` is never changed. Each set of mods, in its order, gets a game file of its own in
`custom_gamefiles`. When you come back to a set you played before, the game finds its file and loads it: nothing is
made twice.

To play without mods again, switch them all off and click **APPLY**.

### Good to know

- **Scores and unlocks.** Mods that change the rules don't fit FTL's own progress: give them a
  [profile](#profiles) of their own (APPLY, then **NEW PROFILE**). A profile that was never played takes the mods
  without a question.
- **Demos.** A demo says which mods it was recorded with. It plays wherever the rules are the same. WATCH on a
  demo whose mods are in your mods folder offers to make their game file and watch the demo with it.
- **ftlman.** Mods are applied exactly as [ftlman](https://github.com/afishhh/ftlman) 0.7.4 applies them: the game
  file is the same, byte for byte. A file ftlman patched works too: put it into `custom_gamefiles`
  (see [Game files](#game-files)).
- **Not supported yet.** Mods made for FTL: Hyperspace, and mods with Lua scripts. The list says why a mod can't be
  switched on.

## Cycle and tournament runs

**RUN CODE** in the hangar (left of the difficulty) takes a run's code from the demo server,
[ftlrewind.link](https://ftlrewind.link). Copy the code on the site and paste it with Ctrl+V or the window's PASTE
button. A window then shows the run: "Tournament run:" or "Cycle run:", with the difficulty, the ship and the seed.
**START RUN** sets the hangar up as the code says (the ship, the difficulty, Advanced Edition, the seed) and starts
the run; CANCEL leaves the hangar as it was. While you play
the run, FTL's menu (Escape) shows its code and rules at the top.

- **A cycle run's code** has 13 characters (`XXXX-XXXX-XXXXX`). Ask for it shortly before you play: the site takes
  the run's demo within 12 hours of your asking for the code.
- **A tournament run's code** has 20 (`XXXXX-XXXXX-XXXXX-XXXXX`). It is your own: the site gives it to you alone, and
  takes the run's won demo only from you, until the week ends. You may start the run again as often as you like, with
  FTL's Restart or from the hangar with the same code.
- **No pause:** a pause makes a no-pause cycle run fail its cycle. Its window has a checkbox, "Disable the pause
  button", which makes the pause key do nothing for the run. A tournament run without a pause counts on the no-pause
  boards too.

## Sharing demos

A demo is a single `.dem` file. Send it as it is: the other player puts it into their `external` folder and finds it
under FROM EXTERNAL in the demo browser. A demo plays on FTL 1.6.9, 1.6.14 and 1.6.22, GOG's 1.6.13, Epic's 1.6.12 and
Linux's 1.6.13 alike, whichever of them recorded it, and in the language it was recorded in (yours comes back when you
stop watching). It plays with the version of FTL: Rewind that recorded it or a newer one, from 0.6 on; a demo of a newer
version than yours shows in the browser as one you can't watch until you update.

**Modded game data.** FTL: Rewind takes a mod manager's patched `ftl.dat` as long as it has all of FTL's own files: a
mod's images, sounds, music, fonts and translations are simply used, and such data plays everyone's demos. A mod that
changes the game's rules (the files in `data/`: blueprints, events, sectors, ships) plays by other rules: its demos play
only where the rules are the same mod's, and [ftlrewind.link](https://ftlrewind.link) doesn't take them: the site takes
demos of vanilla rules only. Modded data needn't replace the game's own: see [Game files](#game-files).

## A run's report

**REPORT** in the demo browser writes the picked demo's run as one HTML file: a page like the run's page on
[ftlrewind.link](https://ftlrewind.link), to open in any web browser or to pass on. It shows the run's numbers, each
sector (scrap, what it was spent on, hull, time), the systems and when they were bought, where the scrap came from and
went, where the time went, the fights with their expected and real hit rates and damage, the highlights, the event book
(every event met, what was chosen and what came of it), the keys and the mouse, the stores, the milestones and the log.
Any demo of a run has one, also of a run that isn't over; a fragment or a clip has none. Right-click a demo and choose
**Report...** for the same window.

The window asks what goes into the file. The choices are kept for the next report:

| Choice | At first | What it does |
|---|---|---|
| Compare with my own runs | off | The other runs in your demos stand beside the run's numbers: the means of your runs with the same ship and difficulty that ended the same way, and of every ship's; sector by sector, the means of the runs that got as far. They show in tables and on the charts. See [Your own runs](#your-own-runs). A run that isn't over is compared with none |
| Embed the demo | on | The demo itself is in the file, and the page's **Save the demo** button gives it back: whoever has the report can watch the run in the game |
| Full log | on | Everything that came and went, each line with its time; buttons hide kinds of line |
| Names | on | Off: the report says nothing of who played. The player's name, the ship's name, the comment, the notes and the run code are left out, the demo isn't embedded (it holds them all), and the file is named by the run's start and its ship |
| Technical details | off | The version and build, the game file, sizes and checksums, folded away under the first table |
| Legacy report | off | The run as FTL: Rewind showed it before 0.72: its facts, its summary and its tables, compared with nothing. It overrides the other choices, which are greyed: the names are in it, the demo isn't |

**MAKE** writes the file into `Documents\My Games\FTL-Rewind\stats`, named like the demo, and opens the folder with
the file marked. Where a report is there already, the window says so: **SHOW** opens the folder without writing it
again.

- **Compare with:** on the page, each box that can compare has its own switch, as on the site. **Mean shortest
  route**, **Mean best route** and **Mean ceiling** are in every report: FTL's own numbers for "Sector by sector"
  and "Kinds of sector" (see [Yardsticks](#yardsticks)). **Map ceiling** is there for demos recorded since 0.73: all
  the scrap that the run's own maps held. **This player's runs** is there when you ticked
  **Compare with my own runs**, and is switched on as the report opens. A click shows or hides one choice.
- **Footnotes:** a small **[1]** leads to the mean rewards and their source. Where the page compares with your own
  runs, a **[2]** leads to its last box, "Compared with": how many runs they are, from where, and how they are read.
- **Size:** about 0.3 MB, and the demo on top where it is embedded (a third more than the demo's own size).
- **Nothing is loaded:** the file holds its own style and script and allows nothing else, so it works without internet
  and looks the same anywhere. It has no pictures of FTL's.
- **Someone else's demo** makes a report too. Its names and texts are a stranger's: the page shows them as text,
  whatever they hold.
- **Older demos** have less to show: the systems sector by sector, the fights and what the stores offered are in demos
  of 0.72 and later.
- Deleting a demo in the browser offers to delete its report with it.

Windows and Linux; not in the web player.

### Your own runs

Tick **Compare with my own runs** in REPORT's window. FTL: Rewind then counts the other runs in your demos when it
makes the report, and puts their means into the file. Two lists choose which runs count:

| Choice | What it does |
|---|---|
| Runs from | **Every profile** (at first), or one profile's demos |
| Played | **Any time** (at first), or the last 30, 90 or 365 days, by the day a run began |

Below them the window says how many runs that makes, with wins and losses.

- **Counted:** demos that hold a whole run which was won or lost by vanilla rules, on the same difficulty as the
  run. Easy with Easy, Hard with Hard.
- **Not counted:** the run itself, demos from elsewhere (`external`), fragments, clips and runs with mods that change
  the rules. A run that is there twice (a demo copied to another profile) counts once.
- **VIEW** shows the runs' numbers as tables, as far as this run's report uses them: the means of the runs that
  ended like it, sector by sector with the mean rewards, and the kinds of sector.
- **Too few runs:** fewer than 3 runs or sectors say nothing and aren't used. A yellow line says so, and what the
  report will still compare. A run is compared with your wins once there are 3 other wins on its difficulty (3
  losses for a lost run). With too few runs of the run's ship, the report compares with every ship's alone.
- **Counted anew for each report.** Nothing is saved as a file. A report keeps the numbers it was made with.
- **Without names** the report doesn't say whose runs they are or which profile they come from.
- **A demo from elsewhere** (`external`) is another player's run: its report isn't compared with your runs.
- **A sector's scrap is compared in rewards, with your sectors of the same kind** (Engi with Engi, Rock Homeworlds
  with Rock Homeworlds): their median. The Scrap tab compares plain scrap with the same sector number, of any kind.
  [How the sector numbers are made](#how-the-sector-numbers-are-made) says why.
- **Milestones** (when the won runs bought each system) aren't counted from your demos yet. "Milestones and pace"
  compares the time in each sector with your won runs.

Up to 0.72 the numbers were CSV files in the folder `means`, with community numbers among them. 0.721 no longer uses
them: files it wrote itself go to the recycle bin when REPORT is opened, and a file you changed or put there is left
alone.

## How the sector numbers are made

A run's report and the statistics on [ftlrewind.link](https://ftlrewind.link) say how much scrap each sector gave.
Here is how those numbers are made. They come from the game itself, not from other players' runs.

### What is counted

- **A sector's scrap** is all the scrap that fights and events gave there. Scrap from selling in a store is not
  counted.
- **The sector a run was lost in** isn't a whole sector. Medians and means leave it out.

### In rewards

Deeper sectors pay more, so plain scrap can't compare sector 2 with sector 7. FTL pays scrap in rewards of three
sizes: low, medium and high. What each pays depends only on the sector's number and the difficulty.

A sector's scrap **in rewards** is its scrap divided by what a medium reward pays on average in a sector of that
number and difficulty: the middle of the medium reward's range.

| Sector | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Easy | 21.5 | 28 | 34 | 40.5 | 47 | 53 | 59.5 | 65.5 |
| Normal | 15.5 | 21.5 | 28 | 34 | 40.5 | 47 | 53 | 59.5 |
| Hard | 15.5 | 15.5 | 21.5 | 28 | 34 | 40.5 | 47 | 53 |

Source of this table: Mike Hopley's FTL scrap tables for
[Hard](https://mikehopley.github.io/ftl-scrap/), [Normal](https://mikehopley.github.io/ftl-scrap/normal) and
[Easy](https://mikehopley.github.io/ftl-scrap/easy), which are based on the reward formula that Hexagon found in
the game's code.

An example: 236 scrap in sector 4 on Hard is 236 / 28 = 8.4 rewards. The same 236 scrap in sector 7 on Hard would
be 236 / 47 = 5.0 rewards.

Counting a sector in medium rewards is the method of MxSadie4's
[Sector data from 100+ Hard wins](https://www.reddit.com/r/ftlgame/comments/111n928/sector_data_from_100_hard_wins_scrap_rewards_drop/)
on r/ftlgame.

**A whole run in rewards** is its sectors' rewards added up. On a run's page, "The run in numbers" has it as
**scrap in rewards**, with **rewards per jump** and **rewards per fight** beside it. In plain scrap the late sectors
decide almost everything. In rewards every sector counts alike.

#### Kind and number

Once scrap is counted in rewards, does a sector's number still matter? Hardly. The kind of sector matters much more.
This was measured on the maps FTL generates (see [Yardsticks](#yardsticks)), with the best route in rewards:

| On Hard | Sector 2 | Sector 7 |
|---|---|---|
| Rebel | 13.9 | 13.4 |
| Engi | 12.4 | 11.7 |
| Civilian | 14.9 | 14.2 |

- **The number:** from a kind's first sector number to its last, the best route in rewards changes by 3.5 % on
  average on Hard, and by 9 % at most (Abandoned sectors). On Normal it is 2.5 % on average, on Easy 1.5 %.
- **The kind:** on Hard a kind's best route is between 11.4 rewards (Engi Homeworlds) and 14.5 (Civilian). That is
  27 % apart.

So in rewards a sector is compared with **sectors of the same kind, at any sector number**. Plain scrap is compared
with the same sector number, of any kind. The yardsticks are exact in both: each is measured for one kind of sector at
one sector number.

### Kinds of sector

"Kinds of sector" on the site takes every sector of a kind (Engi, Mantis, Nebula and so on) from the runs shown and
gives the median of their scrap in rewards. The starting sector and The Last Stand stand apart: they are always
sector 1 and sector 8.

A run's page has the same box for that one run: each kind of sector the run went through, with its scrap in
rewards. Beside it stand what the box is compared with: this player's sectors of the same kind, and the
[yardsticks](#yardsticks) for such a sector.

Below its table, **The whole run** says in one number how much the run took of each: the run's rewards in the sectors
that are compared, divided by the same sectors' rewards in what it is compared with. An example: a run has 59.7
rewards in sectors 1 to 7, and the mean best route through those seven sectors is 94.4 rewards. The run took
59.7 / 94.4 = 63 % of the mean best route. Each number says which sectors it is of: The Last Stand has no yardstick,
and a sector the run ended in isn't a whole one.

### What a run is compared with

- **At first, with nothing.** A page shows the run's own numbers.
- **Mean shortest route**, **Mean best route** and **Mean ceiling**: three yardsticks from the game itself.
  [Yardsticks](#yardsticks) below says how they are made.
- **Map ceiling**: all the scrap that the run's own maps held. In demos recorded since 0.73.
- **This player's runs**: the same player's other runs of the same difficulty. On the site these are the runs the
  player uploaded. In a report they are the runs in your own demos, if you ticked
  [Compare with my own runs](#your-own-runs). Fewer than 3 runs or sectors say nothing and aren't used.
  - **The run's numbers** (score, scrap, fights and so on) stand beside the mean of the runs that ended the same
    way, won or lost.
  - **A sector in rewards** stands beside the player's sectors of the same kind, at any sector number: their median.
    [Kind and number](#kind-and-number) says why.
  - **A sector's plain scrap, hull and time** stand beside the mean of the same sector number, of any kind.
- **Never with other players' runs.** How others play isn't known: some hurry through a sector, others take every
  beacon. Their scrap says little about yours.

On the site and in a report, every box that can compare has its own switch "Compare with", and each switch stands
for its box alone: "Sector by sector" can show the mean best route while "Kinds of sector" shows nothing. Any of a
box's choices can be on at the same time. A click shows or hides one at once, without loading the page again.

### Yardsticks

Three numbers say what a sector had to give. All come from maps that FTL itself generated, not from anyone's runs.

- **Shortest route**: the scrap on the way from the start to the exit with the fewest jumps. Where several ways
  are that short, it is the one that pays the most. This is what a sector gives when you hurry through it.
- **Best route**: the most scrap a route from the start to the exit can take **without a dive**. It never jumps to
  a beacon the rebel fleet has already taken.
- **Ceiling**: all the scrap a sector holds, every beacon's scrap together. No route can take it all: the rebel
  fleet is faster.

In every sector the shortest route is the lowest of the three and the ceiling the highest.

**They are means, not the run's own map.** The site doesn't work out the best route through the very map a run
played. It shows the mean over 1,000 maps that FTL generated for the same kind of sector, at the same sector number
and difficulty. So the site calls them **Mean shortest route**, **Mean best route** and **Mean ceiling**. A single
map can hold clearly more or less than the mean.

**The map ceiling is the run's own map.** Demos recorded since 0.73 say for every sector how much scrap its very map
held, every beacon together. It is counted like the mean ceiling, as the run arrives in the sector: each beacon with
the best its event can pay. What a fight pays is decided only when the fight ends, so it counts as it is on average.
The table then says how much of that the run took. No run can take it all.

A run's page shows each yardstick as a line across the sector's bar. The table below the chart has two columns for
it: what the yardstick gives in that sector, and how much of it the run took, for example 57 %. Each tab has one
table, in its own unit: "In rewards" in medium rewards, "Scrap" in scrap. Its last row adds up the whole sectors
that were measured. "Scrap so far" adds up sector by sector: the run's scrap up to the end of each sector, beside
what the yardsticks give up to there. A page with many runs shows the yardsticks for just those runs' sectors.

#### How they are measured

1. **FTL makes the maps.** A development build of FTL: Rewind lets FTL 1.6.9 generate sector maps, just as it does
   when a run arrives in a sector: 1,000 maps for every kind of sector, at every sector number the kind can have,
   on Easy, Normal and Hard. That is 252,000 maps. The Last Stand (sector 8) and the secret sector are not measured.
2. **Each beacon gets a number: the most scrap its event can pay.** That is the event's own scrap plus its
   best-paying choice. Where a ship is fought, it is the better of destroying the ship and killing its crew. Blue
   options count. A store counts as 0: sales are never counted here.
3. **The ceiling** of a map is the sum of all its beacons.
4. **The best route** of a map is found by trying routes jump by jump, with the rebel fleet moving as FTL moves it.
   The fleet starts left of the map and comes 64 units closer with every jump; a map is about 650 units wide. After
   a jump out of a nebula beacon it comes only 32 closer, in a nebula sector 51. A beacon the fleet has reached is
   taken, and a jump to it would be a dive. A route may pass a beacon twice; its scrap counts once. The search is
   exact: it was checked against trying every possible route.
5. **The shortest route** of a map is the way to the exit with the fewest jumps, about 5 of them. Of all the ways
   that short, the best-paying one counts. The fleet never reaches a ship that goes straight: no such way had a dive.
6. **Statistics.** For each difficulty, kind of sector and sector number: the mean, the standard deviation, the
   median, the quartiles, the least and the most of the 1,000 maps. The site compares with the mean and shows the
   standard deviation and the median beside it.

Every number is in one file: [yardsticks.csv](https://ftlrewind.link/yardsticks.csv).

#### The numbers

In medium rewards (the reward table under [In rewards](#in-rewards) above): the mean over a kind's sector numbers
and the three difficulties.

| Kind of sector | Sectors | Shortest route | Best route | Ceiling | Best route, no blue options or boarding | Beacons on the best route |
|---|---|---|---|---|---|---|
| Starting sector | 1 | 5.3 | 15.0 | 21.1 | 12.3 | 12.8 |
| Civilian | 2–7 | 4.6 | 14.4 | 18.2 | 11.8 | 13.6 |
| Abandoned | 2–7 | 5.1 | 13.9 | 19.9 | 11.9 | 12.0 |
| Uncharted Nebula | 2–7 | 3.9 | 13.7 | 16.3 | 10.5 | 14.1 |
| Pirate | 2–7 | 4.8 | 13.7 | 18.8 | 11.1 | 12.9 |
| Rebel Stronghold | 5–7 | 4.7 | 13.6 | 18.8 | 11.5 | 13.0 |
| Slug Homeworlds | 4–7 | 4.0 | 13.6 | 16.2 | 11.2 | 13.8 |
| Rebel | 2–7 | 4.7 | 13.5 | 18.5 | 11.3 | 13.0 |
| Zoltan | 2–7 | 4.5 | 13.5 | 17.5 | 10.9 | 13.4 |
| Zoltan Homeworlds | 3–7 | 4.4 | 13.4 | 17.5 | 10.8 | 13.4 |
| Slug | 4–7 | 4.0 | 13.4 | 16.0 | 11.0 | 13.6 |
| Rock | 2–7 | 4.8 | 12.8 | 18.4 | 10.5 | 12.0 |
| Mantis Homeworlds | 3–7 | 4.6 | 12.5 | 17.6 | 10.0 | 12.0 |
| Mantis | 2–7 | 4.6 | 12.4 | 17.4 | 10.1 | 12.0 |
| Rock Homeworlds | 5–7 | 4.5 | 12.2 | 17.2 | 10.1 | 12.0 |
| Engi | 2–7 | 4.5 | 11.9 | 16.7 | 9.9 | 12.0 |
| Engi Homeworlds | 3–7 | 4.2 | 11.3 | 15.4 | 9.3 | 11.8 |

- In rewards the numbers are nearly the same at every sector number and difficulty, so one table says it. An
  example in scrap: an Engi sector as sector 4 on Hard has a best route of 333 scrap on average (standard deviation
  53, median 334), a ceiling of 469 and a shortest route of 125. 333 / 28 = 11.9 rewards.
- The best route takes about 75 % of the ceiling and visits about 13 of a sector's 23 beacons.
- The shortest route takes about a third of the best route, in about 5 jumps.
- Without blue options and without killing crews each of them is about 18 % lower.
- One map is typically 15 % away from the mean of the best route and the ceiling: a single sector can hold clearly
  more or less. The shortest route varies more, by about 35 %: it has few beacons.

#### What they leave out

- Whether your ship can win every fight, and what the fights cost.
- Luck at a beacon: a ship that escapes or surrenders, an event that can end in more than one way. The events after
  a fight are rolled once for each map.
- Events that slow the fleet down or hurry it, and fuel.
- What a run did before the sector: events that come only once, and quests from earlier sectors.
- Everything that isn't scrap: weapons, drones, augments, crew.

So a real run stays well below the best route. The yardsticks say what the map offered, not what a good run takes.

## Verifying a demo

Verifying replays a demo from its start, unseen and as fast as a seek, in your unmodified game. It checks that:

- every state hash in the demo matches the game's state at that tick;
- each checkpoint's and each continued session's save is one the game made itself (the game's own save is loaded,
  and the state hashes after it must still match);
- the run's end matches the demo's details: result, score, scrap, sector, ship, seed, difficulty, ticks, pauses,
  the run timer and the rest of the run's summary;
- the time line's markers and the run's log are the ones the replay makes.

An edited demo fails, even one sealed again with new checksums. The run's start (its first save) is taken as the demo
has it.

Where the game's state differs from the demo's, the check doesn't stop: it notes the place and replays on, back in
step once the demo's next checkpoint is loaded (the demo's own save there), so the report lists every stretch of the
demo that differs, not only the first. At the demo's end the other checks are made too (the details, the markers,
the log), leaving out only what lies in a stretch that was out of step.

A demo says each event choice its player took, and the replay takes those. If a click of the demo would land on
another choice in the replay (the event box's text can sit a little higher or lower from game to game), the demo's
choice still counts. The result then says how many choices were taken that way; the run is verified all the same,
because every state hash still has to match. Demos recorded before 0.71 don't say their choices: where one of them
goes out of step after an event, the replay tries FTL's other event text sizes, then the choices of the demo's log,
by itself.

**From the demo browser:** pick a demo and click VERIFY. A progress box shows while it runs, and Escape stops it. The
result shows in a notice, and the report is written beside the demo as `<demo>.verify.json`. A demo that isn't
verified, or couldn't be checked, also gets a folder in `reports`, as an out-of-step watch does: the demo, the game's
log and the check's report; REPORT in the notice opens it. With "VERIFY: a report folder always" in OPTIONS (off
unless you switch it on), a verified demo gets one too.

**From the command line:** start the game with `-verify`, the demo and, optionally, where to write the report:

```
FTLGame.exe -verify "C:\Demos\run.dem" "C:\Demos\run.verify.json"
```

On Linux, run `./FTLRewind -verify run.dem run.verify.json` in the game's folder. Without a report path, the report
goes beside the demo as `<demo>.verify.json`, and the log goes beside the report (`.log` in place of `.json`). On
Windows the game's window stays out of sight. On both systems the game uses a new folder of its own for the check (in
the temp folder; on Linux in your runtime folder, `$XDG_RUNTIME_DIR`, if there is one) and removes it after, so your
profiles and settings aren't touched. Several can run at once, and alongside a game you're playing. The exit code is:

| Code | Meaning |
|---|---|
| 0 | Verified |
| 1 | Not verified: the report says what differs and where (the first problem's tick and kind, each detail as the demo has it and as replayed) |
| 2 | Couldn't be checked: no such demo, not a demo, or one recorded with another game or a newer FTL: Rewind |
| 4 | Verified, but with `-hindsight` its run couldn't be written to FTL Hindsight's database (see [Exporting a run to FTL Hindsight](#exporting-a-run-to-ftl-hindsight)) |
| 5 | Not verified, and with `-hindsight-force` its run was written to FTL Hindsight's database all the same (see [Exporting a run to FTL Hindsight](#exporting-a-run-to-ftl-hindsight)) |

The report is JSON. `ok` and `summary` give the result, `first_problem` and `problems` what failed (each stretch
that went out of step is one entry, with the tick where it began), `meta` each
detail claimed and replayed, and `recorded_with` and `verified_with` the FTL: Rewind and FTL builds of each.
`replay` holds the counts, among them `choices_overruled`: the event choices taken as the demo says them where its
clicks would have picked otherwise.

## Exporting a run to FTL Hindsight

[FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight) (version 4.0) keeps a database of your runs: it reads
FTL's save once a second while you play and stores each beacon, store, fight and sector. FTL: Rewind can put a demo's
run into that database, as if Hindsight had followed it while it was played.

**From the demo browser:** pick a whole run's demo (not a fragment or a clip) and click HINDSIGHT. The first time, it
asks where FTL Hindsight is: its folder (the one with `config.ini`), its `data` folder, or the database file itself.
PASTE (or Ctrl+V) pastes a path you copied. The answer is kept, for your other profiles too, and FOLDER in the next
box changes it. Before anything
starts, a box names the database and says whether this demo's run is in it already, or whether a run there looks like
this one (the same ship, with the same seed or started within half an hour): a run Hindsight followed itself while you
played it would then be there twice. EXPORT starts.

The demo is then played through unseen, as VERIFY plays it, and checked the same way. Once a second of the run, as
Hindsight polls, the game writes the run's save and goes back to just before it, so the replay isn't changed (the
check's state hashes show that). Each save goes through FTL: Rewind's copies of Hindsight's own save reader and
tracker, into a database of the export's own. A progress box shows while it runs, and Escape stops it: nothing is
written then.

A verified demo's run is written at once. If the demo isn't verified, a box warns that its run didn't play as it
was recorded and asks: **FORCE EXPORT** writes the run all the same, as it played in the check (the stretches that
went another way included), with `(not verified)` in its comment; CANCEL writes nothing. The run is written in one
short step:

- FTL Hindsight's database must be one of version 4.0's (its structure 6), and it is never made: one that isn't there
  is refused. FTL Hindsight may stay open; the export waits up to 10 seconds while Hindsight writes.
- First, a backup of the whole database goes beside it, in Hindsight's `data` folder, named after the database and the
  time: `FTL_Hindsight_data backup 2026-12-04 21-30-05.db`. The newest 10 of these are kept.
- Then the run's rows go in after everything already there, in a single transaction: if anything fails on the way,
  the database stays as it was. Nothing already there is changed.
- With Hindsight's "backup save files" on, the run's beacon saves go into its saves folder too (never over a file
  there).

In Hindsight the run's comment is `FTL: Rewind demo <file>` (and the demo's own comment, if it has one), and its times
are the demo's: when it was recorded, plus the run's time. A run can go in once: a second export of the same demo is
refused.

If FTL Hindsight is open meanwhile, nothing goes wrong: the export waits while Hindsight writes, and Hindsight's own
tracking goes on as before. Its **Run Review** tab shows the new run within 15 seconds with **Auto Update UI** on (its
default), or when you click **Refresh Run List**. The **Global Statistics** tab doesn't refresh by itself: click its
**Apply Filters** to see the run counted there.

The demo may be checked twice in a row (the progress box starts from the beginning again and says why): a demo
recorded before 0.69 whose run unlocks a ship doesn't say whether its player already had that ship, and the run's
text can differ with it, so the check tries the other way too. Likewise a demo recorded before 0.70 doesn't say
whether FTL's **Dynamic Backgrounds** were off, which changed a run then at a nebula, a sun, a pulsar or an asteroid
field (since 0.70 that option changes only what is drawn). VERIFY does the same, and so does watching.

**From the command line:** add `-hindsight` and Hindsight's folder (or its data folder, or its database) to
`-verify`:

```
FTLGame.exe -verify "C:\Demos\run.dem" "C:\Demos\run.verify.json" -hindsight "C:\Games\FTL Hindsight"
```

The database's backup goes beside it here too. The report's `hindsight` entry says whether the run was written,
its number in the database, how many beacons and sectors it has, and the backup's path; exit code 4 means verified but
not written, and `hindsight.problem` says why. Add `-hindsight-force` to export the run of a demo that isn't verified
too: the exit code is then 5 (not verified, written) and the run's comment says `(not verified)`.

## Run trackers

A run tracker, such as FTL Hindsight, follows your run by reading FTL's saved run, `continue.sav`, while you play. It
does so beside FTL: Rewind as beside FTL itself, as long as it is pointed to the save of the profile you play:

| You play | The saved run |
|---|---|
| FTL's own profile (the first start's) | `Documents\My Games\FasterThanLight\continue.sav`: where a tracker looks anyway |
| A profile of FTL: Rewind's | `Documents\My Games\FTL-Rewind\profiles\<profile>\continue.sav` |

On Linux: `~/.local/share/FasterThanLight/continue.sav` and
`~/.local/share/FTL-Rewind/profiles/<profile>/continue.sav`.

**SHOW SAVE** in PROFILES opens the picked profile's folder, with the file marked while a run is saved there. After
SWITCH, point the tracker to the other profile's save. FTL Hindsight 4.0 was tested beside FTL: Rewind over whole runs;
other trackers read the same file, but weren't tested. Watching a demo never touches these files, so a tracker doesn't
take a demo for a run.

## Where things are

FTL: Rewind keeps its files in `Documents\My Games\FTL-Rewind\` (on Linux: `~/.local/share/FTL-Rewind/`):

| Folder | What's in it |
|---|---|
| `profiles\<profile>\` | A profile's progress and run in progress, in FTL's own formats |
| `demos\<profile>\` | A profile's demos; `fragments\` in it holds the fragments kept from REWIND and the clips |
| `external\` | Demos from elsewhere, any profile's to watch |
| `exports\` | Progress exported for FTL (EXPORT in PROFILES) |
| `backups\` | FTL's own profile's files, as they were before FTL: Rewind first played it |
| `custom_gamefiles\` | Your own game files (`<name>.dat`), listed in PROFILES, GAME FILES |
| `gamefiles.ini` | The default game file |
| `mods\` | Mods (`.ftl`, `.zip`), listed in PROFILES, MODS; `mods.ini` keeps their order and which are on |
| `stats\` | Runs' reports (REPORT in the demo browser), one `.html` file each |
| `reports\` | Out-of-step reports to send in, a folder each (the demo, the log and where it went out of step) |
| `profiles.ini` | The active profile, each profile's name and its FTL: Rewind options |

FTL's own folder (`Documents\My Games\FasterThanLight`, on Linux `~/.local/share/FasterThanLight`) is written only
while you play FTL's own profile, by the game as vanilla FTL writes it: FTL: Rewind puts none of its own files there.

Outside that folder: `rewind_log.txt`, the game's log, is in the game's folder (`FTLRewind`); a VERIFY report is
written beside its demo; and the backup of FTL Hindsight's database goes beside that database.
