# Build 34 send-off (26 Dec 2026, for the next cloud thread "Build 34 patches")

Branch `build-34`, made in the cloud from `build-33` at e121f18 (build 33 is frozen). Tigran pulls with TortoiseGit and plays.
Top commit when this note was written: see `git log -1` (this note's own commit, after d70f1b2).
DLL in the build: sha1 26c4d55ec164467f056903eb2a9598ad91092bc2 (built in the cloud, 0 errors, commit b0fa7ac, 27 Dec: ferries and Divine Wind draft).
The build 33 DLL it replaced was f5fb8869268e5e339c2cd1d1b173e5b148025fe1.
**Nothing in build 34 has been tested in the game.** Build 33 has not been played either, so its "Check first in the game"
list in build-33-send-off.md still stands. Older saves will not load (new unit types, and the unit order changed in 8005d16).

Everything the first Build 34 thread left for a next thread is done; nothing from the "Build 34 ideas" Doc is waiting.
The Doc's "Sent to the thread" part lists every item as done.

## How this build is made
- Read CLAUDE.md, the rules at the end of build-33-send-off.md, then this note.
- DLL: `bash tools/setup-wine.sh`, `tar xzf /mnt/project-files/pacific-war-mod/toolchain/civ4sdk.tar.gz -C ~`,
  `bash tools/build-dll.sh CvGameCoreDLL ~/build-out`, copy to Assets/CvGameCoreDLL.dll, commit it on its own, write its sha1 here.
- Map edits: then `python3 tools/map-reference/make_map_reference.py` (it writes LF: turn MAP_REFERENCE.md back to CRLF),
  `python3 tools/kb/make_data.py`, and on branch autorun-db `python3 autorun-db/map/parsemap.py <map> autorun-db/map "<branch> <commit>"`
  (summary.md comes out LF: turn it back to CRLF); copy the changed tables to /mnt/project-files/pacific-war-mod/autorun-db/map/.
- Edit files with Python on bytes, keeping CRLF (never sed -i). One fix per commit, titles end "(Tigranes)".
- Tigran's new requests come from the Claude Doc "Build 34 ideas" (https://claude.ai/artifact/LczAfvkUuUJasAt2KcYSNQ), in
  batches sent by the main chat; when a batch is done, list it there under "Sent to the thread" as done.
- 1939 mod art and the Toucan art are in Tigran's plain project "Pacific War Mod" (chan_014EjJqxjvNZ3wSqQbVY8uk5): read files by
  path with read_original_project_file (e.g. art/toucan/..., "World War II - 1939 Mod/World War II - 1939 Mod/Assets/Art/units/...",
  folders in lower case). To list a folder: a find with a nonsense word, that path, and a cursor.
- At about 200K tokens of context: stop at a clean point, commit, update this note, tell Tigran with 🆕.

## Done in build 34 (one commit each, all pushed; all untested)
Tigran's decisions on build 33's questions (26 Dec): Balikpapan (46,43) right, nothing to change; Noumea and Bora Bora back to
France, already in build 33; Doolittle 75-25 per plane, already so; research after the refusal exactly half in every city:
- 3b002d6 Fanatic Regime: CvCity::updateCommerce halves a city's research after every other bonus (isWW2HalfResearch). Gold stays -75%.
- bd01cbf Munda Garrison gets Medic I. No fighters forced there while the jungle stands.
- 44db07d Midway toward 50-50: a computer US plane with Magic's Surprise strikes or bombs only tiles with an enemy carrier
  (isWW2SurpriseHeldFor, CvUnit.cpp), until turn 40 or until the enemy has no carriers.
- c2dfd6a Run Autorun.cmd closes its window 5 minutes after a run.
French batch ("ok implement all here"):
- 7d2164b Free France at the break (Bright Moon, random T95-105): Espiritu Santo returned too; French Fort on Wallis (108,30) with the
  Wallis Garrison (Garrison '41, City Garrison II, Medic I; Tigran: "keep it garrison I"); reinforcements T105, 114, 117, 118, 122, 124
  (REINFORCEMENTS in WW2Vichy.py, message "French reinforcements have arrived ..."); Richelieu Britain -> France on T114.
- 40fcc14 the first unit a script sends to a jungle Fort gets Medic I.
- 550156a Free France gets every Allied tech at the break and every turn. It does NOT join the Allied team (Tigran: "no joining the team").
- 9125b5c Chinese-Manpower cities taken by 1, 2, 4, 6 or 9 go to KMT after 10 turns, Japanese manpower and culture removed.
- 41873b7 French unique units, appended to CIV4UnitInfos.xml (no unit renumbered), mapped in France's <Units>: UNIT_FOREIGN_LEGION
  (Infantry '45 class, str 26, free Medic I; art Art/Units/France/ForeignLegion, 1939 mod, with beretta.dds copied in),
  UNIT_PANHARD_178 (Light Tank class, str 22, 3 moves; Art/Units/France/Panhard178: dailidgleb's Panhard 178B, made by tools/art/panhard178.py on the 1939 mod's sdkfz222 skeleton),
  UNIT_TOUCAN (Bomber II class, air str 11, range 20; Art/Units/France/Toucan, mechaerik's Ju 52, fScale 0.39). Pedia texts.
- 3712628 the reinforcements bring these units, no stand-ins. T105, T118, T124 stay plain Infantry '45, as in Tigran's table.
- b91c708 Barracks removed from 17 cities: IWO JIMA, Paramushiro, Kushiro, Attu, Kiska, Bethel, Guam, GUADALCANAL, Tarawa, Sibu,
  Merauke, Ternate, Kirensk, Magadan, Darvi, Noyon, Phuket.
- 7816096 (DLL) the city bar keeps one radiation sign per bomb after the fallout is cleared (CvPlot::getWW2NukeStrikes).
Mine fixes from the 25 Dec game ("Add both as fixes"):
- 83b1ea5 (DLL) AI fleets on a known enemy minefield split off their destroyers to sweep and sail to a free tile next to it;
  a destroyer in a fleet of 3+ without cargo leaves it to sweep a minefield in own waters within 4 tiles
  (AI_ww2LeaveOrSweepMinefield, AI_ww2DetachSweeper; "leave"/"detach" lines in WW2_Mines.log, counted by summarize_logs.py).
- fa04dc6 (DLL) Aerial Mining is the 4th goal of the AI US research beeline (was researched T180, first drops T182).
Evening patches (Tigran's message of 26 Dec 17:04 UTC):
- 66cd086 French and Thai Great Leaders' Encourage Emigration button shows the unit's own button (was the stock Great Prophet);
  the mission button in CIV4MissionInfos is GreatLeader.dds. Tibet is barbarian and has no Great Leaders.
- 8c396b7 (DLL) French/Thai Great Leaders take only the city owner's own nation's manpower; for every Great Leader the button
  shows grayed while no city qualifies.
- 2914ee5 New Caledonia's hill (91,22): no jungle, Iron, Mine, Road.
- f2017af Oil on the Bora Bora city tile after the break if France or an Ally holds it (Tigran's override of the no-resource-
  under-cities rule); Bright Moon text opens "In Hanoi the French flag still flies, but for how long?", no Saigon.
- (after this note's first version) Great Leader model: the Marxist Political Theorist from the RFC Dawn of Civilization
  Cross Overhaul mod for every nation but India (Art/Units/Marxist_Leader, branch fedora-art merged; art entry
  ART_DEF_UNIT_PROPHET; spy_128.dds copied in from the 1939 mod; credits in Readme.txt and the Pedia).
- Build 34 patches thread: fedora Great Leader (a319502 art, then the switch commit after it; Tigran: "Switch to the fedora").
  Art/Units/Great_Leader_Fedora: the Marxist NIF with only the 38 hat vertices (353-390) moved into a fedora (skin, UVs,
  animations untouched) and Diplomat_256.dds with only the hat (charcoal felt, black band), moustache (salt-and-pepper) and
  glasses (dark frames) blocks re-encoded. ART_DEF_UNIT_PROPHET points there; Art/Units/Marxist_Leader is the fallback
  (switch the two paths back). Previews: /mnt/project-files/pacific-war-mod/art/great-leader-fedora/.
- Build 34 patches, Tigran's screenshot of 26 Dec: 486692c Foreign Legion faces were pink (buddhist_missionary_128.dds and
  Environment_Light-1.dds missing from its folder; copied from British Infantry, same head mesh, and from Gloster). The
  fixed-function marines.nif still names the stock \\modernscientist_128.dds (only matters with shaders off).
  e56ea36 Great Leader's hair salt-and-pepper (texture only; the button's hair was already grey).
  8005d16 unit order: new units moved to their logical places, UNIT_MACARTHUR last, UNIT_WORKER first (working rule now in
  CLAUDE.md). Saves from before 8005d16 do not load, including autorun -Save runs.
- Build 34 patches: French Medium and Heavy Tank (Tigran's override): UNIT_CHAR_B1 (34 str, 1 move) and UNIT_ARL_44 (42, 1 move),
  1939 mod Char B1 bis model for the first, fScale 0.480; our own ARL 44 model for the second (tools/art/arl44.py, 6 mesh pieces), fScale 0.46, the generic Tiger's KFM. It replaced the Char 2C (Tigran, 26 Dec), which was the Char B1 bis model repainted.
  Preview: /mnt/project-files/art/french-heavy-tank/arl44-preview.png. Check in game: art, size, animations.
  Seen in the game by Tigran on 26 Dec ("things look ok"); then a slit of ground behind the ARL 44's front track was closed and both flags were made exact copies of the Panhard's (not seen in the game yet). A cottage's roof can still poke through a tank's deck, as with any big unit.
  Their rectangular flag is now the Panhard's round one, on both turret sides and not on the nose (Tigran, 26 Dec; textures doubled to 512 by tools/art/french_roundels.py).
autorun-db: 000cf21 and 657ca2e (map tables after the Barracks and New Caledonia edits). No build 34 game exists yet.

## Victory movie (done: build-34 d0a56fb, .bik made with /Bink1Old; not yet seen in the game)
- By winner (DLL, 7ffb277/9261bd4): Allied win = Pacific War+ movie; Japanese win = vanilla ART_DEF_MOVIE_VICTORY_CONQUEST,
  also shown to a human Siam or vassal Vichy France. Only 3 victories happen: Conquest, Domination (surrender), Time.
- tools/movie/PacificWarPlus_Victory.mp4 (aaf60a0): kiwitt's Road to War intro with "Pacific War+" and the Hirohito quote,
  43.6 s, caption "surrender broadcast", Hirohito's own voice reading the passage (Bcxfu75k's noise-removed Commons
  file, CC BY-SA 4.0, credits in tools/movie/README.md). Civ4 needs Bink 1; www.radgametools.com is blocked from the cloud, so RAD Video Tools must run on the PC.
- Branch victory-movie (draft PR #86 into build-34): all seven victory types point at ART_DEF_MOVIE_VICTORY_PACIFIC_WAR_PLUS.
  Merge only with the .bik and the copied stock CIV4ArtDefines_Movie.xml plus the new entry (tools/movie/README.md).
- Quote text: Tigran's words, with "to do damage" (his message read "to damage"; the rescript has "to do").

## America Sues for Peace (done by the thread "America Sues for Peace", 26 Dec 2026; all untested)
Tigran's override of 26 Dec 22:23Z ("craft the entire surrender (domination victory for Japan) event ... Bring him back to life
if all other createria met. COme up with some cheaky text" and "also find a suitable hypothetical image").
- de392a5 Assets/Python/WW2Peace.py (mirror of WW2Surrender.py, reuses its getTag/setTag/makePeaceAll/tellAll/keepCoupAnarchy),
  EVENTTRIGGER_AMERICA_SUES_FOR_PEACE + EVENT_AMERICA_PEACE_1/_2 (inserted after the Japanese twins), callbacks in
  CvRandomEventInterface.PY (canTriggerAmericaPeace, canDoAmericaPeace, applyAmericaPeace, applyAmericaCoup, help texts),
  hooks in CvWWIIEventManager (begin/end player turn, golden age, city acquired, americarefuses=1, flag reset on start/load).
  Conditions: T<=70 (Early December 1943; Tigran's pick, was 60); Japan's side holds all victory cities but Sydney, Pearl Harbor
  and San Francisco (Tigran: "mirror 6 allowed cities condition with only 3 allowed");
  America <= 5 carriers and battleships (WW2Surrender's SURRENDER_SHIP_CLASSES/NOT_SHIPS/MAX_SHIPS, Tigran's "mirror" ask);
  America's team has no Atomic Bomb Design and no Manhattan Project, and the USA and Britain built no bomb (Tigran: "no American nukes"); nobody won;
  no earlier refusal. Console: import WW2Peace as P; P.why().
  Accept: peace for Japan's team and its vassals with everybody, setWinner(Japan's team, VICTORY_DOMINATION). Tag <WW2_US_SUED_FOR_PEACE=t>.
  Refuse: MacArthur to the US capital (San Francisco on this map), or a new UNIT_MACARTHUR there if dead, with <WW2_MAC_LOST=>
  removed so the DLL treats him as alive again; 12 turns anarchy (<WW2_US_COUP_LEFT=>); <WW2_CAESAR_REGIME>; hidden buildings
  BUILDING_CAESAR_REGIME (gold -50, research -25, art define ART_DEF_BUILDING_CAESAR_REGIME with MacArthur's button) in every
  US city and BUILDING_MARTIAL_LAW (-3 happy, +25% military production) on San Francisco's landmass. Two buildings inserted
  after Homeland Mobilization: saves from before de392a5 do not load.
- 97bc406 autorun -AmericaRefuses; summarize_logs names a Domination winner and lists coups. Run Autorun.cmd unchanged.
- 9ebd13d Art/Events/AmericanCaesar.dds: MacArthur at the microphones, Soldier Field, 25 Apr 1951 (USIA, NARA 306-PS-51(6988),
  public domain). Previews: /mnt/project-files/pacific-war-mod/art/america-sues-for-peace/.
- Pedia (Events, Any time page; Victory concept), feature list, Readme credit, knowledge base. autorun-db 2a8916e (make_results labels).
- Not done (say if wanted): the computer Japan is not taught to aim for Chungking and Calcutta by T60 (a DLL AI change);
  in the autorun database Japan's side peaked at 14 of 20 victory cities (T39 and T80), so the offer is mostly for a human Japan.
- Deadline T70 (Tigran: "Turn 70", 26 Dec): two years of war; he once won all 20 as a human Japan in 1943 against the old AI.
- Small known limits: if the DLL already scanned for MacArthur this turn, his new unit counts for his bonuses from the next turn;
  his second death shows the message but maybe not the death event's popup (the trigger may count as fired).

## Patch batch of 27 Dec 2026 (Tigran's message 00:54Z, override 00:57Z): what the thread "America Sues for Peace" did and left
Done and pushed (all untested): aa8319d scoreboard recount (updateScore(True) in ww2CheckConquest and onLoadGame);
d9a2178 KMT handover after the conqueror's would-be resistance (ww2WouldBeResistanceTurns, shared with the Soviet handover);
fa043a7 Radar Station at Bora Bora (133,26) (autorun-db map tables not rerun: the radar is not in them; rerun after item 1's map edit);
dbc3d0a WW2_AI_USA_TARGET_CITIES + Guam 71,55, Leyte 53,53, Hollandia 67,40 (Ulithi 70,49 and Palau/Peleliu 62,50 were already there);
c62482d Magic sends one spare continental-US Flak to Midway (ww2MagicFlakToMidway in CvRandomEventInterface.PY).
Then done by the thread "Build 34 ferries and draft" (27 Dec, all pushed, all untested):
- 5559d41 Map: two Commonwealth UNIT_TRANSPORTs in PORT MORESBY (74,33) (Commonwealth 6 -> 8). autorun-db ecb4326 (map tables).
- b3d07dd AI ferries (CvWW2TaskForce.cpp, AI_ww2FerryMove / AI_ww2IsFerryShip / AI_ww2UpdateFerries; mark = unit script data
  <WW2_FERRY>, no save change). Commonwealth: 2 Transports (WW2_AI_CW_FERRY_SHIPS; a sunk one replaced next turn by the free
  Transport nearest Port Moresby) load troops and guns in Australian ports on Horn Island's landmass within 12 tiles of Port
  Moresby (WW2_AI_CW_FERRY_RANGE: Horn Island, Townsville, Burketown), carry them to AI_ww2FrontBase(1), else Port Moresby / next
  own New Guinea city. They sail only while the New Guinea campaign is on and its army < 2 x WW2_AI_GUINEA_ARMY, or a task force
  waits for troops in New Guinea; otherwise they wait in port. US: while it holds SAIPAN (WW2_AI_US_FERRY_TO), 1 Liberty ship
  (WW2_AI_US_FERRY_SHIPS; highest free id, never a first-target one) Pearl Harbor -> Saipan; Saipan lost: back to the pool.
  Excluded from task forces, strikes, beachhead, shuttles (AI_ww2USIsShuttle) and the stuck-transport rule.
  Log "ferry ..." in WW2_Transports.log; summarize_logs.py prints a "Ferries (build 34)" line.
- 6172840 Divine Wind draft: CvPlayer::getMaxConscript + getWW2DivineWindDraftBonus (WW2_DRAFT_DIVINE_WIND_BONUS 1) for the
  Japanese civ with TECH_DIVINE_WIND, only with a draft civic (Drafted Army 4 -> 5, 7 with Total Mobilization). Tech help text.
- b0fa7ac DLL rebuilt in the cloud (0 errors, 0 warnings), sha1 26c4d55ec164467f056903eb2a9598ad91092bc2.
What the 26 Dec game says about them (autorun-db build-34): Japan held no New Guinea city after Hollandia fell on T96, and the
Horn Island pile (12 units T120 to 51 T163) came after that, so the Commonwealth ferry would have waited then; it works while
Japan holds Port Moresby, Lae, Wewak or Hollandia (T22-96 in that game). A Transport carries 1 unit, a Liberty ship 2: the
Saipan ferry adds 2 units a round trip (the 3 forward shuttles already ran Pearl - Saipan with 2 each), and Saipan itself was
over its crowd capacity late (15/10 on T163). DONE later (0e59835): Rabaul (78,38, Japanese to the end) is the next
New Guinea campaign target, so the ferry and the army have somewhere to go after New Guinea is clear.
Rules as before: warn of anything taxing or loop-prone, one fix per commit, push, "Close Civ4 and pull build-34", links in reports.
- 27 Dec 03:30Z: range bombard button grayed out when no target in range could take anything (CvUnit::isWW2RangedBombardOfUse at
  the end of canBombardAtRanged; hasWW2RangedBombardTarget; CvGame::canHandleAction grays INTERFACEMODE_BOMBARD when !bTestVisible).
  AI skips the same tiles. DLL sha1 f2c32a03b794c32efaf07ff78fada20db2a0544f. Check in game: button gray next to a city at its Fortifications floor with
  only units at 75%; normal next to a fresh target; B key does nothing while gray.
- This thread ("Ferries and Divine Wind draft", cmsg_01HPj9rH6c5RHrz4wC52Jp3n6cmP2T1m6ww1Z7ryTNC8VD) is near 200K tokens: next patches go to a new thread.
Later on 27 Dec, same thread:
- 17b3eea mines: every non-merchant ship 20% luck per hit (WW2_MINE_LUCK); unlucky destroyers -10 flat, other ships -10 per mine
  on the tile (WW2_MINE_DAMAGE 10, was 15 flat); 710dc68 paths: WW2_MINE_PATH_COST 4 per mine, max 20; DLL 470cd50 sha1 6629c847...
- 26b2f98 Forbidden Palace (1) and Imperial Palace (2) give Great Leader points instead of Great Spy points (XML).
- 76d74e0 Bora Bora radar is on the map from turn 1 (fa043a7); feature line names Operation Bobcat.
- 26df214 console P.ww2TestCaveFire(x=68, y=67): Tunnel Complex + Fukkaku + US Liberty ship with 2 Marines '45 next to the city.
- Then his answers ("Yes to Rabaul and make 20% withdrawal chance to Zippos and all 45 marines"):
  0e59835 Rabaul = WW2_AI_GUINEA_CITY_5 (island, no CW city: base NULL, FrontTroops counts around Port Moresby, TF front score
  only while it is the target, 2 NULL guards in the campaign move); next commit: 20% withdrawal for Zippo + Marine '45 class,
  also from ships (isWW2WithdrawsFromShip). DLL sha1 cfa7026a5a9913ef9d00249bafa50310bc6ce15a.

## Check first in the game
0. America Sues for Peace: in Worldbuilder give Japan's side the 17 victory cities other than Sydney, Pearl Harbor and San Francisco before T70 and leave America 5 or fewer carriers and battleships, then end turn as America (or P.why()); try both choices (the coup: anarchy, MacArthur in San Francisco, the two hidden buildings).
0b. Ferries: WW2_Transports.log "joins ferry duty" for the two Port Moresby Transports on the first turn; "ferry sails to" lines while New Guinea is contested; a US Liberty ship joins once Saipan is American. Divine Wind: Japan's draft count 5 (civics screen / city draft button).
1. A new game loads (new unit types, new DLL). Then the build 33 list in build-33-send-off.md.
2. Bright Moon (Worldbuilder or wait to ~T100): event text, Oil on Bora Bora, Wallis Fort, Espiritu Santo French, Allied techs.
3. French units' art: Legion textures, Panhard size, Toucan size next to the B-24 and its three propellers.
4. A French or Thai Great Leader: its button picture, and the button grayed with no enemy city of a nation with manpower.
5. The Great Leader model (fedora version) in the field: textures not pink, animations play, hat sits right on the head.
6. A nuked city after workers clear the fallout: the signs stay.
7. Mines: WW2_Mines.log shows "leave"/"detach" lines and earlier Allied air mining (Aerial Mining research after Strategic Bombing).

## Still open
- Risk: a computer fleet whose orders end on a mined tile may sail back in (paths only avoid passing through minefields).

## Open bugs
- From build 32: America's Guadalcanal fleet staying in port has a fix nobody has seen work.
- Crash dump of 23 Dec on the PC (0xc0000005 at 0x79365e, in the game's exe). Not investigated.
