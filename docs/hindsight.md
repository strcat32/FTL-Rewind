# Exporting a run to FTL Hindsight

[FTL Hindsight](https://codeberg.org/jicka/FTL-Hindsight) (version 4.0) keeps a database of your runs. FTL: Rewind
can add a demo's run to it, as if Hindsight had followed the run while it was played.

1. In the demo browser, pick a whole run's demo (not a fragment or a clip) and click **HINDSIGHT**.
2. The first time, say where FTL Hindsight is: its folder, its `data` folder, or the database file. The answer is
   kept.
3. Click **EXPORT**. The demo is played through unseen and checked, then its run is written.

- **A backup first:** the whole database is copied beside it before anything is written. The newest 10 backups are
  kept.
- **Nothing already there is changed,** and a run goes in only once.
- **FTL Hindsight may stay open.**
- **A demo that isn't verified** asks first: FORCE EXPORT writes the run with `(not verified)` in its comment.

Hindsight can also follow your runs while you play: see [Run trackers](trackers.md).

More: [FTL Hindsight in the full guide](usage.md#exporting-a-run-to-ftl-hindsight) (the command line too)
