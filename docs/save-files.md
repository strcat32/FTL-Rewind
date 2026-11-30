# Where FTL: Rewind keeps the run's save

FTL: Rewind doesn't use FTL's own folder. Each profile has its own folder, and the run in progress is saved there
as `continue.sav`, in FTL 1.6's own format.

```
<Rewind folder>/profiles/<active>/continue.sav
```

- **Rewind folder:** Windows `Documents\My Games\FTL-Rewind\`; Linux `$XDG_DATA_HOME/FTL-Rewind/`
  (or `~/.local/share/FTL-Rewind/` when `XDG_DATA_HOME` isn't set).
- **`<active>`:** the `active <folder>` line in `<Rewind folder>/profiles.ini`. Switching profiles restarts the
  game, so the path can change: tools should read `profiles.ini` again when it changes.
- 40 bytes of Rewind's seeds follow the save at the end of the file; a reader can ignore them.
- Watching a demo never writes `continue.sav`: a playback saves to `rewind_playback.sav` in the same folder.
