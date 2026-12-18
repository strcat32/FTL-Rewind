# Where FTL: Rewind keeps the run's save

The run in progress is saved as `continue.sav`, in FTL 1.6's own format, in the active profile's folder:

- **A profile of FTL: Rewind's:** `<Rewind folder>/profiles/<active>/continue.sav`
- **FTL's own profile** (the default on a new install): FTL's own folder, where vanilla FTL keeps it:
  `Documents\My Games\FasterThanLight\continue.sav` (on Linux `~/.local/share/FasterThanLight/continue.sav`)

How to tell which:

- **Rewind folder:** Windows `Documents\My Games\FTL-Rewind\`; Linux `$XDG_DATA_HOME/FTL-Rewind/`
  (or `~/.local/share/FTL-Rewind/` when `XDG_DATA_HOME` isn't set).
- **`<active>`:** the `active <folder>` line in `<Rewind folder>/profiles.ini`. That profile's section `[<folder>]`
  has the line `ftl_own on` when it is FTL's own profile. Switching profiles restarts the game, so the path can
  change: tools should read `profiles.ini` again when it changes.
- Rewind's own bytes (its seeds, the quests' dice and a few numbers FTL's save leaves out) follow the save at the end
  of the file; a reader can ignore them.
- Continue deletes `continue.sav`, as in vanilla FTL, until the game saves again. Rewind's own checkpoints (about every
  two minutes, the run saved and loaded again in place) keep it, since 0.72.
- Watching a demo never writes `continue.sav`: a playback saves to `rewind_playback.sav` in
  `<Rewind folder>/profiles/<active>/`.
