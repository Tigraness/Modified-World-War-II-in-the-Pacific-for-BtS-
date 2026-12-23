# Build 32

## Headline
- Japanese home city whose capture triggered Divine Wind: not triggered.
- Two full games. This page describes the first unless it says otherwise; the second has its own section at the end. First: (22 Dec 2026, run 1956, seed 912691241, commit 9ed7959). Japan surrendered on T111 (late August 1945), the earliest yet; build 31 surrendered on T125 to T149. One game does not show a trend.
- Stability: 0 Python errors, no crash, no hang. T22 to T111 took 32 minutes.
- Victory cities, Japan : US : CW : China : Dutch = 6 : 8 : 4 : 1 : 1. Japan kept Singapore, Peking, Nanking, Shanghai, Tokyo and Guadalcanal.
- Logs are not in raw/; they are in the run folder on the PC (Saves\single\Claude\Autoruns\2026-12-22 1956 T22-T111).

## Surrender
- T110 is the first turn it is allowed. That turn only the fleet rule failed (6 carriers and battleships, 5 allowed). On T111 Japan had 5.

## Midway and Singapore (the build 32 changes, first game)
- Midway: Magic T28, the Kido Butai sailed T32 with 2 troops and landed T36. Japan took it T37, America retook it T59.
- Singapore: Kuala Lumpur fell T23 and Singapore surrendered T27, so the siege worked. Japan kept it to the end.

## Burma
- Merrill's Marauders: arrived at Dinjan T74, camped at (26,67) next to Myitkyina T75, attack odds 0.3% and then 0%. Gone by T77. The log shows one American G.I. '43 killed by Japan in that window and no other American land loss, so they were almost certainly killed in camp.
- MARS Task Force: arrived T93, same camp T94, waited to T108 with odds of 1% to 9.1%. After T108 its march orders end and it is an ordinary attack unit. It died attacking a Garrison '44, seen as lost on T110 (message in the final save).
- Chindits: not named in any log. Saves show them in Akyab T32 to T74, at (25,61) near Mandalay T82, in Phuket T92 and in the fort at (23,64) from T102, never damaged in a save.
- Myitkyina was Japanese from T24 to the end. Japan won the quest T86, so the Ledo Road reward and its engineers were not tested.
- Rangoon came back to the Commonwealth T86. Mandalay did not.

## Other
- Atomic bombs: Osaka T91, Tokyo T92, one more stopped by fighters. Doolittle raid succeeded T27.
- Fukkaku: 10 Tunnel Complexes, 9 defended, 3 held, 6 lost. Mines: Japan laid 20 by ship, 10 hits; the Commonwealth swept 7.
- MacArthur: killed at Manila T24, moved to Brisbane, back in Manila T71.
- Idle stacks: up to 43 US units in San Francisco and 24 in Pearl Harbor.

## Possible next fixes (not decided)
- An American Burma unit whose march orders have ended attacks at hopeless odds.
- One unit alone has no chance at Myitkyina.

## Second game (22 Dec 2026, run 2051, seed 1358196020, commit 6da184f)
Different seed, and new rules since the first game: the joint attack on Myitkyina, the deadly jungle and the worker log. Two games with different seeds cannot separate rules from luck.
- Stability: 0 Python errors, no crash, no hang. T22 to T111 took 28 minutes. Japan surrendered on T111 again.
- Victory cities, Japan : Allies = 5 : 15. Japan kept Singapore, Peking, Nanking, Shanghai and Tokyo.
- Myitkyina: surrendered to Japan T24 with 1 Japanese unit marching in. The Commonwealth retook Mandalay T28 and Myitkyina T32, when one damaged Japanese unit held it. This was 38 turns before the joint attack rule starts (T70), so luck, not the rule. The rule and the Marauders were not exercised.
- Chindits: in Mandalay T32, garrison of Myitkyina in every save from T52 to T102, never damaged.
- Marauders did not come (Japan did not hold the town). MARS arrived in Myitkyina T93, marched to Mandalay T94; fate not traced.
- Allied quest reward T86: 2 units each for America and the Commonwealth at Dinjan. A Seabees unit stood in Mandalay in the T93 save; the Ledo Road was not checked.
- Japan marched on Mandalay T45 and T54 and did not take it.
- Rangoon: Commonwealth attacks T66 (18 units) and T81 (11) failed, T94 (25) failed, taken T107. First game: taken T86.
- Midway: Magic T33, too late for reinforcements. Japan sailed T32 with 1 troop, arrived T34 and turned back by T40.
- Atomic bombs: Osaka T97, Tokyo T99, one met by fighters T98. Fukkaku: 11 Tunnel Complexes. MacArthur back in Manila T102.
- Workers: malaria 0 (computer players do not build on jungle before Future Tech), 1 captured, 10 captured and disbanded, 22 lost without a killer. Siam lost 8 that way, one every few turns from T69, which fits the stock rule that disbands a worker with nothing to do nearby when a nation has more workers than cities and pays upkeep. No worker appears in the loop log; about 11 stood on one tile through the T62 to T102 saves, most of them in island cities.

## Myitkyina test (22 Dec 2026, run 2131, commit 6da184f plus a temporary event, since deleted)
Not a normal game: run 2051 continued from its T62 save. On T69 an event gave Myitkyina to Japan with 5 Flak, 3 Marine '42, 2 Japanese Infantry '43 and 2 Artillery; the 6 Allied units there moved to Mandalay. The land campaign, task force, city capture and air raid logs match run 2051 up to T68.
- Stability: 0 Python errors, no crash, no hang. Japan surrendered on T114 (run 2051: T111).
- The joint attack was not joint. "Allies make it 100 percent" in every log line means no ally stood beside the town when an army counted.
- China (read from the march orders, the log does not name the nation): marched T70 with 7 units and 2 guns, stood beside the town T72 to T74 at 25 to 29 percent of Japan's strength. 5 Chinese infantry and 2 artillery were killed by Japan T74 to T75, very likely that army; the log gives no place.
- Commonwealth: marched from Mandalay T78 with 11 units and 5 guns, took the town T79 (late April 1944) at 424 percent.
- Marauders: arrived at Dinjan T75, waited at odds of 38 to 56 percent, marched T79 and entered the town T80, after it had fallen.
- Tokyo flew in 5 units T71 to T78 (2 Rikusentai, 2 Chi-Ha, 1 Ha-Go).
- The Commonwealth held it on T86 and the Allies won the quest.
- Cause: allies are counted only once they stand beside the town, and no army waits for another before it marches.
