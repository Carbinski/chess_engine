# Tournament, 13 December 2026

Round robin of the latest subversion of each major C++ engine. The match was stopped early, after 12,205 of 22,000 planned games. These numbers are the finished games from that run.

## Setup

- Engines: `arcane-v1`, `black-magic-v2`, `cantrip-v4`, `dumbledore-v1`, `eldritch-v2`, `freya-v7`, `ganymede-v3`, `helios-v5`, `icarus-v2`, `jinx-v8`, `kratos-v7`
- Time control: `10+0.1`
- Schedule: 200 rounds planned, two games per opening, concurrency 8
- Openings: `books/UHO_Lichess_4852_v1.epd`
- Started: 2026-12-13 13:55 local time
- Stopped: 2026-12-13 21:02 local time, after 7 hours 6 minutes

Five games were still in progress when the match stopped: 12203, 12204, 12206, 12207, and 12208. One opening pair, game 12205 between `icarus-v2` and `jinx-v8`, finished only the first game. That game counts in the standings and in Games and Points. It is omitted from Ptnml.

`logs/` is gitignored. The local copies from this run are:

- results: `logs/2026-12-13-15-57-jinx/2026-12-13-13-55-tournament-results.txt`
- fastchess log: `logs/2026-12-13-15-57-jinx/2026-12-13-13-55-tournament.txt`
- PGN: `logs/2026-12-13-13-55-arcane-v1-vs-cantrip-v4/2026-12-13-13-55-tournament.pgn`

## How to read a pairing

Each pairing is from the first engine's point of view. The first engine is the earlier name in the list above. `Elo +/- X` is a 95% interval. The result is noise when the interval covers 0. `LOS` is the chance the first engine is stronger. `Ptnml(0-2)` counts opening pairs scored 0, 0.5, 1, 1.5, and 2 for the first engine.

Elo uses the same pentanomial formulas fastchess prints. When a confidence bound reaches 0% or 100%, the interval is unbounded and is written as `inf`.

## Standings

| Rank | Engine | Games | Wins | Draws | Losses | Points | Score |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | kratos-v7 | 2216 | 1772 | 263 | 181 | 1903.5 | 85.9% |
| 2 | jinx-v8 | 2219 | 1692 | 277 | 250 | 1830.5 | 82.5% |
| 3 | icarus-v2 | 2217 | 1653 | 316 | 248 | 1811.0 | 81.7% |
| 4 | helios-v5 | 2218 | 1548 | 312 | 358 | 1704.0 | 76.8% |
| 5 | ganymede-v3 | 2220 | 1043 | 301 | 876 | 1193.5 | 53.8% |
| 6 | freya-v7 | 2220 | 938 | 342 | 940 | 1109.0 | 50.0% |
| 7 | eldritch-v2 | 2220 | 738 | 400 | 1082 | 938.0 | 42.3% |
| 8 | dumbledore-v1 | 2220 | 346 | 404 | 1470 | 548.0 | 24.7% |
| 9 | cantrip-v4 | 2220 | 312 | 438 | 1470 | 531.0 | 23.9% |
| 10 | black-magic-v2 | 2220 | 137 | 583 | 1500 | 428.5 | 19.3% |
| 11 | arcane-v1 | 2220 | 32 | 352 | 1836 | 208.0 | 9.4% |

`kratos-v7` finished first. Against `jinx-v8`, `jinx-v8` scored 97.0/222 (43.69%), Elo -44.06 +/- 40.71. That interval does not cover 0.

Four pairings have a 95% interval that covers 0:

- `cantrip-v4` vs `dumbledore-v1`: 101.0/222 (45.50%), Elo -31.39 +/- 32.59
- `freya-v7` vs `ganymede-v3`: 103.5/222 (46.62%), Elo -23.51 +/- 36.46
- `icarus-v2` vs `jinx-v8`: 105.5/221 (47.74%), Elo -17.39 +/- 41.35
- `icarus-v2` vs `kratos-v7`: 98.5/220 (44.77%), Elo -36.46 +/- 37.73

## Pairwise results

| Pair | Games | Wins | Losses | Draws | Points | Score | Elo +/- | LOS | Ptnml(0-2) | Interval covers 0 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | --- | --- |
| arcane-v1 vs black-magic-v2 | 222 | 6 | 67 | 149 | 80.5 | 36.26% | -97.98 +/- 26.07 | 0.00 % | [12, 41, 55, 2, 1] | no |
| arcane-v1 vs cantrip-v4 | 222 | 5 | 136 | 81 | 45.5 | 20.50% | -235.49 +/- 38.07 | 0.00 % | [42, 49, 18, 2, 0] | no |
| arcane-v1 vs dumbledore-v1 | 222 | 4 | 155 | 63 | 35.5 | 15.99% | -288.18 +/- 43.87 | 0.00 % | [52, 50, 7, 1, 1] | no |
| arcane-v1 vs eldritch-v2 | 222 | 4 | 189 | 29 | 18.5 | 8.33% | -416.56 +/- 60.97 | 0.00 % | [79, 27, 5, 0, 0] | no |
| arcane-v1 vs freya-v7 | 222 | 3 | 207 | 12 | 9.0 | 4.05% | -549.65 +/- 121.29 | 0.00 % | [97, 12, 1, 0, 1] | no |
| arcane-v1 vs ganymede-v3 | 222 | 4 | 208 | 10 | 9.0 | 4.05% | -549.65 +/- 126.79 | 0.00 % | [98, 10, 2, 0, 1] | no |
| arcane-v1 vs helios-v5 | 222 | 2 | 216 | 4 | 4.0 | 1.80% | -694.56 +/- inf | 0.00 % | [106, 4, 0, 0, 1] | no |
| arcane-v1 vs icarus-v2 | 222 | 2 | 219 | 1 | 2.5 | 1.13% | -777.40 +/- inf | 0.00 % | [108, 1, 2, 0, 0] | no |
| arcane-v1 vs jinx-v8 | 222 | 2 | 219 | 1 | 2.5 | 1.13% | -777.40 +/- inf | 0.00 % | [108, 1, 2, 0, 0] | no |
| arcane-v1 vs kratos-v7 | 222 | 0 | 220 | 2 | 1.0 | 0.45% | -937.76 +/- inf | 0.00 % | [109, 2, 0, 0, 0] | no |
| black-magic-v2 vs cantrip-v4 | 222 | 21 | 60 | 141 | 91.5 | 41.22% | -61.68 +/- 25.23 | 0.00 % | [6, 40, 52, 13, 0] | no |
| black-magic-v2 vs dumbledore-v1 | 222 | 20 | 78 | 124 | 82.0 | 36.94% | -92.93 +/- 27.95 | 0.00 % | [12, 44, 45, 10, 0] | no |
| black-magic-v2 vs eldritch-v2 | 222 | 4 | 138 | 80 | 44.0 | 19.82% | -242.79 +/- 37.76 | 0.00 % | [43, 49, 18, 1, 0] | no |
| black-magic-v2 vs freya-v7 | 222 | 6 | 179 | 37 | 24.5 | 11.04% | -362.56 +/- 60.87 | 0.00 % | [73, 30, 6, 1, 1] | no |
| black-magic-v2 vs ganymede-v3 | 222 | 6 | 195 | 21 | 16.5 | 7.43% | -438.13 +/- 84.75 | 0.00 % | [86, 21, 2, 0, 2] | no |
| black-magic-v2 vs helios-v5 | 222 | 3 | 212 | 7 | 6.5 | 2.93% | -608.21 +/- 177.46 | 0.00 % | [102, 7, 1, 0, 1] | no |
| black-magic-v2 vs icarus-v2 | 222 | 3 | 213 | 6 | 6.0 | 2.70% | -622.52 +/- 143.28 | 0.00 % | [102, 6, 3, 0, 0] | no |
| black-magic-v2 vs jinx-v8 | 222 | 4 | 208 | 10 | 9.0 | 4.05% | -549.65 +/- 149.26 | 0.00 % | [99, 10, 0, 0, 2] | no |
| black-magic-v2 vs kratos-v7 | 222 | 3 | 211 | 8 | 7.0 | 3.15% | -594.94 +/- 160.67 | 0.00 % | [101, 8, 1, 0, 1] | no |
| cantrip-v4 vs dumbledore-v1 | 222 | 62 | 82 | 78 | 101.0 | 45.50% | -31.39 +/- 32.59 | 2.85 % | [10, 32, 42, 22, 5] | yes |
| cantrip-v4 vs eldritch-v2 | 222 | 16 | 152 | 54 | 43.0 | 19.37% | -247.75 +/- 44.25 | 0.00 % | [48, 45, 15, 1, 2] | no |
| cantrip-v4 vs freya-v7 | 222 | 13 | 173 | 36 | 31.0 | 13.96% | -315.87 +/- 56.67 | 0.00 % | [68, 28, 12, 2, 1] | no |
| cantrip-v4 vs ganymede-v3 | 222 | 12 | 191 | 19 | 21.5 | 9.68% | -387.87 +/- 66.99 | 0.00 % | [81, 18, 11, 1, 0] | no |
| cantrip-v4 vs helios-v5 | 222 | 2 | 214 | 6 | 5.0 | 2.25% | -655.00 +/- 156.74 | 0.00 % | [103, 6, 2, 0, 0] | no |
| cantrip-v4 vs icarus-v2 | 222 | 3 | 210 | 9 | 7.5 | 3.38% | -582.55 +/- 173.70 | 0.00 % | [102, 6, 1, 1, 1] | no |
| cantrip-v4 vs jinx-v8 | 222 | 5 | 211 | 6 | 8.0 | 3.60% | -570.93 +/- 183.02 | 0.00 % | [102, 6, 1, 0, 2] | no |
| cantrip-v4 vs kratos-v7 | 222 | 3 | 211 | 8 | 7.0 | 3.15% | -594.94 +/- 160.67 | 0.00 % | [101, 8, 1, 0, 1] | no |
| dumbledore-v1 vs eldritch-v2 | 222 | 12 | 163 | 47 | 35.5 | 15.99% | -288.18 +/- 53.16 | 0.00 % | [65, 25, 17, 4, 0] | no |
| dumbledore-v1 vs freya-v7 | 222 | 6 | 176 | 40 | 26.0 | 11.71% | -350.91 +/- 55.60 | 0.00 % | [70, 32, 7, 2, 0] | no |
| dumbledore-v1 vs ganymede-v3 | 222 | 7 | 183 | 32 | 23.0 | 10.36% | -374.85 +/- 59.39 | 0.00 % | [75, 27, 8, 1, 0] | no |
| dumbledore-v1 vs helios-v5 | 222 | 1 | 216 | 5 | 3.5 | 1.58% | -718.15 +/- 202.78 | 0.00 % | [105, 5, 1, 0, 0] | no |
| dumbledore-v1 vs icarus-v2 | 222 | 1 | 220 | 1 | 1.5 | 0.68% | -866.93 +/- inf | 0.00 % | [109, 1, 1, 0, 0] | no |
| dumbledore-v1 vs jinx-v8 | 222 | 2 | 213 | 7 | 5.5 | 2.48% | -638.04 +/- 212.35 | 0.00 % | [103, 7, 0, 0, 1] | no |
| dumbledore-v1 vs kratos-v7 | 222 | 2 | 213 | 7 | 5.5 | 2.48% | -638.04 +/- 142.06 | 0.00 % | [102, 7, 2, 0, 0] | no |
| eldritch-v2 vs freya-v7 | 222 | 47 | 102 | 73 | 83.5 | 37.61% | -87.91 +/- 36.21 | 0.00 % | [22, 33, 37, 16, 3] | no |
| eldritch-v2 vs ganymede-v3 | 222 | 30 | 137 | 55 | 57.5 | 25.90% | -182.60 +/- 41.04 | 0.00 % | [41, 33, 30, 6, 1] | no |
| eldritch-v2 vs helios-v5 | 222 | 8 | 197 | 17 | 16.5 | 7.43% | -438.13 +/- 80.95 | 0.00 % | [87, 17, 6, 0, 1] | no |
| eldritch-v2 vs icarus-v2 | 222 | 5 | 198 | 19 | 14.5 | 6.53% | -462.26 +/- 76.43 | 0.00 % | [88, 17, 6, 0, 0] | no |
| eldritch-v2 vs jinx-v8 | 222 | 5 | 204 | 13 | 11.5 | 5.18% | -505.02 +/- 92.74 | 0.00 % | [94, 11, 6, 0, 0] | no |
| eldritch-v2 vs kratos-v7 | 222 | 1 | 208 | 13 | 7.5 | 3.38% | -582.55 +/- 107.81 | 0.00 % | [98, 11, 2, 0, 0] | no |
| freya-v7 vs ganymede-v3 | 222 | 71 | 86 | 65 | 103.5 | 46.62% | -23.51 +/- 36.46 | 10.16 % | [16, 20, 48, 17, 10] | yes |
| freya-v7 vs helios-v5 | 222 | 13 | 182 | 27 | 26.5 | 11.94% | -347.16 +/- 56.76 | 0.00 % | [72, 26, 12, 1, 0] | no |
| freya-v7 vs icarus-v2 | 222 | 5 | 184 | 33 | 21.5 | 9.68% | -387.87 +/- 58.65 | 0.00 % | [76, 27, 8, 0, 0] | no |
| freya-v7 vs jinx-v8 | 222 | 8 | 202 | 12 | 14.0 | 6.31% | -468.77 +/- 93.93 | 0.00 % | [92, 12, 6, 0, 1] | no |
| freya-v7 vs kratos-v7 | 222 | 4 | 211 | 7 | 7.5 | 3.38% | -582.55 +/- 123.61 | 0.00 % | [100, 7, 4, 0, 0] | no |
| ganymede-v3 vs helios-v5 | 222 | 12 | 178 | 32 | 28.0 | 12.61% | -336.26 +/- 55.94 | 0.00 % | [71, 25, 14, 1, 0] | no |
| ganymede-v3 vs icarus-v2 | 222 | 10 | 186 | 26 | 23.0 | 10.36% | -374.85 +/- 64.36 | 0.00 % | [78, 22, 9, 2, 0] | no |
| ganymede-v3 vs jinx-v8 | 222 | 7 | 187 | 28 | 21.0 | 9.46% | -392.39 +/- 58.28 | 0.00 % | [76, 28, 7, 0, 0] | no |
| ganymede-v3 vs kratos-v7 | 222 | 14 | 195 | 13 | 20.5 | 9.23% | -397.01 +/- 77.97 | 0.00 % | [86, 12, 11, 1, 1] | no |
| helios-v5 vs icarus-v2 | 222 | 51 | 88 | 83 | 92.5 | 41.67% | -58.45 +/- 36.48 | 0.07 % | [19, 29, 38, 20, 5] | no |
| helios-v5 vs jinx-v8 | 222 | 50 | 99 | 73 | 86.5 | 38.96% | -77.97 +/- 34.15 | 0.00 % | [19, 31, 44, 14, 3] | no |
| helios-v5 vs kratos-v7 | 220 | 32 | 130 | 58 | 61.0 | 27.73% | -166.43 +/- 40.55 | 0.00 % | [37, 35, 28, 9, 1] | no |
| icarus-v2 vs jinx-v8 | 221 | 76 | 86 | 59 | 105.5 | 47.74% | -17.39 +/- 41.35 | 20.34 % | [18, 25, 32, 20, 15] | yes |
| icarus-v2 vs kratos-v7 | 220 | 59 | 82 | 79 | 98.5 | 44.77% | -36.46 +/- 37.73 | 2.77 % | [13, 38, 27, 23, 9] | yes |
| jinx-v8 vs kratos-v7 | 222 | 63 | 91 | 68 | 97.0 | 43.69% | -44.06 +/- 40.71 | 1.56 % | [22, 28, 25, 28, 8] | no |
