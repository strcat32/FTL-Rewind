# Using FTL: Rewind

FTL: Rewind plays like FTL. This guide covers what it adds: recording, the demo browser, watching a demo, REWIND,
notes, profiles, cycle and tournament runs. [The README](../README.md) says how to install it.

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
  drone here". A line opens at the bottom of the screen: type the note and press Enter to keep it, or Escape to drop
  it. The game doesn't pause for it, so pause first if you want to. Each note shows at its moment when the demo is
  watched, is marked on the time line, and can be searched for in the demo browser. The key is one of FTL's controls
  (Options > Controls, "Write a demo note", on the second page). If F11 is already taken there, it is F10 or F12.
  Your own controls are never changed: if one of them has the note's key, the note's key is unbound instead, and you
  can bind it to a free key there.
- **The run timer:** OPTIONS in the demo browser can show the run's time at the top of the screen, to the
  millisecond, for speedruns, in steady digits that don't shift as they count. It counts the same way while you play
  and while you watch. While you play, the pause menu (Escape) has HIDE TIMER or SHOW TIMER under its buttons, to
  switch it without leaving the run. While you watch, T shows or hides it, and so does OPTIONS in the menu (Escape).
- **Cheat Engine's speedhack** is fine: it only changes how fast the game runs. The demo replays and verifies
  exactly, and the run's time is the game's own, not shortened by the speedhack. Changing the game's values with it
  (scrap, hull, crew) is another matter: a demo can't replay that, and it fails VERIFY.
- **Turning recording off:** OPTIONS in the demo browser, "Record every run".

Demos are saved in `Documents\My Games\FTL-Rewind\demos\<profile>\` as `.dem` files, named for when the run began,
the ship's type and the player: `2026-11-10_21-04-33_Kestrel-A_Ace.dem` (`unnamed` until a name is given). The game writes
them as it goes, so a crash loses little: at the next start, an unfinished demo is kept as far as it got. (On Linux,
FTL: Rewind's folder is `~/.local/share/FTL-Rewind/`: read it for `Documents\My Games\FTL-Rewind\` throughout.)

## The demo browser

**DEMOS** in the main menu opens the browser. **F9** in the main menu watches your newest demo at once.

- **The list:** each demo shows its date, play time, length, player, comment, ship, score, result, sector reached and
  whether the run was paused. Click a column's heading to sort by it, and click again to reverse the order. The
  checkboxes add more columns: the difficulty and the run's seed.
- **Searching:** the search field finds text in one column or in all of them. That includes each demo's whole
  comment, its notes and its file name.
- **Watching:** click a row to pick it, then click WATCH, click the row again, or press Enter. A demo that can't be
  watched here is grey and says why when you pick it: for example, one recorded with another version of FTL: Rewind.
- **FROM:** a list that drops down: all demos (ALL), the demos from elsewhere (EXTERNAL), this profile's, then the
  other profiles'. When the list mixes them, a PROFILE column says where each demo is from.
- **Demos from elsewhere:** put demos you download, or a friend's, into `Documents\My Games\FTL-Rewind\external`.
  Subfolders work too, for example one per player: the PROFILE column then shows `External/<subfolder>`. These demos
  belong to no profile, and any profile can watch them.
- **FRAGMENTS** and **CLIPS:** the second tab (Tab switches) lists the fragments you kept from REWIND, the third the
  clips you kept with CLIP, as ftlrewind.link lists them apart too: with the name and comment you gave them, the demo
  they came from, where in its run they begin, and how long they play.
- **OPTIONS:** in two parts. **Watching demos:** what you see (full sensors, the star map's full information, no
  player bar), the logging (the log panel, the input log, the clicks), seeks (quick seeks, how far a step goes, the
  report folder of VERIFY), the flow (the shimmering frame while you pause a demo) and what a demo skips or fast forwards by itself as
  it plays: idle stretches (5 seconds and more without a key or click and without a hit on either ship: a player
  without input isn't a game standing still, autofire and the enemy's weapons fire, asteroids strike; skipped from 5
  seconds in to just before the next input, or to 2 seconds before the next hit; the time the player spent in the
  game's pause menu counts as idle too), the ship's jump from beacon to beacon (until it has arrived: skipped, or
  played at the fast forward's speed when one is set), event
  boxes, the store, the ship's screens and the star map (fast forward:
  on to shortly before each of the player's decisions there, a choice, a purchase, a
  sale, an upgrade, which then plays, so you can follow them; past the rest after the last one), and the pauses (as
  if every order was given without one). Two lists under them set how the fast forward goes: **Fast forward**
  "Skipped at once" goes straight to each decision; "At 1x speed" (unless you change it) skips to shortly before it
  and shows the player's last moments before it at your speed; 2x, 4x, 8x and 16x play the demo at that speed
  meanwhile, so you see it go by. **Shown before each decision: (Max.)** is how much of the player's own play before
  each decision plays at your speed, at most: half a second to 10 seconds, 1 second unless you change it, less where
  the decision comes sooner than that. It is greyed while the fast forward skips at once. **Everything** there skips
  nothing: event boxes, the store, the ship's screens, the star map and the jumps play whole at the fast forward's
  speed, decisions and all. "Everything" and "At 1x speed" together would be no fast forward at all, so each is greyed
  while the other is picked. A moment you seek to, or
  stop a skip or a fast forward at with Space, is shown, not skipped. Most of these can be changed while watching
  too, from the menu (Escape). **Auxiliary info** while watching: **Weapon timing: shot flight progress** (beside each
  enemy weapon's charge bar, a second bar fills as its shot flies, until it reaches your shields; for your own shots,
  a flat bar over each of your weapon boxes; a weapon that fires several shots, a burst laser or a flak, fills the bar
  once for each shot in flight, each in a slightly different colour) and, with full sensors, the oxygen of each room
  below full, in percent at its bottom right, on both ships: green, through orange, to red where the crew lose health.
  Both are on unless you switch them off. **Step back and on** (under the seeks) is how far Left and Right and the
  player bar's two step buttons go: 1 frame, 10 frames, 1 second (unless you change it), 2 or 5 seconds; the
  buttons' labels say which (-1F, -10F, -1S, -2S, -5S). **Playing:** recording on or off, and the run timer (which
  shows while you watch too). **DEFAULTS** at the bottom puts every option back as it was at first.
- **VERIFY:** checks the picked demo (see "Verifying a demo" below). Escape stops the check.
- **HINDSIGHT:** puts the picked demo's run into FTL Hindsight's database (see "Exporting a run to FTL Hindsight"
  below). Windows and Linux; not in the web player.

A finished demo is never changed: nothing in the browser edits or rewrites it.

## Watching a demo

The demo plays exactly as the run was played, in real time. Your own mouse and keys don't reach the game while it
plays. These keys steer it:

| Key | What it does |
|---|---|
| Space | Pause or play |
| + and - (or Up and Down) | Faster or slower: 1/4x, 1/2x, 1x, 2x, 4x, 8x, 16x |
| . (period) | One tick on, while paused |
| Right, Left | A step on, a step back: one second, or what OPTIONS sets (1 or 10 frames, 2 or 5 seconds). Held down, it goes on step by step until you let go |
| Ctrl+Right, Ctrl+Left | The next or the previous beacon, as the ship arrives there |
| Home | Back to the start of the run |
| S | Skip the store or event box that is open, a pause, or an idle stretch |
| F | Switch between your view and full sensors |
| M | Switch the star map's full information on or off |
| O | Show or hide the rooms' oxygen numbers (with full sensors) |
| T | Show or hide the run timer (if the demo's run has one) |
| H | Slide the controls away or bring them back |
| B | Hide the controls entirely, or show them again (keys only meanwhile) |
| Enter | REWIND: take over and play on from here |
| C | CLIP: begin a clip here; again: end it and keep it |
| Escape | The menu: CONTINUE WATCHING, OPTIONS, MAIN MENU |

- **The controls** sit along the bottom of the screen: the previous beacon, play/pause, the next beacon, a step
  back and a step on (-1S and +1S; with another step in OPTIONS, -1F and +1F, -10F and +10F, -2S and +2S, -5S and
  +5S), the speed, SKIP, and the **time line**, with CLIP above them (see "Clips" below). Click anywhere on the time
  line to go to that moment. Stretches where
  nothing happened for ten seconds or more take almost no room on it; a thin mark stands for each. It also marks
  the beacons (white), stores (green), fights (a red band along the top), dives (red) and notes.
- **Seeking** runs the game ahead without drawing it, as fast as it goes, and shows how far it has got. It's silent
  meanwhile. Seeking back starts from the nearest saved moment before the target, so it usually takes a moment, not
  the whole run. With "Quick seeks" in OPTIONS (on unless you switch it off), a demo runs through once as it opens
  (about a minute per hour of play), and then every seek is quick; the controls show once it is done. Escape, a
  click or Space stops that pass early.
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
- **The menu button** (or Escape) shows the run's seed and difficulty, with three buttons: CONTINUE WATCHING closes
  the menu, OPTIONS changes how you watch on the spot (what you see, the logging, the paused frame, what is skipped
  or fast forwarded), and MAIN MENU leaves the demo.
- **Following the demo's input:** while the demo plays, the game's cursor shows where the recorded mouse was, with a
  ring where it clicked, and your own pointer is the small dot. Paused, there is one cursor, the game's, at your
  pointer (the dot over the controls). The log panel lists the run's choices, store visits, equipment, crew,
  upgrades and notes. With "Input log" in OPTIONS, it also lists every key, click and wheel turn as the demo plays
  them, those in what OPTIONS skip too. Its lines stay while the demo is paused, and windows opened over them cover
  them. The times on the controls and in the logs are the time line's: the run's
  time without the stretches where nothing happened.
- **The end:** at its last tick the demo stops, paused. Seek back, or leave with the menu's MAIN MENU.
- **Out of step:** every two seconds, the game being watched is checked against the demo. If they ever differ, the
  player goes there again by itself, from the demo's save before. If they differ again, it plays on, and a red OUT OF
  STEP notice says so: what you see may differ from the run until the demo's next checkpoint (two minutes apart) puts
  it back in step. REWIND waits until then. This shouldn't happen, so FTL: Rewind writes a report for its developers
  into the `reports` folder in its folder: the demo, the log and where it went out of step. REPORT in the notice
  opens it. Zip that folder and post it under [Client bug reports](https://github.com/strcat32/FTL-Rewind/discussions/categories/client-bug-reports)
  in the project's Discussions, with a few words on what you did while watching. What you post there is public, so
  here is what the folder holds (its `report.txt` says so too): the demo that was watched, whole (the run, its
  player's name, comment and notes; someone else's demo is theirs); and this
  game's log since it started: what FTL: Rewind did, the names of your profiles and of the demos you opened, the
  names, comments and notes you typed, and the run codes you entered (without a tournament code's personal part).
  The log writes folders as `<rewind>`, `<game>` and `<home>`, without your user name. Look through it first if you
  like.

## REWIND

REWIND lets you take over a demo at any moment and play on from there yourself. It's for trying a "what if": a
different choice at an event, another weapon, a jump you didn't take.

1. Pause the demo where you want to take over, then press **Enter** or click the **REWIND** button under the scrap
   count.
2. Play on as in a normal game: the demo's controls and log panel are gone meanwhile. F11 writes a note, as while
   recording: it goes into the fragment.
3. Press **Escape** or click REWIND again, or lose your ship. You're asked "Return to the demo at ...?", with the
   time where you took over:
   - **SAVE FRAGMENT** keeps what you played as a small demo of its own, with a name and a comment. It is listed
     under FRAGMENTS in the demo browser. Watched, it begins where you took over.
   - **RETURN** goes back to the demo, paused where you took over.
   - **PLAY ON** keeps playing.

Play after REWIND counts for nothing: it never changes your saves, scores, statistics, achievements or unlocked
ships.

## Clips

A clip keeps a stretch of a demo as a fragment of its own, to watch again or to share: a fight, a close call, a
store visit.

1. While watching, click **CLIP** above the controls (or press **C**) where the clip should begin. CLIP turns red and
   shows the clip's length; the time line marks it in red. The demo plays on, and you can pause and seek as usual.
2. Click CLIP (or press C) again where it should end. The demo pauses, and you're asked for the clip's name and a
   comment:
   - **KEEP** keeps it under CLIPS in the demo browser. Watched, it begins where you clicked CLIP first.
   - **DISCARD** drops it.
   - **BACK** (or Escape) goes on with the clip.

A clip is the demo's own play between your two clicks, whichever comes first. Leaving the demo before the second
click drops the clip (you're told when you leave). Your own play after REWIND isn't part of a clip: back at the
demo, the clip goes on.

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

Your profiles live in your Documents folder (on Linux, in `~/.local/share`), not in the game's: if you install FTL:
Rewind for another FTL build (say Steam updates you from 1.6.9 to 1.6.22), you go on with the same profiles and demos,
and a run saved for Continue in one build continues in the other, in the same demo, which then plays on either build.
Updating FTL: Rewind itself is different: a run saved for Continue goes on, but its demo is finished where it stands
and the rest of the run gets a demo of its own.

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

## Text fields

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

## Sharing demos

A demo is a single `.dem` file. Send it as it is: the other player puts it into their `external` folder and finds it
under FROM EXTERNAL in the demo browser. A demo plays on FTL 1.6.9, 1.6.14 and 1.6.22, GOG's 1.6.13, Epic's 1.6.12 and Linux's
1.6.13 alike, whichever of them recorded it, and in the language it was recorded in (yours comes back when you stop
watching). It plays with the version of FTL: Rewind that recorded it or a newer one, from 0.6 on; a demo of a newer
version than yours shows in the browser as one you can't watch until you update.

**Modded game data.** FTL: Rewind takes a mod manager's patched `ftl.dat` as long as it has all of FTL's own files:
a mod's images, sounds, music, fonts and translations are simply used, and such data plays everyone's demos. A mod
that changes the game's rules (the files in `data/`: blueprints, events, sectors, ships) plays by other rules: its
demos play only where the rules are the same mod's, and its runs don't count for tournaments or cycles.

**Whose demos to watch.** A demo holds the run's save files, and FTL itself loads them as the demo plays. FTL: Rewind
reads a demo within strict limits and, since 0.62, reads each save whole before FTL does: every count, name, room and
length in it must be one a run can have, or the demo doesn't play. That closes the ways a changed save crashed FTL
that were found; it can't promise that FTL's loader, which checks nothing itself, has no weakness left for a value
that looks valid. A demo from a stranger is far safer than a save file from a stranger, and still a file from a
stranger. Your own saves, profile and settings are never written while a demo plays.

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
| 4 | Verified, but with `-hindsight` its run couldn't be written to FTL Hindsight's database (see below) |

The report is JSON. `ok` and `summary` give the result, `first_problem` and `problems` what failed (each stretch
that went out of step is one entry, with the tick where it began), `meta` each
detail claimed and replayed, and `recorded_with` and `verified_with` the FTL: Rewind and FTL builds of each.

## Exporting a run to FTL Hindsight

[FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight) (version 4.0) keeps a database of your runs: it reads
FTL's save once a second while you play and stores each beacon, store, fight and sector. FTL: Rewind can put a demo's
run into that database, as if Hindsight had followed it while it was played.

**From the demo browser:** pick a whole run's demo (not a fragment or a clip) and click HINDSIGHT. The first time, it
asks where FTL Hindsight is: its folder (the one with `config.ini`), its `data` folder, or the database file itself.
PASTE (or Ctrl+V) pastes a path you copied. The answer is kept, and FOLDER in the next box changes it. Before anything starts, a box names the
database and says whether this demo's run is in it already, or whether a run there looks like this one (the same
ship, with the same seed or started within half an hour): a run Hindsight followed itself while you played it would
then be there twice. EXPORT starts.

The demo is then played through unseen, as VERIFY plays it, and checked the same way. Once a second of the run, as
Hindsight polls, the game writes the run's save and goes back to just before it, so the replay isn't changed (the
check's state hashes show that). Each save goes through FTL: Rewind's copies of Hindsight's own save reader and
tracker, into a database of the export's own. A progress box shows while it runs, and Escape stops it: nothing is
written then.

Only a verified demo's run is written, in one short step:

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
text can differ with it, so the check tries the other way too. VERIFY does the same.

**From the command line:** add `-hindsight` and Hindsight's folder (or its data folder, or its database) to
`-verify`:

```
FTLGame.exe -verify "C:\Demos\run.dem" "C:\Demos\run.verify.json" -hindsight "C:\Games\FTL Hindsight"
```

The database's backup goes beside it here too. The report's `hindsight` entry says whether the run was written,
its number in the database, how many beacons and sectors it has, and the backup's path; exit code 4 means verified but
not written, and `hindsight.problem` says why.

## Where things are

Everything FTL: Rewind writes is in `Documents\My Games\FTL-Rewind\` (on Linux: `~/.local/share/FTL-Rewind/`):

| Folder | What's in it |
|---|---|
| `profiles\<profile>\` | A profile's progress and run in progress, in FTL's own formats |
| `demos\<profile>\` | A profile's demos; `fragments\` in it holds the fragments kept from REWIND |
| `external\` | Demos from elsewhere, any profile's to watch |
| `exports\` | Progress exported for FTL (EXPORT in PROFILES) |
| `backups\` | FTL's own profile's files, as they were before FTL: Rewind first played it |
| `reports\` | Out-of-step reports to send in (the demo, the log and where it went out of step) |
| `profiles.ini` | The active profile, each profile's name and its FTL: Rewind options |

FTL's own folder (`Documents\My Games\FasterThanLight`, on Linux `~/.local/share/FasterThanLight`) is written only
while you play FTL's own profile, by the game as vanilla FTL writes it: FTL: Rewind puts none of its own files there.
