# How the sector numbers are made

A run's report and the statistics on [ftlrewind.link](https://ftlrewind.link) say how much scrap each sector gave.
Here is how those numbers are made. They come from the game itself, not from other players' runs.

## What is counted

- **A sector's scrap** is all the scrap that fights and events gave there. Scrap from selling in a store is not
  counted.
- **The sector a run was lost in** isn't a whole sector. Medians and means leave it out.

## In rewards

Deeper sectors pay more, so plain scrap can't compare sector 2 with sector 7. FTL pays scrap in rewards of three
sizes: low, medium and high. What each pays depends only on the sector's number and the difficulty.

A sector's scrap **in rewards** is its scrap divided by what a medium reward pays on average in a sector of that
number and difficulty: the middle of the medium reward's range.

| Sector | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Easy | 21.5 | 28 | 34 | 40.5 | 47 | 53 | 59.5 | 65.5 |
| Normal | 15.5 | 21.5 | 28 | 34 | 40.5 | 47 | 53 | 59.5 |
| Hard | 15.5 | 15.5 | 21.5 | 28 | 34 | 40.5 | 47 | 53 |

Source of this table: Mike Hopley's FTL scrap tables for
[Hard](https://mikehopley.github.io/ftl-scrap/), [Normal](https://mikehopley.github.io/ftl-scrap/normal) and
[Easy](https://mikehopley.github.io/ftl-scrap/easy), which are based on the reward formula that Hexagon found in
the game's code.

An example: 236 scrap in sector 4 on Hard is 236 / 28 = 8.4 rewards. The same 236 scrap in sector 7 on Hard would
be 236 / 47 = 5.0 rewards.

Counting a sector in medium rewards is the method of MxSadie4's
[Sector data from 100+ Hard wins](https://www.reddit.com/r/ftlgame/comments/111n928/sector_data_from_100_hard_wins_scrap_rewards_drop/)
on r/ftlgame.

**A whole run in rewards** is its sectors' rewards added up. On a run's page, "The run in numbers" has it as
**scrap in rewards**, with **rewards per jump** and **rewards per fight** beside it. In plain scrap the late sectors
decide almost everything. In rewards every sector counts alike.

### Kind and number

Once scrap is counted in rewards, does a sector's number still matter? Hardly. The kind of sector matters much more.
This was measured on the maps FTL generates (see [Yardsticks](#yardsticks)), with the best route in rewards:

| On Hard | Sector 2 | Sector 7 |
|---|---|---|
| Rebel | 13.9 | 13.4 |
| Engi | 12.4 | 11.7 |
| Civilian | 14.9 | 14.2 |

- **The number:** from a kind's first sector number to its last, the best route in rewards changes by 3.5 % on
  average on Hard, and by 9 % at most (Abandoned sectors). On Normal it is 2.5 % on average, on Easy 1.5 %.
- **The kind:** on Hard a kind's best route is between 11.4 rewards (Engi Homeworlds) and 14.5 (Civilian). That is
  27 % apart.

So in rewards a sector is compared with **sectors of the same kind, at any sector number**. Plain scrap is compared
with the same sector number, of any kind. The yardsticks are exact in both: each is measured for one kind of sector at
one sector number.

## Kinds of sector

"Kinds of sector" on the site takes every sector of a kind (Engi, Mantis, Nebula and so on) from the runs shown and
gives the median of their scrap in rewards. The starting sector and The Last Stand stand apart: they are always
sector 1 and sector 8.

A run's page has the same box for that one run: each kind of sector the run went through, with its scrap in
rewards. Beside it stand what the box is compared with: this player's sectors of the same kind, and the
[yardsticks](#yardsticks) for such a sector.

Below its table, **The whole run** says in one number how much the run took of each: the run's rewards in the sectors
that are compared, divided by the same sectors' rewards in what it is compared with. An example: a run has 59.7
rewards in sectors 1 to 7, and the mean best route through those seven sectors is 94.4 rewards. The run took
59.7 / 94.4 = 63 % of the mean best route. Each number says which sectors it is of: The Last Stand has no yardstick,
and a sector the run ended in isn't a whole one.

## What a run is compared with

- **At first, with nothing.** A page shows the run's own numbers.
- **Mean shortest route**, **Mean best route** and **Mean ceiling**: three yardsticks from the game itself.
  [Yardsticks](#yardsticks) below says how they are made.
- **Map ceiling**: all the scrap that the run's own maps held. In demos recorded since 0.73.
- **This player's runs**: the same player's other runs of the same difficulty. On the site these are the runs the
  player uploaded. In a report they are the runs in your own demos, if you ticked
  [Compare with my own runs](reports.md#your-own-runs). Fewer than 3 runs or sectors say nothing and aren't used.
  - **The run's numbers** (score, scrap, fights and so on) stand beside the mean of the runs that ended the same
    way, won or lost.
  - **A sector in rewards** stands beside the player's sectors of the same kind, at any sector number: their median.
    [Kind and number](#kind-and-number) says why.
  - **A sector's plain scrap, hull and time** stand beside the mean of the same sector number, of any kind.
- **Never with other players' runs.** How others play isn't known: some hurry through a sector, others take every
  beacon. Their scrap says little about yours.

On the site and in a report, every box that can compare has its own switch "Compare with", and each switch stands
for its box alone: "Sector by sector" can show the mean best route while "Kinds of sector" shows nothing. Any of a
box's choices can be on at the same time. A click shows or hides one at once, without loading the page again.

## Yardsticks

Three numbers say what a sector had to give. All come from maps that FTL itself generated, not from anyone's runs.

- **Shortest route**: the scrap on the way from the start to the exit with the fewest jumps. Where several ways
  are that short, it is the one that pays the most. This is what a sector gives when you hurry through it.
- **Best route**: the most scrap a route from the start to the exit can take **without a dive**. It never jumps to
  a beacon the rebel fleet has already taken.
- **Ceiling**: all the scrap a sector holds, every beacon's scrap together. No route can take it all: the rebel
  fleet is faster.

In every sector the shortest route is the lowest of the three and the ceiling the highest.

**They are means, not the run's own map.** The site doesn't work out the best route through the very map a run
played. It shows the mean over 1,000 maps that FTL generated for the same kind of sector, at the same sector number
and difficulty. So the site calls them **Mean shortest route**, **Mean best route** and **Mean ceiling**. A single
map can hold clearly more or less than the mean.

**The map ceiling is the run's own map.** Demos recorded since 0.73 say for every sector how much scrap its very map
held, every beacon together. It is counted like the mean ceiling, as the run arrives in the sector: each beacon with
the best its event can pay. What a fight pays is decided only when the fight ends, so it counts as it is on average.
The table then says how much of that the run took. No run can take it all.

A run's page shows each yardstick as a line across the sector's bar. The table below the chart has two columns for
it: what the yardstick gives in that sector, and how much of it the run took, for example 57 %. Each tab has one
table, in its own unit: "In rewards" in medium rewards, "Scrap" in scrap. Its last row adds up the whole sectors
that were measured. "Scrap so far" adds up sector by sector: the run's scrap up to the end of each sector, beside
what the yardsticks give up to there. A page with many runs shows the yardsticks for just those runs' sectors.

### How they are measured

1. **FTL makes the maps.** A development build of FTL: Rewind lets FTL 1.6.9 generate sector maps, just as it does
   when a run arrives in a sector: 1,000 maps for every kind of sector, at every sector number the kind can have,
   on Easy, Normal and Hard. That is 252,000 maps. The Last Stand (sector 8) and the secret sector are not measured.
2. **Each beacon gets a number: the most scrap its event can pay.** That is the event's own scrap plus its
   best-paying choice. Where a ship is fought, it is the better of destroying the ship and killing its crew. Blue
   options count. A store counts as 0: sales are never counted here.
3. **The ceiling** of a map is the sum of all its beacons.
4. **The best route** of a map is found by trying routes jump by jump, with the rebel fleet moving as FTL moves it.
   The fleet starts left of the map and comes 64 units closer with every jump; a map is about 650 units wide. After
   a jump out of a nebula beacon it comes only 32 closer, in a nebula sector 51. A beacon the fleet has reached is
   taken, and a jump to it would be a dive. A route may pass a beacon twice; its scrap counts once. The search is
   exact: it was checked against trying every possible route.
5. **The shortest route** of a map is the way to the exit with the fewest jumps, about 5 of them. Of all the ways
   that short, the best-paying one counts. The fleet never reaches a ship that goes straight: no such way had a dive.
6. **Statistics.** For each difficulty, kind of sector and sector number: the mean, the standard deviation, the
   median, the quartiles, the least and the most of the 1,000 maps. The site compares with the mean and shows the
   standard deviation and the median beside it.

Every number is in one file: [yardsticks.csv](https://ftlrewind.link/yardsticks.csv).

### The numbers

In medium rewards (the reward table under [In rewards](#in-rewards) above): the mean over a kind's sector numbers
and the three difficulties.

| Kind of sector | Sectors | Shortest route | Best route | Ceiling | Best route, no blue options or boarding | Beacons on the best route |
|---|---|---|---|---|---|---|
| Starting sector | 1 | 5.3 | 15.0 | 21.1 | 12.3 | 12.8 |
| Civilian | 2–7 | 4.6 | 14.4 | 18.2 | 11.8 | 13.6 |
| Abandoned | 2–7 | 5.1 | 13.9 | 19.9 | 11.9 | 12.0 |
| Uncharted Nebula | 2–7 | 3.9 | 13.7 | 16.3 | 10.5 | 14.1 |
| Pirate | 2–7 | 4.8 | 13.7 | 18.8 | 11.1 | 12.9 |
| Rebel Stronghold | 5–7 | 4.7 | 13.6 | 18.8 | 11.5 | 13.0 |
| Slug Homeworlds | 4–7 | 4.0 | 13.6 | 16.2 | 11.2 | 13.8 |
| Rebel | 2–7 | 4.7 | 13.5 | 18.5 | 11.3 | 13.0 |
| Zoltan | 2–7 | 4.5 | 13.5 | 17.5 | 10.9 | 13.4 |
| Zoltan Homeworlds | 3–7 | 4.4 | 13.4 | 17.5 | 10.8 | 13.4 |
| Slug | 4–7 | 4.0 | 13.4 | 16.0 | 11.0 | 13.6 |
| Rock | 2–7 | 4.8 | 12.8 | 18.4 | 10.5 | 12.0 |
| Mantis Homeworlds | 3–7 | 4.6 | 12.5 | 17.6 | 10.0 | 12.0 |
| Mantis | 2–7 | 4.6 | 12.4 | 17.4 | 10.1 | 12.0 |
| Rock Homeworlds | 5–7 | 4.5 | 12.2 | 17.2 | 10.1 | 12.0 |
| Engi | 2–7 | 4.5 | 11.9 | 16.7 | 9.9 | 12.0 |
| Engi Homeworlds | 3–7 | 4.2 | 11.3 | 15.4 | 9.3 | 11.8 |

- In rewards the numbers are nearly the same at every sector number and difficulty, so one table says it. An
  example in scrap: an Engi sector as sector 4 on Hard has a best route of 333 scrap on average (standard deviation
  53, median 334), a ceiling of 469 and a shortest route of 125. 333 / 28 = 11.9 rewards.
- The best route takes about 75 % of the ceiling and visits about 13 of a sector's 23 beacons.
- The shortest route takes about a third of the best route, in about 5 jumps.
- Without blue options and without killing crews each of them is about 18 % lower.
- One map is typically 15 % away from the mean of the best route and the ceiling: a single sector can hold clearly
  more or less. The shortest route varies more, by about 35 %: it has few beacons.

### What they leave out

- Whether your ship can win every fight, and what the fights cost.
- Luck at a beacon: a ship that escapes or surrenders, an event that can end in more than one way. The events after
  a fight are rolled once for each map.
- Events that slow the fleet down or hurry it, and fuel.
- What a run did before the sector: events that come only once, and quests from earlier sectors.
- Everything that isn't scrap: weapons, drones, augments, crew.

So a real run stays well below the best route. The yardsticks say what the map offered, not what a good run takes.
