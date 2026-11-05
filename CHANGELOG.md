# Changelog

## Unreleased

### Fixed

- **Leaving a demo in an idle stretch:** STOP WATCHING while the demo stood still in an idle stretch (the recorded game
  left paused for ten seconds or more, or running for a minute without input) never got back to the main menu. The
  same happened to a seek back from such a stretch when no keyframe could take it there (`keyframes off` in
  rewind.cfg).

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
