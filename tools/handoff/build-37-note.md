# Build 37 note (2 Jan 2027), cloud thread "Build 37 cloud build"

Build 37 is open: everything Tigran asked for on 2 Jan is in, compiled and pushed, and none of it has been played.
Branch `build-37` (from build-36 fab4ba80). DLL in the build: sha1 3062388eb958800ab588dac4e2f9e38b671c8c76, 5705728 bytes, compiled in the cloud (0 errors, 0 warnings).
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
  3 Garrison '44 + 1 Flak, 2 Windmills); Pondicherry (8,51, Commonwealth, size 4, Commonwealth/India/France culture,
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

## NEXT THREAD: waiting request (his words, 2 Jan 11:29Z)
- "show decimal value for hammers, Leoreth found the way to display it": the trade route hover shows State Capitalism's
  25% trade hammers as a whole number (Kalgan screenshot); show it with decimals like trade commerce (1.40). Look up how
  Leoreth's Dawn of Civilization displays fractional production, mind the DLL cost. Not started.

## Open questions for Tigran (asked in the build 37 report)
- Armored Truck cap: XML already had 6 (iMaxPlayerInstances); where was the 3?
- Absorbed units become China's own version of the class: OK?
- Merchant Ships and transports also get Aggressive Drill I: OK, or warships only?
- AI guns never walk alone (WW2_AI_GUN_SAFE_RANGE 0): OK?
- Pondicherry at Bright Moon takes a few British tiles' culture (Pearls 9,50, Bangalore tiles). Accept?
- Spices (48,76) and Fish (49,76) are out of every city's reach after Yantai moved.
- Phnom-Penh's extra planes went to Vichy cities (no Japanese Fort nearby).
- Ulan Bator (Mongolia) already had a School; keep?
- History of WWII still needs a unit of level 4: keep?
- Bar clicks: no fault found in the code; if a click does nothing, read "WW2 bar click" in PythonDbg.log.

## Not investigated / loose ends
- Everything in build-36-send-off.md "Open bugs" still stands (AI_executiveValue rival loop now asks
  isActiveCorporation for the bank only; Phosphate art; CALCUTTA Pedia; Richelieu; crash dump of 23 Dec).
- The land campaigns (CvWW2TaskForce.cpp) move units one by one, so their guns now wait in cities or fly.

## How to work on it
As build-36-send-off.md and build-34-send-off.md "How this build is made". Tigran's rules: that note and CLAUDE.md.
