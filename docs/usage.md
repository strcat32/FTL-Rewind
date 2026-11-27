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
- **The run timer:** OPTIONS in the demo browser can show the run's time at the top of the screen, to the
  millisecond, for speedruns. It counts the same way while you play and while you watch.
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
- **FRAGMENTS:** the second tab (Tab switches) lists the fragments you kept from REWIND and the clips you kept with
  CLIP, with the name and comment you gave them, the demo they came from, where in its run they begin, and how long
  they play.
- **OPTIONS:** recording on or off, the run timer, and how demos start when you watch them: full sensors, the star
  map's full information, the log panel, the input log, the clicks, and quick seeks.
- **VERIFY:** checks the picked demo (see "Verifying a demo" below). Escape stops the check.

A finished demo is never changed: nothing in the browser edits or rewrites it.

## Watching a demo

The demo plays exactly as the run was played, in real time. Your own mouse and keys don't reach the game while it
plays. These keys steer it:

| Key | What it does |
|---|---|
| Space | Pause or play |
| + and - (or Up and Down) | Faster or slower: 1/4x, 1/2x, 1x, 2x, 4x, 8x, 16x |
| . (period) | One tick on, while paused |
| Ctrl+Right, Ctrl+Left | One second on, one second back |
| Right, Left | The next or the previous beacon |
| Home | Back to the start of the run |
| S | Skip the store or event box that is open, a pause, or an idle stretch |
| F | Switch between your view and full sensors |
| M | Switch the star map's full information on or off |
| H | Hide or show the controls |
| Enter | REWIND: take over and play on from here |
| C | CLIP: begin a clip here; again: end it and keep it |
| Escape | Leave the demo (asked first) |

- **The controls** sit along the bottom of the screen: the previous beacon, play/pause, the next beacon, one second
  back (-1S) and one second on (+1S), the speed, SKIP, and the **time line**, with CLIP above them (see "Clips" below). Click anywhere on the time
  line to go to that moment. Stretches where
  nothing happened for ten seconds or more take almost no room on it; a thin mark stands for each. It also marks
  the beacons (white), stores (green), fights (a red band along the top), dives (red) and notes.
- **Seeking** runs the game ahead without drawing it, as fast as it goes, and shows how far it has got. It's silent
  meanwhile. Seeking back starts from the nearest saved moment before the target, so it usually takes a moment, not
  the whole run. With "Quick seeks" in OPTIONS (on unless you switch it off), a demo runs through once as it opens
  (about a minute per hour of play), and then every seek is quick. Escape, a click or Space stops that pass early.
- **Clicks:** where the demo's player clicks, a ring springs out and fades: blue for the left button, orange for the
  right. "Clicks" in OPTIONS switches the rings off.
- **Full sensors:** the two buttons in the enemy window's header switch between what your sensors showed and the
  enemy ship's whole interior: its crew, rooms and power. This changes only what's drawn.
- **The star map:** FULL INFO shows every beacon's store, ship and distress signal, and names each hazard under its
  beacon: a sun, an ion storm, asteroids, a pulsar or anti-ship batteries. SECTOR MAP and BEACON MAP switch between
  the two maps.
- **Any sector's beacons:** on the sector map, click any sector, one the run never entered too, to see its beacon
  map as the run would have found it on entering it from where it is. BACK TO SECTOR goes back to the demo's own
  sector. The demo pauses for it, and playing on puts everything back as it was.
- **Looking around:** while the demo is paused, your mouse and keys reach the game again. Open the ship's screens,
  read tooltips, look at the crew. Everything you change that way is undone as soon as the demo plays on. SHIP opens
  the ship's screens even where the run had it switched off, to look at.
- **The menu button** shows the run's seed and difficulty, with two buttons only: MAIN MENU leaves the demo, and
  CONTINUE WATCHING closes the menu.
- **Following the demo's input:** the game's cursor shows where the recorded mouse was, with a ring where it clicked.
  Your own pointer is the small dot. The log panel lists the run's choices, store visits, equipment, crew, upgrades
  and notes. With "Input log" in OPTIONS, it also lists every key, click and wheel turn as the demo plays them.
- **The end:** at its last tick the demo stops, paused. Seek back, or press Escape to leave.
- **Out of step:** every two seconds, the game being watched is checked against the demo. If they ever differ, the
  player goes there again by itself, from the demo's save before. If they differ again, it plays on, and a red OUT OF
  STEP notice says so: what you see may differ from the run until the demo's next checkpoint (two minutes apart) puts
  it back in step. REWIND waits until then. This shouldn't happen, so FTL: Rewind writes a report for its developers
  into the `reports` folder in its folder: the demo, the log and where it went out of step. REPORT in the notice
  opens it. Zip that folder and post it under [Client bug reports](https://github.com/strcat32/FTL-Rewind/discussions/categories/client-bug-reports)
  in the project's Discussions, with a few words on what you did while watching. What you post there is public, so
  here is what the folder holds (its `report.txt` says so too): the demo that was watched, whole (the run, its
  player's name, comment and notes, and the progress it was played with; someone else's demo is theirs); and this
  game's log since it started: what FTL: Rewind did, the names of your profiles and of the demos you opened, the
  names, comments and notes you typed, and the run codes you entered (without a tournament code's personal part).
  The log writes folders as `<rewind>`, `<game>` and `<home>`, without your user name. Look through it first if you
  like.

## REWIND

REWIND lets you take over a demo at any moment and play on from there yourself. It's for trying a "what if": a
different choice at an event, another weapon, a jump you didn't take.

1. Pause the demo where you want to take over, then press **Enter** or click the **REWIND** button under the scrap
   count.
2. Play on as in a normal game. F11 writes a note, as while recording: it goes into the fragment.
3. Press **Escape** or click REWIND again. You're asked what to do:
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
   - **KEEP** keeps it under FRAGMENTS in the demo browser. Watched, it begins where you clicked CLIP first.
   - **DISCARD** drops it.
   - **BACK** (or Escape) goes on with the clip.

A clip is the demo's own play between your two clicks, whichever comes first. Leaving the demo before the second
click drops the clip (you're told when you leave). Your own play after REWIND isn't part of a clip: back at the
demo, the clip goes on.

## Profiles

**PROFILES** in the main menu manages your profiles. Each one has its own progress (unlocked ships, achievements,
scores), its own run in progress, its own FTL: Rewind options and its own demos. The game's settings (the screen, the
sound, the controls) are every profile's.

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

The first start offers to import your progress from FTL, or to start fresh.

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
under FROM EXTERNAL in the demo browser. A demo plays on FTL 1.6.9, 1.6.14 and 1.6.22 and on Linux's 1.6.13
alike, whichever of them recorded it, and in the language it was recorded in (yours comes back when you stop
watching). It plays with the version of FTL: Rewind that recorded it or a newer one, from 0.6 on; a demo of a newer
version than yours shows in the browser as one you can't watch until you update. A demo recorded with modded game
data (a mod manager's patched `ftl.dat`) plays only where the data is modded too.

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

**From the demo browser:** pick a demo and click VERIFY. A progress box shows while it runs, and Escape stops it. The
result shows in a notice, and the report is written beside the demo as `<demo>.verify.json`.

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

The report is JSON. `ok` and `summary` give the result, `first_problem` and `problems` what failed, `meta` each
detail claimed and replayed, and `recorded_with` and `verified_with` the FTL: Rewind and FTL builds of each.

## Where things are

Everything FTL: Rewind writes is in `Documents\My Games\FTL-Rewind\` (on Linux: `~/.local/share/FTL-Rewind/`):

| Folder | What's in it |
|---|---|
| `profiles\<profile>\` | A profile's progress and run in progress, in FTL's own formats |
| `demos\<profile>\` | A profile's demos; `fragments\` in it holds the fragments kept from REWIND |
| `external\` | Demos from elsewhere, any profile's to watch |
| `exports\` | Progress exported for FTL (EXPORT in PROFILES) |
| `reports\` | Out-of-step reports to send in (the demo, the log and where it went out of step) |
| `profiles.ini` | The active profile, each profile's name and its FTL: Rewind options |

FTL's own folder (`Documents\My Games\FasterThanLight`, on Linux `~/.local/share/FasterThanLight`) is never written
to.
