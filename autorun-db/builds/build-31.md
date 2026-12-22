# Build 31

## Headline
- AI Allies win on their own: 4 domination victories (T149, T140, T144, T125). The best, run 1012, won on turn 125 (late March 1946).
- Correction (22 Dec, from the code): these "domination" victories are Japanese surrenders. The map switches real domination off, and only the surrender event ends a game that way (`setWinner(1, 3)`).
- 14 long games on 22 Dec 2026 (4 finished, 10 stopped early by Claude to fix something) and 23 short Midway tests (T22-T42).
- The code changed between games, so these runs are not one sample of one build. Exact commit per run was not recorded. Raw logs are not in raw/; they are in the run folders on the PC (Saves\single\Claude\Autoruns).
- Stability: 0 Python errors in all 14 long games.

## What changed (build-31 branch)
- AI Allies: task forces go for the cities Japan must lose before it surrenders, landings leave garrisons, airlifts go to captured victory cities, two atomic bombs at a time, heavy bombers again, fleets hunt Japan's last big ships.
- Commonwealth fights for Burma and New Guinea on land; its fleets gather in Ceylon.
- Japan: keeps its draft, brings real landing troops to Midway, takes all of Burma at first.
- Only in the last four short tests (to T42): full Burma for Japan (Myitkyina surrendered on T24 in 4 of 4) and the Doolittle rule that can fail (raid succeeded in 4 of 4).
- Not in any game below (built after the last run): Truk rally, Siam rule at Myitkyina, Chiang's Drafted Army, China's Burma army with Stilwell. The draft-stall fix was not checked in a game.

## Midway
- Long games that passed turn 40: Japan held Midway at T40 in 11 of 13, America in 2 (runs 0129, 0234).
- Short tests: America held it in 20 of 23, Japan in 3 (1319, 1324, 1329). The settings changed during the series. The last four games (1314-1329) ran the same DLL: Japan 3, America 1.
- Tigran's target: 50-50, 40-60 is fine. Four games are too few to call it balanced, and the Truk rally came afterwards.

| Run | Seed | Magic turn | Midway at T42 |
|---|---|---|---|
| 1124 | 546138525 | 28 | US |
| 1129 | 79520266 | 28 | US |
| 1134 | 78044695 | 31 | US |
| 1139 | 1308828109 | 33 | US |
| 1144 | 3293085 | 31 | US |
| 1149 | 837264918 | 31 | US |
| 1154 | 1027684810 | 33 | US |
| 1207 | 1889661010 | 33 | US |
| 1213 | 1887553572 | 31 | US |
| 1218 | 579901724 | 28 | US |
| 1223 | 411706836 | 31 | US |
| 1229 | 521590819 | 30 | US |
| 1234 | 1964965750 | 29 | US |
| 1239 | 1375467515 | 28 | US |
| 1244 | 1844409809 | 33 | US |
| 1250 | 1333465624 | 28 | US |
| 1255 | 171254057 | 27 | US |
| 1300 | 77012253 | 27 | US |
| 1305 | 1605292441 | 27 | US |
| 1314 | 1428716297 | 27 | US |
| 1319 | 1009866879 | 33 | Japan |
| 1324 | 1003527494 | 33 | Japan |
| 1329 | 460777729 | 27 | Japan |

## Truk rally games (4 short games, T22-T42, commit e79a1bb)
- Asked for by Tigran on 22 Dec 2026 ("Yes play those 4"). 0 Python errors, all four finished.
- Midway: Japan 3, America 1, the same as the four games before the Truk rally (1314-1329). Target 50-50, 40-60 is fine.
- The Truk rally worked in 4 of 4: Kido Butai waited for Yamato in Tokyo on T23, left for Truk on T24 without a trip south, took a Marine aboard at Truk, and infantry flew from Tokyo to Truk on T28-T30.
- 1406, the American win: Japan arrived on T34 with 2 troop units, bombarded for 7 turns and never landed, because its troops (6000) stayed weaker than the defenders (7164 to 8061). America flew in armor on T29 and T36.
- Singapore did not fall in any of them and the surrender event (T27-T36) did not fire, although Japan cut the water on T23 in all four. In 43 runs of 21-22 Dec it became Japanese in 6, always by conquest, never before T50. The event needs a Japanese land unit next to the city; probable cause, not confirmed: none gets there.
- Doolittle raid succeeded in 4 of 4, still with Surprise (evasion 75).
- After these games, not in any game yet: B-25s without Surprise, Naval Air Stations no longer count as big ships, no atomic bombs on fleets outside the home islands.

| Run | Seed | Magic turn | Midway at T42 | Batavia |
|---|---|---|---|---|
| 1406 | 2046565457 | 27 | US | not captured |
| 1412 | 1287388938 | 29 | Japan T37 | Japan T28 |
| 1417 | 194656732 | 31 | Japan T37 | not captured |
| 1422 | 2145632734 | 27 | Japan T36 | Japan T28 |

## Singapore and Midway test games (4 short games, T22-T42, commit f48bff1)
- Asked for by Tigran on 22 Dec 2026 ("ok start them"). 0 Python errors, all four finished.
- Singapore: surrendered in 1 of 4 (1507, T27: 6 Allied land units, 8 POWs). The push to (33,44) worked there. In the other three Japan did not hold Kuala Lumpur in T23-T36 (1458: only for a moment on T33), so the push and the siege never started.
- Kuala Lumpur fell on T23 in 16 of the 31 short games of 22 Dec. Probable cause, not confirmed: the Japanese assault on T23 is an even fight since the Medan landing (build 29) takes two units from the Malaya force.
- Midway: Japan 3, America 1. With the 7 earlier short games since the last tuning: Japan 9 of 11. Target 50-50, 40-60 is fine.

| Run | Magic turn | US units flown in | Japanese troops at sailing | Strength at landing (defenders : troops) | Midway at T42 |
|---|---|---|---|---|---|
| 1453 | 30 | none | 3 | 3764 : 8640 | Japan T36 |
| 1458 | 32 | none | 2 | 4585 : 5520 | Japan T38 |
| 1503 | 28 | Stuarts T34, T36 | 3 | 6247 : 8640 | Japan T37 |
| 1507 | 31 | none | 1 | 3687 : 2534, no landing | America |

- Doolittle without Surprise (evasion 25): the raid succeeded in 3 of 4; in 1458 the group appeared at (89,55) and Japan killed its four B-25s before they flew.

## Next fixes
- Midway balance with the Truk rally, then the Japanese surrender (target: about mid 1946, turn 130). See tools/handoff/build-31-send-off.md on build-31.

## Long games

### Run 2026-12-22 0027 (seed 1324094738, T22-T57)
- stopped early by Claude (Japan 13 : Allies 7). 0 Python errors. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T24; Lae not captured; Port Moresby CW all game; Midway Japan T38; Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: none.

### Run 2026-12-22 0035 (seed 1882190992, T22-T137)
- stopped early by Claude (Japan 10 : Allies 10). 0 Python errors. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T24 (US T107); Lae Japan T59; Port Moresby CW all game; Midway Japan T38; Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Manila US T107; Iwo Jima US T99; Okinawa US T102; Saipan US T96, US T124; Tarawa US T100.

### Run 2026-12-22 0129 (seed 1088501877, T22-T149)
- stopped early by Claude (Japan 7 : Allies 13). 0 Python errors; atomic bombs dropped 11 (first T122), stopped by fighters 2. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T25 (CW T57); Lae Japan T47 (CW T47; Japan T57); Port Moresby Japan T61; Midway Japan T74; Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Manila CW T57; Lae CW T47; Rangoon US T145, Siam T145, CW T146; Mandalay CW T78; Iwo Jima CW T129; Okinawa US T132; Saipan US T87.

### Run 2026-12-22 0234 (seed 1135182808, T22-T149)
- Allies DOMINATION victory (Japan 3 : Allies 17). 0 Python errors; atomic bombs dropped 8 (first T126), stopped by fighters 2. 34 s/turn.
- Key cities: Guadalcanal Japan T23 (US T100); Manila Japan T24 (CW T108); Lae Japan T56 (CW T75; Japan T90); Port Moresby Japan T53; Midway US all game; Singapore CW all game; Batavia Netherlands all game; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T100; Manila CW T108; Lae CW T75; Rangoon US T148; Mandalay KMT T90; Iwo Jima US T95, US T114; Okinawa US T99; Saipan US T71.

### Run 2026-12-22 0345 (seed 706492622, T22-T140)
- Allies DOMINATION victory (Japan 5 : Allies 15). 0 Python errors; atomic bombs dropped 10 (first T115), stopped by fighters 0. 31 s/turn.
- Key cities: Guadalcanal Japan T23 (US T82); Manila Japan T26 (US T115); Lae Japan T63; Port Moresby Japan T93; Midway Japan T38 (US T70; Japan T92; US T108); Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T82; Manila US T115; Midway US T70, US T108; Rangoon CW T122; Mandalay KMT T77; Iwo Jima US T93; Okinawa US T110; Saipan CW T87; Tarawa US T81.

### Run 2026-12-22 0447 (seed 1499995625, T22-T33)
- stopped early by Claude (Japan 11 : Allies 9). 0 Python errors. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T24; Lae not captured; Port Moresby CW all game; Midway US all game; Singapore CW all game; Batavia Netherlands all game; Rabaul Japan T22.
- Taken by the Allies: none.

### Run 2026-12-22 0451 (seed 1771833012, T22-T77)
- stopped early by Claude (Japan 13 : Allies 7). 0 Python errors. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T25; Lae Japan T64; Port Moresby Japan T58; Midway Japan T37; Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Saipan US T72.

### Run 2026-12-22 0504 (seed 336577252, T22-T89)
- stopped early by Claude (Japan 11 : Allies 9). 0 Python errors. ? s/turn.
- Key cities: Guadalcanal Japan T23 (US T66); Manila Japan T24; Lae Japan T53; Port Moresby CW all game; Midway Japan T38; Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T66.

### Run 2026-12-22 0524 (seed 1206108368, T22-T124)
- stopped early by Claude (Japan 9 : Allies 11). 0 Python errors; atomic bombs dropped 1 (first T121), stopped by fighters 0. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T25 (US T104); Lae Japan T51 (CW T89; Japan T99); Port Moresby CW all game; Midway Japan T38; Singapore Japan T81; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Manila US T104; Lae CW T89; Rangoon CW T70; Iwo Jima US T74; Okinawa US T77; Saipan US T98.

### Run 2026-12-22 0607 (seed 423253476, T22-T144)
- Allies DOMINATION victory (Japan 3 : Allies 17). 0 Python errors; atomic bombs dropped 8 (first T123), stopped by fighters 0. 33 s/turn.
- Key cities: Guadalcanal Japan T23 (US T95); Manila Japan T25 (CW T110); Lae Japan T116; Port Moresby Japan T56 (CW T74; Japan T105; CW T105); Midway Japan T38 (US T76); Singapore CW all game; Batavia Japan T28 (US T143); Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T95; Manila CW T110; Port Moresby CW T74, CW T105; Midway US T76; Batavia US T143; Rangoon CW T120; Mandalay CW T126; Iwo Jima US T85; Okinawa CW T103; Saipan US T82; Tarawa US T98.

### Run 2026-12-22 0715 (seed 630179066, T22-T141)
- stopped early by Claude (Japan 9 : Allies 11). 0 Python errors; atomic bombs dropped 4 (first T129), stopped by fighters 2. ? s/turn.
- Key cities: Guadalcanal Japan T23 (US T142); Manila Japan T25 (US T103; Japan T129); Lae Japan T77; Port Moresby Japan T81 (CW T103); Midway Japan T37 (US T128); Singapore Japan T51; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T142; Manila US T103; Port Moresby CW T103; Midway US T128; Rangoon CW T67, CW T108, CW T124; Iwo Jima US T99; Okinawa US T98; Saipan US T80.

### Run 2026-12-22 0822 (seed 1473738708, T22-T122)
- stopped early by Claude (Japan 7 : Allies 13). 0 Python errors; atomic bombs dropped 1 (first T123), stopped by fighters 0. ? s/turn.
- Key cities: Guadalcanal Japan T23 (US T101); Manila Japan T25 (US T97); Lae Japan T83 (CW T111); Port Moresby CW all game; Midway Japan T38; Singapore Japan T50; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T101; Manila US T97; Lae CW T111; Rangoon CW T68; Mandalay CW T104; Iwo Jima US T72; Okinawa US T75; Saipan US T69.

### Run 2026-12-22 0903 (seed 599757755, T22-T142)
- stopped early by Claude (Japan 4 : Allies 16). 0 Python errors; atomic bombs dropped 12 (first T88), stopped by fighters 0. ? s/turn.
- Key cities: Guadalcanal Japan T23 (US T87; Japan T106; CW T131); Manila Japan T24 (US T75); Lae not captured; Port Moresby Japan T95 (CW T97); Midway Japan T38 (US T90); Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T87, CW T131; Manila US T75; Port Moresby CW T97; Midway US T90; Rangoon CW T63; Mandalay CW T66; Iwo Jima US T66, US T116; Okinawa US T70; Saipan US T63; Tarawa US T121.

### Run 2026-12-22 1012 (seed 1261131331, T22-T125)
- Allies DOMINATION victory (Japan 5 : Allies 15). 0 Python errors; atomic bombs dropped 1 (first T123), stopped by fighters 2. 25 s/turn.
- Key cities: Guadalcanal Japan T23 (US T65); Manila Japan T24 (US T90); Lae not captured; Port Moresby CW all game; Midway Japan T38 (US T102); Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T65; Manila US T90; Midway US T102; Rangoon CW T60; Mandalay CW T64; Iwo Jima US T84; Okinawa US T85; Saipan US T81.
