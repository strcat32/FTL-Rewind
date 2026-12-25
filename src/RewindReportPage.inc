// Made by the demo site's build (its scripts/report.ts) from the code that draws the site's demo pages: the template of a
// run's report (RewindReport.cpp), part by part, with the places the game fills in. Not edited by hand. Its scripts are
// TypeScript with the types taken out.
//   REWIND_REPORT_UNITS   a medium scrap reward on average in sector 1 to 8 (the middle of its range): a line each for
//                         Easy, Normal and Hard. The game counts the sectors of a player's other runs in them.
REWIND_REPORT_TEXT(R"rewind_report(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'sha256-51k6mngDs1diZtKgJzqaNSYasSYlCr67Zf5fINtvYfs='; script-src 'sha256-rtqqxnYi2wp0c/OCzMkcUcrXVrxPZdl5f+2zmGSt5aY='; base-uri 'none'; form-action 'none'">
<meta name="referrer" content="no-referrer"><title>)rewind_report")
REWIND_REPORT_TITLE()
REWIND_REPORT_TEXT(R"rewind_report(</title>
<style>)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(
:root { color-scheme: dark; --bg: #06080b; --panel: #0e1217; --panel2: #161c23; --edge: #d9e0e6; --edge-dim: #3a434e; --line: #ffffff12; --text: #eef1f4; --muted: #98a3ae; --gold: #ffe65e; --green: #91e27c; --bad: #ff7a6e; --button: #ebf5e5; --button-text: #193133; --link: #cfe3f2; }
* { box-sizing: border-box; }
[hidden] { display: none !important; }
html { background: var(--bg); }
body { margin: 0; min-height: 100vh; color: var(--text); font: 16px/1.55 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; background: radial-gradient(70rem 40rem at -15% -10%, #ffffff10, transparent 65%), radial-gradient(60rem 36rem at 115% 0%, #ffffff0a, transparent 65%), var(--bg); background-attachment: fixed; }
body::before { content: ""; position: fixed; inset: 0; z-index: -1; pointer-events: none; opacity: .55; background-image: radial-gradient(1px 1px at 20px 30px, #ffffffb0, transparent), radial-gradient(1px 1px at 140px 80px, #ffffff70, transparent), radial-gradient(1.5px 1.5px at 90px 160px, #ffffffd0, transparent), radial-gradient(1px 1px at 210px 200px, #ffffff60, transparent), radial-gradient(1px 1px at 260px 40px, #ffffff90, transparent); background-size: 290px 240px; }
a { color: var(--link); }
a:hover { color: var(--gold); }
.muted { color: var(--muted); }
.small { font-size: .82rem; }
header { position: sticky; top: 0; z-index: 2; display: flex; align-items: center; gap: .5rem 1.4rem; flex-wrap: wrap; padding: .7rem 1.25rem; background: #05070ae8; backdrop-filter: blur(6px); border-bottom: 3px solid var(--edge); box-shadow: 0 3px 0 #000, 0 8px 30px #000a; }
.brand { font-weight: 900; font-size: 1.35rem; letter-spacing: .16em; text-decoration: none; white-space: nowrap; background: linear-gradient(90deg, #8f9aa5, #ffffff 45%, #ffffff 55%, #8f9aa5); background-size: 220% 100%; -webkit-background-clip: text; background-clip: text; color: transparent; animation: shine 8s linear infinite; }
@keyframes shine { from { background-position: 110% 0; } to { background-position: -110% 0; } }
main { max-width: 76rem; margin: 0 auto; padding: 1.5rem 1.25rem 3rem; }
footer { max-width: 76rem; margin: 0 auto; padding: 1rem 1.25rem 2rem; color: var(--muted); font-size: .85rem; border-top: 1px solid var(--edge-dim); }
footer a { color: var(--muted); }
h1 { margin: .3rem 0 .5rem; font-size: 2.3rem; font-weight: 900; letter-spacing: .06em; text-transform: uppercase; text-shadow: 0 0 22px #ffffff26; }
h2, .panel > h2.tab { display: inline-block; margin: 2.2rem 0 0; padding: .2rem 1.7rem .2rem .9rem; background: var(--edge); color: #0b1018; font-size: .82rem; font-weight: 900; letter-spacing: .14em; text-transform: uppercase; clip-path: polygon(0 0, calc(100% - 14px) 0, 100% 100%, 0 100%); }
h2 + * { margin-top: 0 !important; }
.panel { position: relative; margin: 2.2rem 0 1.6rem; padding: 1.5rem 1.3rem 1.1rem; background: linear-gradient(180deg, var(--panel2), var(--panel)); border: 2px solid var(--edge); border-radius: 3px; box-shadow: inset 0 0 0 1px #000a, 0 12px 40px #000a; }
.panel > h2.tab { position: absolute; top: -1.15rem; left: 1rem; margin: 0; }
h2 a { color: inherit; }
h2 a:hover { color: #1f4e79; }
.panel.empty p { margin: .6rem 0; }
.scroll { overflow-x: auto; }
table { width: 100%; border-collapse: separate; border-spacing: 0; }
main > table, main > .scroll, .kv, .comment { background: linear-gradient(180deg, var(--panel2), var(--panel)); border: 2px solid var(--edge); border-radius: 3px; box-shadow: inset 0 0 0 1px #000a, 0 10px 30px #0009; }
th { padding: .65rem .8rem; text-align: left; white-space: normal; color: var(--muted); font-size: .72rem; font-weight: 800; letter-spacing: .12em; text-transform: uppercase; border-bottom: 2px solid var(--edge-dim); }
td { padding: .6rem .8rem; border-bottom: 1px solid var(--line); white-space: nowrap; vertical-align: middle; }
tbody tr:nth-child(even) td { background: #ffffff05; }
tbody tr:hover td { background: #ffe65e0d; }
tr[data-href] td.actions a { white-space: nowrap; }
tbody tr:last-child td { border-bottom: 0; }
td.num, th.num { text-align: right; font-variant-numeric: tabular-nums; }
table.kv { width: auto; min-width: min(40rem, 100%); }
.kv td { white-space: normal; }
.kv th { text-transform: none; letter-spacing: 0; font-size: .9rem; font-weight: 600; border-bottom: 1px solid var(--line); }
.res { font-weight: 800; text-transform: uppercase; font-size: .78rem; letter-spacing: .08em; }
.res.victory { color: var(--green); }
.res.defeat { color: var(--bad); }
.tag { display: inline-block; padding: .05rem .45rem; border: 1px solid var(--edge-dim); border-radius: 3px; color: var(--muted); font-size: .62rem; font-weight: 800; letter-spacing: .1em; text-transform: uppercase; vertical-align: middle; }
.tag.ok { color: var(--green); border-color: #91e27c88; }
.tag.bad { color: var(--bad); border-color: #ff7a6e88; }
a.tag { text-decoration: none; }
a.tag:hover { color: var(--gold); border-color: var(--gold); }
.button, button { display: inline-block; padding: .5rem 1.05rem; border: 2px solid #0b1018; border-radius: 3px; background: var(--button); color: var(--button-text); font: inherit; font-size: .82rem; font-weight: 800; letter-spacing: .08em; text-transform: uppercase; text-decoration: none; cursor: pointer; box-shadow: 0 0 0 1px var(--edge-dim); }
.button:hover, button:hover { background: var(--gold); color: var(--button-text); }
.button.small, button.small { padding: .18rem .6rem; font-size: .7rem; }
button.bad { background: #ffb4ad; }
.tabs { display: inline-flex; flex-wrap: wrap; gap: 0; margin: .25rem 0; }
.tabs a { padding: .35rem .95rem; border: 2px solid var(--edge-dim); margin-left: -2px; background: #0a0d11; color: var(--muted); text-decoration: none; font-weight: 800; font-size: .78rem; letter-spacing: .1em; text-transform: uppercase; }
.tabs a:first-child { margin-left: 0; border-radius: 3px 0 0 3px; }
.tabs a:last-child { border-radius: 0 3px 3px 0; }
.tabs a:hover { color: var(--gold); border-color: var(--gold); position: relative; }
.tabs a.on { background: var(--edge); border-color: var(--edge); color: #0b1018; position: relative; }
.control { display: flex; flex-wrap: wrap; align-items: center; gap: .4rem .9rem; margin: .35rem 0; }
.control .label { width: 6.5rem; color: var(--muted); font-size: .72rem; font-weight: 800; letter-spacing: .14em; text-transform: uppercase; }
input { background: #05070a; color: var(--text); border: 1px solid var(--edge-dim); border-radius: 3px; padding: .35rem .55rem; font: inherit; font-size: .92rem; max-width: 100%; }
input:focus { outline: 2px solid var(--gold); outline-offset: 0; }
.banner { padding: .6rem 1rem; border: 2px solid var(--gold); background: #2a2614; border-radius: 3px; }
.banner.bad { border-color: var(--bad); background: #2a1614; }
.comment { white-space: pre-wrap; padding: 1rem; }
code { font-family: ui-monospace, Consolas, monospace; font-size: .9em; }
.docs { display: grid; grid-template-columns: 15rem minmax(0, 1fr); gap: 2rem; align-items: start; }
@media (max-width: 52rem) {
  .docs { grid-template-columns: 1fr; }
}
.cards { display: grid; grid-template-columns: repeat(auto-fill, minmax(11rem, 1fr)); gap: .6rem; margin: .5rem 0; }
.cards div { padding: .8rem 1rem; background: linear-gradient(180deg, var(--panel2), var(--panel)); border: 1px solid var(--edge-dim); border-left: 3px solid var(--edge); color: var(--muted); font-size: .72rem; font-weight: 700; letter-spacing: .1em; text-transform: uppercase; }
.cards b { display: block; margin-bottom: .1rem; font-size: 1.55rem; letter-spacing: .02em; color: var(--text); text-transform: none; font-variant-numeric: tabular-nums; }
.place { display: inline-grid; place-items: center; min-width: 2rem; height: 2rem; border-radius: 50%; font-weight: 900; font-variant-numeric: tabular-nums; color: var(--muted); }
.step { position: relative; display: flex; flex-direction: column; align-items: center; gap: .2rem; padding: 1.2rem 1rem 1rem; overflow: hidden; text-align: center; text-decoration: none; color: var(--text); background: linear-gradient(180deg, var(--panel2), var(--panel)); border: 2px solid var(--edge-dim); border-radius: 3px; box-shadow: 0 12px 36px #000a; }
.step:hover { border-color: var(--gold); color: var(--text); }
.step.p1 { min-height: 13rem; border-color: var(--edge); box-shadow: 0 0 0 1px #000, 0 0 34px #ffe65e22, 0 14px 44px #000b; }
.step.p2 { min-height: 11rem; }
.step.p3 { min-height: 10rem; }
.step.p1::after { content: ""; position: absolute; inset: 0; pointer-events: none; transform: translateX(-100%); background: linear-gradient(100deg, transparent 38%, #ffffff30 50%, transparent 62%); animation: sweep 1.8s ease-out .3s 1 both; }
.step .place { min-width: 2.6rem; height: 2.6rem; font-size: 1.2rem; margin-bottom: .3rem; }
.step .who { font-weight: 900; font-size: 1.15rem; letter-spacing: .03em; overflow-wrap: anywhere; }
.step .ship { color: var(--muted); font-size: .78rem; font-weight: 800; letter-spacing: .12em; text-transform: uppercase; }
.ships { display: grid; grid-template-columns: repeat(auto-fill, minmax(10.5rem, 1fr)); gap: .5rem; margin-top: .6rem; }
@media (max-width: 46rem) {
  h1 { font-size: 1.8rem; }
  th, td { padding: .5rem .45rem; }
  .step.p1, .step.p2, .step.p3 { min-height: 0; }
  .control .label { width: 100%; }
  header { position: static; }
  .chips { gap: .45rem .8rem; }
}
[id] { scroll-margin-top: 5rem; }
@media (prefers-reduced-motion: reduce) {
  .brand, .step.p1::after { animation: none; }
  .step.p1::after { display: none; }
}
table.list { font-size: .88rem; }
.list th, .list td { padding: .5rem .55rem; }
td a { text-decoration: none; }
td a:hover { text-decoration: underline; }
a[href*="/watch?tick="]:not(.button) { text-decoration: underline dotted; text-underline-offset: .2em; }
a[href*="/watch?tick="]:not(.button):hover { text-decoration: underline; }
.dash { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(26rem, 100%), 1fr)); gap: 2rem 1rem; margin: 2.2rem 0; }
.dash > .panel { margin: 0; }
.dash table.list { font-size: .85rem; }
.dash .panel .list th { letter-spacing: .05em; }
.dash .panel .list th, .dash .panel .list td { padding-left: .4rem; padding-right: .4rem; }
h3 { margin: 1rem 0 .4rem; font-size: .8rem; font-weight: 800; letter-spacing: .14em; text-transform: uppercase; color: var(--muted); }
table.bars th { width: 8rem; text-transform: none; letter-spacing: 0; font-size: .85rem; font-weight: 600; border-bottom: 1px solid var(--line); }
table.bars td { padding: .35rem .6rem; }
meter { width: 100%; min-width: 8rem; height: .8rem; }
meter::-webkit-meter-bar { background: #0a0d11; border: 1px solid var(--edge-dim); border-radius: 2px; }
meter::-webkit-meter-optimum-value { background: linear-gradient(90deg, #d9e0e6aa, var(--edge)); }
meter::-moz-meter-bar { background: var(--edge); }
th a.sort { color: inherit; text-decoration: none; }
th a.sort:hover, th a.sort.on { color: var(--gold); }
ul.plain { list-style: none; padding: 0; margin: .4rem 0; }
ul.plain li { padding: .25rem 0; border-bottom: 1px solid var(--line); }
.code { display: inline-block; margin: .4rem 0 .8rem; padding: .5rem 1rem; border: 2px solid var(--edge); border-radius: 3px; background: #05070a; font-family: ui-monospace, Consolas, monospace; font-size: 1.7rem; font-weight: 700; letter-spacing: .12em; color: var(--gold); overflow-wrap: anywhere; }
.code.small { font-size: .8rem; letter-spacing: .02em; color: var(--text); }
.code, .seed { user-select: all; }
.gap { color: var(--gold); font-weight: 800; }
tr.lost td { color: var(--muted); }
td.note { white-space: normal; min-width: 16rem; }
.dash .panel .scroll { margin: 0 -.2rem; }
.control .options { display: flex; flex-direction: column; gap: .3rem; }
.chips { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem 1.2rem; padding: .6rem 1rem; }
.chip { padding: .1rem .6rem; border: 1px solid var(--edge-dim); border-radius: 999px; color: var(--muted); text-decoration: none; font-size: .74rem; font-weight: 700; letter-spacing: .04em; }
.chip:hover { color: var(--gold); border-color: var(--gold); }
.chip.on { background: var(--edge); border-color: var(--edge); color: #0b1018; }
.chart { display: block; width: 100%; height: auto; overflow: visible; }
.chart text { fill: var(--muted); font: 600 11px system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
.chart text.val { fill: var(--text); font-weight: 800; }
.chart text.val.in { fill: #0b1018; }
.chart text a { fill: var(--link); }
.chart text a:hover { fill: var(--gold); text-decoration: underline; }
.chart .grid { stroke: var(--line); stroke-width: 1; }
.chart .axis { stroke: var(--edge-dim); stroke-width: 1; }
.chart .s0 { fill: #8f9aa5; }
.chart .s1 { fill: var(--gold); }
.chart .s2 { fill: #338ced; }
.chart .s3 { fill: #00a888; }
.chart .s7 { fill: #eb6263; }
.chart .won { fill: var(--green); }
.chart .lost { fill: var(--bad); }
.chart .dim { fill: #3a434e; }
.chart .l0 { stroke: #8f9aa5; }
.chart .l1 { stroke: var(--gold); }
.chart .l2 { stroke: #338ced; }
.chart .l7 { stroke: #eb6263; }
.chart .k0 { fill: #338ced; }
.chart .k1 { fill: #e76624; }
.chart .k2 { fill: #00a888; }
.chart .k3 { fill: #d28e05; }
.chart .k4 { fill: #e24d8b; }
.chart .k5 { fill: #0aac23; }
.chart .k6 { fill: #9887ef; }
.chart .k7 { fill: #eb6263; }
.chart .c-civilian { fill: #12a98c; }
.chart .c-hostile { fill: #d8402f; }
.chart .c-nebula { fill: #a07af2; }
.chart .c-other { fill: #8f9aa5; }
.chart polyline { fill: none; stroke-width: 2; stroke-linejoin: round; stroke-linecap: round; }
.chart polyline.dash { stroke-dasharray: 5 4; }
.chart circle.pt { stroke: var(--panel); stroke-width: 2; }
.chart .bar:hover, .chart circle.pt:hover { filter: brightness(1.2); }
.chart .range { fill: none; stroke: var(--text); stroke-width: 1.5; }
.chart .range.case { stroke: #0b1018; stroke-width: 4; }
.chart .mark { fill: none; stroke: var(--text); stroke-width: 1.5; stroke-dasharray: 4 3; }
.chart .mark.solid { stroke-width: 2.5; stroke-dasharray: none; }
.chart rect.hit { fill: transparent; }
.chart g:hover > rect.hit { fill: #ffffff0a; }
.chartbox .chart { min-width: 27rem; }
.chartbox .chart.big { min-width: 46rem; }
.chartbox .chart.free { min-width: 0; }
.legend { display: flex; flex-wrap: wrap; gap: .3rem 1rem; margin: .4rem 0 0; color: var(--muted); font-size: .78rem; }
.legend i, i.key { display: inline-block; width: .8rem; height: .8rem; margin-right: .35rem; vertical-align: -.1rem; border-radius: 2px; }
i.s0, i.l0 { background: #8f9aa5; }
i.s1, i.l1 { background: var(--gold); }
i.s2, i.l2 { background: #338ced; }
i.s3 { background: #00a888; }
i.s7, i.l7 { background: #eb6263; }
i.won { background: var(--green); }
i.lost { background: var(--bad); }
i.k0 { background: #338ced; }
i.k1 { background: #e76624; }
i.k2 { background: #00a888; }
i.k3 { background: #d28e05; }
i.k4 { background: #e24d8b; }
i.k5 { background: #0aac23; }
i.k6 { background: #9887ef; }
i.k7 { background: #eb6263; }
i.c-civilian { background: #12a98c; }
i.c-hostile { background: #d8402f; }
i.c-nebula { background: #a07af2; }
i.c-other { background: #8f9aa5; }
.legend i.line { height: .2rem; vertical-align: .2rem; }
.legend i.markkey { width: 3px; height: .9rem; background: var(--text); }
i.dot { display: inline-block; width: .6rem; height: .6rem; margin-right: .45rem; border-radius: 50%; }
.compare { color: var(--muted); font-size: .7rem; font-weight: 700; letter-spacing: .04em; text-transform: none; }
.compare .up { color: var(--green); }
.compare .down { color: var(--bad); }
.wide { grid-column: 1 / -1; }
.cards .compare { display: block; margin-top: .25rem; }
a.fn { margin-left: .2rem; font-size: .7rem; font-weight: 800; vertical-align: .25em; text-decoration: none; color: var(--gold); }
a.fn:hover { text-decoration: underline; }
.fnmark { color: var(--gold); }
p.versus { margin: .5rem 0 0; }
p.versus b { color: var(--text); }
.panel p.vs { position: absolute; top: -.95rem; right: 1rem; margin: 0; padding: .15rem .5rem; display: flex; flex-wrap: wrap; align-items: center; gap: .3rem; background: var(--panel2); border: 1px solid var(--edge-dim); border-radius: 999px; }
.vs .label { margin-right: .2rem; color: var(--muted); font-size: .66rem; font-weight: 800; letter-spacing: .14em; text-transform: uppercase; }
@media (max-width: 60rem) {
  .panel p.vs { position: static; margin: .2rem 0 .6rem; border: 0; background: none; padding: 0; border-radius: 0; }
}
.dash .panel p.vs { position: static; margin: .2rem 0 .6rem; border: 0; background: none; padding: 0; border-radius: 0; }
.yroot:not(.yon-short) .yl-short, .yroot:not(.yon-route) .yl-route, .yroot:not(.yon-ceiling) .yl-ceiling, .yroot:not(.yon-map) .yl-map, .yroot.ytop-none .yany, .yroot .yt { display: none; }
.yroot:not(.yon-short):not(.yon-route):not(.yon-ceiling) .ymeans { display: none; }
.yroot.ytop-none .yt-none, .yroot.ytop-short .yt-short, .yroot.ytop-route .yt-route, .yroot.ytop-ceiling .yt-ceiling, .yroot.ytop-map .yt-map { display: block; }
.chart .yard { fill: none; stroke-width: 2.5; }
.chart .yard.case { stroke: var(--panel); stroke-width: 6; stroke-linecap: round; }
.chart .ly-short { stroke: #d0803a; stroke-dasharray: 2 4; }
.chart .ly-route { stroke: #00a888; stroke-dasharray: 8 4; }
.chart .ly-ceiling { stroke: #d95fb0; }
.chart .ly-map { stroke: #f4e04d; stroke-dasharray: 12 3 2 3; }
i.ly-short { background: #d0803a; }
i.ly-route { background: #00a888; }
i.ly-ceiling { background: #d95fb0; }
i.ly-map { background: #f4e04d; }
.chart text.mval { fill: var(--text); font-weight: 700; paint-order: stroke; stroke: var(--panel); stroke-width: 3px; stroke-linejoin: round; }
table.yards th.yl-short, table.yards th.yl-route, table.yards th.yl-ceiling, table.yards th.yl-map { white-space: nowrap; }
.versus.yards th, .versus.yards td { padding-left: .45rem; padding-right: .45rem; }
.versus.yards th.yl { white-space: normal; vertical-align: bottom; }
table.versus { width: auto; min-width: min(30rem, 100%); margin-top: .7rem; font-size: .85rem; }
.versus th, .versus td { padding: .32rem .7rem; }
.versus th { letter-spacing: .06em; }
.versus th .runs, .versus td .runs { margin-left: .15rem; padding: 0 .3rem; border: 1px solid var(--edge-dim); border-radius: 999px; letter-spacing: 0; }
.versus td.plus, .versus td.minus { font-weight: 700; }
.versus td:first-child b { display: inline-block; min-width: 1rem; color: var(--gold); }
.chart text.delta { fill: var(--text); font-weight: 800; paint-order: stroke; stroke: var(--panel); stroke-width: 3px; stroke-linejoin: round; }
.chart text.delta.up { fill: var(--green); }
.chart text.delta.down { fill: var(--bad); }
ul.sources li { display: flex; flex-direction: column; gap: .1rem; }
ul.read { margin: .4rem 0; padding-left: 1.2rem; color: var(--muted); font-size: .88rem; }
ul.read li { margin: .3rem 0; }
ul.read b { color: var(--text); }
.dash > div { min-width: 0; }
table.log td:first-child { white-space: nowrap; }
table.log td.actions a { white-space: nowrap; }
.cardgroups { margin: .6rem 0 .4rem; }
.cardgroup { --accent: var(--edge); display: grid; grid-template-columns: 10rem 1fr; gap: .4rem 1rem; align-items: start; padding: .6rem 0; border-top: 1px solid var(--line); }
.cardgroup:first-child { border-top: 0; }
.cardgroup h3 { margin: .9rem 0 0; color: var(--accent); }
.cardgroup .cards { margin: 0; }
.cardgroup .cards div { border-left-color: var(--accent); }
.cardgroup.g-demos { --accent: #d9e0e6; }
.cardgroup.g-runs { --accent: #91e27c; }
.cardgroup.g-time { --accent: #6ec3ff; }
.cardgroup.g-score { --accent: #ffe65e; }
.cardgroup.g-cycle { --accent: #c9a2ff; }
.cardgroup.g-run { --accent: #5fd4c4; }
.cardgroup.g-win { --accent: #ffa95e; }
@media (max-width: 46rem) {
  .cardgroup { grid-template-columns: 1fr; }
  .cardgroup h3 { margin-top: .3rem; }
}
p.actions { display: flex; flex-wrap: wrap; gap: .4rem 1rem; align-items: center; margin: 1.4rem 0 .6rem; }
td.wrap { white-space: normal; }
td time { white-space: normal; }
.nw { white-space: nowrap; }
table.runs, table.runlog { font-size: .88rem; }
table.runs th, table.runs td, table.runlog th, table.runlog td { padding-left: .5rem; padding-right: .5rem; }
table.runs td.note { min-width: 11rem; }
table.runs tr.group th { color: var(--gold); padding-top: 1.1rem; }
.panel.github { margin-top: 2.6rem; }
.up { color: var(--green); font-size: .85em; }
.down { color: var(--bad); font-size: .85em; }
.watch { --scale: 1; position: relative; width: min(calc(var(--scale) * 100%), calc(100vw - 2rem)); margin: 1rem 0 0 calc(50% - min(var(--scale) * 50%, 50vw - 1rem)); border: 1px solid var(--edge-dim); background: #000; }
.watch:fullscreen { width: 100%; margin: 0; border: 0; display: flex; align-items: center; justify-content: center; }
.sw { position: relative; }
.sw > input { position: absolute; width: 1px; height: 1px; margin: 0; opacity: 0; }
.sw > label { display: inline-block; margin: 0 -2px .8rem 0; padding: .2rem .7rem; border: 2px solid var(--edge-dim); background: #0a0d11; color: var(--muted); font-size: .72rem; font-weight: 800; letter-spacing: .08em; text-transform: uppercase; cursor: pointer; user-select: none; }
.sw > label:hover { position: relative; color: var(--gold); border-color: var(--gold); }
.sw > input:checked + label { position: relative; background: var(--edge); border-color: var(--edge); color: #0b1018; }
.sw > input:focus-visible + label { position: relative; outline: 2px solid var(--gold); outline-offset: 2px; }
.sw > .pane { display: none; }
.sw > input:nth-of-type(1):checked ~ .p1, .sw > input:nth-of-type(2):checked ~ .p2, .sw > input:nth-of-type(3):checked ~ .p3, .sw > input:nth-of-type(4):checked ~ .p4, .sw > input:nth-of-type(5):checked ~ .p5, .sw > input:nth-of-type(6):checked ~ .p6, .sw > input:nth-of-type(7):checked ~ .p7, .sw > input:nth-of-type(8):checked ~ .p8, .sw > input:nth-of-type(9):checked ~ .p9, .sw > input:nth-of-type(10):checked ~ .p10, .sw > input:nth-of-type(11):checked ~ .p11, .sw > input:nth-of-type(12):checked ~ .p12, .sw > input:nth-of-type(13):checked ~ .p13 { display: block; }
.pane > :first-child { margin-top: 0; }
.facts { margin: 1rem 0 1.4rem; border: 2px solid var(--edge); border-radius: 3px; background: linear-gradient(180deg, var(--panel2), var(--panel)); box-shadow: inset 0 0 0 1px #000a, 0 10px 30px #0009; }
.facts table.kv, table.kv.plain { width: 100%; min-width: 0; border: 0; background: none; box-shadow: none; }
.facts .kv tbody { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(26rem, 100%), 1fr)); gap: 0 1.5rem; }
.facts .kv tr { display: grid; grid-template-columns: 8.5rem minmax(0, 1fr); align-items: baseline; border-bottom: 1px solid var(--line); }
.facts .kv th, .facts .kv td, .facts .kv tr:nth-child(even) td, .facts .kv tr:hover td { border: 0; background: none; }
.facts .kv th { width: auto; }
.facts .kv td { white-space: normal; overflow-wrap: anywhere; }
.said { white-space: pre-wrap; overflow-wrap: anywhere; }
.break { overflow-wrap: anywhere; }
details.fold { border-top: 1px solid var(--edge-dim); }
details.fold > summary { padding: .45rem .8rem; color: var(--link); font-size: .82rem; font-weight: 800; letter-spacing: .1em; text-transform: uppercase; cursor: pointer; }
details.fold > summary:hover { color: var(--gold); }
.cards.records { grid-template-columns: repeat(auto-fit, minmax(min(16rem, 100%), 1fr)); }
.cards .sub { display: block; margin-top: .15rem; font-size: .72rem; font-weight: 600; letter-spacing: .01em; text-transform: none; }
.tag.info { color: #7cc0ff; border-color: #338ced99; }
.tag.big { margin: .1rem .15rem .1rem 0; padding: .1rem .5rem; color: var(--text); font-size: .8rem; font-weight: 600; letter-spacing: 0; text-transform: none; }
td.plus { color: var(--green); }
td.minus { color: var(--bad); }
.book td { vertical-align: top; }
.book p { margin: 0 0 .2rem; }
.book td.wrap { min-width: 14rem; }
@media (max-width: 46rem) {
  .book, .book tbody, .book tr { display: block; }
  .book thead { display: none; }
  .book tr { padding: .45rem .1rem; border-bottom: 1px solid var(--edge-dim); }
  .book td, .book td.wrap, .book tr:nth-child(even) td { display: block; min-width: 0; padding: .1rem 0; border: 0; background: none; }
  .book tr td.num, .book tr:nth-child(even) td.num { display: inline-block; padding-right: .8rem; }
  .book td.num + td.num::before { content: "sector "; }
}
span.plus { color: var(--green); }
span.minus { color: var(--bad); }
tr.sum td { border-top: 2px solid var(--edge-dim); font-weight: 800; }
.dash.two { grid-template-columns: repeat(auto-fit, minmax(min(20rem, 100%), 1fr)); gap: .4rem 2rem; margin: 0; }
.kindsrun { max-width: 36rem; }
.cards.took { grid-template-columns: repeat(auto-fill, minmax(min(15rem, 100%), 1fr)); }
.cards .sub.delta.up { color: var(--green); }
.cards .sub.delta.down { color: var(--bad); }
.cards b.plus { color: var(--green); }
.cards b.minus { color: var(--bad); }
.cards.four { grid-template-columns: repeat(4, 1fr); }
@media (max-width: 58rem) {
  .cards.four { grid-template-columns: 1fr 1fr; }
}
th.side { text-align: center; }
.cards.took div { text-transform: none; letter-spacing: .02em; font-size: .8rem; border-left-color: var(--text); }
.cards.took .yl-short { border-left-color: #d0803a; }
.cards.took .yl-route { border-left-color: #00a888; }
.cards.took .yl-ceiling { border-left-color: #d95fb0; }
.cards.took .yl-map { border-left-color: #f4e04d; }
.dash.two h3 b { float: right; color: var(--text); font-size: 1rem; letter-spacing: 0; }
.weapons table.list th, .weapons table.list td { padding-left: .3rem; padding-right: .3rem; }
.weapons table.list th { letter-spacing: 0; }
.keyed { margin-top: .5rem; }
.sectors td:first-child b { display: inline-block; min-width: 1rem; color: var(--gold); }
svg.sym { width: 1.35rem; height: 1.35rem; fill: none; stroke: currentColor; stroke-width: 1.8; stroke-linecap: round; stroke-linejoin: round; }
.systems { display: flex; flex-wrap: wrap; align-items: flex-end; gap: .6rem .1rem; margin: .2rem 0 .5rem; }
.sys { position: relative; display: flex; flex-direction: column; align-items: center; width: 4.4rem; color: var(--text); text-align: center; }
.sys .bars { width: 2.75rem; height: 5rem; }
.sys.reactor { width: 7rem; }
.sys.reactor .bars { width: 6rem; }
.bars rect.start, i.lv.start { fill: var(--green); background: var(--green); }
.bars rect.up, i.lv.up { fill: var(--gold); background: var(--gold); }
.bars rect.none { fill: #ffffff08; stroke: #4b5663; stroke-width: 1; }
i.lv.none { border: 1px solid #4b5663; background: none; }
.sys b { font-size: 1.05rem; line-height: 1.3; }
.sys span { color: var(--muted); font-size: .7rem; line-height: 1.2; }
.sys.fresh svg.sym { color: var(--gold); }
.sys.fresh::after { content: "new"; }
.sys.fresh::after, .freshmark { color: var(--gold); font-size: .62rem; font-weight: 800; letter-spacing: .08em; text-transform: uppercase; }
i.gap { align-self: stretch; width: 1px; margin: .4rem .5rem; background: var(--edge-dim); }
.stores { display: grid; grid-template-columns: repeat(auto-fill, minmax(min(15rem, 100%), 1fr)); gap: .8rem; }
.store { padding: .5rem .8rem; border: 1px solid var(--edge-dim); border-radius: 3px; background: #0a0d11; }
.store h3 { margin: 0 0 .2rem; }
.store h3 .at { float: right; }
.store li { display: flex; justify-content: space-between; gap: 1rem; font-size: .85rem; }
.store li.taken { color: var(--green); font-weight: 700; }
.scroll.tall { max-height: 36rem; overflow-y: auto; }
.tall thead th { position: sticky; top: 0; z-index: 1; background: var(--panel2); }
.runlines td { padding-top: .25rem; padding-bottom: .25rem; }
.runlines td.wrap { width: 100%; min-width: 14rem; }
.logkinds { padding: 0 0 .7rem; gap: .3rem; }
button.chip { border: 1px solid var(--edge-dim); background: none; color: var(--muted); box-shadow: none; letter-spacing: .04em; text-transform: none; font-size: .74rem; padding: .1rem .6rem; }
button.chip.on { background: var(--edge); color: #0b1018; }
.off-things tr.g-things, .off-upgrades tr.g-upgrades, .off-fights tr.g-fights, .off-events tr.g-events, .off-speed tr.g-speed, .off-way tr.g-way { display: none; }
@media (max-width: 46rem) {
  .facts .kv tr { grid-template-columns: 7rem minmax(0, 1fr); }
  .sys { width: 3.6rem; }
  .systems i.gap { display: none; }
  .sw > label { padding: .2rem .5rem; letter-spacing: .04em; }
  .cards { grid-template-columns: repeat(auto-fill, minmax(min(11rem, calc(50% - .3rem)), 1fr)); }
  .cards div { padding: .6rem .7rem; letter-spacing: .05em; }
  .cards b { font-size: 1.25rem; }
}
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(</style></head>
<body><header><span class="brand">FTL: REWIND</span><span class="muted">Run report</span></header>
<main><noscript><p class="banner">A script in this file draws the report: allow scripts for it.</p></noscript></main>
<footer><span id="made"></span> <a href="https://github.com/strcat32/FTL-Rewind" rel="noopener noreferrer">FTL: Rewind on GitHub</a> · FTL: Faster Than Light is © Subset Games.</footer>
<script type="application/json" id="run">)rewind_report")
REWIND_REPORT_RUN()
REWIND_REPORT_TEXT(R"rewind_report(</script>
<script type="text/plain" id="demo">)rewind_report")
REWIND_REPORT_DEMO()
REWIND_REPORT_TEXT(R"rewind_report(</script>
<script>)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(
"use strict";
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const markupModule = (() => {
// HTML as text, safe by default: everything put into `html` is escaped unless it is already Html. And how numbers, times
// and dates are written. Nothing here needs the server: a run's report draws with the same code in the browser
// (scripts/report.ts).
class Html {
    s;
    constructor(s) { this.s = s; }
    toString() { return this.s; }
}
const ESC = { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" };
const esc = (v) => String(v ?? "").replace(/[&<>"']/g, (c) => ESC[c]);
function part(v) {
    if (v instanceof Html)
        return v.s;
    if (Array.isArray(v))
        return v.map(part).join("");
    if (v === null || v === undefined || v === false)
        return "";
    return esc(v);
}
function html(strings, ...values) {
    let out = strings[0];
    for (let i = 0; i < values.length; i++)
        out += part(values[i]) + strings[i + 1];
    return new Html(out);
}
// A text cut inside a character pair made whole (the half a cut left becomes U+FFFD): encodeURIComponent throws on
// such a half.
const whole = (s) => s.replace(/[\uD800-\uDBFF](?![\uDC00-\uDFFF])|(?<![\uD800-\uDBFF])[\uDC00-\uDFFF]/g, String.fromCharCode(0xfffd));
// A part of a page that fails to draw (a stored value nobody expected) shows a line in its place: the rest of the
// page, and the admin's forms on it, stay.
function guarded(draw) {
    try {
        return draw();
    }
    catch (e) {
        console.error(e);
        return html `<p class="muted">This part can't be shown.</p>`;
    }
}
// A number as the pages write it: 1,234 or 12.5; – for none.
const num = (x, digits = 0) => x === null || x === undefined || !Number.isFinite(Number(x)) ? "–" : Number(x).toLocaleString("en", { maximumFractionDigits: digits, minimumFractionDigits: digits });
const count = (x) => Math.round(x).toLocaleString("en");
// A file's size: "0.4 MB", a small one's "38 KB".
const fileSize = (bytes) => (bytes < 1000 * 1024 ? `${Math.max(1, Math.round(bytes / 1024))} KB` : `${(bytes / 1048576).toFixed(1)} MB`);
const percent = (part, of, digits = 0) => (of > 0 ? `${((100 * part) / of).toFixed(digits)} %` : "–");
// A time in ticks (60 a second), cut to hundredths, not rounded: as the game's own timer and the player's clock show it.
function ticks(t) {
    if (t === null || t === undefined)
        return "–";
    const cs = Math.floor((t * 100) / 60);
    const h = Math.floor(cs / 360000), m = Math.floor(cs / 6000) % 60, s = Math.floor(cs / 100) % 60, c = cs % 100;
    const p = (n) => String(n).padStart(2, "0");
    return `${h ? `${h}:${p(m)}` : m}:${p(s)}.${p(c)}`;
}
// ... and to the second, where a list of moments needs no hundredths.
const clock = (t) => (t === null || t === undefined ? "–" : ticks(t).slice(0, -3));
function date(ms) {
    if (!ms)
        return html `–`;
    const iso = new Date(ms).toISOString();
    // (Two parts that may go on two lines: a table fits without scrolling sideways.)
    return html `<time datetime="${iso}"><span class="nw">${iso.slice(0, 10)}</span> <span class="nw">${iso.slice(11, 16)} UTC</span></time>`;
}
// One box, several views of it: a row of small tabs, each showing its own pane. No script and no page load: radio
// buttons the style sheet reads (.sw). `id` is the box's own on its page; a pane left out (null) has no tab.
const MAX_PANES = 13;
function switched(id, panes, first = 0) {
    const shown = panes.filter((p) => p !== null).slice(0, MAX_PANES);
    if (!shown.length)
        return html ``;
    if (shown.length === 1)
        return shown[0][1];
    const on = Math.min(first, shown.length - 1);
    return html `<div class="sw">${shown.map(([label, , title], i) => html `<input type="radio" name="${id}" id="${id}-${i}"${i === on ? html ` checked` : ""}><label for="${id}-${i}"${title ? html ` title="${title}"` : ""}>${label}</label>`)}${shown.map(([, pane], i) => html `<div class="pane p${i + 1}">${pane}</div>`)}</div>`;
}
// What is worth a look only now and then, folded away under its name. No script: a <details>.
const fold = (title, body) => html `<details class="fold"><summary>${title}</summary>${body}</details>`;
return { html, guarded, num, fileSize, percent, ticks, clock, MAX_PANES, switched, fold };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const shipsModule = (() => {
// FTL's 28 player ships, by blueprint name (as META `ship` holds it).
const CLASSES = [
    ["PLAYER_SHIP_HARD", "Kestrel", ["A", "B", "C"]],
    ["PLAYER_SHIP_CIRCLE", "Engi", ["A", "B", "C"]],
    ["PLAYER_SHIP_FED", "Federation", ["A", "B", "C"]],
    ["PLAYER_SHIP_ENERGY", "Zoltan", ["A", "B", "C"]],
    ["PLAYER_SHIP_MANTIS", "Mantis", ["A", "B", "C"]],
    ["PLAYER_SHIP_JELLY", "Slug", ["A", "B", "C"]],
    ["PLAYER_SHIP_ROCK", "Rock", ["A", "B", "C"]],
    ["PLAYER_SHIP_STEALTH", "Stealth", ["A", "B", "C"]],
    ["PLAYER_SHIP_ANAEROBIC", "Lanius", ["A", "B"]],
    ["PLAYER_SHIP_CRYSTAL", "Crystal", ["A", "B"]],
];
const SHIPS = CLASSES.flatMap(([base, name, layouts]) => layouts.map((layout, i) => ({ id: i === 0 ? base : `${base}_${i + 1}`, name, layout })));
const BY_ID = new Map(SHIPS.map((s) => [s.id, s]));
function ship(id) {
    return id ? BY_ID.get(id) : undefined;
}
function shipLabel(id) {
    const s = ship(id);
    // (Another blueprint's name as it is, no longer than a name is.)
    return s ? `${s.name} ${s.layout}` : (id ?? "?").slice(0, 40);
}
const DIFFICULTIES = ["Easy", "Normal", "Hard"];
return { SHIPS, shipLabel, DIFFICULTIES };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const namesDataModule = (() => {
// Made by scripts/names.ts from FTL's own data: don't edit.
// The names FTL shows for its weapons, drones and augments, for the enemy ships' classes and for the crew's species, by
// blueprint.
const WEAPONS = {
    ANTI_DRONE_ION: "Drone Laser",
    ARTILLERY_BOSS_1: "Boss Laser",
    ARTILLERY_BOSS_2: "Boss Missile",
    ARTILLERY_BOSS_3: "Boss Beam",
    ARTILLERY_BOSS_4: "Boss Ion",
    ARTILLERY_FED: "Artillery Beam",
    ARTILLERY_FED_C: "Flak Artillery",
    BEAM_1: "Mini Beam",
    BEAM_2: "Halberd Beam",
    BEAM_3: "Glaive Beam",
    BEAM_BIO: "Anti-Bio Beam",
    BEAM_FIRE: "Fire Beam",
    BEAM_HULL: "Hull Beam",
    BEAM_LONG: "Pike Beam",
    BOMB_1: "Small Bomb",
    BOMB_BREACH_1: "Breach Bomb I",
    BOMB_BREACH_2: "Breach Bomb II",
    BOMB_FIRE: "Fire Bomb",
    BOMB_HEAL: "Healing Burst",
    BOMB_HEAL_SYSTEM: "Repair Burst",
    BOMB_ION: "Ion Bomb",
    BOMB_LOCK: "Crystal Lockdown Bomb",
    BOMB_STUN: "Stun Bomb",
    CRYSTAL_1: "Crystal Shard",
    CRYSTAL_BURST_1: "Crystal Burst I",
    CRYSTAL_BURST_2: "Crystal Burst II",
    CRYSTAL_HEAVY_1: "Heavy Crystal I",
    CRYSTAL_HEAVY_2: "Heavy Crystal II",
    DRONE_BEAM: "Drone Beam",
    DRONE_BEAM2: "Mini Beam",
    DRONE_FIREBEAM: "Fire Beam",
    DRONE_ION: "Ion Blast",
    DRONE_LASER: "Drone Laser",
    DRONE_LASER_2: "Drone Laser 2",
    DRONE_MISSILE: "Drone Missile",
    ION_1: "Ion Blast",
    ION_2: "Heavy Ion",
    ION_4: "Ion Blast II",
    ION_CHAINGUN: "Chain Ion",
    ION_CHARGEGUN: "Ion Charger",
    ION_STUN: "Ion Stunner",
    LASER_BURST_1: "Basic Laser",
    LASER_BURST_2: "Dual Lasers",
    LASER_BURST_2_A: "Burst Laser I",
    LASER_BURST_3: "Burst Laser II",
    LASER_BURST_5: "Burst Laser III",
    LASER_CHAINGUN: "Chain Burst Laser",
    LASER_CHAINGUN_2: "Chain Vulcan",
    LASER_CHARGEGUN: "Laser Charger",
    LASER_CHARGEGUN_2: "Laser Charger II",
    LASER_CHARGEGUN_PLAYER: "Laser Charger",
    LASER_HEAVY_1: "Heavy Laser I",
    LASER_HEAVY_1_SP: "Heavy Pierce Laser I",
    LASER_HEAVY_2: "Heavy Laser II",
    LASER_HULL_1: "Hull Smasher Laser",
    LASER_HULL_2: "Hull Smasher Laser II",
    MISSILES_1: "Leto Missiles",
    MISSILES_2: "Artemis Missiles",
    MISSILES_2_PLAYER: "Artemis Missiles",
    MISSILES_3: "Hermes Missile",
    MISSILES_BREACH: "Breach Missiles",
    MISSILES_BURST: "Pegasus Missile",
    MISSILES_HULL: "Hull Missile",
    MISSILE_CHARGEGUN: "Swarm Missiles",
    PDS_SHOT: "PDS SHOT",
    SHOTGUN: "Flak Gun I",
    SHOTGUN_2: "Flak Gun II",
    SHOTGUN_PLAYER: "Adv. Flak Gun",
};
const DRONES = {
    ANTI_DRONE: "Anti-Combat Drone",
    BATTLE: "Anti-Personnel Drone",
    BOARDER: "Boarding Drone",
    BOARDER_BOSS: "Boarding Drone",
    BOARDER_ION: "Ion Intruder Drone",
    BOSS_DEFENSE_2: "Defense Drone II",
    COMBAT_1: "Combat Drone I",
    COMBAT_2: "Combat Drone II",
    COMBAT_BEAM: "Anti-Ship Beam Drone I",
    COMBAT_BEAM_2: "Anti-Ship Beam Drone II",
    COMBAT_FIRE: "Anti-Ship Fire Drone",
    COMBAT_ION: "Anti-Ship Ion Drone I",
    COMBAT_MISSILE: "Anti-Ship Missile Drone I",
    DEFENSE_1: "Defense Drone I",
    DEFENSE_2: "Defense Drone II",
    DEFENSE_2_ENEMY: "Defense Drone II",
    DRONE_HACKING: "Hacking Drone",
    DRONE_SHIELD: "Shield Overcharger",
    DRONE_SHIELD_PLAYER: "Shield Overcharger",
    REPAIR: "System Repair Drone",
    SHIP_REPAIR: "Hull Repair",
};
const AUGMENTS = {
    ADV_SCANNERS: "Long-Ranged Scanners",
    AUTO_COOLDOWN: "Automated Re-loader",
    BACKUP_DNA: "Backup DNA Bank",
    BATTERY_BOOSTER: "Battery Charger",
    CLOAK_FIRE: "Stealth Weapons",
    CREW_STIMS: "Mantis Pheromones",
    CRYSTAL_SHARDS: "Crystal Vengeance",
    DEFENSE_SCRAMBLER: "Defense Scrambler",
    DRONE_RECOVERY: "Drone Recovery Arm",
    DRONE_SPEED: "Drone Reactor Booster",
    ENERGY_SHIELD: "Zoltan Shield",
    EXPLOSIVE_REPLICATOR: "Explosive Replicator",
    FIRE_EXTINGUISHERS: "Fire Suppression",
    FLEET_DISTRACTION: "Distraction Buoys",
    FTL_BOOSTER: "FTL Recharge Booster",
    FTL_JAMMER: "FTL Jammer",
    FTL_JUMPER: "Adv. FTL Navigation",
    HACKING_STUN: "Hacking Stun",
    ION_ARMOR: "Reverse Ion Field",
    LIFE_SCANNER: "Lifeform Scanner",
    NANO_MEDBAY: "Engi Med-bot Dispersal",
    O2_MASKS: "Emergency Respirators",
    REPAIR_ARM: "Repair Arm",
    ROCK_ARMOR: "Rock Plating",
    SCRAP_COLLECTOR: "Scrap Recovery Arm",
    SHIELD_RECHARGE: "Shield Charge Booster",
    SLUG_GEL: "Slug Repair Gel",
    STASIS_POD: "Damaged Stasis Pod",
    SYSTEM_CASING: "Titanium System Casing",
    TELEPORT_HEAL: "Reconstructive Teleport",
    WEAPON_PREIGNITE: "Weapon Pre-igniter",
    ZOLTAN_BYPASS: "Zoltan Shield Bypass",
};
const ENEMIES = {
    ANAEROBIC_BOMBER: "Lanius Bomber",
    ANAEROBIC_SCOUT: "Lanius Scout",
    AUTO_ASSAULT: "Auto-Assault",
    AUTO_ASSAULT_DLC: "Auto-Hacker",
    AUTO_BASIC: "Auto-Scout",
    AUTO_BASIC_DLC: "Auto-Surveyor",
    BOSS_1: "Rebel Flagship",
    BOSS_1_EASY: "Rebel Flagship",
    BOSS_1_EASY_DLC: "Rebel Flagship",
    BOSS_1_HARD: "Rebel Flagship",
    BOSS_1_HARD_DLC: "Rebel Flagship",
    BOSS_1_NORMAL: "Rebel Flagship",
    BOSS_1_NORMAL_DLC: "Rebel Flagship",
    BOSS_2: "Rebel Flagship",
    BOSS_2_EASY: "Rebel Flagship",
    BOSS_2_EASY_DLC: "Rebel Flagship",
    BOSS_2_HARD: "Rebel Flagship",
    BOSS_2_HARD_DLC: "Rebel Flagship",
    BOSS_2_NORMAL: "Rebel Flagship",
    BOSS_2_NORMAL_DLC: "Rebel Flagship",
    BOSS_3: "Rebel Flagship",
    BOSS_3_EASY: "Rebel Flagship",
    BOSS_3_EASY_DLC: "Rebel Flagship",
    BOSS_3_HARD: "Rebel Flagship",
    BOSS_3_HARD_DLC: "Rebel Flagship",
    BOSS_3_NORMAL: "Rebel Flagship",
    BOSS_3_NORMAL_DLC: "Rebel Flagship",
    BOSS_DEMO: "Flagship Construction",
    BOSS_SPECIAL: "Flagship Construction",
    CIRCLE_BOMBER: "Engi Bomber",
    CIRCLE_BOMBER_DLC: "Engi Hacker",
    CIRCLE_SCOUT: "Engi Scout",
    CIRCLE_SCOUT_DLC: "Engi Outrider",
    CRYSTAL_BOMBER: "Crystal Bomber",
    CRYSTAL_BOMBER_DLC: "Crystal Instigator",
    CRYSTAL_SCOUT: "Crystal Scout",
    CRYSTAL_SCOUT_DLC: "Crystal Outrider",
    DEFAULT: "Rebel Rigger",
    FED_BOMBER: "Federation Bomber",
    FED_BOMBER_DLC: "Federation Hacker",
    FED_BOMBER_P: "Pirate Bomber",
    FED_BOMBER_P_DLC: "Pirate Hacker",
    FED_SCOUT: "Federation Scout",
    FED_SCOUT_DLC: "Federation Outrider",
    FED_SCOUT_P: "Pirate Scout",
    FED_SCOUT_P_DLC: "Pirate Outrider",
    IMPOSSIBLE_PIRATE: "Impossible Pirate",
    JELLY_BUTTON: "Slug Interceptor",
    JELLY_BUTTON_DLC: "Slug Scout",
    JELLY_BUTTON_P: "Pirate Interceptor",
    JELLY_BUTTON_P_DLC: "Pirate Scout",
    JELLY_CROISSANT: "Slug Light-Cruiser",
    JELLY_CROISSANT_DLC: "Slug Light-Surveyor",
    JELLY_CROISSANT_P: "Pirate Light-Cruiser",
    JELLY_CROISSANT_P_DLC: "Pirate Light-Surveyor",
    JELLY_TRUFFLE: "Slug Assault",
    JELLY_TRUFFLE_DLC: "Slug Instigator",
    JELLY_TRUFFLE_P: "Pirate Assault",
    JELLY_TRUFFLE_P_DLC: "Pirate Instigator",
    LONG_ELITE_HARD: "Rebel Elite",
    LONG_ELITE_MED: "Rebel Elite",
    MANTIS_BOMBER: "Mantis Bomber",
    MANTIS_BOMBER_DLC: "Mantis Aggressor",
    MANTIS_BOMBER_P: "Pirate Bomber",
    MANTIS_BOMBER_P_DLC: "Pirate Aggressor",
    MANTIS_FIGHTER: "Mantis Fighter",
    MANTIS_FIGHTER_DLC: "Mantis Assault",
    MANTIS_FIGHTER_P: "Pirate Fighter",
    MANTIS_FIGHTER_P_DLC: "Pirate Assault",
    MANTIS_SCOUT: "Mantis Scout",
    MANTIS_SCOUT_DLC: "Mantis Interceptor",
    MANTIS_SCOUT_P: "Pirate Scout",
    MANTIS_SCOUT_P_DLC: "Pirate Interceptor",
    REBEL_FAT: "Rebel Rigger",
    REBEL_FAT_DLC: "Rebel Disruptor",
    REBEL_FAT_P: "Pirate Rigger",
    REBEL_FAT_P_DLC: "Pirate Disruptor",
    REBEL_SKINNY: "Rebel Fighter",
    REBEL_SKINNY_DLC: "Rebel Invader",
    REBEL_SKINNY_ELITE: "Elite Fighter",
    REBEL_SKINNY_ELITE_DLC: "Elite Assault",
    REBEL_SKINNY_P: "Pirate Fighter",
    REBEL_SKINNY_P_DLC: "Pirate Invader",
    REBEL_TRANSPORT: "Rebel Transport",
    ROCK_ASSAULT: "Rock Assault",
    ROCK_ASSAULT_DLC: "Rock Aggressor",
    ROCK_ASSAULT_ELITE: "Rock Assault",
    ROCK_FIGHT: "Rock Fighter",
    ROCK_FIGHT_DLC: "Rock Interceptor",
    ROCK_FIGHT_P: "Pirate Fighter",
    ROCK_FIGHT_P_DLC: "Pirate Interceptor",
    ROCK_SCOUT: "Rock Scout",
    ROCK_SCOUT_DLC: "Rock Investigator",
    ROCK_SCOUT_P: "Pirate Scout",
    ROCK_SCOUT_P_DLC: "Pirate Investigator",
    TUTORIAL_PIRATE: "Pirate",
    ZOLTAN_BOMBER: "Energy Bomber",
    ZOLTAN_BOMBER_DLC: "Energy Hacker",
    ZOLTAN_BOMBER_P: "Pirate Bomber",
    ZOLTAN_BOMBER_P_DLC: "Pirate Hacker",
    ZOLTAN_FIGHTER: "Energy Fighter",
    ZOLTAN_FIGHTER_DLC: "Energy Instigator",
    ZOLTAN_FIGHTER_P: "Pirate Fighter",
    ZOLTAN_FIGHTER_P_DLC: "Pirate Instigator",
    ZOLTAN_PEACE: "Energy Fighter",
};
const SPECIES = {
    anaerobic: "Lanius",
    battle: "Battle",
    crystal: "Crystal",
    energy: "Zoltan",
    engi: "Engi",
    human: "Human",
    mantis: "Mantis",
    repair: "Repair",
    rock: "Rockman",
    slug: "Slug",
};
// The level a system has when it is bought, and the highest it can have.
const SYSTEM_LEVELS = {
    shields: [2, 8],
    engines: [2, 8],
    oxygen: [1, 3],
    weapons: [4, 8],
    drones: [2, 8],
    medbay: [1, 3],
    clonebay: [1, 3],
    teleporter: [1, 3],
    cloaking: [1, 3],
    artillery: [2, 4],
    mind: [1, 3],
    hacking: [1, 3],
    pilot: [1, 3],
    sensors: [1, 3],
    doors: [1, 3],
    battery: [1, 2],
};
// Each player ship's systems and their levels at the start, and its reactor.
const START_LEVELS = {
    PLAYER_SHIP_HARD: "shields=2,engines=2,oxygen=1,weapons=3,medbay=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_HARD_2: "shields=2,engines=2,oxygen=1,weapons=4,medbay=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_HARD_3: "shields=2,engines=2,oxygen=1,weapons=2,clonebay=1,pilot=1,sensors=2,doors=1,reactor=7",
    PLAYER_SHIP_CIRCLE: "shields=2,engines=2,oxygen=1,weapons=3,drones=3,medbay=1,pilot=1,sensors=1,doors=1,reactor=10",
    PLAYER_SHIP_CIRCLE_2: "shields=2,engines=1,oxygen=1,weapons=3,drones=3,medbay=1,pilot=1,doors=1,reactor=9",
    PLAYER_SHIP_CIRCLE_3: "shields=2,engines=2,oxygen=1,weapons=1,drones=2,clonebay=1,hacking=1,pilot=1,sensors=1,doors=1,reactor=9",
    PLAYER_SHIP_FED: "shields=2,engines=2,oxygen=1,weapons=2,medbay=1,artillery=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_FED_2: "shields=2,engines=2,oxygen=1,weapons=2,medbay=1,artillery=2,pilot=1,sensors=1,doors=1,reactor=9",
    PLAYER_SHIP_FED_3: "shields=2,engines=2,oxygen=1,weapons=1,clonebay=2,teleporter=1,artillery=1,pilot=1,sensors=1,doors=1,reactor=7",
    PLAYER_SHIP_ENERGY: "shields=2,engines=1,oxygen=1,weapons=3,medbay=1,pilot=1,sensors=1,doors=2,reactor=5",
    PLAYER_SHIP_ENERGY_2: "shields=1,engines=2,oxygen=1,weapons=4,medbay=1,pilot=1,sensors=1,doors=1,reactor=5",
    PLAYER_SHIP_ENERGY_3: "shields=2,engines=2,oxygen=1,weapons=2,drones=3,clonebay=1,pilot=1,sensors=1,doors=1,battery=2,reactor=2",
    PLAYER_SHIP_MANTIS: "shields=2,engines=2,oxygen=1,weapons=1,medbay=1,teleporter=1,pilot=1,doors=1,reactor=7",
    PLAYER_SHIP_MANTIS_2: "shields=4,engines=1,oxygen=1,weapons=1,drones=3,medbay=1,teleporter=1,pilot=1,sensors=1,doors=1,reactor=11",
    PLAYER_SHIP_MANTIS_3: "shields=2,engines=2,oxygen=1,weapons=2,clonebay=2,teleporter=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_JELLY: "shields=2,engines=2,oxygen=1,weapons=3,medbay=1,pilot=1,doors=2,reactor=8",
    PLAYER_SHIP_JELLY_2: "shields=2,engines=2,oxygen=1,weapons=2,teleporter=1,pilot=1,doors=2,reactor=7",
    PLAYER_SHIP_JELLY_3: "shields=2,engines=2,oxygen=1,weapons=2,clonebay=1,mind=1,hacking=1,pilot=1,doors=2,reactor=9",
    PLAYER_SHIP_ROCK: "shields=2,engines=2,oxygen=1,weapons=3,medbay=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_ROCK_2: "shields=2,engines=2,oxygen=2,weapons=3,medbay=1,pilot=1,sensors=1,reactor=8",
    PLAYER_SHIP_ROCK_3: "shields=2,engines=2,oxygen=1,weapons=3,clonebay=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_STEALTH: "engines=4,oxygen=1,weapons=2,medbay=1,cloaking=1,pilot=1,sensors=2,doors=1,reactor=8",
    PLAYER_SHIP_STEALTH_2: "engines=2,oxygen=1,weapons=4,medbay=1,cloaking=2,pilot=1,sensors=2,doors=1,reactor=7",
    PLAYER_SHIP_STEALTH_3: "engines=3,oxygen=1,weapons=2,drones=2,clonebay=1,pilot=1,doors=1,reactor=7",
    PLAYER_SHIP_ANAEROBIC: "shields=2,engines=1,oxygen=1,weapons=3,clonebay=1,hacking=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_ANAEROBIC_2: "shields=2,engines=1,oxygen=1,weapons=1,clonebay=1,teleporter=1,mind=1,pilot=1,doors=1,reactor=8",
    PLAYER_SHIP_CRYSTAL: "shields=2,engines=2,oxygen=1,weapons=3,medbay=1,pilot=1,sensors=1,doors=1,reactor=8",
    PLAYER_SHIP_CRYSTAL_2: "shields=2,engines=2,oxygen=1,weapons=1,medbay=1,teleporter=1,cloaking=1,pilot=1,sensors=1,doors=1,reactor=8",
};
return { WEAPONS, DRONES, AUGMENTS, ENEMIES, SPECIES, SYSTEM_LEVELS, START_LEVELS };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const rewardsModule = (() => {
// FTL's scrap rewards: what a low, a medium and a high reward pays in a sector, by the difficulty and the sector's number.
// The tables of Mike Hopley's pages (the links below), which are based on the formula Hexagon found in the game's code.
// Facts of the game, not players' numbers. A sector's scrap divided by the medium reward there (the middle of its range)
// compares sectors of any depth: deeper sectors pay more. Nothing here needs the server.
const row = (a, b, c, d, e, f) => ({ low: [a, b], medium: [c, d], high: [e, f] });
// By difficulty (Easy, Normal, Hard), then sector 1 to 8: each page's table, row by row.
const REWARDS = [
    [row(10, 14, 16, 27, 27, 32), row(13, 18, 21, 35, 35, 41), row(16, 23, 26, 42, 42, 51), row(19, 27, 31, 50, 50, 60),
        row(22, 31, 36, 58, 58, 69), row(25, 35, 40, 66, 66, 79), row(28, 39, 45, 74, 74, 88), row(31, 44, 50, 81, 81, 97)],
    [row(7, 10, 12, 19, 19, 23), row(10, 14, 16, 27, 27, 32), row(13, 18, 21, 35, 35, 41), row(16, 23, 26, 42, 42, 51),
        row(19, 27, 31, 50, 50, 60), row(22, 31, 36, 58, 58, 69), row(25, 35, 40, 66, 66, 79), row(28, 39, 45, 74, 74, 88)],
    [row(7, 10, 12, 19, 19, 23), row(7, 10, 12, 19, 19, 23), row(10, 14, 16, 27, 27, 32), row(13, 18, 21, 35, 35, 41),
        row(16, 23, 26, 42, 42, 51), row(19, 27, 31, 50, 50, 60), row(22, 31, 36, 58, 58, 69), row(25, 35, 40, 66, 66, 79)],
];
// Where each difficulty's table is.
const REWARD_URLS = ["https://mikehopley.github.io/ftl-scrap/easy", "https://mikehopley.github.io/ftl-scrap/normal", "https://mikehopley.github.io/ftl-scrap/"];
const rewardsUrl = (difficulty) => REWARD_URLS[difficulty] ?? REWARD_URLS[2];
// Whose method it is to count a sector's scrap in medium rewards: MxSadie4's "Sector data from 100+ Hard wins" on r/ftlgame.
const METHOD_URL = "https://www.reddit.com/r/ftlgame/comments/111n928/sector_data_from_100_hard_wins_scrap_rewards_drop/";
// What a reward pays on average: the middle of its range.
const middle = (r) => (r[0] + r[1]) / 2;
return { REWARDS, rewardsUrl, METHOD_URL, middle };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const runsumModule = (() => {
const { START_LEVELS, SYSTEM_LEVELS } = namesDataModule;
const { REWARDS, middle } = rewardsModule;
// A run's summary: beacons, fights, stores, event choices, the time of each sector, what was bought, sold, gained and
// lost, the upgrades, the stores' offers and the enemies met.
//
// Rewind writes it into META (docs/demo-format.md, "The run's summary"): fromMeta reads it. A demo without one has it
// worked out from its markers (INDX) and annotation log (LOGS) by the same rules: summarizeMarks. What such a run had from
// the start (its first weapons, crew, system levels) isn't in the log: it notes differences only. Nothing here needs the
// server: a run's report reads its demo with the same code in the browser (scripts/report.ts).
// INDX markers and LOGS entries, by code. (away: time of the run the demo has no ticks for, since Rewind 0.72.)
const M = { sector: 0, beacon: 1, fight: 2, store: 3, event: 4, pause: 5, session: 6, outcome: 7, timer: 8, restart: 9, idle: 10, dive: 11, away: 12 };
// (died, cloned: a crew member's, since Rewind 0.55. Before, one gone was "lost" whatever took it. dismissed: from 0.55 to
// 0.71 only the old name of a renamed one; since 0.72 one sent away. speed: the speed keys, since 0.70. renamed, left
// (an item that found no room), offered (a store's things) and fought (a fight's end): since 0.72. shots and moment (a
// fight's shots and its close calls, battles.ts): since 0.73.)
const L = { choice: 0, bought: 1, sold: 2, gained: 3, lost: 4, upgraded: 5, note: 6, died: 7, dismissed: 8, cloned: 9, speed: 10,
    renamed: 11, left: 12, offered: 13, fought: 14, shots: 15, moment: 16, gave: 17 };
const ITEM_KINDS = ["bought", "sold", "gained", "lost", "died", "dismissed", "cloned", "renamed", "left"];
const KIND_OF = { 1: "bought", 2: "sold", 3: "gained", 4: "lost", 7: "died", 8: "dismissed", 9: "cloned", 11: "renamed", 12: "left" };
// What scrap is spent on, as the sector_spent_<kind> keys name it. STORE_KINDS: what is paid in stores.
const SPENT_KINDS = ["upgrades", "reactor", "systems", "equipment", "crew", "supplies", "repair", "events"];
const STORE_KINDS = ["systems", "equipment", "crew", "supplies", "repair"];
// An enemy ship fought: how the fight ended, the hull it cost, how long it took. (at: when it began, as an offer's.)
const FIGHT_ENDS = ["destroyed", "crew", "fled", "escaped", "peace", "lost"];
const MAX_ITEMS = 400;
// What a summary keeps at most, whatever the demo holds (a real run has 8 sectors and a dozen systems): the pages and
// the statistics read every stored one, so a forged demo must not make them long.
const MAX_SECTORS = 20, MAX_UPGRADES = 32, MAX_SECTOR = 99, MAX_CHANGES = 200, MAX_OFFERS = 300, MAX_ENEMIES = 300;
// A killer, a system or a sector's type: a blueprint's name.
const NAME = /^[A-Za-z0-9_]{1,40}$/;
// A medium scrap reward on average, by difficulty (Easy, Normal, Hard) and the sector's number: the middle of its range
// in FTL's rewards (rewards.ts: Mike Hopley's tables). A sector's scrap in medium rewards compares sectors of any depth.
const PAYOUT = REWARDS.map((sectors) => sectors.map((r) => middle(r.medium)));
const payout = (difficulty, n) => PAYOUT[difficulty]?.[n - 1] ?? null;
function varint(d, at) {
    let value = 0, shift = 0;
    for (;;) {
        if (at >= d.length || shift > 49)
            throw new Error("bad number");
        const b = d[at++];
        value += (b & 0x7f) * 2 ** shift;
        shift += 7;
        if (!(b & 0x80))
            return [value, at];
    }
}
const unzig = (n) => (n % 2 ? -(n + 1) / 2 : n / 2);
const utf8 = new TextDecoder("utf-8");
// The entries of an unpacked INDX (text: false) or LOGS chunk, added to `out`: at most `max` of them.
function entries(d, text, out, max) {
    let [tick, at] = varint(d, 0);
    while (at < d.length) {
        if (out.length >= max)
            throw new Error("too many entries");
        let delta, v;
        [delta, at] = varint(d, at);
        tick += delta;
        const kind = d[at++];
        [v, at] = varint(d, at);
        const e = { tick, kind, value: unzig(v) };
        if (text) {
            let n;
            [n, at] = varint(d, at);
            if (at + n > d.length)
                throw new Error("a text is cut off");
            e.text = utf8.decode(d.subarray(at, at + n));
            at += n;
        }
        out.push(e);
    }
}
const crewSpecies = (name) => /^crew (\S+)/.exec(name)?.[1] ?? null;
// A log without the pairs a rename was before 0.72 (a `gained` and a `dismissed` of one species in one tick): one
// `renamed` entry each, as since. The entry's text is the old name's, a line break, the new one.
function renamesPaired(log) {
    const out = log.slice();
    for (let i = 0; i < out.length; i++) {
        const species = out[i].kind === L.gained || (out[i].kind === L.bought && out[i].value === 0) ? crewSpecies(out[i].text ?? "") : null;
        if (!species)
            continue;
        for (let j = i + 1; j < out.length && out[j].tick === out[i].tick; j++) {
            if ((out[j].kind !== L.dismissed && out[j].kind !== L.lost) || crewSpecies(out[j].text ?? "") !== species)
                continue;
            out[i] = { tick: out[i].tick, kind: L.renamed, value: 0, text: `${out[j].text}\n${(out[i].text ?? "").slice(`crew ${species} `.length)}` };
            out.splice(j, 1);
            break;
        }
    }
    return out;
}
// The same from META's items, which hold no ticks: each `dismissed` of those demos is a renamed one's old name, and its new
// one the `gained` of the species next to it.
function itemsPaired(items) {
    const out = items.slice();
    for (let j = 0; j < out.length; j++) {
        const species = out[j].kind === "dismissed" ? crewSpecies(out[j].name) : null;
        if (!species)
            continue;
        const gained = (i) => i >= 0 && i < out.length && out[i].kind === "gained" && out[i].sector === out[j].sector && crewSpecies(out[i].name) === species;
        const i = [j - 1, j + 1, j - 2, j + 2].find(gained);
        if (i === undefined)
            continue;
        const name = `${out[j].name} -> ${out[i].name.slice(`crew ${species} `.length)}`.slice(0, 120);
        const at = Math.min(i, j);
        out[at] = { kind: "renamed", name, scrap: 0, sector: out[j].sector };
        out.splice(Math.max(i, j), 1);
        j = at;
    }
    return out;
}
// The sector a moment is in (its `at` as the sectors').
function sectorAt(sectors, at) {
    let n = sectors[0]?.n ?? 1;
    for (const s of sectors)
        if (s.at <= at)
            n = s.n;
    return n;
}
const last = (xs) => xs[xs.length - 1];
// How many of these ticks, in order, are at or before `tick`. (By halves: a demo made to be large has a hundred thousand
// markers and fifty thousand lines, and going through all of the ones for each of the others would stop a page.)
function countTo(ticks, tick) {
    let a = 0, b = ticks.length;
    while (a < b) {
        const half = (a + b) >> 1;
        if (ticks[half] <= tick)
            a = half + 1;
        else
            b = half;
    }
    return a;
}
// FTL's Restart begins a new run in the same demo: the last run's markers and entries, and its timer's start.
function lastRun(marks, log) {
    const restart = marks.reduce((t, m) => (m.kind === M.restart ? m.tick : t), -1);
    const own = marks.filter((m) => m.tick >= restart);
    return { marks: own, log: log.filter((e) => e.tick >= restart), timer: own.find((m) => m.kind === M.timer && m.value === 1)?.tick ?? own[0]?.tick ?? 0 };
}
// The tick the demo's last run was lost in: its game over screen's marker (null: it wasn't).
function lostAt(marks) {
    const end = last(marks.filter((x) => x.kind === M.outcome || x.kind === M.restart));
    return end && end.kind === M.outcome && end.value === 0 ? end.tick : null;
}
// A run's play time, in ticks of a 60th of a second. It is real time: from the briefing's Continue to the flagship's end,
// the run's loss or else the demo's end, with the time the demo has no ticks for (META timer_away, Rewind 0.72 on): the
// time between leaving a run and Continue counts too. `lost`: the tick the run was lost in (lostAt): demos of before 0.72
// have no timer_stop for a loss, and went on while the box for the demo's name was open.
function runTicks(m, lost = null) {
    const int = (s) => (s !== undefined && /^-?\d{1,12}$/.test(s) ? Number(s) : null);
    const from = int(m.timer_start), to = int(m.timer_stop) ?? lost ?? int(m.ticks);
    return from === null || to === null ? null : to - from + Math.max(0, int(m.timer_away) ?? 0);
}
function summarizeMarks(allMarks, allLog) {
    if (!allMarks.length)
        return null;
    const { marks, log, timer } = lastRun(allMarks, allLog);
    const s = { beacons: 0, fights: 0, stores: 0, events: 0, choices: 0, scrap_spent: 0, scrap_sold: 0,
        crew_gained: 0, crew_lost: 0, sectors: [], upgrades: {}, items: [] };
    // A run's or session's start marks its sector and beacon again: count changes only. A jump to the next sector marks two
    // beacons: one in the sector's own tick, which is none of the new sector's (the ship is still on its way), and about two
    // seconds later the one it arrives at. The first isn't counted.
    let sector = 0, beacon = -2, fight = 0, store = 0, entered = -1;
    const visited = new Set(); // store visits: one a beacon, however often the store is opened there
    const sectorFrom = []; // tick, sector: for the items
    for (const m of marks) {
        if (m.kind === M.sector && m.value !== sector) {
            sector = m.value;
            if (s.sectors.length < MAX_SECTORS && Number.isInteger(sector) && sector >= 0 && sector <= MAX_SECTOR) {
                s.sectors.push({ n: sector, at: Math.max(0, m.tick - timer) });
                sectorFrom.push([m.tick, sector]);
            }
            beacon = -2;
            entered = s.sectors.length > 1 ? m.tick : -1;
        }
        else if (m.kind === M.beacon && m.tick === entered) {
            continue;
        }
        else if (m.kind === M.beacon && m.value !== beacon) {
            if (beacon !== -2 || s.sectors.length > 1)
                s.beacons++;
            beacon = m.value;
        }
        else if (m.kind === M.fight) {
            if (m.value === 1 && !fight)
                s.fights++;
            fight = m.value;
        }
        else if (m.kind === M.store) {
            if (m.value === 1 && !store && !visited.has(`${sector}:${beacon}`)) {
                s.stores++;
                visited.add(`${sector}:${beacon}`);
            }
            store = m.value;
        }
        else if (m.kind === M.event)
            s.events++;
    }
    const sectorOf = (tick) => { let n = 1; for (const [t, v] of sectorFrom)
        if (t <= tick)
            n = v; return n; };
    // Several things bought in one tick share that tick's scrap: count it once.
    const spentAt = new Map(), soldAt = new Map();
    for (const e of renamesPaired(log)) {
        const text = e.text ?? "";
        if (e.kind === L.choice)
            s.choices++;
        else if (e.kind === L.upgraded) {
            // (A system's name; a level is a small number. Anything else isn't an upgrade Rewind wrote.)
            if (NAME.test(text) && Number.isInteger(e.value) && e.value >= 0 && e.value <= 999 && (Object.hasOwn(s.upgrades, text) || Object.keys(s.upgrades).length < MAX_UPGRADES))
                s.upgrades[text] = Math.max(Object.hasOwn(s.upgrades, text) ? s.upgrades[text] : 0, e.value);
        }
        else if (Object.hasOwn(KIND_OF, e.kind)) {
            const kind = KIND_OF[e.kind];
            const name = (kind === "renamed" ? text.replace("\n", " -> ") : text).slice(0, 120).trim();
            if (name && s.items.length < MAX_ITEMS)
                s.items.push({ kind, name, scrap: Number.isSafeInteger(e.value) ? e.value : 0, sector: sectorOf(e.tick) });
            if (text.startsWith("crew ")) {
                // (Lost for good: a death the clone bay undid is none.)
                if (kind === "bought" || kind === "gained")
                    s.crew_gained++;
                else if (kind === "lost" || kind === "died" || kind === "dismissed")
                    s.crew_lost++;
                else if (kind === "cloned")
                    s.crew_lost--;
            }
            if (kind === "bought")
                spentAt.set(e.tick, Math.max(spentAt.get(e.tick) ?? 0, e.value));
            if (kind === "sold")
                soldAt.set(e.tick, Math.max(soldAt.get(e.tick) ?? 0, e.value));
        }
    }
    // (Each sector's time: to the next one, the last to the timer's stop or the last thing marked.)
    const stop = marks.find((m) => m.kind === M.timer && m.value === 0 && m.tick > timer)?.tick ?? last(marks).tick;
    s.sectors.forEach((x, i) => { x.time = Math.max(0, (s.sectors[i + 1]?.at ?? stop - timer) - x.at); });
    for (const v of spentAt.values())
        s.scrap_spent += Math.max(0, v);
    for (const v of soldAt.values())
        s.scrap_sold += Math.max(0, v);
    return s;
}
// The summary with the moments that META doesn't say, from the demo's own markers and log: when each fight began and each
// store was opened. (Before 0.72 a demo names no enemies: its fights alone, by their markers.)
function withMoments(s, allMarks, allLog) {
    const { marks, log, timer } = lastRun(allMarks, allLog), at = (tick) => Math.max(0, tick - timer);
    // (What a marker of this kind said last, up to a tick.)
    const said = (kind, tick) => { let v = -1; for (const m of marks)
        if (m.tick <= tick && m.kind === kind)
            v = m.value; return v; };
    const out = { ...s };
    if (s.enemies) {
        // (META has a line for each of the log's, in order; the two are matched by the ship and the length.)
        const fought = log.filter((e) => e.kind === L.fought).map((e) => { const [ship, rest] = (e.text ?? "").split("\n"); return { tick: e.tick, ship, ticks: Number((rest ?? "").split(" ")[1]) }; });
        let next = 0;
        out.enemies = s.enemies.map((e) => {
            const i = fought.findIndex((f, k) => k >= next && f.ship === e.ship && f.ticks === e.ticks);
            if (i < 0)
                return e;
            next = i + 1;
            return { ...e, at: at(fought[i].tick - e.ticks) };
        });
    }
    else {
        const fights = [];
        let from = -1;
        for (const m of marks) {
            if (m.kind !== M.fight)
                continue;
            if (m.value === 1) {
                if (from < 0)
                    from = m.tick;
            }
            else if (from >= 0) {
                if (fights.length < MAX_ENEMIES)
                    fights.push({ sector: sectorAt(s.sectors, at(from)), at: at(from), ticks: m.tick - from });
                from = -1;
            }
        }
        // (The one the run ended in: up to its end.)
        if (from >= 0 && fights.length < MAX_ENEMIES)
            fights.push({ sector: sectorAt(s.sectors, at(from)), at: at(from), ticks: Math.max(0, last(marks).tick - from) });
        out.fought = fights;
    }
    if (s.offers) {
        // (META has a line for each beacon's store, as it was first opened: RewindIndex.cpp.)
        const opened = [], seen = new Set();
        for (const e of log) {
            if (e.kind !== L.offered)
                continue;
            const sector = said(M.sector, e.tick), key = `${sector}:${said(M.beacon, e.tick)}`;
            if (!seen.has(key)) {
                seen.add(key);
                opened.push({ sector, at: at(e.tick) });
            }
        }
        out.offers = s.offers.map((o) => (opened[o.store]?.sector === o.sector ? { ...o, at: opened[o.store].at } : o));
    }
    return out;
}
// A map of levels, "shields=4,reactor=12": a system's name and a small number each.
function levelMap(text) {
    const out = {};
    for (const pair of (text ?? "").split(",").slice(0, MAX_UPGRADES)) {
        const [k, v] = pair.split("=");
        if (NAME.test(k) && /^\d{1,3}$/.test(v ?? ""))
            out[k] = Number(v);
    }
    return out;
}
// What an item's name is. Since Rewind 0.55 the log says it: "weapon LASER_BURST_3", "drone COMBAT_1", "augment
// SHIELD_RECHARGE" ("item": a blueprint of another kind). Before, weapons, drones and augments were their blueprint
// names alone: "equipment".
const EQUIPMENT = ["equipment", "weapon", "drone", "augment", "item"];
const TYPED = /^(weapon|drone|augment|item) (\S+)$/;
const SUPPLY = /^(fuel|missiles|drone parts|hull) \d+$/;
function itemClass(name) {
    if (name.startsWith("crew "))
        return "crew";
    if (name.startsWith("system "))
        return "system";
    if (SUPPLY.test(name))
        return "supplies";
    const typed = TYPED.exec(name);
    return typed ? typed[1] : "equipment";
}
// ... and its name without what it is: the blueprint's, as demo_items keeps equipment (so old and new demos add up).
function itemBare(name) {
    const typed = SUPPLY.test(name) ? null : TYPED.exec(name);
    return typed ? typed[2] : name;
}
// The stores' offers, and which of them were bought: the sector's purchases by the same name, the first store's first.
function offersOf(text, items) {
    const out = [], bought = new Map();
    for (const it of items) {
        if (it.kind !== "bought")
            continue;
        const key = `${it.sector} ${crewSpecies(it.name) ? `crew ${crewSpecies(it.name)}` : it.name}`;
        bought.set(key, (bought.get(key) ?? 0) + 1);
    }
    (text ?? "").split("\n").forEach((line, store) => {
        const x = /^(\d{1,2}) (.+)$/.exec(line);
        for (const thing of x ? x[2].split(";") : []) {
            const o = /^(weapon|drone|augment|item|crew|system) ([A-Za-z0-9_]{1,60}) (\d{1,5})$/.exec(thing);
            if (!o || out.length >= MAX_OFFERS)
                continue;
            const key = `${x[1]} ${o[1]} ${o[2]}`, left = bought.get(key) ?? 0;
            if (left)
                bought.set(key, left - 1);
            out.push({ sector: Number(x[1]), store, kind: o[1], name: o[2], price: Number(o[3]), taken: left > 0 });
        }
    });
    return out;
}
const leftTwice = (was, e) => was?.how === "fled" && e.how === "fled" && e.ship === was.ship && e.hull === 0 && e.ticks >= 115 && e.ticks <= 130;
function enemiesOf(text) {
    const out = [];
    let was;
    for (const line of (text ?? "").split("\n")) {
        const x = /^(\d{1,2}) (destroyed|crew|fled|escaped|peace|lost) (\d{1,4}) (\d{1,9}) ([A-Za-z0-9_]{1,60})$/.exec(line);
        if (!x)
            continue;
        const e = { sector: Number(x[1]), how: x[2], hull: Number(x[3]), ticks: Number(x[4]), ship: x[5] };
        // (The fight itself is noted under the sector that was jumped to, but in a run played on from such a demo: it was the one before.)
        if (leftTwice(was, e) && (was.sector === e.sector || was.sector === e.sector - 1)) {
            was.sector = Math.max(1, e.sector - 1);
            was = undefined;
            continue;
        }
        was = e;
        if (out.length < MAX_ENEMIES)
            out.push(e);
    }
    return out;
}
// The systems' levels over the run. META says them since 0.72; before, the ship's own levels (of a run that began in this
// demo, by FTL's own rules) and the log's upgrades and purchases give the same, if the log is at hand: without it only the
// start and the end are known.
function systemsOf(m, sectors, more) {
    const log = more.log ?? null;
    const end = levelMap(m.systems);
    if (m.reactor && /^\d{1,3}$/.test(m.reactor))
        end.reactor = Number(m.reactor);
    if (!Object.keys(end).length)
        return undefined;
    if (m.systems_start !== undefined) {
        const changes = [];
        for (const one of (m.levels ?? "").split(",").slice(0, MAX_CHANGES)) {
            const x = /^(\d{1,9}) ([A-Za-z0-9_]{1,40})=(\d{1,3})$/.exec(one);
            if (x)
                changes.push({ at: Number(x[1]), sector: sectorAt(sectors, Number(x[1])), system: x[2], level: Number(x[3]) });
        }
        return { start: levelMap(m.systems_start), end, changes };
    }
    const known = !more.modded && Object.hasOwn(START_LEVELS, m.ship ?? "") && (m.begins !== "save" || Number(m.restarts) > 0);
    if (!known)
        return { start: {}, end, changes: null };
    const start = levelMap(START_LEVELS[m.ship]);
    if (!log)
        return { start, end, changes: null };
    const changes = [];
    for (const e of log.entries) {
        const at = Math.max(0, e.tick - log.timer), text = e.text ?? "";
        const bought = /^system ([A-Za-z0-9_]{1,40})$/.exec(text)?.[1];
        if (changes.length >= MAX_CHANGES)
            break;
        if (e.kind === L.upgraded && NAME.test(text) && e.value > 0 && e.value < 100)
            changes.push({ at, sector: sectorAt(sectors, at), system: text, level: e.value });
        else if (bought && (e.kind === L.bought || e.kind === L.gained)) {
            changes.push({ at, sector: sectorAt(sectors, at), system: bought, level: Object.hasOwn(SYSTEM_LEVELS, bought) ? SYSTEM_LEVELS[bought][0] : 1 });
            const other = bought === "clonebay" ? "medbay" : bought === "medbay" ? "clonebay" : null;
            if (other)
                changes.push({ at, sector: sectorAt(sectors, at), system: other, level: 0 });
        }
    }
    return { start, end, changes };
}
// The levels as the ship left a sector (or as the run ended in it): the start's, and every change up to there.
function levelsAfter(s, sector) {
    const out = { ...s.start };
    for (const c of s.changes ?? [])
        if (c.sector <= sector) {
            if (c.level > 0)
                out[c.system] = c.level;
            else
                delete out[c.system];
        }
    return out;
}
// The run's milestones: when and in which sector the ship had its 2nd, 3rd and 4th layer of shields, weapons on level 6,
// and its first system that it didn't start with. Only what was reached during the run.
const MILESTONES = [["shield2", "2nd shield layer"], ["shield3", "3rd shield layer"], ["shield4", "4th shield layer"],
    ["weapons6", "Weapons level 6"], ["system", "First new system"]];
function milestonesOf(s) {
    const out = {};
    if (!s?.changes)
        return out;
    const reached = (key, system, level) => {
        if ((s.start[system] ?? 0) >= level)
            return;
        const c = s.changes.find((x) => x.system === system && x.level >= level);
        if (c)
            out[key] = { at: c.at, sector: c.sector };
    };
    reached("shield2", "shields", 4);
    reached("shield3", "shields", 6);
    reached("shield4", "shields", 8);
    reached("weapons6", "weapons", 6);
    const swap = (x) => (x === "medbay" ? "clonebay" : x === "clonebay" ? "medbay" : x);
    const first = s.changes.find((x) => x.level > 0 && x.system !== "reactor" && !Object.hasOwn(s.start, x.system) && !Object.hasOwn(s.start, swap(x.system)));
    if (first)
        out.system = { at: first.at, sector: first.sector };
    return out;
}
// The summary as Rewind 0.41 and later write it into META (summary=1), or null for an earlier demo, a fragment or an
// unfinished one.
function fromMeta(m, more = {}) {
    if (m.summary !== "1")
        return null;
    const int = (k) => (/^-?\d{1,12}$/.test(m[k] ?? "") ? Number(m[k]) : null);
    const list = (k) => (m[k] ?? "").split(",").filter(Boolean);
    const name = (k) => (NAME.test(m[k] ?? "") ? m[k] : null);
    const ats = list("sector_ticks").map(Number), types = list("sector_types"), scrap = (m.sector_scrap ?? "").split(",");
    // A per-sector list of numbers; an entry that isn't one is left out.
    const per = (k) => (m[k] ?? "").split(",").map((x) => (/^\d{1,6}$/.test(x) ? Number(x) : undefined));
    const spentLists = SPENT_KINDS.map((k) => [k, per(`sector_spent_${k}`)]).filter(([k]) => m[`sector_spent_${k}`] !== undefined);
    const sold = per("sector_sold"), jumps = per("sector_jumps"), fights = per("sector_fights"), hull = per("sector_hull");
    const dives = per("sector_dives"), damage = per("sector_damage"), repaired = per("sector_repaired"), low = per("sector_hull_low"), ceiling = per("sector_ceiling");
    // The lists end with the sector the run was last in (a demo that begins with a continued session starts later).
    const first = Math.min(MAX_SECTOR, Math.max(1, (int("sector") ?? ats.length) - ats.length + 1));
    // Up to Rewind 0.721 a jump to the next sector counted twice (summarizeMarks says why): one too many in each sector after
    // the list's first. META's jumps_rule says that it doesn't.
    const twice = m.jumps_rule === undefined;
    const upgrades = levelMap(m.upgrades);
    const held = list("equipment").slice(0, 100).map((e) => e.slice(0, 80).trim()).filter(Boolean);
    let items = [];
    const crew = {}; // the crew's lines by kind, every one: a long run has more than MAX_ITEMS
    for (const line of (m.items ?? "").split("\n")) {
        const x = /^(\d{1,2}) (bought|sold|gained|lost|died|dismissed|cloned|renamed|left) (-?\d{1,6}) (.+)$/.exec(line);
        const what = x ? x[4].slice(0, 120).trim() : "";
        if (x && what.startsWith("crew "))
            crew[x[2]] = (crew[x[2]] ?? 0) + 1;
        if (x && what && items.length < MAX_ITEMS)
            items.push({ sector: Number(x[1]), kind: x[2], scrap: Number(x[3]), name: what });
    }
    // (Before 0.72 a renamed crew member was one dismissed and one gained: they count as neither.)
    let renamed = 0;
    if (m.systems_start === undefined) {
        const paired = itemsPaired(items);
        renamed = items.length - paired.length;
        items = paired;
    }
    const n0 = (k) => int(k) ?? 0;
    // (META's crew_lost has those dismissed in it. Since 0.72 the items tell them from the dead; a fragment of an older demo
    // has that demo's log up to where it was taken: log_rules.)
    const dismissed = m.systems_start === undefined || m.log_rules !== undefined ? undefined : crew.dismissed ?? 0;
    const kept = ats.map((at, i) => [at, i]).filter(([at]) => Number.isSafeInteger(at) && at >= 0).slice(0, MAX_SECTORS);
    // The run's last moment in the demo, counted as the sectors are: its timer's stop, or the demo's end.
    const end = (int("timer_stop") ?? int("ticks") ?? 0) - (int("timer_start") ?? 0);
    // Long-Range Scanners: what came and went of them, and whether the ship had them from the start.
    const scans = items.filter((it) => itemBare(it.name) === "ADV_SCANNERS");
    const startScan = held.includes("ADV_SCANNERS") && !["gained", "bought"].includes(scans[0]?.kind ?? "");
    const knows = m.equipment !== undefined;
    // (Before 0.72 the list of sales had an event's reward in it where a store opened with it: no more than its things brought.)
    const brought = (i, here) => (sold[i] === undefined || m.items === undefined || items.length >= MAX_ITEMS ? sold[i]
        : Math.min(sold[i], here.reduce((a, it) => a + (it.kind === "sold" ? Math.max(0, it.scrap) : 0), 0)));
    const sectors = kept.map(([at, i], k) => {
        const n = first + i, here = items.filter((it) => it.sector === n), next = kept[k + 1]?.[0] ?? (end > 0 ? end : at);
        const free = (cls) => here.filter((it) => it.kind === "gained" && itemClass(it.name) === cls).length;
        const before = last(scans.filter((it) => it.sector < n));
        return {
            n, at, time: Math.max(0, next - at), type: types[i]?.slice(0, 40), scrap: /^\d{1,6}$/.test(scrap[i] ?? "") ? Number(scrap[i]) : undefined,
            spent: spentLists.length ? Object.fromEntries(spentLists.map(([key, l]) => [key, l[i] ?? 0])) : undefined,
            sold: brought(i, here), jumps: twice && i > 0 && jumps[i] ? jumps[i] - 1 : jumps[i], fights: fights[i], hull: hull[i], dives: m.sector_dives === undefined ? undefined : dives[i] ?? 0,
            damage: damage[i], repaired: repaired[i], low: low[i], ceiling: ceiling[i],
            found: m.items === undefined ? undefined : { weapon: free("weapon"), drone: free("drone"), augment: free("augment") },
            scanners: !knows || scans.some((it) => it.sector === n) ? undefined : before ? ["gained", "bought"].includes(before.kind) : startScan,
        };
    });
    const spentAll = sectors.some((x) => x.spent) ? sectors.reduce((a, x) => a + Object.values(x.spent ?? {}).reduce((b, v) => b + (v ?? 0), 0), 0) : undefined;
    const fought = int("paused_fight"), calm = int("paused_calm");
    return {
        beacons: Math.max(0, n0("jumps") - (twice ? Math.max(0, ats.length - 1) : 0)), fights: n0("fights"), stores: n0("stores"), events: n0("events"), choices: n0("choices"),
        scrap_spent: n0("scrap_spent"), scrap_sold: n0("scrap_sold"), crew_gained: Math.max(0, n0("crew_gained") - renamed), crew_lost: Math.max(0, n0("crew_lost") - renamed - (dismissed ?? 0)),
        crew_dismissed: dismissed, crew_how: dismissed === undefined ? undefined : { died: Math.max(0, (crew.died ?? 0) - (crew.cloned ?? 0)), taken: crew.lost ?? 0 },
        sectors, upgrades, items, held,
        end: {
            beacons_explored: int("beacons_explored"), ships_defeated: int("ships_defeated"), scrap_collected: int("scrap_collected"),
            crew_hired: int("crew_hired"), hull: int("hull"), hull_max: int("hull_max"), flagship_phase: int("flagship_phase"),
            death: ["hull", "crew"].includes(m.death) ? m.death : null, killer: name("killer"),
        },
        dives: m.dives === undefined ? undefined
            : { dives: n0("dives"), won: n0("dives_won"), fled: n0("dives_fled"), lost: n0("dives_lost"), streak: n0("dive_streak") },
        hull: int("kills_hull") === null ? undefined : {
            damage: damage.reduce((a, x) => a + (x ?? 0), 0), repaired: repaired.reduce((a, x) => a + (x ?? 0), 0),
            killsHull: n0("kills_hull"), killsCrew: n0("kills_crew"),
        },
        spent_all: spentAll, part: m.begins === "save" && !(n0("restarts") > 0),
        systems: systemsOf(m, sectors, more),
        offers: m.offers === undefined ? undefined : offersOf(m.offers, items),
        enemies: m.enemies === undefined ? undefined : enemiesOf(m.enemies),
        paused: fought === null && calm === null ? undefined : { fight: fought ?? 0, calm: calm ?? 0 },
    };
}
return { M, L, SPENT_KINDS, payout, varint, renamesPaired, countTo, lastRun, lostAt, runTicks, summarizeMarks, withMoments, itemClass, itemBare, leftTwice, levelsAfter, MILESTONES, milestonesOf, fromMeta };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const namesModule = (() => {
const { WEAPONS, DRONES, AUGMENTS, ENEMIES, SPECIES } = namesDataModule;
// What FTL calls its things, from the blueprint names demos hold: LASER_BURST_3 is the Burst Laser II. The names come
// from the game's own data (names-data.ts); a blueprint that isn't there (a mod's) is written as a readable word.
const own = (table, key) => (Object.hasOwn(table, key) ? table[key] : undefined);
const readable = (s) => { const t = s.toLowerCase().replace(/_/g, " ").trim(); return t.charAt(0).toUpperCase() + t.slice(1); };
// The systems, as the ship's screen names them.
const SYSTEMS = {
    shields: "Shields", engines: "Engines", oxygen: "Oxygen", weapons: "Weapons", drones: "Drone Control", medbay: "Medbay", clonebay: "Clone Bay",
    teleporter: "Crew Teleporter", cloaking: "Cloaking", artillery: "Artillery", mind: "Mind Control", hacking: "Hacking", pilot: "Piloting",
    sensors: "Sensors", doors: "Doors", battery: "Backup Battery", reactor: "Reactor",
};
const systemName = (key) => own(SYSTEMS, key) ?? readable(key);
const SUPPLIES = /^(fuel|missiles|drone parts|hull) (\d+)$/;
const supplyName = (kind, n) => `${n} ${n === 1 ? kind.replace(/s$/, "") : kind}`;
// A crew member's species (FTL's own files call the Zoltan "energy" and the Lanius "anaerobic").
const speciesName = (key) => own(SPECIES, key) ?? readable(key);
// An item's name: a weapon's, drone's or augment's, with or without what it is before it ("weapon LASER_BURST_3"), a
// crew member's ("crew engi Oni": Engi: Oni; a species alone: Engi), a system's ("system cloaking": Cloaking), or supplies
// ("fuel 2": 2 fuel).
function itemName(name) {
    const crew = /^crew (\S+)(?: (.+))?$/s.exec(name);
    if (crew)
        return crew[2] ? `${speciesName(crew[1])}: ${crew[2]}` : speciesName(crew[1]);
    if (name.startsWith("system ") && name.length > 7)
        return systemName(name.slice(7));
    const supply = SUPPLIES.exec(name);
    if (supply)
        return supplyName(supply[1], Number(supply[2]));
    const typed = /^(weapon|drone|augment|item) (\S+)$/.exec(name);
    const bare = typed ? typed[2] : name;
    const tables = typed?.[1] === "drone" ? [DRONES] : typed?.[1] === "augment" ? [AUGMENTS] : typed?.[1] === "weapon" ? [WEAPONS] : [WEAPONS, DRONES, AUGMENTS];
    for (const t of tables) {
        const found = own(t, bare);
        if (found)
            return found;
    }
    return readable(bare);
}
// An enemy ship's class, by its blueprint: several blueprints share one (Rebel Flagship, Auto-ship, ...).
const enemyName = (blueprint) => own(ENEMIES, blueprint) ?? readable(blueprint);
const SECTORS = {
    STANDARD_SPACE: ["Civilian", "civilian"], CIVILIAN_SECTOR: ["Civilian", "civilian"], ENGI_SECTOR: ["Engi", "civilian"], ENGI_HOME: ["Engi Homeworlds", "civilian"],
    ZOLTAN_SECTOR: ["Zoltan", "civilian"], ZOLTAN_HOME: ["Zoltan Homeworlds", "civilian"],
    MANTIS_SECTOR: ["Mantis", "hostile"], MANTIS_HOME: ["Mantis Homeworlds", "hostile"], ROCK_SECTOR: ["Rock", "hostile"], ROCK_HOME: ["Rock Homeworlds", "hostile"],
    PIRATE_SECTOR: ["Pirate", "hostile"], REBEL_SECTOR: ["Rebel", "hostile"], REBEL_SECTOR_MINIBOSS: ["Rebel Stronghold", "hostile"], LANIUS_SECTOR: ["Abandoned", "hostile"],
    NEBULA_SECTOR: ["Uncharted Nebula", "nebula"], SLUG_SECTOR: ["Slug", "nebula"], SLUG_HOME: ["Slug Homeworlds", "nebula"],
    CRYSTAL_HOME: ["Hidden Crystal Worlds", "other"], FINAL: ["The Last Stand", "other"],
};
const sectorName = (type) => (Object.hasOwn(SECTORS, type) ? SECTORS[type][0] : readable(type.replace(/_SECTOR(_\d+)?$/, "")));
const sectorKind = (type) => (type && Object.hasOwn(SECTORS, type) ? SECTORS[type][1] : "other");
// A sector of a run: the first is the starting sector whatever its map says, the eighth is the Last Stand.
const sectorTitle = (n, type) => (n === 1 ? "Starting sector" : n === 8 && (!type || type === "FINAL") ? "The Last Stand" : type ? sectorName(type) : `Sector ${n}`);
// A kind of sector, to compare a run's sector with the same kind in a file of numbers (meansfile.ts): its title, whatever
// the case. A file may name a kind by its title ("Engi Homeworlds"), by FTL's own name of it (ENGI_HOME), or as START
// and FINAL.
const kindPlain = (s) => s.trim().toLowerCase().replace(/[\s_]+/g, " ");
const sectorKey = (n, type) => kindPlain(sectorTitle(n, type));
function kindKey(cell) {
    const t = kindPlain(cell), id = cell.trim().toUpperCase();
    if (["start", "starting", "starting sector", "civilian (start)"].includes(t))
        return sectorKey(1, undefined);
    if (["final", "last stand", "the last stand"].includes(t))
        return sectorKey(8, "FINAL");
    return Object.hasOwn(SECTORS, id) ? kindPlain(SECTORS[id][0]) : t;
}
// The title of a kind a file names (as the file wrote it, where it is no kind of FTL's).
function kindTitle(cell) {
    const key = kindKey(cell), known = [sectorTitle(1, undefined), ...Object.values(SECTORS).map(([name]) => name)].find((name) => kindPlain(name) === key);
    return known ?? cell.trim();
}
return { systemName, supplyName, speciesName, itemName, enemyName, sectorKind, sectorTitle, sectorKey, kindKey, kindTitle };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const runlogModule = (() => {
const { html, clock, num } = markupModule;
const { L, M, itemClass, itemBare, lastRun, renamesPaired, leftTwice } = runsumModule;
const { itemName, supplyName, systemName, speciesName, enemyName, sectorTitle } = namesModule;
// A run's log as lines to read: what came and went, upgrades, fights, choices, the speed keys. From the demo's markers and
// annotation log (with the time of each line), or from META's items alone (with the sector, no times). The words are the
// game's own log panel's (RewindPlayer.cpp, NoteRunLog).
const GROUPS = { things: "Items and crew", upgrades: "Upgrades", fights: "Fights", events: "Events", speed: "Speed keys", way: "Sectors and stores" };
const TYPE = { weapon: "Weapon", drone: "Drone", augment: "Augment", item: "Item", equipment: "Equipment", crew: "Crew", system: "System", supplies: "Supplies" };
const TAG = {
    bought: ["bought", "ok"], sold: ["sold", "info"], gained: ["got", "ok"], lost: ["lost", "bad"], died: ["died", "bad"], dismissed: ["dismissed", "bad"],
    cloned: ["cloned", "ok"], renamed: ["renamed", ""], left: ["left behind", "bad"],
};
// One thing that came or went.
function thing(kind, name, scrap, sector) {
    const cls = itemClass(name), [tag, look] = TAG[kind] ?? [kind, ""];
    const paid = kind === "bought" ? -scrap : kind === "sold" ? scrap : 0;
    const base = { sector, group: "things", tag, cls: look, type: TYPE[cls] ?? "", scrap: paid || undefined };
    if (kind === "renamed") {
        const [old, now] = name.split(" -> ");
        return { ...base, what: `${itemName(old)} is now called ${now ?? "?"}` };
    }
    // ("hull 5": a store's repairs.)
    const s = /^(.+) (\d+)$/.exec(name), supply = s && cls === "supplies" ? [s[1], Number(s[2])] : undefined;
    if (supply?.[0] === "hull")
        return { ...base, supply, tag: "repaired", type: "Hull", what: itemName(name) };
    if (supply)
        return { ...base, supply, what: itemName(name) };
    return { ...base, what: itemName(name), more: kind === "left" ? "no room for it" : undefined };
}
// Supplies come one at a time: those bought or found one after another are one line.
function add(out, line) {
    const prev = out[out.length - 1];
    const a = prev?.supply, b = line.supply;
    if (a && b && a[0] === b[0] && prev.tag === line.tag && prev.sector === line.sector && (line.at === undefined || prev.at === undefined || line.at - prev.at < 3600)) {
        prev.supply = [a[0], a[1] + b[1]];
        prev.what = supplyName(...prev.supply);
        if (line.scrap)
            prev.scrap = (prev.scrap ?? 0) + line.scrap;
    }
    else
        out.push(line);
}
function itemLines(items) {
    const out = [];
    for (const it of items)
        add(out, thing(it.kind, it.name, it.scrap, it.sector));
    return out;
}
// A speed key's line: "<the key's speed> <its number> <the game's speed>", key 0: speed up and down. (Demos of before 0.72 say
// only what happened.)
function speedLine(e) {
    const x = /^([\d.]{1,8}) (\d) ([\d.]{1,8})$/.exec(e.text ?? "");
    if (!x)
        return ["used", "a speed switched on", "a speed switched off", "a held key pressed", "a held key released"][e.value] ?? "used";
    const what = e.value === 3 ? "pressed" : e.value === 4 ? "released" : e.value === 1 ? "on" : "off";
    const now = e.value === 2 || e.value === 4 ? `, the game at ${x[3]}x` : "";
    return `${x[2] === "0" ? "Speed up, down" : `Speed key ${x[2]} (${e.value >= 3 ? "hold" : "toggle"})`}: ${x[1]}x ${what}${now}`;
}
// (The log has an event's first 160 bytes: a text cut there ends with its last whole word.)
const utf8 = new TextEncoder();
const told = (text) => (utf8.encode(text).length < 157 || /[.!?"”…]$/.test(text) ? text : `${text.replace(/\s+\S*$/, "")} …`);
// (A box that only goes on: FTL's "Continue...", a single word and three dots in every language.)
const goesOn = (chosen) => /^\S+ ?(\.\.\.|…)$/.test(chosen);
const FIGHT = { destroyed: "destroyed", crew: "its crew killed", fled: "left by a jump", escaped: "got away", peace: "ended in peace", lost: "the run lost" };
// The last run's whole log, in order.
function logLines(allMarks, allLog, sectors) {
    const { marks, log, timer } = lastRun(allMarks, allLog);
    const fought = log.some((e) => e.kind === L.fought);
    // (Markers and entries on one line of time. A note counts from the moment its box opened.)
    const all = [...marks.map((e) => ({ ...e, mark: true })), ...renamesPaired(log).map((e) => ({ ...e, mark: false, tick: e.kind === L.note ? e.value : e.tick }))];
    // (A fight that a jump ended comes before the arrival in the same tick: it belongs to the sector that was left.)
    const place = (e) => (!e.mark && e.kind === L.fought ? e.tick - 0.5 : e.tick);
    all.sort((a, b) => place(a) - place(b));
    const out = [];
    let sector = sectors[0]?.n ?? 1, fight = -1, seen = 0, was;
    for (const e of all) {
        const at = Math.max(0, e.tick - timer), base = { at, tick: e.tick, sector };
        if (e.mark) {
            if (e.kind === M.sector && e.value !== seen) {
                seen = sector = e.value;
                const s = sectors.find((x) => x.n === sector);
                out.push({ ...base, sector, group: "way", tag: `sector ${sector}`, cls: "info", type: "", what: sectorTitle(sector, s?.type) });
            }
            else if (e.kind === M.session && e.value > 0)
                out.push({ ...base, group: "way", tag: "continued", cls: "", type: "", what: "The run went on from its save" });
            else if (e.kind === M.away)
                out.push({ ...base, group: "way", tag: "away", cls: "", type: "", what: `${clock(e.value)} between two sessions` });
            else if (e.kind === M.dive)
                out.push({ ...base, group: "way", tag: "dive", cls: "", type: "", what: "Into a beacon the rebels held" });
            else if (e.kind === M.store && e.value === 1)
                out.push({ ...base, group: "way", tag: "store", cls: "", type: "", what: "A store opened" });
            else if (e.kind === M.outcome)
                out.push({ ...base, group: "way", tag: e.value === 1 ? "victory" : "defeat", cls: e.value === 1 ? "ok" : "bad", type: "", what: e.value === 1 ? "The run was won" : "The run was lost" });
            else if (e.kind === M.fight && !fought) {
                // (Before 0.72 the demo doesn't name the enemy: the fight's length alone.)
                if (e.value === 1)
                    fight = e.tick;
                else if (fight >= 0) {
                    out.push({ ...base, group: "fights", tag: "fight", cls: "", type: "", what: `A fight of ${clock(e.tick - fight)}` });
                    fight = -1;
                }
            }
            continue;
        }
        const text = e.text ?? "";
        if (e.kind === L.choice) {
            const cut = text.lastIndexOf("\n"), chosen = (cut < 0 ? text : text.slice(cut + 1)).trim(), event = cut < 0 ? "" : told(text.slice(0, cut).trim());
            if (chosen && !goesOn(chosen))
                out.push({ ...base, group: "events", tag: "choice", cls: "info", type: "", what: chosen, more: event || undefined });
        }
        else if (e.kind === L.upgraded)
            out.push({ ...base, group: "upgrades", tag: "upgraded", cls: "ok", type: "System", what: `${systemName(text.slice(0, 40))} to level ${e.value}` });
        else if (e.kind === L.note)
            out.push({ ...base, group: "events", tag: "note", cls: "info", type: "", what: text.split("\n")[0] });
        else if (e.kind === L.speed)
            out.push({ ...base, group: "speed", tag: "speed", cls: "", type: "", what: speedLine(e) });
        else if (e.kind === L.offered) {
            const things = text.split("\n").map((t) => /^(\S+) (\S+) (\d+)$/.exec(t)).filter((x) => x !== null);
            const store = out[out.length - 1]?.tag === "store" ? out.pop() : { ...base, group: "way", tag: "store", cls: "", type: "", what: "" };
            out.push({ ...store, what: `A store opened: ${things.map((x) => `${x[1] === "crew" ? speciesName(x[2]) : itemName(`${x[1]} ${x[2]}`)} (${x[3]})`).join(", ") || "nothing but supplies"}` });
        }
        else if (e.kind === L.fought) {
            const [ship, rest] = text.split("\n"), [how, long] = (rest ?? "").split(" ");
            const one = { ship, how: how, hull: e.value, ticks: Number(long), tick: e.tick };
            if (leftTwice(was, one) && e.tick - one.ticks === was.tick) {
                was = undefined;
                continue;
            }
            was = one;
            out.push({ ...base, group: "fights", tag: "fight", cls: e.value > 0 ? "bad" : "ok", type: "", what: `${enemyName(ship)}: ${FIGHT[how] ?? "over"}`,
                more: `${e.value > 0 ? `${num(e.value)} hull lost` : "no hull lost"}${Number(long) > 0 ? `, ${clock(Number(long))}` : ""}` });
        }
        else {
            const kind = { [L.bought]: "bought", [L.sold]: "sold", [L.gained]: "gained", [L.lost]: "lost", [L.died]: "died", [L.dismissed]: "dismissed", [L.cloned]: "cloned",
                [L.renamed]: "renamed", [L.left]: "left" }[e.kind];
            if (kind && text)
                add(out, { ...thing(kind, kind === "renamed" ? text.replace("\n", " -> ") : text, e.value, sector), at, tick: e.tick });
        }
    }
    return out;
}
// A moment of a demo, as a link that opens the web player there (`tick`: the demo's own). Without the player, or the
// tick, its text alone.
const momentLink = (text, pub, tick) => (pub && typeof tick === "number" && Number.isSafeInteger(tick) && tick >= 0 ? html `<a href="/demo/${pub}/watch?tick=${tick}" target="_blank" rel="noopener" title="Watch from here">${text}</a>` : html `${text}`);
// The lines as a table; `pub`: each time links to that moment in the web player.
function logTable(lines, o = {}) {
    if (!lines.length)
        return html `<p class="muted">Nothing.</p>`;
    const timed = lines.some((l) => l.at !== undefined), paid = lines.some((l) => l.scrap), typed = lines.some((l) => l.type);
    return html `<div class="scroll${lines.length > 15 ? " tall" : ""}"><table class="list runlines"><thead><tr>${timed ? html `<th class="num">Time</th>` : ""}${o.sector === false ? "" : html `<th class="num">Sector</th>`}<th></th>${typed ? html `<th>Type</th>` : ""}<th>What</th>${paid ? html `<th class="num">Scrap</th>` : ""}</tr></thead><tbody>
    ${lines.map((l) => html `<tr class="g-${l.group}">${timed ? html `<td class="num muted">${momentLink(clock(l.at), o.pub, l.tick)}</td>` : ""}${o.sector === false ? "" : html `<td class="num muted">${l.sector}</td>`}<td><span class="tag ${l.cls}">${l.tag}</span></td>${typed ? html `<td class="muted">${l.type}</td>` : ""}
      <td class="wrap">${l.what}${l.more ? html ` <span class="muted">${l.more}</span>` : ""}</td>${paid ? html `<td class="num ${l.scrap ? (l.scrap > 0 ? "plus" : "minus") : ""}">${l.scrap ? `${l.scrap > 0 ? "+" : "−"}${num(Math.abs(l.scrap))}` : ""}</td>` : ""}</tr>`)}
  </tbody></table></div>`;
}
// What came and went, added up: how many of each kind, for a line above the table.
function totals(items) {
    const n = new Map();
    for (const it of items)
        if (it.kind !== "renamed" && itemClass(it.name) !== "supplies")
            n.set(it.kind, (n.get(it.kind) ?? 0) + 1);
    const said = [["bought", "bought"], ["gained", "found"], ["sold", "sold"], ["lost", "lost"], ["left", "left behind"], ["died", "died"], ["cloned", "cloned"], ["dismissed", "dismissed"]];
    return said.filter(([k]) => n.get(k)).map(([k, w]) => `${n.get(k)} ${w}`).join(" · ");
}
return { GROUPS, itemLines, told, goesOn, logLines, momentLink, logTable, totals };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const compareModule = (() => {
const { DIFFICULTIES, shipLabel } = shipsModule;
const { kindKey, kindTitle } = namesModule;
const { REWARDS, middle } = rewardsModule;
// What a run is compared with: the runs of the same difficulty, of the same ship and of every ship. From parts, one per set
// of runs, by a key each. They come from the database (means.ts: the runs a player uploaded) or from a file's text
// (meansfile.ts: the player's own demos, as the game counted them for a report). Nothing here needs the server.
//
//   <ship or *>:<difficulty>:victory, :defeat   the means of the runs that ended so: { n, <counter>: mean, ... }
//   <ship or *>:<difficulty>:sectors            per sector, of the runs that got past it or won: [n, runs, scrap, hull, time, hull lost]
//   *:<difficulty>:wins                         of the won runs: { sectors: [as above], milestones: { <key>: [runs, sector, ticks] } }
//   *:<difficulty>:kinds                        per kind of sector, of the sectors the runs got past: [kind, sectors, in rewards]
//   *:<difficulty>:rewards                      FTL's scrap rewards per sector: [n, low from, low to, medium from, medium to, high from, high to]
//
// A sector's scrap compares with another's in medium rewards alone: the scrap divided by FTL's medium scrap reward in a
// sector of that number and difficulty (deeper sectors pay more). So a sector is compared with the sectors of its own
// kind, in medium rewards: "in rewards" is the median of that (the method of MxSadie4's sector data, rewards.ts).
// Fewer runs than this say nothing: every ship's are taken then. (How many runs a mean is of is always said.)
const MIN_LIKE = 3;
const finite = (x) => (typeof x === "number" && Number.isFinite(x) ? x : null);
function sectorMeans(part) {
    if (!Array.isArray(part))
        return [];
    return part.filter((r) => Array.isArray(r) && Number.isInteger(r[0]) && Number(r[1]) > 0)
        .map((r) => ({ n: Number(r[0]), runs: Number(r[1]), scrap: finite(r[2]), hull: finite(r[3]), time: finite(r[4]), damage: finite(r[5]) }));
}
function compareOf(parts, shipId, difficulty, result, source = null) {
    const ended = result === "victory" ? "wins" : "losses", level = DIFFICULTIES[difficulty] ?? "?";
    const likeOf = (id, who) => {
        const part = Object.hasOwn(parts, `${id}:${difficulty}:${result}`) ? parts[`${id}:${difficulty}:${result}`] : null;
        const n = Number(part?.n ?? 0);
        return { n, like: part && n >= MIN_LIKE ? { who: `${who} ${ended} on ${level}`, n, values: Object.fromEntries(Object.entries(part).map(([k, v]) => [k, finite(v)])) } : null };
    };
    const own = likeOf(shipId, `${shipLabel(shipId)}'s`), all = likeOf("*", "every ship's");
    const wins = (Object.hasOwn(parts, `*:${difficulty}:wins`) ? parts[`*:${difficulty}:wins`] : null);
    const part = (what) => { const p = Object.hasOwn(parts, `*:${difficulty}:${what}`) ? parts[`*:${difficulty}:${what}`] : null; return Array.isArray(p) ? p.filter((r) => Array.isArray(r)) : []; };
    const kinds = Object.fromEntries(part("kinds").filter((r) => typeof r[0] === "string" && Number.isInteger(r[1]) && Number(r[1]) >= MIN_LIKE && finite(r[2]) !== null)
        .map((r) => [kindKey(r[0]), { name: kindTitle(r[0]), sectors: Number(r[1]), pay: Number(r[2]) }]));
    const table = part("rewards").filter((r) => Number.isInteger(r[0]) && Number(r[0]) >= 1 && Number(r[0]) <= 8 && r.slice(1, 7).length === 6 && r.slice(1, 7).every((v) => finite(v) !== null));
    const rewards = table.length ? [1, 2, 3, 4, 5, 6, 7, 8].map((n) => { const r = table.find((x) => x[0] === n); return r ? { low: [r[1], r[2]], medium: [r[3], r[4]], high: [r[5], r[6]] } : null; }) : null;
    return {
        ship: shipLabel(shipId), level, source, kinds, rewards,
        units: [0, 1, 2, 3, 4, 5, 6, 7].map((i) => { const own = rewards?.[i], ftl = REWARDS[difficulty]?.[i]; return own ? middle(own.medium) : ftl ? middle(ftl.medium) : null; }),
        runs: Object.keys(parts).some((k) => /:(victory|defeat|sectors|wins|kinds)$/.test(k)),
        byShip: sectorMeans(parts[`${shipId}:${difficulty}:sectors`]).filter((r) => r.runs >= MIN_LIKE),
        byAll: sectorMeans(parts[`*:${difficulty}:sectors`]).filter((r) => r.runs >= MIN_LIKE),
        wins: sectorMeans(wins?.sectors).filter((r) => r.runs >= MIN_LIKE),
        likeShip: own.like, likeAll: all.like, like: own.like ?? all.like,
        few: !own.like && all.like ? own.n : null,
        milestones: Object.fromEntries(Object.entries(wins?.milestones ?? {}).filter(([, v]) => Array.isArray(v) && Number(v[0]) >= MIN_LIKE)
            .map(([k, v]) => [k, { runs: Number(v[0]), sector: Number(v[1]), at: Number(v[2]) }])),
    };
}
// Whether there is anything to compare the run with.
const compares = (c) => !!c && !!(c.like || c.byShip.length || c.byAll.length || c.wins.length || Object.keys(c.milestones).length || Object.keys(c.kinds).length || c.rewards);
return { MIN_LIKE, compareOf, compares };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const meansfileModule = (() => {
const { SHIPS, DIFFICULTIES, shipLabel } = shipsModule;
const { kindKey } = namesModule;
// The numbers a run is compared with, as a file's text: CSV. FTL: Rewind makes such a text of the player's own demos
// when it makes a run's report, and puts it into the report; the report's page reads it with this code. Nothing here
// needs the server.
//
// The file, line by line (cells apart by commas, or by semicolons or tabs as a spreadsheet may save them; a cell with a
// comma in it in quotes):
//   # ...                               a note
//   name,<what the numbers are called>
//   about,<whose runs they are, in a sentence>
//   source,<a name>,<a link>            where they come from: shown with the report, one line each
//   what,ship,difficulty,sector,runs,<a column per number...>     a table's head; then a row per set of runs:
//   wins | losses                       the means of the runs that ended so
//   sector                              ... of one sector, of the runs that got past it (or won)
//   sector of wins                      ... of the won runs alone
//   milestone <key>                     when the won runs reached it: the mean sector, and the mean time
//   what,difficulty,kind,sectors,in rewards                        another table's head; then a row per kind of sector:
//   kind                                of the sectors of that kind the runs got past: how many, and the median of their
//                                       scrap in medium rewards (a sector's scrap divided by FTL's medium scrap reward
//                                       in a sector of that number on that difficulty)
//   what,difficulty,sector,low from,low to,medium from,medium to,high from,high to
//   reward                              FTL's scrap rewards in a sector of that number: what each pays, from and to
// A file has the tables it has numbers for, each under its own head (a row's cells are read by the last head above it).
// ship: a ship's name ("Kestrel A"), its blueprint's, or "all". difficulty: Easy, Normal or Hard. runs: how many runs the
// row is the mean of. kind: a kind of sector by its name ("Engi Homeworlds"; "Starting sector", "The Last Stand") or by
// FTL's own (ENGI_HOME; START, FINAL). An empty cell: no number. Times as h:mm:ss.
//
// The parts they become (compare.ts): <ship or *>:<difficulty>:victory, :defeat, :sectors, *:<difficulty>:wins, and
//   *:<difficulty>:kinds      [the kind as the file names it, sectors, in rewards] each
//   *:<difficulty>:rewards    [sector, low from, low to, medium from, medium to, high from, high to] each
// A run's numbers by their column, and the key each has in the parts. (`time`: written as h:mm:ss, kept in ticks.)
const RUN = [
    ["score", "score"], ["ships defeated", "ships_defeated"], ["beacons explored", "beacons_explored"], ["scrap collected", "scrap_collected"], ["scrap in rewards", "scrap_rewards"],
    ["jumps", "beacons"], ["fights", "fights"], ["stores", "stores"], ["events", "events"], ["dives", "dives"],
    ["spent in stores", "scrap_spent"], ["scrap spent", "scrap_out"], ["scrap from sales", "scrap_sold"], ["crew gained", "crew_gained"], ["crew lost", "crew_lost"], ["crew dismissed", "crew_dismissed"],
    ["hull lost", "hull_damage"], ["hull repaired", "hull_repaired"], ["lowest hull", "hull_low"], ["hull left", ""],
    ["paused in fights", "paused_fight", true], ["paused outside", "paused_calm", true], ["time", "play_ticks", true],
];
// A sector's: the column, and its place in the sector's row of the parts ([sector, runs, scrap, hull, time, hull lost]).
const SECTOR = { "scrap collected": 2, "hull left": 3, time: 4, "hull lost": 5 };
const COLUMNS = ["what", "ship", "difficulty", "sector", "runs", ...RUN.map(([c]) => c)];
// The other tables' heads: the kinds of sector, and FTL's rewards.
const REWARD = ["low from", "low to", "medium from", "medium to", "high from", "high to"];
const KIND_COLUMNS = ["what", "difficulty", "kind", "sectors", "in rewards"];
const REWARD_COLUMNS = ["what", "difficulty", "sector", ...REWARD];
const TIMES = new Set(RUN.filter((r) => r[2]).map(([c]) => c));
const MAX_ROWS = 20000, MAX_SOURCES = 12, MAX_PROBLEMS = 20, MAX_KINDS = 60;
function csvRows(text) {
    const body = text.replace(/^\uFEFF/, "");
    const head = /^[ \t]*"?what"?[ \t]*([,;\t])/im.exec(body);
    const sep = head ? head[1] : ",";
    const rows = [];
    let row = [], cell = "", quoted = false, any = false, line = 1;
    const endCell = () => { row.push(cell.trim()); cell = ""; };
    const endRow = () => { endCell(); if (any)
        rows.push({ cells: row, line }); row = []; any = false; line++; };
    for (let i = 0; i < body.length && rows.length < MAX_ROWS; i++) {
        const c = body[i];
        if (quoted) {
            if (c === '"' && body[i + 1] === '"') {
                cell += '"';
                i++;
            }
            else if (c === '"')
                quoted = false;
            else {
                cell += c;
                if (c === "\n")
                    line++;
            }
        }
        else if (c === '"' && cell.trim() === "") {
            quoted = true;
            any = true;
        }
        else if (c === sep) {
            endCell();
            any = true;
        }
        else if (c === "\n" || c === "\r") {
            if (c === "\r" && body[i + 1] === "\n")
                i++;
            endRow();
        }
        else {
            cell += c;
            any ||= c !== " " && c !== "\t";
        }
    }
    endRow();
    return rows;
}
// A cell's number: "48.5", or "48,5" as a spreadsheet of another country writes it; a time as ticks. null: none.
function numberOf(cell, time) {
    const t = cell.trim();
    if (t === "" || t === "-" || t === "–")
        return null;
    if (time && t.includes(":")) {
        const p = t.split(":").map((x) => x.replace(",", "."));
        if (p.length > 3 || p.some((x) => !/^\d{1,6}(\.\d{1,3})?$/.test(x)))
            return NaN;
        const seconds = p.reduce((a, x) => a * 60 + Number(x), 0);
        return Math.round(seconds * 60);
    }
    if (!/^-?\d{1,9}([.,]\d{1,6})?$/.test(t))
        return NaN;
    const v = Number(t.replace(",", "."));
    return time ? Math.round(v * 60) : v;
}
const plain = (s) => s.trim().toLowerCase().replace(/[\s_]+/g, " ");
const BY_LABEL = new Map(SHIPS.map((s) => [plain(shipLabel(s.id)), s.id]));
function shipOf(cell) {
    const t = plain(cell);
    if (t === "all" || t === "*" || t === "every ship" || t === "all ships")
        return "*";
    const known = BY_LABEL.get(t);
    if (known)
        return known;
    return /^[A-Za-z0-9_]{1,40}$/.test(cell.trim()) ? cell.trim() : null;
}
function difficultyOf(cell) {
    const t = plain(cell), at = DIFFICULTIES.findIndex((d) => d.toLowerCase() === t);
    return at >= 0 ? at : /^[0-2]$/.test(t) ? Number(t) : null;
}
// (A link the page may show: to the web, and nothing in it that ends an attribute or a line.)
const linkOf = (cell) => (/^https?:\/\/[^\s"'<>\\^`{|}]{4,400}$/.test(cell.trim()) ? cell.trim() : null);
const said = (cell, most) => cell.replace(/[\u0000-\u001f\u007f]/g, " ").trim().slice(0, most);
function readMeans(text) {
    const out = { name: "", about: "", sources: [], parts: {}, problems: [] };
    const problem = (line, what) => { if (out.problems.length < MAX_PROBLEMS)
        out.problems.push(`line ${line}: ${what}`); };
    let cols = null;
    const sectors = new Map();
    const wins = new Map();
    const kinds = new Map(), rewards = new Map();
    csvRows(text).forEach(({ cells: row, line }) => {
        const what = plain(row[0] ?? "");
        if (what === "" || what.startsWith("#"))
            return;
        if (what === "name") {
            out.name = said(row[1] ?? "", 60);
            return;
        }
        if (what === "about") {
            out.about = said(row[1] ?? "", 400);
            return;
        }
        if (what === "source") {
            const url = linkOf(row[2] ?? "");
            if (!url)
                problem(line, "a source needs a name and a link that begins with http:// or https://");
            else if (out.sources.length < MAX_SOURCES)
                out.sources.push({ label: said(row[1] ?? "", 160) || url, url });
            return;
        }
        if (what === "what") {
            cols = row.map(plain);
            return;
        }
        if (!cols) {
            problem(line, `"${said(row[0], 30)}" before the table's head (what,ship,difficulty,...)`);
            return;
        }
        const cell = (name) => { const i = cols.indexOf(name); return i < 0 ? "" : row[i] ?? ""; };
        const difficulty = difficultyOf(cell("difficulty"));
        if (difficulty === null) {
            problem(line, `the difficulty "${said(cell("difficulty"), 30)}" isn't Easy, Normal or Hard`);
            return;
        }
        const value = (name) => {
            const v = numberOf(cell(name), TIMES.has(name));
            if (v !== null && !Number.isFinite(v)) {
                problem(line, `"${said(cell(name), 30)}" (${name}) isn't a number`);
                return null;
            }
            return v;
        };
        // (The tables that aren't of a ship's runs: the kinds of sector, and FTL's rewards.)
        if (what === "kind") {
            const kind = said(cell("kind"), 60), count = numberOf(cell("sectors"), false), pay = value("in rewards");
            const of = kinds.get(difficulty) ?? new Map();
            if (!kind)
                problem(line, "kind: which kind of sector the row is of");
            else if (count === null || !Number.isInteger(count) || count < 1)
                problem(line, "sectors: how many sectors the row is of");
            else if (pay === null || pay < 0)
                problem(line, "in rewards: the median of the sectors' scrap in medium rewards");
            else if (of.size < MAX_KINDS || of.has(kindKey(kind)))
                kinds.set(difficulty, of.set(kindKey(kind), [kind, count, pay]));
            return;
        }
        if (what === "reward") {
            const n = numberOf(cell("sector"), false), six = REWARD.map(value);
            if (n === null || !Number.isInteger(n) || n < 1 || n > 8)
                problem(line, "sector: 1 to 8");
            else if (six.some((v) => v === null || v < 0) || six[0] > six[1] || six[2] > six[3] || six[4] > six[5] || !(six[3] > 0))
                problem(line, `a reward's row needs ${REWARD.join(", ")}: what each reward pays, from and to`);
            else
                rewards.set(difficulty, (rewards.get(difficulty) ?? new Map()).set(n, [n, ...six]));
            return;
        }
        const ship = shipOf(cell("ship")), runs = numberOf(cell("runs"), false);
        if (ship === null) {
            problem(line, `the ship "${said(cell("ship"), 30)}" isn't one`);
            return;
        }
        if (runs === null || !Number.isInteger(runs) || runs < 1) {
            problem(line, "runs: how many runs the row is the mean of");
            return;
        }
        const key = `${ship}:${difficulty}`;
        const sectorRow = () => {
            const n = numberOf(cell("sector"), false);
            if (n === null || !Number.isInteger(n) || n < 1 || n > 8) {
                problem(line, "sector: 1 to 8");
                return null;
            }
            const r = [n, runs, null, null, null, null];
            for (const [name, place] of Object.entries(SECTOR))
                r[place] = value(name);
            return [n, r];
        };
        const won = () => { if (!wins.has(difficulty))
            wins.set(difficulty, { sectors: new Map(), milestones: {} }); return wins.get(difficulty); };
        const milestone = /^milestone ([a-z0-9]{1,20})$/.exec(what);
        if (what === "wins" || what === "victory" || what === "losses" || what === "defeat") {
            const part = { n: runs };
            for (const [name, k] of RUN) {
                const v = k ? value(name) : null;
                if (v !== null)
                    part[k] = v;
            }
            out.parts[`${key}:${what === "wins" || what === "victory" ? "victory" : "defeat"}`] = part;
        }
        else if (what === "sector") {
            const r = sectorRow();
            if (r) {
                if (!sectors.has(key))
                    sectors.set(key, new Map());
                sectors.get(key).set(r[0], r[1]);
            }
        }
        else if (what === "sector of wins") {
            const r = sectorRow();
            if (r && ship === "*")
                won().sectors.set(r[0], r[1]);
        }
        else if (milestone) {
            const sector = value("sector"), time = value("time");
            if (ship === "*" && sector !== null && time !== null)
                won().milestones[milestone[1]] = [runs, sector, time];
        }
        else
            problem(line, `"${said(row[0], 30)}" isn't a kind of row (wins, losses, sector, sector of wins, milestone ..., kind, reward)`);
    });
    if (!cols)
        problem(0, "no table's head (what,ship,difficulty,sector,runs,...)");
    const sorted = (m) => [...m].sort((a, b) => a[0] - b[0]).map(([, r]) => r);
    for (const [key, rows] of sectors)
        out.parts[`${key}:sectors`] = sorted(rows);
    for (const [difficulty, w] of wins)
        out.parts[`*:${difficulty}:wins`] = { sectors: sorted(w.sectors), milestones: w.milestones };
    for (const [difficulty, of] of kinds)
        out.parts[`*:${difficulty}:kinds`] = [...of.values()];
    for (const [difficulty, of] of rewards)
        out.parts[`*:${difficulty}:rewards`] = sorted(of);
    return out;
}
// ---- Writing one.
const quote = (cell) => (/[",;\n\r]/.test(cell) || cell !== cell.trim() ? `"${cell.replace(/"/g, '""')}"` : cell);
const line = (cells) => { let end = cells.length; while (end > 1 && cells[end - 1] === "")
    end--; return cells.slice(0, end).map(quote).join(","); };
// h:mm:ss, to the second.
function csvTime(ticks) {
    const s = Math.round(ticks / 60), p = (n) => String(n).padStart(2, "0");
    return `${Math.floor(s / 3600)}:${p(Math.floor(s / 60) % 60)}:${p(s % 60)}`;
}
const csvNumber = (v) => String(Math.round(v * 100) / 100);
function writeMeans(f, notes = []) {
    const out = [...notes.map((n) => `# ${n}`), line(["name", f.name]), line(["about", f.about]), ...f.sources.map((s) => line(["source", s.label, s.url]))];
    // (The runs' table, where the file has any.)
    if (Object.keys(f.parts).some((k) => /:(victory|defeat|sectors|wins)$/.test(k)))
        out.push(line(COLUMNS));
    const cell = (v, time = false) => (typeof v === "number" && Number.isFinite(v) ? (time ? csvTime(v) : csvNumber(v)) : "");
    const row = (what, ship, difficulty, sector, runs, values) => out.push(line([what, ship === "*" ? "all" : shipLabel(ship), DIFFICULTIES[difficulty] ?? String(difficulty), sector, cell(runs), ...RUN.map(([c]) => values[c] ?? "")]));
    const sectorRows = (what, ship, difficulty, rows) => {
        for (const r of Array.isArray(rows) ? rows : [])
            row(what, ship, difficulty, cell(r[0]), r[1], Object.fromEntries(Object.entries(SECTOR).map(([name, place]) => [name, cell(r[place], name === "time")])));
    };
    const order = (id) => (id === "*" ? -1 : SHIPS.findIndex((s) => s.id === id) + (SHIPS.some((s) => s.id === id) ? 0 : 1000));
    const sets = [...new Set(Object.keys(f.parts).map((k) => k.split(":").slice(0, 2).join(":")))]
        .map((k) => ({ ship: k.split(":")[0], difficulty: Number(k.split(":")[1]) }))
        .sort((a, b) => a.difficulty - b.difficulty || order(a.ship) - order(b.ship) || (a.ship < b.ship ? -1 : 1));
    for (const { ship, difficulty } of sets) {
        const key = `${ship}:${difficulty}`;
        for (const [what, result] of [["wins", "victory"], ["losses", "defeat"]]) {
            const part = f.parts[`${key}:${result}`];
            if (part)
                row(what, ship, difficulty, "", part.n, Object.fromEntries(RUN.filter(([, k]) => k).map(([c, k, time]) => [c, cell(part[k], !!time)])));
        }
        sectorRows("sector", ship, difficulty, f.parts[`${key}:sectors`]);
        const won = f.parts[`${key}:wins`];
        if (won && ship === "*") {
            sectorRows("sector of wins", ship, difficulty, won.sectors);
            for (const [k, v] of Object.entries(won.milestones ?? {}))
                row(`milestone ${k}`, ship, difficulty, cell(v[1]), v[0], { time: cell(v[2], true) });
        }
    }
    // The kinds of sector, then FTL's rewards: a table each, by difficulty.
    const table = (what, columns, rows) => {
        const of = [0, 1, 2].flatMap((difficulty) => { const part = f.parts[`*:${difficulty}:${what}`]; return Array.isArray(part) ? part.map((r) => rows(difficulty, r)) : []; });
        if (of.length)
            out.push(line(columns), ...of.map(line));
    };
    table("kinds", KIND_COLUMNS, (difficulty, r) => ["kind", DIFFICULTIES[difficulty], String(r[0]), cell(r[1]), cell(r[2])]);
    table("rewards", REWARD_COLUMNS, (difficulty, r) => ["reward", DIFFICULTIES[difficulty], ...r.slice(0, 7).map((v) => cell(v))]);
    return `${out.join("\n")}\n`;
}
return { readMeans };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const notesModule = (() => {
const { html, ticks } = markupModule;
// The notes a player wrote during the run (F11 in the game): a section of the demo's page and of its report.
//
// A demo holds their texts in META `notes`, a line each, and (Rewind 0.70 on) each note's moment in META
// `note_ticks`, a tick a line. With the moments, each note says when in the run it was written, in which sector, and
// links to that moment in the web player (/demo/<id>/watch?tick=<tick>); a demo without them lists the texts only.
// A report has the demo's log too, where every note stands with its moment: an older demo's notes get theirs from there.
const MAX_NOTES = 200;
// `moments`: the notes' ticks from the demo's log, one a note that has a text, where META has none. `sectors`: the run's,
// each with the moment it was reached (counted from the timer's start), to say which sector a note was written in.
function notesPanel(meta, pub, watchable, also = {}) {
    const texts = String(meta.notes ?? "").split("\n").map((s) => s.trim()).slice(0, MAX_NOTES);
    if (!texts.some((t) => t))
        return "";
    const said = String(meta.note_ticks ?? "").split("\n");
    // (The moments count only when there is one for every text. There may be more: the site cuts a demo's notes at its
    // text limit, at their end, and leaves the moments whole.)
    const lines = String(meta.notes ?? "").split("\n").length;
    let moments = said.length >= lines && said.every((s) => /^\d{1,9}$/.test(s)) ? said.slice(0, lines).map(Number) : null;
    // (The log's: one for each text, in their order.)
    const written = texts.filter((t) => t).length;
    if (!moments && also.moments && also.moments.length === written) {
        let k = 0;
        moments = texts.map((t) => (t ? also.moments[k++] : null));
    }
    const start = /^\d{1,9}$/.test(meta.timer_start ?? "") ? Number(meta.timer_start) : 0;
    const sectors = (also.sectors ?? []).filter((x) => Number.isFinite(x.at)).sort((a, b) => a.at - b.at);
    const sectorAt = (at) => { let n = null; for (const x of sectors)
        if (x.at <= at)
            n = x.n; return n ?? sectors[0]?.n ?? null; };
    const timed = !!moments, placed = timed && sectors.length > 0;
    return html `<div class="panel" id="notes">
    <h2 class="tab">Notes</h2>
    <table class="list notes">${timed ? html `<thead><tr>${placed ? html `<th class="num">Sector</th>` : ""}<th class="num">Time</th><th>Note</th>${watchable ? html `<th></th>` : ""}</tr></thead>` : ""}<tbody>${texts.map((text, i) => {
        if (!text)
            return "";
        const tick = moments ? moments[i] : null, at = tick === null ? null : Math.max(0, tick - start);
        return html `<tr>
      ${placed ? html `<td class="num muted" title="The sector the note was written in">${at === null ? "" : sectorAt(at) ?? ""}</td>` : ""}
      ${timed ? html `<td class="num muted" title="The run's time when the note was written">${at === null ? "" : ticks(at)}</td>` : ""}
      <td class="wrap">${text}</td>
      ${timed && watchable ? html `<td class="actions">${tick === null ? "" : html `<a class="button small" href="/demo/${pub}/watch?tick=${tick}" target="_blank" rel="noopener">Watch</a>`}</td>` : ""}</tr>`;
    })}
    </tbody></table>
    <p class="muted small">Written by the player during the run.${timed ? "" : " This demo doesn't say when."}</p>
  </div>`;
}
return { notesPanel };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const chartsModule = (() => {
const { html } = markupModule;
// Charts as inline SVG: no library, no script, nothing for the browser to fetch. Colours come from the style sheet by
// class (s0..s7 and k0..k7 fills, l0..l7 lines, won/lost); the pages' CSP takes no inline styles. A value that has no room
// beside its bar is in the bar's tooltip, and in the table near the chart.
const PAD = { l: 42, r: 8, t: 16, b: 24 };
const nothing = (o) => html `<p class="muted">${o.none ?? "Nothing to show yet."}</p>`;
// 0 to a round number above the largest value, and the grid's step.
function scale(max) {
    if (!(max > 0))
        return { top: 1, step: 1 };
    const raw = max / 4, mag = 10 ** Math.floor(Math.log10(raw));
    const step = [1, 2, 2.5, 5, 10].map((k) => k * mag).find((s) => s >= raw);
    return { top: Math.ceil(max / step) * step, step };
}
// The same for times in ticks: steps of whole seconds, minutes or hours.
const MINUTE = 3600;
function timeScale(max) {
    if (!(max > 0))
        return { top: MINUTE, step: MINUTE };
    const step = [1 / 6, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 240, 600, 1200].map((m) => m * MINUTE).find((s) => max / s <= 5) ?? max / 4;
    return { top: Math.ceil(max / step) * step, step };
}
// How wide a text is, about: 11px bold text takes 6.4 px a character.
const wide = (text) => text.length * 6.4;
const r1 = (x) => Math.round(x * 10) / 10;
const short = (x) => (Math.abs(x) >= 10000 ? `${Math.round(x / 1000)}k` : `${Math.round(x * 10) / 10}`);
// Minutes, or hours and minutes: 12:30 of ticks reads "12 m", 90 minutes "1:30 h".
const shortTime = (t) => { const m = t / MINUTE; return m < 1 ? `${Math.round(t / 60)} s` : m < 100 ? `${m < 10 ? r1(m) : Math.round(m)} m` : `${Math.floor(m / 60)}:${String(Math.round(m % 60)).padStart(2, "0")} h`; };
function frame(w, h, bottom, top, step, fmt, t = PAD.t) {
    const y = (v) => r1(t + (h - t - bottom) * (1 - v / top));
    const rows = [];
    for (let v = 0; v <= top + 1e-9; v += step)
        rows.push(html `<line class="grid" x1="${PAD.l}" x2="${w - PAD.r}" y1="${y(v)}" y2="${y(v)}"/><text x="${PAD.l - 6}" y="${y(v) + 4}" text-anchor="end">${fmt(v)}</text>`);
    return html `${rows}<line class="axis" x1="${PAD.l}" x2="${w - PAD.r}" y1="${y(0)}" y2="${y(0)}"/>`;
}
const bottomOf = (labels) => (labels.some((l) => typeof l !== "string") ? PAD.b + 16 : PAD.b);
const nameOf = (l) => (typeof l === "string" ? l : `Sector ${l.top}${l.sub ? ` (${l.sub})` : ""}`); // (labels of two lines: a sector's number and its kind)
function xLabels(labels, w, h, bottom) {
    const slot = (w - PAD.l - PAD.r) / Math.max(1, labels.length);
    const widest = Math.max(...labels.map((l) => (typeof l === "string" ? wide(l) : wide(l.top))));
    const every = Math.max(1, Math.ceil((widest + 6) / slot));
    return html `${labels.map((l, i) => {
        if (i % every)
            return "";
        const x = r1(PAD.l + slot * (i + 0.5)), y = h - bottom + 15;
        if (typeof l === "string")
            return html `<text x="${x}" y="${y}" text-anchor="middle">${l}</text>`;
        // (The second line takes as many words as fit.)
        let sub = l.sub;
        while (wide(sub) > slot - 4 && sub.includes(" "))
            sub = sub.slice(0, sub.lastIndexOf(" "));
        return html `<text class="val" x="${x}" y="${y}" text-anchor="middle">${l.top}</text><text x="${x}" y="${y + 14}" text-anchor="middle">${sub}</text>${l.cls ? html `<rect class="kind ${l.cls}" x="${r1(x - Math.min(slot - 12, 60) / 2)}" y="${y + 19}" width="${r1(Math.min(slot - 12, 60))}" height="2"/>` : ""}`;
    })}`;
}
// (In a box that scrolls: a chart keeps a size its texts can be read at, on a phone too. `free`: it has few, and shrinks.)
const svg = (w, h, label, body, free = false) => html `<div class="scroll chartbox"><svg class="chart${free ? " free" : w > 700 ? " big" : ""}" viewBox="0 0 ${w} ${h}" role="img" aria-label="${label}">${body}</svg></div>`;
function legend(series, cls = "") {
    return html `<p class="legend${cls ? ` ${cls}` : ""}">${series.map((s) => html `<span${s.layer ? html ` class="${s.layer}"` : ""}${s.title ? html ` title="${s.title}"` : ""}><i class="${s.cls}${s.line ? " line" : ""}"></i>${s.name}</span>`)}</p>`;
}
// A bar standing on the axis, its upper corners rounded.
function column(cls, x, y, w, h, title) {
    const r = Math.min(3, w / 2, h);
    return html `<path class="bar ${cls}" d="M${r1(x)} ${r1(y + h)}v${r1(r - h)}q0 ${-r} ${r} ${-r}h${r1(w - 2 * r)}q${r} 0 ${r} ${r}v${r1(h - r)}z"><title>${title}</title></path>`;
}
// Bars side by side for each label: one per series (a run against the means, say). Every bar says its value: the bars
// are as wide as the widest of them where there is room, and where there isn't the values stand upright over them.
// `time`: the values are ticks.
function bars(label, labels, series, o = {}) {
    const w = o.w ?? 560, fmt = o.fmt ?? (o.time ? shortTime : short), bottom = bottomOf(labels), marks = o.marks ?? [];
    const max = Math.max(0, ...series.flatMap((s) => [...s.values, ...(s.hi ?? [])].map((v) => v ?? 0)), ...marks.flatMap((m) => m.values.map((v) => v ?? 0)));
    if (!labels.length || !(max > 0))
        return nothing(o);
    const { top, step } = o.time ? timeScale(max) : scale(max);
    const slot = (w - PAD.l - PAD.r) / labels.length, room = (slot * 0.92) / series.length;
    const widest = Math.max(0, ...series.flatMap((s) => s.values.map((v) => (v ? wide(fmt(v)) : 0))));
    const bw = Math.min(room, Math.max(26, widest + 6)), upright = widest + 4 > bw;
    // (Upright values need the room above the tallest bar.)
    const t = PAD.t + (upright ? Math.ceil(widest) - 8 : 0), h = (o.h ?? 210) + t - PAD.t, inner = h - t - bottom;
    const out = [];
    const y = (v) => t + inner * (1 - v / top);
    labels.forEach((l, i) => series.forEach((s, k) => {
        const v = s.values[i];
        if (v === null || v === undefined)
            return;
        const x = PAD.l + slot * i + (slot - bw * series.length) / 2 + bw * k, mid = x + (bw - 2) / 2;
        const lo = s.lo?.[i], hi = s.hi?.[i], text = fmt(v);
        const ranged = lo !== null && lo !== undefined && hi !== null && hi !== undefined;
        out.push(column(s.cls, x, y(v), bw - 2, Math.max((inner * v) / top, v > 0 ? 1 : 0), `${nameOf(l)}: ${s.name} ${text}${ranged ? `, the middle half from ${fmt(lo)} to ${fmt(hi)}` : ""}`));
        if (ranged)
            out.push(html `${["range case", "range"].map((c) => html `<path class="${c}" d="M${r1(mid)} ${r1(y(hi))}V${r1(y(lo))}"/>`)}`);
        if (!(v > 0))
            return;
        const at = r1(Math.min(y(v), ranged ? y(hi) : Infinity) - 4);
        out.push(upright ? html `<text class="val" x="${r1(mid + 4)}" y="${at}" transform="rotate(-90 ${r1(mid + 4)} ${at})">${text}</text>`
            : html `<text class="val" x="${r1(mid)}" y="${at}" text-anchor="middle">${text}</text>`);
    }));
    // (The lines first, then the numbers: no line crosses another's number.)
    const said = [];
    labels.forEach((l, i) => marks.forEach((m) => {
        const v = m.values[i];
        if (v === null || v === undefined)
            return;
        const d = `M${r1(PAD.l + slot * (i + 0.04))} ${r1(y(v))}H${r1(PAD.l + slot * (i + 0.96))}`;
        out.push(html `<g class="${m.layer}"><title>${nameOf(l)}: ${m.name} ${fmt(v)}</title><path class="yard case" d="${d}"/><path class="yard ${m.cls}" d="${d}"/></g>`);
        said.push(html `<g class="${m.layer}"><text class="mval" x="${r1(PAD.l + slot * (i + (m.left ? 0.04 : 0.96)))}" y="${r1(y(v) - 4)}"${m.left ? "" : html ` text-anchor="end"`}>${fmt(v)}</text></g>`);
    }));
    out.push(...said);
    return svg(w, h, label, html `${frame(w, h, bottom, top, step, fmt, t)}${out}${xLabels(labels, w, h, bottom)}`);
}
// Bars stacked from the axis up, one segment per series (scrap spent on each kind of thing, say), a gap between them.
// `line`: a value marked across the chart at a place between the labels (a median: [0..labels.length], its name).
function stacked(label, labels, series, o = {}) {
    const w = o.w ?? 560, h = o.h ?? 210, fmt = o.fmt ?? short, bottom = bottomOf(labels);
    const totals = labels.map((_, i) => series.reduce((a, s) => a + (s.values[i] ?? 0), 0));
    const max = Math.max(0, ...totals);
    if (!labels.length || !(max > 0))
        return nothing(o);
    const { top, step } = o.time ? timeScale(max) : scale(max);
    const inner = h - PAD.t - bottom, slot = (w - PAD.l - PAD.r) / labels.length, bw = Math.min(34, slot * 0.72);
    const out = [];
    labels.forEach((l, i) => {
        let base = 0;
        const x = PAD.l + slot * i + (slot - bw) / 2;
        for (const s of series) {
            const v = s.values[i] ?? 0;
            if (v <= 0)
                continue;
            const y = PAD.t + inner * (1 - (base + v) / top), bh = (inner * v) / top, shown = bh > 4 ? bh - 2 : bh, text = fmt(v);
            out.push(html `<rect class="bar ${s.cls}" x="${r1(x)}" y="${r1(y)}" width="${r1(bw)}" height="${r1(shown)}"><title>${nameOf(l)}: ${s.name} ${text}</title></rect>`);
            if (series.length > 1 && shown >= 13 && wide(text) <= bw - 2)
                out.push(html `<text class="val in" x="${r1(x + bw / 2)}" y="${r1(y + shown / 2 + 4)}" text-anchor="middle">${text}</text>`);
            base += v;
        }
        const all = fmt(totals[i]);
        if (o.totals !== false && totals[i] > 0 && wide(all) <= slot)
            out.push(html `<text class="val" x="${r1(x + bw / 2)}" y="${r1(PAD.t + inner * (1 - totals[i] / top) - 4)}" text-anchor="middle">${all}</text>`);
    });
    const place = o.line ? Math.min(labels.length, Math.max(0, o.line[0])) : 0, at = PAD.l + slot * place, right = at > w * 0.6;
    const under = Math.min(labels.length - 1, Math.floor(place)), over = Math.abs(place - under - 0.5) * slot < bw / 2 + 4;
    const down = over ? Math.max(PAD.t - 4, PAD.t + inner * (1 - totals[under] / top) - 16) : h - bottom;
    const line = o.line ? html `<path class="mark" d="M${r1(at)} ${PAD.t - 12}V${r1(down)}"/><text x="${r1(at + (right ? -5 : 5))}" y="${PAD.t - 3}" text-anchor="${right ? "end" : "start"}">${o.line[1]}</text>` : "";
    return svg(w, h, label, html `${frame(w, h, bottom, top, step, fmt)}${out}${line}${xLabels(labels, w, h, bottom)}`);
}
// Lines over the labels; a missing value breaks the line.
function lines(label, labels, series, o = {}) {
    const w = o.w ?? 560, fmt = o.fmt ?? (o.time ? shortTime : short), bottom = bottomOf(labels);
    const max = Math.max(0, ...series.flatMap((s) => s.values.map((v) => v ?? 0)));
    if (!labels.length || !(max > 0))
        return nothing(o);
    const { top, step } = o.time ? timeScale(max) : scale(max);
    const base = o.deltas ? series[o.deltas.of] : undefined, others = (o.deltas?.against ?? []).map((k) => series[k]).filter((s) => s && s !== base);
    const said = base && others.length ? others.length : 0, ROW = 13;
    // (The values stand over the points: room for them over the highest.)
    const t = PAD.t + (said ? said * ROW + 6 : 0), h = (o.h ?? 210) + t - PAD.t;
    const inner = h - t - bottom, slot = (w - PAD.l - PAD.r) / labels.length;
    const at = (i, v) => [r1(PAD.l + slot * (i + 0.5)), r1(t + inner * (1 - v / top))];
    const notes = [];
    if (said)
        base.values.forEach((v, i) => {
            if (v === null || v === undefined)
                return;
            const rows = others.map((s) => ({ s, m: s.values[i] })).filter((r) => r.m !== null && r.m !== undefined);
            if (!rows.length)
                return;
            const [x, y] = at(i, v);
            // (Over the point; under it where the line is below all it is measured against, and there is room down to the axis.)
            const under = rows.every((r) => r.m > v) && y + 12 + rows.length * ROW < h - bottom;
            rows.forEach((r, k) => {
                const d = v - r.m, shown = fmt(Math.abs(d)), flat = shown === fmt(0);
                const text = `${flat ? "" : d > 0 ? "+" : "−"}${shown}`, tone = flat || !o.deltas.good ? "" : d > 0 === o.deltas.good > 0 ? " up" : " down";
                const width = 10 + wide(text), left = r1(Math.min(w - PAD.r - width, Math.max(PAD.l + 2, x - width / 2)));
                const line = r1(under ? y + 19 + k * ROW : y - 9 - (rows.length - 1 - k) * ROW);
                notes.push(html `<g><title>${nameOf(labels[i])}: ${base.name} ${fmt(v)}, ${r.s.name} ${fmt(r.m)}</title><rect class="${r.s.cls.replace("l", "s")}" x="${left}" y="${r1(line - 8)}" width="7" height="7" rx="1.5"/><text class="delta${tone}" x="${r1(left + 10)}" y="${line}">${text}</text></g>`);
            });
        });
    const out = series.map((s) => {
        const runs = [[]];
        s.values.forEach((v, i) => (v === null || v === undefined ? runs.push([]) : runs[runs.length - 1].push(at(i, v).join(","))));
        const dots = s.values.map((v, i) => {
            if (v === null || v === undefined)
                return "";
            const [x, y] = at(i, v);
            return html `<circle class="pt ${s.cls.replace("l", "s")}" cx="${x}" cy="${y}" r="4"><title>${nameOf(labels[i])}: ${s.name} ${fmt(v)}</title></circle>`;
        });
        const drawn = html `${runs.filter((r) => r.length > 1).map((r) => html `<polyline class="${s.cls}${s.dash ? " dash" : ""}" points="${r.join(" ")}"/>`)}${dots}`;
        return s.layer ? html `<g class="${s.layer}">${drawn}</g>` : drawn;
    });
    return svg(w, h, label, html `${frame(w, h, bottom, top, step, fmt, t)}${out}${notes}${xLabels(labels, w, h, bottom)}`);
}
// Counts in steps (a histogram), in one colour or stacked by what they are.
function histogram(label, buckets, o = {}) {
    return bars(label, buckets.map((b) => b.label), [{ name: "runs", cls: "s0", values: buckets.map((b) => b.n) }], { ...o, fmt: (x) => `${Math.round(x)}` });
}
function rows(label, all, o = {}) {
    const w = o.w ?? 560, fmt = o.fmt ?? short, rowH = 22, lw = o.names ?? 130, nw = o.notes ?? 56, cw = w - lw - nw - 46;
    const max = o.max ?? Math.max(0, ...all.flatMap((r) => [r.value ?? 0, r.mark ?? 0, ...(r.marks ?? []).map((m) => m.at)]));
    if (!all.length || !(max > 0))
        return nothing(o);
    let y = 4, gone = false;
    const out = all.map((r) => {
        if (r.apart && !gone) {
            gone = true;
            y += 10;
        }
        const top = y, v = r.value ?? 0, bw = (cw * v) / max, rr = Math.min(3, bw);
        y += rowH;
        // Every number is written out: the bar's own at its end, each line's beside the line. The bar's goes inside the
        // bar where a line stands in its place; a line's goes to the line's left where its right is taken.
        const wide = (s) => s.length * 6.4 + 4, own = r.value === null ? "–" : fmt(v), end = lw + bw;
        const lines = [...(r.mark !== null && r.mark !== undefined ? [{ at: r.mark, layer: "" }] : []), ...(r.marks ?? []).map((m) => ({ at: m.at, layer: m.layer }))].map((m) => ({ ...m, x: lw + (cw * m.at) / max, text: fmt(m.at) }));
        const inside = bw > wide(own) + 10 && lines.some((m) => m.x > end - 2 && m.x < end + wide(own) + 12);
        const taken = [inside ? [end - wide(own) - 6, end] : [end, end + wide(own) + 8]];
        const free = (a, b) => taken.every(([c, d]) => b <= c || a >= d);
        const said = new Map();
        for (const m of lines.slice().sort((a, b) => b.x - a.x)) {
            const tw = wide(m.text), right = free(m.x + 3, m.x + 5 + tw), left = !right && free(m.x - 5 - tw, m.x - 3);
            if (!right && !left)
                continue;
            taken.push(right ? [m.x + 3, m.x + 5 + tw] : [m.x - 5 - tw, m.x - 3]);
            said.set(m.layer, html `<text class="mval" x="${r1(right ? m.x + 5 : m.x - 5)}" y="${top + 15}"${right ? "" : html ` text-anchor="end"`}>${m.text}</text>`);
        }
        return html `<g>${r.title ? html `<title>${r.title}</title>` : ""}<rect class="hit" x="0" y="${top}" width="${w}" height="${rowH}"/>${r.at && o.ats ? html `<text class="at" x="${o.ats}" y="${top + 15}" text-anchor="end">${r.at}</text>` : ""}<text x="${lw - 8}" y="${top + 15}" text-anchor="end">${r.label}</text>
      ${bw > 0 ? html `<path class="bar ${r.cls ?? "s0"}" d="M${lw} ${top + 4}h${r1(bw - rr)}q${r1(rr)} 0 ${r1(rr)} ${r1(rr)}v${r1(14 - 2 * rr)}q0 ${r1(rr)} ${r1(-rr)} ${r1(rr)}h${r1(rr - bw)}z"/>` : ""}
      ${r.mark !== null && r.mark !== undefined ? html `<path class="mark solid" d="M${r1(lw + (cw * r.mark) / max)} ${top + 2}v18"/>${said.get("") ?? ""}` : ""}
      ${(r.marks ?? []).map((m) => {
            const d = `M${r1(lw + (cw * m.at) / max)} ${top + 1}v20`;
            return html `<g class="${m.layer}"><title>${r.label}: ${m.name} ${fmt(m.at)}</title><path class="yard case" d="${d}"/><path class="yard ${m.cls}" d="${d}"/>${said.get(m.layer) ?? ""}</g>`;
        })}
      <text class="val${inside ? " in" : ""}" x="${r1(inside ? end - 6 : end + 6)}" y="${top + 15}"${inside ? html ` text-anchor="end"` : ""}>${own}</text>
      ${r.note ? html `<text x="${w - 2}" y="${top + 15}" text-anchor="end">${r.note}</text>` : ""}</g>`;
    });
    return svg(w, y + 4, label, html `${out}`);
}
// One whole in parts, as one bar: each part's amount in it where it fits. `of`: what the full width stands for, so two such
// bars compare.
function parts(label, all, of, o = {}) {
    const w = o.w ?? 560, fmt = o.fmt ?? short;
    if (!(of > 0))
        return nothing(o);
    let x = 0;
    return svg(w, 30, label, html `${all.filter((p) => p.value > 0).map((p) => {
        const pw = (w * p.value) / of, at = x, shown = Math.max(1, pw - 2), text = fmt(p.value);
        x += pw;
        return html `<rect class="bar ${p.cls}" x="${r1(at)}" y="1" width="${r1(shown)}" height="28" rx="${shown > 8 ? 3 : 0}"><title>${p.name}: ${text}</title></rect>${wide(text) <= shown - 8 ? html `<text class="val in" x="${r1(at + 5)}" y="19">${text}</text>` : ""}`;
    })}`, true);
}
// A row of won/lost bars per label, for win rates by ship and the like: the bar is the share, the text the counts.
function winBars(label, ships, o = {}) {
    const w = o.w ?? 560, rowH = 18, h = ships.length * rowH + 8, lw = 92, cw = w - lw - 70;
    if (!ships.length)
        return html `<p class="muted">Nothing to show yet.</p>`;
    return svg(w, h, label, html `${ships.map((r, i) => {
        const y = 4 + i * rowH, n = r.wins + r.losses, ww = n ? (cw * r.wins) / n : 0;
        return html `<g><title>${r.label}: ${r.wins} won, ${r.losses} lost</title><text x="${lw - 6}" y="${y + 12}" text-anchor="end">${r.label}</text>
      <rect class="dim" x="${lw}" y="${y + 2}" width="${cw}" height="${rowH - 6}" rx="1.5"/>
      ${n ? html `<rect class="won" x="${lw}" y="${y + 2}" width="${r1(Math.max(0, ww - 2))}" height="${rowH - 6}" rx="1.5"/><rect class="lost" x="${r1(lw + ww)}" y="${y + 2}" width="${r1(cw - ww)}" height="${rowH - 6}" rx="1.5"/>` : ""}
      <text class="val" x="${lw + cw + 6}" y="${y + 12}">${n ? `${Math.round((100 * r.wins) / n)} %` : "–"}</text>
      <text x="${w - 2}" y="${y + 12}" text-anchor="end">${r.wins}–${r.losses}</text></g>`;
    })}`);
}
return { short, shortTime, legend, bars, stacked, lines, rows, parts };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const symbolsModule = (() => {
const { html } = markupModule;
const { SYSTEM_LEVELS } = namesDataModule;
const { systemName } = namesModule;
// The ship's systems as FTL's upgrade screen has them: a symbol each, its level as a stack of bars, the reactor beside them.
// The symbols are our own drawings (none of FTL's pictures), 24 units a side.
const SYMBOLS = {
    shields: "M6 12h3M11 3a9 9 0 0 1 0 18M11 8a4 4 0 0 1 0 8",
    engines: "M3 8h6v8H3zM9 9.5l5-3.5v12l-5-3.500M17.500 9v6M21 10.500v3",
    oxygen: "M9 6a6 6 0 1 0 0 12A6 6 0 0 0 9 6zM17 15.500q0-2 2-2t2 2q0 1-4 4h4",
    weapons: "M3 9h10v6H3zM13 10.500h8v3h-8M6 15v4",
    drones: "M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zM9 9L4 4M15 9l5-5M9 15l-5 5M15 15l5 5",
    medbay: "M9 4h6v5h5v6h-5v5H9v-5H4V9h5z",
    clonebay: "M7 3c0 7 10 7 10 13v5M17 3c0 7-10 7-10 13v5M8.500 6h7M8.500 18.500h7",
    teleporter: "M8 20V5M4 9l4-4 4 4M16 4v15M12 15l4 4 4-4",
    cloaking: "M12 4a8 8 0 0 1 5.700 2.300M20 12a8 8 0 0 1-2.300 5.700M12 20a8 8 0 0 1-5.700-2.300M4 12a8 8 0 0 1 2.300-5.700M8.500 12h7",
    artillery: "M3 17l10-8 3.500 4.500-10 7zM15 7l5-3.500M18 10.500l4-1M14 4.500l1-2.500",
    mind: "M12 3a7 7 0 0 0-7 7c0 3.500 3 4 3 7h8c0-3 3-3.500 3-7a7 7 0 0 0-7-7zM9 21h6M9.500 10h5",
    hacking: "M3 5h18v11H3zM8 20h8M7 8.500l2.500 2L7 12.500M12 12.500h4",
    pilot: "M12 4a8 8 0 1 0 0 16 8 8 0 0 0 0-16zM12 12V4M12 12l7 4M12 12l-7 4",
    sensors: "M2 12s4-6.500 10-6.500S22 12 22 12s-4 6.500-10 6.500S2 12 2 12zM12 9.500a2.500 2.500 0 1 0 0 5 2.500 2.500 0 0 0 0-5z",
    doors: "M5 3h14v18H5zM12 3v18M9 10v4M15 10v4",
    battery: "M3 8h15v8H3zM21 10.500v3M7 10.500v3M11 10.500v3",
    reactor: "M13 2L5 13.500h6L10 22l9-12h-6z",
};
// Short enough to stand under a narrow column.
const SHORT = { drones: "Drones", clonebay: "Clone bay", teleporter: "Teleporter", mind: "Mind ctrl.", pilot: "Piloting", battery: "Battery" };
// The order of FTL's upgrade screen: the systems, then the subsystems; the reactor stands by itself.
const MAIN = ["shields", "engines", "medbay", "clonebay", "oxygen", "teleporter", "cloaking", "artillery", "mind", "hacking", "weapons", "drones"];
const SUB = ["pilot", "sensors", "doors", "battery"];
const REACTOR = 25;
const symbol = (key) => html `<svg class="sym" viewBox="0 0 24 24" aria-hidden="true"><path d="${SYMBOLS[key] ?? "M5 5h14v14H5z"}"/></svg>`;
// One system's column: `start` levels green, those above it yellow, the rest up to its highest empty.
function column(key, level, start, note) {
    const most = Math.max(level, Object.hasOwn(SYSTEM_LEVELS, key) ? SYSTEM_LEVELS[key][1] : level), fresh = start === 0;
    const bars = Array.from({ length: Math.min(most, 12) }, (_, i) => html `<rect class="${i >= level ? "none" : start === null || i < start ? "start" : "up"}" x="9" y="${71 - i * 9}" width="26" height="7" rx="1"/>`);
    return html `<div class="sys${fresh ? " fresh" : ""}" title="${systemName(key)}: level ${level} of ${most}${note}"><svg class="bars" viewBox="0 0 44 80" aria-hidden="true">${bars}</svg>${symbol(key)}<b>${level}</b><span>${SHORT[key] ?? systemName(key)}</span></div>`;
}
function reactor(level, start, note) {
    const bars = Array.from({ length: Math.max(REACTOR, Math.min(level, 30)) }, (_, i) => html `<rect class="${i >= level ? "none" : start === null || i < start ? "start" : "up"}" x="${4 + Math.floor(i / 5) * 18}" y="${64 - (i % 5) * 15}" width="15" height="12" rx="1"/>`);
    return html `<div class="sys reactor" title="Reactor: ${level} of ${REACTOR} power${note}"><svg class="bars" viewBox="0 0 96 80" aria-hidden="true">${bars}</svg>${symbol("reactor")}<b>${level}</b><span>Reactor</span></div>`;
}
// The ship's systems at one moment. `start`: the levels it began with (null: not known), `notes`: a system's history, said in
// its tooltip.
function systemsView(levels, start, notes = {}) {
    const of = (key) => (start ? start[key] ?? 0 : null);
    // (A mod's system stands with the others.)
    const known = new Set([...MAIN, ...SUB, "reactor"]);
    const main = [...MAIN, ...Object.keys(levels).filter((k) => !known.has(k)).slice(0, 8)].filter((k) => levels[k] > 0), sub = SUB.filter((k) => levels[k] > 0);
    return html `<div class="systems">${main.map((k) => column(k, levels[k], of(k), notes[k] ?? ""))}${sub.length ? html `<i class="gap"></i>${sub.map((k) => column(k, levels[k], of(k), notes[k] ?? ""))}` : ""}${levels.reactor ? html `<i class="gap"></i>${reactor(levels.reactor, of("reactor"), notes.reactor ?? "")}` : ""}</div>`;
}
return { systemsView };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const paceModule = (() => {
const { varint, M, L, lastRun, lostAt } = runsumModule;
// Where a run's time went, and its player's hands on the keys, from the demo itself: its markers
// (INDX) and its input (INPT). Every demo has both, whatever version wrote it. The demo's page works it out in the visitor's
// browser (page-log.ts); a report has the input as the game picked it out of the demo (RewindReport.cpp, Acts).
const I = { key: 0, keyUp: 1, move: 2, left: 3, right: 5, middle: 7, wheel: 9, text: 10, blur: 13, hotkey: 20 };
const TIME_PARTS = ["fight", "pausedFight", "flying", "paused", "events", "stores", "away"];
const MAX_ACTS = 2_000_000, MINUTE = 3600;
const actsState = () => ({ x: 0, y: 0, way: 0, down: new Set(), seen: false });
function acts(d, state, out) {
    let [tick, at] = varint(d, 0), px = 0, py = 0;
    const signed = () => { let n; [n, at] = varint(d, at); return n % 2 ? -(n + 1) / 2 : n / 2; };
    const add = (act) => {
        if (out.length >= MAX_ACTS)
            throw new Error("too much input");
        if (state.way >= 1 && act.kind !== I.hotkey) {
            out.push({ tick: act.tick, kind: I.move, a: Math.round(state.way) });
            state.way = 0;
        }
        out.push(act);
    };
    while (at < d.length) {
        let delta, count;
        [delta, at] = varint(d, at);
        tick += delta;
        const kind = d[at++];
        [count, at] = varint(d, at);
        const a = [];
        for (let i = 0; i < count; i++)
            a.push(signed());
        if (kind === I.move) {
            px += a[0];
            py += a[1];
            if (state.seen)
                state.way += Math.hypot(px - state.x, py - state.y);
            state.x = px;
            state.y = py;
            state.seen = true;
        }
        else if (kind === I.key) {
            if (!state.down.has(a[0])) {
                state.down.add(a[0]);
                add({ tick, kind, a: a[0] });
            }
        }
        else if (kind === I.keyUp)
            state.down.delete(a[0]);
        else if (kind === I.text) {
            const typed = out[out.length - 1];
            if (typed?.kind === I.key && typed.tick === tick)
                typed.a = 0;
        } // (a letter of a name: only that one was typed)
        else if (kind === I.blur)
            state.down.clear();
        else if (kind === I.left || kind === I.right || kind === I.middle || kind === I.wheel)
            add({ tick, kind, a: 0 });
        else if (kind === I.hotkey && a.length === 3)
            add({ tick, kind, a: a[0], b: a[1], c: a[2] });
    }
}
// A report's: the same as the game wrote them (varints: the ticks since the one before, the kind, then a; a hotkey's a, b, c).
function packActs(all) {
    const out = [];
    const put = (n) => { while (n >= 128) {
        out.push((n % 128) | 128);
        n = Math.floor(n / 128);
    } out.push(n); };
    let last = 0;
    for (const act of all) {
        put(Math.max(0, act.tick - last));
        last = Math.max(last, act.tick);
        put(act.kind);
        put(act.a);
        if (act.kind === I.hotkey) {
            put(act.b);
            put(act.c);
        }
    }
    return Uint8Array.from(out);
}
function packedActs(d) {
    const out = [];
    let tick = 0, at = 0;
    const next = () => { let n; [n, at] = varint(d, at); return n; };
    while (at < d.length && out.length < MAX_ACTS) {
        tick += next();
        const kind = next(), a = next();
        out.push(kind === I.hotkey ? { tick, kind, a, b: next(), c: next() } : { tick, kind, a });
    }
    return out;
}
const KEYS = { 8: "Backspace", 9: "Tab", 13: "Enter", 27: "Escape", 32: "Space", 127: "Delete", 266: "Keypad .", 267: "Keypad /", 268: "Keypad *",
    269: "Keypad -", 270: "Keypad +", 271: "Keypad Enter", 273: "Up", 274: "Down", 275: "Right", 276: "Left", 277: "Insert", 278: "Home", 279: "End", 280: "Page Up", 281: "Page Down",
    303: "Right Shift", 304: "Shift", 305: "Right Ctrl", 306: "Ctrl", 307: "Right Alt", 308: "Alt" };
const keyName = (k) => (k === 0 ? "Typing" : "") || KEYS[k] || (k > 32 && k < 127 ? String.fromCharCode(k).toUpperCase() : k >= 256 && k <= 265 ? `Keypad ${k - 256}`
    : k >= 282 && k <= 296 ? `F${k - 281}` : `Key ${k}`);
// FTL's controls, in its own four lists' order (INPT's HK events name one by its list and its place there).
const upTo = (n, name) => Array.from({ length: n }, (_, i) => name(i + 1));
const SYSTEMS = ["shields", "engines", "oxygen", "medbay", "teleporter", "cloaking", "mind control", "hacking", "artillery", "weapons", "drones"];
const CONTROLS = [
    [...upTo(8, (i) => `crew ${i}`), "all crew", "crew to their stations", "save the stations", "lockdown", "pause", "jump", "upgrades", "equipment", "store", "crew", "options", "larger event text", "smaller event text"],
    ["open all doors", "close all doors", "cloak", "teleport", "teleport back", "hack", "mind control", "battery", ...upTo(3, (i) => `drone ${i}`), ...upTo(4, (i) => `weapon ${i}`), "autofire", "autofire while held", "a note"],
    [...SYSTEMS.map((s) => `power to ${s}`), ...SYSTEMS.map((s) => `power off ${s}`)],
    [...upTo(8, (i) => `power to system ${i}`), ...upTo(8, (i) => `power off system ${i}`)],
];
// When an event's box was open: from its marker to the choice taken (the log's), and a box that follows on a choice at once,
// which has no marker of its own, from that choice to its own. As markers of a kind the demo doesn't have.
const BOX = -1;
function boxes(marks, log) {
    const out = [], opens = marks.filter((m) => m.kind === M.event), breaks = marks.filter((m) => m.kind === M.session || m.kind === M.beacon || m.kind === M.sector);
    let k = 0, b = 0, opened = -1, broke = -1, before = -1;
    for (const e of log) {
        if (e.kind !== L.choice)
            continue;
        while (k < opens.length && opens[k].tick < e.tick)
            opened = opens[k++].tick;
        while (b < breaks.length && breaks[b].tick < e.tick)
            broke = breaks[b++].tick;
        const from = Math.max(opened, broke > opened ? broke : -1, before);
        if (from >= 0)
            out.push({ tick: from, kind: BOX, value: 1 }, { tick: e.tick, kind: BOX, value: 0 });
        before = e.tick;
    }
    return out;
}
const nothing = () => Object.fromEntries(TIME_PARTS.map((p) => [p, 0]));
const stretch = (n) => ({ n, went: nothing(), idle: 0, ticks: 0, acts: 0, fightTicks: 0, fightActs: 0 });
// The run gone through from its timer's start to its end, its state changed by each marker; the acts counted in it.
function paceOf(allMarks, allLog, meta, all) {
    if (!allMarks.length)
        return null;
    const { marks, log, timer } = lastRun(allMarks, allLog), int = (k) => (/^\d{1,12}$/.test(meta[k] ?? "") ? Number(meta[k]) : null);
    const end = int("timer_stop") ?? lostAt(marks) ?? int("ticks") ?? marks[marks.length - 1].tick;
    const run = stretch(0), sectors = [];
    // (The first sector from the timer's start on: its marker is a tick later.)
    const first = marks.find((m) => m.kind === M.sector);
    let here = null, at = timer, fight = false, store = false, event = false, pause = 0, idleFrom = -1;
    if (first)
        sectors.push((here = stretch(first.value)));
    const both = (f) => { f(run); if (here)
        f(here); };
    // (The player's own pauses first, as the run's numbers count them: META paused_fight and paused_calm.)
    const part = () => (store ? "stores" : pause === 1 ? (fight ? "pausedFight" : "paused") : event ? "events" : fight ? "fight" : "flying");
    const upto = (tick) => {
        const n = Math.min(tick, end) - at;
        if (n <= 0)
            return;
        const p = part();
        both((s) => { s.went[p] += n; s.ticks += n; if (fight)
            s.fightTicks += n; });
        at += n;
    };
    const idleTo = (tick) => { if (idleFrom >= 0)
        both((s) => { s.idle += Math.max(0, Math.min(tick, end) - Math.max(idleFrom, timer)); }); idleFrom = -1; };
    // The hands, as the walk comes past: which control a key has then; a number key while an event's box is open answers it.
    const keyOf = new Map(), used = new Map(), times = [];
    const hands = { keys: [], left: 0, right: 0, middle: 0, wheel: 0, way: 0, busiest: null };
    const did = (act) => {
        // (Only the controls there are: a demo made to be large can name any.)
        if (act.kind === I.hotkey) {
            if (CONTROLS[act.a]?.[act.b])
                keyOf.set(`${act.a},${act.b}`, act.c);
            return;
        }
        if (act.tick < timer || act.tick > end)
            return;
        if (act.kind === I.move) {
            hands.way += act.a;
            return;
        }
        both((s) => { s.acts++; if (fight)
            s.fightActs++; });
        times.push(act.tick);
        if (act.kind === I.left)
            hands.left++;
        else if (act.kind === I.right)
            hands.right++;
        else if (act.kind === I.middle)
            hands.middle++;
        else if (act.kind === I.wheel)
            hands.wheel++;
        else {
            const answers = event && act.a >= 49 && act.a <= 57;
            const of = answers ? ["an event's choice"] : [...keyOf].filter(([, k]) => k === act.a && k > 0).map(([w]) => { const [l, i] = w.split(",").map(Number); return CONTROLS[l]?.[i]; }).filter(Boolean);
            const control = of.length ? of.join(", ") : null, id = `${act.a} ${control ?? ""}`, was = used.get(id);
            if (was)
                was.n++;
            else
                used.set(id, { key: act.a, name: keyName(act.a), control, n: 1 });
        }
    };
    let next = 0;
    const actsTo = (tick) => { while (all && next < all.length && all[next].tick <= tick)
        did(all[next++]); };
    for (const m of [...marks, ...boxes(marks, log)].sort((a, b) => a.tick - b.tick)) {
        // (An act of tick n reached the game before it; a marker of tick n was seen after n ticks.)
        actsTo(m.tick - 1);
        upto(m.tick);
        if (m.kind === M.sector && m.value !== here?.n && sectors.length < 100) {
            idleTo(m.tick);
            sectors.push((here = stretch(m.value)));
        }
        else if (m.kind === M.fight)
            fight = m.value !== 0;
        else if (m.kind === M.store)
            store = m.value !== 0;
        else if (m.kind === BOX)
            event = m.value !== 0;
        else if (m.kind === M.pause)
            pause = m.value;
        else if (m.kind === M.session) {
            pause = 0;
            store = event = false;
        }
        else if (m.kind === M.away)
            both((s) => { s.went.away += Math.max(0, m.value); });
        else if (m.kind === M.idle) {
            if (m.value > 0)
                idleFrom = m.tick - m.value;
            else
                idleTo(m.tick);
        }
    }
    actsTo(end);
    upto(end);
    idleTo(end);
    if (run.ticks <= 0)
        return null;
    // The busiest minute: the most acts within any 60 seconds.
    for (let from = 0, to = 0; to < times.length; to++) {
        while (times[to] - times[from] >= MINUTE)
            from++;
        if (!hands.busiest || to - from + 1 > hands.busiest.n)
            hands.busiest = { tick: times[from], n: to - from + 1 };
    }
    hands.keys = [...used.values()].sort((a, b) => b.n - a.n);
    return { run, sectors, hands: all ? hands : null };
}
return { TIME_PARTS, packedActs, paceOf };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const battlesModule = (() => {
const { M, L, countTo, lastRun } = runsumModule;
const { itemName, systemName, speciesName, enemyName } = namesModule;
// The shots of a run's fights and how likely they were to hit, the damage by weapon, and the close calls,
// from the demo's log: the two kinds of line that Rewind writes since 0.73 (RewindFights.cpp has what they hold and how
// they are counted). A demo of before has neither.
const none = (target, side, name = "") => ({ target, side, name, shots: 0, missed: 0, shield: 0, hit: 0, rolled: 0, evaded: 0, chance: 0, spread: 0, hull: 0, systems: 0 });
const NUMBERS = ["shots", "missed", "shield", "hit", "rolled", "evaded", "chance", "spread", "hull", "systems"];
const add = (to, w) => { for (const k of NUMBERS)
    to[k] += w[k]; };
function read(text) {
    const out = [];
    for (const line of text.split("\n").slice(0, 200)) {
        const x = /^([01]) ([0-3]) (\S{1,60})((?: \d{1,8}){10})$/.exec(line);
        if (!x)
            continue;
        const w = none(Number(x[1]), Number(x[2]), x[3]), n = x[4].trim().split(" ").map(Number);
        NUMBERS.forEach((k, i) => { w[k] = n[i]; });
        out.push(w);
    }
    return out;
}
const NAMES = { ASTEROID: "Asteroids", BATTERY: "Anti-ship battery", SHARDS: "Crystal shards", SURGE: "Power surge" };
const shotsTitle = (w) => (w.side === 3 ? "Fires, boarders, other" : NAMES[w.name] ?? itemName(w.name));
// How many would hit on average, from the evasion that each shot met, and how many did (a shot the shields stop has hit).
const expected = (w) => w.chance / 100;
const hits = (w) => w.rolled - w.evaded;
// Whether the real rate is less than 1 % from the expected one: nobody's luck, however sure the shots were.
const asExpected = (w) => Math.abs(100 * hits(w) - w.chance) < w.rolled;
// How lucky the one who shot was: of 100 tries with the same shots, how many hit less often (just as often: half). 50 is
// average, and what a rate close to the expected one gives; null: nothing was left to chance. (As RewindFights.cpp's Luck: the misses as those of so many equal throws that
// have as many misses on average and the same spread, added up from the likeliest number outwards; many shots: a normal
// distribution.)
function luck(w) {
    const misses = w.rolled - w.chance / 100, v = w.spread / 10000;
    if (v <= 0 || misses <= v)
        return null;
    if (asExpected(w))
        return 50;
    const whole = (x) => Math.max(1, Math.min(99, Math.round(x)));
    if (v >= 100)
        return whole(50 * erfc((w.evaded - misses) / Math.sqrt(2 * v)));
    const p = 1 - v / misses, n = misses / p, step = p / (1 - p), middle = Math.floor(misses);
    let all = 0, worse = 0;
    const add = (k, x) => { all += x; worse += k > w.evaded ? x : k === w.evaded ? x / 2 : 0; };
    for (let k = middle, x = 1; x > 1e-15; k++) {
        add(k, x);
        if (n - k <= 0)
            break;
        x *= ((n - k) / (k + 1)) * step;
    }
    for (let k = middle, x = 1; k > 0; k--) {
        x *= k / ((n - k + 1) * step);
        if (x <= 1e-15)
            break;
        add(k - 1, x);
    }
    return whole((100 * worse) / all);
}
const luckWord = (of) => (of <= 5 ? "very unlucky" : of <= 25 ? "unlucky" : of < 75 ? "average" : of < 95 ? "lucky" : "very lucky");
// (Abramowitz and Stegun 7.1.26: right to seven digits.)
function erfc(x) {
    const z = Math.abs(x), t = 1 / (1 + 0.3275911 * z);
    const tail = t * (0.254829592 + t * (-0.284496736 + t * (1.421413741 + t * (-1.453152027 + t * 1.061405429)))) * Math.exp(-z * z);
    return x >= 0 ? tail : 2 - tail;
}
// A close call in words, as the game says it (Fights::Words).
function words(kind, text) {
    const w = text.split(" "), air = (at) => (w[at] === "air" ? ", out of air" : "");
    if (w.slice(0, kind === 4 ? 2 : 1).some((n) => !/^\d{1,6}$/.test(n)))
        return null;
    if (kind === 1)
        return `Hull down to ${w[0]} of ${w[1]}`;
    if (kind === 2)
        return `Crew down to ${w[0]} of ${w[1]}, ${w[2]}% of their health left${air(3)}`;
    if (kind === 3)
        return `${w.slice(4).join(" ").trim() || speciesName(w[3] ?? "")} down to ${w[0]} of ${w[1]} health${air(2)}`;
    if (kind === 4)
        return `${w[0]} of ${w[1]} systems damaged at once: ${(w[2] ?? "").split(",").filter(Boolean).map((s) => systemName(s)).join(", ")}`;
    if (kind === 5)
        return `Enemy beaten ${(Number(w[0]) / 10).toFixed(1)} s before it jumped away`;
    return null;
}
// (Weapons, fights, close calls: far more than a run can have. A demo made to be large stops here.)
const MAX_ROWS = 500;
function battlesOf(allMarks, allLog) {
    const { marks, log } = lastRun(allMarks, allLog);
    if (!log.some((e) => e.kind === L.shots || e.kind === L.moment))
        return null;
    const starts = marks.filter((m) => m.kind === M.sector), began = starts.map((m) => m.tick);
    const sectorAt = (tick) => (starts[countTo(began, tick) - 1] ?? starts[0])?.value ?? 1;
    const all = { ours: none(1, 0), theirs: none(0, 1), weapons: [], incoming: [], fights: [], moments: [] };
    let enemy = null, long = 0, over = -1;
    for (const e of log) {
        const text = e.text ?? "", cut = text.indexOf("\n");
        if (e.kind === L.fought) {
            enemy = text.slice(0, cut < 0 ? undefined : cut) || null;
            long = Number(/ (\d{1,9})$/.exec(text)?.[1] ?? 0);
            over = e.tick;
        }
        else if (e.kind === L.shots) {
            const fight = e.value === 1 && enemy && over === e.tick
                ? { from: Math.max(0, e.tick - long), sector: sectorAt(e.tick - 1), enemy: enemyName(enemy), ours: none(1, 0), theirs: none(0, 1) } : null;
            for (const w of read(text)) {
                const list = w.target ? all.weapons : all.incoming, known = list.find((o) => o.side === w.side && o.name === w.name);
                if (known)
                    add(known, w);
                else if (list.length < MAX_ROWS)
                    list.push({ ...w });
                if (w.side !== 1 - w.target)
                    continue;
                add(w.target ? all.ours : all.theirs, w);
                if (fight)
                    add(w.target ? fight.ours : fight.theirs, w);
            }
            if (fight && fight.ours.shots + fight.theirs.shots && all.fights.length < MAX_ROWS)
                all.fights.push(fight);
        }
        else if (e.kind === L.moment) {
            const tick = Math.max(0, e.tick - (cut < 0 ? 0 : Number(/^\d{1,9}$/.exec(text.slice(0, cut))?.[0] ?? 0))), what = words(e.value, text.slice(cut + 1));
            if (what && all.moments.length < MAX_ROWS)
                all.moments.push({ tick, sector: sectorAt(tick), kind: e.value, what, enemy: enemy && over === e.tick ? enemyName(enemy) : null });
        }
    }
    const order = (a, b) => Number(a.side === 3) - Number(b.side === 3) || b.hull - a.hull || b.shots - a.shots;
    all.weapons.sort(order);
    all.incoming.sort(order);
    return all;
}
return { shotsTitle, expected, hits, asExpected, luck, luckWord, battlesOf };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const yardlayersModule = (() => {
// The game's yardsticks as layers of a page: any of them can be shown together, and a click shows or hides one
// without loading the page again (public/compare.js; without scripts the switch's links load the page as it then is).
//
// What a yardstick draws carries the classes of yardLayer(key), and the page's <main> those of yardClasses(shown):
// the style sheet hides the layers that aren't shown. A chart's scale depends on the highest yardstick in it, so a
// chart is drawn once for each scale it can have (yardScaled) and the page shows the one that fits.
//
// Their order matters for that: YARD_KEYS has them from the lowest to the highest. In every sector the shortest
// route takes no more than the best route, and that no more than the ceiling. (The run's own map is the last: it can
// hold less than such maps do on average, so a chart with its line keeps the scale of all four.)
//
// (Apart from yardsticks.ts, which has the measured numbers: what draws a run needs the layers alone, and gets the
// numbers from its page.)
const YARD_KEYS = ["short", "route", "ceiling", "map"];
// The classes of what one yardstick draws.
const yardLayer = (key) => `yl yl-${key}`;
// A yardstick's colour, as a line (a chart's mark, a legend's key).
const yardLine = (key) => `ly-${key}`;
// The classes of the page's <main>: yon-<key> for each yardstick shown, and ytop-<key> for the highest of them
// (ytop-none: none is shown).
function yardClasses(on) {
    const shown = YARD_KEYS.filter((k) => on.includes(k));
    return [`ytop-${shown[shown.length - 1] ?? "none"}`, ...shown.map((k) => `yon-${k}`)].join(" ");
}
// A chart once for each scale: with no yardstick, and with each as the highest one shown (that one and the lower
// ones in it, as layers). `yards`: from the lowest to the highest.
function yardScaled(yards, draw) {
    return [{ cls: "yt yt-none", chart: draw([]) }, ...yards.map((y, i) => ({ cls: `yt yt-${y.key}`, chart: draw(yards.slice(0, i + 1)) }))];
}
return { YARD_KEYS, yardLayer, yardLine, yardClasses, yardScaled };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const runModule = (() => {
const { html, guarded, num, percent, ticks, clock, switched, fold, fileSize, MAX_PANES } = markupModule;
const { bars, lines, stacked, rows, parts, legend, short, shortTime } = chartsModule;
const { SPENT_KINDS, MILESTONES, milestonesOf, levelsAfter, payout, itemBare } = runsumModule;
const { itemName, speciesName, enemyName, sectorTitle, sectorKind, sectorKey } = namesModule;
const { rewardsUrl, METHOD_URL } = rewardsModule;
const { DIFFICULTIES } = shipsModule;
const { systemsView } = symbolsModule;
const { itemLines, logTable, momentLink, totals, GROUPS } = runlogModule;
const { TIME_PARTS } = paceModule;
const { asExpected, expected, hits, luck, luckWord, shotsTitle } = battlesModule;
const { compares, MIN_LIKE } = compareModule;
const { yardLayer, yardLine, yardScaled } = yardlayersModule;
// A run as its demo page and its report (the HTML file the game writes) show it: one drawing for both. Everything comes
// from the run's summary (runsum.ts), its log where that is at hand (runlog.ts) and the means it is compared with
// (compare.ts). Nothing here needs the server.
// What scrap is spent on: its name, and its colour wherever it is drawn (k0..k7, checked to be told apart).
const SPENT_LABEL = { upgrades: "System upgrades", reactor: "Reactor", systems: "New systems", equipment: "Weapons, drones, augments",
    crew: "Crew", supplies: "Fuel, missiles, drone parts", repair: "Repairs", events: "Events" };
const SPENT_CLS = { upgrades: "k0", reactor: "k1", systems: "k2", equipment: "k3", crew: "k4", supplies: "k5", repair: "k6", events: "k7" };
const HOW = { hull: "Ship destroyed", crew: "Crew lost", base: "The flagship reached the base", unknown: "Not known" };
// A moment of the run (counted from its timer's start, as a sector's), linked to the demo there.
const watchAt = (r, at) => {
    const from = /^\d{1,9}$/.test(r.meta.timer_start ?? "") ? Number(r.meta.timer_start) : null;
    return momentLink(clock(at), r.pub, from === null || typeof at !== "number" ? null : from + at);
};
const whole = (x) => num(x);
const sum = (xs) => xs.reduce((a, x) => a + (x ?? 0), 0);
const spentIn = (x) => sum(Object.values(x.spent ?? {}));
const panel = (title, body, o = {}) => html `<div class="panel${o.cls ? ` ${o.cls}` : ""}"${o.id ? html ` id="${o.id}"` : ""}><h2 class="tab">${title}</h2>${body}</div>`;
// A box's own switch: the whole run, then each sector.
function perSector(id, s, run, of, o = {}) {
    return switched(id, [[o.runLabel ?? "Run", run], ...s.sectors.slice(0, MAX_PANES - 1).map((x) => [String(x.n), guarded(() => of(x)), sectorTitle(x.n, x.type)])]);
}
// ---------------------------------------------------------------------------------------------------------------
// The numbers
// Where a box compares the run with other runs it says with which, and a mark leads to the notes at the page's end
// (comparedPanel): whose numbers they are, and where they come from.
// (The footnotes' numbers are fixed, 1 the mean rewards and 2 whose numbers: a page's boxes compare each on their own.)
const noteMark = () => html `<a class="fn" href="#compared" title="Whose numbers these are, and where they come from">[2]</a>`;
const runsOf = (n) => `${num(n)} ${n === 1 ? "run" : "runs"}`;
const versus = (c, what) => html `<p class="muted small versus">Compared with <b>${c.source?.name || "other runs"}</b>${noteMark()}: ${what}</p>`;
// How far a number is from a mean, as a table's cell: +12 or −12, green where that is better and red where it is worse.
// A difference's tooltip, in plain words: the two numbers it is between.
const diffTip = (own, what, ref, good) => `This run: ${own}. ${what}: ${ref}. This is the difference.${good ? " Green is better. Red is worse." : ""}`;
function away(value, mean, o) {
    if (mean === null)
        return html `<td class="num muted">–</td>`;
    const d = value - mean, shown = o.time ? clock(Math.abs(d)) : num(Math.abs(d), o.digits ?? 0), flat = shown === (o.time ? clock(0) : num(0, o.digits ?? 0));
    return html `<td class="num${flat || !o.good ? "" : d > 0 === o.good > 0 ? " plus" : " minus"}"${o.tip ? html ` title="${o.tip}"` : ""}>${flat ? "" : d > 0 ? "+" : "−"}${shown}</td>`;
}
const meansOf = (like) => (k) => like?.values[k] ?? null;
const sayMean = (x, mean) => (x.time ? clock(mean) : num(mean, x.digits ?? (Math.abs(mean) < 10 ? 1 : 0)));
function card(x, part, m, whose = "") {
    const say = (v) => (x.time ? clock(v ?? null) : num(v, x.digits ?? 0));
    const mean = x.mean && !(x.part && part) ? x.mean(m) : null;
    const diff = x.value !== null && x.value !== undefined && mean !== null ? x.value - mean : null;
    const far = diff !== null && Math.abs(diff) >= Math.max(x.digits ? 0.05 : 0.5, Math.abs(mean) * 0.05);
    return html `<div title="${x.what}"><b>${say(x.value)}</b>${x.label}${x.part && part ? html ` <span class="tag" title="This demo begins at a save: counted from there on">this part</span>` : ""}${x.sub ? html `<span class="sub">${x.sub}</span>` : ""}${mean !== null
        ? html `<span class="compare"${whose ? html ` title="The mean of ${whose}. ${!far ? "This run is about the same." : diff > 0 ? "This run is higher." : "This run is lower."}"` : ""}>mean ${sayMean(x, mean)}${far ? html ` <span class="${x.good === undefined ? "" : diff > 0 === (x.good > 0) ? "up" : "down"}">${diff > 0 ? "▲" : "▼"}</span>` : ""}</span>` : ""}</div>`;
}
const group = (title, cls, cards, part, m, whose = "") => {
    const shown = cards.filter((c) => c !== null && c.value !== null && c.value !== undefined);
    return shown.length ? html `<section class="cardgroup ${cls}"><h3>${title}</h3><div class="cards">${shown.map((c) => card(c, part, m, whose))}</div></section>` : html ``;
};
// The numbers that have a mean, as a table: this run's beside the same ship's and every ship's, and how far it is from each.
function numbersTable(r, all) {
    const c = r.cmp, part = !!r.s.part;
    const sets = [c?.likeShip, c?.likeAll].filter((x) => !!x);
    const rows = all.filter((x) => !!x && !!x.mean && x.value !== null && x.value !== undefined && !(x.part && part))
        .map((x) => ({ x, means: sets.map((l) => x.mean(meansOf(l))) })).filter((y) => y.means.some((v) => v !== null));
    if (!rows.length)
        return html ``;
    return html `<h3>Against the means</h3><div class="scroll"><table class="list versus"><thead><tr><th></th><th class="num">This run</th>${sets.map((l) => html `<th class="num" title="The mean of ${runsOf(l.n)}: ${l.who}.">${l.who.replace(/ on \w+$/, "")} <span class="runs">${num(l.n)}</span></th><th class="num" title="This run minus that mean. Green is better. Red is worse.">±</th>`)}</tr></thead><tbody>
    ${rows.map(({ x, means }) => html `<tr title="${x.what}"><td>${x.label}</td><td class="num"><b>${x.time ? clock(x.value) : num(x.value, x.digits ?? 0)}</b></td>${means.map((mean, j) => html `<td class="num muted"${mean === null ? "" : html ` title="The mean of ${runsOf(sets[j].n)}: ${sets[j].who}."`}>${mean === null ? "–" : sayMean(x, mean)}</td>${away(x.value, mean, { time: x.time, digits: x.digits ?? (mean !== null && Math.abs(mean) < 10 ? 1 : 0), good: x.good,
        tip: mean === null ? undefined : diffTip(x.time ? clock(x.value) : num(x.value, x.digits ?? 0), "The mean", sayMean(x, mean), x.good) })}`)}</tr>`)}
  </tbody></table></div>`;
}
function numbers(r) {
    const { s, cmp } = r, e = s.end, part = !!s.part, m = meansOf(cmp?.like);
    const per = (a, b) => (a !== null && a !== undefined && b ? a / b : null);
    const lows = s.sectors.filter((x) => x.low !== undefined), low = lows.length ? lows.reduce((a, b) => (b.low < a.low ? b : a)) : null;
    // (Before 0.72 the log has those dismissed among the dead: the number is of all of them, and says so.)
    const told = s.crew_dismissed !== undefined;
    const how = s.crew_how ?? { died: 0, taken: 0 };
    const lostHow = !told ? (s.crew_lost > 0 ? "dismissed crew included" : "") : [how.died ? `${how.died} died` : "", how.taken ? `${how.taken} taken by events` : ""].filter(Boolean).join(", ");
    // (The whole run's counters come from FTL; what Rewind counts begins with the demo.)
    const collected = e?.scrap_collected ?? null, jumps = s.beacons || null, fights = s.fights || null;
    // The run's scrap in medium rewards: each sector's scrap divided by what a medium reward pays in a sector of that
    // number, added up. The only scrap number of a run in which every sector counts alike: deeper sectors pay more.
    const unit = unitOf(r), paid = s.sectors.filter((x) => typeof x.scrap === "number" && unit(x.n)), rewards = paid.length ? sum(paid.map((x) => x.scrap / unit(x.n))) : null;
    const one = (k) => (v) => v(k), ratio = (a, b) => (v) => per(v(a), v(b));
    const groups = [
        ["Fights", "g-run", [
                { label: "ships defeated", what: "Enemy ships beaten. Destroyed, or their whole crew killed. The flagship counts. FTL's own count.", value: e?.ships_defeated, mean: one("ships_defeated"), good: 1,
                    sub: s.hull ? `${s.hull.killsHull} destroyed, ${s.hull.killsCrew} by their crew` : undefined },
                { label: "fights", what: "Hostile ships met. Ships that fled or were left count too.", value: s.fights, mean: one("fights"), part: true },
                { label: "hull lost", what: "Hull points lost over the whole run.", value: s.hull?.damage, mean: one("hull_damage"), good: -1, part: true },
                { label: "hull lost per fight", what: "Hull points lost divided by the fights.", value: per(s.hull?.damage, fights), mean: ratio("hull_damage", "fights"), digits: 1, good: -1, part: true },
                low ? { label: "lowest hull", what: "The fewest hull points the ship had at any time in the run.", value: low.low, mean: one("hull_low"), good: 1, sub: `in sector ${low.n}`, part: true } : null,
                { label: "hull repaired", what: "Hull points won back. At stores, by events and by repair drones.", value: s.hull?.repaired, mean: one("hull_repaired"), part: true },
            ]],
        ["The way", "g-time", [
                e?.beacons_explored !== null && e?.beacons_explored !== undefined
                    ? { label: "beacons explored", what: "Beacons visited. The first one counts. FTL's own count.", value: e.beacons_explored, mean: one("beacons_explored") }
                    : { label: "jumps", what: "Beacons reached after the first one.", value: s.beacons, mean: one("beacons"), part: true },
                { label: "stores visited", what: "Beacons whose store was opened.", value: s.stores, mean: one("stores"), part: true },
                { label: "events", what: "Event boxes that opened.", value: s.events, mean: one("events"), part: true },
                s.dives ? { label: "dives", what: "Jumps into beacons the rebel fleet held.", value: s.dives.dives, mean: one("dives"), part: true,
                    sub: s.dives.dives ? `${s.dives.won} won, ${s.dives.fled} fled, ${s.dives.lost} lost${s.dives.streak > 1 ? `; ${s.dives.streak} in a row` : ""}` : undefined } : null,
                { label: "time per jump", what: "The run's time divided by its jumps. A jump is a beacon reached after the first one.", value: part ? null : per(r.play, jumps), mean: ratio("play_ticks", "beacons"), time: true },
                s.paused ? { label: "paused in fights", what: "Time the game was paused during fights.", value: s.paused.fight, mean: one("paused_fight"), time: true, part: true } : null,
                s.paused ? { label: "paused outside", what: "Time the game was paused outside fights.", value: s.paused.calm, mean: one("paused_calm"), time: true, part: true } : null,
            ]],
        ["Scrap", "g-score", [
                { label: "scrap collected", what: "Scrap from fights and events. Sales don't count. FTL's own count.", value: collected, mean: one("scrap_collected"), good: 1 },
                s.spent_all !== undefined
                    ? { label: "scrap spent", what: "All scrap spent. In stores, on upgrades, reactor power and repairs, and in events.", value: s.spent_all, mean: one("scrap_out"), part: true, sub: `${num(s.scrap_spent)} of it in stores` }
                    : { label: "spent in stores", what: "Scrap paid in stores. This demo doesn't say what upgrades and repairs cost.", value: s.scrap_spent, mean: one("scrap_spent"), part: true },
                { label: "scrap from sales", what: "Scrap from selling weapons, drones, augments and the like in stores.", value: s.scrap_sold, mean: one("scrap_sold"), part: true },
                part ? null : { label: "scrap per jump", what: "Scrap collected divided by the jumps. A jump is a beacon reached after the first one.", value: per(collected, jumps), mean: ratio("scrap_collected", "beacons"), digits: 1, good: 1 },
                part ? null : { label: "scrap per fight", what: "Scrap collected divided by the fights.", value: per(collected, fights), mean: ratio("scrap_collected", "fights"), digits: 1, good: 1 },
            ]],
        [html `In rewards${rewardsMark(cmp)}`, "g-score", [
                { label: "scrap in rewards", what: "Scrap collected, counted in medium rewards. Each sector's scrap is divided by what a medium reward pays there. Deeper sectors pay more, so this counts every sector alike.", value: rewards, mean: one("scrap_rewards"), digits: 1, good: 1, part: true,
                    sub: paid.length ? `in ${paid.length === 1 ? "1 sector" : `${paid.length} sectors`}, each at its own reward` : undefined },
                part ? null : { label: "rewards per jump", what: "Scrap in rewards divided by the jumps. A jump is a beacon reached after the first one.", value: per(rewards, jumps), mean: ratio("scrap_rewards", "beacons"), digits: 2, good: 1 },
                part ? null : { label: "rewards per fight", what: "Scrap in rewards divided by the fights.", value: per(rewards, fights), mean: ratio("scrap_rewards", "fights"), digits: 2, good: 1 },
            ]],
        ["Crew", "g-cycle", [
                { label: "crew gained", what: "Crew bought or found. The starting crew doesn't count.", value: s.crew_gained, mean: one("crew_gained"), digits: 0, part: true },
                { label: "crew lost", what: told ? "Crew dead and not cloned, or taken by an event. Dismissed crew doesn't count."
                        : "Crew dead and not cloned, dismissed, or taken by an event. Demos from before FTL: Rewind 0.72 don't tell dismissed crew from dead crew.",
                    value: s.crew_lost, mean: one("crew_lost"), good: -1, part: true, sub: lostHow || undefined },
                told ? { label: "crew dismissed", what: "Crew the player sent away. They don't count as lost.", value: s.crew_dismissed, mean: one("crew_dismissed"), part: true } : null,
            ]],
    ];
    // (The table has the score too, and the run's time: the page's first table says them, without a mean.)
    const also = [{ label: "score", what: "FTL's score for the run.", value: part ? null : r.score, mean: one("score"), good: 1 },
        { label: "play time", what: "The run's time, from its first moment to its end.", value: part ? null : r.play, mean: one("play_ticks"), time: true }];
    const whose = cmp?.like ? `${runsOf(cmp.like.n)}: ${cmp.like.who}${cmp.source?.name ? ` (${cmp.source.name})` : ""}` : "";
    return html `<div class="cardgroups">${groups.map(([title, cls, cards]) => group(title, cls, cards, part, m, whose))}</div>${numbersTable(r, [...also, ...groups.flatMap((g) => g[2])])}`;
}
// Whom the means are of, in a line below them.
function comparedWith(r) {
    const c = r.cmp;
    if (!c)
        return html ``;
    const ended = r.result === "victory" ? "wins" : "losses", name = html `<b>${c.source?.name || "the numbers"}</b>${noteMark()}`;
    const also = Object.keys(c.kinds).length || c.rewards ? " Sector by sector, In rewards has each sector's scrap in medium rewards." : "";
    // (FTL's rewards alone are no runs: nothing here has a mean.)
    if (!c.runs)
        return html `<p class="muted small versus">Compared with ${name}: FTL's scrap rewards, not runs, so no number here has a mean.${also}</p>`;
    if (!c.like)
        return html `<p class="muted small versus">No comparison: ${name} have fewer than ${MIN_LIKE} ${ended} on ${c.level}.${also}</p>`;
    const sets = [c.likeShip, c.likeAll].filter((l) => !!l).map((l) => `${l.who} (${runsOf(l.n)})`);
    return versus(c, `the means of ${sets.join(" and of ")}${c.few !== null ? `; ${c.ship} has ${c.few ? `only ${c.few}` : "none"} there` : ""}. Under a number: the mean of ${c.like.who}.`);
}
// ---------------------------------------------------------------------------------------------------------------
// Sector by sector
const labelsOf = (sectors) => sectors.map((x) => ({ top: String(x.n), sub: sectorTitle(x.n, x.type), cls: `c-${sectorKind(x.type)}` }));
const CHART = { w: 1100, h: 250 };
// One of a sector's numbers as a table: this run's beside each mean, and how far it is from it. What the chart over it
// draws, to read off. One table for all the tab compares with: the game's yardsticks are further columns of it
// (yardCols), with a sum over the sectors they have.
function besideTable(sectors, own, means, o) {
    const yc = o.yards ?? null;
    if (!means.length && !yc)
        return html ``;
    const say = (v, mean = false) => (v === null ? "–" : o.time ? clock(v) : num(v, o.digits ?? (mean && Math.abs(v) < 10 ? 1 : 0)));
    const whole = yc && yc.whole.length > 1 ? yc.whole : null, ownSum = whole ? sum(whole.map((i) => own[i])) : 0;
    const what = o.what ? html ` title="${o.what}"` : "";
    const table = html `<div class="scroll"><table class="list versus${yc ? " yards" : ""}"><thead><tr><th>Sector</th><th class="num"${what}>This run</th>${means.map((m) => html `<th class="num" title="The mean of the same sector number. Any kind of sector.">${m.name}</th><th class="num" title="This run minus that mean.">±</th>`)}${yc?.head ?? ""}</tr></thead><tbody>
    ${sectors.map((x, i) => html `<tr><td><i class="dot c-${sectorKind(x.type)}"></i><b>${x.n}</b> ${sectorTitle(x.n, x.type)}</td><td class="num"${what}><b>${say(own[i])}</b></td>${means.map((m) => html `<td class="num muted"${m.runs[i] ? html ` title="The mean of ${runsOf(m.runs[i])} that got past sector ${x.n}. Any kind of sector."` : ""}>${say(m.values[i], true)}</td>${own[i] === null ? html `<td class="num muted">–</td>` : away(own[i], m.values[i], { time: o.time, good: o.good, digits: o.digits, tip: diffTip(say(own[i]), "The mean", say(m.values[i], true), o.good) })}`)}${yc?.cells(i) ?? ""}</tr>`)}
    ${whole ? html `<tr class="sum yany" title="${sumTip("the yardsticks", sectors, whole, yc.left)}"><td>${sectorsSaid(whole.map((i) => sectors[i].n), true)}</td><td class="num" title="This run. These sectors added up.">${say(ownSum)}</td>${means.map((m) => {
        const vs = whole.map((i) => m.values[i]);
        return vs.every((v) => v !== null) ? html `<td class="num muted" title="The means of these sectors, added up.">${say(sum(vs))}</td>${away(ownSum, sum(vs), { good: o.good, digits: o.digits, tip: diffTip(say(ownSum), "The means added up", say(sum(vs)), o.good) })}` : html `<td></td><td></td>`;
    })}${yc.sums}</tr>` : ""}
  </tbody></table></div>`;
    // (With nothing but yardsticks to stand beside: there only while one is shown.)
    return html `${o.title && means.length ? html `<h3>${o.title}</h3>` : ""}${o.under ?? ""}${means.length ? table : html `<div class="yany">${table}</div>`}`;
}
// The sector a run ended in without a win: not a whole one, so it is compared with nothing and is in no sum.
const endedIn = (r) => (r.result !== "victory" && r.s.sectors.length ? r.s.sectors[r.s.sectors.length - 1].n : null);
// A sum row's tooltip: what the row is compared with, and each sector that isn't in it with the reason.
const sumTip = (what, xs, set, why) => {
    const out = xs.map((_, i) => i).filter((i) => !set.includes(i)).map((i) => `sector ${xs[i].n} (${why(i)})`);
    return `Compared with ${what}: these sectors added up.${out.length ? ` Left out: ${out.join(", ")}.` : ""}`;
};
const ENDED_THERE = "the run ended there, so it isn't a whole sector";
// A medium scrap reward in a sector of that number, on average: the numbers' where they have FTL's rewards, else FTL's own.
const unitOf = (r) => (n) => (r.cmp ? r.cmp.units[n - 1] ?? null : payout(r.difficulty, n));
// The mark that leads to the page's second footnote (rewardsPanel): what the mean rewards are, and where they come from.
// The only place that names their source: once, at the page's end.
// (Its number: the second where the page has the first, the numbers the run is compared with.)
const rewardsNo = (_compared) => 1;
const rewardsMark = (compared) => html `<a class="fn" href="#mean-rewards" title="What the mean rewards are, and where they come from">[${rewardsNo(compared)}]</a>`;
// Each sector's scrap in medium rewards as a table: what the reward pays there, the sectors of the same kind in the
// numbers, and the game's yardsticks (yardCols). One table for all of it: how "in rewards" is made (scrap, divided by
// the medium reward) and everything it is compared with. (The sector a run ended in without a win isn't a whole one:
// the numbers leave such sectors out, and it isn't compared.)
// Below the run's sum, a sum for each set of sectors that something is compared over: the same kinds' over the
// sectors that have one, the yardsticks' over the whole sectors that were measured. In the run's own row where that
// is every sector.
function rewardTable(r, pay, kinds, yc = null) {
    const xs = r.s.sectors, own = r.cmp?.rewards ?? null, unit = unitOf(r), any = kinds.some(Boolean);
    const level = DIFFICULTIES[r.difficulty] ?? "this difficulty", who = r.cmp?.source?.name || "the numbers";
    const range = (x) => (!x ? "–" : x[0] === x[1] ? num(x[0]) : `${num(x[0])}–${num(x[1])}`);
    const lostIn = endedIn(r), all = xs.map((_, i) => i);
    const compared = all.filter((i) => kinds[i] && pay[i] !== null && xs[i].n !== lostIn), measured = yc?.whole ?? [];
    const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
    const blank = own ? html `<td></td><td></td><td></td>` : html `<td></td>`;
    const kindSums = (set) => {
        if (!any)
            return "";
        if (!same(set, compared) || compared.length < 2)
            return html `<td></td><td></td>`;
        const mine = sum(compared.map((i) => pay[i])), theirs = sum(compared.map((i) => kinds[i].pay));
        return html `<td class="num muted" title="The same kinds' medians of these sectors, added up.">${num(theirs, 1)}</td>${away(mine, theirs, { digits: 1, good: 1, tip: diffTip(`${num(mine, 1)} rewards`, "The same kinds' medians added up", num(theirs, 1), 1) })}`;
    };
    const yardSums = (set) => (!yc ? "" : same(set, measured) && measured.length > 1 ? yc.sums : yc.blank);
    // (Why a sector isn't in a sum: by what that sum is compared with.)
    const tip = (set) => {
        const k = same(set, compared), y = !!yc && same(set, measured);
        return sumTip([k ? "the same kinds of sector" : "", y ? "the yardsticks" : ""].filter(Boolean).join(" and "), xs, set, (i) => (xs[i].n === lostIn ? ENDED_THERE : [k && pay[i] === null ? "no scrap counted" : k && !kinds[i] ? `fewer than ${MIN_LIKE} sectors of its kind to compare with` : "", y ? yc.left(i) : ""].filter(Boolean).join(", and ") || "not compared"));
    };
    // (The run's own row first: every sector. Then each other set that is compared; the yardsticks' alone only while one is shown.)
    const sets = [all, ...[compared, measured].filter((s, i, both) => s.length > 1 && !same(s, all) && !(i === 1 && same(s, both[0])))];
    return html `<div class="scroll"><table class="list versus${yc ? " yards" : ""}"><thead><tr><th>Sector</th><th class="num" title="Scrap collected in the sector. From fights and events, without sales.">Scrap</th>${own
        ? html `<th class="num" title="What a low reward pays in a sector of this number.">Low reward</th><th class="num" title="What a medium reward pays there.">Medium reward</th><th class="num" title="What a high reward pays there.">High reward</th>`
        : html `<th class="num" title="What a medium scrap reward pays on average in a sector of this number. Deeper sectors pay more.">Medium reward</th>`}<th class="num" title="The sector's scrap divided by the medium reward. This makes sectors comparable.">In rewards</th>${any ? html `<th class="num" title="Sectors of the same kind in ${who}, at any sector number. The median of their scrap in rewards. The small number says how many sectors.">Same kind, median</th><th class="num" title="This sector minus that median. Green is better. Red is worse.">±</th>` : ""}${yc?.head ?? ""}</tr></thead><tbody>
    ${xs.map((x, i) => {
        const k = kinds[i], rw = own?.[x.n - 1] ?? undefined, u = unit(x.n);
        return html `<tr><td><i class="dot c-${sectorKind(x.type)}"></i><b>${x.n}</b> ${sectorTitle(x.n, x.type)}</td><td class="num" title="Scrap collected in sector ${x.n}. From fights and events, without sales.">${num(x.scrap)}</td>${own
            ? html `<td class="num muted">${range(rw?.low)}</td><td class="num muted">${range(rw?.medium)}</td><td class="num muted">${range(rw?.high)}</td>`
            : html `<td class="num muted"${u === null ? "" : html ` title="A medium scrap reward pays ${num(u, 1)} scrap on average in sector ${x.n} on ${level}."`}>${u === null ? "–" : num(u, 1)}</td>`}<td class="num"${pay[i] === null || u === null ? "" : html ` title="${num(x.scrap)} scrap ÷ ${num(u, 1)} = ${num(pay[i], 2)} medium rewards."`}><b>${pay[i] === null ? "–" : num(pay[i], 2)}</b></td>${!any ? "" : html `<td class="num muted"${k ? html ` title="${k.name}: the median of ${num(k.sectors)} sectors in ${who}. Half of them gave more. Half gave less."` : html ` title="Fewer than ${MIN_LIKE} sectors of this kind in ${who}. Not compared."`}>${k ? html `${num(k.pay, 2)} <span class="runs">${num(k.sectors)}</span>` : "–"}</td>${!k || pay[i] === null ? html `<td class="num muted">–</td>` : x.n === lostIn ? html `<td class="num muted" title="The run ended in this sector. It isn't a whole sector, so it isn't compared.">–</td>`
            : away(pay[i], k.pay, { digits: 2, good: 1, tip: diffTip(`${num(pay[i], 2)} rewards`, "The same kind's median", num(k.pay, 2), 1) })}`}${yc?.cells(i) ?? ""}</tr>`;
    })}
    ${xs.length > 1 ? sets.map((set, i) => html `<tr class="sum${i && !same(set, compared) ? " yany" : ""}"${i ? html ` title="${tip(set)}"` : ""}><td>${i ? sectorsSaid(set.map((j) => xs[j].n), true) : "Run"}</td><td class="num"${i ? "" : html ` title="The whole run's scrap. Every sector added up."`}>${num(sum(set.map((j) => xs[j].scrap)))}</td>${blank}<td class="num"${i ? "" : html ` title="The whole run in medium rewards. Every sector's rewards added up."`}>${num(sum(set.map((j) => pay[j])), 1)}</td>${kindSums(set)}${yardSums(set)}</tr>`) : ""}
  </tbody></table></div>`;
}
function yardCols(r, yards, mode) {
    if (!yards.length)
        return null;
    const xs = r.s.sectors, level = DIFFICULTIES[r.difficulty] ?? "this difficulty", far = mode === "far", pay = mode === "pay", unit = unitOf(r);
    const lostIn = endedIn(r);
    const took = (scrap, mean) => (typeof scrap === "number" && mean ? `${num((scrap / mean) * 100)} %` : "–");
    const all = yards.filter((y) => y.key !== "map").flatMap((y) => y.cells).filter((c) => !!c), maps = all.length ? Math.min(...all.map((c) => c.maps)) : 0;
    const lower = (y) => { const c = y.cells.filter((x) => !!x); return c.length ? 1 - sum(c.map((x) => x.plain)) / sum(c.map((x) => x.mean)) : 0; };
    const upTo = (vals) => { let t = 0, over = false; return vals.map((v) => ((over ||= v === null) ? null : (t += v))); };
    // (In rewards: every number of a sector divided by what a medium reward pays there.)
    const by = xs.map((x) => (pay ? unit(x.n) : 1)), of = (v, i) => (typeof v === "number" && by[i] ? v / by[i] : null);
    const say = (v, digits = pay ? 1 : 0) => (v === null ? "–" : num(v, digits));
    const own = xs.map((x, i) => of(x.scrap, i)), ownFar = upTo(own);
    const cols = yards.map((y) => ({ y, layer: yardLayer(y.key), far: upTo(y.cells.map((c) => c?.mean ?? null)) }));
    // (The sum: over the whole sectors that every yardstick was measured for. All come from the same maps.)
    const whole = far ? [] : xs.map((_, i) => i).filter((i) => own[i] !== null && xs[i].n !== lostIn && yards.every((y) => y.cells[i]));
    const ended = ` The run ended in this sector. It isn't a whole sector${far ? "" : " and isn't in the sum"}.`;
    const none = (layer) => html `<td class="num muted ${layer}" title="This sector isn't measured. It has no yardstick.">–</td><td class="num muted ${layer}" title="This sector isn't measured. It has no yardstick.">–</td>`;
    // (How much of it the run took: the division it is, in the cell's tooltip.)
    const share = (x, layer, text, tip) => html `<td class="num ${layer}" title="${tip}${x.n === lostIn ? ended : ""}">${x.n === lostIn ? html `<span class="muted">${text}</span>` : text}</td>`;
    const cells = (i) => html `${cols.map((c) => {
        const x = xs[i], cell = c.y.cells[i];
        if (far)
            return c.far[i] === null ? none(c.layer) : html `<td class="num muted ${c.layer}" title="${c.y.label}, added up from sector 1 to the end of sector ${x.n}: ${num(c.far[i])} scrap.">${num(c.far[i])}</td>${share(x, c.layer, took(ownFar[i], c.far[i]), `This run so far: ${num(ownFar[i])} scrap. ${c.y.label} so far: ${num(c.far[i])} scrap. ${num(ownFar[i])} ÷ ${num(c.far[i])} = ${took(ownFar[i], c.far[i])}.`)}`;
        if (!cell || !by[i])
            return none(c.layer);
        const inPay = pay ? ` That is ${say(of(cell.mean, i))} medium rewards.` : "";
        return html `<td class="num muted ${c.layer}" title="${c.y.key === "map" ? `${c.y.label} of this sector: ${num(cell.mean)} scrap.${inPay} It is what the run's own map held, every beacon together.`
            : `${c.y.label} of a sector like this: ${num(cell.mean)} scrap.${inPay} It is the mean of ${num(cell.maps)} generated maps. A single map is typically ${say(of(cell.sd, i))} away. The median is ${say(of(cell.median, i))}.`}">${say(of(cell.mean, i))}</td>${share(x, c.layer, took(x.scrap, cell.mean), `This run: ${num(x.scrap)} scrap. ${c.y.label}: ${num(cell.mean)} scrap. ${num(x.scrap)} ÷ ${num(cell.mean)} = ${took(x.scrap, cell.mean)}.`)}`;
    })}`;
    const head = html `${cols.map(({ y, layer }) => html `<th class="num ${layer}" title="${y.tip}${far ? " Here: added up to the end of this sector." : ""}">${y.label}</th><th class="num ${layer}" title="How much of it this run took. The run's scrap${far ? " so far" : ""} divided by the yardstick.">Run took</th>`)}`;
    const ownSum = sum(whole.map((i) => own[i]));
    const sums = html `${cols.map((c) => { const of_ = sum(whole.map((i) => of(c.y.cells[i]?.mean, i))); return html `<td class="num muted ${c.layer}" title="${c.y.label} of these sectors, added up.">${say(of_)}</td><td class="num ${c.layer}" title="This run: ${say(ownSum)}${pay ? " medium rewards" : " scrap"}. ${c.y.label}: ${say(of_)}. ${say(ownSum)} ÷ ${say(of_)} = ${took(ownSum, of_)}.">${took(ownSum, of_)}</td>`; })}`;
    const blank = html `${cols.map((c) => html `<td class="${c.layer}"></td><td class="${c.layer}"></td>`)}`;
    const under = html `<div class="yany">${cols.map(({ y, layer }) => html `<p class="muted small versus ${layer}"><b>${y.label}</b>: ${y.what}.${y.key === "map" ? "" : ` ${num(lower(y) * 100)} % lower without blue options and crew kills.`}</p>`)}
  <p class="muted small versus">${far ? "Up to the end of each sector: the yardsticks of the run's sectors, added up. " : ""}${!maps ? "" : html `<span class="ymeans">The means are not from this run's maps or other players: they are the average of ${num(maps)} maps FTL generated for the same kind of sector, sector number and difficulty (${level}).</span>`}${far ? "" : " Sums leave out The Last Stand and a sector the run ended in."}${r.docs ? html ` <a href="${r.docs}#yardsticks">How the yardsticks are made</a>.` : ""}</p></div>`;
    const left = (i) => (xs[i].n === lostIn ? ENDED_THERE : own[i] === null ? "no scrap counted" : `${sectorTitle(xs[i].n, xs[i].type)} isn't measured: no yardstick`);
    return { head, cells, blank, whole, sums, under, left };
}
// Sector numbers in a few words: "sectors 1 to 7", "sectors 1 to 5, 7 and 8", "sectors 1 and 2", "sector 4".
function sectorsSaid(ns, first = false) {
    const runs = [];
    for (const n of [...ns].sort((a, b) => a - b)) {
        const last = runs[runs.length - 1];
        if (last && n === last[1] + 1)
            last[1] = n;
        else
            runs.push([n, n]);
    }
    const said = runs.flatMap(([a, b]) => (a === b ? [String(a)] : b === a + 1 ? [String(a), String(b)] : [`${a} to ${b}`]));
    return `${first ? "S" : "s"}${ns.length === 1 ? "ector" : "ectors"} ${said.length > 1 ? `${said.slice(0, -1).join(", ")} and ${said[said.length - 1]}` : said[0] ?? ""}`;
}
// Kinds of sector: the kinds the run went through, each with its scrap in medium rewards (the mean of the run's
// sectors of that kind), and beside it what it is compared with: the sectors of the same kind in the numbers (their
// median, a line across the bar), and the game's yardsticks for just those sectors (what such a sector gives in FTL's
// maps; each a layer). Below the table the whole run: how much of each it took over the sectors that have it, in
// medium rewards. As a dashboard's box of that name, for one run. (The sector a run ended in without a win isn't a
// whole one: left out.)
function kindsPanel(r) {
    const xs = r.s.sectors, cmp = r.cmp, unit = unitOf(r), yards = r.yards ?? [], level = DIFFICULTIES[r.difficulty] ?? "this difficulty";
    const lostIn = endedIn(r);
    const ownOf = (x) => { const key = sectorKey(x.n, x.type); return cmp && Object.hasOwn(cmp.kinds, key) ? cmp.kinds[key] : null; };
    const kinds = new Map(), whole = new Map();
    const count = (key, n, run, of) => { const w = whole.get(key) ?? { ns: [], run: 0, of: 0 }; w.ns.push(n); w.run += run; w.of += of; whole.set(key, w); };
    xs.forEach((x, i) => {
        const u = unit(x.n);
        if (typeof x.scrap !== "number" || !u || x.n === lostIn)
            return;
        const name = sectorTitle(x.n, x.type), pay = x.scrap / u, own = ownOf(x);
        let k = kinds.get(name);
        if (!k)
            kinds.set(name, k = { name, cls: `c-${sectorKind(x.type)}`, apart: x.n === 1 ? 1 : name === "The Last Stand" ? 2 : 0, ns: [], pay: [], scrap: 0, yard: {}, own, said: [] });
        k.ns.push(x.n);
        k.pay.push(pay);
        k.scrap += x.scrap;
        k.said.push(`Sector ${x.n}: ${num(x.scrap)} scrap ÷ ${num(u, 1)} = ${num(pay, 2)}`);
        if (own)
            count("own", x.n, pay, own.pay);
        for (const y of yards) {
            const c = y.cells[i];
            if (c) {
                (k.yard[y.key] ??= []).push(c.mean / u);
                count(y.key, x.n, y.key === "map" ? x.scrap : pay, y.key === "map" ? c.mean : c.mean / u);
            }
        }
    });
    const mean = (v) => sum(v) / v.length, tenth = (x) => x.toFixed(1);
    const list = [...kinds.values()].sort((a, b) => a.apart - b.apart || mean(b.pay) - mean(a.pay)), counted = sum(list.map((k) => k.ns.length));
    if (!list.length)
        return html `<p class="muted">No whole sector with scrap yet.</p>`;
    const owned = list.some((k) => k.own), who = cmp?.source?.name || "the numbers";
    // (A yardstick of a kind: over the run's sectors of that kind, where every one of them was measured.)
    const yardOfKind = (k, y) => (k.yard[y.key]?.length === k.ns.length ? mean(k.yard[y.key]) : null);
    const where = (k) => `sector${k.ns.length > 1 ? "s" : ""} ${k.ns.join(", ")}`;
    const chart = (ys) => rows("The run's scrap by kind of sector, in medium rewards", list.map((k) => ({ label: k.name, value: mean(k.pay), cls: k.cls, apart: k.apart > 0, mark: k.own?.pay ?? null,
        marks: ys.flatMap((y) => { const at = yardOfKind(k, y); return at === null ? [] : [{ at, name: y.name, cls: yardLine(y.key), layer: yardLayer(y.key) }]; }),
        note: `${num(k.scrap)} scrap · ${where(k)}`, title: `${k.name}: ${tenth(mean(k.pay))} medium rewards, ${num(k.scrap)} scrap in ${where(k)}${k.own ? `; the same kind in ${who}: ${num(k.own.pay, 2)}` : ""}` })), { names: 150, notes: 150, fmt: tenth });
    const took = (own, of) => (of ? `${num((own / of) * 100)} %` : "–");
    // The whole run: one number for each thing it is compared with.
    // (Where the numbers have too few sectors of some of the run's kinds, theirs is of the other sectors only: said.)
    const tile = (w, label, name, there, layer = "", scrap = false) => {
        if (!w || w.ns.length < 1 || !(w.of > 0))
            return html ``;
        // (In plain words: how much of the usual the run got, the two numbers, the sectors that aren't in it, and for the
        // player's own runs how far above or below that is.)
        const where = sectorsSaid(w.ns), pct = took(w.run, w.of), out = r.s.sectors.map((x) => x.n).filter((n) => !w.ns.includes(n)).sort((a, b) => a - b);
        const d = Math.round((w.run / w.of) * 100) - 100, say = scrap ? num : tenth;
        return html `<div${layer ? html ` class="${layer}"` : ""} title="This run: ${say(w.run)} ${scrap ? "scrap" : "medium rewards"} in ${where}. ${name}: ${say(w.of)}. ${say(w.run)} ÷ ${say(w.of)} = ${pct}."><b>${pct}</b>${label}
    <span class="sub">${say(w.run)} ${scrap ? "scrap" : "rewards"} here, ${say(w.of)} ${there}${!out.length ? "" : out.length > w.ns.length ? ` · ${where} only` : ` · ${sectorsSaid(out)} not counted`}</span>${layer ? "" : html `<span class="sub delta ${d > 0 ? "up" : d < 0 ? "down" : ""}">${d > 0 ? `▲ ${d} % more` : d < 0 ? `▼ ${-d} % less` : "the same"}</span>`}</div>`;
    };
    const player = /^(.+?)(?:'s|s') other runs$/.exec(who)?.[1];
    const tiles = html `${tile(whole.get("own"), player ? `of what ${player} usually gets` : `of what is usual in ${who}`, `The same kinds in ${who}, their medians added up`, player ? "in the other runs" : `in ${who}`)}${yards.map((y) => (y.key === "map" ? tile(whole.get(y.key), `of ${y.name}`, y.label, "on its maps", yardLayer(y.key), true)
        : tile(whole.get(y.key), `of ${y.name}`, `${y.label} of the same sectors`, `for ${y.name}`, yardLayer(y.key))))}`;
    const anyWhole = !!whole.get("own") || yards.some((y) => whole.get(y.key));
    return html `<div class="kindsrun">${yards.length ? html `${yardScaled(yards, chart).map((v) => html `<div class="${v.cls}">${v.chart}</div>`)}` : chart([])}
    <p class="legend"><span><i class="c-civilian"></i>civilian</span><span><i class="c-hostile"></i>hostile</span><span><i class="c-nebula"></i>nebula</span>${owned ? html `<span title="Sectors of the same kind in ${who}. The median of their scrap in medium rewards."><i class="markkey"></i>the same kind in ${who}, median</span>` : ""}${yards.map((y) => html `<span class="${yardLayer(y.key)}" title="${y.tip}"><i class="${yardLine(y.key)} line"></i>${y.name}</span>`)}</p></div>
    <div class="scroll"><table class="list versus yards"><thead><tr><th>Kind of sector</th><th class="num" title="Which of the run's sectors were of this kind.">Sectors</th><th class="num" title="The run's scrap in this kind, in medium rewards. With several sectors of a kind: their mean.">In rewards</th>${owned ? html `<th class="num" title="Sectors of the same kind in ${who}, at any sector number. The median of their scrap in rewards. The small number says how many sectors.">Same kind, median</th><th class="num" title="This run's rewards divided by that median. 100 % is as much as usual.">In % of it</th>` : ""}${yards.map((y) => html `<th class="num ${yardLayer(y.key)}" title="${y.tip}">${y.label}</th><th class="num ${yardLayer(y.key)}" title="How much of it this run took. The run's rewards divided by the yardstick.">Run took</th>`)}</tr></thead><tbody>
      ${list.map((k) => {
        const mine = mean(k.pay), several = k.ns.length > 1;
        return html `<tr${k.apart ? html ` class="muted"` : ""}><td><i class="dot ${k.cls}"></i>${k.name}</td><td class="num muted" title="The run's ${several ? "sectors" : "sector"} of this kind.">${k.ns.join(", ")}</td><td class="num" title="${several ? `The mean of ${k.ns.length} sectors. ` : ""}${k.said.join(". ")}${several ? "." : " medium rewards."}"><b>${num(mine, 2)}</b></td>${!owned ? "" : k.own ? html `<td class="num muted" title="${k.own.name}: the median of ${num(k.own.sectors)} sectors in ${who}. Half of them gave more. Half gave less.">${num(k.own.pay, 2)} <span class="runs">${num(k.own.sectors)}</span></td><td class="num" title="${num(mine, 2)} ÷ ${num(k.own.pay, 2)} = ${took(mine, k.own.pay)}. 100 % is as much as usual.">${took(mine, k.own.pay)}</td>`
            : html `<td class="num muted" title="Fewer than ${MIN_LIKE} sectors of this kind in ${who}. Not compared.">–</td><td class="num muted">–</td>`}${yards.map((y) => {
            const at = yardOfKind(k, y), layer = yardLayer(y.key);
            return at === null ? html `<td class="num muted ${layer}" title="This sector isn't measured. It has no yardstick.">–</td><td class="num ${layer}" title="This sector isn't measured. It has no yardstick.">–</td>`
                : html `<td class="num muted ${layer}" title="${y.label} of ${several ? "sectors like these" : "a sector like this"}: ${tenth(at)} medium rewards.${several ? " The mean of them." : ""} ${y.key === "map" ? html `From the run's own map.` : html `From generated maps, not this run's map.`}">${tenth(at)}</td><td class="num ${layer}" title="This run: ${num(mine, 2)}. ${y.label}: ${tenth(at)}. ${num(mine, 2)} ÷ ${tenth(at)} = ${took(mine, at)}.">${took(mine, at)}</td>`;
        })}</tr>`;
    })}
    </tbody></table></div>
    ${anyWhole ? html `<div${whole.get("own") ? "" : html ` class="yany"`}><h3>The whole run</h3><div class="cards took">${tiles}</div></div>` : ""}
    <p class="muted small">This run's scrap in each kind of sector, in medium rewards.${lostIn !== null ? " The sector the run ended in isn't a whole one: left out." : ""}${yards.length ? html `<span class="ymeans"> Coloured lines: what such a sector holds on average, on generated maps.</span>` : ""}${yards.some((y) => y.key === "map") ? html `<span class="${yardLayer("map")}"> Map ceiling: what the run's own maps held.</span>` : ""}</p>
    ${cmp && owned ? versus(cmp, `each kind with the sectors of the same kind on ${cmp.level}.`)
        : cmp && cmp.runs ? html `<p class="muted small versus">No comparison: fewer than ${MIN_LIKE} sectors of each of these kinds in <b>${who}</b>${noteMark()}.</p>` : ""}`;
}
function sectorPanel(r) {
    const { s, cmp } = r, sectors = s.sectors, labels = labelsOf(sectors), level = DIFFICULTIES[r.difficulty] ?? "this difficulty";
    const of = (means, k) => sectors.map((x) => means.find((y) => y.n === x.n)?.[k] ?? null);
    const run = (k) => sectors.map((x) => (typeof x[k] === "number" ? x[k] : null));
    const has = (k) => sectors.some((x) => typeof x[k] === "number");
    const total = (vals) => { let t = 0, over = false; return vals.map((v) => ((over ||= v === null) ? null : (t += v))); };
    // (A mean the numbers don't have, of the hull say, has no line.)
    const beside = (k, cls, f = (v) => v) => !cmp ? [] : [
        { name: `${cmp.ship}, mean`, cls: `${cls}0`, values: f(of(cmp.byShip, k)), runs: of(cmp.byShip, "runs"), dash: true },
        { name: "every ship, mean", cls: `${cls}2`, values: f(of(cmp.byAll, k)), runs: of(cmp.byAll, "runs"), dash: true }
    ].filter((x) => x.values.some((v) => v !== null));
    const key = (series, line = false) => (series.length > 1 ? legend(series.map((x) => ({ name: x.name, cls: x.cls, line }))) : html ``);
    const kinds = SPENT_KINDS.filter((k) => sectors.some((x) => (x.spent?.[k] ?? 0) > 0));
    const farMeans = beside("scrap", "l", total), hullMeans = beside("hull", "l"), timeMeans = beside("time", "s"), lostMeans = beside("damage", "s");
    // Plain scrap is compared with the same sector's number: as deep, so the rewards are the same, but of any kind. In
    // medium rewards a sector is compared with the sectors of its own kind, at whatever depth they were.
    const scrapMeans = beside("scrap", "s");
    const scrap = [{ name: "this run", cls: "s1", values: run("scrap") }, ...scrapMeans];
    const unit = unitOf(r), pay = sectors.map((x) => { const u = unit(x.n); return typeof x.scrap === "number" && u ? x.scrap / u : null; });
    const ofKind = sectors.map((x) => { const k = sectorKey(x.n, x.type); return cmp && Object.hasOwn(cmp.kinds, k) ? cmp.kinds[k] : null; });
    const sameKind = cmp && ofKind.some(Boolean) ? [{ name: `the same kind of sector, ${cmp.source?.name || "the numbers"}`, cls: "s2", values: ofKind.map((k) => k?.pay ?? null), runs: ofKind.map((k) => k?.sectors ?? null), dash: true }] : [];
    // The game's own yardsticks beside each sector (yardsticks.ts), every one the page has: a line across each
    // sector's bars in scrap and in medium rewards, and a line of its own added up. Each is a layer that the page shows
    // or hides, and a chart is drawn once for each scale that gives it (yardlayers.ts).
    const yards = r.yards ?? [], yardScrap = (y) => sectors.map((_, i) => y.cells[i]?.mean ?? null), yardName = (y) => (y.key === "map" ? y.name : `${y.name} of FTL's maps`);
    const inPay = (vals) => sectors.map((x, i) => { const u = unit(x.n), v = vals[i]; return v !== null && u ? v / u : null; });
    const marksOf = (ys, f = (v) => v) => ys.map((y) => ({ name: yardName(y), cls: yardLine(y.key), layer: yardLayer(y.key), values: f(yardScrap(y)), left: y.key === "map" })).filter((m) => m.values.some((v) => v !== null));
    const linesOf = (ys) => ys.map((y) => ({ name: `${yardName(y)}, added up`, cls: yardLine(y.key), layer: yardLayer(y.key), values: total(yardScrap(y)) })).filter((x) => x.values.some((v) => v !== null));
    const scaled = (draw) => (yards.length ? html `${yardScaled(yards, draw).map((v) => html `<div class="${v.cls}">${v.chart}</div>`)}` : draw([]));
    // (The key under a chart: its own series, and each yardstick's line. With one series of its own, there only while a yardstick is shown.)
    const yardKey = (series, line = false) => (!yards.length ? key(series, line)
        : legend([...series.map((x) => ({ name: x.name, cls: x.cls, line })), ...yards.map((y) => ({ name: yardName(y), cls: yardLine(y.key), line: true, layer: yardLayer(y.key), title: y.tip }))], series.length > 1 ? "" : "yany"));
    // (In rewards a sector stands beside the sectors of its own kind alone, in one table: the same sector number, of any
    // kind, is what plain scrap is compared with, on the tab Scrap. Why: the reward has taken the number out. In FTL's
    // own maps, yardsticks.ts, a kind's best route in rewards changes by 3.5 % on average from sector 2 to 7 on Hard and
    // by 9 % at most, while kinds are up to 27 % apart.)
    const whyKind = r.docs ? html `<p class="muted small"><a href="${r.docs}#kind-and-number">How that was measured</a>.</p>` : html ``;
    // (Each tab's one table has the yardsticks as columns, in the tab's own unit.)
    const yPay = yardCols(r, yards, "pay"), yScrap = yardCols(r, yards, "scrap"), yFar = yardCols(r, yards, "far");
    const inRewards = [{ name: "this run", cls: "s1", values: pay }, ...sameKind];
    const far = [{ name: "this run", cls: "l1", values: total(run("scrap")) }, ...farMeans];
    const hull = [{ name: "this run", cls: "l1", values: run("hull") }, ...(has("low") ? [{ name: "lowest in the sector", cls: "l7", values: run("low") }] : []), ...hullMeans];
    const time = [{ name: "this run", cls: "s1", values: run("time") }, ...timeMeans];
    const note = (t, means = [], more = "") => html `<p class="muted small">${t}${means.length ? html ` Beside it: the other runs' average${noteMark()}.${more}` : ""}</p>`;
    // (Whose runs, and how many of them: from the first sector's to the last's.)
    const span = (rows) => { const n = rows.map((x) => x.runs); return n.length ? (Math.min(...n) === Math.max(...n) ? runsOf(n[0]) : `${num(Math.min(...n))} to ${runsOf(Math.max(...n))}`) : ""; };
    // (Compared, but the numbers don't have this one, as a file may have no hull: said, so that a missing line
    // isn't taken for a fault.)
    const none = (what) => (cmp && cmp.runs
        ? html `<p class="muted small versus">Nothing to compare with here: <b>${cmp.source?.name || "the numbers"}</b>${noteMark()} don't have ${what}.</p>` : html ``);
    const against = (means, what) => (!cmp ? html `` : !means.length ? none(what) : versus(cmp, `the runs on ${cmp.level} that got past the sector: ${[cmp.byShip.length && means.some((m) => m.cls.endsWith("0")) ? `${cmp.ship}'s (${span(cmp.byShip)})` : "", cmp.byAll.length && means.some((m) => m.cls.endsWith("2")) ? `every ship's (${span(cmp.byAll)})` : ""].filter(Boolean).join(" and ")}.`));
    // (How far the run's line is from each mean's, said at its points.)
    const deltas = (series, means) => (means.length ? { deltas: { of: 0, against: means.map((m) => series.indexOf(m)), good: 1 } } : {});
    const ahead = " Above each point: ahead (+) or behind (−).";
    // (In rewards first: the only scrap number that compares one sector with another.)
    const charts = switched("sectors", [
        has("scrap") && pay.some((v) => v !== null) ? ["In rewards", html `${scaled((ys) => bars("Scrap of each sector in medium rewards", labels, inRewards, { ...CHART, fmt: short, marks: marksOf(ys, inPay) }))}${yardKey(inRewards)}
      <p class="muted small">Each sector's scrap in medium rewards${rewardsMark(cmp)}. Deeper sectors pay more, so this makes them comparable. Sales don't count.</p>${rewardTable(r, pay, ofKind, yPay)}${sameKind.length ? whyKind : ""}${!cmp ? "" : sameKind.length ? versus(cmp, `what is usual in the same kind of sector on ${cmp.level}. The small number: how many sectors.`)
                : cmp.rewards ? versus(cmp, `FTL's scrap rewards in each sector on ${cmp.level}: what a low, a medium and a high reward pays there.`) : none("the scrap of each kind of sector")}${yPay?.under ?? ""}`] : null,
        has("scrap") ? ["Scrap", html `${scaled((ys) => bars("Scrap collected in each sector", labels, scrap, { ...CHART, fmt: whole, marks: marksOf(ys) }))}${yardKey(scrap)}${note("Scrap collected in each sector: all that fights and events gave. Scrap from selling in a store is not counted.", scrapMeans, " That is the same sector number, of any kind: In rewards compares each sector with its own kind.")}${besideTable(sectors, run("scrap"), scrapMeans, { good: 1, yards: yScrap, what: "Scrap collected in the sector. From fights and events, without sales." })}${against(scrapMeans, "the scrap of each sector")}${yScrap?.under ?? ""}`] : null,
        has("scrap") ? ["Scrap so far", html `${scaled((ys) => lines("Scrap collected up to the end of each sector", labels, [...far, ...linesOf(ys)], { ...CHART, fmt: whole, ...deltas(far, farMeans) }))}${yardKey(far, true)}${note("Scrap collected up to the end of each sector.", farMeans, ahead)}${besideTable(sectors, total(run("scrap")), farMeans, { good: 1, yards: yFar, what: "Scrap collected from the start up to the end of the sector." })}${against(farMeans, "the scrap of each sector")}${yFar?.under ?? ""}`] : null,
        kinds.length ? ["Spent", html `${stacked("Scrap spent in each sector", labels, kinds.map((k) => ({ name: SPENT_LABEL[k], cls: SPENT_CLS[k], values: sectors.map((x) => x.spent?.[k] ?? 0) })), { ...CHART, fmt: whole })}${legend(kinds.map((k) => ({ name: SPENT_LABEL[k], cls: SPENT_CLS[k] })))}${note("All scrap spent in each sector, by what it went to.")}`] : null,
        has("hull") ? ["Hull", html `${lines("The hull as each sector was left", labels, hull, { ...CHART, fmt: whole, ...deltas(hull, hullMeans) })}${key(hull, true)}${note("Hull points as the ship left each sector; the last one as the run ended.", hullMeans, ahead)}${besideTable(sectors, run("hull"), hullMeans, { good: 1, what: "Hull points as the ship left the sector." })}${against(hullMeans, "the hull after each sector")}`] : null,
        has("damage") ? ["Hull lost", html `${bars("Hull lost and repaired in each sector", labels, [{ name: "hull lost", cls: "s7", values: run("damage") }, { name: "hull repaired", cls: "s3", values: run("repaired") }], { ...CHART, fmt: whole })}${legend([{ name: "hull lost", cls: "s7" }, { name: "hull repaired", cls: "s3" }])}${note("Hull points lost and won back in each sector.")}${lostMeans.length ? html `<h3>Hull lost against the means${noteMark()}</h3>${besideTable(sectors, run("damage"), lostMeans, { good: -1, what: "Hull points lost in the sector." })}` : ""}${against(lostMeans, "the hull lost in each sector")}`] : null,
        has("time") ? ["Time", html `${bars("Time in each sector", labels, time, { ...CHART, time: true })}${key(time)}${note("Time spent in each sector.", timeMeans)}${besideTable(sectors, run("time"), timeMeans, { time: true, what: "Time spent in the sector." })}${against(timeMeans, "the time of each sector")}`] : null,
    ]);
    return html `${charts}${sectorTable(r)}`;
}
// A row a sector, every number of it.
function sectorTable(r) {
    const xs = r.s.sectors, any = (f) => xs.some((x) => f(x) !== undefined);
    const cols = [
        ["Reached", "The run's time when it reached the sector.", (x) => watchAt(r, x.at), true],
        ["Time", "Time spent in the sector.", (x) => clock(x.time), any((x) => x.time)],
        ["Scrap", "Scrap collected in the sector. From fights and events, without sales.", (x) => num(x.scrap), any((x) => x.scrap)],
        ["In rewards", "The scrap divided by a medium reward in this sector. Deeper sectors pay more. This makes them comparable.", (x) => { const p = unitOf(r)(x.n); return x.scrap !== undefined && p ? (x.scrap / p).toFixed(1) : "–"; }, any((x) => x.scrap)],
        ["Spent", "All scrap spent in the sector.", (x) => (x.spent ? num(spentIn(x)) : "–"), any((x) => x.spent)],
        ["Jumps", "Beacons reached in the sector.", (x) => num(x.jumps), any((x) => x.jumps)],
        ["Fights", "Hostile ships met in the sector.", (x) => num(x.fights), any((x) => x.fights)],
        ["Dives", "Jumps into beacons the rebel fleet held.", (x) => num(x.dives), any((x) => x.dives) && xs.some((x) => x.dives)],
        ["Hull lost", "Hull points lost in the sector.", (x) => num(x.damage), any((x) => x.damage)],
        ["Hull left", "Hull points as the ship left the sector.", (x) => num(x.hull), any((x) => x.hull)],
        ["Found", "Weapons, drones and augments taken without paying.", (x) => (x.found ? num(sum(Object.values(x.found))) : "–"), any((x) => x.found)],
    ];
    const shown = cols.filter((c) => c[3]);
    const totalOf = { Time: clock(sum(xs.map((x) => x.time))), Scrap: num(sum(xs.map((x) => x.scrap))), Spent: num(sum(xs.map(spentIn))), Jumps: num(sum(xs.map((x) => x.jumps))),
        Fights: num(sum(xs.map((x) => x.fights))), Dives: num(sum(xs.map((x) => x.dives))), "Hull lost": num(sum(xs.map((x) => x.damage))), Found: num(sum(xs.flatMap((x) => Object.values(x.found ?? {})))) };
    return html `<div class="scroll"><table class="list sectors"><thead><tr><th>Sector</th>${shown.map(([h, what]) => html `<th class="num" title="${what}">${h}</th>`)}</tr></thead><tbody>
    ${xs.map((x, i) => html `<tr><td><i class="dot c-${sectorKind(x.type)}"></i><b>${x.n}</b> ${sectorTitle(x.n, x.type)}</td>${shown.map(([, what, cell]) => html `<td class="num" title="${what}">${cell(x, i)}</td>`)}</tr>`)}
    ${xs.length > 1 ? html `<tr class="sum" title="The whole run. Every sector added up."><td>Run</td>${shown.map(([h]) => html `<td class="num">${totalOf[h] ?? ""}</td>`)}</tr>` : ""}
  </tbody></table></div>${shown.some(([h]) => h === "In rewards") ? html `<p class="muted small">In rewards: the sector's scrap compared to mean rewards for each sector${rewardsMark(r.cmp)}. Deeper sectors pay more: this compares them.</p>` : ""}`;
}
function inAndOut(came, went) {
    const a = sum(came.map((p) => p.value)), b = sum(went.map((p) => p.value)), most = Math.max(a, b);
    if (!most)
        return html `<p class="muted">No scrap came or went.</p>`;
    const list = (title, xs, total) => html `<div><h3>${title} <b>${num(total)}</b></h3>${parts(title, xs, most, { w: 520, fmt: whole })}
    <table class="list keyed"><tbody>${xs.filter((p) => p.value > 0).map((p) => html `<tr><td><i class="key ${p.cls}"></i>${p.name}</td><td class="num">${num(p.value)}</td><td class="num muted">${percent(p.value, total)}</td></tr>`)}</tbody></table></div>`;
    return html `<div class="dash two">${list("Came in", came, a)}${list("Went out", went, b)}</div>`;
}
function budget(r) {
    const { s, meta } = r, left = /^\d{1,6}$/.test(meta.scrap ?? "") ? Number(meta.scrap) : null;
    const out = (xs) => SPENT_KINDS.map((k) => ({ name: SPENT_LABEL[k], value: sum(xs.map((x) => x.spent?.[k])), cls: SPENT_CLS[k] }));
    const collected = sum(s.sectors.map((x) => x.scrap)), sold = sum(s.sectors.map((x) => x.sold)), spent = sum(s.sectors.map(spentIn));
    // (What neither came in nor is left over: what the run began with, or had when this part of it began.)
    const before = left === null ? 0 : spent + left - collected - sold;
    const run = inAndOut([{ name: "Collected", value: collected, cls: "s1" }, { name: "Sales", value: sold, cls: "s2" }, { name: s.part ? "Had at the save it began from" : "Had at the start", value: Math.max(0, before), cls: "s0" }], [...out(s.sectors), { name: "Left over", value: left ?? 0, cls: "s0" }]);
    return perSector("budget", s, run, (x) => html `${inAndOut([{ name: "Collected", value: x.scrap ?? 0, cls: "s1" }, { name: "Sales", value: x.sold ?? 0, cls: "s2" }], out([x]))}`);
}
// ---------------------------------------------------------------------------------------------------------------
// Where the time went, and the player's hands (pace.ts)
const TIME_LABEL = {
    fight: ["Fighting", "k7", "A fight on, the game running."], pausedFight: ["Paused in fights", "k6", "The player's own pauses while a fight was on."],
    flying: ["Between fights", "k5", "No fight on: repairs, crew on their way, the map, upgrades, the drive charging."],
    paused: ["Paused outside fights", "k0", "The player's own pauses without a fight."], events: ["Event boxes", "k2", "Reading an event and choosing."],
    stores: ["Stores", "k3", "A store open."],
    away: ["Away", "s0", "Between leaving the run and Continue."]
};
const whole60 = (x) => sum(TIME_PARTS.map((p) => x.went[p]));
function timeSplit(x, title) {
    const all = TIME_PARTS.map((p) => ({ name: TIME_LABEL[p][0], cls: TIME_LABEL[p][1], what: TIME_LABEL[p][2], value: x.went[p] })), total = whole60(x);
    return html `<div><h3>${title} <b>${clock(total)}</b></h3>${parts("Where the time went", all, total, { w: 520, fmt: shortTime })}
    <table class="list keyed"><tbody>${all.filter((p) => p.value > 0).map((p) => html `<tr title="${p.what}"><td><i class="key ${p.cls}"></i>${p.name}</td><td class="num">${clock(p.value)}</td><td class="num muted">${percent(p.value, total)}</td></tr>`)}</tbody></table>
    ${x.idle >= 60 ? html `<p class="muted small">For ${clock(x.idle)} of it nothing was pressed and the mouse lay still for 10 seconds or longer at a time.</p>` : ""}</div>`;
}
function timePanel(r) {
    const p = r.pace;
    if (!p)
        return html ``;
    const type = (n) => r.s.sectors.find((x) => x.n === n)?.type;
    const labels = p.sectors.map((x) => ({ top: String(x.n), sub: sectorTitle(x.n, type(x.n)), cls: `c-${sectorKind(type(x.n))}` }));
    const run = html `<div class="dash two">${timeSplit(p.run, "The run")}<div><h3>Sector by sector</h3>${stacked("Time in each sector, by what it was spent on", labels, TIME_PARTS.map((k) => ({ name: TIME_LABEL[k][0], cls: TIME_LABEL[k][1], values: p.sectors.map((x) => x.went[k]) })), { fmt: shortTime, time: true })}</div></div>`;
    return p.sectors.length > 1 ? switched("time", [["Run", run], ...p.sectors.slice(0, MAX_PANES - 1).map((x) => [String(x.n), timeSplit(x, `Sector ${x.n}`), sectorTitle(x.n, type(x.n))])]) : run;
}
const perMinute = (n, ticks) => (ticks >= 60 ? (n * 3600) / ticks : null);
function handsPanel(r) {
    const p = r.pace, h = p?.hands;
    if (!p || !h || !p.run.acts)
        return html ``;
    const { run } = p, rate = (n, ticks) => num(perMinute(n, ticks) ?? 0), pressed = sum(h.keys.map((k) => k.n));
    const calm = [run.acts - run.fightActs, run.ticks - run.fightTicks], times = (n, one, more) => `${num(n)} ${n === 1 ? one : more}`;
    const from = /^\d{1,9}$/.test(r.meta.timer_start ?? "") ? Number(r.meta.timer_start) : 0;
    const type = (n) => r.s.sectors.find((x) => x.n === n)?.type;
    const top = h.keys.slice(0, 12), rest = sum(h.keys.slice(12).map((k) => k.n));
    return html `<p><b>${rate(run.acts, run.ticks)} actions a minute</b>${run.fightActs ? html `: ${rate(run.fightActs, run.fightTicks)} in fights, ${rate(...calm)} outside them` : ""}.${h.busiest ? html ` The busiest minute had ${num(h.busiest.n)}, at ${watchAt(r, h.busiest.tick - from)}.` : ""}</p>
    <p>${times(pressed, "key", "keys")} pressed, ${times(h.left, "left click", "left clicks")}, ${times(h.right, "right click", "right clicks")}${h.middle ? `, ${times(h.middle, "middle click", "middle clicks")}` : ""}${h.wheel ? `, ${times(h.wheel, "turn of the wheel", "turns of the wheel")}` : ""}. The mouse went as far as ${num(h.way / 1280)} times across the screen.</p>
    <div class="dash two"><div><h3>The keys used most</h3>${rows("The keys used most", top.map((k) => ({ label: `${k.name}${k.control ? `: ${k.control}` : ""}`, value: k.n, cls: "s1", title: `${k.name}${k.control ? ` (${k.control})` : ""}: ${num(k.n)} times` })), { names: 250, notes: 10, fmt: whole, none: "No key was pressed." })}${rest ? html `<p class="muted small">Every other key together: ${num(rest)}.</p>` : ""}</div>
    ${p.sectors.length > 1 ? html `<div><h3>Actions a minute in each sector</h3>${bars("Actions a minute in each sector", p.sectors.map((x) => ({ top: String(x.n), sub: sectorTitle(x.n, type(x.n)), cls: `c-${sectorKind(type(x.n))}` })), [{ name: "Actions a minute", cls: "s1", values: p.sectors.map((x) => perMinute(x.acts, x.ticks)) }], { fmt: whole })}</div>` : ""}</div>
    <p class="muted small">An action is a key pressed, a mouse button clicked or a turn of the wheel. A key held down counts once.</p>`;
}
// ---------------------------------------------------------------------------------------------------------------
// The highlights, and the fights' shots: how likely they were to hit, and the damage by weapon (battles.ts)
// (From ten seconds before, so that one sees it coming.)
const BEFORE = 600;
function highlightsPanel(r) {
    const xs = r.battles?.moments ?? [];
    if (!xs.length)
        return html ``;
    const timer = /^\d{1,9}$/.test(r.meta.timer_start ?? "") ? Number(r.meta.timer_start) : 0;
    return html `<div class="scroll${xs.length > 15 ? " tall" : ""}"><table class="list"><thead><tr><th class="num">Time</th><th class="num">Sector</th><th>What</th><th>Against</th>${r.pub ? html `<th></th>` : ""}</tr></thead><tbody>
    ${xs.map((m) => {
        const from = Math.max(1, m.tick - BEFORE);
        return html `<tr><td class="num muted">${momentLink(clock(Math.max(0, m.tick - timer)), r.pub, from)}</td><td class="num muted">${m.sector}</td><td class="wrap">${m.what}</td><td class="muted">${m.enemy ?? ""}</td>${r.pub ? html `<td><a href="/demo/${r.pub}/watch?tick=${from}&amp;rewind" target="_blank" rel="noopener" title="Play on from here yourself, in the browser">Play from here</a></td>` : ""}</tr>`;
    })}
  </tbody></table></div><p class="muted small">Close calls: the hull or the crew nearly gone in a fight, many systems damaged at once, an enemy beaten as it was about to jump away.${r.pub ? " A time watches the demo from ten seconds before." : ""}</p>`;
}
// Each side for itself, in the same words everywhere (the game's window and its DETAILS too): how many of the shots should
// have hit, how many did, the difference between the two numbers shown, and how unusual that is.
const RATES = {
    expected: "How many of the shots should have hit: 100 % less the evasion that each shot met in that moment, on average",
    real: "How many of the shots did hit (a shot that the shields stop has hit)",
    difference: "The real hit rate less the expected one",
    luck: "How unusual the difference is for so many shots. Lucky: luckier than 3 of 4 tries with the same shots. Very lucky: luckier than 19 of 20. A difference of less than 1 % is average",
};
function rates(w, digits) {
    if (!w.rolled)
        return null;
    const steps = 10 ** digits, of = (n) => Math.round((100 * steps * n) / w.rolled), should = of(expected(w)), did = of(hits(w)), off = did - should;
    const say = (n) => `${(Math.abs(n) / steps).toFixed(digits)} %`;
    return { expected: say(should), real: say(did), difference: `${off > 0 ? "+" : off < 0 ? "−" : ""}${say(off)}` };
}
// (Coloured where it is lucky or unlucky; the enemy's luck is this run's bad luck.)
const luckCls = (w) => { const of = luck(w); return of === null || (of > 25 && of < 75) ? "" : of >= 75 === (w.target === 1) ? "plus" : "minus"; };
function sideTiles(title, w, cls) {
    const r = rates(w, 1), of = luck(w), off = Math.round(hits(w) - expected(w)), shots = `of ${num(w.rolled)} shots`;
    const tile = (value, label, what, sub, color = "") => html `<div title="${what}"><b class="${color}">${value}</b>${label}<span class="sub">${sub}</span></div>`;
    return html `<section class="cardgroup ${cls}"><h3>${title}</h3>${!r ? html `<p class="muted">None that could miss.</p>` : html `<div class="cards four">${tile(r.expected, "Expected hit rate", RATES.expected, `${num(expected(w))} ${shots}`)}${tile(r.real, "Real hit rate", RATES.real, `${num(hits(w))} ${shots}`)}${tile(r.difference, "Difference", RATES.difference, off ? `${num(Math.abs(off))} ${off > 0 ? "more" : "fewer"} ${Math.abs(off) === 1 ? "hit" : "hits"} than expected` : "as many hits as expected", luckCls(w))}${of === null ? "" : tile(luckWord(of), "Luck", RATES.luck, asExpected(w) ? "less than 1 % from the expected rate" : `luckier than ${of} of 100 tries with the same shots`, luckCls(w))}</div>`}</section>`;
}
const rateHeads = (long) => html `<th class="num" title="${RATES.expected}">Expected${long ? " hit rate" : ""}</th><th class="num" title="${RATES.real}">Real${long ? " hit rate" : ""}</th>${long ? html `<th class="num" title="${RATES.difference}">Difference</th>` : ""}<th class="num" title="${RATES.luck}">Luck</th>`;
function rateCells(w, long) {
    const r = rates(w, 0), of = luck(w), none = html `<td class="num muted">–</td>`;
    if (!r)
        return html `${none}${none}${long ? none : ""}<td class="num muted">${w.shots && !w.missed ? "can't miss" : "–"}</td>`;
    return html `<td class="num">${r.expected}</td><td class="num">${r.real}</td>${long ? html `<td class="num ${luckCls(w)}">${r.difference}</td>` : ""}<td class="num ${luckCls(w)}">${of === null ? "–" : luckWord(of)}</td>`;
}
function shotsTable(xs, title) {
    if (!xs.length)
        return html `<h3>${title}</h3><p class="muted">Nothing.</p>`;
    const n = (w, v, shot = true) => (v || (shot && w.shots) ? html `<td class="num">${num(v)}</td>` : html `<td></td>`);
    return html `<h3>${title}</h3><div class="scroll${xs.length > 15 ? " tall" : ""}"><table class="list"><thead><tr><th>Weapon</th><th class="num" title="All shots, beams and flak gone wide of the ship too">Shots</th>${rateHeads(true)}<th class="num" title="Hits that the shields stopped">Hit the shields</th><th class="num" title="Hits that got through to the ship">Hit the ship</th><th class="num">Hull damage</th><th class="num">System damage</th></tr></thead><tbody>
    ${xs.map((w) => html `<tr><td>${shotsTitle(w)}</td>${n(w, w.shots)}${w.shots ? rateCells(w, true) : html `<td></td><td></td><td></td><td></td>`}${n(w, w.shield)}${n(w, w.hit)}${n(w, w.hull, false)}${n(w, w.systems, false)}</tr>`)}</tbody></table></div>`;
}
function hitsPanel(r) {
    const b = r.battles;
    if (!b || !(b.weapons.length + b.incoming.length))
        return html ``;
    const timer = /^\d{1,9}$/.test(r.meta.timer_start ?? "") ? Number(r.meta.timer_start) : 0;
    return html `<div class="cardgroups">${sideTiles("Our shots", b.ours, "g-run")}${sideTiles("Enemy shots", b.theirs, "g-win")}</div>
    <p class="muted small">Expected hit rate: a shot's chance to hit is 100 % less the evasion that it met in that moment (engines, pilot, cloak); this is the average of all shots. A shot that the shields stop has hit. Beams can't miss, so the rates leave them out. Luck: how unusual the difference is for so many shots. Green is good for this run, red is bad.</p>
    <div class="weapons">${shotsTable(b.weapons, "Our shots by weapon")}${shotsTable(b.incoming, "Enemy shots by weapon")}</div>
    ${b.fights.length ? fold("Fight by fight", html `<div class="scroll${b.fights.length > 15 ? " tall" : ""}"><table class="list"><thead><tr><th colspan="3"></th><th class="side" colspan="4">Our shots</th><th class="side" colspan="4">Enemy shots</th></tr><tr><th class="num">Time</th><th class="num">Sector</th><th>Enemy</th><th class="num">Shots</th>${rateHeads(false)}<th class="num">Shots</th>${rateHeads(false)}</tr></thead><tbody>
      ${b.fights.map((f) => html `<tr><td class="num muted">${momentLink(clock(Math.max(0, f.from - timer)), r.pub, f.from)}</td><td class="num muted">${f.sector}</td><td>${f.enemy}</td><td class="num">${num(f.ours.rolled)}</td>${rateCells(f.ours, false)}<td class="num">${num(f.theirs.rolled)}</td>${rateCells(f.theirs, false)}</tr>`)}</tbody></table></div>`) : ""}`;
}
// ---------------------------------------------------------------------------------------------------------------
// The event book (eventbook.ts): the events with a choice, and folded below them those without
const PAID = [["scrap", "scrap", "scrap"], ["fuel", "fuel", "fuel"], ["missiles", "missile", "missiles"],
    ["drones", "drone part", "drone parts"], ["hull", "hull", "hull"]];
const paid = (gave) => PAID.filter(([k]) => gave[k]).map(([k, one, many]) => html `<span class="${gave[k] > 0 ? "plus" : "minus"}">${gave[k] > 0 ? "+" : "−"}${num(Math.abs(gave[k]))} ${Math.abs(gave[k]) === 1 ? one : many}</span>`);
const jumpsSaid = (n) => `${Math.abs(n)} ${Math.abs(n) === 1 ? "jump" : "jumps"}`;
function eventsPanel(r) {
    const all = r.events ?? [];
    if (!all.length)
        return html ``;
    const timer = /^\d{1,9}$/.test(r.meta.timer_start ?? "") ? Number(r.meta.timer_start) : 0;
    const chose = all.filter((e) => e.steps.some((s) => s.chosen !== null)), rest = all.filter((e) => !chose.includes(e));
    const sums = {}, says = all.some((e) => e.gave);
    for (const e of all)
        for (const [k, n] of Object.entries(e.gave ?? {}))
            sums[k] = (sums[k] ?? 0) + n;
    const came = (e) => {
        const g = e.gave ?? {}, sums = paid(g);
        return [
            ...e.lines.map((l) => (l.group === "fights" ? html `${l.what}${l.more && l.cls === "bad" ? html ` <span class="muted">${l.more}</span>` : ""}`
                : html `<span class="tag ${l.cls}">${l.tag}</span> ${l.what}`)),
            ...(sums.length ? [html `${sums.map((x, i) => html `${i ? ", " : ""}${x}`)}`] : []),
            ...(g.fleet ? [html `The Rebel fleet ${g.fleet > 0 ? "gains" : "loses"} ${jumpsSaid(g.fleet)}`] : []),
            ...(g.quest ? [html `A quest`] : []), ...(g.map ? [html `The sector's map`] : []), ...(e.store ? [html `A store`] : []),
        ];
    };
    const table = (xs) => html `<div class="scroll${xs.length > 6 ? " tall" : ""}"><table class="list book"><thead><tr><th class="num">Time</th><th class="num">Sector</th><th>Event</th><th>What came of it</th></tr></thead><tbody>
    ${xs.map((e) => html `<tr><td class="num muted">${momentLink(clock(Math.max(0, e.tick - timer)), r.pub, e.tick)}</td><td class="num muted">${e.sector}</td><td class="wrap">${e.steps.map((s) => html `${s.text ? html `<p class="muted"${s.name ? html ` title="In the game's data: ${s.name}"` : ""}>${s.text}</p>` : ""}${s.chosen === null ? "" : html `<p>→ <b>${s.chosen}</b></p>`}`)}</td><td class="wrap">${came(e).map((x) => html `<p>${x}</p>`)}</td></tr>`)}</tbody></table></div>`;
    return html `<p>${num(all.length)} ${all.length === 1 ? "event" : "events"}, ${num(chose.length)} with a choice.${says && paid(sums).length ? html ` With their fights they brought ${paid(sums).map((x, i) => html `${i ? ", " : ""}${x}`)}.` : ""}</p>
    ${chose.length ? table(chose) : ""}${rest.length ? fold(`${num(rest.length)} ${rest.length === 1 ? "event" : "events"} without a choice`, table(rest)) : ""}
    <p class="muted small">An event: all that happened at one beacon, up to the jump away. A long text is cut.${says ? "" : " What an event paid (scrap, fuel and so on) is in demos recorded since FTL: Rewind 0.73."}</p>`;
}
// ---------------------------------------------------------------------------------------------------------------
// The ship's systems
function systemsPanel(r) {
    const sys = r.s.systems, known = Object.keys(sys.start).length > 0;
    const start = known ? sys.start : null;
    const notes = {};
    for (const key of new Set([...Object.keys(sys.end), ...Object.keys(sys.start)])) {
        const ups = (sys.changes ?? []).filter((c) => c.system === key && c.level > 0), at = [...new Set(ups.map((c) => c.sector))];
        notes[key] = known ? `${sys.start[key] ? `, ${sys.start[key]} at the start` : at.length ? `, bought in sector ${at[0]}` : ", bought"}${at.length && sys.start[key] ? `, upgraded in sector ${at.join(", ")}` : ""}` : "";
    }
    const key = html `<p class="legend"><span><i class="lv start"></i>${known ? "at the start" : "level"}</span>${known ? html `<span><i class="lv up"></i>added in the run</span><span><i class="lv none"></i>not bought</span><span><b class="freshmark">new</b> a system the ship didn't start with</span>` : ""}</p>`;
    if (!sys.changes)
        return html `${systemsView(sys.end, start, notes)}${key}<p class="muted small">As the run ended. This demo's page doesn't know the levels sector by sector.</p>`;
    // (End first, the one shown first; then Start, then sector by sector.)
    const panes = [["End", systemsView(sys.end, start, notes), "As the run ended"], ["Start", systemsView(sys.start, start), r.s.part ? "As this demo began" : "As the run began"]];
    for (const x of r.s.sectors.slice(0, MAX_PANES - 2))
        panes.push([String(x.n), guarded(() => systemsView(levelsAfter(sys, x.n), start)), `As the ship left ${x.n === r.s.sectors.length ? "the last sector" : `sector ${x.n}`}`]);
    return html `${switched("systems", panes)}${key}`;
}
// ---------------------------------------------------------------------------------------------------------------
// Fights, stores, milestones
const ENDS = { destroyed: ["destroyed", "ok"], crew: ["crew killed", "ok"], fled: ["left by a jump", ""], escaped: ["got away", ""], peace: ["ended in peace", "info"], lost: ["run lost", "bad"] };
// (The moments, here and in the stores: once the demo's log was read, withMoments.)
const FIGHT_AT = "The run's time when the fight began.";
function enemyTable(r, xs, sector) {
    if (!xs.length)
        return html `<p class="muted">No fights.</p>`;
    const timed = xs.some((e) => e.at !== undefined);
    return html `<div class="scroll${xs.length > 12 ? " tall" : ""}"><table class="list"><thead><tr>${timed ? html `<th class="num" title="${FIGHT_AT}">Time</th>` : ""}${sector ? html `<th class="num">Sector</th>` : ""}<th>Enemy</th><th>End</th><th class="num">Hull lost</th><th class="num">Length</th></tr></thead><tbody>
    ${xs.map((e) => html `<tr>${timed ? html `<td class="num muted">${watchAt(r, e.at)}</td>` : ""}${sector ? html `<td class="num muted">${e.sector}</td>` : ""}<td>${enemyName(e.ship)}</td><td><span class="tag ${ENDS[e.how][1]}">${ENDS[e.how][0]}</span></td><td class="num ${e.hull ? "minus" : ""}">${e.hull || "–"}</td><td class="num">${clock(e.ticks)}</td></tr>`)}
  </tbody></table></div>`;
}
// (Before 0.72: when each fight began, and how long it was.)
function foughtTable(r, xs) {
    return html `<h3>Every fight</h3><div class="scroll${xs.length > 12 ? " tall" : ""}"><table class="list"><thead><tr><th class="num" title="${FIGHT_AT}">Time</th><th>Sector</th><th class="num">Length</th></tr></thead><tbody>
    ${xs.map((f) => html `<tr><td class="num muted">${watchAt(r, f.at)}</td><td>${f.sector} ${sectorTitle(f.sector, r.s.sectors.find((x) => x.n === f.sector)?.type)}</td><td class="num">${clock(f.ticks)}</td></tr>`)}
  </tbody></table></div>`;
}
function fightsPanel(r) {
    const { s } = r, enemies = s.enemies;
    if (enemies?.length) {
        const ends = Object.keys(ENDS).map((k) => [enemies.filter((e) => e.how === k).length, ENDS[k][0]]).filter(([n]) => n);
        const worst = enemies.slice().sort((a, b) => b.hull - a.hull)[0], longest = enemies.slice().sort((a, b) => b.ticks - a.ticks)[0];
        const when = (e) => (e.at === undefined ? "" : html ` at ${watchAt(r, e.at)}`);
        const said = html `<p>${enemies.length} fights: ${ends.map(([n, w]) => `${n} ${w}`).join(", ")}.${worst.hull ? html ` The costliest: ${enemyName(worst.ship)} in sector ${worst.sector}${when(worst)}, ${worst.hull} hull.` : ""} The longest: ${enemyName(longest.ship)} in sector ${longest.sector}${when(longest)}, ${clock(longest.ticks)}.</p>`;
        return perSector("fights", s, html `${said}${enemyTable(r, enemies, true)}`, (x) => enemyTable(r, enemies.filter((e) => e.sector === x.n), false));
    }
    // (Before 0.72 a demo doesn't name its enemies: hull and fights per sector are what it has.)
    const xs = s.sectors.filter((x) => x.damage !== undefined && x.fights !== undefined);
    if (!xs.length)
        return html ``;
    const worst = xs.reduce((a, b) => (b.damage > a.damage ? b : a));
    return html `${rows("Hull lost per fight in each sector", xs.map((x) => ({ label: `${x.n} ${sectorTitle(x.n, x.type)}`, value: x.fights ? x.damage / x.fights : 0, cls: "s7", note: `${x.damage} in ${x.fights}`,
        title: `${sectorTitle(x.n, x.type)}: ${x.damage} hull lost in ${x.fights} fights` })), { names: 190, notes: 60, fmt: (v) => v.toFixed(1), none: "No hull was lost." })}
    <p class="muted small">Hull points lost per fight. Demos of FTL: Rewind 0.72 on name every enemy.</p>${s.fought?.length ? foughtTable(r, s.fought) : ""}`;
}
function storesPanel(r) {
    const offers = r.s.offers, stores = [...new Set(offers.map((o) => o.store))];
    if (!offers.length)
        return html `<p class="muted">No store was visited.</p>`;
    const name = (o) => (o.kind === "crew" ? speciesName(o.name) : itemName(`${o.kind} ${o.name}`));
    const taken = offers.filter((o) => o.taken);
    return html `<p>${stores.length} ${stores.length === 1 ? "store" : "stores"} with ${offers.length} things: ${taken.length} taken for ${num(sum(taken.map((o) => o.price)))} scrap.</p>
    <div class="stores">${stores.map((n) => {
        const own = offers.filter((o) => o.store === n), sector = own[0].sector, x = r.s.sectors.find((y) => y.n === sector);
        return html `<div class="store"><h3>${sector} ${sectorTitle(sector, x?.type)}${own[0].at === undefined ? "" : html ` <span class="at">${watchAt(r, own[0].at)}</span>`}</h3><ul class="plain">${own.map((o) => html `<li class="${o.taken ? "taken" : "muted"}"><span>${o.taken ? "✓ " : ""}${name(o)}</span><span class="num">${o.price}</span></li>`)}</ul></div>`;
    })}</div><p class="muted small">What each store had for sale as it was opened, and what was bought (✓). Fuel, missiles, drone parts and repairs aren't listed.</p>`;
}
function milestonesPanel(r) {
    const own = milestonesOf(r.s.systems), wins = r.cmp?.milestones ?? {}, known = !!r.s.systems?.changes;
    const list = MILESTONES.filter(([k]) => own[k] || wins[k]);
    const pace = r.s.sectors.map((x) => ({ x, win: r.cmp?.wins.find((y) => y.n === x.n)?.time ?? null }));
    return html `${known && list.length ? html `<div class="scroll"><table class="list"><thead><tr><th>Milestone</th><th class="num">Sector</th><th class="num">Time</th>${Object.keys(wins).length ? html `<th class="num">Wins: sector</th><th class="num">Wins: time</th>` : ""}</tr></thead><tbody>
      ${list.map(([k, label]) => html `<tr><td>${label}</td><td class="num">${own[k]?.sector ?? (r.s.part ? "–" : "not reached")}</td><td class="num">${own[k] ? watchAt(r, own[k].at) : "–"}</td>${Object.keys(wins).length ? html `<td class="num muted">${wins[k] ? num(wins[k].sector, wins[k].sector % 1 ? 1 : 0) : "–"}</td><td class="num muted">${wins[k] ? clock(wins[k].at) : "–"}</td>` : ""}</tr>`)}</tbody></table></div>` : ""}
    ${pace.some((p) => p.win !== null) ? html `<h3>Pace against wins on ${r.cmp.level}</h3>${rows("Time in each sector", pace.map(({ x, win }) => ({ label: `${x.n} ${sectorTitle(x.n, x.type)}`, value: x.time ?? null, mark: win, cls: "s1", at: watchAt(r, x.at),
        note: win && x.time ? `${x.time > win ? "+" : "−"}${shortTime(Math.abs(x.time - win))}` : "", title: `${sectorTitle(x.n, x.type)}: ${clock(x.time)}${win ? `, wins ${clock(win)}` : ""}` })), { names: 240, notes: 70, ats: 52, fmt: shortTime })}
      <p class="muted small">At the left: when it reached the sector. Bars: this run's time in it. The line: the mean of won runs${noteMark()}. At the right: how much longer or shorter.</p>` : ""}
    ${r.cmp && (Object.keys(wins).length || pace.some((p) => p.win !== null)) ? versus(r.cmp, `the won runs of every ship on ${r.cmp.level}: when they reached each milestone, and their time in each sector.`) : ""}${!(known && list.length) && !pace.some((p) => p.win !== null) ? html `<p class="muted">${r.cmp ? "Nothing to compare here: the numbers have no won runs." : "This demo's page doesn't know the run's milestones."}</p>` : ""}`;
}
// ---------------------------------------------------------------------------------------------------------------
// The log, and the ship at the end
// The kinds of line a whole log has, each to be switched off (by the page's script: page-kinds.ts).
function logPanel(r) {
    const { s, log } = r;
    const linesOf = log ?? itemLines(s.items), has = (g) => linesOf.some((l) => l.group === g);
    const chips = log ? html `<div class="chips logkinds" hidden>${Object.keys(GROUPS).filter(has).map((g) => html `<button type="button" class="chip on" data-group="${g}">${GROUPS[g]}</button>`)}</div>` : "";
    const said = totals(s.items);
    // (The page's script reads the whole log from the demo at once and draws it here: page-log.ts. This line shows while it
    // does. Without scripts: what META has.)
    const full = r.full && !log ? html `<p class="fulllog" data-demo="${r.full.url}"${r.full.again ? html ` data-log="${r.full.again}"` : ""} data-watch="${r.pub ?? ""}" hidden><span class="muted small">Reading the full log from the demo (${fileSize(r.full.bytes)}) …</span>
    <button type="button" class="small" hidden>Try again</button></p>` : "";
    return html `${full}${said ? html `<p>${said}.</p>` : ""}${chips}${perSector("log", s, logTable(linesOf, { pub: r.pub }), (x) => logTable(linesOf.filter((l) => l.sector === x.n), { pub: r.pub, sector: false }))}`;
}
function endPanel(r) {
    const m = r.meta;
    const list = (k) => (m[k] ?? "").split(",").filter(Boolean).slice(0, 100).map((x) => x.slice(0, 80));
    const items = (k) => (list(k).length ? list(k).map((x) => html `<span class="tag big" title="${x}">${itemName(x)}</span> `) : html `<span class="muted">none</span>`);
    const counts = new Map();
    for (const c of list("crew"))
        counts.set(c, (counts.get(c) ?? 0) + 1);
    // (What it held during the run and has no more at the end.)
    const now = new Set(["weapons", "drones", "augments", "cargo"].flatMap((k) => list(k).map(itemBare)));
    const gone = list("equipment").filter((x) => !now.has(itemBare(x)));
    return html `<table class="kv plain"><tbody>
      <tr><th>Hull</th><td>${m.hull ?? "?"} of ${m.hull_max ?? "?"}</td></tr>
      <tr><th>Supplies</th><td>${m.scrap ?? "?"} scrap · ${m.fuel ?? "?"} fuel · ${m.missiles ?? "?"} missiles · ${m.drone_parts ?? "?"} drone parts</td></tr>
      <tr><th>Weapons</th><td>${items("weapons")}</td></tr>
      <tr><th>Drones</th><td>${items("drones")}</td></tr>
      <tr><th>Augments</th><td>${items("augments")}</td></tr>
      ${list("cargo").length ? html `<tr><th>Cargo</th><td>${items("cargo")}</td></tr>` : ""}
      <tr><th>Crew</th><td>${counts.size ? [...counts].map(([sp, k]) => html `<span class="tag big">${k > 1 ? `${k} × ` : ""}${speciesName(sp)}</span> `) : html `<span class="muted">none</span>`}</td></tr>
      ${gone.length ? html `<tr><th>Held before, gone</th><td>${gone.map((x) => html `<span class="tag big" title="${x}">${itemName(x)}</span> `)}</td></tr>` : ""}
    </tbody></table>`;
}
// ---------------------------------------------------------------------------------------------------------------
// How a lost run ended, as a phrase: "Ship destroyed by the Rebel Flagship, phase 2".
function howLost(s, sector) {
    const e = s.end;
    if (!e)
        return null;
    const how = e.death ?? (sector === 8 ? "base" : "unknown");
    if (how === "unknown")
        return null;
    return `${HOW[how]}${e.killer ? ` by ${/^(BOSS|ARTILLERY)/.test(e.killer) ? "the " : ""}${enemyName(e.killer)}` : ""}${e.flagship_phase ? `, phase ${e.flagship_phase}` : ""}`;
}
// The notes at the page's end, which every box that compares leads to: whose numbers the run is compared with, where
// they come from, and how they are read.
const COUNTED = { score: "score", ships_defeated: "ships defeated", beacons_explored: "beacons explored", scrap_collected: "scrap collected", scrap_rewards: "scrap in rewards", beacons: "jumps", fights: "fights",
    stores: "stores", events: "events", dives: "dives", scrap_spent: "scrap spent in stores", scrap_out: "scrap spent", scrap_sold: "scrap from sales", crew_gained: "crew gained", crew_lost: "crew lost", crew_dismissed: "crew dismissed",
    hull_damage: "hull lost", hull_repaired: "hull repaired", hull_low: "lowest hull", paused_fight: "time paused in fights", paused_calm: "time paused outside", play_ticks: "play time" };
// The page's second footnote: the mean rewards a sector's scrap is counted in, sector by sector, and their source. On
// every page that has a sector's scrap, compared or not.
function rewardsPanel(r) {
    const unit = unitOf(r), level = DIFFICULTIES[r.difficulty], ns = [1, 2, 3, 4, 5, 6, 7, 8];
    if (!level || !r.s.sectors.some((x) => typeof x.scrap === "number" && unit(x.n)))
        return html ``;
    return panel("Mean rewards for each sector", html `
    <p><b class="fnmark">[${rewardsNo(r.cmp)}]</b> What a medium scrap reward pays on average in a sector of each number on ${level}: the middle of its range.
      A sector's scrap divided by it is the sector's scrap <b>in rewards</b>.</p>
    <div class="scroll"><table class="list versus"><thead><tr><th>Sector</th>${ns.map((n) => html `<th class="num">${n}</th>`)}</tr></thead>
      <tbody><tr><td>Mean reward</td>${ns.map((n) => { const u = unit(n); return html `<td class="num"${u ? html ` title="A medium scrap reward pays ${num(u, 1)} scrap on average in sector ${n} on ${level}."` : ""}>${u ? num(u, 1) : "–"}</td>`; })}</tr></tbody></table></div>
    ${r.cmp?.rewards ? html `<p class="muted small">As <b>${r.cmp.source?.name || "the numbers"}</b>${noteMark()} have them.</p>`
        : r.docs && !r.credits ? html `<p class="muted small">These are FTL's own numbers, not players': <a href="${r.docs}">how the sector numbers are made</a>, and where they come from.</p>`
            : html `<p class="muted small">Source: <a href="${rewardsUrl(r.difficulty)}" target="_blank" rel="noopener noreferrer">Mike Hopley's FTL rewards</a>, based on Hexagon's findings in the game's code.${r.credits ? html ` Counting a sector's scrap in medium rewards is the method of <a href="${METHOD_URL}" target="_blank" rel="noopener noreferrer">MxSadie4's sector data</a> on r/ftlgame.` : ""}${r.docs ? html ` These are FTL's own numbers, not players': <a href="${r.docs}" target="_blank" rel="noopener noreferrer">how the sector numbers are made</a>.` : ""}</p>`}`, { id: "mean-rewards" });
}
function comparedPanel(c, result) {
    const src = c?.source;
    if (!c || !src)
        return html ``;
    const ended = result === "victory" ? "wins" : "losses";
    const held = [...new Set([c.likeShip, c.likeAll].flatMap((l) => Object.entries(l?.values ?? {}).filter(([k, v]) => v !== null && Object.hasOwn(COUNTED, k)).map(([k]) => COUNTED[k])))];
    const per = ["scrap", "hull", "time", "damage"].filter((k) => [...c.byShip, ...c.byAll].some((x) => x[k] !== null))
        .map((k) => ({ scrap: "scrap collected", hull: "hull left", time: "time", damage: "hull lost" })[k]);
    const kindList = Object.values(c.kinds).sort((a, b) => b.pay - a.pay);
    return panel("Compared with", html `
    <p><b class="fnmark">[2]</b> <b>${src.name || "Numbers without a name"}</b>${src.about ? html `: ${src.about}` : ""}</p>
    ${src.picked ? html `<p class="muted small">Picked in the game: <b>${src.picked}</b>, which have nothing for a run on ${c.level}. This run is compared with these instead.</p>` : ""}
    ${src.sources.length ? html `<h3>Where the numbers come from</h3>
      <ul class="plain sources">${src.sources.map((x) => html `<li><a href="${x.url}" target="_blank" rel="noopener noreferrer">${x.label}</a><span class="muted small break">${x.url}</span></li>`)}</ul>` : ""}
    <h3>How they are read</h3>
    <ul class="read">
      ${c.runs ? html `<li>A <b>mean</b> is the average of the runs that ended as this one did (${ended} on ${c.level}).
        Runs of another difficulty are never counted.${compares(c) ? "" : html ` <b>These numbers have too few such runs: nothing is compared.</b>`}</li>`
        : html `<li>These numbers are FTL's scrap rewards, not runs: no number of the run has a mean.</li>`}
      <li><b>In rewards</b>: a sector's scrap compared to mean rewards for each sector${rewardsMark(c)}${c.rewards ? ", which these numbers bring themselves" : ""}. Deeper sectors pay more: only in rewards do sectors compare.</li>
      ${kindList.length ? html `<li>A sector is compared with <b>sectors of the same kind</b> only, by their median.</li>` : ""}
      <li>+ and − say how far this run is from a number: green where that is better, red where it is worse.</li>
    </ul>
    ${kindList.length ? fold(`The kinds of sector on ${c.level}`, html `<table class="list versus"><thead><tr><th>Kind of sector</th><th class="num" title="How many sectors of this kind the numbers have.">Sectors</th><th class="num" title="The median of those sectors' scrap in medium rewards. Half of them gave more. Half gave less.">In rewards</th></tr></thead><tbody>
      ${kindList.map((k) => html `<tr title="${k.name}: the median of ${num(k.sectors)} sectors is ${num(k.pay, 2)} medium rewards."><td>${k.name}</td><td class="num muted">${num(k.sectors)}</td><td class="num">${num(k.pay, 2)}</td></tr>`)}</tbody></table>`) : ""}
    ${src.file ? html `<p class="muted small">From the file <b>${src.file}</b> in the folder "means" of FTL: Rewind. The file can be changed with a spreadsheet or a text editor, and REPORT in the game offers every file in that folder.</p>` : ""}
    ${src.problems.length ? html `<p class="muted small">Not understood in the file: ${src.problems.slice(0, 5).join("; ")}${src.problems.length > 5 ? "; and more" : ""}.</p>` : ""}`, { id: "compared" });
}
// The run's boxes, in order. A box that can't be drawn says so in its place; one without anything to show is left out.
function runView(r) {
    const { s } = r, meta = r.meta, summed = meta.summary === "1";
    // (A box that can compare has its switch on its frame, and compares with the player's runs only if its own switch
    // says so: `of` is the run as that box sees it.)
    const vs = (id) => (id ? r.vs?.[id] ?? null : null), of = (id) => (vs(id) && !vs(id).player ? { ...r, cmp: null } : r);
    const box = (title, shown, draw, o = {}) => {
        const v = vs(o.id);
        return shown ? panel(title, guarded(() => html `${(v?.bar ?? "")}${draw()}`), v ? { ...o, cls: [o.cls, v.cls].filter(Boolean).join(" ") } : o) : "";
    };
    // (A box made from the demo itself: where the page has only META yet, its place, which page-log.ts fills.)
    const late = (title, id, known, draw) => (known ? box(title, true, draw, { id }) : r.full && !r.log ? html `<div class="panel" id="${id}" data-title="${title}" hidden></div>` : "");
    return html `
    ${box("The run in numbers", true, () => html `${numbers(of("numbers"))}${comparedWith(of("numbers"))}`, { id: "numbers" })}
    ${late("Highlights", "highlights", r.battles?.moments.length, () => highlightsPanel(r))}
    ${box("Sector by sector", s.sectors.length, () => sectorPanel(of("sectors")), { id: "sectors" })}
    ${box("Kinds of sector", r.yards?.length && s.sectors.some((x) => typeof x.scrap === "number"), () => kindsPanel(of("kinds")), { id: "kinds" })}
    ${box("Ship systems", s.systems, () => systemsPanel(r), { id: "systems" })}
    ${box("Where the scrap went", s.sectors.some((x) => x.spent), () => budget(r), { id: "scrap" })}
    ${late("Where the time went", "time", r.pace, () => timePanel(r))}
    <div class="dash">
      ${box("Fights", s.enemies?.length || s.sectors.some((x) => x.damage !== undefined && x.fights !== undefined), () => fightsPanel(r), { id: "fights" })}
      ${box("Milestones and pace", (s.systems?.changes && Object.keys(milestonesOf(s.systems)).length) || r.cmp?.wins.length || vs("milestones"), () => milestonesPanel(of("milestones")), { id: "milestones" })}
    </div>
    ${late("Hits and damage", "hits", r.battles && r.battles.weapons.length + r.battles.incoming.length, () => hitsPanel(r))}
    ${late("Event book", "events", r.events?.length, () => eventsPanel(r))}
    ${box("Stores", s.offers, () => storesPanel(r), { id: "stores" })}
    ${late("Hands on the keys", "hands", r.pace?.hands, () => handsPanel(r))}
    ${box(r.log ? "Log" : "What came and went", r.log?.length || s.items.length || r.full, () => logPanel(r), { id: "log" })}
    ${box("The ship at the end", summed, () => endPanel(r), { id: "end" })}
    ${guarded(() => rewardsPanel(r))}
    ${guarded(() => comparedPanel(r.cmp, r.result))}`;
}
// (ISO 8601 to the minute, as the dates everywhere: 2026-12-17 10:05 UTC.)
const when = (iso) => (iso ? `${iso.slice(0, 10)} ${iso.slice(11, 16)} UTC` : null);
// (Rows as wide as the table, which has two columns where there is room.)
const WIDE = new Set(["Comment", "SHA-256", "Mods", "Game file", "Demo", "Goes on from"]);
// (bare: without the technical rows.)
function factsView(f, also = {}) {
    const shown = (xs) => xs.filter((x) => x !== null && x[1] !== null && x[1] !== undefined && x[1] !== "");
    const table = (xs) => html `<table class="kv"><tbody>${xs.map(([k, v]) => html `<tr${WIDE.has(k) ? html ` class="wide"` : ""}><th>${k}</th><td>${v}</td></tr>`)}</tbody></table>`;
    const open = shown([...(also.first ?? []), ["Player", f.player], ["Ship", f.ship], ["Difficulty", DIFFICULTIES[f.difficulty] ?? "?"], ["Result", f.result], ["Sector", f.sector], ["Score", f.score === null ? null : num(f.score)],
        ["Play time", f.time], ["Seed", f.seed ? html `<span class="seed">${f.seed}</span>` : null], ["Played", when(f.played)], ...(also.open ?? []), ["Comment", f.comment ? html `<span class="said">${f.comment}</span>` : null]]);
    const more = shown([["Demo length", f.length === null ? null : ticks(f.length)], ["Advanced Edition", f.advanced ? "on" : "off"], ["Paused", f.paused], ["Sessions", f.sessions], ["Restarts", f.restarts || null],
        ["Speed keys", f.speed ? "used" : null], f.code ? [f.code[0], html `<code>${f.code[1]}</code>`] : null, ["Rules", f.rules], ["Mods", f.mods], ...(also.more ?? [])]);
    const technical = shown([["Rewind build", f.build], ["Game", f.game], ["Platform", f.platform], ["Game file", f.gameFile], ["File", f.size === null ? null : `${(f.size / 1024).toFixed(1)} KiB`],
        ["SHA-256", f.sha256 ? html `<code class="break">${f.sha256}</code>` : null], ...(also.technical ?? [])]);
    return html `<div class="facts">${table(open)}${more.length ? fold("More", table(more)) : ""}${technical.length && !also.bare ? fold("Technical", table(technical)) : ""}</div>`;
}
return { SPENT_LABEL, SPENT_CLS, HOW, howLost, runView, factsView };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const runLegacyModule = (() => {
const { html, guarded, num, ticks } = markupModule;
const { bars, lines, stacked, legend } = chartsModule;
const { SPENT_KINDS } = runsumModule;
const { itemName, speciesName, sectorTitle } = namesModule;
const { DIFFICULTIES, shipLabel } = shipsModule;
const { itemLines } = runlogModule;
const { SPENT_LABEL, SPENT_CLS, HOW } = runModule;
const { notesPanel } = notesModule;
// A run as FTL: Rewind's demo site drew it before 0.72: one table of the run's facts, the summary's numbers, a chart or two
// and plain tables (the sectors, the upgrades, what came and went, the ship at the end). A report can be made this way
// still (REPORT's "Legacy report" in the game): it compares with nothing and takes none of a report's other choices.
// Nothing here needs the server.
const whole = (x) => num(x);
function card(value, label) {
    return value === null || value === undefined ? html `` : html `<div><b>${num(value)}</b>${label}</div>`;
}
// The run's scrap and hull sector by sector, and what the scrap was spent on.
function sectorCharts(s) {
    const sectors = s.sectors;
    if (!sectors.some((x) => x.scrap !== undefined))
        return html ``;
    const labels = sectors.map((x) => String(x.n));
    const sum = (vals) => { let t = 0; return vals.map((v) => (v === null ? null : (t += v))); };
    const own = sectors.map((x) => x.scrap ?? null);
    const kinds = SPENT_KINDS.filter((k) => sectors.some((x) => (x.spent?.[k] ?? 0) > 0));
    const hasHull = sectors.some((x) => x.hull !== undefined), hasLost = sectors.some((x) => x.damage !== undefined);
    return html `<div class="dash">
    ${hasHull ? html `<div><h3>Hull per sector</h3>
      ${lines("Hull as each sector was left", labels, [{ name: "this run", cls: "l1", values: sectors.map((x) => x.hull ?? null) }], { w: 480, fmt: whole })}
      <p class="muted small">Hull points as the ship left each sector (the last: as the run ended).</p></div>` : ""}
    ${hasHull && hasLost ? html `<div><h3>Hull lost and repaired</h3>
      ${bars("Hull lost and repaired per sector", labels, [{ name: "lost", cls: "s7", values: sectors.map((x) => x.damage ?? null) }, { name: "repaired", cls: "s3", values: sectors.map((x) => x.repaired ?? null) }], { w: 480, fmt: whole })}
      ${legend([{ name: "hull lost", cls: "s7" }, { name: "hull repaired", cls: "s3" }])}
      <p class="muted small">Hull points lost and won back in each sector: at stores, by events, by repair drones.</p></div>` : ""}
    <div><h3>Scrap per sector</h3>
      ${bars("Scrap collected per sector", labels, [{ name: "this run", cls: "s1", values: own }], { w: 480, fmt: whole })}
      <p class="muted small">FTL's scrap collected in each sector (stores and sales don't count).</p></div>
    <div><h3>Scrap over the run</h3>
      ${lines("Scrap collected so far, by sector", labels, [{ name: "this run", cls: "l1", values: sum(own) }], { w: 480, fmt: whole })}
      <p class="muted small">Scrap collected up to the end of each sector.</p></div>
    ${kinds.length ? html `<div class="wide"><h3>Spent per sector</h3>
      ${stacked("Scrap spent per sector", labels, kinds.map((k) => ({ name: SPENT_LABEL[k], cls: SPENT_CLS[k], values: sectors.map((x) => x.spent?.[k] ?? 0) })), { w: 760, h: 200, fmt: whole })}
      ${legend(kinds.map((k) => ({ name: SPENT_LABEL[k], cls: SPENT_CLS[k] })))}</div>` : ""}
  </div>`;
}
// The ship as the run's last tick left it (META).
function endPanel(m) {
    const list = (k) => (m[k] ?? "").split(",").filter(Boolean).slice(0, 100).map((x) => x.slice(0, 80));
    const items = (k) => (list(k).length ? list(k).map((x) => html `<span class="tag" title="${x}">${itemName(x)}</span> `) : html `<span class="muted">none</span>`);
    const systems = list("systems").map((x) => x.split("="));
    const counts = new Map();
    for (const c of list("crew"))
        counts.set(c, (counts.get(c) ?? 0) + 1);
    return html `<h3>The ship at the end</h3>
    <table class="kv"><tbody>
      <tr><th>Hull</th><td>${m.hull ?? "?"} / ${m.hull_max ?? "?"}</td></tr>
      <tr><th>Supplies</th><td>${m.scrap ?? "?"} scrap · ${m.fuel ?? "?"} fuel · ${m.missiles ?? "?"} missiles · ${m.drone_parts ?? "?"} drone parts</td></tr>
      <tr><th>Reactor</th><td>${m.reactor ?? "?"}</td></tr>
      <tr><th>Systems</th><td>${systems.map(([k, lv]) => html `<span class="tag">${itemName(`system ${k}`).replace(" (system)", "")} ${lv}</span> `)}</td></tr>
      <tr><th>Weapons</th><td>${items("weapons")}</td></tr>
      <tr><th>Drones</th><td>${items("drones")}</td></tr>
      <tr><th>Augments</th><td>${items("augments")}</td></tr>
      ${list("cargo").length ? html `<tr><th>Cargo</th><td>${items("cargo")}</td></tr>` : ""}
      <tr><th>Crew</th><td>${[...counts].map(([sp, k]) => html `<span class="tag">${k > 1 ? `${k} × ` : ""}${speciesName(sp)}</span> `)}</td></tr>
      <tr><th>Held during the run</th><td>${items("equipment")}</td></tr>
    </tbody></table>`;
}
function summaryPanel(r, s) {
    const m = r.meta, e = s.end, fromMeta = m.summary === "1", sectors = s.sectors;
    const typed = sectors.some((x) => x.type), perSector = sectors.some((x) => x.spent || x.jumps !== undefined), dived = sectors.some((x) => x.dives !== undefined);
    const upgrades = Object.entries(s.upgrades).sort((a, b) => b[1] - a[1]).slice(0, 40);
    const came = itemLines(s.items);
    return html `<div class="panel">
    <h2 class="tab">Run summary</h2>
    <div class="cards">
      ${card(e?.ships_defeated, "ships defeated")}${card(e?.beacons_explored, "beacons explored")}${card(e?.scrap_collected, "scrap collected")}${card(e?.crew_hired, "crew hired")}
      ${card(s.beacons, "jumps")}${card(s.fights, "fights")}${card(s.stores, "stores")}${card(s.events, "events")}${card(s.scrap_spent, "scrap spent")}${card(s.scrap_sold, "scrap from sales")}
      ${card(s.crew_gained, "crew gained")}${card(s.crew_lost, s.crew_dismissed === undefined && s.crew_lost > 0 ? "crew lost or dismissed" : "crew lost")}${card(s.crew_dismissed, "crew dismissed")}${card(s.dives?.dives, "dives")}
      ${card(s.hull?.killsHull, "ships destroyed")}${card(s.hull?.killsCrew, "crews killed")}${card(s.hull?.damage, "hull lost")}${card(s.hull?.repaired, "hull repaired")}
    </div>
    ${s.dives?.dives ? html `<p>Dives into the rebels' beacons: ${s.dives.won} won, ${s.dives.fled} fled, ${s.dives.lost} lost${s.dives.streak > 1 ? `; at most ${s.dives.streak} in a row` : ""}.</p>` : ""}
    ${r.result === "defeat" && fromMeta ? html `<p>${HOW[e?.death ?? (r.sector === 8 ? "base" : "unknown")]}${e?.killer ? html ` by <span title="${e.killer}">${itemName(e.killer)}</span>` : ""}${e?.flagship_phase ? `, the flagship in phase ${e.flagship_phase}` : ""}.</p>` : ""}
    ${guarded(() => sectorCharts(s))}
    <div class="dash">
      <div class="${perSector ? "wide" : ""}"><h3>Sectors</h3><div class="scroll"><table class="list"><thead><tr><th>Sector</th>${typed ? html `<th>Type</th>` : ""}<th class="num">Reached at</th><th class="num">Time in it</th>${typed ? html `<th class="num">Scrap</th>` : ""}
        ${perSector ? html `<th class="num">Spent</th><th class="num">Jumps</th><th class="num">Fights</th>` : ""}${dived ? html `<th class="num">Dives</th>` : ""}</tr></thead><tbody>
        ${sectors.map((x) => html `<tr><td>${x.n}</td>${typed ? html `<td>${x.type ? sectorTitle(x.n, x.type) : "–"}</td>` : ""}<td class="num">${ticks(x.at)}</td>
          <td class="num">${ticks(x.time ?? null)}</td>${typed ? html `<td class="num">${x.scrap ?? "–"}</td>` : ""}
          ${perSector ? html `<td class="num">${x.spent ? Object.values(x.spent).reduce((a, b) => a + (b ?? 0), 0) : "–"}</td><td class="num">${x.jumps ?? "–"}</td><td class="num">${x.fights ?? "–"}</td>` : ""}${dived ? html `<td class="num">${x.dives ?? "–"}</td>` : ""}</tr>`)}
      </tbody></table></div></div>
      <div><h3>Upgrades</h3>${upgrades.length ? html `<table class="list"><tbody>${upgrades.map(([k, lv]) => html `<tr><td>${itemName(`system ${k}`).replace(" (system)", "")}</td><td class="num">to ${lv}</td></tr>`)}</tbody></table>` : html `<p class="muted">None.</p>`}</div>
    </div>
    ${came.length ? html `<h3>What came and went</h3><div class="scroll"><table class="list"><thead><tr><th>Sector</th><th></th><th>Type</th><th>What</th><th class="num">Scrap</th></tr></thead><tbody>
      ${came.map((l) => html `<tr><td>${l.sector}</td><td><span class="tag ${l.cls}">${l.tag}</span></td><td class="muted">${l.type}</td><td>${l.what}${l.more ? html ` <span class="muted">${l.more}</span>` : ""}</td>
        <td class="num">${l.scrap ? num(Math.abs(l.scrap)) : ""}</td></tr>`)}</tbody></table></div>` : ""}
    ${fromMeta ? guarded(() => endPanel(m)) : ""}
    <p class="muted small">${fromMeta ? "From the summary Rewind wrote into the demo." : "Read from the demo's markers and log. The run's starting weapons, crew and system levels aren't listed: the log records changes."}</p>
  </div>`;
}
function legacyView(r) {
    const m = r.meta, head = r.head, int = (k) => (/^-?\d{1,12}$/.test(m[k] ?? "") ? Number(m[k]) : null);
    const modded = !!head.data && head.data !== "vanilla";
    const before = int("timer_before") ?? 0, away = Math.max(0, (int("timer_away") ?? 0) - before);
    const timeNotes = [...(before ? [`${ticks(before)} of it before this demo`] : []), ...(away >= 60 ? [`${ticks(away)} of it between sessions, which the demo leaves out`] : [])];
    const when = (iso) => (iso ? `${iso.slice(0, 10)} ${iso.slice(11, 16)} UTC` : null);
    const rows = [
        ["Name", m.player || "–"],
        ["Ship", html `${shipLabel(m.ship)}${m.ship_name ? html ` <span class="muted">“${m.ship_name}”</span>` : ""}`],
        ["Difficulty", DIFFICULTIES[r.difficulty] ?? "?"], ["Advanced Edition", m.advanced_edition === "1" ? "on" : "off"],
        ["Result", html `<span class="res ${r.result}">${r.result}</span>`], ["Sector reached", r.sector ?? "–"], ["Score", int("score") ?? "–"],
        ["Play time (speedrun)", html `${ticks(r.play)}${timeNotes.length ? html ` <span class="muted">(${timeNotes.join("; ")})</span>` : ""}`],
        ["Demo length", ticks(int("ticks"))],
        ...(m.continues ? [["Goes on from", m.continues]] : []),
        ["Paused", m.paused === "1" || int("pauses") ? `yes (${int("pauses") ?? "?"} times)` : "no"], ["Sessions", int("sessions") ?? "–"], ["Restarts", int("restarts") ?? 0],
        ["Seed", m.run_seed || "–"],
        ...(m.speedhack === "1" ? [["Speed keys", "used"]] : []),
        ...(m.cycle_code ? [["Run code", html `<code>${m.cycle_code}</code>`]] : []),
        ["Played", when(m.start) ? `${when(m.start)}${when(m.end) ? ` to ${when(m.end)}` : ""}` : "–"],
        ["Rewind build", head.build ? html `${head.rewind ?? "?"} <span class="muted">(${head.build})</span>` : head.rewind ?? "?"],
        ["Game", head.game ?? "–"], ["Platform", head.platform ?? "–"],
        ...(head.data ? [["Rules", modded ? "Modded" : "Vanilla"]] : []),
        ...(m.game_file ? [["Game file", html `${m.game_file}${m.game_file_sha ? html ` <span class="muted">(SHA-256 ${m.game_file_sha})</span>` : ""}`]] : []),
        ...(m.game_file && m.game_mods ? [["Mods", m.game_mods]] : []),
        ["File", html `${(r.size / 1024).toFixed(1)} KiB, SHA-256 <span class="break">${r.sha256}</span>`],
    ];
    return html `<table class="kv"><tbody>${rows.map(([k, v]) => html `<tr><th>${k}</th><td>${v}</td></tr>`)}</tbody></table>
    ${m.comment ? html `<h2>Comment</h2><p class="comment said">${m.comment}</p>` : ""}
    ${notesPanel(m, "", false, { moments: r.moments, sectors: r.s?.sectors })}
    ${r.s ? guarded(() => summaryPanel(r, r.s)) : html `<p class="muted">The demo has no time line.</p>`}`;
}
return { legacyView };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const eventbookModule = (() => {
const { L, M, countTo, lastRun } = runsumModule;
const { logLines, told, goesOn } = runlogModule;
// A run's event book: every event it met, in order, with what was chosen and what came of it. Put together from the demo's
// log alone (LOGS): the boxes answered (`choice`), which event of the game's each box was and what it paid (`gave`, since
// 0.73), and the fights, crew and things that came or went before the next beacon. page-log.ts draws it on a run's page;
// a report has it drawn.
// (Far more than a run can have: a demo made to be large stops here.)
const MAX_EVENTS = 1000, MAX_STEPS = 100;
function bookOf(allMarks, allLog, sectors) {
    const { marks, log } = lastRun(allMarks, allLog);
    const jumps = marks.filter((m) => m.kind === M.beacon).map((m) => m.tick), starts = marks.filter((m) => m.kind === M.sector), began = starts.map((m) => m.tick);
    const visit = (tick) => countTo(jumps, tick), sectorAt = (tick) => (starts[countTo(began, tick) - 1] ?? starts[0])?.value ?? 1;
    const met = new Map();
    let now = null;
    for (const e of log) {
        const text = e.text ?? "";
        if (e.kind === L.choice) {
            const at = visit(e.tick), cut = text.lastIndexOf("\n"), chosen = (cut < 0 ? text : text.slice(cut + 1)).trim();
            now = met.get(at) ?? null;
            if (!now && met.size >= MAX_EVENTS)
                break;
            if (!now)
                met.set(at, now = { tick: jumps[at - 1] ?? e.tick, sector: sectorAt(e.tick), steps: [], gave: null, lines: [], store: false });
            if (now.steps.length < MAX_STEPS)
                now.steps.push({ text: cut < 0 ? "" : told(text.slice(0, cut).trim()), chosen: !chosen || goesOn(chosen) ? null : chosen, name: null });
        }
        else if (e.kind === L.gave && now) {
            const [name, numbers] = text.split("\n"), sums = now.gave ??= {};
            now.steps[now.steps.length - 1].name = name && name !== "-" ? name.slice(0, 80) : null;
            for (const [, what, n] of (numbers ?? "").matchAll(/(?:^| )(scrap|fuel|missiles|drones|hull|fleet|boarders|map|quest)=(-?\d{1,6})(?= |$)/g))
                sums[what] = (sums[what] ?? 0) + Number(n);
        }
    }
    // (A fight that a jump ended has the tick of the next arrival: it belongs to the beacon that was left.)
    for (const l of logLines(allMarks, allLog, sectors)) {
        const event = l.tick === undefined ? undefined : met.get(visit(l.group === "fights" ? l.tick - 1 : l.tick));
        if (!event)
            continue;
        if (l.group === "fights" || (l.group === "things" && ["got", "lost", "died", "left behind"].includes(l.tag))) {
            if (event.lines.length < MAX_STEPS)
                event.lines.push(l);
        }
        else if (l.group === "way" && l.tag === "store")
            event.store = true;
    }
    return [...met.values()];
}
return { bookOf };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const pageKindsModule = (() => {
// The kinds of line of a whole log, as chips above it (run.ts, logPanel): a click on one hides its lines, the next shows
// them again. For the browser: the demo page's script and the report's have it (scripts/report.ts).
function wireKinds(box) {
    const chips = box.querySelector(".logkinds");
    if (!chips)
        return;
    chips.hidden = false;
    for (const chip of chips.querySelectorAll("button[data-group]")) {
        chip.setAttribute("aria-pressed", "true");
        chip.addEventListener("click", () => {
            const on = chip.classList.toggle("on");
            chip.setAttribute("aria-pressed", String(on));
            box.classList.toggle(`off-${chip.dataset.group}`, !on);
        });
    }
}
return { wireKinds };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const yardsticksDataModule = (() => {
// Made by scripts/yardsticks.ts (npm run yardsticks) from 252000 sector maps FTL generated: do not edit.
// "<difficulty>:<FTL's name of the kind>:<sector number>": maps, the ceiling's mean, standard deviation and median, the
// best route's mean, standard deviation and median, the beacons a best route visits, and the two means without blue
// options and boarding (the ceiling's, the best route's); then the shortest route's mean, standard deviation and
// median, its mean without blue options and boarding, and its jumps. All in scrap. public/yardsticks.csv has every number.
const YARDSTICK_MAPS = 252000;
const YARDSTICK_EACH = 1000; // maps for each difficulty, kind and sector number
const YARDSTICKS = {
    "0:CIVILIAN_SECTOR:2": [1000, 508.7, 79.5, 508.5, 403.1, 63.1, 401, 13.6, 410.2, 332.2, 128.1, 47.2, 125, 105.3, 4.9],
    "0:CIVILIAN_SECTOR:3": [1000, 620.8, 95.8, 622.5, 492, 77.7, 494, 13.6, 498.9, 403.3, 156.7, 57.6, 153, 127.9, 4.9],
    "0:CIVILIAN_SECTOR:4": [1000, 730.4, 110, 730, 577.9, 88.6, 578, 13.6, 586.2, 474.3, 183.7, 66.5, 180, 149.4, 4.9],
    "0:CIVILIAN_SECTOR:5": [1000, 842.8, 126.8, 844.5, 665.8, 101.9, 667, 13.6, 677.6, 546.5, 211.6, 75.6, 204, 171.9, 4.9],
    "0:CIVILIAN_SECTOR:6": [1000, 953.2, 143.4, 955, 753.7, 115.5, 755, 13.6, 766, 618, 239.1, 85.6, 231, 194, 4.9],
    "0:CIVILIAN_SECTOR:7": [1000, 1062.9, 161.4, 1066, 841.6, 130, 847, 13.6, 854.4, 689.9, 264.3, 97.4, 260, 215.9, 4.9],
    "0:ENGI_HOME:3": [1000, 528.5, 84, 532, 389.3, 65.8, 391, 11.8, 417.4, 320.3, 145, 52.8, 141.5, 117.6, 4.9],
    "0:ENGI_HOME:4": [1000, 624.8, 98.8, 624, 459, 76.3, 459, 11.8, 493.7, 377.4, 170.5, 62.6, 168.5, 138.1, 4.9],
    "0:ENGI_HOME:5": [1000, 715.7, 112.9, 716, 526.6, 85.3, 525, 11.8, 565.4, 432, 195.8, 70.9, 192, 158.7, 4.9],
    "0:ENGI_HOME:6": [1000, 809.3, 127.6, 811.5, 595.7, 96.7, 594, 11.8, 639.1, 488.2, 221.1, 80.1, 217, 179, 4.9],
    "0:ENGI_HOME:7": [1000, 899.8, 143.6, 903, 663.1, 110.1, 664, 11.8, 709.1, 543.1, 244, 90.4, 241, 198.6, 4.9],
    "0:ENGI_SECTOR:2": [1000, 470.2, 72, 473, 334.6, 54.8, 333, 12, 379.6, 278.8, 127.1, 43.1, 129, 104.6, 4.9],
    "0:ENGI_SECTOR:3": [1000, 571.8, 88.3, 577, 404.2, 66.5, 406, 12, 459.2, 336.5, 152.2, 51.8, 152.5, 124.4, 4.9],
    "0:ENGI_SECTOR:4": [1000, 672.4, 99.7, 676.5, 476.3, 74.4, 477, 12, 540.7, 395.7, 177.9, 59.5, 178, 146.1, 4.9],
    "0:ENGI_SECTOR:5": [1000, 773.9, 116.9, 779, 549.5, 87.7, 548, 12, 621.1, 455.1, 204.2, 69.9, 203, 166.9, 4.9],
    "0:ENGI_SECTOR:6": [1000, 875.3, 132.1, 881.5, 621.8, 99.2, 621, 12, 702.3, 514.7, 230.6, 79.2, 229, 188.4, 4.9],
    "0:ENGI_SECTOR:7": [1000, 978.6, 149.9, 980.5, 694.3, 112.1, 691.5, 12, 786, 576.7, 258.7, 88.4, 256.5, 210.8, 4.9],
    "0:LANIUS_SECTOR:2": [1000, 561.4, 75.7, 568, 392.2, 58.4, 392.5, 12, 473.1, 334.6, 145.1, 48, 143, 122.7, 4.9],
    "0:LANIUS_SECTOR:3": [1000, 677.7, 94.1, 686.5, 473.6, 71, 475, 12, 574.1, 406.1, 174.5, 58.8, 172, 148.2, 4.9],
    "0:LANIUS_SECTOR:4": [1000, 792.9, 113.3, 799, 557.1, 87.7, 557, 12, 670.3, 476, 205.5, 70.1, 202, 173.7, 4.9],
    "0:LANIUS_SECTOR:5": [1000, 912.5, 130.2, 920.5, 640.1, 99, 639, 12, 772, 547.5, 234.6, 79.4, 232, 199.1, 4.9],
    "0:LANIUS_SECTOR:6": [1000, 1029.5, 148, 1038, 723.7, 112.4, 722, 12, 870.9, 618.9, 264.7, 90.2, 261.5, 224.6, 4.9],
    "0:LANIUS_SECTOR:7": [1000, 1147.4, 168.6, 1157.5, 809.6, 125.8, 810, 12, 970.1, 691.8, 295.1, 102, 292, 250.5, 4.9],
    "0:MANTIS_HOME:3": [1000, 603.8, 76.9, 606, 427.6, 59.6, 429, 12, 477.8, 343.7, 157.9, 51.7, 155, 125.7, 4.9],
    "0:MANTIS_HOME:4": [1000, 712.9, 94.4, 716, 504.8, 70.7, 505.5, 12, 564.6, 405.3, 186.7, 61.5, 185, 149.2, 4.9],
    "0:MANTIS_HOME:5": [1000, 821.9, 106.1, 827, 582.3, 81.5, 585, 12, 649.8, 466.1, 214.7, 70.7, 213, 170.6, 4.9],
    "0:MANTIS_HOME:6": [1000, 930.1, 120.3, 936, 659.2, 92.6, 662, 12, 735.4, 527.5, 242.7, 80.3, 241, 192.8, 4.9],
    "0:MANTIS_HOME:7": [1000, 1037.3, 132.1, 1041, 734.7, 103.3, 736, 12, 822, 590.3, 271, 88.8, 269, 215.8, 4.9],
    "0:MANTIS_SECTOR:2": [1000, 488.2, 67.7, 489, 347.2, 50.8, 348, 12, 392.5, 283.9, 128.7, 42.6, 126, 104.8, 4.9],
    "0:MANTIS_SECTOR:3": [1000, 594.9, 79.8, 595, 422.5, 61.1, 423, 12, 478.5, 345.4, 155.7, 50.5, 156, 126.7, 4.9],
    "0:MANTIS_SECTOR:4": [1000, 701.4, 93.8, 701.5, 498, 72.7, 499.5, 12, 563.9, 406.7, 183.5, 60.1, 184, 149.2, 4.9],
    "0:MANTIS_SECTOR:5": [1000, 809.4, 108.8, 813.5, 575.3, 85, 577, 12, 647.8, 467, 212, 70.3, 210, 171.8, 4.9],
    "0:MANTIS_SECTOR:6": [1000, 916, 123.1, 918.5, 651.4, 96.4, 652, 12, 733, 528.4, 239.8, 79.7, 238, 194.2, 4.9],
    "0:MANTIS_SECTOR:7": [1000, 1020.7, 138.5, 1022, 727.6, 106.5, 726.5, 12, 820.5, 593.8, 266.7, 87.6, 266.5, 215.4, 4.9],
    "0:NEBULA_SECTOR:2": [1000, 456.8, 53.6, 457, 382.8, 47.2, 381, 14.2, 340.2, 294.2, 109.6, 41.2, 109, 84.2, 4.9],
    "0:NEBULA_SECTOR:3": [1000, 556.4, 64.2, 556, 466.7, 58.4, 466, 14.1, 413, 357.9, 134.3, 47.9, 133, 101.9, 4.9],
    "0:NEBULA_SECTOR:4": [1000, 656.9, 72.7, 661, 552, 68.1, 551, 14.2, 488.5, 423.1, 158.8, 58.3, 158, 120.9, 4.9],
    "0:NEBULA_SECTOR:5": [1000, 760.7, 86.4, 757.5, 638.7, 80.2, 634.5, 14.2, 564.4, 488.5, 181.7, 67.5, 180, 139.1, 4.9],
    "0:NEBULA_SECTOR:6": [1000, 861.1, 97.7, 858, 723.5, 90.9, 719, 14.2, 638.7, 553.1, 205.9, 76.4, 204, 157.5, 4.9],
    "0:NEBULA_SECTOR:7": [1000, 957.8, 107.4, 956.5, 803.2, 101, 804, 14.1, 709.9, 614.4, 229.9, 84.2, 230, 174.5, 4.9],
    "0:PIRATE_SECTOR:2": [1000, 526.7, 76.2, 523, 382.7, 54.8, 382, 12.9, 417.1, 312.2, 132.3, 45.1, 131, 107.5, 4.9],
    "0:PIRATE_SECTOR:3": [1000, 638.7, 94.3, 641, 464.6, 64.6, 464.5, 12.9, 506.8, 379.5, 160.8, 54.6, 160, 131.6, 4.9],
    "0:PIRATE_SECTOR:4": [1000, 756.4, 111.4, 754, 550.2, 78.3, 546, 12.8, 597.9, 446.9, 192.1, 63.2, 192, 155.8, 4.9],
    "0:PIRATE_SECTOR:5": [1000, 873.2, 130.9, 870.5, 634.2, 89.3, 632, 12.9, 691.7, 516.7, 222.1, 73.7, 221, 180.3, 4.9],
    "0:PIRATE_SECTOR:6": [1000, 988.5, 148.2, 986.5, 718.3, 101.2, 716, 12.9, 782.8, 584.9, 251.3, 83.4, 249, 203.8, 4.9],
    "0:PIRATE_SECTOR:7": [1000, 1107.8, 160.4, 1111.5, 808, 115.2, 805.5, 12.9, 874.4, 653.4, 278.3, 94.2, 275, 223.3, 4.9],
    "0:REBEL_SECTOR:2": [1000, 518.5, 76.6, 519.5, 379, 54.8, 378, 13, 428.8, 315, 132.7, 44.9, 131, 110.6, 4.9],
    "0:REBEL_SECTOR:3": [1000, 631.6, 93.2, 631, 462.2, 66, 460, 12.9, 522.2, 384.2, 161.8, 55.4, 160, 134.3, 4.9],
    "0:REBEL_SECTOR:4": [1000, 749.6, 108.5, 749, 545.2, 78.9, 545, 12.9, 620, 453.8, 189.4, 64.5, 192, 157.5, 4.9],
    "0:REBEL_SECTOR:5": [1000, 864.4, 128.9, 868.5, 630.3, 91.9, 630.5, 13, 714, 523.7, 219.2, 74.4, 218, 182, 4.9],
    "0:REBEL_SECTOR:6": [1000, 978.6, 146.1, 982, 713.8, 104.3, 715.5, 13, 808.3, 592.9, 248, 84.2, 246.5, 205.8, 4.9],
    "0:REBEL_SECTOR:7": [1000, 1084, 161.1, 1084, 794.3, 117.9, 795, 13, 896.1, 659.2, 273.6, 95.8, 271, 226.9, 4.9],
    "0:REBEL_SECTOR_MINIBOSS:5": [1000, 880.9, 122.3, 874, 637.6, 91.7, 637, 13, 736.4, 536.4, 221.9, 76.1, 218, 186.9, 4.9],
    "0:REBEL_SECTOR_MINIBOSS:6": [1000, 997.1, 138.3, 990, 722.2, 103.8, 722, 13, 833.5, 607.3, 251, 86.1, 246, 211.2, 4.9],
    "0:REBEL_SECTOR_MINIBOSS:7": [1000, 1107.1, 155.2, 1105, 805.1, 117.7, 807, 13, 927, 676.3, 276.7, 93.7, 270, 232.8, 4.9],
    "0:ROCK_HOME:5": [1000, 805.9, 101.2, 807, 571.9, 84.1, 568.5, 12, 661.3, 474.8, 210, 70.5, 209, 173.9, 4.9],
    "0:ROCK_HOME:6": [1000, 911.8, 114.3, 913, 647.4, 95.1, 643, 12, 748.2, 537.1, 237.3, 79.9, 237, 196.4, 4.9],
    "0:ROCK_HOME:7": [1000, 1015, 130.2, 1018, 722, 107.7, 721, 12, 832.6, 598.1, 264.1, 90.8, 266, 218.3, 4.9],
    "0:ROCK_SECTOR:2": [1000, 516.9, 68.8, 518, 359.4, 52.6, 359, 12, 420, 296.1, 135, 43.6, 135, 110.5, 4.9],
    "0:ROCK_SECTOR:3": [1000, 628.3, 83, 628, 436.3, 62.6, 436, 12, 510.1, 359.3, 163.2, 52.7, 164, 133.8, 4.9],
    "0:ROCK_SECTOR:4": [1000, 740.5, 99.7, 743, 513.9, 76.3, 512, 12, 601.8, 423.2, 191.7, 61.7, 191, 156.6, 4.9],
    "0:ROCK_SECTOR:5": [1000, 855.3, 114, 861, 594.9, 87.9, 595, 12, 693.7, 488.1, 221.5, 73.8, 221, 180.6, 4.9],
    "0:ROCK_SECTOR:6": [1000, 968, 129, 975, 673.7, 99.7, 674, 12, 785, 552.5, 250.5, 83.8, 249.5, 204.1, 4.9],
    "0:ROCK_SECTOR:7": [1000, 1082.1, 138.7, 1091.5, 753.6, 109, 752, 12, 874.7, 616.4, 279.5, 92.2, 278, 227.1, 4.9],
    "0:SLUG_HOME:4": [1000, 655.5, 93.5, 651, 548.3, 74.5, 546, 13.8, 534.3, 451.9, 160.6, 59.3, 158, 132.8, 4.9],
    "0:SLUG_HOME:5": [1000, 754.7, 106.9, 746.5, 634.4, 88.4, 630, 13.8, 614.6, 522, 187.4, 68.6, 183, 155.3, 4.9],
    "0:SLUG_HOME:6": [1000, 854.9, 121.2, 845.5, 719, 100.3, 714, 13.8, 696.2, 591.5, 212.3, 77.7, 208, 175.9, 4.9],
    "0:SLUG_HOME:7": [1000, 960.5, 138.7, 949, 802.9, 110.6, 802, 13.8, 781.7, 661.2, 236, 87.5, 230, 194.9, 4.9],
    "0:SLUG_SECTOR:4": [1000, 650.9, 105.2, 647, 541.4, 82.4, 540, 13.6, 530.2, 445.8, 162.4, 63.7, 158, 133.8, 4.9],
    "0:SLUG_SECTOR:5": [1000, 748.8, 121, 744, 624.6, 95.1, 620, 13.6, 612.6, 516.9, 186.5, 72.6, 183.5, 154.5, 4.9],
    "0:SLUG_SECTOR:6": [1000, 847.9, 137.1, 842.5, 707.6, 107.7, 703.5, 13.6, 693.7, 585.5, 211.1, 82.2, 208, 174.9, 4.9],
    "0:SLUG_SECTOR:7": [1000, 949.5, 154.9, 942.5, 790.3, 118.9, 792, 13.6, 776.3, 653.6, 235.8, 92.6, 232, 194.1, 4.9],
    "0:STANDARD_SPACE:1": [1000, 455.8, 57.6, 455, 322.9, 44.8, 321, 12.8, 364.7, 266, 113.2, 36.8, 111, 92.2, 4.9],
    "0:ZOLTAN_HOME:3": [1000, 597.9, 83.7, 594, 458.5, 70.5, 455, 13.4, 476.9, 367.8, 151.7, 52.9, 151, 122.3, 4.9],
    "0:ZOLTAN_HOME:4": [1000, 708.3, 100.2, 704, 540.6, 86.8, 541, 13.4, 565, 433.2, 177.7, 61.9, 176, 142.7, 4.9],
    "0:ZOLTAN_HOME:5": [1000, 823.5, 111.8, 820, 629.5, 95.4, 627, 13.4, 656.2, 503.5, 207.3, 70.8, 203, 167.4, 4.9],
    "0:ZOLTAN_HOME:6": [1000, 933.9, 126.7, 931, 713.7, 107.9, 711.5, 13.4, 744.2, 570.9, 234.8, 80.2, 229.5, 189.5, 4.9],
    "0:ZOLTAN_HOME:7": [1000, 1033.9, 139, 1029.5, 795.2, 119.1, 788, 13.4, 824.9, 638.1, 262.3, 90.9, 257, 211.8, 4.9],
    "0:ZOLTAN_SECTOR:2": [1000, 488.9, 70, 487, 377.5, 58.5, 375, 13.3, 394.5, 304.9, 126.2, 43.4, 123, 101.8, 4.9],
    "0:ZOLTAN_SECTOR:3": [1000, 597.4, 89.3, 594, 460.6, 71.4, 455.5, 13.3, 483.1, 372.9, 152.7, 52.4, 149, 123.6, 4.9],
    "0:ZOLTAN_SECTOR:4": [1000, 705.8, 104.8, 702, 547.2, 86.5, 544.5, 13.4, 570.5, 443, 179.1, 64.6, 175, 145.2, 4.9],
    "0:ZOLTAN_SECTOR:5": [1000, 814.9, 117.3, 812.5, 629.5, 95.9, 627.5, 13.4, 661.5, 510.6, 207.2, 73.3, 203.5, 168.4, 4.9],
    "0:ZOLTAN_SECTOR:6": [1000, 924, 132.9, 921, 713.6, 108.7, 712, 13.4, 750.1, 578.9, 234.6, 83, 230, 190.7, 4.9],
    "0:ZOLTAN_SECTOR:7": [1000, 1038.8, 152.1, 1032, 799.3, 123.6, 794, 13.4, 844.1, 649.8, 262.4, 92, 260, 213.4, 4.9],
    "1:CIVILIAN_SECTOR:2": [1000, 399.3, 63.6, 400, 316.9, 50.5, 317, 13.6, 322.3, 261.6, 101.1, 37.7, 98.5, 83.3, 4.9],
    "1:CIVILIAN_SECTOR:3": [1000, 510.7, 79.2, 513.5, 404.8, 63.9, 406, 13.6, 410.7, 332.4, 129.4, 47.6, 126, 105.8, 4.9],
    "1:CIVILIAN_SECTOR:4": [1000, 620.1, 93.5, 618, 490.5, 75, 490, 13.6, 498, 403.1, 156.3, 56.4, 154, 127.4, 4.9],
    "1:CIVILIAN_SECTOR:5": [1000, 732.4, 110.3, 732, 578.1, 88.4, 579, 13.6, 589, 474.8, 184.1, 65.6, 178, 149.6, 4.9],
    "1:CIVILIAN_SECTOR:6": [1000, 842.8, 126.8, 844.5, 665.8, 101.9, 667, 13.6, 677.6, 546.5, 211.6, 75.6, 204, 171.9, 4.9],
    "1:CIVILIAN_SECTOR:7": [1000, 952.6, 144.5, 954, 753.6, 116.2, 757, 13.6, 765.9, 618.1, 237, 87.1, 232, 193.7, 4.9],
    "1:ENGI_HOME:3": [1000, 434.5, 69.8, 437, 320.5, 54.7, 322, 11.8, 343.5, 264.1, 119.8, 44, 118, 97.4, 4.9],
    "1:ENGI_HOME:4": [1000, 530.5, 84.3, 531.5, 389.8, 64.9, 390, 11.8, 419.5, 320.9, 145.2, 53.4, 143, 117.9, 4.9],
    "1:ENGI_HOME:5": [1000, 621.9, 98.2, 623.5, 457.6, 74.2, 456, 11.8, 491.5, 375.6, 170.5, 61.7, 166.5, 138.3, 4.9],
    "1:ENGI_HOME:6": [1000, 715.7, 112.9, 716, 526.6, 85.3, 525, 11.8, 565.4, 432, 195.8, 70.9, 192, 158.7, 4.9],
    "1:ENGI_HOME:7": [1000, 806.3, 128.6, 810.5, 594.1, 98.5, 594, 11.8, 635.7, 486.9, 218.9, 80.9, 216, 178.3, 4.9],
    "1:ENGI_SECTOR:2": [1000, 368.5, 57.6, 370, 263, 44.2, 260, 12, 298, 219.6, 100.3, 34.5, 101, 82.7, 4.9],
    "1:ENGI_SECTOR:3": [1000, 470, 73.1, 474, 332.7, 55.2, 333, 12, 377.8, 277.4, 125.6, 43, 125, 102.9, 4.9],
    "1:ENGI_SECTOR:4": [1000, 570.7, 84.9, 574, 404.5, 63.5, 406, 12, 459.2, 336.3, 151.4, 50.8, 151, 124.5, 4.9],
    "1:ENGI_SECTOR:5": [1000, 672.3, 101.7, 676, 477.2, 76.2, 477, 12, 539.8, 395.5, 177.6, 60.6, 176, 145.3, 4.9],
    "1:ENGI_SECTOR:6": [1000, 773.9, 116.9, 779, 549.5, 87.7, 548, 12, 621.1, 455.1, 204.2, 69.9, 203, 166.9, 4.9],
    "1:ENGI_SECTOR:7": [1000, 876.9, 134.2, 879, 621.8, 100.3, 620, 12, 704.5, 516.8, 232, 79, 230, 189.2, 4.9],
    "1:LANIUS_SECTOR:2": [1000, 444.6, 59.2, 449, 310.6, 46, 311.5, 12, 374.7, 265, 115.4, 38.2, 113, 97.6, 4.9],
    "1:LANIUS_SECTOR:3": [1000, 560.7, 76.9, 567, 391, 58.3, 392, 12, 475, 335.4, 144.5, 48.3, 142.5, 122.8, 4.9],
    "1:LANIUS_SECTOR:4": [1000, 676.1, 95.7, 681, 473.8, 74, 473.5, 12, 571.6, 404.9, 175.2, 59.3, 172, 148.2, 4.9],
    "1:LANIUS_SECTOR:5": [1000, 795.5, 112.5, 801.5, 556.6, 85.7, 556.5, 12, 672.9, 476.2, 204.5, 68.6, 201, 173.6, 4.9],
    "1:LANIUS_SECTOR:6": [1000, 912.5, 130.2, 920.5, 640.1, 99, 639, 12, 772, 547.5, 234.6, 79.4, 232, 199.1, 4.9],
    "1:LANIUS_SECTOR:7": [1000, 1030.1, 150.4, 1040, 725.4, 112.2, 724.5, 12, 871, 620, 264.9, 91, 262, 224.9, 4.9],
    "1:MANTIS_HOME:3": [1000, 495.3, 63.6, 498, 351.1, 49.2, 352, 12, 392.1, 282.6, 130, 42.5, 127, 103.7, 4.9],
    "1:MANTIS_HOME:4": [1000, 604.3, 80.1, 606.5, 428, 59.8, 428, 12, 478.8, 344, 158.7, 52, 157, 126.9, 4.9],
    "1:MANTIS_HOME:5": [1000, 713.5, 92, 718, 505.4, 70.5, 507, 12, 564.1, 404.8, 186.7, 61.2, 185, 148.4, 4.9],
    "1:MANTIS_HOME:6": [1000, 821.9, 106.1, 827, 582.3, 81.5, 585, 12, 649.8, 466.1, 214.7, 70.7, 213, 170.6, 4.9],
    "1:MANTIS_HOME:7": [1000, 928.8, 118.2, 932.5, 657.5, 92.2, 658.5, 12, 736.2, 528.6, 242.8, 79.3, 241, 193.5, 4.9],
    "1:MANTIS_SECTOR:2": [1000, 381.7, 54, 382.5, 272, 40.6, 271, 12, 307.1, 222.8, 101.4, 34.1, 99.5, 82.7, 4.9],
    "1:MANTIS_SECTOR:3": [1000, 488.1, 66.1, 489.5, 347, 50.5, 347, 12, 392.8, 283.9, 128.3, 41.7, 128, 104.5, 4.9],
    "1:MANTIS_SECTOR:4": [1000, 594.9, 79.9, 595, 422.4, 61.7, 424, 12, 478.4, 345.3, 155.9, 51.1, 156, 127, 4.9],
    "1:MANTIS_SECTOR:5": [1000, 702.6, 94.5, 706, 499.2, 73.7, 500, 12, 562.4, 405.6, 184.3, 61, 182, 149.4, 4.9],
    "1:MANTIS_SECTOR:6": [1000, 809.4, 108.8, 813.5, 575.3, 85, 577, 12, 647.8, 467, 212, 70.3, 210, 171.8, 4.9],
    "1:MANTIS_SECTOR:7": [1000, 914.1, 124, 915.5, 651.4, 95.2, 650, 12, 735, 531.8, 239, 78.4, 239, 193.1, 4.9],
    "1:NEBULA_SECTOR:2": [1000, 356.8, 43.4, 355, 299, 37.8, 298, 14.1, 266, 230.1, 85.4, 32.5, 85, 65.7, 4.9],
    "1:NEBULA_SECTOR:3": [1000, 456.3, 53.5, 454, 382.6, 48.2, 382, 14.1, 339.1, 293.8, 109.9, 39.4, 109, 83.5, 4.9],
    "1:NEBULA_SECTOR:4": [1000, 556.8, 62.3, 559, 467.4, 57.8, 466, 14.1, 414.3, 358.7, 134.4, 49.5, 134, 102.5, 4.9],
    "1:NEBULA_SECTOR:5": [1000, 660.1, 75.4, 656.5, 553.8, 69.6, 552, 14.2, 489.9, 423.8, 157.6, 58.6, 156, 120.6, 4.9],
    "1:NEBULA_SECTOR:6": [1000, 760.7, 86.4, 757.5, 638.7, 80.2, 634.5, 14.2, 564.4, 488.5, 181.7, 67.5, 180, 139.1, 4.9],
    "1:NEBULA_SECTOR:7": [1000, 857.6, 96.3, 858, 718.7, 90.4, 718.5, 14.1, 635.9, 550, 205.8, 75.4, 206, 156.3, 4.9],
    "1:PIRATE_SECTOR:2": [1000, 411.9, 60.7, 409, 299.8, 43.7, 299, 12.9, 326, 244.6, 104.1, 36.1, 103, 84.6, 4.9],
    "1:PIRATE_SECTOR:3": [1000, 524, 77.8, 525, 381.3, 53.1, 381.5, 12.9, 415.8, 311.7, 132.3, 45.2, 131, 108.4, 4.9],
    "1:PIRATE_SECTOR:4": [1000, 641.2, 94.6, 640.5, 466.4, 66.3, 462, 12.8, 507, 379.1, 163.2, 53.7, 163.5, 132.5, 4.9],
    "1:PIRATE_SECTOR:5": [1000, 757.9, 113.6, 756.5, 550.2, 77.4, 549, 12.9, 600.4, 448.6, 193.1, 64, 192, 156.8, 4.9],
    "1:PIRATE_SECTOR:6": [1000, 873.2, 130.9, 870.5, 634.2, 89.3, 632, 12.9, 691.7, 516.7, 222.1, 73.7, 221, 180.3, 4.9],
    "1:PIRATE_SECTOR:7": [1000, 991.8, 143.6, 995, 723.1, 102.9, 721, 12.9, 783.1, 585, 249.3, 84.3, 248, 200.1, 4.9],
    "1:REBEL_SECTOR:2": [1000, 405.1, 60.7, 405, 296.8, 43.8, 297, 13, 335.2, 247, 104.3, 35.8, 104, 87.1, 4.9],
    "1:REBEL_SECTOR:3": [1000, 518.3, 76.9, 517.5, 379.6, 54.4, 377.5, 12.9, 428.6, 315.7, 133.2, 45.7, 132, 110.7, 4.9],
    "1:REBEL_SECTOR:4": [1000, 635.5, 92.1, 634, 462.3, 66.8, 462, 12.9, 525.7, 385, 160.9, 54.8, 163, 133.9, 4.9],
    "1:REBEL_SECTOR:5": [1000, 750.1, 111.8, 753, 546.7, 79.6, 546.5, 13, 619.5, 454.5, 190.5, 64.6, 189.5, 158.2, 4.9],
    "1:REBEL_SECTOR:6": [1000, 864.4, 128.9, 868.5, 630.3, 91.9, 630.5, 13, 714, 523.7, 219.2, 74.4, 218, 182, 4.9],
    "1:REBEL_SECTOR:7": [1000, 970.7, 144.1, 970, 710.9, 105.4, 712, 13, 802.6, 590.3, 245.2, 85.7, 242.5, 203.4, 4.9],
    "1:REBEL_SECTOR_MINIBOSS:5": [1000, 764.7, 106.3, 757.5, 553.3, 79.7, 552.5, 13, 639.2, 465.6, 193, 66.1, 189, 162.5, 4.9],
    "1:REBEL_SECTOR_MINIBOSS:6": [1000, 880.9, 122.3, 874, 637.6, 91.7, 637, 13, 736.4, 536.4, 221.9, 76.1, 218, 186.9, 4.9],
    "1:REBEL_SECTOR_MINIBOSS:7": [1000, 991.4, 138.8, 990, 720.6, 105.3, 722, 13, 830.2, 605.5, 248, 83.9, 242, 208.7, 4.9],
    "1:ROCK_HOME:5": [1000, 699.9, 88.2, 701, 496.6, 73.3, 494, 12, 574.3, 412.5, 182.8, 61.2, 182, 151.4, 4.9],
    "1:ROCK_HOME:6": [1000, 805.9, 101.2, 807, 571.9, 84.1, 568.5, 12, 661.3, 474.8, 210, 70.5, 209, 173.9, 4.9],
    "1:ROCK_HOME:7": [1000, 909, 116.6, 911, 646.4, 96.4, 645, 12, 745.9, 535.7, 236.8, 81.1, 239, 195.9, 4.9],
    "1:ROCK_SECTOR:2": [1000, 404.3, 54.8, 405, 281.8, 41.9, 281, 12, 328.7, 232.5, 106.2, 34.6, 106, 87.2, 4.9],
    "1:ROCK_SECTOR:3": [1000, 515.7, 68.5, 515, 358.6, 51.6, 359, 12, 419, 295.6, 134.4, 43.5, 135, 110.4, 4.9],
    "1:ROCK_SECTOR:4": [1000, 628, 84.8, 628, 435.9, 64.6, 433.5, 12, 510.4, 359.3, 163, 52.3, 163, 133.3, 4.9],
    "1:ROCK_SECTOR:5": [1000, 742.5, 98.9, 746.5, 516.2, 76.1, 517, 12, 602.3, 423.8, 192.5, 64, 193, 157.1, 4.9],
    "1:ROCK_SECTOR:6": [1000, 855.3, 114, 861, 594.9, 87.9, 595, 12, 693.7, 488.1, 221.5, 73.8, 221, 180.6, 4.9],
    "1:ROCK_SECTOR:7": [1000, 969.2, 124.1, 977, 674.6, 97.4, 675, 12, 783.7, 552, 250.5, 82.4, 250, 203.7, 4.9],
    "1:SLUG_HOME:4": [1000, 555, 79.2, 551, 463.9, 63, 462, 13.8, 452.6, 382.6, 136, 50.4, 133, 112.5, 4.9],
    "1:SLUG_HOME:5": [1000, 654.5, 92.7, 649, 549.9, 76.5, 546, 13.8, 532.9, 452.5, 162.5, 59.4, 158, 134.7, 4.9],
    "1:SLUG_HOME:6": [1000, 754.7, 106.9, 746.5, 634.4, 88.4, 630, 13.8, 614.6, 522, 187.4, 68.6, 183, 155.3, 4.9],
    "1:SLUG_HOME:7": [1000, 859.5, 124, 849, 718.1, 98.9, 717, 13.8, 699.8, 591.6, 211.2, 78.3, 205.5, 174.4, 4.9],
    "1:SLUG_SECTOR:4": [1000, 551.3, 89.2, 549, 458.3, 69.9, 457, 13.6, 449.1, 377.6, 137.7, 54.1, 134, 113.5, 4.9],
    "1:SLUG_SECTOR:5": [1000, 649.6, 105, 645.5, 541.5, 82.6, 539, 13.6, 531.5, 448.3, 161.9, 63, 160, 134.1, 4.9],
    "1:SLUG_SECTOR:6": [1000, 748.8, 121, 744, 624.6, 95.1, 620, 13.6, 612.6, 516.9, 186.5, 72.6, 183.5, 154.5, 4.9],
    "1:SLUG_SECTOR:7": [1000, 849.9, 138.6, 844, 707.1, 106.4, 708.5, 13.6, 695, 585, 211.1, 82.9, 207, 173.8, 4.9],
    "1:STANDARD_SPACE:1": [1000, 326.6, 42.9, 326, 232.1, 33.6, 231, 12.8, 261.2, 191.2, 81.9, 27.8, 80, 66.8, 4.9],
    "1:ZOLTAN_HOME:3": [1000, 488.3, 68.5, 484, 374.6, 57.8, 372, 13.4, 389.3, 300.4, 124.4, 43.5, 123, 100.3, 4.9],
    "1:ZOLTAN_HOME:4": [1000, 598.6, 84.9, 595, 457.1, 73.5, 457, 13.4, 477.3, 366.1, 150.5, 52.5, 149, 121, 4.9],
    "1:ZOLTAN_HOME:5": [1000, 713.1, 97, 711, 545.3, 82.7, 543, 13.4, 568, 436, 179.9, 61.5, 175.5, 145.2, 4.9],
    "1:ZOLTAN_HOME:6": [1000, 823.5, 111.8, 820, 629.5, 95.4, 627, 13.4, 656.2, 503.5, 207.3, 70.8, 203, 167.4, 4.9],
    "1:ZOLTAN_HOME:7": [1000, 924.6, 124.3, 920.5, 711.2, 106.5, 705, 13.4, 737.7, 570.7, 234.9, 81.4, 230, 189.7, 4.9],
    "1:ZOLTAN_SECTOR:2": [1000, 379.4, 54.7, 377, 293.3, 45.8, 291, 13.4, 305.9, 236.7, 98.5, 34.3, 96, 79.5, 4.9],
    "1:ZOLTAN_SECTOR:3": [1000, 488, 73.1, 486, 376.4, 58.6, 372, 13.3, 394.5, 304.6, 125.1, 43.2, 122, 101.3, 4.9],
    "1:ZOLTAN_SECTOR:4": [1000, 596.4, 88.5, 592, 462.6, 73.1, 460, 13.4, 481.9, 374.3, 151.8, 54.8, 149, 123, 4.9],
    "1:ZOLTAN_SECTOR:5": [1000, 705.7, 101.6, 703.5, 545.2, 83.1, 543.5, 13.4, 572.6, 442.1, 179.8, 63.6, 177, 146.2, 4.9],
    "1:ZOLTAN_SECTOR:6": [1000, 814.9, 117.3, 812.5, 629.5, 95.9, 627.5, 13.4, 661.5, 510.6, 207.2, 73.3, 203.5, 168.4, 4.9],
    "1:ZOLTAN_SECTOR:7": [1000, 928.9, 136, 924, 714.8, 110.5, 710, 13.4, 754.8, 581.1, 234.9, 82.3, 233, 191.1, 4.9],
    "2:CIVILIAN_SECTOR:2": [1000, 289.8, 48.5, 288.5, 231, 38.8, 230, 13.6, 234.4, 191.2, 74.2, 28.8, 72, 61.3, 4.9],
    "2:CIVILIAN_SECTOR:3": [1000, 400.8, 63.2, 403, 318.2, 50.9, 318, 13.6, 322.6, 261.8, 102.2, 37.9, 100, 83.7, 4.9],
    "2:CIVILIAN_SECTOR:4": [1000, 509.8, 77.4, 507, 403.4, 61.7, 403, 13.6, 409.7, 331.9, 129.1, 46.6, 127, 105.3, 4.9],
    "2:CIVILIAN_SECTOR:5": [1000, 621.9, 93.9, 621, 490.7, 75, 492, 13.6, 500.3, 403.4, 156.6, 55.8, 152, 127.5, 4.9],
    "2:CIVILIAN_SECTOR:6": [1000, 732.4, 110.3, 732, 578.1, 88.4, 579, 13.6, 589, 474.8, 184.1, 65.6, 178, 149.6, 4.9],
    "2:CIVILIAN_SECTOR:7": [1000, 842.3, 127.7, 843, 665.7, 102.5, 669, 13.6, 677.4, 546.4, 209.7, 76.9, 206, 171.5, 4.9],
    "2:ENGI_HOME:3": [1000, 340.8, 56.1, 343, 252, 44.2, 252, 11.8, 269.8, 208.1, 94.9, 35.6, 93, 77.3, 4.9],
    "2:ENGI_HOME:4": [1000, 436.2, 70.1, 436.5, 321, 53.9, 322, 11.8, 345.2, 264.5, 120.1, 44.4, 118.5, 97.7, 4.9],
    "2:ENGI_HOME:5": [1000, 528.1, 83.6, 529, 388.8, 63.1, 388, 11.8, 417.7, 319.5, 145.3, 52.7, 141.5, 118, 4.9],
    "2:ENGI_HOME:6": [1000, 621.9, 98.2, 623.5, 457.6, 74.2, 456, 11.8, 491.5, 375.6, 170.5, 61.7, 166.5, 138.3, 4.9],
    "2:ENGI_HOME:7": [1000, 713, 113.7, 715.5, 525.2, 87.1, 525, 11.8, 562.3, 430.8, 193.9, 71.6, 191, 158.1, 4.9],
    "2:ENGI_SECTOR:2": [1000, 266.8, 44.1, 267, 191.8, 34.7, 189, 12, 216.3, 160.6, 73.6, 26.7, 73, 60.9, 4.9],
    "2:ENGI_SECTOR:3": [1000, 368.3, 58.5, 371, 261.6, 44.5, 261, 12, 296.5, 218.5, 99.1, 34.6, 99, 81.4, 4.9],
    "2:ENGI_SECTOR:4": [1000, 469.2, 70.5, 472.5, 332.9, 52.9, 334, 12, 377.8, 277.2, 125.1, 42.2, 125, 103, 4.9],
    "2:ENGI_SECTOR:5": [1000, 570.6, 86.6, 574, 405.1, 64.9, 405, 12, 458.4, 336.1, 151.1, 51.6, 150, 123.7, 4.9],
    "2:ENGI_SECTOR:6": [1000, 672.3, 101.7, 676, 477.2, 76.2, 477, 12, 539.8, 395.5, 177.6, 60.6, 176, 145.3, 4.9],
    "2:ENGI_SECTOR:7": [1000, 775.3, 118.7, 777.5, 549.6, 88.7, 547, 12, 623.1, 456.9, 205.4, 69.8, 203, 167.6, 4.9],
    "2:LANIUS_SECTOR:2": [1000, 327.7, 43.7, 330.5, 230.4, 34.7, 231, 12, 276.5, 196.8, 86, 29.4, 84, 72.8, 4.9],
    "2:LANIUS_SECTOR:3": [1000, 443.9, 60.4, 448, 309.6, 46.1, 312, 12, 376, 265.6, 114.9, 38.4, 113, 97.7, 4.9],
    "2:LANIUS_SECTOR:4": [1000, 559.4, 78.4, 564, 391.2, 60.5, 392.5, 12, 473, 334.5, 145.1, 48.6, 142, 122.8, 4.9],
    "2:LANIUS_SECTOR:5": [1000, 678.4, 95, 683.5, 473.5, 72.5, 474, 12, 573.8, 405.2, 174.4, 58, 171, 148.1, 4.9],
    "2:LANIUS_SECTOR:6": [1000, 795.5, 112.5, 801.5, 556.6, 85.7, 556.5, 12, 672.9, 476.2, 204.5, 68.6, 201, 173.6, 4.9],
    "2:LANIUS_SECTOR:7": [1000, 913.1, 132.3, 921, 641.7, 98.6, 640, 12, 772.1, 548.4, 234.8, 80.1, 233, 199.3, 4.9],
    "2:MANTIS_HOME:3": [1000, 387.3, 50.6, 388.5, 275.1, 39.3, 275, 12, 306.6, 221.7, 102.4, 33.7, 100, 81.8, 4.9],
    "2:MANTIS_HOME:4": [1000, 495.8, 66.2, 497, 351.6, 49.3, 351, 12, 393, 282.8, 130.7, 42.8, 128, 104.7, 4.9],
    "2:MANTIS_HOME:5": [1000, 604.8, 78.1, 609, 428.5, 59.8, 430, 12, 478.3, 343.5, 158.7, 51.9, 157, 126.2, 4.9],
    "2:MANTIS_HOME:6": [1000, 713.5, 92, 718, 505.4, 70.5, 507, 12, 564.1, 404.8, 186.7, 61.2, 185, 148.4, 4.9],
    "2:MANTIS_HOME:7": [1000, 820.7, 104.4, 823, 580.8, 81.2, 583, 12, 650.6, 467.2, 214.9, 69.9, 213, 171.2, 4.9],
    "2:MANTIS_SECTOR:2": [1000, 275.2, 41.2, 275, 197.1, 31.6, 196, 12, 221.8, 162, 74.1, 26.4, 72, 60.7, 4.9],
    "2:MANTIS_SECTOR:3": [1000, 381.7, 52.7, 382, 271.9, 40.4, 272, 12, 307.2, 222.8, 101.1, 33.3, 101, 82.4, 4.9],
    "2:MANTIS_SECTOR:4": [1000, 488.4, 66.4, 489, 347.1, 51.2, 348, 12, 392.9, 284, 128.5, 42.2, 128, 104.8, 4.9],
    "2:MANTIS_SECTOR:5": [1000, 595.9, 80.4, 599, 423.4, 62.6, 425, 12, 477.1, 344.3, 156.6, 51.8, 155, 127, 4.9],
    "2:MANTIS_SECTOR:6": [1000, 702.6, 94.5, 706, 499.2, 73.7, 500, 12, 562.4, 405.6, 184.3, 61, 182, 149.4, 4.9],
    "2:MANTIS_SECTOR:7": [1000, 807.7, 109.7, 809, 575.3, 84, 575, 12, 649.6, 470, 211.3, 69.2, 211, 170.7, 4.9],
    "2:NEBULA_SECTOR:2": [1000, 256.8, 33.9, 255.5, 215.4, 29.3, 213, 14.1, 191.9, 166.4, 61.2, 24, 60, 47.2, 4.9],
    "2:NEBULA_SECTOR:3": [1000, 356.5, 43.3, 355, 299, 38.4, 298, 14.1, 265.3, 230.1, 85.6, 31.1, 85, 65.2, 4.9],
    "2:NEBULA_SECTOR:4": [1000, 456.7, 52, 457, 383.1, 47.7, 382, 14.1, 340, 294.3, 110.2, 40.9, 110, 84.1, 4.9],
    "2:NEBULA_SECTOR:5": [1000, 559.5, 64.4, 557, 469.1, 59.1, 467, 14.2, 415.5, 359.3, 133.5, 49.8, 132, 102.2, 4.9],
    "2:NEBULA_SECTOR:6": [1000, 660.1, 75.4, 656.5, 553.8, 69.6, 552, 14.2, 489.9, 423.8, 157.6, 58.6, 156, 120.6, 4.9],
    "2:NEBULA_SECTOR:7": [1000, 757.5, 85.5, 758, 634.2, 79.9, 634, 14.1, 561.9, 485.7, 181.7, 66.6, 182, 138, 4.9],
    "2:PIRATE_SECTOR:2": [1000, 297.3, 46.1, 297, 217.3, 33.8, 216, 12.9, 235.1, 177.3, 76.1, 27.9, 74.5, 61.9, 4.9],
    "2:PIRATE_SECTOR:3": [1000, 409.6, 61.9, 409, 298.6, 42.3, 298, 12.9, 324.9, 244.1, 104, 36.1, 104, 85.3, 4.9],
    "2:PIRATE_SECTOR:4": [1000, 526.2, 78, 524, 382.9, 54.6, 382, 12.8, 416.1, 311.5, 134.3, 44.4, 135.5, 109.2, 4.9],
    "2:PIRATE_SECTOR:5": [1000, 642.5, 96.4, 641, 466.4, 65.6, 465.5, 12.8, 509.1, 380.5, 164, 54.4, 163, 133.4, 4.9],
    "2:PIRATE_SECTOR:6": [1000, 757.9, 113.6, 756.5, 550.2, 77.4, 549, 12.9, 600.4, 448.6, 193.1, 64, 192, 156.8, 4.9],
    "2:PIRATE_SECTOR:7": [1000, 876.1, 126.9, 878, 638.4, 90.8, 637.5, 12.9, 691.8, 516.8, 220.5, 74.5, 219, 177, 4.9],
    "2:REBEL_SECTOR:2": [1000, 291.7, 45.5, 290.5, 214.7, 33.8, 214, 13, 241.6, 179.1, 76, 27.5, 75, 63.7, 4.9],
    "2:REBEL_SECTOR:3": [1000, 405, 60.9, 403, 297.2, 43.6, 297, 12.9, 335, 247.5, 104.6, 36.4, 103.5, 87.1, 4.9],
    "2:REBEL_SECTOR:4": [1000, 521.3, 75.8, 520, 379.6, 55.1, 379, 12.9, 431.4, 316.4, 132.4, 45.3, 134, 110.4, 4.9],
    "2:REBEL_SECTOR:5": [1000, 635.7, 94.9, 636.5, 463.5, 67.4, 463, 13, 525.2, 385.5, 161.8, 54.9, 161, 134.5, 4.9],
    "2:REBEL_SECTOR:6": [1000, 750.1, 111.8, 753, 546.7, 79.6, 546.5, 13, 619.5, 454.5, 190.5, 64.6, 189.5, 158.2, 4.9],
    "2:REBEL_SECTOR:7": [1000, 857.4, 127.1, 856, 627.7, 92.8, 629, 13, 709, 521.4, 216.7, 75.5, 216, 179.9, 4.9],
    "2:REBEL_SECTOR_MINIBOSS:5": [1000, 648.3, 90.4, 643, 469.1, 67.7, 469, 13, 542, 395.1, 164, 56.3, 161.5, 138.2, 4.9],
    "2:REBEL_SECTOR_MINIBOSS:6": [1000, 764.7, 106.3, 757.5, 553.3, 79.7, 552.5, 13, 639.2, 465.6, 193, 66.1, 189, 162.5, 4.9],
    "2:REBEL_SECTOR_MINIBOSS:7": [1000, 875.7, 122.6, 873, 636.1, 93, 639, 13, 733.5, 534.9, 219.2, 74.1, 213.5, 184.7, 4.9],
    "2:ROCK_HOME:5": [1000, 593.6, 75.2, 595, 421.4, 62.4, 420, 12, 487.3, 350.4, 155.5, 52, 154, 128.9, 4.9],
    "2:ROCK_HOME:6": [1000, 699.9, 88.2, 701, 496.6, 73.3, 494, 12, 574.3, 412.5, 182.8, 61.2, 182, 151.4, 4.9],
    "2:ROCK_HOME:7": [1000, 803.3, 103.1, 804.5, 571, 85.1, 570, 12, 659.2, 473.5, 209.5, 71.6, 211, 173.3, 4.9],
    "2:ROCK_SECTOR:2": [1000, 291.4, 41.7, 291, 204.5, 32.4, 203, 12, 237.4, 169.2, 77.5, 26.5, 77, 63.9, 4.9],
    "2:ROCK_SECTOR:3": [1000, 403.5, 54.5, 403.5, 281.3, 41.2, 281, 12, 327.9, 232.2, 105.8, 34.5, 106, 87, 4.9],
    "2:ROCK_SECTOR:4": [1000, 515.3, 69.9, 516, 358.2, 53.2, 356, 12, 419.1, 295.5, 134.3, 43.2, 135, 109.9, 4.9],
    "2:ROCK_SECTOR:5": [1000, 629.7, 84.1, 632, 437.8, 64.6, 438, 12, 510.9, 359.8, 163.6, 54.2, 164, 133.6, 4.9],
    "2:ROCK_SECTOR:6": [1000, 742.5, 98.9, 746.5, 516.2, 76.1, 517, 12, 602.3, 423.8, 192.5, 64, 193, 157.1, 4.9],
    "2:ROCK_SECTOR:7": [1000, 856.4, 109.6, 863, 595.8, 85.9, 595, 12, 692.6, 487.8, 221.5, 72.7, 221, 180.2, 4.9],
    "2:SLUG_HOME:4": [1000, 454.7, 65.2, 452, 379.9, 51.7, 379, 13.8, 370.8, 313.5, 111.5, 41.5, 109, 92.2, 4.9],
    "2:SLUG_HOME:5": [1000, 554.1, 78.6, 549.5, 465.2, 64.7, 462, 13.8, 451.3, 383.1, 137.6, 50.3, 134, 114.2, 4.9],
    "2:SLUG_HOME:6": [1000, 654.5, 92.7, 649, 549.9, 76.5, 546, 13.8, 532.9, 452.5, 162.5, 59.4, 158, 134.7, 4.9],
    "2:SLUG_HOME:7": [1000, 758.9, 109.3, 750, 633.6, 87.3, 633, 13.8, 617.8, 522.1, 186.4, 69.2, 182, 154, 4.9],
    "2:SLUG_SECTOR:4": [1000, 451.7, 73.3, 450, 375.6, 57.7, 374, 13.6, 368.1, 309.5, 113, 44.7, 111, 93.3, 4.9],
    "2:SLUG_SECTOR:5": [1000, 550.3, 89.1, 546, 458.5, 70.1, 456, 13.6, 450.4, 379.9, 137.2, 53.5, 135, 113.8, 4.9],
    "2:SLUG_SECTOR:6": [1000, 649.6, 105, 645.5, 541.5, 82.6, 539, 13.6, 531.5, 448.3, 161.9, 63, 160, 134.1, 4.9],
    "2:SLUG_SECTOR:7": [1000, 750.5, 122.4, 744.5, 624.2, 93.9, 625, 13.6, 613.7, 516.4, 186.5, 73.2, 183, 153.6, 4.9],
    "2:STANDARD_SPACE:1": [1000, 326.6, 42.9, 326, 232.1, 33.6, 231, 12.8, 261.2, 191.2, 81.9, 27.8, 80, 66.8, 4.9],
    "2:ZOLTAN_HOME:3": [1000, 379, 53.6, 376, 291, 45.3, 289, 13.4, 301.9, 233.2, 97.1, 34.4, 96, 78.3, 4.9],
    "2:ZOLTAN_HOME:4": [1000, 488.9, 69.4, 486, 373.5, 60.3, 374, 13.4, 389.7, 299.1, 123.4, 43.2, 122, 99.2, 4.9],
    "2:ZOLTAN_HOME:5": [1000, 602.7, 82.1, 601, 461, 70.1, 459, 13.4, 479.8, 368.4, 152.4, 52.1, 149, 123, 4.9],
    "2:ZOLTAN_HOME:6": [1000, 713.1, 97, 711, 545.3, 82.7, 543, 13.4, 568, 436, 179.9, 61.5, 175.5, 145.2, 4.9],
    "2:ZOLTAN_HOME:7": [1000, 815.4, 109.7, 812, 627.3, 94, 621, 13.4, 650.5, 503.4, 207.4, 71.8, 203, 167.5, 4.9],
    "2:ZOLTAN_SECTOR:2": [1000, 269.8, 39.7, 268, 208.8, 33.4, 207, 13.4, 217.5, 168.5, 70.8, 25.6, 68, 57.2, 4.9],
    "2:ZOLTAN_SECTOR:3": [1000, 378.7, 57.2, 377, 292.3, 46, 289, 13.3, 305.9, 236.4, 97.7, 34.1, 96, 79.1, 4.9],
    "2:ZOLTAN_SECTOR:4": [1000, 487.2, 72.4, 484, 378, 59.9, 376, 13.4, 393.5, 305.8, 124.4, 45, 121, 100.9, 4.9],
    "2:ZOLTAN_SECTOR:5": [1000, 596.4, 85.9, 594, 460.9, 70.3, 459, 13.4, 483.7, 373.7, 152.3, 53.9, 150, 123.8, 4.9],
    "2:ZOLTAN_SECTOR:6": [1000, 705.7, 101.6, 703.5, 545.2, 83.1, 543.5, 13.4, 572.6, 442.1, 179.8, 63.6, 177, 146.2, 4.9],
    "2:ZOLTAN_SECTOR:7": [1000, 819.2, 119.9, 814, 630.5, 97.5, 626, 13.4, 665.8, 512.7, 207.5, 72.7, 205.5, 168.8, 4.9],
};
return { YARDSTICK_MAPS, YARDSTICK_EACH, YARDSTICKS };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const yardsticksModule = (() => {
const { YARDSTICKS, YARDSTICK_MAPS, YARDSTICK_EACH } = yardsticksDataModule;
const { payout } = runsumModule;
const { YARD_KEYS, yardClasses, yardLayer, yardLine, yardScaled } = yardlayersModule;
// The yardsticks a sector's scrap is read against: the game's own numbers, never other players' runs.
//
// They come from sector maps FTL itself generated (yardsticks-data.ts, made by scripts/yardsticks.ts from the maps a
// development build of FTL: Rewind wrote down): for every difficulty, kind of sector and sector number,
//   the ceiling          every beacon's scrap together: what the sector holds
//   the best route       the most scrap a route from the start to the exit can take without a dive
//   the shortest route   the scrap on the way to the exit with the fewest jumps (the best-paying of the ways that short)
// each the mean over the maps, with its standard deviation and median. The guide says how they are made
// (docs/sector-numbers.md). A page shows any of them together, each a layer of its own (yardlayers.ts).
//
// And one of the run's own (since 0.73): the map ceiling, all the scrap that the very maps it played held. FTL: Rewind
// counts it as the run arrives in a sector (META's sector_ceiling).
// (Called "mean" everywhere, to make clear that a yardstick is not based on the demo itself. `what`: what the number
// of one map is; `tip`: all of it in a tooltip.)
const NOT_OWN = "This is not the map that was played. It is the mean of 1,000 maps that FTL generated for the same kind of sector, sector number and difficulty.";
const YARDS = {
    short: { label: "Mean shortest route", name: "the mean shortest route",
        what: "the scrap on the quickest way from the start to the exit. About 5 jumps",
        tip: `Mean shortest route. The scrap on the quickest way from the start to the exit. That is about 5 jumps. If several ways are that short, the best-paying one counts. ${NOT_OWN}` },
    route: { label: "Mean best route", name: "the mean best route",
        what: "the most scrap a route can collect without diving. About 13 of 23 beacons",
        tip: `Mean best route. The most scrap a route from the start to the exit can take without a dive. It never jumps to a beacon the rebel fleet has taken. It visits about 13 of a sector's 23 beacons. ${NOT_OWN}` },
    ceiling: { label: "Mean ceiling", name: "the mean ceiling", what: "all the scrap the sector holds. More than any route can take",
        tip: `Mean ceiling. All the scrap a sector holds: every beacon's scrap added up. No route can take it all, because the rebel fleet is faster. ${NOT_OWN}` },
    map: { label: "Map ceiling", name: "the map ceiling", what: "all the scrap that this run's own map held, every beacon together. More than any route can take",
        tip: "Map ceiling. All the scrap that the map this run played held: every beacon's scrap added up. No route can take it all, because the rebel fleet is faster. What a fight pays is decided only when it ends, so it is counted as it is on average." },
};
// FTL's name of a sector's kind as the maps were measured: the first sector is always the starting kind, and a later
// sector of that name is a civilian one.
const kindOf = (n, type) => (n === 1 ? "STANDARD_SPACE" : !type || type === "STANDARD_SPACE" ? "CIVILIAN_SECTOR" : type);
function yardCell(key, difficulty, n, type) {
    if (key === "map")
        return null; // (a run's own: yardOf)
    const id = `${difficulty}:${kindOf(n, type)}:${n}`;
    if (!Object.hasOwn(YARDSTICKS, id))
        return null;
    const v = YARDSTICKS[id];
    return key === "ceiling" ? { maps: v[0], mean: v[1], sd: v[2], median: v[3], plain: v[8] }
        : key === "route" ? { maps: v[0], mean: v[4], sd: v[5], median: v[6], plain: v[9] }
            : v.length > 13 ? { maps: v[0], mean: v[10], sd: v[11], median: v[12], plain: v[13] } : null;
}
function yardOf(key, difficulty, sectors) {
    const cells = sectors.map((x) => key !== "map" ? yardCell(key, difficulty, x.n, x.type) : x.ceiling ? { maps: 1, mean: x.ceiling, sd: 0, median: x.ceiling, plain: x.ceiling } : null);
    return cells.some(Boolean) ? { key, ...YARDS[key], cells } : null;
}
// Every yardstick a run's sectors have, from the lowest to the highest.
const yardsOf = (difficulty, sectors) => YARD_KEYS.map((k) => yardOf(k, difficulty, sectors)).filter((y) => !!y);
function yardMeans(key, counts) {
    const byN = new Map(), byKind = new Map();
    for (const r of counts) {
        const cell = yardCell(key, r.difficulty, r.n, r.type ?? undefined), unit = payout(r.difficulty, r.n);
        if (!cell || !unit || !(r.c > 0))
            continue;
        const a = byN.get(r.n) ?? [0, 0, 0];
        byN.set(r.n, [a[0] + cell.mean * r.c, a[1] + (cell.mean / unit) * r.c, a[2] + r.c]);
        // (A dashboard's kinds: START for the first sector, FTL's name else.)
        const kind = r.n === 1 ? "START" : kindOf(r.n, r.type ?? undefined), k = byKind.get(kind) ?? [0, 0];
        byKind.set(kind, [k[0] + (cell.mean / unit) * r.c, k[1] + r.c]);
    }
    if (!byN.size)
        return null;
    const at = (i) => [1, 2, 3, 4, 5, 6, 7, 8].map((n) => { const a = byN.get(n); return a ? a[i] / a[2] : null; });
    return { key, ...YARDS[key], scrap: at(0), pay: at(1), kinds: Object.fromEntries([...byKind].map(([k, v]) => [k, v[0] / v[1]])) };
}
return { YARDS, yardsOf };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(const versusModule = (() => {
const { html } = markupModule;
const { YARD_KEYS, yardClasses } = yardlayersModule;
// What a page's boxes compare with, and each box's own switch "Compare with". Every box that can compare has one, and
// each stands for its box alone: a text like sectors.route-ceiling-player_kinds.route names the boxes that compare,
// each with what it compares with; a box that isn't named compares with nothing. (A text without a box's name, as
// links were before: every box that has it.) Any of a box's choices together: the game's yardsticks (yardsticks.ts)
// are layers of the box, each shown or hidden by a click without loading the page again, and a run's boxes have the
// player's other runs too. Never other players' runs: how they play isn't known, so their numbers say little.
//
// The demo site's pages have the text in their address (?vs=, pages.ts; public/compare.js switches), a run's report
// in what the game wrote into the file (page-report.ts, which switches itself). Nothing here needs the server.
const vsOf = (text, boxes) => {
    const named = {}, every = [];
    for (const part of (text ?? "").split("_")) {
        const dot = part.indexOf("."), keys = part.slice(dot + 1).split(/[^a-z]+/);
        if (dot < 0)
            every.push(...keys);
        else
            named[part.slice(0, dot)] = keys;
    }
    return Object.fromEntries(Object.entries(boxes).map(([box, offered]) => {
        const asked = [...every, ...(Object.hasOwn(named, box) ? named[box] : [])];
        return [box, { player: offered.includes("player") && asked.includes("player"), yards: YARD_KEYS.filter((k) => offered.includes(k) && asked.includes(k)) }];
    }));
};
const vsKeys = (now) => [...now.yards, ...(now.player ? ["player"] : [])].join("-");
const vsText = (all) => Object.entries(all).map(([box, now]) => [box, vsKeys(now)]).filter(([, keys]) => keys).map(([box, keys]) => `${box}.${keys}`).join("_");
const vsWith = (now, k) => (k === "none" ? { player: false, yards: [] } : k === "player" ? { ...now, player: !now.player }
    : { ...now, yards: now.yards.includes(k) ? now.yards.filter((x) => x !== k) : [...now.yards, k] });
const vsHas = (now, k) => (k === "none" ? !now.player && !now.yards.length : k === "player" ? now.player : now.yards.includes(k));
// Each box's switch (on its frame), the classes of the box (the style sheet shows the layers by them) and whether it
// compares with the player's runs. Each link leads to the page with that one switched in that box: on if it is off,
// off if it is on. `href`: the page with that text, at a box.
const vsBoxes = (all, boxes, labels, href) => Object.fromEntries(Object.entries(boxes).filter(([, offered]) => offered.length > 1).map(([box, offered]) => {
    const now = all[box];
    return [box, { player: now.player, cls: `yroot ${yardClasses(now.yards)}${now.player ? " yon-player" : ""}`,
            bar: html `<p class="vs" data-box="${box}"><span class="label">Compare with</span>${offered.map((k) => html `<a class="chip${vsHas(now, k) ? " on" : ""}" data-vs="${k}" href="${href(vsText({ ...all, [box]: vsWith(now, k) }) || null, box)}" title="${labels[k][1]}"${vsHas(now, k) ? html ` aria-current="true"` : ""}>${labels[k][0]}</a>`)}</p>` }];
}));
return { vsOf, vsWith, vsHas, vsBoxes };
})();
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report({
const { html, ticks, fileSize } = markupModule;
const { shipLabel } = shipsModule;
const { fromMeta, summarizeMarks, withMoments, lastRun, lostAt, runTicks, L } = runsumModule;
const { logLines } = runlogModule;
const { compareOf } = compareModule;
const { readMeans } = meansfileModule;
const { notesPanel } = notesModule;
const { runView, factsView, howLost } = runModule;
const { legacyView } = runLegacyModule;
const { packedActs, paceOf } = paceModule;
const { battlesOf } = battlesModule;
const { bookOf } = eventbookModule;
const { wireKinds } = pageKindsModule;
const { yardsOf, YARDS } = yardsticksModule;
const { yardClasses } = yardlayersModule;
const { vsOf, vsBoxes, vsWith, vsHas } = versusModule;
// A run's report: the HTML file FTL: Rewind writes of a demo (REPORT in its demo browser). This is the script in that file.
// It draws the run as the demo site's page of it does, from what the game put into the file: the demo's HEAD and META, its
// markers and log, the player's other runs as numbers where the player wanted them in it (meansfile.ts), and the demo
// itself for its button. It loads nothing from anywhere. scripts/report.ts makes the file's template of it.
//
// What a run is compared with is the site's too: every box that can compare has its own switch "Compare with"
// (versus.ts), with the game's own yardsticks (yardsticks.ts: they come with the template) and the player's other
// runs. A click switches one at once: a yardstick is a layer of its box, shown or hidden; with the player's runs a
// box is drawn anew.
const HOME = "https://github.com/strcat32/FTL-Rewind";
// Where the guide says how the sector numbers are made.
const DOCS = `${HOME}/blob/main/docs/sector-numbers.md`;
const VS_LABEL = {
    none: ["Nothing", "No comparison. Only this box's own numbers."],
    player: ["This player's runs", "This player's other runs, from their own demos. FTL: Rewind counted them when it made this report."],
    short: [YARDS.short.label, YARDS.short.tip],
    route: [YARDS.route.label, YARDS.route.tip],
    ceiling: [YARDS.ceiling.label, YARDS.ceiling.tip],
    map: [YARDS.map.label, YARDS.map.tip],
};
function page(d, demo) {
    const m = d.meta, head = d.head, int = (k) => (/^-?\d{1,12}$/.test(m[k] ?? "") ? Number(m[k]) : null);
    const marks = d.marks.map(([tick, kind, value]) => ({ tick, kind, value }));
    const log = d.log.map(([tick, kind, value, text]) => ({ tick, kind, value, text }));
    const own = lastRun(marks, log), modded = !!head.data && head.data !== "vanilla";
    const read = fromMeta(m, { log: { entries: own.log, timer: own.timer }, modded }) ?? summarizeMarks(marks, log), s = read && withMoments(read, marks, log);
    const result = m.result ?? "unfinished", difficulty = int("difficulty") ?? 0, sector = int("sector"), play = runTicks(m, lostAt(marks));
    const how = result === "defeat" && s ? howLost(s, sector) : null;
    // (The notes' moments, where META has none: the log's, when it has one for each note of the run.)
    const written = String(m.notes ?? "").split("\n").filter((t) => t.trim()).length;
    const moments = [own.log, log].map((es) => es.filter((e) => e.kind === L.note).map((e) => (e.value > 0 ? e.value : e.tick))).find((x) => x.length === written) ?? null;
    if (d.legacy)
        return { page: html `<h1>${shipLabel(m.ship)}, ${result}</h1>${legacyView({ s, head, meta: m, difficulty, result, sector, play, size: d.size, sha256: d.sha256, moments })}`, boxes: {}, now: {}, draw: null };
    // (Time the demo has no ticks for: the run's demos before it, and the time between its sessions.)
    const before = int("timer_before") ?? 0, away = Math.max(0, (int("timer_away") ?? 0) - before);
    const aside = [...(before > 0 ? [`${ticks(before)} of it before this demo`] : []), ...(away >= 60 ? [`${ticks(away)} of it between sessions`] : [])];
    const facts = factsView({
        player: m.player, ship: html `${shipLabel(m.ship)}${m.ship_name ? html ` <span class="muted">“${m.ship_name}”</span>` : ""}`, difficulty,
        result: html `<span class="res ${result}">${result}</span>${how ? html ` <span class="muted">${how}</span>` : ""}`,
        sector, score: int("score"), time: html `${ticks(play)}${aside.length ? html ` <span class="muted">(${aside.join("; ")})</span>` : ""}`,
        seed: m.run_seed, played: m.start, comment: m.comment,
        length: int("ticks"), advanced: m.advanced_edition === "1", paused: int("pauses") ? `${int("pauses")} times` : m.paused === "1" ? "yes" : "never",
        sessions: int("sessions"), restarts: int("restarts"), speed: m.speedhack === "1", code: m.cycle_code ? ["Run code", m.cycle_code] : null,
        rules: modded ? "Modded" : head.data ? "Vanilla" : null, mods: m.game_file && m.game_mods ? m.game_mods : null,
        build: `${head.rewind ?? "?"}${head.build ? ` (${head.build})` : ""}`, game: head.game, platform: head.platform,
        gameFile: m.game_file ? html `${m.game_file}${m.game_file_sha ? html ` <span class="muted">SHA-256 ${m.game_file_sha}</span>` : ""}` : null,
        size: d.size, sha256: d.sha256,
    }, { open: m.continues ? [["Goes on from", m.continues]] : [], technical: d.file ? [["Demo", d.file]] : [], bare: !d.technical });
    // (A run is compared with the runs that ended as it did: one that isn't over with none.)
    const file = d.numbers && ["victory", "defeat"].includes(result) ? readMeans(d.numbers.csv) : null;
    const cmp = file ? compareOf(file.parts, m.ship ?? "", difficulty, result, { name: file.name || d.numbers.file, about: file.about, sources: file.sources, file: d.numbers.file, problems: file.problems, picked: d.numbers.picked || null }) : null;
    // Each box has its own switch, as on the site: the run's numbers and its milestones beside the player's other runs
    // (where the file has them), its sectors and its kinds of sector beside those and the game's yardsticks.
    const yards = s ? yardsOf(difficulty, s.sectors) : [];
    const mine = cmp ? ["player"] : [], game = yards.map((y) => y.key);
    const boxes = s ? { numbers: ["none", ...mine], sectors: ["none", ...mine, ...game], kinds: game.length ? ["none", ...mine, ...game] : [], milestones: ["none", ...mine] } : {};
    // (`whole`: with the full log, which is long. A box drawn anew for its switch needs none.)
    const packed = d.acts ? packedActs(Uint8Array.from(atob(d.acts), (c) => c.charCodeAt(0))) : null, pace = s ? paceOf(marks, log, m, packed) : null;
    const battles = s ? battlesOf(marks, log) : null, events = s ? bookOf(marks, log, s.sectors) : null;
    const draw = !s ? null : (now, whole) => runView({ pace, battles, events, s, difficulty, result, sector, score: int("score"), play, meta: m,
        log: whole && d.fullLog ? logLines(marks, log, s.sectors) : null, cmp: Object.values(now).some((x) => x.player) ? cmp : null,
        vs: vsBoxes(now, boxes, VS_LABEL, (_vs, box) => `#${box}`), yards, docs: DOCS, credits: true });
    const now = vsOf(d.vs, boxes);
    return { boxes, now, draw, page: html `<h1>${shipLabel(m.ship)}, ${result}</h1>
    ${demo ? html `<p><button type="button" id="save">Save the demo</button> <span class="muted small">The run itself, ${fileSize(d.size)}: <a href="${HOME}" rel="noopener noreferrer">FTL: Rewind</a> plays it in the game.</span></p>` : ""}
    ${facts}
    ${notesPanel(m, "", false, { moments, sectors: s?.sectors })}
    ${draw ? html `<div id="report">${draw(now, true)}</div>` : html `<p class="muted">The demo has no time line.</p>`}` };
}
// "Compare with": a click on a box's switch. A yardstick is a layer of the box: its classes say which show (the
// style sheet hides the others), and the highest one shown picks each chart's scale. The player's other runs change
// a box's whole content: the box is drawn anew, and takes over the tabs that were open. The footnote that says whose
// numbers those are is there while any box compares with them.
function wireVs(main, drawn) {
    const draw = drawn.draw;
    if (!draw)
        return;
    let now = drawn.now;
    main.addEventListener("click", (e) => {
        const a = e.target?.closest?.(".vs[data-box] a.chip[data-vs]"), root = a?.closest(".yroot"), box = a?.closest(".vs")?.dataset.box ?? "", k = a?.dataset.vs;
        if (!a || e.defaultPrevented || e.button !== 0)
            return;
        e.preventDefault();
        if (!root || !Object.hasOwn(now, box) || !drawn.boxes[box]?.includes(k))
            return;
        const next = vsWith(now[box], k), anew = next.player !== now[box].player;
        now = { ...now, [box]: next };
        if (!anew) {
            for (const c of [...root.classList])
                if (/^(ytop|yon)-/.test(c))
                    root.classList.remove(c);
            root.classList.add(...yardClasses(next.yards).split(" "), ...(next.player ? ["yon-player"] : []));
            for (const chip of root.querySelectorAll(".vs[data-box] a.chip[data-vs]")) {
                const on = vsHas(next, chip.dataset.vs);
                chip.classList.toggle("on", on);
                if (on)
                    chip.setAttribute("aria-current", "true");
                else
                    chip.removeAttribute("aria-current");
            }
            return;
        }
        const other = document.createElement("template");
        other.innerHTML = draw(now, false).s;
        const fresh = other.content.getElementById(root.id);
        if (!fresh)
            return;
        for (const i of root.querySelectorAll("input[type=radio][id]:checked")) {
            const twin = fresh.querySelector(`#${CSS.escape(i.id)}`);
            if (twin)
                twin.checked = true;
        }
        root.replaceWith(fresh);
        fresh.querySelector(`.vs[data-box] a.chip[data-vs="${k}"]`)?.focus({ preventScroll: true });
        const note = document.getElementById("compared"), freshNote = other.content.getElementById("compared");
        if (note && freshNote)
            note.replaceWith(freshNote);
        else if (freshNote)
            document.getElementById("report")?.append(freshNote);
        else
            note?.remove();
    });
}
// The demo as the game embedded it, saved under its own name.
function save(d, packed) {
    const bytes = Uint8Array.from(atob(packed), (c) => c.charCodeAt(0));
    const link = document.createElement("a"), url = URL.createObjectURL(new Blob([bytes], { type: "application/octet-stream" }));
    link.href = url;
    link.download = d.file || "run.dem";
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 60000);
}
const text = (id) => document.getElementById(id).textContent.trim();
const main = document.querySelector("main");
try {
    const d = JSON.parse(text("run")), packed = text("demo");
    const drawn = page(d, packed !== "");
    main.innerHTML = drawn.page.s;
    wireVs(main, drawn);
    document.getElementById("made").textContent = `Report made by FTL: Rewind ${d.by} on ${d.made.slice(0, 10)}.`;
    document.getElementById("save")?.addEventListener("click", () => save(d, packed));
    const log = document.getElementById("log");
    if (log)
        wireKinds(log);
}
catch (e) {
    console.error(e);
    main.innerHTML = html `<p class="banner bad">This report can't be read: the file is damaged, or the browser too old for it.</p>`.s;
}
}
)rewind_report")
REWIND_REPORT_TEXT(R"rewind_report(</script>
</body></html>
)rewind_report")
REWIND_REPORT_UNITS(21.5, 28, 34, 40.5, 47, 53, 59.5, 65.5)
REWIND_REPORT_UNITS(15.5, 21.5, 28, 34, 40.5, 47, 53, 59.5)
REWIND_REPORT_UNITS(15.5, 15.5, 21.5, 28, 34, 40.5, 47, 53)
