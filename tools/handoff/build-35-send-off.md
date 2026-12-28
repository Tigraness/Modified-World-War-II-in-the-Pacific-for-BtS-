# Build 35 send-off (27 Dec 2026, running note of the thread "Build 35 playtesting build")

Branch `build-35`, made in the cloud from `build-34` at 6c46150 (build 34 is complete and frozen). Tigran pulls with TortoiseGit and plays.
Build 35 is the playtesting build: balance and obvious gaffes (Tigran, 27 Dec 2026). Bugs first. New features need his "override".
How the build is made, the rules and the "Check first in the game" list: tools/handoff/build-34-send-off.md, then CLAUDE.md.
DLL in the build: sha1 0befcbf6795dc6b03160b4425fc71313567cf52a (cloud, 28 Dec, 0 errors, synthetic oil rule). Notes below that say "source only" or
  "NOT compiled" for the bombing, the Midway fleet and the Buffalos are out of date: all are in it. Not played.

## Done in build 35 (one commit each, all pushed; all untested)
Batch 1 (Tigran's message 27 Dec 03:56Z, with his T23 autosave from a game where he played America):
- 8fa96aa (DLL) Victory movie: every human sees the movie of a Japanese win. Cause: in his save America was the human seat
  (slot status taken) and Japan the computer; he accepted America Sues for Peace, Japan won, and showEndGameSequence gave the
  movie only to the winner's side (Japan, Siam, a vassal Vichy France), so he got the win text and no movie. The Allied side
  Then (Tigran 04:07Z: "Yes they should hear from their emperor!", "add it after seeing Japan won", "human player should get
  movie regardless"): every human sees the winner's movie, losers too; the losing side gets TXT_KEY_MISC_DEFEAT right after
  the win text; India counts on the Allied side (showEndGameSequence, bWW2WinningSide). DLL 461635f.
- 56e8f57 America Sues for Peace text opens "Less than two years after Pearl Harbor, things look grim for the Allies in Asia and
  the Pacific." in place of "1943." (the offer can come any time up to T70).

Batch 2 (Tigran's go, 27 Dec 09:19Z; items from the Pearl Harbor plan task cmsg_01HPj9rH6c5RHrz4wC52Jp3n4xFarBFj3tGkSB9ybiJBLq):
- da0522b (DLL, bug) AI midgets: ww2MidgetShipValue in CvUnitAI.cpp; a ship with cost <= 0 (every Battleship I class) counts
  40 x strength, so Pearl Harbor's battleships (2081) beat the cruisers at 126,62 (1001). Both midget target loops use it.
- 91cbcfa Map: Chester, Northampton, Salt Lake City moved 126,62 -> 120,20 (Task Force 8 with Enterprise). Minneapolis stays.
- 8c1b7bb (DLL) getWW2PortTargetWeight: a ship with 0 moves (only UNIT_CARRIER, the Naval Air Station) counts strength
  WW2_PORT_TARGET_NAS_STRENGTH (30, GlobalDefinesAlt) = a destroyer's 900. Checked: CvUnit::kill kills every unit aboard
  a ship that dies, in port too, before any delay.
- How map planes board a station: CvUnit::setXY -> shouldLoadOnMove: an air unit in a friendly city loads onto a ship
  with room only when the city's air space is full (Pearl: 2 + Airport 3 = 5). Planes are placed in file order, so on
  Pearl's tile the 6 land planes (B-17, Patrol Wings 1 and 2, P-40, P-36 15th Pursuit Group, P-36 18th Interceptor Squadron)
  now come first and fill the city; the 6 carrier planes after them board: 232nd and 231st Marine SBDs and the 211th
  Wildcat (Pearl Harbor NAS), then Fighting Squadron 6, Scouting Squadron 6, 221st Marine Fighting Squadron (Barbers Point).
- 5666c7f Map, Pearl Harbor planes: 14th Pursuit Wing and 15th Fighter Group removed; Patrol Wing 4 to Anchorage
  (133,116); 18th Interceptor Squadron from Anchorage. Fighting Squadron 6 WAS aboard Enterprise on the map (the planning
  thread thought not): moved, not copied. VMF-221 moved from San Diego (164,74), not copied (Midway keeps its detachment).
  Enterprise keeps Torpedo 6 and Bombing 6. Pearl: 6 planes in the city (one over its 5 slots, Tigran's OK).
- e40c739 Map: Ivory at 26,65 (jungle, no camp; MAP_REFERENCE lists it under Myitkyina).
- 6db5654 Pedia: Tora! Tora! Tora! now says only the Kido Butai's 21 planes (7 Kates, 8 Vals, 6 Zeros) start with Surprise.
- 41285c1 (DLL, bug) CvUnit::airMaxCombatStr added getExtraCombatPercent twice: Combat promotions doubled for every plane
  (strikes, port raids, interceptions). Tigran said fix only if it is not just Surprise: it is general, so fixed.
  NOT changed (Tigran: leave the promotions alone): air strikes also count the attacker's domain and unit-combat modifiers
  on both sides (airMaxCombatStr adds them, the defender's maxCombatStr subtracts them), so Surprise's +100% vs ships works
  twice. This is the game's own air rule and hits every plane with such modifiers (Catalina +50% vs ships, Dauntless vs
  carriers too); ask Tigran before touching it, it moves every air strike number.
- The Pearl Harbor estimates of the planning task (1.73 battleships sunk) were made with Combat counted twice: real results
  will be a little lower for promoted planes.

After batch 2 (Tigran's pick "Every 3 turns", 27 Dec 09:41Z):
- CvPlayerAI::AI_doDiplo, bWW2StrictMaster: AI Japan Annoyed or worse with a vassal skips the surplus-resource and tech
  gifts to it; the vassal resource request (BUTTONPOPUP_VASSAL_GRANT_TRIBUTE for a human, a direct deal for an AI) then
  sets CONTACT_DEMAND_TRIBUTE to 3 and waits for it to reach 0. Whether Japan starts Annoyed with Siam or Vichy France
  was not checked: the change only acts once it is. Then (his yes, 09:54Z): WW2Vichy.annoyJapanWithVassals, called from
  onGameStart, sets Japan's attitude toward 8 and 9 to -6 through AI_changeAttitudeExtra (bounded steps). PythonDbg.log line
  "Japan's attitude toward player N set at the start". Peace and shared-war bonuses may lift her to Cautious later.

Hover help (Tigran 27 Dec 10:05Z, screenshot of a P-36 over damaged midget subs): CvUnit::getWW2StrikeBlockReasons +
  CvGameTextMgr::getWW2StrikeBlockHelp, case INTERFACEMODE_AIRSTRIKE / INTERFACEMODE_BOMBARD in the mouse-over help.
  The air combat limit part of this help was dropped by the next change.

No air combat limit (Tigran 27 Dec 10:15Z: "any plane now allowed to bombard/strafe any unit to death, ships included,
  just no one shots for any fighter plane and respect the floor rules in forts cities"): airStrike, Port Airbomb and
  DCM air active defense damage up to maxHitPoints; isWW2BombardKillable is true for an air attacker wherever the plot is
  open to planes (not a Fort or acts-as-city improvement, not a city with a Bunker), at any health; ground fire keeps the
  build 29 rule (broken under 40%). Floors stay: Fukkaku 75% health, troops not open to the fire stop at 25% health.
  getBestDefender (air) now only skips units at a floor. AI air strike value uses getWW2AirStrikeNewDamage (+50 on a kill);
  task force strike check no longer looks at the limit; AI_ww2CapitalShipStrike no longer needs the limit. Define
  WW2_SHIP_SINK_MIN_AIR_LIMIT removed (unused). Hover help: SHIP_LIMIT/LAND_LIMIT gone, new AIR_FLOOR (Fort/Bunker city).
  Fighters still never roll the one-shot (sea or port).

Mines and the Hilfskreuzer (Tigran 27 Dec 16:42Z): layWW2Mines costs WW2_MINE_LAY_HEALTH_COST (10) percent of full
  health after a mission that is not intercepted; canWW2LayMines needs more health than that. WW2_Mines.log "cost" lines,
  summarize_logs.py counts "health lost laying mines". Hilfskreuzer: March gone from its free promotions;
  isWW2HealsAtSea/isWW2ShipBarredFromHealing in healRate, promotion half-heal and the Fortify Until Healed check (the
  landing penalty keeps isWW2ShipAwayFromPort). Raider AI heals at sea when AI_getPlotDanger(range 2) is 0.

Game 1 (27 Dec autorun, build-35 2918310): surrender T125, Kuala Lumpur held all game. Fixes (Tigran 17:33Z):
  dd041c8 8th Australian Division to Singapore at the start (AI Japan, Python, ww2JapanOpening). e0f673d AI strike plan:
  CvPlayerAI::AI_ww2StrikePlanTarget / AI_ww2StrikePlanHolds (CvWW2TaskForce.cpp end), CvUnitAI::AI_ww2StrikePlanMove
  (hook in AI_update before AI_ww2StilwellMove); defines WW2_AI_STRIKE_PLAN_*; Logs/WW2_StrikePlan.log; not saved.

Opening raids (Tigran 17:50Z; Force Z pick 18:12Z "1, Bettys and Sallys"): d7e0149. Python ww2JapanOpening no longer
  damages Pearl/Force Z or moves the Kido Butai; tags <WW2_OPENING_DONE>. DLL CvPlayerAI::AI_ww2OpeningStrikes (end of
  CvWW2TaskForce.cpp), hook CvUnitAI::AI_ww2OpeningStrikeMove after AI_ww2SovietSleep. Model: tools in task notes
  (strike-model.py): Pearl 1.5 BB sunk, Force Z 56% at least one. Check WW2_JapanOpening.log and WW2_AirRaids.log T22.

Play as any nation (Tigran 18:24Z): Run Autorun.cmd choice 2 -> Open-Save.ps1 -NewGame -Player N (seat=, seed=);
  onGameStart calls CyGame.setWW2HumanSeat (CvGame.cpp, before ww2BeginDiplomacy). India refused in the menu. Crashed twice in onGameStart: real cause getDefineSTRING("STANDARD_HANDICAP") = NULL (it is an INT define) -> getInfoTypeForString(NULL); fixed with getDefineINT. Seat data only at start, setActivePlayer(seat, False) on first onGameUpdate. Launcher console hidden + minimized game restored. Untested.

Force Z at sea (Tigran 19:21Z): map moves Force Z to 35,44, Genzan -> UNIT_KATE; AI raid = Air Strike on the strongest
  fleet tile within 2 of Singapore. Model 39%/6% (one-shot 10% at sea). Offered: WW2_ONE_SHOT_SURPRISE_CHANCE 10->20 = 64%/21%.

Ulithi + tier (Tigran 19:36Z "Find why, add a tier"): AI_ww2TaskForceLand used canMoveInto(target,true) on empty cities
  (never true) -> plain move now. getWW2TargetTier; WW2_AI_LISTED_TARGET_PERCENT 60. Surprise one-shot 20%, Pedia help added.
  Also open: America's transport planner left 2 troops + 7 artillery at Guadalcanal for Ulithi T41-T116 with 0 loaded transports.

Hand-off 27 Dec 19:55Z (thread past ~200K tokens): nothing waits on a decision. Waiting on Tigran to pull and test:
  opening raids (Force Z at sea 35,44, Genzan Kate), choice-2 play-as-any-nation (crash fixed: STANDARD_HANDICAP read
  with getDefineINT), Surprise 20%, Ulithi landing fix, second target tier. Model: /mnt/project-files/.task-notes/
  cmsg_01HPj9rH6c5RHrz4wC52Jp3nJWvsyDt7g33TX4GeZX9aQS/strike-model.py (add Bunker -50% for ships in Singapore).

Thread "Build 35 patches" (cmsg_01HPj9rH6c5RHrz4wC52Jp3n8W5ogHeAyarzGt9XyoSCWd), 27 Dec 20:10Z:
- d6cc3be + c529f76 (DLL sha1 4d85a2958c68498637fefa212f28e6389be0faf0): unit type tags in messages, "HMS Prince of Wales (BB2)".
  CvUnit::getWW2LogName (name + tag), define WW2_UNIT_LOG_TAGS (UNITCLASS_X=TAG;UNIT_Y=TAG), used in every unit message
  getText in CvUnit, mines, plague, disband; CyUnit.getWW2LogName (Yamamoto message). getNameKey unchanged (name compares).
  Pedia CONCEPT_WW2_UNIT_TAGS. Untested.

Bombing of city defenses, and Force Z back in port (Tigran 27 Dec 21:05Z; source only, DLL NOT rebuilt, build it on his PC
when he asks):
- Force Z is back in SINGAPORE (34,43) on the map; the opening raid flies Port Airbomb on it. This part already works
  with the DLL in the build. Genzan stays a Kate, the 20% Surprise one-shot at sea stays.
- AI bombers gave MISSION_AIRBOMB, which under DCM only rolls for population on a city (251 raids, no defense lowered).
  Now MISSION_AIRBOMB1 (Airbomb Defenses) in AI_airBombDefenses, AI_ww2StrikePlanMove and the task force planes, through
  CvUnit::getWW2DefenseRaidCut (0 = the raid would not take a point off). At the Fortifications floor the strike plan's
  planes go on to air strikes and its troops stop waiting (isBombardable instead of defense > 0). NEEDS A DLL BUILD.
- After the DLL build, check WW2_StrikePlan.log: the "(NN% before)" figure must fall from raid to raid, then "flies an air
  strike" lines. WW2_JapanOpening.log T22: "Force Z strike: N Port Airbomb raids on 34,43".

First US task force protects MIDWAY (Tigran 27 Dec 21:05Z; source only, DLL NOT rebuilt, NOT compiled: build it on his PC
when he asks, together with the bombing fix):
- WW2TF_FLAG_GUARD (128, saved) in CvWW2TaskForce.cpp: AI_ww2AddMidwayGuard, ww2DoMidwayGuard (state, once a turn),
  ww2GuardShipMove (orders at sea), ww2GuardStrike (planes), ww2GuardKeeps (troops and fighters stay on Midway). Its target
  is America's own city, its state at sea is "sailing", iBombardPlot is the tile where it waits. Once a game: met-strength
  key -101 holds the turn it sailed. A save where America already has a task force does not get one.
- Defines WW2_AI_US_GUARD_*: sail turn 31 (0 = off), until 40, 2 transports, range 10, 4 attacks a turn, odds 45.
- Causes found in the five 27 Dec games: the first force formed at Wake for KWAJALEIN in games 1-4 and lost both transports
  by turn 24; in game 5 it lay full in PEARL HARBOR (3 troops)
  because a surrender city (GUADALCANAL since build 34) needs WW2_AI_TF_SURRENDER_TROOPS (6), more than its 2 transports carry,
  until 20 turns have passed. OPEN: the normal GUADALCANAL force after MIDWAY can still wait like that.
- Also fixed: a task force took the Doolittle carrier (ww2IsDoolittleShip), so the raid never flew in games 1-4.
- After the DLL build, check WW2_TaskForce.log, America TF1: "new task force to protect MIDWAY" (T22-23), "SAILS to protect
  MIDWAY" (T31 at the latest), "transports leave the fleet", "reached MIDWAY: N troops ashore", "at the enemy fleet at
  x,y". WW2_Doolittle.log must exist. MIDWAY's odds: Japan took it in 4 of 5 games before; if it now falls too
  rarely, first set WW2_AI_US_GUARD_TRANSPORTS to 1 or raise WW2_AI_US_GUARD_SAIL_TURN.

Midway fleet, round 2 (Tigran 28 Dec 00:12Z: "Yes, the Midway fleet"; source only, three commits, NOT compiled, NOT played,
newer than the DLL below):
- The "jump" of 20 to 36 tiles in games 1-4 of batch 2 was no jump. ww2DoMidwayGuard emptied the list of ships before the
  ships joined the flagship, and CvUnit::canJoinGroup refuses ships of another (or no) task force. One battleship sailed to
  MIDWAY alone and was sunk there; the other warships followed a transport to Samoa and back (WW2_Transports.log: transport
  811106, "groupUnits 13", 122,48 - 115,33 - 112,30 - 123,45 - 123,60 - PEARL HARBOR). When the lone flagship was lost, the
  log switched to that stack. So the 22-24% odds in those games were one battleship's, and the "13 warships" were not there.
- Game 5's early give-up is the same bug: no ship was sunk, the ships left behind were dropped as cut off. A cut-off ship
  now sails after the flagship. Its early sailing (T26, for one damaged enemy ship) was left as it is.
- The guard no longer ends as "never left port" when the fleet comes back to port (WW2TF_FLAG_GUARD_OUT, 256, saved).
- After the next DLL build, check WW2_TaskForce.log, America TF1: "SAILS ... N of N ships in one stack" (both numbers equal),
  "with a stack of N" at MIDWAY about the same N less the transports, no "never left port", few or no "is cut off".
  MIDWAY may now fall less often, as the whole fleet is there for the first time: check the 40-60% target before tuning odds.

Cloud DLL build 27 Dec 21:25Z (thread "Build 35 patches"): 53770b4, sha1 edc3efab700af59b9f048cd8fb9a3c87b71a6757, 0 errors,
  0 warnings. Holds the Airbomb Defenses, Midway guard and Doolittle changes above (they are no longer source only), plus
  9638289: getWW2DefenseRaidCut now counts the Fortifications floor, so raids stop once they would take nothing off. Untested.

Commonwealth airlift to MIDWAY: added 28 Dec, REMOVED the same day (Tigran 03:49Z, "I would rather avoid it if they are not
  really changing things"): in 15 games Japan never landed at MIDWAY during the quest. Don't add it again. Its rule in
  CvUnit::canAirlift is gone from the source but still in the compiled DLL (harmless: no unit is sent); the next DLL drops it.
Buffalos to MIDWAY (Tigran 28 Dec 00:24Z, "Yes both"): Python ww2MagicBuffaloToMidway moves VMF-221 (found by its name) from
  PEARL HARBOR to MIDWAY, on intercept. DLL CvUnitAI::AI_ww2MidwayBuffalos: AI America's Buffalos on MIDWAY patrol through turn 40.
  Check PythonDbg.log: "221st Marine Fighting Squadron goes from".

GUADALCANAL force (Tigran 28 Dec 02:10Z: "ok i think this is reasonable change lets do it"; two source commits, top 54c38499):
- In the five games to T51 (DLL c1152eb) no US force sailed for GUADALCANAL by T50 and Japan won the quest 5 of 5. The logs
  confirm both causes: the only US force before 1943 was at MIDWAY (home T38-T45, or T41 and still out, or sunk T34), and a full
  force of 3 or 4 troops then waited for 6 (surrender city since build 34). GUADALCANAL had 0 to 1 defenders in the older games.
- Fix 1: against a WW2_AI_US_FIRST_TARGETS city 3 troops are enough (sails after 5 turns when loaded with 8 warships and a
  carrier, else after 10). SAIPAN, KWAJALEIN and the other surrender cities still wait for 6.
- Fix 2: WW2_AI_US_SECOND_FORCE (1, 0 = off): once the MIDWAY fleet has sailed, a second force may form, only for
  GUADALCANAL. MIDWAY's rules are unchanged; its fleet disbands when home if the second force exists (WW2TF_FLAG_GUARD_HOME, 512).
- Cloud DLL: sha1 e58bf2945230a5ee84a58241a57783697a71894e, 0 errors, 0 warnings, holds everything above. NOT PLAYED.
- Check WW2_TaskForce.log, America: "new task force, the second one beside the MIDWAY fleet" (about T28-T34), "SAILS for
  GUADALCANAL" (about T34-T44), "LANDING", "GUADALCANAL (87,34) TAKEN by America" before T49, "back from MIDWAY, disbanded".
  If it does not sail: "waiting N turns", "ready but no air cover" (no fighter aboard; not changed) or "no new task force" says why.
- Aim is about 60% for America, not 100%. If it wins every time, make it later or weaker after these games. MIDWAY: 5 of 5
  American before this change; left alone this round.

Thread "Build 35 patches", 28 Dec ~05:30Z: DLL d2890fc sha1 ddf57acb8b6cd559cb1e88120df6db079c0a6d7f (0 errors). Sinking lines name the
  attacker and say SUNK (NAS: DESTROYED), one-shots "Critical hit!" (CvUnit getWW2LossKey/getWW2SinkVerb, texts in WW2_Plus);
  last 3 A6M2 Zeros at Pearl fly Hangar Airbomb (WW2_AI_PEARL_HANGAR_ZEROS). Map: USS Ward at 126,62; Houston and Boise in
  BALIKPAPAN. Untested.

Synthetic oil stays on its landmass (Tigran 28 Dec 14:23Z: "limit synthetic plant national wonder oil access only to the landmass
its built on"; DLL built in the cloud 28 Dec, sha1 0befcbf6795dc6b03160b4425fc71313567cf52a, 0 errors, 0 warnings; NOT played):
- The plant's Oil no longer enters the trade network's pool (CvPlotGroup::m_paiNumBonuses), so no city overseas and no deal gets
  it. CvPlot::updatePlotGroupBonus gives it to the owner's linked cities on the same area (CvPlotGroup::changeWW2LandmassBonuses);
  a city that joins or leaves a network counts it with getWW2LandmassBonuses. CvCity saves m_iWW2LandmassFreeBonus (uiFlag 3).
- Old saves load; a standing plant changes over at the end of its owner's next turn (CvCity::doWW2LandmassBonusUpgrade).
- AI: CvPlayerAI::AI_ww2SyntheticFuel picks the landmass by industry, then the city; CvCityAI values the plant for that landmass only.
- Japanese Shale Plant unchanged: it gives power, never Oil.
- Check: Japan, no wells, plant in Osaka: Oil in the resource list of TOKYO, Hakodate, Nagasaki; none in Formosa, Seoul, Mukden; no
  Oil on the trade table. Take the plant's city or cut its roads: the Oil goes. Then load a save and see that the Oil is the same.

## Check first in the game
0. Event log: a ship or plane attack reads "Your HMS Prince of Wales (BB2) was attacked by an enemy ... (B1)!"; Pedia page "Unit Tags in the Event Log".
1. A Japanese win seen from America: win text, "You have been defeated!", then the vanilla conquest movie (his T23 save,
   accept the offer). An Allied win seen from Japan: the same with the Pacific War+ movie.
3. New game, Pearl Harbor: 3 planes aboard each station (Pearl Harbor NAS: 232nd, 231st, 211th; NAS Barbers Point:
   Fighting 6, Scouting 6, VMF-221), 6 in the city. Enterprise with Chester, Northampton, Salt Lake City and 2 planes.
4. WW2_Midget.log on T22: an AI midget strikes PEARL HARBOR (125,63), not 126,62.
2. The new opening line of the offer.

## Open
- The offer's Yamamoto line ("ran wild for much longer than" six months) stays as it is (Tigran, 27 Dec: "Leave it").

Guadalcanal empty-city landing (Tigran 28 Dec 02:45Z, autorun guadalcanal2 game 4 T50 screenshot): AI_ww2TaskForceLand sent
  every non-Amphibious troop to the landing tile whenever one existed, even with 0 defenders left (games 2 and 4 of the
  second Guadalcanal batch: 3 tank units ashore at 88,34 on T49, city taken T50, one turn after the quest deadline).
  Fix: ww2EnterOpenCity (CvWW2TaskForce.cpp): with ww2SeenDefenders 0 a troop walks in from the ships (plain move, or
  groupMove(bCombat) when only ships/workers sit in port, as CvUnit::updateCombat does); AI_ww2TaskForceTroopMove does the
  same for troops already ashore beside the city. Log line now adds "N walk in from the ships (no defender left)".

GUADALCANAL force, round 4 (Tigran 28 Dec 02:57Z: "Yes do it, and teach AI to take advantage of airlifts to Pearl Harbor from
San Francisco"; in the cloud DLL of that day, compiled, NOT played):
- Why troops were late in the five games on 85dce2de: (1) the US had no new landing troop before turns 29 to 37; (2) SAN
  FRANCISCO flew none to PEARL HARBOR before turn 38: ships took the few troops there first, 3 turns at sea; the port's artillery on
  the transports also made the force look full for part of each turn; (3) troops did not walk to SAN FRANCISCO before turn 34. (The log said "4 of 4 troops" when ships joined and
  "0 of 4" in the same turn; that these were the guns is read from the code, no log names them. The new log line below will show it.)
- SAN FRANCISCO has the Air Transport it needs to send (1 a turn); a city needs nothing to receive. No map change.
- Changes: CvPlayerAI::AI_ww2FirstTargetHub / Port / Troops, CvCityAI::AI_ww2FirstTargetBuild, rally from turn 23, no ship takes
  the troop that can fly, one infantry or tank stays in SAN FRANCISCO, guns are not counted as troops (all nations).
- The one-turn wait of tanks beside the open city was fixed before this, in 084723fe (ww2EnterOpenCity), also not played yet.
- After five games check: WW2_Production.log "for GUADALCANAL" (US cities, turns 23 to 40); WW2_Rally.log "player 1" before turn 34;
  WW2_Airlifts.log "player 1 airlift ... from SAN FRANCISCO (158,80) to PEARL HARBOR (125,63)" from about turn 30, none to Samoa while
  the force waits (those of turns 42 to 44 flew once it had sailed); WW2_TaskForce.log America TF2 "guns or garrison units go ashore", "troops board in PEARL HARBOR", "SAILS for
  GUADALCANAL" (was turn 42 to 47, hoped for about 37 to 42), "walk into" or "TAKEN by America"; SAN FRANCISCO never without a defender.
- Aim: America wins the GUADALCANAL quest in about 60% of games (was 2 of 5). Too often: raise WW2_AI_US_FIRST_TROOPS_TURN
  (23) or lower WW2_AI_US_FIRST_TROOPS (4). MIDWAY's balance was left as it is.

Holding GUADALCANAL (Tigran 28 Dec 13:57Z: "it bothers me that if Guadalcanal gets recaptured after the quest nothing is
reversed"; Python and XML only, no DLL change, NOT played):
- The permanent Courthouse hammer loss is gone (a save already past turn 49 keeps it). The turn 49 winner gets an Airbase and two
  planes there (Wildcat + Dauntless, or Zero + Betty); ww2BlackCats gives radar to every Catalina, or to every Jake if Japan holds it.
- From turn 50 Convoy Sunk is 50% for the holder's team and 200% for the other (Japan against 1, 2, 4; China 100%), read from the
  city's owner, so a recapture swaps it. ww2ConvoyPercent / ww2ConvoyExtraRoll in CvRandomEventInterface.PY.
- Simulated outside the game: at an era chance of 6% a turn the odds come out as 3%, 6% and 12%.
- Check in PythonDbg.log: "Guadalcanal quest won by player", "convoy sunk, player N ... (odds 50%/200%)", "convoy odds swap".

Pearls and Harvest Boats (Tigran 28 Dec 14:23Z; XML, art and map, no DLL change, NOT loaded in the game):
- BONUS_PEARL (after Whale), IMPROVEMENT_HARVEST_BOATS and BUILD_HARVEST_BOATS (after the Fishing Boats ones), built by the Merchant
  Ship. Numbers, model and button from dguenms/Dawn-of-Civilization (Dec 2026); details in the feature list under RESOURCES.
- The small text icon replaces the unused Drama mask (FontButtonIndex 32) in both GameFont files.
- Adding a resource and an improvement changes their numbers: saves from before this commit do not load. Start a new game.
- The AI needs no new code: AI_improveBonus and countUnimprovedBonuses go through every resource and build.
- Harvest Boats have their own look since the same day: Art/Structures/Improvements/PearlLugger, made by tools/art/pearl_lugger.py on
  the boat bone of Leoreth's Marine Reserve model (stock Fishing Boats without the boat). All eight grounds start improved. Seen in game.
- Sizes swapped after Tigran saw it ("whaling must look larger"): lugger SCALE 3.6 to 2.6; the stock industrial whaling ship x1.38 by
  tools/art/whaling_ship_size.py, in Art/Structures/Improvements/Whalingboat_Modern, the same path as the stock files, so it replaces
  them without XML. Art only, saves still load. Not seen in game.
- Check: the eight shells show on the map with the pearl icon in the tile help, a Merchant Ship gets the button there and nowhere
  else, happiness rises, both Civilopedia pages open.

Return to the Philippines and Leyte (thread "Build 35 patches", Tigran 28 Dec 16:09Z; DLL 7ceb043, sha1
d86cd19d2e4a97b0c5f54115b32a37fd5433fae6, 0 errors, 0 warnings; NOT played):
- 99fceb0: doWW2MacArthurManila clears America's copy of the global reward event when another player made the choice, then
  offers it (late retakes after Japan's T95 win gave nothing). Check WW2_MacArthur.log: "America's copy cleared" then
  "Philippines reward choice offered ... (fired)".
- 7b25fb3: one free tech with either reward (human: tech chooser; AI: current research, else cheapest); help names the unit.
- 70d2215: applyReturnToManila (EVENT_RETURN_TO_PHILIPPINES_1 callback): computer America gets Leyte 53,53 and up to 10 units;
  PythonDbg line "Return to the Philippines begins: Leyte is America's staging ground". DLL: <WW2_LEYTE_STAGING> makes Leyte a
  port despite danger, Manila first target in port, recruit range doubled, +WW2_AI_TF_MANILA_SCORE. Check WW2_TaskForce.log
  for a US force "(first US target) MANILA" staged at Leyte after the quest starts (T71-84).
- 3a94ac4: Korean river cut to 2 tiles (south edges of 53,82 and 54,82; 55,82 removed). Pyongyang has the Hydro Plant.

Later on 28 Dec (thread "Build 35 patches", all pushed, NOT played; last DLL e963589):
- 8210004: MacArthur diplomacy picture from the full-size Soldier Field photo, mirrored, microphones kept.
- f2b1359/00d2c2f: French tricolour at Bright Moon. CyPlayer.ww2SetFlagDecal sets the init-core flag decal (saved with the game),
  called in WW2Vichy.changeLeader. Art FlagDECAL_FreeFrance.dds. Pedia/diplomacy icon stays Vichy. Check: do flags on screen change at
  once or only after a reload?
- 1a5a014 (DLL ea124cd): Ko-hyoteki canMoveInto: no move onto open land, no walk city to adjacent city; friendly port from water,
  far jump and back-into-city from land still allowed. Attacks unchanged.
- ed29834: Leyte gift moves planes (ww2Kind used canFight(), which is ground strength, 0 for every plane; now airBaseCombatStr).
- b8467e0: the 9 starting Fukkaku left the map; WW2Fukkaku.py places named copies at Japan's turn start once its team has Divine Wind
  and Self-Propelled Artillery (AI all 9, human only 109 Shidan on Iwo Jima). Check PythonDbg "stronghold Fukkaku placed".
- 8084eaa Saipan Japanese manpower; bfdb2ab/e243dac Qiqihar lost Japanese manpower, Harbin kept it plus Player5Culture=30;
  0fc5b8a Aluminum at 53,86 (Fushun); ea68fe1 Laboratories in Harbin (Unit 731) and Hsinking (Unit 100).
- b2dc913 (DLL e963589): CvCity::addProductionExperience gives a plane built in a Laboratory city Biohazard (Japanese level bombers)
  or Firebombing (American B-29, after Strategic Bombing), free, using isWW2NationalPromotionValid and the promotion's TechPrereq.

OPEN for the next thread (Tigran 28 Dec 19:48Z): "compare all building art and names with 1939 mod to make them look and more 1940
and ww2 relevant, like replace observatory with school and university requre it, all other effects stay same". Not started. Find the
1939 mod, post a short list of proposed renames and art swaps for his yes BEFORE changing anything; buttons must match the action;
warn about heavy art. Observatory -> School with University requiring it is his own example.

Thread "Make buildings look 1940s, like the 1939 mod" (cmsg_01HPj9rH6c5RHrz4wC52Jp3n2TK9efuuEDkpMDkfhFSwkk), 28 Dec, all pushed, NOT played:
- 57a6ee3 Observatory -> School (1939 mod city hall model, own button tools/art/school/school_button.py), University needs School;
  Stadium, Harbor (modern), Market -> Department Store: 1939 mod models/buttons. c278d0c School has no Scientist slot (Salon keeps its).
- 178c4f3 Truk: A5M "Chitose Air Group" on intercept + Kate "4th Air Group", put aboard Truk Lagoon by CvWWIIEventManager.ww2TrukAirStation.
- 3acccdf Intercept on 14 fighters (USSR 4, Japan home islands 10). 317f740 Hit Singles fScale 1.5 -> 0.6.
- fe19876 Ctrl+C take over another nation (after Leoreth's DoC Shortcuts.py): popup 7617, setWW2HumanSeat + setActivePlayer;
  cheat mode, single player, not during Ctrl+A. Python only.
- 1939 mod source: Tigran's plain project "Pacific War Mod" library (chan_014EjJqxjvNZ3wSqQbVY8uk5), path
  "World War II - 1939 Mod/World War II - 1939 Mod/Assets/Art/structures/buildings/..." (read_original_project_file by path; the zip is too big).
- Pushing from a cloud thread needs mcp__claude-code-remote__add_repo (owner Tigraness, push) first.

OPEN for the next thread (Tigran 28 Dec 20:56Z, "(override)"): "create me a cute flying pig unit with ww2 helmet, with 3D art, same as
helicopter but no transport slot inside, and hide it from Pedia. every game must have an easter egg, and i want to grant it to anyone who
will stumble upon it by walking on some unremarkable tile, like Nauru". Not started. Found so far:
- Nauru is on the map at 92,42: one plains tile, BONUS_MARBLE, IMPROVEMENT_CITY_RUINS, no city, no units.
- Base unit: UNIT_EARLY_HELICOPTER (CIV4UnitInfos.xml ~line 14866). The pig: same stats, iCargo 0 / no SpecialCargo, unbuildable
  (iCost -1, own UNITCLASS), hidden from the Pedia (bGraphicalOnly 1 hides it; check WorldBuilder still shows it and initUnit works).
  Place it right after the helicopters, before UNIT_MACARTHUR (stays last); unit numbers shift, old saves stop loading: say so.
- Art: Ka-1 precedent tools/art/ka1.py / heli_art.py build a model on the 1939 mod H-5 skeleton with pyffi (pip install pyffi, not in
  the container). Pig: pink body, snout, ears, little wings (rotor bone could flap them), WW2 helmet; keep it light (few hundred tris).
  Button rendered from the model. Post a preview (model + button) to Tigran BEFORE pushing (coordinator's brief asks it).
- Grant: once per game (script data flag), to the first unit of any player whose land unit ends a move on 92,42 (onUnitMove), popup or
  message. AI: no code points it at Nauru, so it only stumbles on it (check no AI value for the tile); say how the AI grant behaves.
