# Build 27 (branch build-27 from build-26 0ffad53, pushed Dec 14 2026: head ebd9edc)
Commits: f2c79c2 forts; d0184fb Kido Butai + Yamato; 2f686e8 quests; eef463e China Oil + US nuclear + map; ebd9edc DLL, startup message, feature list.
Changed (AI only unless said):
1. Forts: cut-off Forts starve like cities (2 turns grace, 5%/turn to 50%, no heal, Box Defense exempt; human and AI). AI land units take empty enemy Forts within 3 tiles, attack defended ones at 60% odds; paratroopers value enemy Forts (planes-only counts as empty). Log WW2_Forts.log.
2. Kido Butai: rally Saigon (36,53) from T23 with up to 2 cruisers; fast transports come to Saigon with a destroyer escort (or by Japanese waters after 4 turns); strikes Singapore and Batavia; to Midway when both Japanese, after 20 turns south, or from T60. Area bug fixed (ships in port counted): affects all task forces. Combined Fleet no longer disbanded after 30 turns.
3. Quests: Midway no Pearl/Hilo block, reward to coastal capital if Tokyo/SF lost; Guadalcanal Manila OR Singapore, T37-44, penalty only on cities the loser still owns; Philippines Japan lost >=1 of Kwajalein/Saipan/Midway/Guadalcanal, T71-84. WW2_AI_QUEST_OBJECTIVES makes quest cities targets + 2 defenders in their window.
4. New quest The Road to Myitkyina: start T50-60 if Japan holds Rangoon; holder of Myitkyina (27,66) on T86 wins. Allied: Ledo Road (23,67)(24,67)(25,66)(26,66) + China picks X Force or 14th Air Force. Japan: all Nationalist Chinese cities 3 turns disorder, defenses 0. Quest log lines T27-44, 48-60, 70-88, 94-96 include Rangoon/Myitkyina and China.
5. China Oil: when Nationalist China has no Oil, AI US (else AI Commonwealth) gifts 1 Oil if trade-linked (WW2_Diplomacy.log).
6. Yamato goes Hiroshima -> Tokyo, waits in port, joins Kido Butai for Midway.
7. US nuclear (AI US from T72): nuclear-path techs x10 value; best production city builds Atomic Research Complex, Reactor, Manhattan, one nuclear bomber at a time; uranium mine at (165,82) on the map (DLL places one from T72 if American and unmined). WW2_Nuclear.log every 10 turns + each start.
Map changes: (165,82) mine + railroad; Reno culture 500. map/ rebuilt.
Saves: build 26 saves load (new saved data starts fresh).
Runs (Dec 14, PC session session_01NLWX4RqW8H4CYRNTug9xuZ, folders Autoruns\2026-12-14 0317/0342/0407/0434/0501 T22-T120; ~25 min per game; full per-game extracts in builds/build-27-games/):
| Seed | VC at T120 (Japan:US:CW:China:Dutch) | Manila | Singapore | Batavia | Port Moresby | Guadalcanal | KB to Midway | US nuclear T110 |
|---|---|---|---|---|---|---|---|---|
| 1 | 9:7:2:1:1 | Japan T24 | Japan T78 | Dutch | Japan T112 | US T82 | Yamato joined Tokyo T61 | Manhattan done, 0 bombers |
| 2 | 9:6:3:1:1 | Japan T24 | CW | Dutch | Japan T97 | US T52 | sailed T100, failed | reactor, no Manhattan |
| 3 | 13:4:2:0:1 | Japan T24 | Japan T110 | Dutch | Japan T51 | US T62 | Yamato joined T66 | Manhattan done, 0 bombers |
| 4 | 8:7:3:1:1 | Japan T24 | CW | Dutch | Japan T98 | US T47 | sailed T96, failed | Manhattan done, 0 bombers |
| 5 | 7:7:4:1:1 | Japan T24, US T26 | CW | Dutch | CW | US T102 | sailed T93 after 35-turn wait | stuck before Fission |
Findings:
- All 5 exited clean, PythonErr 0.
- Kido Butai: rallied Saigon T23-26 every game, bombarded Singapore and Batavia (2 rounds, 5 turns each) but never landed (1 transport, 1 troop). Then back to TOKYO for Yamato and waited ~30 turns for fast transport Brasil Maru, which stayed in Saigon every game. Midway never taken.
- Yamato: "sails to Tokyo to wait" logged 5-8 times per game, so she kept leaving port.
- Quests: Midway done T35 (US) all 5; Guadalcanal done T49 in 4 (Japan 3, US 1), none in game 5; Myitkyina done T86 Allies all 5 (China picks 1 or 2); Philippines done T95 Japan in 4, none in game 5.
- China Oil gifts: 0 in all 5 games.
- Forts: 44-166 AI fort-target lines per game, mostly empty forts.
- US nuclear: Manhattan Project finished in 3 of 5, but 0 nuclear bombers by T120 in every game.
Decisions after the runs:
- Tigran 11:56Z: "the rally point must be Saigon not Tokyo. Patch that after you figure out what happened"; Yamato sails to Saigon and joins there (his yes). 11:59Z: Yamato keeps at least 3 escorts at all times (ideally cruiser, destroyer, escort carrier). Patch 27b thread cmsg_01HPj9rH6c5RHrz4wC52Jp3nNnf8cxb7GmrFMh8wrZ95tn.
Patch 27b (build-27 at 88de702, Dec 14; build 27 saves load, nothing new saved; map unchanged, map/ not rebuilt):
- Cause found in the logs and code: at T60 "time is up" moved the Kido Butai's port to Tokyo while the loaded Brasil Maru led the whole fleet stack in Saigon (a transport always leads its stack). As a far-away fast transport it waited in port for an escort, so the carriers sat with it ~30 turns; Tokyo showed 0 CV. No landing ever: only Brasil Maru reached Saigon, 1 troop (3360) against 8700-13300 defenders, under the 100% landing rule.
- Build 27 held every Yamato-class battleship AI Japan built, not only Yamato: that is the 5-8 "sails to Tokyo" lines a game and "YAMATO joins" up to 5 times in a turn.
- Fix: Midway phase forms at the Saigon rally (Tokyo only if Saigon is lost); Yamato joins there with her escorts. A fast transport in a stack with task force warships goes with it; a loaded one far away gets a destroyer escort too.
- Yamato (only the ship named IJN Yamato) keeps 3 escorts: destroyer, cruiser, light carrier first (Hosho and Oi by name first), else other DD/CA/CVL, else an older battleship; no fleet carriers or Kido Butai ships. Leaves port only with all 3, sails to Saigon. At sea short of an escort or hit: nearest safe port, recruits within 6 tiles there. Defines WW2_AI_YAMATO_NAME, _ESCORTS (3), _ESCORT_RANGE (6), _ESCORT_SHIPS.
- Expected start roster from Hiroshima: IJN Oi, IJN Hosho, a destroyer from 13 Kuchikukantai (3 tiles away). Log lines "Turn N: Yamato: ..." in WW2_TaskForce.log.
- Not yet run in an autorun.
Patch 27c (build-27 at 7891d6d, Dec 14; saves load; map unchanged):
- Tigran 12:18Z: Kido Butai may pick up transports; Yamato joins as part of the task force; "Tokyo rondeau", Home Waters ships join there, no waiting for transports, the whole task force goes to Saigon.
- Kido Butai forms in Tokyo with Yamato + WW2_AI_KIDO_BUTAI_HOME_SHIPS (Hosho, Kitakami, Oi, 13 and 27 Kuchikukantai) as members; waits up to 3 turns past T23 for them, then sails to Saigon. Stay home: Nagato, Mutsu, Ise, Hyuga, Fuso, Yamashiro, Kinu, Shoho, Zuiho, Taiyo, 32 Kuchikukantai.
- At Saigon (and for Midway) takes up to 3 ordinary transports within 10 tiles (empty, or already in port).
- Yamato bombards Singapore/Batavia with it; leaving to repair at sea, up to 3 escort ships on her tile go with her. 27b escort rule when on her own.
- New log lines: "Home Waters ships join in Tokyo", "Kido Butai waits in Tokyo for ...", "transport joins at Saigon", "YAMATO leaves to repair with ...". Not yet run.
Long game seed 6 to T216 (build 27, folder Autoruns\2026-12-14 0533 unfinished): HUNG on turn 169 (last logged turn 168, stopped 08:59 PC time). Extract: build-27-games/game6-seed6-0533-long-hung.md.
- VC at T168 (Japan:US:CW:China:Dutch) 9:8:3:0:0. US took Guadalcanal T67, Iwo Jima T118, Tarawa T145, Kwajalein T147, Port Moresby T156, Saipan T163; Japan kept Manila (T24), Batavia (T63), Chungking (T84), took Lae T140. PythonErr 0.
- Cause: two loaded AI US transports in San Francisco handed the Tokyo strike back and forth ("strike, strong enough" / "no assault target", ~2,700 times each). Strike check compares strength with Tokyo anywhere; the landing search looks only 12 turns ahead. Code from builds 18-22.
- Fix: patch 27d (build-27d 15dd995 + 667cc7f Pearl Harbor hub). A second fix written in another session (62c73ff) was reverted on build-27 (bdc54d5) and 27d merged (538e718), local only, Dec 14.
Aborted game 1 (folder 2026-12-14 0904 unfinished, seed 1 to T120): game closed about a minute after start, before the save loaded; no game data.
What to check in the runs: WW2_TaskForce.log Kido Butai at Saigon/Singapore/Batavia/Midway and Yamato; WW2 quest lines in PythonDbg.log; WW2_Nuclear.log (any bomber?); WW2_Diplomacy.log China Oil; WW2_Forts.log.
Fix check, Dec 14 12:25-12:36 PC time (27d merged locally, 538e718): 5 runs crashed loading the old save "Gandhi AD-1941-Early December" (Dec 12, made with an older DLL).
- Cause: that save is not readable by the build 27 DLLs. app.log "ERR: FDataStream readstring error", then a null-pointer crash at Civ4BeyondSword.exe+0x1BE2B (all 5 dumps). A by-hand load after a PC restart crashed the same way.
- The good build 27 runs (03:17-05:33) never loaded that save: they were -NewGame runs (no load= line). The 12:30 and 12:35 tests used the build 27 DLL and still crashed, which fits.
- Not a game bug in the mod; rule: autoruns of a new build start with -NewGame (or a start save made by that build). Old saves are not loaded.
- Fix check rerun: seed 6 -NewGame to T175, started after this.
- Fix check rerun, 12:47-14:05 (77 min): seed 6 -NewGame to T175 on 27d: DONE, passed T169, no hang. WW2_Loops.log never written (the 100-decision guard never fired). "strike strong enough" 0 lines, "no assault target" 3 (the hung game had ~2,700 each). Not the same game as the 05:33 one (Guadalcanal US T50 vs T67), so it shows the loop is gone in this game, not that the exact T169 position passes.
- Pearl Harbor hub: shuttles ran all game (74 "sails to PEARL HARBOR", 48 "back to SAN FRANCISCO", 1 each Los Angeles/Anchorage). US stack idle at Pearl 82 turns (up to 61 units, no target).
- VC at T174 Japan 9 : US 5 : CW 5 : China 0 : Dutch 1. Chungking Japan T109, CW T117. China Oil gifts 0. US nuclear bomber: all 6 techs by T170, Sacramento started one T169, none built.
