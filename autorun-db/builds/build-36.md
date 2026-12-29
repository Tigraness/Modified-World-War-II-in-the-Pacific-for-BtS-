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
