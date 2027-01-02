# Build 37

## Game 1 (2 Jan 2027, run 0714)
A normal new game on 8159febe (branch build-37), seed 1906922478. Later commits of build 37 are not in it. Logs: `raw/build-37-2027-01-02-T144/`.
- Japan surrendered T144 (early January 1947), victory cities 14 : 6. Japan's side still held SINGAPORE, BATAVIA, PEKING, NANKING, TOKYO and IWO JIMA.
- MIDWAY: America kept it through the quest (T40). A second Japanese task force (13 warships, 4 troops) sailed T43 and took it T48. America took it back T116.
- RANGOON changed hands four times (T24, T65, T99, T110). SHANGHAI fell T134, was lost T136 and fell again T143.
- Four bombs went off (Hiroshima T124, Nagasaki T131, Osaka T138, Sendai T141) and three were met by fighters.
- No Python errors. About 43 seconds a turn, against about 28 in the game before it.

Against the game before it (build 36, 3bb60942, run 0031). One game each with different seeds, so gaps may be chance.

| | Build 36, run 0031 | Build 37, run 0714 |
|---|---|---|
| End | T127, 14 : 6 | T144, 14 : 6 |
| Japan production on T22, before any play | 506 | 631 |
| America production on T22 | 249 | 396 |
| Japan production, average of T32 to T112 | 1728 | 2120 |
| America production, average of T32 to T112 | 1028 | 1152 |
| Japan commerce, T32 and T112 | 1734, 2424 | 1574, 2342 |
| America commerce, T32 and T112 | 721, 1369 | 708, 1185 |
| Japan units lost, killed | 1004, 1101 | 1481, 1552 |
| America units lost, killed | 228, 417 | 271, 476 |

The averages use the summary's samples every 10 turns. Why the game took longer is not answered here.

## Game 2 (2 Jan 2027, run 0934, Chinese Civil War)
A new game played on after the victory (Run Autorun choice 5), on 94dfe961 (branch build-37), seed 1391265469. Logs: `raw/build-37-2027-01-02-T210/`. The Philippine decision, one airlift a turn per human team, malaria at 15%, the civil war bar, the Viet Minh bands and the Independents came later and are not in it.
- Divine Wind: X Day on T61, after America took SAIPAN on T60 (SAIPAN counts as a home island).
- Japan surrendered T123 (late February 1946), victory cities 15 : 5. Japan's side still held BATAVIA, PEKING, NANKING, SHANGHAI and TOKYO.
- America held MIDWAY all game, so the rule "Midway first once it is lost" never had a reason to act: untested.
- America took SINGAPORE T91 and MANILA T82. PORT MORESBY, SYDNEY, CHUNGKING and CALCUTTA never fell.
- Great Generals: 24 log lines up to T123, against 41 in game 1 and 38 in the last build 36 game. The threshold of 60 instead of 30 works.
- No Python errors, no crash, no hang. About 45 seconds a turn.

### The Chinese civil war
- After the handover on T123 Chiang had 26 cities and 81 land units (power 2201), Mao 9 cities and 41 (power 1071).
- Chiang took Yantai T160, Rehe T170, Yenan T191, Taiyuan T194, Kalgan T198, Mukden T203, Hsinking T206, then Harbin and Qiqihar, and lost no city. Nationalist China won on T210 (early October 1949). Mao took none.
- Chiang also took Lhasa T153 and Shigatse T162 from Tibet.
- Production: Chiang 274 on T123, 1611 on T163, 2380 on T203. Mao peaked at 436 on T143.

### Problems seen
- **Atomic bombs on neutral Tibet.** On T153 America and the Commonwealth each dropped one on Lhasa (player 18, the barbarians); a try on T152 was met by fighters. The likely cause: the general target search `CvUnitAI::AI_nukeRange` takes any city whose units count as enemies, barbarians are always enemies, and nothing excludes them.
- The USSR kept about 140 units in Pyongyang from T134 to T210, waiting for PEKING and never moving. City limit 22; crowding cost about 262 gold a turn.
- Fixed on build-37 after this run (commits e9c72336 and bee10254, DLL 3ea14316): computer atomic bombs never fall where the blast reaches Independent land; after V-J Day a computer war plan against a nation it cannot declare war on (permanent war and peace) is dropped, with a line in WW2_Diplomacy.log. Not yet tested in a game.
- The "no progress" loop guard stopped one British battleship (about 90 lines), American carrier planes (about 150) and a Nationalist medium tank (23). None hung the game.

### Against game 1
One game each with different seeds, so gaps may be chance.

| | Game 1, run 0714 | Game 2, run 0934 |
|---|---|---|
| Surrender | T144, 14 : 6 | T123, 15 : 5 |
| Japan production, average of T32 to T112 | 2120 | 2032 |
| America production, average of T32 to T112 | 1152 | 1262 |
| MIDWAY | Japan T48, America T116 | America all game |
