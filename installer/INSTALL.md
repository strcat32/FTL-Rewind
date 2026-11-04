# Installing FTL: Rewind

FTL: Rewind runs beside your FTL, in a folder of its own. Your FTL, its saves and any Hyperspace or Multiverse setup
stay as they are.

## The installer (Windows)

1. Unpack the zip (right-click it, "Extract All...").
2. Run `install.cmd` from the unpacked `FTLRewind` folder.
3. It says what it found (your FTL, its version, whether it is modded) and asks before it starts.

It then:

- copies FTL's own files into `FTLRewind` inside your FTL folder (your FTL folder is only read);
- runs that copy as it is when it is a version FTL: Rewind is built for: FTL 1.6.9, or Steam's 1.6.14 or 1.6.22;
- downgrades any other version to FTL 1.6.9, with the Hyperspace team's patch from FTL-Version-Rollback (downloaded
  from GitHub, applied by the package's own `bps-patch.exe`, which checks the patch and the result before it replaces
  anything);
- installs FTL: Rewind for that version (`FTLRewind.dll` and its loader, `dbghelp.dll`). The game data stays FTL's
  own: nothing is patched into it;
- asks whether to add a desktop shortcut and a Start menu entry.

Your profiles and demos live in `Documents\My Games\FTL-Rewind`. On the first start FTL: Rewind offers to import your
FTL progress, copying it into a profile of its own.

Options: `/ftl "<FTL folder>"` (when it isn't found), `/target "<folder>"` (another place), `/noshortcut`, `/yes`
(no questions), `/force` (an older version over a newer one).

Running the installer of a newer version updates the installation in place, on the FTL version it has. To move an installation to the FTL you have now (one that was downgraded to 1.6.9, say, on a Steam FTL that
runs as it is now): delete its `FTLGame.exe` and run the installer again; it copies the game anew. Demos play on every
version FTL: Rewind runs on, whichever recorded them.

## Uninstalling

Delete the `FTLRewind` folder and its shortcuts. Your profiles and demos stay in `Documents\My Games\FTL-Rewind` until
you delete that folder too.

## Getting your progress back to FTL

A profile folder of FTL: Rewind (`Documents\My Games\FTL-Rewind\profiles\<the profile's name>\`) holds FTL's own
profile file, `ae_prof.sav` (unlocks, achievements, scores). FTL can take it as it is: close the game, back up your own
FTL's `ae_prof.sav` first (in `Documents\My Games\FasterThanLight\`), then copy the profile's over. That replaces your
FTL's progress.
