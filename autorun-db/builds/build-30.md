# Build 30

## What changed (build-30 branch, not pushed)
- German raiders for Japan: Hilfskreuzer Thor (T36) and Michel (T44), Monsun U-boats (T66), Taiho (T76); each Hilfskreuzer returns once after being sunk, at the map corner (0,0).
- Naval mine laying by empty Transports and Hilfskreuzer; aerial mining unchanged.
- Mine log WW2_Mines.log (DLL) and a Mines section in the autorun summary (Tigran Dec 19: "we need to know who when and how laid down mines, sweped them and mine damage").
- USS Ward event: "Report the contact" centres the map on Pearl Harbor.
- Autorun saves no longer ask to overwrite the existing save (cb75b74): every 10-turn checkpoint saved to the same file, and the engine asked before replacing it.

## Game 1 (Dec 19 2026, 17:36, seed 1239774442, -NewGame T22-T122, cb75b74)
- No victory at T122: Japan 11 : Allies 9.
- 0 Python errors, 0 loop-guard stops, no hang. 11 saves (10 checkpoints + final), no overwrite popup: the fix works.
- 37 min, 22 s/turn (build 29 games: 29-30 min, 17 s/turn). Turns 102-121 took 7-8 min per 10 turns.
- Key cities: Guadalcanal Japan T23, US T95; Manila Japan T25; Batavia Japan T28 (trade); Singapore Japan T33 (trade), CW T34, Japan T81; Port Moresby Japan T55, US T79, Japan T103; Lae Japan T57; Midway and Pearl Harbor US all game; Rabaul Japan all game. US took Iwo Jima T81, Okinawa T86, Guam T110; CW Mandalay T95.
- Raiders: Komet sunk and returned; Thor arrived T36, sunk by CW, returned; Michel arrived T44, sunk by CW, later by US, returned. All returns at 0,0 (the corner tile, as designed). Monsun U-168, U-183, U-188 arrived T66 at 27,47 (near Medan), as designed.
- Mines (laid/swept/hits taken/damage/sunk): Japan 2/2/3/30/0 (first lay T50, by Michel off Port Moresby); US 0/0/1/10/0; CW 3/1/1/10/0; Netherlands 1 lay, 0 armed. All laying by ship, none by aircraft. 5 hits in all, all on destroyers, 10 damage each, nothing sunk. The two hits on Allied ships came from Japanese mines; the three on Japanese destroyers came from Commonwealth mines.
- Log fix found by this game: the mine log named the team leader as layer, so Commonwealth mines read "laid by player 1 AMERICA" (summary credited US with 3 hits). Fixed in 3dc3044 + c759c1e: the log now names the team and all its nations.
- Losses: Japan 921 lost / 927 killed (Merchant Ship 142); US 206/345; CW 320/277; China 337/294.
- US nuclear: reactor started T100, researching Atomic Bomb Design from T101 to the end; no bomb by T122.

## Japanese Surrender refusal reshaped (claude/build30-wip a7df058, Dec 20 2026; no autorun yet)
- Fight to the bitter end = the young officers' coup succeeds: 12 turns of Japanese anarchy, then a fanatic regime to the end of the game (no research, -75% gold in every city, -4 happiness on the home islands). Never offered again. Was -5 happiness.
- Bug fix: the trigger now counts Atomic Bombs the USA + Britain built (dropped or destroyed ones too), not only live ones. Dec 18 long run (build 29): 6 dropped, 4 destroyed, so the event could stop firing.
- AI Japan picks refusal about 1 time in 20 (AI values 100 vs 1000, random draw).
- What to look for in a long autorun (T110+): PythonDbg.log lines "WW2 turn N: Japan refused to surrender", "coup anarchy put back" (should be rare: golden age only) and "coup anarchy over" 12 turns later; whether the surrender event fires after the US drops bombs.

## PX Sakusen, the Plague project (claude/build30-wip, Dec 20 2026; no autorun yet)
- Project renamed in game to PX Sakusen (Tigran Dec 20 12:22Z). Needs Steam Catapults (the I-400's tech; was Divine Wind), Japan only, a city with Chinese Manpower; cost 3000, Horses +100%.
- On completion: plague in San Diego (else biggest city of Japan's strongest enemy) and an I-400 at 25% health carrying a Biohazard D4Y Judy (Dive Bomber II) next to a random enemy-held West Coast city (Seattle to San Diego).
- Future Tech = DoC Microbiology (Tigran 12:26Z): a running outbreak ends next turn, the nation and its troops immune for good (tech count, since Future Tech repeats).
- What to look for in an autorun (Japan AI): WW2_Plague.log lines "starts the Plague project" (AI Japan starts it as soon as it can, now from Steam Catapults, which is earlier than Divine Wind), "project built in", "plague breaks out in San Diego", "PX Sakusen submarine with a Biohazard plane given near <city>", "plague spreads to", "unit died of plague near", "plague over". Also whether the gifted I-400's plane flies raids (Port/Hangar/vanilla Airbomb missions all count).
- Second round (Dec 20, Tigran's override for a new mission): needs Steam Catapults AND Divine Wind, Japan, a city with Chinese Manpower AND a Laboratory; closed after August Storm (turn 109; hammers come back as gold). New mission Biological Attack for Biohazard planes once armed (25% plague, else one soldier hit, nothing else); ordinary raids no longer spread plague; the old Biohazard +20% vs China is gone. AI Japan (autoruns) is armed on completion (San Diego outbreak + damaged I-400 off the West Coast). Human Japan: I-400 + Yozakura off Tokyo, armed by the Yozakura's first strike from THAT I-400 on any continental US city.
- What to look for in an autorun: WW2_Plague.log "starts the Plague project" only in cities with a Laboratory and Chinese Manpower and never after T109; "biological attack started the plague in" / "no outbreak" / "target immune" lines from AI Biohazard planes; no plague lines from ordinary raids.

## Long game (Dec 19-20 2026, 22:21-02:30 PC time, seed 2018366686, -NewGame T22-T216, aabf7a9 + PC-local Future Tech stop)
Raw logs: autorun-db/raw/build-30-long-T216/ (3df4a44). Japan seat on autoplay, all nations AI. Written Dec 20 2026 from the raw logs.

0. Divine Wind: granted T89 by Home Island Reinforcements 1, after the US took IWO JIMA on T88 (Japan techs 14 -> 15). Home Island Reinforcements 2 fired T107 after the US took OKINAWA on T106.
1. Headline: Allied time victory on T216 (Jan 1950), Japan 8 : Allies 12. The Dec 18 long run (build 29) was Japan 15 : Allies 5. Nobody dropped a single atomic bomb.
2. Bugs / stability: 0 Python errors, no hang, 4 h 09 min (77 s/turn).
   - BUG (fixed Dec 20, claude/build30-wip 6736059 + DLL e7e90b9, not yet pushed): no "over" line, no "WW2 game over" line, no save on game over. Two onGameEnd methods in CvWWIIEventManager.py; the later one (build 29 demographics) replaced the autorun one. The planned "end" save also never came: the game stops sending updates once it is over (launcher ask at 02:20:57, no answer in 10 minutes). The launcher kept the T216 autosave.
   - BUG (known; fix only on the PC, c5af57b): stop=futuretech never fired; Russia had Future Tech from T183.
   - BUG, cause not confirmed: the 3 US atomic bombs (T146, T207, T211) all stayed in Sacramento ("of this type on the tile 1/2/3"), never dropped, and no "rebases to" line in WW2_Nuclear.log. Suspect AI_ww2NukeForwardBase (ec7e800): when generatePath fails it skips the turn without a log line.
   - BUG (log only): WW2_TaskForce.log T36 "SINGAPORE TAKEN by Japan" is the turn the Commonwealth took it back.
   - FIXED Dec 20 (claude/build30-wip 5464fc7, DLL a6e97d9, merged f1d5ee4): bomb cause confirmed. The forward-base code asked for a path, and the path finder fails an air unit on every tile that is not a friendly city, so every base past one tile failed and the bomb skipped silently. Air moves need no path, so the test is gone; WW2_Nuclear.log now has a line for each turn a bomb waits, with the reason ("no enemy city is worth a bomb", "no team city ... reaches a target", "waits at its best base", "stays: here scores ...").
   - FIXED Dec 20 (same commits): Singapore went to Japan on T35 by the surrender event (WW2_Captures.log "by trade") with the task force troops still aboard and no Japanese unit in the city; the Commonwealth retook it on T36. The log now says TAKEN only after the task force's own landing, else "now held by Japan without a landing by this task force", with the defenders. The Singapore and Java surrenders now march the Japanese land units next to the city (also those aboard ships) into it. Check next long run: PythonDbg.log "Singapore surrenders: ... N Japanese units march in", and no Commonwealth capture of Singapore the turn after.
   - Loop guard: 306 "no progress" stops, 231 of them US carrier planes at Guam (71,55) T119-T171, 4 AI updates each (cheap). About 120 "wrong-domain AI fixed" (US carrier planes with attack AI).
3. Victory cities at T215: Japan 8 (Rangoon, Singapore, Peking, Nanking, Manila, Shanghai, Tokyo, Saipan) : US 6 (Okinawa, Iwo Jima, Guadalcanal, Midway, Pearl Harbor, San Francisco) : CW 4 (Calcutta, Port Moresby, Sydney, Kwajalein) : KMT 1 (Chungking) : Dutch 1 (Batavia).
4. Key cities: Manila Japan T25 (all game); Singapore Japan T35 (surrender, 8 POWs), CW T36, Japan T99; Batavia Dutch all game (Japan never landed on Java, so no Java surrender; Kido Butai attack T146 failed); Port Moresby Japan T84, CW T140; Guadalcanal Japan T23, US T72; Midway US all game; Lae Japan T121, CW T152; Rabaul Japan all game; Saipan Japan all game (US invasion target for 88 turns from T73); Wake US all game.
5. Features:
   - Kido Butai: waited in Saigon T24-T35 for one fast transport ("0 of 1 troops aboard"); Japan lost 83 task-force ships.
   - Nuclear: US Fission ~T92 (beeline worked: Dec 18 ~T135), Manhattan started T114, first bomb T146 (Dec 18 T160), 3 built (Dec 18 12), 0 dropped (Dec 18 6). Atomic test events US T117, USSR T155.
   - Surrender event: never possible (Japan held Manila, Rangoon and Saipan to the end).
   - Lend-Lease: 4 sent (KMT T71, T123, T202; USSR T146, T209), 5 refused. Since b6e2836 Lend-Lease sends a real unit and costs no gold, and the AI refusal is a weighted dice roll among refuse and the available units (Tigran, Dec 20), so 5 of 9 refusals fits the dice; not linked to the US treasury.
   - Hilfskreuzers Komet, Michel, Thor: each sunk and back once at 0,0 as designed; mostly sat in Sibu under bombing; 1 mine laid (Komet T45); Thor carried a midget (T94, T117).
   - Indian independence T159: 10 cities, including Port Blair (Japan) and Dinjan (KMT, the Air Transport city), by design ("whoever holds them").
   - Future Tech: USSR T183 (4 by T215, 3177 beakers, the most), US/CW/NL T208, India T215, Japan 0.
   - Divine Wind and Home Island Reinforcements: worked (see 0).
   - Not in this run's code: POW Rush / capture survival / plane upgrades (da2b585), PX Sakusen, Surrender refusal (a7df058).
6. Quests: Midway done (1), Guadalcanal done (1), Return to the Philippines done (2), Myitkyina done for the Allies (1).
7. Mines: JP laid 4 by air + 3 by ship, 23 dropped, 18 armed; hit 72 times, 3709 damage, 33 ships sunk (32 by Soviet mines). US 29 air missions, 145 dropped, swept 4 (first T188). CW 40 air + 2 ship, 182 dropped, swept 15 (first T187), hit 10 times (100 damage). NL 3 by ship. USSR 13 air + 2 ship, 67 dropped, its mines hit 38 times and sank 32. Siam: 37 Merchant Ships sunk on Allied mines off Bangkok (30,55) and (27,51) from T166, and it kept building them.
8. Other likely problems: idle stacks Weipa (CW) 257 units for 129 turns, Darwin 131, Pearl Harbor 143, San Francisco 127, Vancouver 55 (build 30 item 4 still open); US cities switched to Research 1516 times (also Phoenix, Salt Lake City, Boise); KMT hoarded 10015 gold at 0% tax, Siam 3669; WATCH (economy): the US treasury stayed near 0 all game despite +600 to +1000 net a turn, so the money goes somewhere unlogged; PRC had no cities from T104 (Yenan) but stayed in the game; Japan lost 337 Merchant Ships.
9. Suggested next fixes, bugs first: push the final-save fix and the Future Tech stop; find why the bombs stay in Sacramento; Singapore surrender garrison; Kido Butai troop boarding at Saigon; Siam merchant ships and mines.

### Same-length comparison: Dec 18 (build 29) vs Dec 19-20 (build 30), one game each
| | Dec 18, build 29 | Dec 19-20, build 30 |
|---|---|---|
| Result at T216 | Japan time victory, 15 : 5 (US 4, CW 1) | Allied time victory, 8 : 12 (US 6, CW 4, KMT 1, Dutch 1) |
| US Fission | ~T135 | ~T92 |
| First US bomb | T160 | T146 |
| Bombs built / dropped | 12 / 6 (4 destroyed) | 3 / 0 (all idle in Sacramento) |
| Okinawa | changed hands 7 times | US from T106 to the end |
| Final save | none (target 240 > 216) | none (onGameEnd bug), autosave kept |
| Python errors | 0 | 0 |
Dec 18 source: the Build 29 session report (Dec 19 02:44Z) and build30-list.md; its raw logs are only on the PC (Autoruns\2026-12-18 0112 T22-T216), not in this database.

## Map change Dec 20 (claude/build30-wip 343e6e4)
- Tigran: "Also remove Axis from non Axis civs". The USSR, India and Communist China no longer start with the Axis tech (it only opens Militarism). The USSR and Communist China start in Paternal Autocrat instead of Militarism; both keep War Requisition through Communism (71542f3). Japan and Siam keep Axis.
- Expected for the USSR (AI): no 2 gold per military unit (the AI Militarism cost) and no doubled upgrade costs, gold back from -25% to 0, low civic upkeep; it loses the 20% (AI 10%) population free unit support, -25% war weariness and +25% espionage. Check next autorun: Soviet gold and unit count before T96 and at the Soviet entry, and their civics (WW2 logs or the autorun summary).

## Stalin Paranoid trait Dec 20 (claude/build30-wip 0fcd671)
- Tigran: "Rename some stock trait into Paranoid and make it -25% commerce". Stalin gets a third trait, Paranoid (the old TRAIT_CREATIVE): -25% gold, research, culture and espionage. Long run before it: USSR first Future Tech T183, 4 by T216; Allies first at T208. Check next long run: USSR Future Tech turn (should be later, near or after the Allies), Soviet border growth and drafting (culture -25%; drafting needs 20% of the city tile culture), and Soviet gold with the Axis removal (343e6e4) pulling the other way.

## Soviet handover of Chinese cities Dec 20 (claude/build30-wip 43d7f66, override)
- Soviet cities with Chinese Manpower that the USSR did not found go to the PRC at the end of each Soviet turn (Dairen, Pyongyang, Seoul stay Soviet); Japanese culture there becomes PRC culture; PRC gets its best infantry with City Garrison II. Check next autorun (after August Storm, T109+): PythonDbg.log "Soviet handover:" lines and WW2_Captures.log "from 5 Russia to 7 Communist China by trade"; whether the AI USSR keeps pushing into Manchuria and whether the PRC holds the cities.

## Paranoid upsides, Soviet espionage and trade price Dec 20 (claude/build30-wip d25df1e, DLL c501455)
- Paranoid (Stalin): no resistance in captured cities; techs traded to it worth half; stealing a tech costs it half. AI Paranoid: espionage on every met nation, allies included (WW2_PARANOID_ESPIONAGE_WEIGHT 10); asks humans twice in trades (WW2_PARANOID_HUMAN_TRADE_PERCENT 200). PRC handover now waits the would-be resistance turns (city script data WW2HandoverTurn).
- Check next autorun: Soviet espionage slider and steal-tech events against the Allies (PythonDbg/espionage messages), PythonDbg.log "the Soviets take ... handover due turn N" then "Soviet handover:" on that turn, Soviet tech pace (Future Tech turn).

## Game 2 (Dec 20 2026, 10:32-11:03 PC time, seed 1622045277, -NewGame T22-T122, claude/build30-wip 71a68c6)
Raw logs: autorun-db/raw/build-30-game2-T122/ (4f7f84c). Japan seat on autoplay, all nations AI. First run with the cloud fixes: idle-stack step 1, the bomb forward-base fix, the Singapore surrender garrison, the final-save fix.

0. Divine Wind: granted T72, after the US took IWO JIMA on T61.
1. Headline: no victory, a 10 : 10 tie at T122 (game 1 was Japan 11 : 9). Japan took Chungking (T98) and holds Singapore, Batavia, Manila, Rangoon; the US took Saipan, Kwajalein, Okinawa, Guadalcanal, Port Moresby and Iwo Jima back and forth.
2. Bugs / stability: 0 Python errors, no hang, 31 min (19 s/turn); 25 loop-guard stops, all fighters (212 carrier-plane stops in the long run before fix 4).
3. Victory cities at T121: Japan 10 (Rangoon, Singapore, Chungking, Batavia, Peking, Nanking, Manila, Shanghai, Tokyo, Iwo Jima) : US 8 (Okinawa, Saipan, Port Moresby, Guadalcanal, Kwajalein, Midway, Pearl Harbor, San Francisco) : CW 2 (Calcutta, Sydney).
4. Key cities: Manila Japan T25; Singapore Japan T33 (surrender, kept: no Commonwealth retake this time); Batavia Japan T28 (trade); Port Moresby Japan T111, US T117; Guadalcanal Japan T23, US T103; Midway US all run; Lae not taken.
5. Features: idle-stack fixes 1-4 worked (forward shuttle 30 sailings, 4 empty hulls sent, US 11 landings with 2 held, 0 settler ships, carrier planes flew from land 3692 times with 0 loop stops); but San Francisco kept 103 idle units for 52 turns (stayed 100, target none) and Samoa 21 for 68. Nuclear: Manhattan T110, no bomb by T122 (the forward-base fix is untested). PX Sakusen never started. Soviets took Harbin T115 (the PRC handover, 43d7f66, came after this build).
6. Losses: Japan lost 816 units and killed 988; US 251 / 220; CW 363 / 277; KMT 329 / 319; USSR 34 / 34.
7. Mines: Japan laid 3 by ship from T105, all armed, 5 hits on Commonwealth ships for 50 damage; nothing sunk.
8. Compared with game 1: same tie range (11 : 9 then 10 : 10); Singapore stayed Japanese after the surrender (the march-in fix); loop stops 25 (game 1 had 0, the long run 306).
9. Next: San Francisco and Samoa idle piles (idle-stacks step 2 in progress); the long run past T146 for the bomb fix, Paranoid Stalin and the PRC handover.

## Light run to Last Levy (Dec 20 2026, 16:46-17:04 PC time, seed 317920199, -NewGame -Light T22-T99, build-30 58c36b7)
Raw logs: autorun-db/raw/build-30-light-T99/. Events check for the Army-Navy rivalry; the T99 save ("Claude Last Levy T99 2026-12-20 1646") is for Tigran's own WorldBuilder test of the Japanese surrender.

0. Divine Wind: X Day granted it T90, after the US took SAIPAN on T89 (corrected Dec 20 by the cloud thread: Japan's tech count went 15 to 17 on T90 and stayed 17 when HIR_2 fired on T95, so HIR_2 found it already known). HIR_2 fired T95 after the US took OKINAWA on T94. Iwo Jima stayed Japanese, so HIR_1 never fired.
1. Headline: 10 : 10 tie at T98. Japan took every Army choice; the Last Levy's Ichi-Go city (Changde) went back to the KMT on the same turn.
2. Bugs / stability: 0 Python errors, no hang, 18 min (14 s/turn).
3. Japan's events: Rabaul T22 (Army: 2 Garrisons, 2 Nipponese), Junyo T31 (choice 1), Musashi T37 (Army: 2 Chi-Nu, Peking), Hiyo T37 (Army: 2 Infantry '41, Peking), Defense Zone T65 (Army: 2 Infantry '43, 1 Transport, Hong Kong), Taiho T76 (Army: 2 Ki-84, Kaifeng), Shinano T93 (Army: 2 Chi-Nu, 1 SP Artillery, Kaifeng), Last Levy T98 (Army: Ichi-Go took Changde, 21 KMT units moved out; KMT retook it T98). German raiders: Thor T36, Michel T44. HIR_2 T95, X-Day T90. Not fired: Chitose/Chiyoda (Japan never fell to 4 fleet carriers), HIR_1 (Iwo Jima Japanese).
4. Quests: Midway T27 (done T35, Midway stayed US), Guadalcanal T37 (done T49, Japan held), Myitkyina T50 (Allied done T86, Commonwealth holds), Return to the Philippines T71 (done T95, Manila still Japanese).
5. MacArthur: placed in Manila, killed there T24 and moved to Brisbane; no return by T99. Fukkaku: 4 Tunnel Complexes T93-T96 (Sendai, Shanghai, Tokyo, Osaka). Atomic bombs: none.
6. Mines: 0 (no WW2_Mines.log).

## Light run to September 1945 (Dec 20 2026, 19:04-19:31 PC time, seed 2117121332, -NewGame -Light T22-T112, build-30 d818275, DLL 3941997)
Raw logs: autorun-db/raw/build-30-light-T112/. Events check after the coding list was closed; the T112 save ("Claude September 1945 T112 2026-12-20 1904", Early Sep 1945) is for Tigran's WorldBuilder surrender test.

0. Divine Wind: X-Day granted it T97, after the US took SAIPAN on T96 (Japan's tech count went 18 to 19 on T97). HIR_1 fired T103 after the US took IWO JIMA on T102; HIR_2 fired T106 after the US took OKINAWA on T105; neither changed the tech count (no repeat grant).
1. Headline: no victory at T112, Japan 8 : Allies 12 at T111. Tokyo and the Home Islands Japanese; the US retook Midway T93, Guadalcanal T99 and Manila T110.
2. Bugs / stability: 0 Python errors, no hang, 27 min (18 s/turn). WW2_Loops.log 240 lines of single-unit no-progress notes, no repeating unit. Log-only bug: desert attrition and Soviet-capture lines printed "5 3.744508e-308alth" (pyPrint reads the % again); fixed in e47f089 by writing "percent".
3. Japan's events: Rabaul T22, Junyo T31 (Army: 2 Ha-Go, Peking), Musashi T37, Hiyo T37, Defense Zone T65 (Army: 2 Infantry '43, 1 Transport, Shanghai), Taiho T76 (Army: 2 Ki-84, Kaifeng), Shinano T93 (Army: 2 Chi-Nu, 1 SP Artillery, Kaifeng), X-Day T97, Last Levy T98 (Army: Ichi-Go took Changsha, 37 KMT units moved to their capital, 3 units airlifted from Tokyo; Japan kept Changsha to the end), Midget Tokyo T102, HIR_1 T103 (Navy: 2 Submarine I at Tokyo with Ko-hyoteki), HIR_2 T106, August Storm T109. Others: Magic T29, INA 1 T39 and 2 T56, Thor T36, Michel T44, Monsoon T30/T66, convoys sunk x5, Chinese partisans x8. Surrenders: Java T28, Bataan T30, Singapore T33. Not fired: Chitose/Chiyoda, PX Sakusen (no WW2_Plague.log).
4. Quests: Midway T27 (done T35), Guadalcanal T37 (done T49), Myitkyina T50 (Allied done T86), Return to the Philippines T74 (done T95; Manila retaken T110).
5. MacArthur: killed in Manila T24 (to Brisbane), killed in Brisbane T74 (to San Francisco), returned with the Manila recapture T110. Fukkaku: 4 Tunnel Complexes T100-T105 (Tokyo, Seoul, Sapporo, Formosa). Atomic bombs: none; the US researching Atomic Bomb Design at T111 (35762/52488).
6. Mines: Japan laid 3, 3 hits (US 1, Commonwealth 2), Commonwealth swept 1.

## Light rerun with the new Midway (Dec 20 2026, 21:15-21:42 PC time, seed 2117121332, -NewGame -Light T22-T112, build-30 e677088, DLL 1fe7816)
Raw logs: autorun-db/raw/build-30-light-T112-midway/. Same seed as the T112 run above, with the Wake landing, Kido Butai to Midway via Truk and the Midway reward by outcome. Save "Claude Midway rerun T112 2026-12-20 2115".

0. Divine Wind: X-Day granted it T94, after the US took SAIPAN on T93 (Japan techs 16 to 18). HIR_1 fired T110 after the US took IWO JIMA on T109. Okinawa stayed Japanese, so HIR_2 never fired.
1. Headline: no victory at T112, Japan 11 : Allies 9 at T111 (previous T112 run: 8 : 12). Japan took Chungking T91 and Port Moresby T90.
2. Bugs / stability: 0 Python errors, no hang, 26 min. WW2_Loops.log 254 lines, every unit id once (no repeats).
3. Wake: the T22 landing (51st Guards Force SNLF, 5 and 6 Naval Defense Units) attacked T23 at 63/99/99 percent odds and took Wake T23. Wake then served as TF2's staging port.
4. Kido Butai: formed T23 in Tokyo (6 CV, 3 BB, 3 CA), sailed T24 to the rally at Saigon; T30 "Midway's turn has come", formed at Truk T30-T34 (Yamato joined, 2 fast transports, Zeros called in), sailed T34 at full strength (16 warships, 19 planes), arrived T35 (first air attack at Midway T35, so the quest had a fight), landed T37 and took MIDWAY T37/38. The US took it back T101.
5. Midway reward T40: Japan holds Midway, so Japan got Attu and Kiska by trade and the Jakes got radar. Kiska went back to the US T95.
6. Japan's events: Rabaul T22, Junyo T31 (Army: 2 Ha-Go, Peking), Hiyo T37 (Navy), Musashi T37 (Army: 2 Chi-Nu, Peking), Defense Zone T65 (Army: 2 Infantry '41, 1 Transport, Shanghai), Taiho T76 (Navy), Shinano T93 (Navy), X-Day T94, Last Levy T98 (Navy: kamikazes sank USS Hornet with 3 planes, 2 Kamikaze at Tokyo), August Storm T109, HIR_1 T110 (Navy: 2 Submarine I with Ko-hyoteki at Tokyo). Thor T36, Michel T44, Monsun T66. Not fired: Chitose/Chiyoda, HIR_2, Midget Tokyo, PX Sakusen.
7. Quests: Midway T27 (done T40, Japan), Guadalcanal T37 (done T49), Myitkyina T50 (Allied done T86), Return to the Philippines T74 (done T95, outcome 2: Manila still Japanese).
8. American airlifts vs idle stacks: 73 US airlifts, exactly 1 every turn from T48 on (plus T23-T46 gaps), all from SAN FRANCISCO: Samoa 22, Johnston 13, Guadalcanal 6, Bora Bora 6, Juneau 5, San Diego 4, Pearl Harbor 4, Los Angeles 4, Saipan 3, Seattle 2, Kwajalein 1, Hilo 1. Largest idle US stacks: Samoa 54 turns (T57-T111, up to 21 units, no target), San Francisco 46 turns (T64-T110, up to 40 units, no target). Samoa, the biggest airlift destination, is also the biggest idle stack; 15 lifts went to other mainland cities.
9. MacArthur: killed in Manila T25, moved to Brisbane; no return. Atomic bombs: none.

## Light run with Stalin's diplomacy log (Dec 21 2026, 10:29-10:58 PC time, seed 2098950322, -NewGame -Light T22-T112, build-30 9ae510c, DLL 2a4bb7b)
Raw logs: autorun-db/raw/build-30-light-T112-stalin/. New random seed. First run with no Wake landing script, Amphibious attack from ship, MacArthur with task forces, mine-aware paths, raiders, the Steam Catapults push, crowded-city supply gold doubled (2 gold a unit) and the Stalin diplomacy log. Save "Claude Stalin diplomacy T112 2026-12-21 1029".

0. Divine Wind: X-Day granted it T98, after the US took SAIPAN on T97 (Japan techs 18 to 19 on T98). The Divine Wind event fired the same turn and gave nothing new. HIR_1 T101 after IWO JIMA fell T100; HIR_2 T104 after OKINAWA fell T103.
1. Headline: no victory at T112, Japan 6 : Allies 14 at T111 (previous T112 runs 8 : 12 and 11 : 9). Japan took Singapore only on T83 (no early surrender) and never took Batavia; it took Soerabaja T107.
2. Bugs / stability: 0 Python errors, no hang, 29 min (20 s/turn). WW2_Loops.log 239 lines: 238 wrong-domain AI fixes, 1 no-progress (USS Pennsylvania T23); no repeats.
3. Idle stacks under the doubled charge: US crowded peak 23 units (46 gold) on T111 (Samoa 18/11, Pearl Harbor 22/18, San Francisco 42/30), against 64 and 29 units in the two earlier T112 runs. Commonwealth peak 3 (Weipa). Japan never over capacity (peaks 14 and 9 before). Extra US mainland shuttles on 22 turns. Idle stacks: US Samoa 53 turns (up to 20), US San Francisco 33 turns (up to 42), CW Vancouver 31, CW Weipa 20, Japan Tokyo 15, Japan Sapporo 14 (up to 20).
4. Raiders: Japan 290 raider-turns at sea (36%), 128 attacks, 104 sunk, 24 lost, 58 pillages (264 gold), 16 mine layings; Thor 23 sunk, Michel 15. US 18 sunk, Commonwealth 15, Netherlands 15; Soviet subs never sailed. Steam Catapults push picked once (T57).
5. Wake: no Japanese attack in the opening (only a hangar raid T22). Japan TF3 formed T51 at Kwajalein for Wake, lost 3 ships while waiting and disbanded T82 without sailing. Wake stayed American, took 4 US airlifts T65-T68 and served as the staging port of US TF1 (Port Moresby, Manila) and TF2 (Kwajalein).
6. MacArthur: killed in Manila T24, moved to Brisbane; returned when the US retook Manila T87 (Philippines reward). He never boarded a task force (no boarding lines).
7. Mines: Japan laid 16 (13 armed), Commonwealth 1, Netherlands 1; one hit, a Japanese destroyer T83 (10 damage), swept the same turn. No Work Boat lines and no Work Boat losses.
8. Stalin's diplomacy: 41 deals, 17 ended (all AI cancellations after 20 turns but one, a resource lost T96), 0 demands or requests (stock AI makes those only to humans), 0 gifts. Open borders with the Allies T22, cancelled T42, renewed T111. Resource swaps with Nationalist China, the Commonwealth, the Netherlands and America (copper, fur, iron, gold, fish for silk, rice, gems, clam, corn, movies). Map trades with Communist China 8 times. War on Japan T109 (August Storm), on Siam the same turn (Siam's pact). Lend-Lease from the US T109. Attitudes at the end: Stalin Furious to Japan (-25) and Siam, Annoyed to America (-7), Friendly to Mao (+22); America Friendly to Stalin (+23).
9. Japan's events: Chinese partisans x6, Pips T44, Michel T44, Defense Zone Navy T65, Monsun T66, German subs Army T76, INA 1 and 2 T83, Shinano Army T93, X-Day T98, Last Levy Navy T98 (kamikazes sank USS Belleau Wood, 2 Kamikaze at Tokyo), HIR_1 Navy T101, HIR_2 T104, August Storm T109. Bataan surrender T30.
10. Quests: Midway T27 (Japan took Midway T39 with Kido Butai; done T40, Attu and Kiska to Japan by trade; US took them back T101 and T104), Guadalcanal T37 (done T49), Myitkyina T50 (Allied done T86), Return to the Philippines T80 (done T87).

## Three more build 30 games (20-21 Dec 2026, recorded 22 Dec)
Exact commit of each run was not recorded. Raw logs are not in raw/; they are in the run folders on the PC. The run of 20 Dec 12:15 was stopped at once and is not listed.

### Run 2026-12-20 1226 (seed 1811614430, T22-T181)
- no victory (Japan 7 : Allies 13). 0 Python errors. 51 s/turn.
- Key cities: Guadalcanal Japan T23 (US T83); Manila Japan T25 (US T146); Lae Japan T113; Port Moresby Japan T77 (US T133); Midway US all game; Singapore Japan T33; Batavia Japan T24 (Netherlands T24; Japan T28; CW T161); Rabaul Japan T22.
- Taken by the Allies: Guadalcanal US T83; Manila US T146; Port Moresby US T133; Batavia Netherlands T24, CW T161; Rangoon US T180; Iwo Jima US T82; Okinawa US T94; Saipan US T89, US T141; Tarawa US T72.

### Run 2026-12-21 1007 (seed 2046834089, T22-T46)
- stopped early (Japan 13 : Allies 7). 0 Python errors. ? s/turn.
- Key cities: Guadalcanal Japan T23; Manila Japan T24; Lae not captured; Port Moresby CW all game; Midway Japan T38; Singapore CW all game; Batavia Japan T28; Rabaul Japan T22.
- Taken by the Allies: Mandalay CW T31.

### Run 2026-12-21 2017 (seed 1777166479, T22-T210)
- Allies DOMINATION victory (Japan 6 : Allies 14). 0 Python errors; atomic bombs dropped 16 (first T145), stopped by fighters 5. 63 s/turn.
- Key cities: Guadalcanal Japan T23 (US T91); Manila Japan T25 (US T113); Lae Japan T105 (CW T131); Port Moresby Japan T69 (US T96; Japan T119); Midway Japan T39 (US T80); Singapore Japan T50 (US T119; Japan T130); Batavia Japan T28; Rabaul Japan T22 (CW T172; Japan T173).
- Taken by the Allies: Guadalcanal US T91; Manila US T113; Lae CW T131; Port Moresby US T96; Midway US T80; Singapore US T119; Rabaul CW T172; Rangoon CW T163; Mandalay CW T108, CW T109; Iwo Jima US T95; Okinawa US T98; Saipan US T150; Tarawa US T88.
