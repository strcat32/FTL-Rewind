# Run trackers

A run tracker, such as [FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight), follows your run by reading FTL's
saved run, `continue.sav`, while you play. It does so beside FTL: Rewind as beside FTL itself.

**Point it to the save of the profile you play:**

| You play | The saved run |
|---|---|
| FTL's own profile (the first start's) | `Documents\My Games\FasterThanLight\continue.sav`: where a tracker looks anyway |
| A profile of FTL: Rewind's | `Documents\My Games\FTL-Rewind\profiles\<profile>\continue.sav` |

On Linux: `~/.local/share/FasterThanLight/continue.sav` and
`~/.local/share/FTL-Rewind/profiles/<profile>/continue.sav`.

- **SHOW SAVE** in PROFILES opens the picked profile's folder, with `continue.sav` marked while a run is saved there.
- **Another profile, another file:** after SWITCH, point the tracker to that profile's save.
- **Tested:** FTL Hindsight 4.0, over whole runs beside FTL: Rewind. Other trackers read the same file, but weren't
  tested.
- **Watching a demo** never touches these files: a tracker doesn't take a demo for a run.
- **A run you have already played** can go into Hindsight from its demo: see [FTL Hindsight](hindsight.md).

More: [Run trackers in the full guide](usage.md#run-trackers)
