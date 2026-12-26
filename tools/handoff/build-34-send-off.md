# Build 34 send-off (26 Dec 2026, for the next cloud thread "Build 34 patches")

Branch `build-34`, made in the cloud from `build-33` at e121f18 (build 33 is frozen). Tigran pulls with TortoiseGit and plays.
Top commit when this note was written: see `git log -1` (this note's own commit, after d70f1b2).
DLL in the build: sha1 d955b15aa9f93eb753d5005b905be5820411030e (built in the cloud, 0 errors, commit 3c048d9).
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
- Build 34 patches: French Medium and Heavy Tank (Tigran's override): UNIT_CHAR_B1 (34 str, 1 move) and UNIT_CHAR_2C (42, 1 move),
  1939 mod Char B1 bis model for both (the 1939 mod's Char 2C is that model with the 2C paint), fScale 0.480 and 0.489.
  Preview: /mnt/project-files/pacific-war-mod/art/french-tanks/french-tanks-preview.png. Check in game: art, size, animations.
  Their rectangular flag is now the Panhard's round one, in its uneven shape, and the Char 2C's white deck square is gone (Tigran, 26 Dec; textures doubled to 512 by tools/art/french_roundels.py).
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

## America Sues for Peace (OPEN, next thread; Tigran's override, 26 Dec 2026 22:23Z)
His words: "ovrride. Build 34 was all about finalizing victories, so that I can play pre release build 35 and fix things I
notice along the way. without hypothetical America sues for peace this will be incomplete. so craft the entire surrender
(domination victory for Japan) event, mirroring events as much as possible. Like president tried to sue for peace but
MaCArthur overthrow him starting anarchy. Bring him back to life if all other createria met. COme up with some cheaky text"
and "also find a suitable hypothetical image".
Build it as the mirror of the Japanese Surrender (Assets/Python/WW2Surrender.py: surrenderChecks/why/applyRefusal/
keepCoupAnarchy/logSurrender/onBeginPlayerTurn/endWar; EVENT(TRIGGER)_JAPANESE_SURRENDER_1/_2 in Assets/XML/Events;
texts in Civ4GameText_WW2_Events.xml and Civ4GameText_WW2_EventsPedia.xml; autorun switch -JapanRefuses in
tools/autorun/Start-Autorun.ps1 line ~282 -> request 'japanrefuses=1').
Suggested design (from the main chat's sketch; tell Tigran where the code makes you change it):
- Offered to America (player 1) at the start of its turn, once a game, while all hold: turn <= 60 (July 1943; Jan 1942 =
  T24, Jan 1943 = T48, Jan 1944 = T72); Chungking (34,72), Calcutta (17,63), Batavia (35,36), Singapore (34,43) and Manila
  (49,55) held by Japan's side (WW2Vichy.japaneseSide(): Japan, Siam, vassal Vichy, same as the surrender rule); the USA
  has few carriers left (mirror SURRENDER_MAX_SHIPS: e.g. 2 or fewer carriers, Naval Air Stations excluded; say the number).
  Nobody has won yet. Console helper like S.why() (e.g. S.whyUS()).
- Accept: the President sues for peace: peace everywhere as endWar does, Japan wins by Domination (setWinner(0, 3));
  the DLL already plays the vanilla conquest movie for a Japanese win (CvVictoryInfo::getMovie, CvGame::isWW2JapaneseWinner).
  Check what endWar/beforeVictoryTest/setWinner do on an Allied win (MacArthur to Tokyo, Japan vassal) and skip those.
- Refuse: mirror the Kyujo coup: the President tries to sue for peace but General MacArthur (unit "American Caesar",
  UNIT_MACARTHUR, see /channel_private/build30.md MacArthur notes) overthrows him: 12 turns of US anarchy (COUP_ANARCHY_TURNS),
  then a "Caesar regime" mirroring the fanatic regime (fair penalties, your call, say what). If MacArthur is dead, bring
  him back (new unit at the US capital) for the coup. Offer never returns. AI odds of accepting mirror the surrender event.
- Autorun switch mirroring -JapanRefuses (e.g. -AmericaRefuses), the same logging, the game-over summary line.
- Cheeky event texts in the mod's style (e.g. MacArthur "returns" to Washington this time); Pedia entry; features list;
  Readme credit for any image.
- Event art: a suitable hypothetical image (Tigran: "find a suitable hypothetical image"), e.g. a public-domain US Army
  photo of MacArthur reframed or composited with the Capitol; say what it shows and where it came from. Matching button.
- Rules: warn if taxing or could loop; push to build-34; close-Civ4 reminder; run tools/kb/make_data.py after data changes.

## Check first in the game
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
