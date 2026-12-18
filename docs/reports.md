# A run's report

A report is one HTML file that shows a demo's run: its numbers, each sector, the systems, the fights, the stores and
the log. It opens in any web browser, needs no internet, and can be passed on as it is.

1. In the demo browser, pick a demo and click **REPORT** (not a fragment or a clip).
2. Choose what goes into it. The choices are kept.
3. Click **MAKE**. The file is written to `stats` in FTL: Rewind's folder, and the folder opens with it marked.

| Choice | At first | What it does |
|---|---|---|
| Compare with | Community numbers | **Community numbers**, **My own numbers** or **No comparison**. Compared, other runs' means stand beside the run's, for the same ship and difficulty: in tables and on the charts, with how far the run is ahead or behind. A small **[1]** leads to the page's footnotes: whose numbers they are, with links to where they come from |
| Embed the demo | on | The demo is in the file: **Save the demo** on the page gives it back, to watch in the game |
| Full log | on | Everything that came and went, with its time |
| Names | on | Off: the report says nothing of who played, and holds no demo |
| Technical details | off | Version, game file, sizes and checksums |
| Legacy report | off | The run's tables as FTL: Rewind made them before 0.72, and nothing else: the other choices don't count |

- **A report that is there already:** SHOW opens its folder; MAKE writes it again.
- **Nothing is loaded:** all of it is in the one file.

## The numbers to compare with

They are CSV files in `means` in FTL: Rewind's folder. The window lists them after **Compare with**, says whose runs
they are, and shows where they come from as links (a click opens the page in your web browser). **VIEW** shows the
picked numbers as tables. A yellow line says so where they have too few runs like this one (3 are needed).

- **Community numbers** (`community.csv`) come with FTL: Rewind: 131 runs on Hard with every ship, played and written
  down by MxSadie4 of r/ftlgame.
- **My own numbers** (`own.csv`): **MAKE MY OWN** makes them of your demos, of every whole run that was won or lost by
  vanilla rules.
- **Any other CSV file** you put into the folder is listed too.

A run is compared with runs of its own difficulty alone. The community's numbers are of Hard: a run on Easy or Normal
has no runs to be compared with there.

A sector's scrap is also shown **in rewards**: divided by the mean reward for its sector (what a medium scrap reward
pays on average in a sector of that number and difficulty). Deeper sectors pay more, so this compares sectors of any
depth. Each sector stands beside the sectors of the same kind in the numbers. The page's last footnote has the mean
rewards and their source.

More: [reports in the full guide](usage.md#a-runs-report)
