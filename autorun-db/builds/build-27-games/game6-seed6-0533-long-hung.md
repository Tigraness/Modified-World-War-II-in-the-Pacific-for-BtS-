# 2026-12-14 0533 seed 6 long game (build 27, ebd9edc): HUNG at turn 169

Asked for T22-T216. Last turn in the logs: 168 (Early Jan 1948); turn 169 never ended. Stopped 08:59 PC time (run.txt: "game closed or crashed").
Cause (Duet analysis, fixed in patch 27d): two loaded AI US transports in San Francisco looped "strike, strong enough" on Tokyo / "no assault target" about 2,700 times each on turn 169.
VC at T168 (Japan:US:CW:China:Dutch): 9:8:3:0:0. PythonErr 0.
Below: the launcher summary.md for the run, unchanged.

# Run summary: C:\Users\tigra\OneDrive\Documents\My Games\Beyond the Sword\Autoruns\2026-12-14 0533 unfinished\Logs

Turns in the production log: 22 to 168.

Guadalcanal at the end (turn 168, Early Jan 1948): owner America (1), since turn 67 (Late Oct 1943).

## Victory cities at the end (WW2_Objectives.log)

| City | Plot | Owner at the end | Since turn | Owners during the run |
|---|---|---|---:|---|
| CALCUTTA | 17,63 | Commonwealth | 22 | Commonwealth |
| RANGOON | 26,58 | Japan | 24 | Commonwealth > Japan |
| SINGAPORE | 34,43 | Commonwealth | 22 | Commonwealth |
| CHUNGKING | 34,72 | Japan | 84 | Nationalist China > Japan |
| BATAVIA | 35,36 | Japan | 63 | Netherlands > Japan |
| PEKING | 44,83 | Japan | 22 | Japan |
| NANKING | 46,73 | Japan | 22 | Japan |
| MANILA | 49,55 | Japan | 24 | America > Japan |
| SHANGHAI | 49,73 | Japan | 22 | Japan |
| OKINAWA | 55,68 | Japan | 22 | Japan |
| TOKYO | 66,78 | Japan | 22 | Japan |
| IWO JIMA | 68,67 | America | 118 | Japan > America |
| SAIPAN | 72,58 | America | 163 | Japan > America |
| PORT MORESBY | 74,33 | America | 156 | Commonwealth > Japan > America |
| SYDNEY | 77,9 | Commonwealth | 22 | Commonwealth |
| GUADALCANAL | 87,34 | America | 67 | Commonwealth > Japan > America |
| KWAJALEIN | 93,50 | America | 147 | Japan > America |
| MIDWAY | 107,70 | America | 22 | America |
| PEARL HARBOR | 125,63 | America | 22 | America |
| SAN FRANCISCO | 158,80 | America | 22 | America |

## Cities that changed hands (WW2_Captures.log)

| Turn | Date | City | Plot | From | To | How |
|---:|---|---|---|---|---|---|
| 22 | Early Dec 1941 | Guam | 71,55 | America | Japan | conquest |
| 22 | Early Dec 1941 | Hong Kong | 43,64 | Commonwealth | Japan | conquest |
| 22 | Early Dec 1941 | Aparri | 49,60 | America | Japan | conquest |
| 22 | Early Dec 1941 | Davao | 53,49 | America | Japan | conquest |
| 22 | Early Dec 1941 | Kudat | 45,48 | Commonwealth | Japan | conquest |
| 22 | Early Dec 1941 | Tarawa | 98,44 | Commonwealth | Japan | conquest |
| 22 | Early Dec 1941 | Amboina | 56,39 | Netherlands | Japan | conquest |
| 22 | Early Dec 1941 | Sansapor | 60,42 | Netherlands | Japan | conquest |
| 22 | Early Dec 1941 | Sibu | 41,45 | Commonwealth | Japan | conquest |
| 22 | Early Dec 1941 | Ternate | 56,43 | Netherlands | Japan | conquest |
| 22 | Early Dec 1941 | Kengtung | 30,64 | Commonwealth | Siam | conquest |
| 22 | Early Dec 1941 | Palembang | 33,40 | Netherlands | Japan | conquest |
| 22 | Early Dec 1941 | Rabaul | 78,38 | Commonwealth | Japan | conquest |
| 22 | Early Dec 1941 | Hollandia | 67,40 | Netherlands | Japan | conquest |
| 22 | Early Dec 1941 | Waingapoe | 47,34 | Netherlands | Japan | conquest |
| 22 | Early Dec 1941 | Tarakan | 45,44 | Netherlands | Japan | conquest |
| 23 | Late Dec 1941 | Makassar | 48,38 | Netherlands | Japan | conquest |
| 23 | Late Dec 1941 | Kuala Lumpur | 31,45 | Commonwealth | Japan | conquest |
| 23 | Late Dec 1941 | Medan | 27,46 | Netherlands | Japan | conquest |
| 23 | Late Dec 1941 | Koepang | 52,33 | Netherlands | Japan | conquest |
| 23 | Late Dec 1941 | GUADALCANAL | 87,34 | Commonwealth | Japan | conquest [victory city] |
| 24 | Early Jan 1942 | MANILA | 49,55 | America | Japan | conquest [victory city] |
| 24 | Early Jan 1942 | RANGOON | 26,58 | Commonwealth | Japan | conquest [victory city] |
| 24 | Early Jan 1942 | Akyab | 22,62 | Commonwealth | Japan | conquest |
| 24 | Early Jan 1942 | Mandalay | 27,63 | Commonwealth | Japan | conquest |
| 24 | Early Jan 1942 | Cebu | 53,53 | America | Japan | conquest |
| 25 | Late Jan 1942 | Banjarmasin | 43,39 | Netherlands | Japan | conquest |
| 31 | Late Apr 1942 | Ruijin | 45,69 | Nationalist China | Japan | conquest |
| 34 | Early Jun 1942 | Kuala Lumpur | 31,45 | Japan | Commonwealth | conquest |
| 34 | Early Jun 1942 | Palembang | 33,40 | Japan | Netherlands | conquest |
| 43 | Late Oct 1942 | Foochow | 47,69 | Nationalist China | Japan | conquest |
| 45 | Late Nov 1942 | Wewak | 71,38 | Commonwealth | Japan | conquest |
| 55 | Late Apr 1943 | PORT MORESBY | 74,33 | Commonwealth | Japan | conquest [victory city] |
| 63 | Late Aug 1943 | BATAVIA | 35,36 | Netherlands | Japan | conquest [victory city] |
| 66 | Early Oct 1943 | Rockhampton | 77,20 | Commonwealth | Japan | conquest |
| 67 | Late Oct 1943 | Nanning | 38,67 | Nationalist China | Japan | conquest |
| 67 | Late Oct 1943 | GUADALCANAL | 87,34 | Japan | America | conquest [victory city] |
| 71 | Late Dec 1943 | Rockhampton | 77,20 | Japan | Commonwealth | conquest |
| 75 | Late Feb 1944 | Sian | 37,77 | Nationalist China | Japan | conquest |
| 84 | Early Jul 1944 | CHUNGKING | 34,72 | Nationalist China | Japan | conquest [victory city] |
| 88 | Early Sep 1944 | Akyab | 22,62 | Japan | Commonwealth | conquest |
| 89 | Late Sep 1944 | Espiritu Santo | 92,28 | Commonwealth | Japan | conquest |
| 89 | Late Sep 1944 | Lanchow | 32,80 | Nationalist China | Japan | conquest |
| 95 | Late Dec 1944 | Medan | 27,46 | Japan | Commonwealth | conquest |
| 97 | Late Jan 1945 | Lanchow | 32,80 | Japan | Nationalist China | conquest |
| 101 | Late Mar 1945 | Kengtung | 30,64 | Siam | Commonwealth | conquest |
| 103 | Late Apr 1945 | Changdu | 25,73 | Nationalist China | Japan | conquest |
| 105 | Late May 1945 | Kunming | 34,67 | Nationalist China | Japan | conquest |
| 108 | Early Jul 1945 | Kengtung | 30,64 | Commonwealth | Japan | conquest |
| 114 | Early Oct 1945 | Changdu | 25,73 | Japan | Commonwealth | conquest |
| 114 | Early Oct 1945 | Pyongyang | 54,82 | Japan | Russia | conquest |
| 116 | Early Nov 1945 | Changdu | 25,73 | Commonwealth | Japan | conquest |
| 118 | Early Dec 1945 | IWO JIMA | 68,67 | Japan | America | conquest [victory city] |
| 121 | Late Jan 1946 | Changdu | 25,73 | Japan | Commonwealth | conquest |
| 125 | Late Mar 1946 | Changdu | 25,73 | Commonwealth | Nationalist China | trade |
| 127 | Late Apr 1946 | Ulithi | 70,49 | Japan | Commonwealth | conquest |
| 140 | Early Nov 1946 | Lae | 74,36 | Commonwealth | Japan | conquest |
| 141 | Late Nov 1946 | Pyongyang | 54,82 | Russia | Japan | conquest |
| 145 | Late Jan 1947 | Vladivostok | 60,87 | Russia | Japan | conquest |
| 145 | Late Jan 1947 | Tarawa | 98,44 | Japan | America | conquest |
| 147 | Late Feb 1947 | KWAJALEIN | 93,50 | Japan | America | conquest [victory city] |
| 150 | Early Apr 1947 | Soerabaja | 42,35 | Netherlands | Japan | conquest |
| 156 | Early Jul 1947 | PORT MORESBY | 74,33 | Japan | America | conquest [victory city] |
| 159 | Late Aug 1947 | Delhi | 6,70 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Bombay | 3,59 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Bangalore | 6,53 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Indore | 6,64 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Madras | 9,55 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Kanpur | 11,67 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Visakhapatnam | 12,60 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Cherrapunji | 21,67 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Port Blair | 22,53 | Commonwealth | India | trade |
| 159 | Late Aug 1947 | Dinjan | 23,68 | Nationalist China | India | trade |
| 163 | Late Oct 1947 | SAIPAN | 72,58 | Japan | America | conquest [victory city] |

## Python errors
None (PythonErr.log is empty).

## Losses and kills (PythonDbg.log)
| Nation | Units lost | Units killed | Most lost |
|---|---:|---:|---|
| Japanese Empire (0) | 1146 | 1318 | Merchant Ship 155, Artillery 138, Flak 96 |
| United States (1) | 234 | 267 | Cruiser I 28, Liberty Ship 25, U.S. Marine '42 18 |
| British Commonwealth (2) | 499 | 451 | Transport 67, Indian Infantry '43 67, British Infantry '43 32 |
| Republic of China (3) | 359 | 292 | Artillery 86, Chinese Infantry '43 85, Flak 61 |
| Dutch East Indies (4) | 107 | 49 | Infantry '43 23, Transport 20, Merchant Ship 18 |
| Soviet Union (5) | 179 | 170 | Soviet Infantry '45 57, Garrison 21, Soviet Infantry '43 17 |
| Communist China (7) | 64 | 32 | Chinese Infantry '41 23, Artillery 21, Flak 20 |
| Kingdom of Siam (8) | 78 | 75 | Infantry '45 13, Flak 12, Merchant Ship 11 |
| Barbarian State (18) | 29 | 41 | Infantry '43 16, Infantry '41 13 |

Cities taken and kept (63): Guam, Hong Kong, Aparri, Davao, Kudat, Tarawa, Amboina, Sansapor, Sibu, Ternate, Kengtung, Palembang, Rabaul, Hollandia, Waingapoe, Tarakan, Makassar, Kuala Lumpur, Medan, Koepang, GUADALCANAL, MANILA, RANGOON, Akyab, Mandalay, Cebu, Banjarmasin, Ruijin, Kuala Lumpur, Palembang, Foochow, Wewak, PORT MORESBY, BATAVIA, Rockhampton, Nanning, GUADALCANAL, Rockhampton, Sian, CHUNGKING, Akyab, Espiritu Santo, Lanchow, Medan, Lanchow, Kengtung, Changdu, Kunming, Kengtung, Changdu, Pyongyang, Changdu, IWO JIMA, Changdu, Ulithi, Lae, Pyongyang, Vladivostok, Tarawa, KWAJALEIN, Soerabaja, PORT MORESBY, SAIPAN.

## Economy (PythonDbg.log, build 23)
End-of-turn figures: gold in the treasury, net gold per turn, beakers per turn, production of all cities.

| Nation | Turns | Gold | Lowest gold | Net gold/turn | Turns losing gold | Tax / science | Beakers | Production | Cities | Units | Turns on strike |
|---|---|---|---|---|---:|---|---|---|---|---|---:|
| Japanese Empire (0) | 22-168 | 1349 -> 24386 | 184 (T47) | -21 -> 705 | 35 | 70% / 30% | 1778 -> 1642 | 528 -> 2746 | 56 -> 70 | 466 -> 671 | 0 |
| United States (1) | 22-168 | 2044 -> 92 | 0 (T103) | -194 -> 770 | 3 | 50% / 50% | 1767 -> 3224 | 232 -> 1223 | 28 -> 32 | 169 -> 472 | 0 |
| British Commonwealth (2) | 22-168 | 321 -> 55 | 0 (T46) | -236 -> 1226 | 2 | 60% / 40% | 2444 -> 1704 | 427 -> 1466 | 48 -> 34 | 120 -> 559 | 0 |
| Republic of China (3) | 22-168 | 285 -> 706 | 1 (T105) | -36 -> -7 | 50 | 30% / 50% | 726 -> 393 | 122 -> 532 | 19 -> 12 | 143 -> 112 | 0 |
| Dutch East Indies (4) | 22-168 | 1078 -> 53 | 1 (T144) | -23 -> 28 | 26 | 10% / 90% | 585 -> 651 | 81 -> 196 | 9 -> 4 | 34 -> 51 | 0 |
| Soviet Union (5) | 22-168 | 1049 -> 15898 | 143 (T66) | -143 -> 775 | 48 | 0% / 80% | 1172 -> 1941 | 201 -> 1624 | 23 -> 22 | 68 -> 165 | 0 |
| Republic of India (6) | 22-168 | 350 -> 144 | 18 (T166) | 0 -> 265 | 1 | 30% / 70% | 1 -> 1400 | 0 -> 497 | 0 -> 10 | 11 -> 73 | 0 |
| Communist China (7) | 22-168 | 93 -> 382 | 85 (T23) | -13 -> -5 | 67 | 0% / 80% | 82 -> 56 | 6 -> 39 | 1 -> 1 | 25 -> 12 | 0 |
| Kingdom of Siam (8) | 22-168 | 515 -> 486 | 11 (T58) | -4 -> 24 | 78 | 20% / 60% | 321 -> 408 | 30 -> 145 | 4 -> 3 | 15 -> 37 | 0 |

Japanese Empire (0) by turn:

| Turn | Gold | Net | Income | Costs (units, cities) | Tax / science | Beakers | Commerce | Production | Cities | Pop | Units |
|---:|---:|---:|---:|---|---|---:|---:|---:|---:|---:|---:|
| 22 | 1349 | -21 | 1160 | 1181 (662, 170) | 40% / 60% | 1778 | 1338 | 528 | 56 | 372 | 466 |
| 32 | 1420 | +115 | 1304 | 1189 (485, 268) | 30% / 70% | 2756 | 2239 | 1625 | 68 | 454 | 369 |
| 42 | 1177 | -145 | 1196 | 1341 (557, 284) | 30% / 60% | 2239 | 1925 | 1676 | 66 | 492 | 413 |
| 52 | 924 | +278 | 1801 | 1523 (619, 312) | 40% / 60% | 2583 | 2247 | 1839 | 68 | 559 | 468 |
| 62 | 1498 | +661 | 2329 | 1668 (675, 322) | 50% / 50% | 2558 | 2392 | 1994 | 69 | 600 | 519 |
| 72 | 2196 | +580 | 2397 | 1817 (749, 320) | 50% / 50% | 1994 | 2478 | 2144 | 70 | 649 | 566 |
| 82 | 1776 | +506 | 2475 | 1969 (812, 322) | 50% / 50% | 2935 | 2556 | 2243 | 71 | 648 | 602 |
| 92 | 2873 | +435 | 2484 | 2049 (829, 320) | 50% / 50% | 2646 | 2557 | 2377 | 73 | 682 | 601 |
| 102 | 2375 | +326 | 2569 | 2243 (937, 317) | 50% / 50% | 3081 | 2540 | 2273 | 71 | 665 | 658 |
| 112 | 1784 | +425 | 2781 | 2356 (944, 326) | 50% / 50% | 3181 | 2727 | 2441 | 74 | 700 | 666 |
| 122 | 775 | -2016 | 421 | 2437 (1041, 305) | 0% / 90% | 5391 | 2897 | 3168 | 71 | 681 | 713 |
| 132 | 2453 | +445 | 2939 | 2494 (1000, 315) | 60% / 40% | 2116 | 2387 | 2383 | 70 | 695 | 679 |
| 142 | 6716 | +1593 | 4221 | 2628 (1032, 318) | 90% / 10% | 799 | 2405 | 2456 | 72 | 711 | 703 |
| 152 | 16431 | +419 | 3019 | 2600 (930, 332) | 60% / 40% | 2173 | 2396 | 2666 | 72 | 746 | 644 |
| 162 | 24547 | +762 | 3435 | 2673 (943, 330) | 70% / 30% | 1662 | 2413 | 2636 | 71 | 738 | 659 |
| 168 | 24386 | +705 | 3404 | 2699 (921, 331) | 70% / 30% | 1642 | 2367 | 2746 | 70 | 744 | 671 |

United States (1) by turn:

| Turn | Gold | Net | Income | Costs (units, cities) | Tax / science | Beakers | Commerce | Production | Cities | Pop | Units |
|---:|---:|---:|---:|---|---|---:|---:|---:|---:|---:|---:|
| 22 | 2044 | -194 | 48 | 242 (78, 106) | 0% / 100% | 1767 | 895 | 232 | 28 | 116 | 169 |
| 32 | 10 | +2 | 229 | 227 (51, 118) | 10% / 90% | 1821 | 898 | 588 | 26 | 129 | 132 |
| 42 | 26 | +152 | 442 | 290 (88, 130) | 20% / 80% | 1789 | 1015 | 700 | 26 | 152 | 157 |
| 52 | 8 | +132 | 463 | 331 (105, 138) | 20% / 80% | 1574 | 1078 | 761 | 26 | 179 | 177 |
| 62 | 1 | +518 | 945 | 427 (155, 158) | 40% / 60% | 2070 | 1154 | 824 | 26 | 201 | 228 |
| 72 | 77 | +471 | 1007 | 536 (215, 175) | 40% / 60% | 1770 | 1226 | 890 | 27 | 221 | 274 |
| 82 | 9 | +631 | 1265 | 634 (265, 189) | 50% / 50% | 1559 | 1267 | 987 | 27 | 243 | 323 |
| 92 | 27 | +601 | 1330 | 729 (314, 206) | 50% / 50% | 1548 | 1313 | 1093 | 27 | 264 | 341 |
| 102 | 4 | +492 | 1368 | 876 (384, 227) | 50% / 50% | 1723 | 1299 | 1084 | 27 | 278 | 386 |
| 112 | 60 | +664 | 1627 | 963 (417, 241) | 50% / 50% | 2559 | 1397 | 1086 | 27 | 289 | 414 |
| 122 | 206 | +847 | 1953 | 1106 (475, 263) | 50% / 50% | 3284 | 1773 | 1597 | 28 | 294 | 451 |
| 132 | 35 | +983 | 2196 | 1213 (498, 294) | 60% / 40% | 2525 | 1600 | 1111 | 28 | 301 | 472 |
| 142 | 65 | +885 | 2184 | 1299 (507, 290) | 60% / 40% | 2570 | 1574 | 1163 | 28 | 308 | 475 |
| 152 | 108 | +633 | 1972 | 1339 (507, 311) | 50% / 50% | 3076 | 1659 | 1272 | 30 | 313 | 474 |
| 162 | 184 | +801 | 2015 | 1214 (456, 248) | 50% / 50% | 3164 | 1678 | 1289 | 31 | 316 | 479 |
| 168 | 92 | +770 | 2032 | 1262 (442, 278) | 50% / 50% | 3224 | 1765 | 1223 | 32 | 318 | 472 |

## Production (WW2_Production.log)
- **United States (1)**: 1826 choices. Research 839, Culture 123, American G.I. '43 74, Flak 62, Liberty Ship 53, Merchant Ship 49, Seabees 44, U.S. Marine '42 37
- **British Commonwealth (2)**: 1740 choices. Worker 140, ANZAC Infantry '42 126, Indian Infantry '43 109, Transport 100, Garrison 99, Merchant Ship 96, Flak 88, ANZAC Infantry '45 87
- **Dutch East Indies (4)**: 205 choices. Merchant Ship 49, Transport 40, Garrison 12, Worker 12, Destroyer I 10, Destroyer II 9, Factory 7, Medium Tank 7

New choices only: a city that keeps building the same item logs "keeps" (build 22) and is not counted.

Units actually finished (build 22 "trained" lines):

- **United States (1)**: 493 units. American G.I. '43 67, Flak 54, Merchant Ship 48, Seabees 43, Liberty Ship 39, U.S. Marine '42 35, U.S. Marine '45 26, Artillery 20
- **British Commonwealth (2)**: 1090 units. Worker 124, Indian Infantry '43 97, ANZAC Infantry '42 90, Merchant Ship 88, Transport 82, Flak 80, ANZAC Infantry '45 79, British Infantry '43 61
- **Dutch East Indies (4)**: 129 units. Merchant Ship 47, Transport 33, Worker 12, Garrison 9, Destroyer II 7, Destroyer I 6, Medium Tank 5, Infantry '43 3
- AI USA Garrisons by city: MIDWAY 1, GUADALCANAL 1, IWO JIMA 1, KWAJALEIN 1

## Idle stacks (WW2_IdleStacks.log)
Stacks logged on 5 or more turns:

| Nation | City | Turns logged | First-last | Most units | Did | Target |
|---|---|---:|---|---:|---|---|
| United States (1) | SAN FRANCISCO | 88 | 73-169 | 47 | stayed 110, split 11, rested 4, moved 2 | none 127 |
| British Commonwealth (2) | Weipa | 75 | 94-168 | 122 | rested 63, stayed 57, moved 3 | none 123 |
| British Commonwealth (2) | Vancouver | 63 | 106-168 | 60 | rested 69, stayed 27 | none 96 |
| Japanese Empire (0) | Sapporo | 59 | 111-169 | 66 | rested 46, stayed 25, moved 3 | none 74 |
| Japanese Empire (0) | TOKYO | 58 | 50-110 | 43 | stayed 81, moved 9, rested 1 | none 91 |

## AI US invasions (WW2_Transports.log)
First target, by number of turns: GUADALCANAL 44 (from turn 24), SAIPAN 40 (from turn 100), PORT MORESBY 27 (from turn 71), KWAJALEIN 21 (from turn 23), TOKYO 13 (from turn 120).
Transport decisions: strike, strong enough 5438, no assault target 5432, gather 87, assault sails 55, to staging 37, strike, gather time up 16, back to staging 6, give up, unload 4.
Airlifts by destination: IWO JIMA 19, Wake 18, Samoa 15, GUADALCANAL 15, San Diego 7, PORT MORESBY 7, Palmyra 6, Attu 5, PEARL HARBOR 4, Juneau 4.

Groups that sailed (first 25; strike numbers: loaded units in port, units wanted, turns waited; assault numbers: cargo, ships in the stack, warships):

- turn 63: strike, strong enough (marines 3 tanks 2 artillery 0 | power aboard 155 target power -1) | GUADALCANAL | 6 6 0
- turn 64: strike, strong enough (marines 3 tanks 2 artillery 0 | power aboard 155 target power -1) | GUADALCANAL | 6 6 1
- turn 64: assault sails | GUADALCANAL | 1 1 0
- turn 64: assault sails | GUADALCANAL | 6 3 0
- turn 65: assault sails | GUADALCANAL | 1 1 0
- turn 65: assault sails | GUADALCANAL | 6 3 0
- turn 65: strike, strong enough (marines 0 tanks 3 artillery 0 | power aboard 121 target power 41) | GUADALCANAL | 4 6 4
- turn 66: assault sails | GUADALCANAL | 6 3 0
- turn 67: strike, gather time up (marines 0 tanks 3 artillery 0 | power aboard 121 target power 78) | GUADALCANAL | 4 6 6
- turn 67: assault sails | GUADALCANAL | 4 2 0
- turn 70: strike, gather time up (marines 0 tanks 3 artillery 0 | power aboard 121 target power -1) | KWAJALEIN | 4 6 9
- turn 70: assault sails | KWAJALEIN | 4 2 0
- turn 74: strike, strong enough (marines 4 tanks 3 artillery 0 | power aboard 329 target power 155) | PORT MORESBY | 12 6 9
- turn 74: assault sails | KWAJALEIN | 1 3 0
- turn 87: strike, strong enough (marines 3 tanks 3 artillery 0 | power aboard 222 target power -1) | KWAJALEIN | 8 6 5
- turn 87: assault sails | KWAJALEIN | 1 1 0
- turn 88: assault sails | KWAJALEIN | 1 1 0
- turn 90: strike, strong enough (marines 5 tanks 3 artillery 0 | power aboard 252 target power -1) | KWAJALEIN | 9 6 0
- turn 93: strike, strong enough (marines 4 tanks 0 artillery 0 | power aboard 295 target power -1) | KWAJALEIN | 10 6 3
- turn 93: assault sails | KWAJALEIN | 2 1 0
- turn 97: strike, strong enough (marines 3 tanks 0 artillery 0 | power aboard 262 target power 117) | PORT MORESBY | 9 6 5
- turn 97: assault sails | KWAJALEIN | 1 1 0
- turn 97: strike, strong enough (marines 2 tanks 0 artillery 0 | power aboard 265 target power 117) | PORT MORESBY | 9 6 2
- turn 97: assault sails | KWAJALEIN | 1 1 0
- turn 99: strike, strong enough (marines 6 tanks 3 artillery 0 | power aboard 491 target power 117) | PORT MORESBY | 17 6 0

## Transports (WW2_Transports.log)
34 transports logged; 1144 lines with cargo, 322 empty.

Empty on 5 or more turns:

- Liberty Ship (id 4251802): empty on 39 turns, 87-169
- Liberty Ship (id 5038331): empty on 31 turns, 104-169
- Liberty Ship (id 4890989): empty on 26 turns, 100-169
- Transport (id 1351844): empty on 25 turns, 23-169
- Liberty Ship (id 5194123): empty on 24 turns, 108-148
- Liberty Ship (id 6291929): empty on 21 turns, 135-169
- Liberty Ship (id 5243281): empty on 19 turns, 109-147
- Liberty Ship (id 2646051): empty on 18 turns, 53-169
- Liberty Ship (id 4997504): empty on 15 turns, 102-124
- Liberty Ship (id 6897691): empty on 12 turns, 152-169
- Liberty Ship (id 2629770): empty on 8 turns, 53-169
- Liberty Ship (id 2810046): empty on 8 turns, 58-124
- Liberty Ship (id 6857153): empty on 8 turns, 151-169
- Liberty Ship (id 2916502): empty on 7 turns, 60-75
- Liberty Ship (id 2949170): empty on 6 turns, 61-75
- Liberty Ship (id 3203300): empty on 6 turns, 64-69
- Liberty Ship (id 3825767): empty on 6 turns, 77-82
- Liberty Ship (id 4325510): empty on 6 turns, 89-94

## Hangar and Port raids (WW2_AirRaids.log, build 23)
- Japanese Empire (0), hangar raids: 261 (first on turn 22): intercepted 114, destroyed 58, damaged 56, miss 33. Main targets: SINGAPORE 68, Myitkyina 51, Changsha 27, Kuala Lumpur 16, Wake 16.
- Japanese Empire (0), port raids: 125 (first on turn 22): damaged 73, miss 21, intercepted 19, sunk 12. Main targets: SINGAPORE 42, Lae 25, BATAVIA 12, GUADALCANAL 11, Kuala Lumpur 10.
- United States (1), hangar raids: 14 (first on turn 22): intercepted 9, miss 2, destroyed 2, damaged 1. Main targets: Sibu 7, Truk 3, Akyab 2, Formosa 1, Canton 1.
- United States (1), port raids: 11 (first on turn 30): damaged 7, miss 2, sunk 2. Main targets: Cebu 8, Sibu 3.
- British Commonwealth (2), hangar raids: 57 (first on turn 22): intercepted 23, damaged 14, destroyed 13, miss 7. Main targets: Mandalay 16, Sibu 13, Palembang 7, Saigon 5, RANGOON 5.
- British Commonwealth (2), port raids: 20 (first on turn 27): intercepted 11, damaged 8, miss 1. Main targets: Hue 4, RANGOON 4, Medan 2, Kuala Lumpur 2, Hanoi 2.
- Republic of China (3), hangar raids: 15 (first on turn 59): intercepted 14, miss 1. Main targets: Wuhan 9, Canton 5, Ruijin 1.
- Dutch East Indies (4), hangar raids: 5 (first on turn 25): damaged 2, destroyed 2, intercepted 1. Main targets: Waingapoe 2, Palembang 2, Sibu 1.
- Dutch East Indies (4), port raids: 4 (first on turn 24): damaged 3, intercepted 1. Main targets: Sibu 3, Palembang 1.
- Soviet Union (5), hangar raids: 24 (first on turn 109): damaged 8, intercepted 6, destroyed 6, miss 4. Main targets: Harbin 15, Hsinking 4, Nunkiang 4, Seoul 1.
- Soviet Union (5), port raids: 4 (first on turn 114): intercepted 4. Main targets: Toyohara 4.

## Task forces (WW2_TaskForce.log, build 24)
- America: ships lost 19, formed 7, arrived 6, disbanded 5, took a city 3, sailed 2, landed 2, turned home 2.
- Commonwealth: arrived 12, ships lost 7, sailed 5, turned home 5, formed 3, landed 3, took a city 3, disbanded 1.
- Japan: ships lost 68, arrived 31, sailed 14, turned home 10, landed 9, took a city 7, formed 5, disbanded 4.
- Japan TF2 turn 44 (Early Nov 1942): Foochow (47,69) TAKEN by Japan
- Japan TF2 turn 56 (Early May 1943): PORT MORESBY (74,33) TAKEN by Japan
- Japan TF3 turn 64 (Early Sep 1943): BATAVIA (35,36) TAKEN by Japan
- Japan TF2 turn 67 (Late Oct 1943): Rockhampton (77,20) TAKEN by Japan
- Commonwealth TF1 turn 89 (Late Sep 1944): Akyab (22,62) TAKEN by Commonwealth
- Japan TF2 turn 90 (Early Oct 1944): Espiritu Santo (92,28) TAKEN by Japan
- Commonwealth TF2 turn 96 (Early Jan 1945): Medan (27,46) TAKEN by Commonwealth
- Commonwealth TF1 turn 128 (Early May 1946): Ulithi (70,49) TAKEN by Commonwealth
- Japan TF5 turn 141 (Late Nov 1946): Lae (74,36) TAKEN by Japan
- America TF6 turn 146 (Early Feb 1947): Tarawa (98,44) TAKEN by America
- America TF6 turn 148 (Early Mar 1947): KWAJALEIN (93,50) TAKEN by America
- Japan TF1 turn 151 (Late Apr 1947): Soerabaja (42,35) TAKEN by Japan
- America TF6 turn 157 (Late Jul 1947): PORT MORESBY (74,33) TAKEN by America
- [266598.688] Turn 23 (Late Dec 1941) Japan TF1 [forming]: KIDO BUTAI task force for SINGAPORE (34,43), home port TOKYO (66,78): 13 warships (6 CV, 2 BB, 3 CA, 2 DD), 0 SS, 0 transports with 0 of 0 troops, 18 planes (0 fighters): 7 B5N2 Kate, 10 D3A Val, 1 E13A1 Jake
- [266598.688] Turn 23 (Late Dec 1941) Japan TF1 [forming]: fast transport Brasil Maru (Transport) joins, 20 tiles from port
- [266598.688] Turn 23 (Late Dec 1941) Japan TF1 [forming]: Kido Butai waits in port for 3 fast transports
- [266598.688] Turn 23 (Late Dec 1941) Japan TF1 [forming]: Kido Butai sails from TOKYO (66,78) to the rally at Saigon (36,53) as one stack: 13 warships (6 CV, 2 BB, 3 CA, 2 DD), 0 SS, 1 transports with 0 of 1 troops, 18 planes (0 fighters): 7 B5N2 Kate, 10 D3A Val, 1 E13A1 Jake
- [266598.688] Turn 23 (Late Dec 1941) Japan TF1 [forming]: destroyer 17 Kuchikukantai (Destroyer I) leaves (88,73) to escort fast transport Brasil Maru (Transport) from (71,60) at sea
- [266598.688] Turn 23 (Late Dec 1941) Japan TF1 [forming]: fast transport Brasil Maru (Transport): (71,60) at sea, 38 tiles from port, escort 17 Kuchikukantai (Destroyer I) on its way to it
- [266621.875] Turn 24 (Early Jan 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): (63,60) at sea, 30 tiles from port, escort 17 Kuchikukantai (Destroyer I) with it, sailing in
- [266637.688] Turn 25 (Late Jan 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): (47,56) at sea, 12 tiles from port, escort 17 Kuchikukantai (Destroyer I) with it, sailing in
- [266648.969] Turn 26 (Early Feb 1942) Japan TF1 [forming]: no free cruiser near the rally to join
- [266648.969] Turn 26 (Early Feb 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266648.969] Turn 26 (Early Feb 1942) Japan TF1 [forming]: B5N2 Kate goes ashore in Saigon (36,53) to make room for a fighter
- [266661.844] Turn 27 (Late Feb 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266669.844] Turn 28 (Early Mar 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266669.844] Turn 28 (Early Mar 1942) Japan TF1 [forming]: waiting 5 turns in Saigon (36,53) for its fast transports (1 of 1 here): 13 warships (6 CV, 2 BB, 3 CA, 2 DD), 0 SS, 1 transports with 0 of 1 troops, 21 planes (1 fighters): 7 B5N2 Kate, 1 A6M2 Zero (fighter), 11 D3A Val, 2 E13A1 Jake
- [266677.094] Turn 29 (Late Mar 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266686.375] Turn 30 (Early Apr 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266695.563] Turn 31 (Late Apr 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266704.031] Turn 32 (Early May 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266710.844] Turn 33 (Late May 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266710.844] Turn 33 (Late May 1942) Japan TF1 [forming]: B5N2 Kate goes ashore in Saigon (36,53) to make room for a fighter
- [266710.844] Turn 33 (Late May 1942) Japan TF1 [forming]: waiting 10 turns in Saigon (36,53) for its fast transports (1 of 1 here): 13 warships (6 CV, 2 BB, 3 CA, 2 DD), 0 SS, 1 transports with 0 of 1 troops, 21 planes (2 fighters): 6 B5N2 Kate, 2 A6M2 Zero (fighter), 11 D3A Val, 2 E13A1 Jake
- [266720.125] Turn 34 (Early Jun 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 0 of 1 troops aboard
- [266720.125] Turn 34 (Early Jun 1942) Japan TF1 [forming]: 1 troops board in Saigon (36,53)
- [266720.125] Turn 34 (Early Jun 1942) Japan TF1 [sailing]: SAILS for SINGAPORE (34,43) after 11 turns (full strength): 13 warships (6 CV, 2 BB, 3 CA, 2 DD), 0 SS, 1 transports with 1 of 1 troops, 21 planes (2 fighters): 6 B5N2 Kate, 2 A6M2 Zero (fighter), 11 D3A Val, 2 E13A1 Jake
- [266720.313] Turn 34 (Early Jun 1942) Japan TF1 [softening]: arrived at SINGAPORE (34,43), 3 defenders seen, defense 35: bombardment starts, troops wait aboard
- [266753.781] Turn 39 (Late Aug 1942) Japan TF1 [softening]: bombarded 5 turns, defenses hold (defense 26, defenders' strength 5443, troops 2600, needs 100 pc)
- [266753.781] Turn 39 (Late Aug 1942) Japan TF1 [sailing]: the other of Singapore and Batavia instead
- [266753.938] Turn 39 (Late Aug 1942) Japan TF1 [softening]: arrived at BATAVIA (35,36), 5 defenders seen, defense 60: bombardment starts, troops wait aboard
- [266784.500] Turn 44 (Early Nov 1942) Japan TF1 [softening]: bombarded 5 turns, defenses hold (defense 6, defenders' strength 9611, troops 2600, needs 100 pc)
- [266784.500] Turn 44 (Early Nov 1942) Japan TF1 [returning]: back to the rally
- [266798.563] Turn 46 (Early Dec 1942) Japan TF1 [forming]: in port, forming again
- [266804.875] Turn 47 (Late Dec 1942) Japan TF1 [forming]: Kido Butai target: SINGAPORE (34,43)
- [266804.875] Turn 47 (Late Dec 1942) Japan TF1 [forming]: fast transport Brasil Maru (Transport): Saigon (36,53), in port, 1 of 1 troops aboard
- [266804.906] Turn 47 (Late Dec 1942) Japan TF1 [forming]: D3A Val goes ashore in Saigon (36,53) to make room for a fighter
- [266804.906] Turn 47 (Late Dec 1942) Japan TF1 [sailing]: SAILS for SINGAPORE (34,43) after 1 turns (full strength): 13 warships (6 CV, 2 BB, 3 CA, 2 DD), 0 SS, 1 transports with 1 of 1 troops, 21 planes (3 fighters): 6 B5N2 Kate, 3 A6M2 Zero (fighter), 10 D3A Val, 2 E13A1 Jake
- [266805.094] Turn 47 (Late Dec 1942) Japan TF1 [softening]: arrived at SINGAPORE (34,43), 2 defenders seen, defense 50: bombardment starts, troops wait aboard
- [266847.563] Turn 52 (Early Mar 1943) Japan TF1 [softening]: bombarded 5 turns, defenses hold (defense 25, defenders' strength 5431, troops 2600, needs 100 pc)
- [266847.563] Turn 52 (Early Mar 1943) Japan TF1 [sailing]: the other of Singapore and Batavia instead
- [266847.906] Turn 52 (Early Mar 1943) Japan TF1 [softening]: arrived at BATAVIA (35,36), 5 defenders seen, defense 54: bombardment starts, troops wait aboard
- [266894.969] Turn 57 (Late May 1943) Japan TF1 [softening]: bombarded 5 turns, defenses hold (defense 0, defenders' strength 10424, troops 2600, needs 100 pc)
- ... 129 more Kido Butai lines
- No new task force: 33 lines; last: [271266.125] Turn 169 (Late Jan 1948) Japan: no new task force: 49 ports, 67 enemy coastal cities seen; 7 in no port's sea, 12 too far, 46 short of free ships near the port (4 warships, 2 assault transports), 0 without air cover

## Japanese opening: Manila and Batavia attacks, drafts (WW2_JapanOpening.log, build 25)
16 lines.
- [266625.375] Turn 24: Artillery (1 units) attacks MANILA from (50,56), odds 74 pct, Japanese strength 58 against 35 (needs 150 pct)
- [266626.563] Turn 24: 4 Armored Regiment (Type 95 Ha-Go) (1 units) attacks MANILA from (50,56), odds 97 pct, Japanese strength 32 against 18 (needs 150 pct)
- [266677.094] Turn 29: drafted Japanese Infantry '41 in Hakodate for the cities without a defender (8 left), it goes to Tokyo
- [266688.438] Turn 30: draftee Japanese Infantry '41 flies from Tokyo to Amboina, which had no defender
- [266695.563] Turn 31: drafted Japanese Infantry '41 in Nagasaki for the cities without a defender (6 left), it goes to Tokyo
- [266697.344] Turn 31: draftee Japanese Infantry '41 flies from Tokyo to Aparri, which had no defender
- [266704.031] Turn 32: drafted Japanese Infantry '41 in Sapporo for the cities without a defender (6 left), it goes to Tokyo

## Airlifts (WW2_Airlifts.log, build 25)
- Japanese Empire (0): 129 airlifts; most to Kaifeng 36, Wuhan 33, Hanoi 15, RANGOON 7, Rabaul 4.
- United States (1): 128 airlifts; most to IWO JIMA 19, Wake 18, Samoa 15, GUADALCANAL 15, San Diego 7.

## Stacks that took a nearby target (WW2_NearbyTarget.log, build 25)
13 lines.
- [269210.500] Turn 142 (Japan): stack of 17 at (54,83) turns to Vladivostok, 8 tiles away (area target CALCUTTA is 37 tiles away)
- [269213.094] Turn 142 (Japan): stack of 6 at (29,69) turns to Dinjan, 6 tiles away (area target CALCUTTA is 12 tiles away)
- [270176.813] Turn 157 (Japan): stack of 6 at (30,63) turns to Akyab, 8 tiles away (area target CALCUTTA is 13 tiles away)
- [270436.000] Turn 161 (Japan): stack of 18 at (37,73) turns to Chengdu, 6 tiles away (area target CALCUTTA is 20 tiles away)
- [270436.031] Turn 161 (Japan): stack of 4 at (32,65) turns to Baiyu, 7 tiles away (area target CALCUTTA is 15 tiles away)

## Japanese veterans going home to upgrade (WW2_Veterans.log, build 25)
84 lines.
- [266621.875] Turn 24: 175 Japanese land veterans (level 2+); 0 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [266686.375] Turn 30: 181 Japanese land veterans (level 2+); 0 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [266734.406] Turn 36: 202 Japanese land veterans (level 2+); 6 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [266772.375] Turn 42: 221 Japanese land veterans (level 2+); 5 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [266811.250] Turn 48: 247 Japanese land veterans (level 2+); 25 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [266862.500] Turn 54: 274 Japanese land veterans (level 2+); 18 of them stranded in conquered cities (an upgrade exists but not where they stand); 4 on their way home to upgrade
- [266928.531] Turn 60: 301 Japanese land veterans (level 2+); 13 of them stranded in conquered cities (an upgrade exists but not where they stand); 15 on their way home to upgrade
- [267004.250] Turn 66: 303 Japanese land veterans (level 2+); 11 of them stranded in conquered cities (an upgrade exists but not where they stand); 4 on their way home to upgrade
- [267077.656] Turn 72: 330 Japanese land veterans (level 2+); 8 of them stranded in conquered cities (an upgrade exists but not where they stand); 1 on their way home to upgrade
- [267174.688] Turn 78: 346 Japanese land veterans (level 2+); 7 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [267266.688] Turn 84: 358 Japanese land veterans (level 2+); 5 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [267367.531] Turn 90: 353 Japanese land veterans (level 2+); 5 of them stranded in conquered cities (an upgrade exists but not where they stand); 1 on their way home to upgrade
- [267490.688] Turn 96: 366 Japanese land veterans (level 2+); 25 of them stranded in conquered cities (an upgrade exists but not where they stand); 1 on their way home to upgrade
- [267637.406] Turn 102: 395 Japanese land veterans (level 2+); 15 of them stranded in conquered cities (an upgrade exists but not where they stand); 3 on their way home to upgrade
- [267815.469] Turn 108: 406 Japanese land veterans (level 2+); 17 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [268028.094] Turn 114: 403 Japanese land veterans (level 2+); 13 of them stranded in conquered cities (an upgrade exists but not where they stand); 2 on their way home to upgrade
- [268222.656] Turn 120: 433 Japanese land veterans (level 2+); 14 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [268434.281] Turn 126: 441 Japanese land veterans (level 2+); 12 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [268721.719] Turn 132: 397 Japanese land veterans (level 2+); 13 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [268996.125] Turn 138: 394 Japanese land veterans (level 2+); 11 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [269307.531] Turn 144: 405 Japanese land veterans (level 2+); 11 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [269681.219] Turn 150: 397 Japanese land veterans (level 2+); 11 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [270099.094] Turn 156: 384 Japanese land veterans (level 2+); 11 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [270537.844] Turn 162: 399 Japanese land veterans (level 2+); 9 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [271129.031] Turn 168: 429 Japanese land veterans (level 2+); 6 of them stranded in conquered cities (an upgrade exists but not where they stand); 0 on their way home to upgrade
- [270665.844] Turn 163: veteran 18 Independent Mixed Brigade (Japanese Infantry '43) (level 5) leaves Kalgan for Dairen to become Japanese Infantry '45 (64 gold), on foot

