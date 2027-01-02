# Build 37 note (2 Jan 2027), cloud thread "Build 37 cloud build"

Build 37 is open: everything Tigran asked for on 2 Jan is in, compiled and pushed, and none of it has been played.
Branch `build-37` (from build-36 fab4ba80). DLL in the build: sha1 3ea14316ad247c777b100fc823b268027396e008, 5718016 bytes (after the Viet Minh commit below; patches f8acee45, first build 37 DLL 3062388e), compiled in the cloud (0 errors, 0 warnings).
**Older saves do not load: a new game is needed** (map: 200 cities, Yantai moved; player save version 4, team save version 1).
Rules of every change: `Complete List of New Features.txt` (entries marked build 37, all [needs test]). Database: branch
`autorun-db` has the build 37 map tables (no games yet).

## What was done (one commit each; `git log fab4ba80..build-37`)
- Bug: taking over a China (Ctrl+C, Switch to PRC/KMT) in a loaded save waited for "Player 0 is joining the game".
  CvGame::setWW2HumanSeat now moves the ready flag, check strings and slot claim with the net id; WW2_Diplomacy.log
  has "seat swap before/after" lines. First thing to check in the game.
- Bug: the bank's Rice showed as "?" in the city hover and Pedia (%c1 through getText). Now passed as text (%s1 %s2).
- Civics: State Capitalism (was Free Market; medium upkeep; 25% of trade route commerce as hammers; only civic that
  opens Culture/Research, everyone else builds Wealth only), Democracy gets the trade route, Communism low upkeep,
  Free Labor (was Consumer Goods: +25% corp maintenance, +25% war weariness, +1 commerce per city tile), Modernization
  +1 hammer on all four cottage types.
- First Great Person 200 points (GREAT_PEOPLE_THRESHOLD 125); difficulty names Puppet, Leader, Great Leader.
- Palace 2 Great Leader points, Forbidden Palace +1 happy +2 espionage. History of WWII: national wonder, cost 500,
  x2 with Wine (Churchill's Armenian brandy legend in the Pedia), 5 Military Academies + Barracks, Morale; the map's
  copies became Military Academies. Mount Rushmore: world wonder of 2, in Helena and Yantai (Mount Tai).
- Map: Tsingtao -> Yantai (48,79), Tianjin Fort (45,81), forests, workshop; Harbin and Nagasaki Detention Camps;
  plane audit (5 bases over the limit fixed); flags of Vichy, Free France, Netherlands turned; Shigatse (14,73, Tibet,
  3 Garrison '44 + 1 Flak, 2 Windmills); Pondicherry (8,51, since the patches 8,52; Commonwealth, size 4, Commonwealth/India/France culture,
  to France at Bright Moon, never to India); Schools in every Soviet city outside Mongolia; Kormoran and Sydney with
  Combat I and Drill I.
- V-J Day and the civil war: free civics for a China taken over (Python mark + DLL), no more tech gifts after the
  V-J gift, no Japanese Manpower outside Japan, Lt. Onoda (Garrison) near Lubang (48,53), no free guards, Stuarts for
  half of KMT's tanks, Drafted Army barred to KMT (Python and DLL), demobilization of half of KMT's troops, Communist
  culture in KMT cities, truck and cannon for both Chinas, "<city> Jingbei Silingbu" garrisons, Korean volunteers,
  Soviet barter oil text, neutral troops expelled from China, Yantai always to Mao.
- Post-war inflation: KMT x4 for 4 years, others milder, communists none (WW2Inflation.py + CvPlayer extra,
  Financial Advisor line). War weariness vs Japan ends at peace; KMT keeps hers frozen.
- Combat: Chinese Infantry '45 absorbs 20% of defeated units (10% health, to the capital); AT and Flak ride
  helicopters and Armored Trucks; air raids on improvements kill a worker there 20% of the time; range bombard
  collateral at most 5 units; patrolling planes escape a fallen city, parked ones die (and escaped ships keep cargo).
- Freed vassals make peace with everyone (civil war and Vichy exceptions). AI: guns leave cities only with escorts,
  big stacks take a medic and sometimes a Garrison/AT; computer Mao builds one gun per 3 attack troops; Aggressive
  trait gives ships Drill I (Hirohito and Stalin); BANGKOK's bank branch works under Police State.
- Midway: Japan brings 3 troops (was 2) and America's threatened-city airlift leaves Midway alone until T40.
  Expected Japan 25-45%; tune WW2_AI_MIDWAY_JAPAN_TROOPS / WW2_AI_MIDWAY_THREAT_AIRLIFTS.
- Intervention message: "<building> was requisitioned for war effort under Intervention policies."

## Added after the first push (2 Jan, 11:00-11:40 UTC)
- Gurkhas (Tigran: "grant only 6 with listed names ... Indian Infantry 45 units with new red Kukri promotion which includes
  20% withdrawal chance. Pedia tells their contribution under Kukri promotion"): 1/7th and 2/5th T23, 3/2nd T28 (Chindits),
  3/9th T62, 3/6th T67, 4/8th T86, at Delhi on existing UK_LAND drops; PROMOTION_KUKRI (+20% withdrawal, +25% jungle/hills,
  red button); at independence 5th/8th/9th go to India, 2nd/6th/7th stay (1947 split). Kukri Pedia via setPromotionHelp.
- His answers: Drill I for all ships incl. Merchant Ships (kept); absorbed units become China's own (kept); Ulan Bator keeps
  its School; computer guns may walk alone while no enemy within 4 tiles (WW2_AI_GUN_SAFE_RANGE 4).

## Build 37 patches (2 Jan, 11:40-12:10 UTC, thread "Build 37 patches: decimal hammers")
DLL now sha1 f8acee45ac8981cf3713bc059d5c3a1e3d368212, 5718016 bytes (cloud, 0 errors, 0 warnings). City save flag 5 (trade hammer carry):
build 37 saves made before still load (map changes need a new game).
- Decimal route hammers: trade route hover shows State Capitalism hammers in hundredths (this route, all routes) and the whole
  hammers the city gets; production hover adds the exact value. His pick 12:08Z "Carry fractions over": m_iWW2TradeHammerCarry. Leoreth's way
  = BUG "Fractional Trade Routes" (_MOD_FRACTRADE in DoC: route profit x100, %d.%02d).
- ww2InheritCulture: half of the giver's culture (rounded up) goes to the receiver, giver keeps the rest, first ring +1.
- Spices 48,76 -> 48,75 (Plantation, road; SHANGHAI radius). Fish 49,76 unused (Yantai already has Fish 47,81).
- WW2AirRoom.findBasePlot: Japan's planes use vassal cities and Forts (Japan's and vassals'); evict at Bright Moon uses it
  (skipping Vichy). Map: Jake -> Fort 34,50 (7 tiles from Singapore, range 8); Nates 77th/1st/11th -> Phuket (range 4: no Axis
  base within 4 of Singapore at start).
- History of WWII iLevelPrereq 4 -> 0. West Point stays level 6.
- Bangalore 6,53 -> 6,54 (Wheat/Farm removed, Lighthouse/Harbor/Custom House removed, Mine on 6,53); Pondicherry 8,51 -> 8,52.
  All coordinate lists updated (Quit India, fading, Ledo unrest, INDIA_CITIES, 1946 map, PONDICHERRY, WW2_GIFT_INDIA_CITIES).
  West Point level 6 kept (his answer).
- Pondicherry: Indian Manpower (Taoism) and a Banque de l'Indochine branch; bank Rice only from French-owned branches
  (his pick "1"; BANGKOK and Hong Kong now ship no Rice).
- Midway first (CvWW2TaskForce: ww2MidwayFirstOn/ww2IsMidwayFirst, WW2_AI_US_MIDWAY_FIRST 1): after Guadalcanal is friendly and while
  an enemy holds Midway, every AI US task force that reaches it goes there; held defenses -> back to port (loop guard).
  Air cover (his "Fix it", 14:19Z): an AI US TF with members and no fighter aboard takes MIDWAY (forced or scored) only with a
  land fighter in range of MIDWAY, or (forming) a carrier of its own plus a land fighter in reach of the staging port
  (ww2ChooseTarget, bMidwayCoverRule). Cause: game 1 TF3 chose MIDWAY T51-T71 and waited for air cover.
- One airlift a turn per human team (his words 14:54Z; WW2_HUMAN_TEAM_AIRLIFTS 1): CvTeam m_iWW2HumanAirliftTurn (team save flag 2,
  old saves load), checked in CvUnit::canAirlift for human units, set in CvUnit::airlift. AI unchanged.
- Philippine decision (his design 15:09Z; EVENTTRIGGER_PH_DECISION, EVENT_PH_OPEN_CITY / EVENT_PH_FIGHT, CvRandomEventInterface.PY):
  human America only, T23-24 when Japan holds Aparri and America Manila. Open city: the 8 named divisions -> 48,56 (else 48,57/58),
  setFortifyTurns(MAX_FORTIFY_TURNS) (new CyUnit.setFortifyTurns), no Immobile Garrison, no surrender. Fight: Manila occupation
  timer +3 (WW2_PH_PANIC_TURNS), tag <WW2_PH_NO_AIRLIFT_UNTIL n> (WW2_PH_FIGHT_NO_AIRLIFT_TURNS 10, his "10 turns" 15:19Z) read in
  CvUnit::canAirliftAt for America's team into Manila, Aparri, Leyte, Davao. ww2ManilaOpenCity skips a human America.
- Map: Jungle on 48,56 (Bataan fort). Jungle iTurnDamage 10 -> 15 (his "Make it 15%"); hard ground Pedia text; new
  TXT_KEY_FEATURE_JUNGLE_PEDIA with the saying "Java is heaven, Burma is hell, and from New Guinea no one comes back alive".
  Side effects: Manus garrison and Bataan troops in a jungle Fort now lose 3% a turn (12% heal - 15%).
- Chinese civil war bar (his ask 16:01Z): WW2ScoreBar.py, ChineseCivilWarBar in the Axis/Allies bar's place once TAG_MAP1946 is
  set; PRC (7) left, KMT (3) right, player colors at 0.6 alpha, "CCP (n)" / "KMT (n)" = getNumCities; WIDGET_GENERAL, no hover, no click.
- getWW2VassalClaim (CvPlayer) in pickConqueredCityOwner: Japan's conquest of Kengtung -> Thailand; of a city whose original
  owner is a living vassal of Japan -> that vassal.

## Viet Minh bands and the Independents (2 Jan, 16:20-17:00 UTC, thread "First Indochina War flavor after V-J Day")
- Barbarians renamed (his words 16:42Z: "Rename Barbarians to Independents, and leader name to Independent Leader ... I just want it all be
  represented by barbarians"): Independents / Independent / Independent Leader in every text (Civ4GameText_WW2_Plus.xml). Lhasa, Shigatse unchanged.
- WW2VietMinh.py (onBeginGameTurn): after TAG_MAP1946, 10%/turn (WW2_VIET_MINH_CHANCE), max 4 (WW2_VIET_MINH_MAX_BANDS), barbarian
  Chinese Infantry '45 near French Hanoi/Hue/Saigon/Phnom-Penh/Vientiane, named after real Viet Minh units, UNITAI_PILLAGE, leash 6 tiles.
- PROMOTION_VIET_MINH (unearnable, gold star button): CvUnit::isNoCapture true for it, so bands never take a city. DLL f953d885.
- Bugs from the civil war autorun (run 0934, T210): CvUnit::canNukeAt refuses computer bombs whose blast reaches barbarian-owned
  land (Lhasa nuked T153). CvTeamAI::AI_doWar drops war plans vs teams it cannot declare war on (permanent war/peace) after
  isWW2JapanDefeated (USSR 140 units in Pyongyang for PEKING). Loop guard stops (HMS Ramillies/Anson, SBDs, KMT infantry) left: cheap.
  DLL 3ea14316ad247c777b100fc823b268027396e008 (with the Viet Minh change).
- His go on 3 of 4 ideas (17:31Z): Binh Xuyen band near Saigon (until T177), messages Haiphong T141 / Battle of Hanoi T143 / Elysee T196
  (only if V-J came first), Lu Han: the turn after TAG_CHINAS and TAG_EXPEL, KMT's largest land stack (a city keeps 2) -> free tile by Hue,
  walks home itself: KMT-France open borders (from the Vichy break) kept/re-signed until every marked unit is on KMT land
  (his words 17:42Z; WW2_LU_HAN_OCCUPATION 1), tags WW2_LU_HAN / WW2_LU_HAN_HOME, unit mark <WW2_LU_HAN>. Parked: idea 4
  (Indonesia/Malaya bands, later with Independents on India's Pakistan border).
- Untested in the game. First checks: a band appears a turn or two after V-J Day with a game that goes on (set WW2_VIET_MINH_CHANCE 100 to
  see one at once), its name and the message, that it cannot walk into an empty French city, "Viet Minh band" lines in PythonDbg.log.

## V-J China setup for a human Mao (2 Jan, 18:05-18:40 UTC, thread "Build 37 patches: V-J China setup for a human Mao")
His "Yes to all" (18:03Z) to the five proposals, and "Capturing enemy units will become generic ability to any Chinese Infantry".
- Capture for '41/'43 Chinese Infantry was added and taken back (his words 18:15Z: "No , only 45 Chinese infantry all game").
  Only the '45 absorbs, all game. DLL is again sha1 3ea14316ad247c777b100fc823b268027396e008.
- KMT demobilization: a fifth group, planes (DOMAIN_AIR, not isSuicide), half disbanded (WW2Surrender.kmtDemobilizes, text %d5).
- chinas1946 (WW2Map1946.py), once, person or computer Mao: a Flak in each Mao city; Yantai gets Fortifications if it has none
  (Japan's map Yantai has none; trade handovers keep walls anyway) and its Jingbei garrison gets MAX_FORTIFY_TURNS; Yantai's 21
  tiles: Mao's culture = 2 x largest other + 20 (tiles nearer another city skipped); Forts held by Mao on hills 36,80 (Yenan,
  toward Sian) and 47,78 (Yantai, rail from SW), replacing mines; skipped if the city isn't Mao's or a foreign unit stands there.
  One log line "civil war start for Mao" (in try/except). Forts start empty.
- Tested: a mock of the game API for the Yantai, culture and fort steps. Not played.

## Three Alls, Paranoid, Christmas Island, Tibet road (2 Jan, 18:50-19:30 UTC, same thread)
His picks (18:46Z, confirmed by thumbs-up on the coordinator's reading): pillage log, computer Japan air raids and land pillage
(not the V-J war damage or the scripted sweeps). DLL sha1 564ecf49bcec05eef136e9a202ca1fde9f1dd6f6 (cloud, 0 errors, 0 warnings).
- Finding behind it: the T210 run logged no improvement losses on land (only roads); Japan's planes hit 6 roads in China all war
  and killed no worker; Manchuria is most likely wrecked by August Storm (T109), then handed to Mao.
- WW2_Pillage.log (CvUnit ww2LogImprovementLoss): pillage, air bomb, bomb, sabotage; plus "Three Alls raid" lines.
- CvUnitAI ww2ThreeAllsPillage (AI_update, Japan AI land, enemy Chinese tile, box 33-53 x 75-90) and ww2ThreeAllsRaid
  (AI_attackAirMove after AI_airStrike; plane in China x 25-56 y 58-95; 3 a turn; workers first). Static per-turn counter, not saved.
- Paranoid: CvTeam::getResearchCost 25% (WW2_PARANOID_KNOWN_TECH_COST_PERCENT) for a tech any other team has; trade half and
  steal half removed. Expect Stalin and Mao to stay level with the world; Stalin's atomic techs come cheap once America has them.
- Map: Christmas Island 34,32 Fort + British Laborer (onGameStart gives tile culture/owner 2); road 17,74 (Shigatse-Lhasa).
  New game needed. autorun-db map tables rerun.

## The diplomacy of 1946 (2 Jan, 19:20-20:00 UTC, thread "V-J diplomacy reset to 1946 leader attitudes")
His ask (19:14Z) is in the features list entry "The diplomacy of 1946". DLL sha1 d92e24f9664e567088a8209947079a59ac600dd2 (cloud, 0 errors, 0 warnings).
- Why MacArthur liked Mao: the shared-war counter. Japan and PRC were both at war with KMT all game, CvTeamAI::AI_doCounter
  counts that as a shared war even while they fight each other, +3 (capped) once they are at peace. forgetWar (V-J Day) only
  cleared negatives toward Japan.
- WW2Diplo1946.run, last step of WW2Map1946.run, tag <WW2_DIPLO_1946= (the DLL reads it: isWW2Diplomacy1946).
  CyGame.ww2ForgetDiplomacy (CvPlayerAI::AI_ww2ForgetPlayer + CvTeamAI::AI_ww2ForgetTeam: every memory but NUKED_US, capped
  at the count worth -2; all attitude counters; AtWarCounter and WarSuccess only for pairs at peace), then
  CyPlayer.AI_ww2SetAttitudeTarget per pair (extra = target - the rest, NUKED_US on top), then CyGame.ww2UpdateWorstEnemies.
- Worst enemies: occupied Japan picks one again after the reset (PRC); it stays nobody's (AI_updateWorstEnemy).
- Checked: permanent war/peace is set for every pair at onGameStart, so attitudes cannot start wars; the V-J war-plan drop
  (AI_doWar) is unchanged; Independents are the barbarian player, outside every loop; the Vichy break cannot come after V-J
  (WW2Vichy line 221), so De Gaulle's table cannot overwrite this one; PBEM and old saves get it once at the next turn start.
- Untested in the game. First checks: the V-J message, the diplomacy screen (MacArthur Furious with Mao), PythonDbg "attitudes
  of 1946", WW2_Diplomacy.log RESET and WORST ENEMIES lines.

## Midway (his words, 2 Jan 12:30-12:32Z)
- "Japan captured Midway in new game I am running now, great job!" (first Build 37 game)
- Target relaxed: "lets relax 40% to \"sometimes\"... we dont have to be literal about it, just not \"never\"". Do not push
  WW2_AI_MIDWAY_JAPAN_TROOPS / WW2_AI_MIDWAY_THREAT_AIRLIFTS further.

## Dec 7 order of battle audit, named subs, 343rd Naval Air Group (2 Jan, task thread "Dec 7 1941 iconic unit audit")
- Map: HMS Dragon (Singapore), HMS Revenge (Trincomalee), 19 Hoheishidan (Pyongyang), 20 Hoheishidan (Seoul) added; renames
  only at Yenan (Eighth Route Army, 115th/120th/129th Divisions (8th Route), New Fourth Army), Kunming (5th, 6th Army),
  Changsha (New 6th Army -> 10th Army), Visakhapatnam (3rd Indian Division -> Madras District Troops); Dinjan unit unnamed
  (Burma roster gives "New 38th Division" near Kunming, AI China); second 38 Hoheishidan (Shanghai) removed; IJN Shoho Damage=70.
  New game needed. autorun-db map tables rerun.
- Events: HMAS Hobart in UKships1 (turn 24); Revenge out of UKships4; USS Silversides named in
  USBB1; USS Tang (Richard O'Kane) in USBB7 (turn 72), USS Barb (Eugene B. Fluckey) in USCV8 (turn 79): ww2LedSubmarine,
  leader promotion + UNIT_GREAT_GENERAL leader type + 10 XP, no DLL change. Last Levy (turn 98): ww2Tsurugi, a named Frank
  (Combat I-III, Ace, 10 XP) at Hiroshima for either choice. Untested in game.
- Later: USS Marblehead + 58th DD Division moved from 48,45 into Balikpapan with Houston. Banque de l'Indochine also competes
  with Vickers-Armstrongs (CvGame::isCompetingCorporation, DLL rebuilt). No city starts with both.
- Traded food (Tigran's override): CvPlayer::updateWW2FoodTrade, on changeBonusExport and player doTurn; CvCity
  m_iWW2FoodTradeUnhealth saved (city flag 6), in badHealth and setBadHealthHelp (TXT_KEY_WW2_HEALTH_FROM_TRADED_FOOD).
  AI trade valuation not taught yet. Untested in game.

## Open questions for Tigran
- The scripted handovers to KMT (Allied conquests with Chinese Manpower) and the Soviet handover to the PRC still turn Japan's
  culture there into theirs. Keep as their own rule, or follow the new "other cultures stay" rule?
- Bar clicks: no fault found in the code; if a click does nothing, read "WW2 bar click" in PythonDbg.log.
- Answered 2 Jan: Armored Truck cap (never mind), absorbed units, Drill I for all ships, Ulan Bator School, AI gun range 4,
  Pondicherry (half-culture rule), Spices/Fish, Phnom-Penh planes, History of WWII level.

## Not investigated / loose ends
- Everything in build-36-send-off.md "Open bugs" still stands (AI_executiveValue rival loop now asks
  isActiveCorporation for the bank only; Phosphate art; CALCUTTA Pedia; Richelieu; crash dump of 23 Dec).
- The land campaigns (CvWW2TaskForce.cpp) move units one by one, so their guns now wait in cities or fly.

## How to work on it
As build-36-send-off.md and build-34-send-off.md "How this build is made". Tigran's rules: that note and CLAUDE.md.

## The unrest of 1945-1949, Kashmir, Mao's Infantry '45, Soviet Libraries (2 Jan, 19:45-20:40 UTC, task "Postwar unrest by Independents, 1945-1949")
His asks 17:31Z (parked idea 4 back) and 19:42Z. DLL sha1 7ed41cf1c87c1f495bcfaada3e45a263bfbbdf8c, 5722112 bytes (cloud, 0 errors, 0 warnings; on top of the bank-rivals DLL).
- WW2Insurgency.py (onBeginGameTurn, after V-J Day only): MOVEMENTS table, 17 movements with homes, holder nations, chance/cap by period, last
  turn, end turn, leash; Independent Infantry '45 bands (PROMOTION_INSURGENT + March + Guerilla I-II / Woodsman I-II / Combat I), unit script
  data <WW2_BAND=KEY>; NEWS (22 dated items); RIOTS (Calcutta T135, Delhi+Kanpur T160 via WW2Unrest); kashmir(): waves T163 and T176 (tags
  WW2_KASHMIR, WW2_KASHMIR_ARMY), ceasefire T192 (WW2_KASHMIR_CEASEFIRE). Defines WW2_INSURGENCY 1, WW2_INSURGENCY_PERCENT 100.
- cityAcquired (from onCityAcquired): an Independent conquest gets 2 Garrison '44 with City Garrison I+II (my reading of "2 Garrison II
  units with city Garrison II"); CvGameUtils.canRazeCity False for the barbarian player (also skips auto-raze of size 1).
- DLL: isNoCapture no longer reads PROMOTION_VIET_MINH (Viet Minh may take cities); canNukeAt also refuses a computer blast that reaches any
  barbarian unit.
- WW2Surrender.maoInfantry45 after the V-J gift: getWW2UnitPrereqTech for Mao + missing prerequisites (AND all, OR first if none known).
- Map: BUILDING_LIBRARY in the 13 Soviet cities that lacked one (Mongolia's included). New game needed.
- Tested: a mock of the game API with the real map (spawns by movement, caps, leash, news turns, Kashmir waves for V-J at 110/170/195,
  ceasefire, garrisons on capture, the tech walk on the real tree). Not played.
- First checks in a game: after V-J Day "unrest:" lines in PythonDbg.log; WW2_INSURGENCY_PERCENT 500 to see bands quickly; a band's name,
  promotions and message; a band taking a weak city (2 Garrison '44 appear, no raze); the Kashmir stack on turn 163 at 2,76.
- Watch: Independent cities build units like any barbarian city (no leash on those); many band messages in Indonesia/Burma years.
