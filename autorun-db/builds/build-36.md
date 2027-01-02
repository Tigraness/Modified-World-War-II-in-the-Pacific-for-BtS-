# Build 36

Branch build-36, made and compiled on Tigran's PC; pushed once, after he closes the build.
The two games side by side: https://claude.ai/artifact/7Qh42s1EugwjXF9mA6wgK5

## Games
- Game 1, 28 Dec 2026: 741a037, seed 1977453524, -NewGame -JapanRefuses, T22 to T176 in about 3 h 03. Allied conquest T176.
- Game 2, 29 Dec 2026: d78bafd, seed 2018608765, same switches, T22 to T183 in about 1 h 58. Allied conquest T183.
- Game 3, 29 Dec 2026: 4a66681, seed 1213794938, normal rules, T22 to T140 in about 1 h 05. Japan surrendered T140.
- Stability: 0 Python errors, no crash, no hang in all three. Summaries in build-36-games/.
- Game 1 already had the midget fix, American Caesar aboard submarines and helicopters, the first lone-ship rule and no
  free atomic bombers. Everything later is only in game 2, so game 1 is not a clean "before".

| | Game 1 | Game 2 |
|---|---|---|
| Japan refuses surrender | T160, 45 fanatic cities | T132, 80 fanatic cities |
| Japan's side at 6 victory cities | T124 | T131 |
| Battleships / carriers lost: Japan | 21 / 15 | 20 / 15 |
| America | 17 / 14 | 25 / 7 |
| Commonwealth | 12 / 2 | 12 / 2 |
| Lone ships ordered to port | 196 | 121 |
| Lone attacks out of port | 85 | 31 |
| Midget attacks survived / sunk | 4 / 5 | 4 / 9 |
| Atomic bombs: first, dropped, stopped | T133, 8, 0 | T117, 14, 4 |
| Fukkaku appeared, defenses held | 32, 24 of 48 | 29, 16 of 28 |

## Findings
- Interned units: USS New Jersey joined the neutral USSR in game 1 (about T96). Now they are disbanded; the one case in
  game 2 was a Vichy French Merchant Ship (T35). The log line names Vichy France twice: a wording fault only.
- Neutral means at war with nobody, so after Japan's defeat units of nations still at war (the two Chinas) are also
  disbanded if they end a turn in a neutral nation's borders.
- Britain handed Hanoi, Vientiane (T175) and Hue (T179) to France in game 2; in game 1 it kept Indochina.
- Late atomic bombs fell on occupied Allied cities in game 2: Canton T173, Kaifeng T177, Palembang T180.
- CHUNGKING fell to Japan T86 and T88.
- Not seen working: midget against a destroyer, an interned warship, postwar civics, technology gifts to the two Chinas,
  CALCUTTA to India (game 2 ended on the turn Japan gave up), handover of Richelieu and Le Fantasque.

## Game 3 (normal rules)
- Surrender waited only for America's atomic bombs from T112 to T139 (T110 and T111: also for the first Soviet city).
- The first bomb fell on Osaka, a home island city, as the new rule asks.
- Battleships / carriers lost (light carriers included): Japan 19 / 15, America 15 / 9, Commonwealth 9 / 1. Midget attacks 17, 10 sunk.
- CHUNGKING held all game (Japan took it T86 and T88 in games 1 and 2); the log shows 14 fighter flights to guard it.
- The new Golden Age rule was used by five nations: America T34, Thailand T56, Japan T60, the USSR T67, the Commonwealth T91.
- Myitkyina quest lost again T86. The game ran before the Myitkyina changes (f23919e to 8c6340e), which are not played yet.
- Worked for the first time: postwar civics, MacArthur as Japan's leader, technologies to both Chinas (12 and 16).
- Not reached: map of 1946, CALCUTTA to India, Thai cities. They need one more turn after the victory. No empty fort changed hands.

## Games 4 to 14 (29 to 31 Dec 2026)
Eleven more full games, all started as new games. Versions changed between them, so they are not one clean series.

| Run | Version | Rules | End |
|---|---|---|---|
| 29 Dec 1733 | 9a9cfb9 | normal | Japan surrendered T134 |
| 29 Dec 1941 | 4b97e58 | normal, one bomb enough | Japan surrendered T114 |
| 29 Dec 2134 | 84b1d25 | normal | surrender T125, stopped T176 |
| 30 Dec 0102 | 3f92159 | normal | surrender T124, Nationalist China won the civil war T173 |
| 30 Dec 1224 | 2e3f478 | normal | surrender T114, stopped T155 |
| 30 Dec 1529 | 42e546b | normal | Japan surrendered T119 |
| 30 Dec 1714 | 42e546b | Japan refuses | stopped by hand T110 |
| 30 Dec 1845 | 42e546b | Japan refuses | refused T116, conquest T140 |
| 30 Dec 1948 | 42e546b | normal | surrender T128, stopped T156 |
| 30 Dec 2109 | 42e546b | Japan refuses | refused T127, conquest T165 |
| 31 Dec 1040 | 42e546b | normal | Japan surrendered T121 |

- Versions are read from the branch history by start time. A game may also have held changes not yet committed.
- Stability: no Python errors, no crash and no hang in all eleven. 21 to 41 seconds a turn.
- Not entered: two one-turn tests (30 Dec 1747 and 2330), and a game of 30 Dec morning whose run folder was not found.
- The games have no human player: "Japan" in every row is the AI.
- After the surrender Chiang gained cities in all four games that were played on and Mao gained none. Communist China was
  wiped out in two of them.
- The Myitkyina quest went to the Allies for the first time in game 30 Dec 1845.
- CALCUTTA went to India on T159 in both games that got that far.
- Not in any game: the last nine features (f82bb12f and the nine commits before it), installed 1 Jan 2027.

## Games 15 and 16 (1 Jan 2027)
Two normal new games: before and after the new bank and Rice rules. One game each with different seeds, so small gaps may be chance.

| | 2227, a71ebe2a (before) | 2352, 338913a3 (after) |
|---|---|---|
| End | surrender T119, 14:6 | surrender T115, 15:5 |
| Japan T22 to T60: population, production, commerce | 497, 1454, 1679 | 480, 1296, 1788 |
| Japan T62 to T112: population, production, commerce | 617, 1858, 2055 | 653, 1846, 2266 |
| Japan units, same spans | 497, 529 | 453, 480 |
| America production on T32, T42, T52 | 628, 809, 934 | 621, 773, 859 |
| America production, average T62 to T112 | 1195 | 1264 |

- Rice log (after game only): Japan had 10 copies T22, 21 T32 to T72, 19 T102, 11 T104, 17 T112. France supplied 7 to 9 of them
  from T32 to T103: eight deals for nothing, one for Gold, one for Dye. War between France and Japan on T104 ended them all.
- TOKYO was sick on 7 turns. T104 made six cities sick for one turn. Mandalay and Myitkyina were sick longer.
- The famine ran T90 to T105. Hanoi fell from size 15 to 9.
- No Python errors. Not in either game: silver for the bank and the Gold for Rice swap (9f2cf97a).

## Game 17 (2 Jan 2027, run 0031)
A normal new game on 3bb60942, the last rules of build 36: silver for the bank and the Gold for Rice swap are in.
- Japan surrendered T127, victory cities 14 : 6. Two bombs went off (Hiroshima T125, TOKYO T126) and four more were met by fighters.
- America held MIDWAY all game. MANILA came back only on T116, so Japan won the Philippines quest on T95.
- France swapped one Rice for one Gold with the USSR on T22, T42, T62 and T82. Japan made no such swap.
- No Python errors.
