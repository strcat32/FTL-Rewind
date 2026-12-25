# A run's report

A report is one HTML file that shows a demo's run: its numbers, its highlights, each sector, the systems, where
the time went, the fights with their hit probabilities, the event book, the stores and the log. It looks like the run's page on [ftlrewind.link](https://ftlrewind.link). It opens in any web browser, needs
no internet, and can be passed on as it is.

1. In the demo browser, pick a demo and click **REPORT** (not a fragment or a clip).
2. Choose what goes into it. The choices are kept.
3. Click **MAKE**. The file is written to `stats` in FTL: Rewind's folder, and the folder opens with it marked.

| Choice | At first | What it does |
|---|---|---|
| Compare with my own runs | off | The other runs in your demos stand beside the run's numbers. See below |
| Embed the demo | on | The demo is in the file: **Save the demo** on the page gives it back, to watch in the game |
| Full log | on | Everything that came and went, with its time |
| Names | on | Off: the report says nothing of who played, and holds no demo |
| Technical details | off | Version, game file, sizes and checksums |
| Legacy report | off | The run's tables as FTL: Rewind made them before 0.72, and nothing else: the other choices don't count |

- **A report that is there already:** SHOW opens its folder; MAKE writes it again.
- **Nothing is loaded:** all of it is in the one file.

## What a run is compared with

On the page, each box that can compare has its own switch **Compare with**. A click shows or hides one choice.

- **Mean shortest route**, **Mean best route** and **Mean ceiling** are in every report. They are FTL's own numbers:
  what a sector of that kind holds on average, measured on maps the game generated. They stand beside "Sector by
  sector" and "Kinds of sector". [How the sector numbers are made](sector-numbers.md) explains them.
- **Map ceiling** is there for demos recorded since 0.73: all the scrap that the run's own maps held.
- **This player's runs** is there when you ticked **Compare with my own runs**. The report then opens with it
  switched on.
- A run is never compared with other players' runs.

## Your own runs

Tick **Compare with my own runs** and choose which runs count:

| Choice | What it does |
|---|---|
| Runs from | **Every profile**, or one profile's demos |
| Played | **Any time**, or the last 30, 90 or 365 days |

- **Counted:** whole runs that were won or lost, by vanilla rules, on the same difficulty as the run. The run itself
  is left out. A demo that is there twice counts once.
- **Not counted:** demos from elsewhere (`external`), fragments and clips.
- The window says how many runs that makes. **VIEW** shows their numbers as tables.
- **Too few runs:** fewer than 3 runs or sectors say nothing and aren't used. A yellow line says so.
- The runs are counted anew for each report. Nothing is saved as a file.
- A demo from elsewhere (`external`) is another player's run: its report isn't compared with your runs.

A sector's scrap is also shown **in rewards**: divided by the mean reward for its sector (what a medium scrap reward
pays on average in a sector of that number and difficulty). Deeper sectors pay more, so this compares sectors of any
depth. The page's last footnote has the mean rewards and their source.

More: [reports in the full guide](usage.md#a-runs-report)
