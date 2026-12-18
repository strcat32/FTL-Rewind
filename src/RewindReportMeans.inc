// Made by the demo site's build (its scripts/community.ts). Not edited by hand. The numbers a run's report compares a run
// with, as the game writes them into its "means" folder (RewindReport.cpp):
//   REWIND_REPORT_COMMUNITY   community.csv: the community's numbers, from the runs MxSadie4 of r/ftlgame published
//   REWIND_REPORT_UNITS       a medium reward on average in sector 1 to 8 (the middle of its range, rewards.ts): a line
//                             each for Easy, Normal and Hard. The game counts its own numbers' sectors in them.
REWIND_REPORT_COMMUNITY(R"rewind_means(# FTL: Rewind compares a run with these numbers in its report (REPORT in the demo browser).
# The community's numbers: the runs MxSadie4 published on r/ftlgame, as the source lines below say. Hard only; no hull and no times.
# A run on Easy or Normal has no runs to be compared with here: its report shows its sectors' scrap in rewards alone.
# This file can be changed with a spreadsheet or a text editor, and more files like it can be put beside it: REPORT offers them all.
# what: wins or losses = the means of the runs that ended so; sector = of one sector, of the runs that got past it or won.
# ship: a ship's name, or all. runs: how many runs the row is the mean of (fewer than 3 aren't used). An empty cell: no number. Times as h:mm:ss.
# kind = the sectors of one kind: how many, and in rewards: the median of their scrap in medium rewards (a sector's scrap divided by
# the mean reward for its sector: what a medium scrap reward pays on average in a sector of that number on Hard). Deeper sectors pay more:
# in rewards, sectors compare, and a run's sector is compared with the sectors of its own kind. The sector a run was lost in isn't counted.
# A file FTL: Rewind wrote and nobody changed is written anew when a later version has newer numbers. Delete it to get the game's own again.
name,Community numbers
about,"131 runs on Hard with every ship (118 wins, 13 losses), played and written down by MxSadie4 of r/ftlgame."
source,"Reddit, r/ftlgame: Sector data from 100+ Hard wins - scrap rewards, drop rates & LRS effects, by MxSadie4",https://www.reddit.com/r/ftlgame/comments/111n928/sector_data_from_100_hard_wins_scrap_rewards_drop/
source,"The thread's spreadsheet: FTL 100+ Runs Data - Public Copy, by MxSadie4",https://docs.google.com/spreadsheets/d/1y40TrpSDvdHL5MQi2qZzJGhtNxPaAbOMcLbnlHaHoNY/edit?gid=0#gid=0
what,ship,difficulty,sector,runs,score,ships defeated,beacons explored,scrap collected,jumps,fights,stores,events,dives,spent in stores,scrap spent,scrap from sales,crew gained,crew lost,hull lost,hull repaired,lowest hull,hull left,paused in fights,paused outside,time
wins,all,Hard,,118,5927.93,47.75,104.19,1955.36
losses,all,Hard,,13,1015.69,9.38,24.85,242.62
sector,all,Hard,1,125,,,,132.31
sector,all,Hard,2,124,,,,116.02
sector,all,Hard,3,123,,,,159.67
sector,all,Hard,4,120,,,,220.08
sector,all,Hard,5,118,,,,271.01
sector,all,Hard,6,118,,,,335.71
sector,all,Hard,7,118,,,,411.62
sector,all,Hard,8,118,,,,307.6
wins,Kestrel A,Hard,,3,6231.67,49.67,105,2111.33
losses,Kestrel A,Hard,,1,2139,24,44,506
sector,Kestrel A,Hard,1,4,,,,160.5
sector,Kestrel A,Hard,2,4,,,,112.25
sector,Kestrel A,Hard,3,4,,,,150.75
sector,Kestrel A,Hard,4,3,,,,244.67
sector,Kestrel A,Hard,5,3,,,,245.67
sector,Kestrel A,Hard,6,3,,,,368.33
sector,Kestrel A,Hard,7,3,,,,453.67
sector,Kestrel A,Hard,8,3,,,,392
wins,Kestrel B,Hard,,4,5475.75,42,100.5,1805.75
sector,Kestrel B,Hard,1,4,,,,121.25
sector,Kestrel B,Hard,2,4,,,,92.25
sector,Kestrel B,Hard,3,4,,,,104.75
sector,Kestrel B,Hard,4,4,,,,260
sector,Kestrel B,Hard,5,4,,,,280.75
sector,Kestrel B,Hard,6,4,,,,291.25
sector,Kestrel B,Hard,7,4,,,,393.5
sector,Kestrel B,Hard,8,4,,,,262
wins,Kestrel C,Hard,,3,6220.67,51.67,105.33,2060.67
sector,Kestrel C,Hard,1,3,,,,162
sector,Kestrel C,Hard,2,3,,,,136.33
sector,Kestrel C,Hard,3,3,,,,135.67
sector,Kestrel C,Hard,4,3,,,,205.67
sector,Kestrel C,Hard,5,3,,,,303.33
sector,Kestrel C,Hard,6,3,,,,406
sector,Kestrel C,Hard,7,3,,,,441
sector,Kestrel C,Hard,8,3,,,,270.67
wins,Engi A,Hard,,4,5854,47.5,103.25,1920.25
sector,Engi A,Hard,1,4,,,,131.75
sector,Engi A,Hard,2,4,,,,133.75
sector,Engi A,Hard,3,4,,,,152.5
sector,Engi A,Hard,4,4,,,,202.5
sector,Engi A,Hard,5,4,,,,279.25
sector,Engi A,Hard,6,4,,,,346.5
sector,Engi A,Hard,7,4,,,,400.25
sector,Engi A,Hard,8,4,,,,273.75
wins,Engi B,Hard,,4,5587.75,45,103,1795.25
losses,Engi B,Hard,,2,1700,14.5,43.5,408.5
sector,Engi B,Hard,1,6,,,,122
sector,Engi B,Hard,2,6,,,,101.17
sector,Engi B,Hard,3,6,,,,147.17
sector,Engi B,Hard,4,5,,,,190.4
sector,Engi B,Hard,5,4,,,,293.25
sector,Engi B,Hard,6,4,,,,306.5
sector,Engi B,Hard,7,4,,,,357.75
sector,Engi B,Hard,8,4,,,,248.5
wins,Engi C,Hard,,4,5853.5,46,105.5,1927.5
sector,Engi C,Hard,1,4,,,,145.75
sector,Engi C,Hard,2,4,,,,120.75
sector,Engi C,Hard,3,4,,,,178.75
sector,Engi C,Hard,4,4,,,,175.25
sector,Engi C,Hard,5,4,,,,257.5
sector,Engi C,Hard,6,4,,,,330
sector,Engi C,Hard,7,4,,,,405.75
sector,Engi C,Hard,8,4,,,,313.75
wins,Federation A,Hard,,5,5550,44.6,102.2,1786.2
sector,Federation A,Hard,1,5,,,,124
sector,Federation A,Hard,2,5,,,,127.4
sector,Federation A,Hard,3,5,,,,166.4
sector,Federation A,Hard,4,5,,,,181.2
sector,Federation A,Hard,5,5,,,,236.4
sector,Federation A,Hard,6,5,,,,315.6
sector,Federation A,Hard,7,5,,,,338.4
sector,Federation A,Hard,8,5,,,,296.8
wins,Federation B,Hard,,4,5950,46.75,104.5,1986.75
sector,Federation B,Hard,1,4,,,,138.5
sector,Federation B,Hard,2,4,,,,113
sector,Federation B,Hard,3,4,,,,174.25
sector,Federation B,Hard,4,4,,,,241.5
sector,Federation B,Hard,5,4,,,,283.25
sector,Federation B,Hard,6,4,,,,349.25
sector,Federation B,Hard,7,4,,,,434
sector,Federation B,Hard,8,4,,,,253.25
wins,Federation C,Hard,,3,6206,52.33,100.67,2084.33
losses,Federation C,Hard,,3,1239.33,12,29.67,296.33
sector,Federation C,Hard,1,5,,,,157
sector,Federation C,Hard,2,5,,,,95.6
sector,Federation C,Hard,3,4,,,,159
sector,Federation C,Hard,4,3,,,,278
sector,Federation C,Hard,5,3,,,,304.67
sector,Federation C,Hard,6,3,,,,374
sector,Federation C,Hard,7,3,,,,403
sector,Federation C,Hard,8,3,,,,307.33
wins,Zoltan A,Hard,,4,5964.75,47,105.25,1984.25
sector,Zoltan A,Hard,1,4,,,,143.75
sector,Zoltan A,Hard,2,4,,,,101.25
sector,Zoltan A,Hard,3,4,,,,171.5
sector,Zoltan A,Hard,4,4,,,,180.75
sector,Zoltan A,Hard,5,4,,,,258.75
sector,Zoltan A,Hard,6,4,,,,336.75
sector,Zoltan A,Hard,7,4,,,,443.75
sector,Zoltan A,Hard,8,4,,,,347.75
wins,Zoltan B,Hard,,4,5787.75,42.5,102.25,1986
losses,Zoltan B,Hard,,1,193,2,6,29
sector,Zoltan B,Hard,1,4,,,,146.75
sector,Zoltan B,Hard,2,4,,,,109
sector,Zoltan B,Hard,3,4,,,,143.75
sector,Zoltan B,Hard,4,4,,,,214.5
sector,Zoltan B,Hard,5,4,,,,269
sector,Zoltan B,Hard,6,4,,,,350
sector,Zoltan B,Hard,7,4,,,,471.5
sector,Zoltan B,Hard,8,4,,,,281.5
wins,Zoltan C,Hard,,4,5504.75,45.5,104.75,1712.5
losses,Zoltan C,Hard,,3,1179.33,9.67,30,293
sector,Zoltan C,Hard,1,6,,,,127.17
sector,Zoltan C,Hard,2,5,,,,128.4
sector,Zoltan C,Hard,3,5,,,,150.2
sector,Zoltan C,Hard,4,5,,,,229.4
sector,Zoltan C,Hard,5,4,,,,240.5
sector,Zoltan C,Hard,6,4,,,,248.25
sector,Zoltan C,Hard,7,4,,,,336.5
sector,Zoltan C,Hard,8,4,,,,247.5
wins,Mantis A,Hard,,3,6160.33,47.67,105,2103.67
sector,Mantis A,Hard,1,3,,,,138.33
sector,Mantis A,Hard,2,3,,,,132
sector,Mantis A,Hard,3,3,,,,198.67
sector,Mantis A,Hard,4,3,,,,223
sector,Mantis A,Hard,5,3,,,,281.67
sector,Mantis A,Hard,6,3,,,,343.67
sector,Mantis A,Hard,7,3,,,,475.67
sector,Mantis A,Hard,8,3,,,,310.67
wins,Mantis B,Hard,,4,5734.5,43,100.75,1955.75
sector,Mantis B,Hard,1,4,,,,118.5
sector,Mantis B,Hard,2,4,,,,80.25
sector,Mantis B,Hard,3,4,,,,155.5
sector,Mantis B,Hard,4,4,,,,236.5
sector,Mantis B,Hard,5,4,,,,208
sector,Mantis B,Hard,6,4,,,,344.25
sector,Mantis B,Hard,7,4,,,,450.25
sector,Mantis B,Hard,8,4,,,,365
wins,Mantis C,Hard,,5,6366.8,50.4,103.6,2200.6
losses,Mantis C,Hard,,1,93,1,2,22
sector,Mantis C,Hard,1,5,,,,140.8
sector,Mantis C,Hard,2,5,,,,91
sector,Mantis C,Hard,3,5,,,,148.8
sector,Mantis C,Hard,4,5,,,,248.4
sector,Mantis C,Hard,5,5,,,,309
sector,Mantis C,Hard,6,5,,,,385.6
sector,Mantis C,Hard,7,5,,,,546.2
sector,Mantis C,Hard,8,5,,,,330.8
wins,Slug A,Hard,,3,5927.67,49.33,107.67,1888.67
sector,Slug A,Hard,1,3,,,,102.33
sector,Slug A,Hard,2,3,,,,137
sector,Slug A,Hard,3,3,,,,132
sector,Slug A,Hard,4,3,,,,195.33
sector,Slug A,Hard,5,3,,,,346
sector,Slug A,Hard,6,3,,,,231.33
sector,Slug A,Hard,7,3,,,,430.33
sector,Slug A,Hard,8,3,,,,314.33
wins,Slug B,Hard,,5,5684.6,43.4,105.4,1867.8
losses,Slug B,Hard,,1,93,1,3,12
sector,Slug B,Hard,1,5,,,,105
sector,Slug B,Hard,2,5,,,,106.8
sector,Slug B,Hard,3,5,,,,171.8
sector,Slug B,Hard,4,5,,,,240
sector,Slug B,Hard,5,5,,,,230.4
sector,Slug B,Hard,6,5,,,,361.2
sector,Slug B,Hard,7,5,,,,353.4
sector,Slug B,Hard,8,5,,,,299.2
wins,Slug C,Hard,,4,6028.75,51.75,105,1934.5
sector,Slug C,Hard,1,4,,,,143.75
sector,Slug C,Hard,2,4,,,,135.75
sector,Slug C,Hard,3,4,,,,159.75
sector,Slug C,Hard,4,4,,,,206.75
sector,Slug C,Hard,5,4,,,,293.5
sector,Slug C,Hard,6,4,,,,276
sector,Slug C,Hard,7,4,,,,380.5
sector,Slug C,Hard,8,4,,,,338.25
wins,Rock A,Hard,,3,5870,47.67,103.67,1923.67
sector,Rock A,Hard,1,3,,,,121.33
sector,Rock A,Hard,2,3,,,,125
sector,Rock A,Hard,3,3,,,,182.67
sector,Rock A,Hard,4,3,,,,158.33
sector,Rock A,Hard,5,3,,,,236
sector,Rock A,Hard,6,3,,,,348
sector,Rock A,Hard,7,3,,,,433.33
sector,Rock A,Hard,8,3,,,,319
wins,Rock B,Hard,,5,6045.6,52.2,101.8,1968.6
sector,Rock B,Hard,1,5,,,,119.6
sector,Rock B,Hard,2,5,,,,111
sector,Rock B,Hard,3,5,,,,171
sector,Rock B,Hard,4,5,,,,250.6
sector,Rock B,Hard,5,5,,,,322.4
sector,Rock B,Hard,6,5,,,,330.6
sector,Rock B,Hard,7,5,,,,391.2
sector,Rock B,Hard,8,5,,,,274.2
wins,Rock C,Hard,,6,6072.17,49.17,106.83,1996.67
sector,Rock C,Hard,1,6,,,,133.33
sector,Rock C,Hard,2,6,,,,120.67
sector,Rock C,Hard,3,6,,,,165.67
sector,Rock C,Hard,4,6,,,,260
sector,Rock C,Hard,5,6,,,,231.83
sector,Rock C,Hard,6,6,,,,334.67
sector,Rock C,Hard,7,6,,,,387
sector,Rock C,Hard,8,6,,,,363.5
wins,Stealth A,Hard,,7,6210,53,104.86,2031.57
sector,Stealth A,Hard,1,7,,,,145.71
sector,Stealth A,Hard,2,7,,,,132.29
sector,Stealth A,Hard,3,7,,,,162.86
sector,Stealth A,Hard,4,7,,,,224.29
sector,Stealth A,Hard,5,7,,,,293.14
sector,Stealth A,Hard,6,7,,,,325.43
sector,Stealth A,Hard,7,7,,,,444.14
sector,Stealth A,Hard,8,7,,,,303.71
wins,Stealth B,Hard,,3,5428.67,42.67,98.33,1782.67
losses,Stealth B,Hard,,1,30,0,2,0
sector,Stealth B,Hard,1,3,,,,109.33
sector,Stealth B,Hard,2,3,,,,89.33
sector,Stealth B,Hard,3,3,,,,117.67
sector,Stealth B,Hard,4,3,,,,174.67
sector,Stealth B,Hard,5,3,,,,198.67
sector,Stealth B,Hard,6,3,,,,342
sector,Stealth B,Hard,7,3,,,,434.33
sector,Stealth B,Hard,8,3,,,,316.67
wins,Stealth C,Hard,,5,5639.8,45.4,103.8,1814
sector,Stealth C,Hard,1,5,,,,141.8
sector,Stealth C,Hard,2,5,,,,132.2
sector,Stealth C,Hard,3,5,,,,157.4
sector,Stealth C,Hard,4,5,,,,199.6
sector,Stealth C,Hard,5,5,,,,273.8
sector,Stealth C,Hard,6,5,,,,224
sector,Stealth C,Hard,7,5,,,,388.8
sector,Stealth C,Hard,8,5,,,,296.4
wins,Lanius A,Hard,,4,6320.25,52.25,109,2078.75
sector,Lanius A,Hard,1,4,,,,148.25
sector,Lanius A,Hard,2,4,,,,116.5
sector,Lanius A,Hard,3,4,,,,175
sector,Lanius A,Hard,4,4,,,,231.5
sector,Lanius A,Hard,5,4,,,,300.75
sector,Lanius A,Hard,6,4,,,,373.25
sector,Lanius A,Hard,7,4,,,,426.5
sector,Lanius A,Hard,8,4,,,,307.25
wins,Lanius B,Hard,,6,6344.67,51.83,104,2153.33
sector,Lanius B,Hard,1,6,,,,137.5
sector,Lanius B,Hard,2,6,,,,139.17
sector,Lanius B,Hard,3,6,,,,178.67
sector,Lanius B,Hard,4,6,,,,233.5
sector,Lanius B,Hard,5,6,,,,307.17
sector,Lanius B,Hard,6,6,,,,379
sector,Lanius B,Hard,7,6,,,,472
sector,Lanius B,Hard,8,6,,,,306.33
wins,Crystal A,Hard,,6,5727.33,45.83,104.33,1858.5
sector,Crystal A,Hard,1,6,,,,112.17
sector,Crystal A,Hard,2,6,,,,115.83
sector,Crystal A,Hard,3,6,,,,154
sector,Crystal A,Hard,4,6,,,,209.33
sector,Crystal A,Hard,5,6,,,,227.17
sector,Crystal A,Hard,6,6,,,,362.67
sector,Crystal A,Hard,7,6,,,,346.83
sector,Crystal A,Hard,8,6,,,,330.67
wins,Crystal B,Hard,,3,6115,47.33,111,2020.33
sector,Crystal B,Hard,1,3,,,,96.67
sector,Crystal B,Hard,2,3,,,,106.67
sector,Crystal B,Hard,3,3,,,,199
sector,Crystal B,Hard,4,3,,,,229.33
sector,Crystal B,Hard,5,3,,,,288
sector,Crystal B,Hard,6,3,,,,448.33
sector,Crystal B,Hard,7,3,,,,307.33
sector,Crystal B,Hard,8,3,,,,345
what,difficulty,kind,sectors,in rewards
kind,Hard,Starting sector,125,8.45
kind,Hard,Abandoned,34,8.66
kind,Hard,Civilian,126,8.19
kind,Hard,Engi,92,6.38
kind,Hard,Engi Homeworlds,29,6.14
kind,Hard,Mantis,42,6.89
kind,Hard,Mantis Homeworlds,31,7.07
kind,Hard,Pirate,51,7.48
kind,Hard,Rebel,47,9.02
kind,Hard,Rebel Stronghold,27,9.26
kind,Hard,Rock,29,7.18
kind,Hard,Rock Homeworlds,14,7.22
kind,Hard,Slug,41,8.59
kind,Hard,Slug Homeworlds,33,9.03
kind,Hard,Uncharted Nebula,48,8.6
kind,Hard,Zoltan,53,7.87
kind,Hard,Zoltan Homeworlds,24,7.79
kind,Hard,The Last Stand,118,5.71
)rewind_means")
REWIND_REPORT_UNITS(21.5, 28, 34, 40.5, 47, 53, 59.5, 65.5)
REWIND_REPORT_UNITS(15.5, 21.5, 28, 34, 40.5, 47, 53, 59.5)
REWIND_REPORT_UNITS(15.5, 15.5, 21.5, 28, 34, 40.5, 47, 53)
