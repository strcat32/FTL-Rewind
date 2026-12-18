# Where things are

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
| `means\` | The numbers a report compares a run with, as CSV files: the community's, your own, and any you put there |
| `reports\` | Out-of-step reports to send in, a folder each (the demo, the log and where it went out of step) |
| `profiles.ini` | The active profile, each profile's name and its FTL: Rewind options |

FTL's own folder (`Documents\My Games\FasterThanLight`, on Linux `~/.local/share/FasterThanLight`) is written only
while you play FTL's own profile, by the game as vanilla FTL writes it: FTL: Rewind puts none of its own files there.

Outside that folder: `rewind_log.txt`, the game's log, is in the game's folder (`FTLRewind`); a VERIFY report is
written beside its demo; and the backup of FTL Hindsight's database goes beside that database.

More: [The full guide](usage.md)
