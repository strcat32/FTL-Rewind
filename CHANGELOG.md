# Changelog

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
