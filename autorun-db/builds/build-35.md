# Build 35

Playtesting build: balance and obvious gaffes (Tigran, 27 Dec 2026: "build 35 will be playtesting build, with the focus on
balance and obvious gaffes"). Branch build-35, made from build-34 at 6c46150 (build 34 is complete and frozen).
Bugs come first and supersede everything else.

## Games
- Game 1, 27 Dec 2026: build-35 at 2918310 (air rule and strict master in, mine cost and Hilfskreuzer repairs not yet),
  seed 288462604, -NewGame (no -JapanRefuses), set to 120 turns, T22 to T125 in 40 minutes (about 23 s a turn).
  Logs in raw/build-35-2026-12-27-T125, summary in build-35-games/.
  - Divine Wind: the Home Islands Reinforcements event (T78) after America took IWO JIMA on T77.
  - Why it stopped at T125: Japan accepted the surrender on T125, which ends the game (Allied domination victory, Japan 5 :
    Allies 15). Not a bug: the run had no -JapanRefuses switch.
  - Stability: 0 Python errors, no crash, no hang. Loop guard 150 no-progress stops, 245 wrong-domain fixes; no endless loop.
  - Surrender: from T115 only Saipan was missing; it held out until the Commonwealth took it T124 (47 turns after Iwo Jima).
    Japan kept Batavia, Peking, Nanking, Shanghai and Tokyo.
  - Malaya: Kuala Lumpur never fell (Malaya second wave landed T22), so the Singapore siege and surrender never started:
    Singapore CW all game, first time since two build 32 games. Batavia Japan T28 (Java surrender) to the end.
  - Key cities: Manila Japan T24, US T103 (MacArthur returned). Guadalcanal Japan T23, US T51. Port Moresby, Midway, Lae
    never taken. Rangoon Japan T24, CW T64. Kwajalein US T65, Iwo Jima US T77, Okinawa US T80. USSR took Manchuria and
    Korea T112-T122 (PRC handovers Hsinking, Harbin T117, Mukden T119).
  - Build 35 features: Japan's attitude to Siam and Vichy set to Annoyed at the start (logged); air rule: 40 air-strike kills,
    all on units under 40% health before the strike; strict master not logged (gifts are not in any log).
  - Atomic bombs 4 dropped (Osaka, Tokyo, Hiroshima, Sapporo), 1 met by fighters. Fukkaku 17 appeared, held 14 of 25 defenses
    (attacker odds 41.9%; build 34 game 11.9%), 4 Tunnel Complexes. MacArthur to Tokyo at the surrender.
  - Mines: Japan laid 18 by ship, 6 hits inflicted, none sunk; Allies laid none (no Aerial Mining by T125).
  - Stalin: 50 deals, 9 Allied bribes (258 gold), 0 refusals.
  - Idle stacks: US Pearl Harbor up to 50 units on 49 turns, San Francisco up to 30, Kwajalein 13.

## Changes in build 35
Fixes come in batches from his "Build 35 ideas" Doc.
- Batch 1 (27 Dec): 8fa96aa every human sees the movie of a Japanese win (his T23 save: he was America, accepted
  America Sues for Peace, got the win text but no movie); 56e8f57 the offer opens "Less than two years after Pearl Harbor"
  instead of "1943.". Then every human sees the winner's movie (a losing Japan too) and the losing side gets
  "You have been defeated!" after the win text. DLL a01d1a66 (461635f). Untested.
- Batch 2 (27 Dec): da0522b AI midgets value unbuildable battleships (40 x strength), so they strike Pearl Harbor;
  91cbcfa Task Force 8 cruisers start with Enterprise; 8c1b7bb port raids weigh a Naval Air Station as a destroyer;
  Pearl Harbor plane swap with carrier planes listed last so 3 board each station; Ivory at 26,65; Tora! Tora! Tora!
  text; 41285c1 Combat promotions counted once in air combat (were doubled for every plane). DLL e603d942 (77e8655).
  Compare with older builds: AI midget targets and Pearl results change from build 35 on. Untested.
- e0f5aba: an Annoyed or Furious AI Japan master gives its vassals no gifts and asks for a resource at most every 3 turns.
  DLL f2885b5e (7f05b20). Untested.
- New games start Japan Annoyed (-6) with Siam and Vichy France (Python, WW2Vichy.annoyJapanWithVassals).
- Hover help: why an air strike or range bombard can do nothing on a tile (DLL 6626c775).
- 0328d69: no air combat limit. Any plane can strike any unit to death, ships included, where it is open to planes;
  fighters still never roll the one-shot; Fort and Bunker-city troops stop at 25%, Fukkaku at 75%. DLL 57dfe9f6 (9e875a6). Untested.
- 5d073c2: every mine-laying mission costs the plane or ship 10% of full health (WW2_MINE_LAY_HEALTH_COST); needs more than that to lay.
- 49ef41c: Hilfskreuzer loses free March, repairs at sea at stock rates; raider AI heals at sea when no enemy within 2. DLL dda21fef (320f59f). Untested.
- dd041c8: AI Japan opening moves the 8th Australian Division from Kuala Lumpur to Singapore (game 1: KL held all game).
- e0f673d: AI strike plan (every AI nation): one target city, bombers bomb defenses then strike, ships range bombard, troops wait up to 2 turns while defenses can be lowered. Logs/WW2_StrikePlan.log. DLL 00871966 (47563e9). Untested.
- d7e0149: AI Japan opening raids replace scripted sinkings: midgets, then 21 Kido Butai planes Port Airbomb Pearl; 3 Bettys + 3 Sallys with Surprise Port Airbomb Force Z. Model: 1.5 BB sunk at Pearl, Force Z 56% at least one sunk. DLL 1f827066 (7f7310f). Untested.
- 6ca64ef: Run Autorun.cmd choice 2 starts a new game for Tigran to play as a nation he picks (0-8, not India), full screen, random seed; DLL setWW2HumanSeat (9eb4830). New Game icon now gets a random seed too. Untested.
- dd7084d: human Japan Indochina Bettys/Sallys start with Surprise. Correction: AI Force Z raid uses 3 Bettys + 4 Sallys; model 62% at least one sunk, 21% both. 401e731/f6bb0dc: choice 2 crash fixed (STANDARD_HANDICAP read as text); ba1ad63 launcher no longer minimizes game.
- 1892e6b: Force Z back in SINGAPORE (34,43), the opening raid is Port Airbomb there again. Not played. Replaces the next line.
- 60c7179: Force Z starts at sea at 35,44; Genzan Naval Air Group is a Kate; AI opening raid = Air Strike on Force Z tile. Model 39% at least one sunk, 6% both (one-shot 10% at sea). DLL 4ae507c. Map data regenerated.
- Surprise one-shot at sea 10->20% (his pick): Force Z model 64% at least one sunk, 21% both.
- Ulithi: TF landing never entered empty cities from ships (canMoveInto attack flag); fixed. Listed targets now tier 2 (60% bonus). In next autorun: WW2_TaskForce.log "attack Ulithi (70,49) from the ships" / WW2_Captures Ulithi.

## Midway batch, 27 Dec 2026: 5 games, random seeds, T22 to T42, build-35 at dbf93f5
Seeds 837939425, 1816643878, 7251428, 403211756, 1290119274. Normal speed, new games. Logs in raw/build-35-2026-12-27-midway-game-N-seed-S.
- Stability: 5 of 5 finished, 0 Python errors, no crash, no hang. Divine Wind: not triggered in any.
- Average victory cities Japan 13.6, Allies 6.4 (US 2.4, CW 3, China 1, Dutch 0).
- Same in 5 of 5: GUADALCANAL and Kuala Lumpur Japan T23, BATAVIA and RANGOON T24, SINGAPORE surrender T27, Akyab taken T24 and back to the CW T26. Lae, PORT MORESBY never taken.
- MIDWAY Japan in 4 of 5 (T36, T38, T39, T38), above the 40-60% target. Japan sailed T32 with 2 troops every time. MANILA Japan in 4 of 5 (not game 3).
- BUG, strike plans: 251 Japanese raids (64, 8, 80, 42, 57) to bomb city defenses never lowered them: Changsha 60%, Sian 60%, Ruijin 50%, also CW on RANGOON and Mandalay 45%.
  Cause: AI_ww2StrikePlanMove (CvUnitAI.cpp, about line 22297) sends MISSION_AIRBOMB. With the DCM air bombing option on, CvUnit::airBomb on a city
  only rolls for population loss (CvUnit.cpp, about 5790); defenses are lowered only by MISSION_AIRBOMB1 (airBomb1). The defense never reaches 0, so the
  planes never go on to strike the defenders. Fixed in the source in 621abc3d (27 Dec, Airbomb Defenses for AI bombers); needs a DLL build, not tested. The task force planes use the same mission (CvWW2TaskForce.cpp, about 5824).
- US passive: 0 landings in 5 games. First transport target GUADALCANAL, transports often empty. Games 2-4 formed no task force ("short of free ships near the port",
  4 warships and 2 assault transports). Game 1 formed one T40; game 5's waited 15 turns in PEARL HARBOR with 16 warships and 3 of 3 troops.
- Pearl raid: 21 port raids T22 in every game. US battleships lost on T22: 1, 0, 2, 0, 2 (average 1.0, model 1.5; not split by weapon).
- Force Z: a King George V-class and a Queen Elizabeth-class battleship lost on T22 in 5 of 5 (model 64%; not split by weapon).
- Works: Malaya 8th Australian move, mine cost (exactly 10 health, 23 missions), Hilfskreuzer healing at sea.
- Not a bug: Thor logged sunk on T37 and back on T38. Tigran's rule: Thor returns after being sunk.
- Untested: Ulithi and second-tier targets (no US landing), atomic bombs, Fukkaku in combat, air rule not checked in this batch.
- Log format bug: "45before" and "45(wait": the percent sign is lost.

## Midway batch 2, 27 Dec 2026: 5 games, random seeds, T22 to T42, build-35 at 53f7f4d
Seeds 118885602, 846125815, 1734372165, 599382805, 503019662. Logs in raw/build-35-2026-12-27-midway2-game-N-seed-S. "Before" is the batch above (dbf93f5).
- Stability: 5 of 5 finished, 0 Python errors, no crash, no hang. Divine Wind: no line in any log.
- Average victory cities Japan 13.8 (before 13.6), US 2.2 (2.4), CW 3, China 1, Dutch 0.
- FIXED, city defenses: raids now lower them (Changsha 58 to 25, its floor; Sian 60 to 0) in 1 to 2 turns, then the planes strike the troops.
  Defense raids 30, 24, 28, 37, 44 (before 72, 8, 80, 42, 73, no effect); air strikes 49, 68, 48, 66, 30 (before 0).
  Result: Sian fell in games 4 and 5 (T35, T33), Changsha T33, Changde T37 and Kweilin T41 in game 1. Before: none of them in 5 games.
- FIXED, Doolittle raid: flew T27 in 5 of 5, over TOKYO in 4, intercepted in game 3. Before: did not fly in games 1-4.
- BETTER, US force for MIDWAY: formed T23, sailed T26-T28, landed 2 to 3 troops on MIDWAY T27-T29 in 5 of 5 (before 0 landings).
- NOT FIXED, MIDWAY: Japan in 4 of 5 (T39, T38, T38, T37; US held game 2), as before. Target 40-60%.
- BUG, the guard fleet does not stay:
  Games 1, 3, 4: at MIDWAY T29-T33. T33: 17 Japanese warships next to it, odds 22-24% (45 needed), no ship attack. Next turn its flagship is sunk
  and the whole fleet is in or near PEARL HARBOR, about 20 tiles away. Game 2: the same after its flagship was sunk T28-T29, fleet 36 tiles south. What moves it is not known.
  Then ww2DoMidwayGuard (CvWW2TaskForce.cpp) ends the guard: "still in port N turns after sailing" counts from the sailing turn, not from the return, so a fleet
  that comes back to port 4 or more turns after sailing is released at once ("never left port") although it did sail. Seen in games 1-4 (T33-T35).
  Game 5: sailed T26 for one damaged ship, lost or lost touch with half its warships by T28, released. Not there when the Kido Butai arrived T34.
- The log line "0 planes fly" does not prove the planes stayed aboard: planes take their own turn first (AI_ww2TaskForceAirMove), and an air attack at 107,69 is logged T33 in games 1, 3, 4.
- NOT FIXED, US offensive: after the guard the target is GUADALCANAL in 5 of 5, but the force still waits in PEARL HARBOR at T38-T40 with 0 to 3 of 3 to 4 troops aboard. No sailing, no landing.
- MANILA Japan 5 of 5 (T24-T25; before 4). SINGAPORE surrender T27, Kuala Lumpur and GUADALCANAL T23, RANGOON T24, BATAVIA T24-T25, Soerabaja T28: 5 of 5.
- Pearl raid: US battleships lost T22: 1, 4, 0, 1, 4 (average 2.0, before 1.0, model 1.5).
- Force Z back in SINGAPORE port: 7 raids T22 in 5 of 5; at least one battleship lost in 4 of 5, both in 2 of 5 (before both in 5 of 5; model 64% and 21%).
- Units lost on average: Japan 171, US 98, China 62, CW 54, Dutch 21 (before 163, 99, 57, 46, 21).
- Mines: 4, 5, 4, 5, 6 missions by Japan, 10 health each. Allies none.
- Ulithi: chosen once, as a stepping stone (game 3, T39), not attacked. Second-tier targets still untested.
- Log format bug remains: "(58before)" has lost its percent sign.

## Guadalcanal test, 27 Dec 2026: 5 games, random seeds, T22 to T51, DLL c1152eb
Seeds 2032026143, 1823403623, 1453619782, 1533977917, 929816802. Logs in raw/build-35-2026-12-27-guadalcanal-game-N-seed-S.
Question (Tigran): does the stronger MIDWAY hurt the GUADALCANAL quest?
- Stability: 5 of 5 finished, 0 Python errors, no crash, no hang. Divine Wind: no line in any log. Game 4: the loop guard cut one A5M short (T38, 4 AI updates), cheap and known since build 30.
- GUADALCANAL quest: Japan won it on T49 in 5 of 5 and held the city from T23 to the end. No US force sailed for it by T50. The 4 newest build 32 games: America T41 in 4 of 4.
- Cause 1, the MIDWAY guard. The first US task force now forms T23 for MIDWAY instead of GUADALCANAL. It is damaged there and gets GUADALCANAL as target only on T40, T46, T39 (games 2 to 4), never in game 1; sunk T34 in game 5.
- Cause 2, older and not from the MIDWAY work: commit 11834c2 (26 Dec, build 34) put GUADALCANAL on WW2_AI_SURRENDER_CITIES. A landing at a city on that list waits for WW2_AI_TF_SURRENDER_TROOPS (6)
  troops until turn WW2_AI_TF_SURRENDER_WAIT (20) of forming (CvWW2TaskForce.cpp). The US forces had 2 transports with 3 or 4 troops, full, and lay in PEARL HARBOR. Game 5 shows it alone is enough to lose the quest: target T34, 15 turns in port, T49.
  It fits the older long games: build 33 sailed T36 and took it T41; build 34 sailed T42, took it T47; build 35 at 2918310 sailed T46, took it T51, after the deadline. Read from code and logs, not yet tested with a change.
- MIDWAY: US all game in 5 of 5 (before: Japan 4 of 5 in both batches). Target is 40-60% Japanese, so it has gone from too weak to too strong. T40 reward: America in 3 (5, 2, 3 Kido Butai carriers lost), Japan in 2 (none lost).
- FIXED, US fleet sails as one stack: 15 of 15, 16 of 16, 15 of 15, 15 of 15, 16 of 16 (T27 to T31), stays by MIDWAY and fights the Kido Butai T33-T37. It did not go out again after returning to port by T50.
- Magic (T27 to T30): the Commonwealth unit went to MIDWAY in 5 of 5. The 221st Marine Fighting Squadron went in 3 of 5 (games 2, 3, 5); in 1 and 4 it was already gone. Whether they stay there until T40 is not visible in the logs.
- Average victory cities Japan 12.8 (before 13.8 at T42), US 3, CW 3.2, China 1.
- MANILA, BATAVIA, RANGOON Japan T24, SINGAPORE surrender T27, Akyab back to the Commonwealth T27-T32: 5 of 5. RANGOON retaken T25 in game 1.
- Units lost on average to T51: Japan 238, US 104, China 87, CW 76, Dutch 23 (longer games, not comparable with the T42 batches).
- Mines: 11, 9, 7, 8, 8 missions by Japan. Allies none. Second-tier US targets still untested.

## Guadalcanal test, batch 2, 27 Dec 2026: 5 games, random seeds, T22 to T51, DLL 85dce2d (code 54c3849)
Seeds 382530165, 1825654863, 1737348781, 1058092493, 942622510. Logs in raw/build-35-2026-12-27-guadalcanal2-game-N-seed-S.
Tested: b4f878c (a US force for GUADALCANAL sails after 5 turns when loaded, else after 10 turns with 3 troops) and 54c3849 (a second US force only for GUADALCANAL). Tigran's aim is now about 60% for the historical side (America).
- Stability: 5 of 5 finished, 0 Python errors, no crash, no hang. Divine Wind: no line in any log.
- GUADALCANAL quest: America won 2 of 5 (games 3 and 5, city taken T47 and T48). Before the fix 0 of 5. In games 2 and 4 America took the city on T50, one turn after the deadline. In game 1 the fleet was off the city on T50.
- The second US force formed T34, T34, T32, T34, T31 and sailed T47, T44, T42, T44, T43 with 4, 3, 3, 3, 4 troops and 13, 16, 10, 15, 13 warships. It was never held for lack of a fighter.
- What makes it late: troops. After 5 turns in PEARL HARBOR it had 0 or 1 troop aboard in 5 of 5, so the fast 5-turn departure never happened. Games 1 and 5 moved to MIDWAY and loaded 3 Marines there.
- From sailing to arrival 3 turns, then 2 turns of bombardment. Games 2 and 4 landed 3 tank units beside the city on T49 with 0 defenders seen and none attacked that turn. In game 5 a unit attacked from the ships in the same turn, also with 0 defenders seen. Why (found 28 Dec from the code, commit 084723f on build-35): a troop without the Amphibious promotion always went to the landing tile when one existed, even with no defender left; game 5's unit attacked from the ships because it could. Game 4 is the T50 screenshot Tigran sent. Fixed in DLL cd42940: with no defender left the troops walk in from the ships. Next batch: the landing line should read "N walk in from the ships (no defender left)" and the city fall on the landing turn.
- MIDWAY: American on T40 in 5 of 5, as in the batch before. Japan took it on T48 in game 2. T40 reward: America 3 (2, 5, 2 Kido Butai carriers lost), Japan 2 (none lost), the same as before.
- US MIDWAY fleet sailed as one stack T31, T31, T29, T31, T28 (15, 17, 15, 15, 17 ships).
- Magic (T28 to T33): the Commonwealth unit went to MIDWAY in 5 of 5, the 221st Marine Fighting Squadron in 2 of 5 (games 3 and 4), already gone in the others.
- Average victory cities Japan 12.2 (before 12.8), US 3.8, CW 3, China 1. America kept MANILA in game 4.
- BATAVIA and RANGOON T24 or T25, SINGAPORE surrender T27, Akyab back T26 or T27: 5 of 5.
- Units lost on average: Japan 231, US 104, China 87, CW 66, Dutch 21 (before 238, 104, 87, 76, 23).
- Mines: 8, 6, 7, 13, 7 missions by Japan. Allies laid none.

## Guadalcanal test, batch 3, 27 Dec 2026: 5 games, random seeds, T22 to T51, DLL 928fa11
Seeds 73558649, 789994481, 1692512765, 1444140578, 470461628. Logs in raw/build-35-2026-12-27-guadalcanal3-game-N-seed-S.
Tested: 7c8713e (US mainland trains up to 4 troops for GUADALCANAL from T23 and flies them SAN FRANCISCO to PEARL HARBOR), 6c1d55f (guns aboard do not count as troops), 084723f and cd42940 (troops walk from the ships into an emptied city). Aim: about 60% for America.
- Stability: 5 of 5 finished, 0 Python errors, no crash, no hang. Divine Wind: no line in any log.
- GUADALCANAL quest: America won 4 of 5 (city taken T41, T44, T44, T44), before 2 of 5. In game 5 America took the city on T49, but Japan had already got the reward that turn. America held the city at the end in 5 of 5 (before 4 of 5).
- The second US force formed T28, T34, T34, T34, T34 and sailed T36, T39, T39, T39, T43 (before T47, T44, T42, T44, T43) with 4, 4, 3, 3, 4 troops (MacArthur also in games 3 and 4) and 12, 12, 12, 9, 15 warships. All 5 sailed because they were fully loaded; before, all 5 sailed on the longest-wait rule.
- Airlifts SAN FRANCISCO to PEARL HARBOR: 3, 5, 4, 4, 3, total 19, first on T27 or T28 in games 1 to 4 and T32 in game 5. Batch before: total 4, first on T38.
- Troops "for GUADALCANAL" were ordered T24 to T26 in every game: 3, 3, 4, 4, 4.
- Game 5 was late because its first Marine was flown to MIDWAY (T28) instead of PEARL HARBOR. The force had 3 of 4 troops on T39 and the fourth came by air on T42.
- After the capture guns and tanks fly SAN FRANCISCO to GUADALCANAL: 8, 6, 6, 4, 1. The force goes on to KWAJALEIN (games 1, 3, 4) or SAIPAN (game 2).
- MIDWAY: American all game in 5 of 5. T40 reward: America 4 (5, 4, 5, 3 Kido Butai carriers lost), Japan 1 (game 3, none lost). Before 3 to 2. Five games are too few to call this a change.
- First US MIDWAY fleet sailed T25, T31, T31, T31, T28. In game 1 it sailed without carriers and had no ships left by T38.
- Average victory cities Japan 12.2 (same), US 4 (3.8), CW 2.8 (3), China 1. PORT MORESBY fell T47 in game 5.
- SINGAPORE surrendered T27 in 4 of 5 and was conquered T26 in game 1. BATAVIA T24, in game 3 by surrender T28. MANILA T24 to T28. RANGOON T24.
- Units lost on average: Japan 254, US 104, China 90, CW 79, Dutch 21 (before 231, 104, 87, 66, 21).
- Mines: 4, 8, 9, 7, 7 missions by Japan. Allies laid none.
- If America wins too often: raise WW2_AI_US_FIRST_TROOPS_TURN (23) or lower WW2_AI_US_FIRST_TROOPS (4).

## Philippines test, 28 Dec 2026: 1 game, random seed 751362058, T22 to T94, code 00d2c2f
Logs and saves in raw/build-35-2026-12-28-philippines-game-1-seed-751362058. One game only: it shows that things work, not how often.
- Divine Wind: not triggered, no line in any log. No Japanese home city was captured.
- Stability: 0 Python errors, no crash, no hang. About 15 s a turn; 22 to 35 s from T85 (slowest T88, 35 s).
- Return to the Philippines: started T71 for Japan and America. Japan handed Leyte over the same turn (1 unit withdrew, 0 lost). 6 units moved in: 95th, 83rd, 92nd and 24th Divisions from PEARL HARBOR, an M4A3R3 Zippo and an Artillery from GUADALCANAL. No planes moved in (up to 4 are allowed).
- MANILA: US force TF2 chose it T76 with Leyte as staging port, sailed T80 (13 warships, 4 transports, 8 of 8 troops, 13 planes), bombarded 3 turns (defense 65 to 0), landed T83, lost 4 ships by T84, took the city T85, 10 turns before the deadline. Still American at the end. The done event fired T85; free technology Mechanical Bombsights.
- GUADALCANAL: quest T37, America took it T44 and won T49. The reward step for the winner ran T49 without an error while America held the city; no log line names the Airbase or the two planes. Convoy odds from T50: Japan 200%, America and the Commonwealth 50%. Convoys sunk up to T49: Japan 1, America 1, CW 1; from T50: Japan 7, America 1, CW 1. The island did not change hands after T49, so the swap and its message are untested.
- MIDWAY: American all game; T40 reward America (1 Kido Butai carrier lost).
- Myitkyina: quest T50, won by Japan T86 (2 units at Mandalay). Merrill's Marauders (at 23,68) had odds of 2 in 1000 against it and did not attack (T84, T85).
- Myitkyina army of China: 21 of 30 units could march T85, strength 55250 against 53002, but it still gathered.
- China collapsed: Changsha T76, Kweilin T87, CHUNGKING, Kunming and Chengdu T88, Sining T90.
- PORT MORESBY Japan T59. SYDNEY Japan T66, CW T77. CALCUTTA Japan T51, CW T60. RANGOON Japan T24, CW T68. Espiritu Santo Japan T91.
- MacArthur: killed at MANILA T24, moved to Brisbane, ashore on GUADALCANAL T44, back in MANILA T85, aboard for PORT MORESBY T92. Leaps 0, lost at sea 0.
- Idle stacks: Leyte T79 to T87 (up to 14 units), PEARL HARBOR T84 to T93 (up to 15).
- Doolittle raid T27: all 4 B-25s intercepted at TOKYO. Fukkaku: Japan 9, appeared 0. Atomic bombs 0.
- Units lost: Japan 511, China 301, CW 202, US 185, Dutch 26.
- Mines: Japan laid 16 by ship (12 armed), aircraft 0, 1 swept, 3 hits, 30 damage, 0 ships sunk.
