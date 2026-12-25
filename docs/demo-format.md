# The FTL: Rewind demo format, version 1

A demo (`.dem`) records one run of FTL: Faster Than Light as the input that played it. FTL: Rewind plays it back by
running the game again on the same input, from the same starting point. A run played over several sessions (saved and
continued later) is one demo: each session after the first starts by loading the save the session before left. This
document describes the file so that other tools can read it.

Chunks may be added to the format. A reader must skip chunks it doesn't know.

## Layout

```
header   "FTLRWD" (6 bytes), version (u16), flags (u16, 0)
chunk    tag (4 ASCII bytes), flags (u8), length (u32), payload (length bytes), CRC-32C (u32)
chunk    ...
chunk    "END ": the SHA-256 of everything before this chunk
```

- All integers are little-endian.
- **Chunk flags:** bit 0 set means the payload is compressed with zlib (RFC 1950). The payload then starts with the
  uncompressed length (u32), followed by the zlib stream. Other bits are 0. A writer compresses a chunk only where
  that makes it smaller; any chunk may be compressed.
- **CRC-32C:** the Castagnoli polynomial 0x1EDC6F41, reflected, with initial value and final XOR 0xFFFFFFFF. It is
  computed over the chunk's tag, flags, length and payload. CRC-32C of `123456789` is `e3069283`.
- **The end:** the last chunk is `END `. Its 32-byte payload is the SHA-256 of the file from the first byte of the
  header to the last byte before `END `. A demo without `END ` is unfinished (see "Recording" below).

- **Limits** (a reader refuses a file beyond them; since 0.61): the file 16 MB, a chunk's payload unpacked 4 MB, all
  chunks unpacked 32 MB, `HEAD` and `META` together 256 KB unpacked, 4096 pairs in a chunk, a save 1 MB. A compressed
  chunk unpacks to exactly the length it declares. `HEAD` and `META` come once each, and a key once in each (the
  demo site and VERIFY refuse a demo otherwise). Events run to tick 21,600,000 (100 hours) at most.
- **Saves** (`INIT`'s `save`; since 0.62): each is a save of FTL 1.6 (file format 11), whole, with nothing after it
  but the 40 bytes of seeds FTL: Rewind adds and, since 0.72, two blocks before them, each ending with its length and
  its mark: what FTL's save leaves out (`RWUS`: the power last given to each system, an asteroid field's numbers), then
  the dice of the sector's quests (`RWQS`). A player reads it through before FTL loads it and refuses the demo if
  a count, a name, a room or a length in it is none a run can have.

The checksums catch damage, and the SHA-256 catches a plain edit. Neither is a signature. What ties a demo's result
to its input is that playing the input produces that result, and the state hashes (`SYNC`) check that as it plays.

## Chunks

A chunk may appear more than once. In particular `INPT`, `SYNC`, `INDX` and `LOGS` come in many chunks, in the order
they were written, and each such chunk can be decoded on its own. The order in a finished demo: `HEAD`, `META`,
`INIT`, then `INPT`, `SYNC`, `INDX` and `LOGS` chunks interleaved, then `END `. A further `INIT` comes with each
later load of the run: each checkpoint (a save and load about every minute, see "Recording") and each continued
session, between the chunks around it.

| Tag | Content | Encoding |
|---|---|---|
| `HEAD` | What made the demo: the format, Rewind's version and build, the game, the platform, the tick rate | pairs |
| `META` | What the browser shows: start and end (UTC), seed, length in ticks, sessions, result | pairs |
| `INIT` | Where the run, a checkpoint or a session of it starts: the save it loads and the generators' seed | pairs, compressed when it holds a whole save |
| `INPT` | The input, as it reached the game | events, usually compressed |
| `SYNC` | State hashes, one every 120 ticks (none in an idle stretch once it is seen) | hashes |
| `INDX` | The time line's markers: sectors, beacons, dives, fights, stores, event boxes, pauses, sessions, the outcome, the speedrun timer | markers, usually compressed |
| `LOGS` | The annotation log: event choices, what was bought, sold, gained and lost, upgrades, the player's notes | log entries, compressed |

### Numbers

- **varint:** unsigned LEB128, 7 bits per byte, least significant group first; the high bit means "more follows".
- **zigzag:** a signed number `n` is stored as the varint `(n << 1) ^ (n >> 63)`.

### Pairs (`HEAD`, `META`, `INIT`)

A sequence of entries. Each entry is a key, then a value, and each of those is a varint length followed by that many
bytes. Keys are ASCII. Values are UTF-8 text unless a key says otherwise (`INIT`'s `save` is raw bytes).

Keys in format 1:
- `HEAD`:
  - `format` ("1");
  - `rewind` (Rewind's version, "0.6": a player plays demos of its own version and earlier ones back to 0.6, and
    shows a newer one's as one it can't play);
  - `build` (the commit Rewind was built from, for the record: a playback doesn't check it);
  - `game` (the FTL build that recorded it and the CRC-32C of its executable, for the record: "FTL 1.6.22
    (FTLGame.exe 0123abcd)", "FTL 1.6.13 (FTL.amd64 0123abcd)");
  - `rules` (what the demo needs of the game: "FTL 1.6", which FTL 1.6.9, 1.6.14 and 1.6.22 on Windows and Steam's
    1.6.13 on Linux all play by, so a demo recorded on one plays on the others; a playback and a continued run check
    it. A demo without it counts as "FTL 1.6" if its `game` begins "FTL 1.6.", and as that `game` otherwise);
  - `platform` (for the record: "windows-x86" or "linux-amd64");
  - `tick_rate` (60);
  - `data` (the game rules in `ftl.dat`: `vanilla` when they are FTL 1.6's own, else `content-` and the first 16
    hex digits of their fingerprint, the SHA-256 of `data/`'s files but the translations and `text_misc.xml`
    (`tools/data-files.py` defines it). Images, sound, music and fonts don't count: a mod of those plays FTL's own
    demos. Checked with `rules`: such a demo plays, and its run continues, only where the fingerprint is the same.
    A demo without it counts as `vanilla`; before 0.69 it said `vanilla` or `modded` (any change, by the file's
    size), and a `modded` demo plays on any modded rules).
- `META`:
  - `start` and `end` (ISO 8601, UTC);
  - `seed` (the first session's: the seed of Rewind's generators);
  - `run_seed` and `run_seed_picked` (the run's seed as the game shows it, which makes its sectors, and `1` if the
    player typed it into the hangar's seed box, `0` if the game drew it);
  - `ticks` (the demo's length: every tick from the first to the last, without the time between sessions. A player's
    time line and its clock are these ticks);
  - `sessions` (how many times the run was started or continued);
  - `result` (`victory`, `defeat`, `partial` for a run saved for Continue (the demo to its Save and Quit, written
    again when the run goes on; its `continue_save` is the CRC-32C of the save it waits for, `saves` how many saves
    it holds, `continue_owner` the mark of the profile that saved it, `continue_left` (since 0.72) when the player left
    it, in milliseconds since 1970 UTC), `abandoned` for a run given up for a new one,
    `split` for a run that went on in a demo of its own (continued after an update of Rewind: see `continues`),
    `closed` or `left` for one that ended without a save, `unfinished` for a journal recovered after a crash,
    `fragment` for a fragment (see Fragments); a browser shows Won, Lost, Given up, Went on, Left, Cut short and
    Rewind play, and nothing for a run that goes on. Beside it, how much of the run the demo holds: all of it
    (Complete), part of it (Partial: `begins` is `save`, or the result `unfinished`, `split` or `fragment`), or a run
    that goes on (In progress: `partial`); a complete won run's play time is its speedrun time);
  - `begins` (`save` for a demo that begins with a continued session: a run whose earlier sessions weren't recorded);
  - `continues` (with `begins` `save`: the file name of the demo of the run's earlier sessions, finished as `split`
    because another version of Rewind recorded it. Its `cycle_code` comes along);
  - `restarts` (how often FTL's Restart began a new run in this demo; `result`, `run_seed` and the timer are then
    the last run's);
  - `pauses` and `auto_pauses` (how often the player paused, and the game paused by itself); `paused` (`1` if the
    player paused at all: a paused run, as speedruns count them);
  - `speedhack` (`1` if the player used FTL: Rewind's speed keys in the run. A demo is its ticks and plays at normal
    speed, unless its watcher wants the run's own. Each change is in the log, `speed`. Since 0.70);
  - `game_file` and `game_file_sha` (the run was played with a custom game file: its name and the SHA-256 of the
    whole file. Without them: the game's own `ftl.dat`. For the record: what a demo needs of the data is HEAD's
    `data`. Since 0.70);
  - `game_mods` (the game file was made of mods in FTL: Rewind's MODS tab: each mod's file name and the first
    eight hex digits of its SHA-256, in the order they were applied, `; ` between them; at most 200 characters,
    then `+N more`. Since 0.70);
  - `timer_start` and `timer_stop` (the run's timer: the tick the player took Continue in the run's first box, the
    mission briefing at the first beacon, where a run's time begins, the hangar's not counted; and the tick the
    flagship began to break apart or, since 0.72, the run was lost. See "The run's time"). Since 0.72 `timer_start` is
    0 in a demo that `begins` with a `save`;
  - `timer_started` and `timer_stopped` (since 0.72: the time by the computer's clock, ISO 8601, UTC, at those two ticks.
    Between them is the run's time, if nobody set the clock. The demo site doesn't compare the two);
  - `clock_back` (since 0.72: the computer's clock was set back while the run stayed saved, by so many milliseconds. The
    time between the two sessions isn't known then, and not in `timer_away`);
  - `timer_away` (since 0.72: the run's time the demo has no ticks for, in ticks: its `away` markers added up);
  - `timer_before` (since 0.72, with `continues`: how much of `timer_away` is the run's time before this demo, the time
    the run stayed saved between the two included);
  - `demo_ticks` (before 0.72: the length without idle stretches. No longer written or read);
  - `notes` (the player's notes, as in `LOGS`, a line each: for a browser to search);
  - `note_ticks` (since 0.70: the tick each of those notes was written at, a line each, in the same order);
  - `player` and `comment` (the player's name and their comment, UTF-8, the comment of several lines: asked for at
    the end of a won or lost run, while the demo is still being recorded, and for a run given up as it is given up
    (its demo, just finished, is then kept with them or deleted). A finished demo is final: Rewind never writes it
    again after that);
  - the run as it was last seen: `difficulty`, `advanced_edition`, `ship` (its blueprint), `ship_name` (the name the
    player gave it in the hangar, UTF-8), `sector`, `score` (FTL's score for it so far, as the game works
    it out: ships beaten, beacons explored and scrap collected, by the difficulty);
  - `cycle_code`: the code of a cycle run or a tournament run, as the demo server ftlrewind.link gives it out and
    writes it (`XXXX-XXXX-XXXXX` or `XXXXX-XXXXX-XXXXX-XXXXX`, upper case), when the player entered it in the hangar
    (RUN CODE) and the run began as it says: the ship and layout, the difficulty, Advanced Edition and the seed typed
    into the seed box. The code also says whether pausing is allowed; the server checks the demo against it. Its
    format is below, under "Cycle codes". The ship may be one the profile hasn't unlocked (the player is asked
    first): the run is with it, the profile doesn't get it. A run started after the hangar was changed (the player is
    asked first) has no `cycle_code`. FTL's Restart keeps it: the new run has the same ship, settings and seed;
  - `pausing_off` (`1`): a no-pause run of a code whose player switched pausing off in the hangar: the pause
    key did nothing, nor did the window losing its focus (FTL's own pause there, which counts as the player's);
  - the run's summary (`summary` and the keys under "The run's summary" below).
- `INIT`:
  - `tick` (where it applies);
  - `seed`;
  - `load` and `save`: the save's number in the demo (from 0, in order) and the save file's bytes, as the game loaded
    them: the run's start (save 0), each checkpoint's and each continued session's. A save after another of the same
    recording comes instead as `save_from` (the number of the save before), `save_size` (its bytes) and `save_delta`:
    zlib's stream of it with that save's last 32 KB (zlib's window; all of it, as saves are smaller) as its
    dictionary (about 250 bytes instead of 1.5 KB).

### Events (`INPT`)

The game runs in fixed ticks of 1/60 s. Input is recorded where it enters the game: the calls of the game's input
handlers. Coordinates are game coordinates (the game's 1280 x 720 screen), whatever the window's size.

An `INPT` chunk is the tick of its first event (varint), then for each event:
- the ticks since the event before it (varint; 0 for the first);
- the kind (one byte, below);
- the number of arguments (varint, at most 7);
- the arguments (zigzag each).

For a mouse move (`MM`), the first two arguments are the change from the chunk's previous move (or from 0, 0 for the
chunk's first move). The third and fourth are their own value minus that change; a reader adds it back.

An event belongs before its tick: a playback delivers every event of tick *n*, in order, before running tick *n*.

| Code | Name | Arguments |
|---|---|---|
| 0 | `KD` | key down: key code (SDL 1.2 key codes, as FTL uses them) |
| 1 | `KU` | key up: key code |
| 2 | `MM` | mouse move: x, y, x motion, y motion, then three button states (left, right, middle; 0 or 1) |
| 3 | `LD` | left button down: x, y |
| 4 | `LU` | left button up: x, y |
| 5 | `RD` | right button down: x, y |
| 6 | `RU` | right button up: x, y |
| 7 | `MD` | middle button down: x, y |
| 8 | `MU` | middle button up: x, y |
| 9 | `WH` | wheel: up, down (0 or 1 each) |
| 10 | `TI` | text input: a character |
| 11 | `TE` | text event: 0 confirm, 1 cancel, 3 backspace, ... |
| 12 | `FO` | the window got the focus |
| 13 | `BL` | the window lost the focus |
| 14 | `MOD` | modifier keys as the game sees them: shift, ctrl (0 or 1 each) |
| 15 | `SEED` | the generators are seeded: seed |
| 16 | `HANGAR` | the hangar opens |
| 17 | `START` | the run starts (the hangar's Start) |
| 18 | `END` | the recording ends: a demo's playback ends at its tick (the ticks after the last input, such as a game over screen, play too) |
| 19 | `OPT` | the options in force: difficulty (0 easy, 1 normal, 2 hard), Advanced Edition (0, 1), dialog keys (0, 1, 2), language (index: en, de, es, fr, it, pl, pt, ru, ja, zh-Hans; -1 other). Since 0.71 two more: FTL's event text size (the size of the event box's text, which FTL's hotkeys change: it decides where the choices sit), and 1: from here on the demo says each event choice (`CH`) |
| 20 | `HK` | a hotkey: list, index, key code (one per hotkey, in the game's order: FTL's four lists; before 0.70 with Rewind's note key at the end of the second) |
| 21 | `LOAD` | Continue: save number, seed, and since 0.72 a third number: 1 where the load is the recorder's own (the run's start, a checkpoint), 0 where it is the player's Continue, plus 2 (always, in a released version): the demo's saves have the `RWUS` block. The generators are seeded, then the game loads that save (`INIT`) |
| 22 | `LEAVE` | the game was closed during the run, after saving it; a playback goes to the main menu there. With the argument 1: a checkpoint (the recorder's Main Menu command); the `LOAD` that follows loads its save. With the argument 2 (0.70 and later): the game crashed there (a journal recovered, see Recording); the `LOAD` that follows loads the run's last save before it, which a playback's own game made too, not the one its Main Menu command makes there |
| 23 | | not used |
| 24 | `FPAUSE` | the pause the window's focus made (FTL pauses when its window loses the focus, and puts the pause back as it was when it gets it again): paused, an auto pause (the game's `CommandGui::SetPaused`). The watching player's own focus doesn't count |
| 25 | `CON` | whether FTL's debug console (its cheat commands) was there: 0 or 1. FTL: Rewind records 0 |
| 26 | `FRZ` | an idle stretch frozen from this tick: the game's loop stands still, its ticks counting on, until the next input event; a playback stands still there too. Since 0.72 also the time the game ran no ticks in (see "The run's time") |
| 27 | `CH` | the event choice the game took in this tick: its number, from 0. Since 0.71. From the first `OPT` that says so, a playback takes these choices and no other: a click or key that would pick another one there, or one where the demo has none, picks nothing. In a demo of before, the choices are in its log (`LOGS`, one tick later) |

A demo starts at its run's first beacon, once the player has taken the first message's choice (the mission briefing,
where the run's time begins: `timer_start` is 0): with `MOD`, `OPT`, the `HK` events and `CON`, then `LOAD` of save 0, all at
tick 0. The recorder saved the run there and loaded it again in place, as FTL's Main Menu command and Continue do it;
a playback loads the same save at the main menu, as a Continue does. Neither the hangar nor the player's profile is in
the demo. A playback applies the options and hotkeys while it plays and puts the player's own back afterwards.

A run plays the same whatever its player's profile holds (unlocked ships, achievements, scores), so a demo plays the
same for everyone. FTL itself asks the profile in two places of a run: a Kestrel arriving at a beacon of sector 5
unlocks the Engi cruiser, and an event with `<unlockShip>` unlocks its ship, unless the profile has it, and where it
unlocks one it adds a line saying so to the event's text. Since 0.69 FTL: Rewind takes that line off again before the
event's box is made (the ship is unlocked, and FTL's notice shows), and a playback has every ship unlocked while it
plays and earns no achievements. A demo of before 0.69 has the line where its player didn't have the ship: where its
playback differs from the recording close after such a place, it is played again from a save with that ship locked
until the run unlocks it.

Checkpoints: at most every minute of the demo (up to 0.721 every two), at a moment FTL saved the run itself (a beacon
reached, an event's end) and once the game is calm (no window, message or enemy, not paused, not jumping, and since
0.72 nobody of the crew dying), the recorder saves the run and loads it again in place, unseen and silent: `LEAVE 1`
where it takes FTL's Main Menu command, then `LOAD` of that save a few ticks later. A playback does the same there; a
seek goes from the last load before its target (through the main menu, with that save) instead of from the run's start.
Every `LOAD` of a demo is such a point.

FTL deletes the save it loads, and makes a quest's event anew. Since 0.72 it does so only at the player's Continue: at
a load of the recorder's own the save stays (a run that crashes before FTL's next save goes on from it) and quests keep
their events and their beacons' stores. Such a load also keeps what FTL's save leaves out, so a checkpoint changes
nothing in the game: the power of a system under ion damage, the power a broken system gets back once it is repaired,
how an asteroid field throws its asteroids, and the achievements' counts (a nebula isn't counted again). A playback does
the same, with its own save file, where the `LOAD` says so.

A load makes the sector's map again from its seed: FTL's save holds only the beacons' stores and ships, and the rest
of their events comes from what the making reads at that moment (the event generator's lists, the crew names given
out, the background on screen), which a run changes as it goes. Rewind makes every sector's map from those as the
game's start-up left them, the first time and at every load, so a checkpoint's load gives back the map the player
saw.

Since 0.71 every load also starts from FTL's world as a new game has it. A run leaves a great deal in FTL's map,
space, screens and Flagship that no save holds and no load sets again (how often the Flagship's power surge came,
the asteroids' state, where the boss stood...). Before a load Rewind takes these down and makes them anew, with
FTL's own clean-up and start-up code, so a load gives the same game whatever was played, watched or verified in
that game before. Only the event text size goes on (`OPT` says it). A demo recorded before 0.71 went on in its run's
world at its checkpoints, and its playback does the same there; it starts from a new world at its first load, after
a `LEAVE` that closed the game, and at a seek.

A continued session starts with `MOD`, `OPT`, the `HK` events, `CON` and `LOAD`, all at the tick after the one the session
before stopped at: ticks run on across sessions, without the time spent in between (an `away` marker says it). A playback reaches that point at
the main menu (where the player left the run, Save and Quit included: a playback never closes the game) and
continues from there as the player did.

### Markers (`INDX`) and the annotation log (`LOGS`)

Both are worked out from the game's state after each tick, so a playback can work them out again. An `INDX` chunk is
the tick of its first marker (varint), then for each marker: the ticks since the one before (varint), the kind (one
byte) and a value (zigzag). A `LOGS` chunk is the same, with a text after the value (varint length, then UTF-8).
A tick here is the number of ticks run when it was seen, as for `SYNC`.

| Code | Marker | Value |
|---|---|---|
| 0 | `sector` | the sector's number, from 1 (also where a run or session begins) |
| 1 | `beacon` | the beacon's index in the sector's map (also where a run or session begins) |
| 2 | `fight` | 1 a fight begins, 0 it ends (an enemy ship that is hostile and not destroyed) |
| 3 | `store` | 1 a store opens, 0 it closes |
| 4 | `event` | an event box opens: its number of choices |
| 5 | `pause` | 1 the player paused, 2 the game paused by itself, 0 it runs again |
| 6 | `session` | a continued session begins: the number of the save it loaded |
| 7 | `outcome` | the game over screen: 1 victory, 0 defeat |
| 8 | `timer` | the run's timer: 1 starts, 0 stops (the flagship breaks apart; since 0.72 also where the run is lost) |
| 9 | `restart` | FTL's Restart began a new run with the same ship, in the same demo: the restart's number |
| 10 | `idle` | an idle stretch: more than 0, it has been seen, and began that many ticks before; 0, it ends |
| 11 | `dive` | 1: the beacon just reached (its `beacon` marker comes first) is rebel-controlled as the ship arrives, a beacon the fleet took in that jump included; being caught by the fleet while waiting isn't a dive, nor is a jump to the flagship's beacon in the last sector (following it) |
| 12 | `away` | time of the run the demo has no ticks for, in ticks: the player was away from the run here (since 0.72) |

An idle stretch is at least 600 ticks (10 s) of a run without any of the player's input (keys, the mouse's moves
and buttons, the wheel, text, the window's focus) and without a change in the game: the recorder compares the state
hash without its generators (`SYNC` below) every 30 ticks, so a stretch ends at the input that ends it, or at the
first comparison that sees a change. A session's end ends it too. A paused game without input is idle; so is one left
running where nothing moves, charges, burns or fights. A player shows these stretches
grey on its time line and can skip them; they are as long there as they were (before 0.72 they were left out of it).
An idle stretch is also frozen (`FRZ`) once it is seen while the game is paused, or once it has lasted a minute
while it runs: from there to the player's next input the game's loop doesn't run, though the ticks count on (the
run's time and the timer go on as they would). A playback does the same, so a seek through an idle stretch costs next to
nothing.

### The run's time

The run's time (the speedrun time; the in-game timer and "play time" show it) is real time: from the player's Continue
in the mission briefing to the tick the flagship begins to break apart, the tick the run is lost in, or else the demo's
last tick. Pauses, menus, idling, Alt+Tab, a sleeping computer and the time between sessions all count.

    run's time = (timer_stop, or ticks) - timer_start + timer_away

The demo's length is `ticks`: what a playback takes at normal speed. It goes on past the run's end (the explosion, the
game over screen), but stands still while the box for the demo's name is open.

Since 0.72 the time the game ran no ticks in is kept:

- **In a session** (full screen left with Alt+Tab, the computer asleep, the window dragged, a long hitch): once it adds
  up to a second it goes into the demo as a frozen stretch, a `FRZ` and a `MOD` that many ticks later. The run stands
  still there, recorded and played back alike. One of ten seconds or more has its `idle` markers.
- **Between sessions** (from Save and Quit, the main menu or a crash to the next Continue, by the computer's clock): an
  `away` marker at the session's first tick. So is the rest of a second that was lost as a session ended.
- **In a demo that goes on from another** (`continues`): an `away` marker at tick 0 with the run's time up to there.

The speed keys don't shorten the run's time: every tick counts a 60th of a second, at whatever speed it was played.

A demo of before 0.72 has none of this: its run's time is its ticks, and one that was lost has no `timer_stop`. Read
its `outcome` marker instead.

| Code | Entry | Value | Text |
|---|---|---|---|
| 0 | `choice` | the choice's number, from 1 | the event's text (its first 160 bytes; since 0.72 a longer one ends with the last whole word in them and `...`), a line break, the choice's text |
| 1 | `bought` | the scrap it cost | what: `weapon`, `drone` or `augment` and its blueprint name (`weapon LASER_BURST_3`; `item` for a blueprint of another kind), `crew <species> <name>`, `system <name>`, or supplies (`fuel 2`). Demos of before 0.55 have the blueprint name alone |
| 2 | `sold` | the scrap it brought | as for `bought` |
| 3 | `gained` | 0 | as for `bought`, away from a store |
| 4 | `lost` | 0 | as for `bought`. A crew member: gone otherwise than below (an event's). Demos of before 0.55: any crew member gone, a boarder beamed to the enemy's ship among them |
| 5 | `upgraded` | the new level | a system's name, or `reactor` |
| 6 | `note` | the tick its box opened (the entry's own tick is when it was saved, so the log keeps its order) | the player's note |
| 7 | `died` | 0 | `crew <species> <name>`: dead, aboard or boarding the enemy's ship (gone with that ship too; a boarder not back by the next beacon). Since 0.55 |
| 8 | `dismissed` | 0 | `crew <species> <name>`: sent away in the crew screen. Since 0.72 (from 0.55 to 0.71 such a crew member is a `died`, and `dismissed` is only written for a renamed one: see `renamed`) |
| 9 | `cloned` | 0 | `crew <species> <name>`: back from the clone bay after a `died`. Since 0.55 (before: `gained`) |
| 10 | `speed` | what happened | the speed keys: 1 a speed switched on, 2 switched off, 3 a held key pushed, 4 let go (since 0.71). The text, since 0.72: the speed the key has, its number (1 to 8; 0: speed up, speed down) and the game's speed from there on (`4 2 4`: key 2, a toggle, at 4x, on; `2 1 4`, let go: key 1's 2x ends, the 4x switched on goes on). A session begins at 1x. Before 0.72: empty. 0: 0.70's one entry per stretch, "used from here on" |
| 11 | `renamed` | 0 | `crew <species> <name>`, a line break, the new name: a crew member renamed in the crew screen. Since 0.72 (before: one `gained` and one `dismissed` of the same species in the same tick) |
| 12 | `left` | 0 | as for `bought`: an item that waited over capacity, left behind. Since 0.72 (before: `lost`) |
| 13 | `offered` | how many things | a store's things, as it is first opened at a beacon, a line each: `<what it is> <blueprint> <price>`, what it is as for `bought`, a crew member by the species alone (`crew engi 50`), a system by its name (`system cloaking 150`). Not the fuel, missiles, drone parts and repairs every store has. Since 0.72 |
| 14 | `fought` | the player's hull lost in it | a fight, where it ends: the enemy ship's blueprint, a line break, then how it ended and its length in ticks: `destroyed`, `crew` (the enemy's crew killed), `fled` (the player jumped away), `escaped` (the enemy got away), `peace` (it stopped being an enemy), `lost`. One that goes on from a run's save counts from there. Since 0.72; up to 0.721 a fight left by a jump to the next sector has a second entry, `fled` with no hull lost, for the two seconds until the ship arrives |
| 15 | `shots` | 1: a fight's, as it ends; 0: what came outside of one | the shots of both sides, a line for each weapon: `<at whom> <whose> <blueprint> <shots> <missed> <shield> <hit> <rolled> <evaded> <chance> <spread> <hull> <systems>`. At whom: 0 the player's ship, 1 the enemy's. Whose: 0 the player's, 1 the enemy's, 2 nobody's (`ASTEROID`, `BATTERY`), 3 no shot (`-`: fires, boarders, events). `missed`, `shield` and `hit`: where the shots ended up (flew by, stopped by the shield, on the ship). `rolled`: those that the evasion decided on (not beams, not flak gone wide); `evaded`: those of them that missed; `chance`: the sum of their chances to hit in percent (100 less the evasion in that moment); `spread`: the sum of chance times the rest of 100. `hull` and `systems`: the damage done. Since 0.73 |
| 16 | `moment` | what: 1 hull, 2 crew, 3 one crew member, 4 systems, 5 the enemy's jump | a close call of a fight, written as the fight ends: how many ticks before this entry it was, a line break, then for the hull `<lowest> <whole>`, the crew `<alive> <of> <percent of their health> <air or fight>`, a member `<lowest> <whole> <air or fight> <species> <name>`, the systems `<damaged> <of> <their names, by commas>`, the jump the tenths of a second that were left. Since 0.73 |
| 17 | `gave` | 0 | after a `choice`: the event whose box it was, by its name in the game's data (`-`: it has none), a line break, and what it brought or took in numbers, those that aren't 0: `scrap=23 fuel=2 missiles=1 drones=1 hull=-5 fleet=1 boarders=4 map=1 quest=1`. `fleet`: the jumps the Rebel fleet gains (less than 0: loses). `map`: the sector's map shown; `quest`: a quest marked on it. Crew and things have their own entries. What the chosen event pays is in it too where that has no box of its own. Since 0.73 |

Texts are in the game's language when recorded (`OPT`); names are the game's blueprint names.

### The run's summary (`META`)

What a reader would otherwise work out from the whole demo, in `META`, so that one chunk at the start of the file is
enough (the demo server reads only that). It is written whenever `META` is: at the run's end, and in a partial demo
for the run as far as it went. After FTL's Restart it is the last run's, as `result` and the timer are. Fragments and
unfinished demos (a journal recovered after a crash) have none. Values are text, numbers in decimal; a list is comma
separated without spaces, a map `key=value` pairs likewise; names are the game's blueprint names, as in `LOGS`. A key
the run has nothing for is empty or left out.

The counts, the sector times, the items and the upgrades are worked out from the run's markers and log (above) by
the rules below, so a reader of a demo's `INDX` and `LOGS` gets the same; the rest is seen in the game as the run
goes, or is the ship as the run's last tick left it.

| Key | Value |
|---|---|
| `summary` | `1`: the version of this set of keys |
| `beacons_explored`, `ships_defeated`, `scrap_collected`, `crew_hired` | FTL's own counters for the run, as its game over screen shows them |
| `jumps` | beacons reached after the run's first: `beacon` markers whose value changes, a sector's first beacon included but not the run's (a run's or session's first markers name its sector and beacon again, which isn't a change). At a change of sector there are two markers: one in the `sector` marker's own tick, which names none of the new sector's beacons (the ship is still on its way), and about two seconds later the one it arrives at. The first isn't counted: see `jumps_rule` |
| `jumps_rule` | `2`: `jumps` and `sector_jumps` are counted as said here. Without this key (0.721 and before) both markers of a change of sector were counted: `jumps` is one too many for every sector after the first in `sector_ticks`, and so is each of those sectors' number in `sector_jumps` |
| `fights` | `fight` markers going from 0 to 1 |
| `dives` | `dive` markers |
| `dives_won`, `dives_fled`, `dives_lost` | how dives ended: a fight at the beacon (on as the ship arrived, or begun there) that was over when the ship left it (by a jump or into a new sector); the ship left during the fight; the run was lost there (`outcome` 0). A dive without a fight, or one the demo ends in, is none of them |
| `dive_streak` | the most dives one after another: beacons reached in a row that were all dives (a new sector ends a streak) |
| `stores` | store visits: a `store` marker going from 0 to 1 at a beacon (sector and beacon) where none was counted yet; opening the same store again doesn't count |
| `events` | `event` markers (event boxes opened) |
| `choices` | `choice` log entries |
| `paused_fight`, `paused_calm` | the ticks the player had the game paused (`pause` 1), during fights and outside them. Since 0.72 |
| `scrap_spent`, `scrap_sold` | the `bought` and `sold` entries' scrap, once per tick (things bought in one tick share that tick's scrap, so the tick's largest value counts). Stores alone: what upgrades and events took is in the `sector_spent_` lists |
| `crew_gained`, `crew_lost` | the entries whose text begins with `crew `: `bought` or `gained`; `lost`, `died` or `dismissed`, less the `cloned` (lost for good). The starting crew isn't counted |
| `sector_ticks` | where each sector began, in ticks from the run's timer start (its first `timer` 1 marker, else its first marker; 0 for a sector seen before it): `0,45662,80897,...` |
| `sector_types` | each sector's blueprint name, in the same order: `CIVILIAN_SECTOR,ENGI_SECTOR,...` |
| `sector_scrap` | FTL's scrap collected in each sector (stores and sales don't count), in the same order |
| `sector_spent_upgrades`, `sector_spent_reactor` | the scrap the upgrade screen took in each sector for systems and subsystems, and for the reactor's power (levels undone before the screens closed don't count) |
| `sector_spent_systems`, `sector_spent_equipment`, `sector_spent_crew`, `sector_spent_supplies`, `sector_spent_repair` | the scrap paid in stores in each sector, by what a purchase brought: a new system; weapons, drones, augments (cargo included); crew; fuel, missiles and drone parts; hull repairs. Together they are `scrap_spent` |
| `sector_spent_events` | the scrap gone in each sector while an event's box was open (an event's choice: paying pirates, say) |
| `sector_sold` | the scrap from sales in each sector; together `scrap_sold` (before 0.72 an event's scrap reward was counted here too, where its store opened in the same tick) |
| `sector_jumps`, `sector_fights`, `sector_dives` | `jumps`, `fights` and `dives` by the sector they happened in (a jump to a new sector counts in that sector) |
| `sector_hull` | the hull when each sector was left; for the last sector, at the end |
| `sector_hull_low` | the lowest hull of each sector. Since 0.72 |
| `sector_ceiling` | the map ceiling of each sector: all the scrap its map held as the run arrived, every beacon together (a fight's reward as it is on average). Empty for a sector the demo doesn't begin in. Since 0.73 |
| `systems_start` | every system the ship had as the run (or the demo, if it begins with a `save`) began and its level, and the reactor's power: `shields=2,engines=2,...,reactor=8`. Since 0.72 |
| `levels` | each change of one of them since, and when, in ticks from the timer's start as `sector_ticks`: `52310 shields=3,52310 reactor=9,...`. A system bought has the level it came with, one that is gone 0 (a clone bay takes the medbay's place). Since 0.72 |
| `hull`, `hull_max` | the hull at the end, and its maximum |
| `scrap`, `fuel`, `missiles`, `drone_parts`, `reactor` | what the ship had at the end; the reactor's power |
| `systems` | every system the ship has at the end and its level, in the ship's order: `shields=4,engines=3,...` |
| `weapons`, `drones`, `cargo` | at the end, in the order of their slots |
| `augments` | at the end, in name order (as the game keeps them) |
| `crew` | the crew's species at the end, in the ship's order: `human,engi,mantis` |
| `equipment` | every weapon, drone and augment the ship held at any moment of the run, the starting ones included, each once, in name order |
| `items` | a line each (separated by a line break) for every `bought`, `sold`, `gained`, `lost`, `died`, `dismissed`, `cloned`, `renamed` and `left` entry, in order: `<sector> <kind> <scrap> <name>`, the scrap as the entry's value (0 away from stores), the name as its text (`2 bought 30 weapon LASER_BURST_1`, `3 gained 0 crew engi Oni`, `4 bought 9 fuel 3`, `5 renamed 0 crew human Mannis -> Bob`) |
| `offers` | a line for every store visited (`offered`, once a beacon): `<sector> <thing>;<thing>;...`, each as in the log (`3 weapon LASER_BURST_3 65;crew engi 50;system cloaking 150`). Since 0.72 |
| `enemies` | a line for every `fought` entry, in order: `<sector> <how it ended> <hull lost> <ticks> <the enemy's blueprint>` (`2 destroyed 4 1830 REBEL_FAT`). Since 0.72; up to 0.721 a fight left by a jump to the next sector stands under that one |
| `upgrades` | the highest level each system (or `reactor`) was upgraded to, from the `upgraded` entries, in name order |
| `death` | a lost run: `hull` (the ship was destroyed) or `crew` (the crew died); none when the flagship reached the base |
| `killer` | a lost run with a ship fighting it in its last tick: that ship's blueprint |
| `flagship_phase` | the flagship's highest phase fought (1 to 3), 0 if it was never met |

The `sector_` lists are in the order of `sector_ticks`, one number a sector, 0 for nothing. A demo that begins with a
continued session (`begins` `save`) has its sector lists from the sector it began in, counting what it saw of that
sector.

### Cycle codes

A cycle run's code (`cycle_code`), version 1: 13 characters of Crockford's base32 (`0`-`9`, `A`-`Z` without `I`, `L`,
`O`, `U`), shown as `XXXX-XXXX-XXXXX`. Read in any case, without dashes and spaces, `O` as `0`, `I` and `L` as `1`.
The 13 characters are 65 bits: 8 bytes from the most significant bit, then a 0 bit.

| Byte | Content |
|---|---|
| 0 | bits 7-5: the version, `001`; bit 4: no pause (1: pausing isn't allowed); bits 3-2: the difficulty (0 easy, 1 normal, 2 hard); bit 1: Advanced Edition; bit 0: 0 |
| 1 | the ship, 0-27: Kestrel A, B, C, Engi A, B, C, Federation, Zoltan, Mantis, Slug, Rock, Stealth (A, B, C each), Lanius A, B, Crystal A, B (`PLAYER_SHIP_HARD`, `PLAYER_SHIP_HARD_2`, ...) |
| 2-5 | the seed, unsigned, big-endian |
| 6-7 | the low 16 bits of the CRC-32C of bytes 0-5, big-endian |

For example, no pause, Hard, Advanced Edition, Kestrel B, seed 123456789: `780G-EPYD-2QHZP`.

A tournament run's code, version 2: 20 characters of the same alphabet, read the same way, shown as
`XXXXX-XXXXX-XXXXX-XXXXX`. They are 100 bits: 12 bytes from the most significant bit, then four 0 bits. The code is
the player's own: the server gives each request its token, and takes the run's demo only from the player it gave the
code to.

| Byte | Content |
|---|---|
| 0 | as version 1's, with the version `010` |
| 1 | the ship, 0-27, as version 1's |
| 2-5 | the seed, unsigned, big-endian |
| 6-9 | the token, unsigned, big-endian: the server's, for this request (Rewind only carries it) |
| 10-11 | the low 16 bits of the CRC-32C of bytes 0-9, big-endian |

For example, no pause, Hard, Advanced Edition, Kestrel B, seed 123456789, token `DEADBEEF` (hexadecimal):
`B80GE-PYD2Q-FAVFQ-FFC0G`.

In a tournament run a pause breaks no rule: a no-pause code's run with a pause counts for the boards that allow
pausing.

### State hashes (`SYNC`)

The tick of the first hash (varint), then for each hash: the ticks since the one before (varint) and the hash (u64).
A hash is taken after the tick of that number. What it covers is Rewind's own (the generators, both ships, the crew,
weapons, drones, shots, the map, the screens) and can change between Rewind's builds. A playback by the same build
compares its own state with each hash and reports the first tick that differs. Hashes come every 120 ticks of the
run, but none while an idle stretch lasts once it is seen: a reader must not expect them evenly spaced.

## Recording

Rewind writes a recording first to a journal next to the demo (`<demo>.part`). The journal has the same header and
chunk format without `END `. It is appended to every 10 seconds of game time, and whenever FTL saves the run or a save is loaded, so after a
crash it holds everything but the last few seconds, and every complete chunk in it passes its CRC. At the end of the run the demo is written
from the journal, with `META` moved forward so a browser reads it from the first few kilobytes, and the journal is
deleted. Beside the journal, a note (`<demo>.part.save`, pairs as in `META`) says, each time the journal is
appended to, how far it was written, its tick, the CRC-32C of the run's last save (FTL's own, or the one loaded) and
`META` as it stood. A journal left by a crash, with its note and the run's save still that one, becomes a partial
demo at the next start: the journal as far as the note says, a `LEAVE 2` event and the `END` event a tick after its last,
and Continue goes on with it as after the main menu. Without a note, or with another save, it becomes an unfinished
demo. Since 0.72 the note also says when the run is over (`over`, `victory` or `defeat`), from the moment the game says
so: such a journal becomes a finished demo, to the note's tick, whatever save is there.

When the player leaves a run with its save (the Main Menu, Save and Quit, or closing the game), the demo is written
from the journal as a partial demo, and the journal is deleted. A partial demo is a complete demo: it plays to an
`END` event at the tick the run was left, and can be given away as any other. Its `META` says `result` `partial`,
and holds what Continue needs: `continue_save`, the CRC-32C of the save file it waits for, and `saves`, how many
saves the demo holds. When that save is loaded again (Continue), Rewind makes the partial demo a journal again (its
chunks without `META` and the `END` event) and records the next session into it; the demo is written again when
the run ends or is left again. A run given up instead (a new run started over its save) has its partial demo
written once more, with that result and without `continue_save`. Only the profile that saved the run goes on with
its partial demo, or gives it up: one whose `continue_owner` isn't its own (a friend's, copied into the demos folder)
is a demo to watch, left as it is.

## Fragments

A watcher who pauses a demo can take it over there (REWIND) and play on from that moment; that play counts for
nothing. Back at the demo (RETURN), they can keep it as a fragment, with a name and a comment: a demo of its own,
`<date>_<time>_<ship>_fragment_<name>.dem` in the `fragments` folder inside the profile's demos folder (the
browser's FRAGMENTS; a run's demo is `<date>_<time>_<ship>_<player>.dem`, by when the run began, `<ship>` its
type, as `Kestrel-A`. An unfinished demo, a journal recovered after a crash without its note, keeps its journal's name, `<date>_<time>.dem`).
It begins at the demo's last `LOAD` before the branch (the run's start or a checkpoint): its
save 0 is that load's save, its events are the demo's from there to the branch and then the player's own, all with
ticks counted from that load, and its `SYNC` hashes are the demo's to the branch and those of the play after it. It
plays back like any demo. Its `META` says `result` `fragment`, `timer_start` 0, and also holds:

  - `fragment_of` (the demo's file name), `fragment_of_start` and `fragment_of_seed` (since 0.65: the demo's own
    `META` `start` and `seed`, which name it exactly where its file's name may have changed),
    `fragment_from` (the demo's tick the fragment begins at),
    `fragment_branch` (the fragment's tick where the player took over), `fragment_time` (the run's time there, in
    ticks from the demo's run start: where it shows on the demo's time line);
  - `player`, `name` and `comment` (UTF-8, as given at RETURN; any may be missing): the player's name (as a run's
    demo's `player`: since 0.68; filled in with the watcher's name), the fragment's title, and a comment;
  - the demo's `ship`, `ship_name`, `difficulty`, `advanced_edition`, `run_seed` and `run_seed_picked`, and the
    `sector` and `score` as the play left them;
  - `timer_stop`, `timer_away` and `restarts` (since 0.72, where the fragment's own markers have them);
  - `log_rules` (since 0.72, only where the demo was recorded by an older FTL: Rewind): `<version> <until>`. Up to the
    tick `until` the fragment's log is that demo's, made by that version's rules (0.71 counts an item over capacity
    once, 0.72 follows a renamed crew member and has the `offered` and `fought` entries, 0.73 the `shots`,
    `moment` and `gave` ones), and a check of the fragment
    (VERIFY) makes its own by them;
  - `counters` (since 0.70, only where the demo was recorded before 0.70): `<beam side> <space id> <until>`. Such a
    demo's game went on counting two counters of FTL's that no save holds (which side the next beam comes from, 0 to
    3, and the next id) through its checkpoints, so they stood somewhere at the fragment's first load: the playback
    sets them so there, and goes on counting through the fragment's loads up to the tick `until` (the demo's own;
    the player's loads after the branch start them again, as every load since 0.70). `? ?` where the game that
    cut it didn't know them. A fragment that doesn't say (`? ?`, or cut before 0.70) plays from 0, and where it
    goes out of step after a beam the playback tries the other three sides by itself.

A **clip** (since 0.64) is a fragment of the demo's own play, none of the watcher's: CLIP, while watching, marks
where it begins and then where it ends. It begins at the demo's last `LOAD` at or before the clip's start, and its
events are the demo's from there to the clip's end, with each later `LOAD` in between (checkpoints, continued
sessions) as a `LOAD` of its own: its saves are numbered in order (save 0 that first load's), each in an `INIT` of
its own (`save` whole) before the input from its load on, and `sessions` counts the sessions it holds. Its `SYNC`
hashes are the demo's to its end, and its `LOGS` the demo's notes in it. Its `META` is a fragment's (`result`
`fragment`), with `clip` `1`, `fragment_branch` the clip's start (where its watch begins) and `fragment_time` the run's
time there; `sector` is the one at its end, and `score` the game's there when the watcher's game was in step with
the demo.

A fragment taken while watching a fragment (since 0.69: REWIND or CLIP in a clip's playback, or at a REWIND
fragment's branch) is still its demo's play there, and names that demo: the watched fragment's `fragment_of`,
`fragment_of_start` and `fragment_of_seed`, its `fragment_from` plus the new one's own (that demo's tick), and the run's
time in that demo. Beyond a REWIND fragment's branch the play is that fragment's player's: a fragment taken there
names the fragment watched (its file, start and seed), with ticks and times of its own.

## Versions

The version in the header changes when a reader of the old version would misread a new file. Adding a chunk tag,
a pairs key or an event kind at the end of the table doesn't change it.
