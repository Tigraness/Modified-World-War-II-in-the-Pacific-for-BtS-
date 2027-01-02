# Sides, dates and victory

## Players
| # | Nation | Team | Notes |
|---|---|---|---|
| 0 | Japan (Hirohito) | 0 | at war with 1, 2, 3, 4, 7 |
| 1 | USA (Roosevelt) | 1 | |
| 2 | Britain / Commonwealth (Churchill) | 1 | India, Burma, Malaya, Australia, New Zealand, Canada |
| 3 | Nationalist China (Chiang) | 3 | also at war with 7 |
| 4 | Netherlands (Wilhelmina) | 1 | Dutch East Indies |
| 5 | USSR (Stalin) | 5 | neutral until August Storm, T109 |
| 6 | India (Gandhi) | 6 | no cities until independence (T159); neutral |
| 7 | Communist China | 7 | starts with Yenan |
| 8 | Thailand (Phibunsongkhram) | 8 | Japan's vassal |
| 9 | Vichy France (Petain; Free France under De Gaulle after the coup) | 9 | Hanoi, Hue, Saigon, Phnom-Penh, Vientiane; Japan's vassal until a random turn from 95 to 105, then at war with Japan and Thailand and at peace with the Allies (build 32), who then give it Noumea and Bora Bora (build 33), Papeete (build 36) and Pondicherry (build 37) |
| 18 | Independents (barbarians; called Tibet until build 37): Tibet, the Viet Minh bands after V-J Day | | Lhasa, Shigatse (build 37) |

Wars and peaces at the start are permanent. City counts, sizes and units: `data/map.txt`.

## Dates
Two turns a month. Year = 1941 + turn // 24; turn % 24 = 0 is Early January, 1 Late January, and so on.
T22 Early Dec 1941 (start), T48 Jan 1943, T72 Jan 1944, T96 Jan 1945, T95 to T105 (random) Vichy France breaks free, T109 August Storm, T120 Jan 1946, T216 Jan 1950 (end).

## Victory
20 victory cities (list and coordinates in `CvWWIIEventManager.py`, tObjectivesList): Calcutta, Rangoon, Singapore,
Chungking, Batavia, Peking, Nanking, Manila, Shanghai, Okinawa, Tokyo, Iwo Jima, Saipan, Port Moresby, Sydney,
Guadalcanal, Kwajalein, Midway, Pearl Harbor, San Francisco. Thailand counts for Japan, and so does Vichy France until the coup, a random turn from 95 to 105 (then for the Allies; `WW2Vichy.py`); both Chinas and the USSR count for the Allies.
1. **Conquest**: one side holds all 20.
2. **Domination**, reported as VICTORY_DOMINATION (real domination is off: the map enables only the time victory):
   - **Japanese surrender** (T110+): the Allies win; the event calls `setWinner(1, 3)`.
   - **America Sues for Peace** (build 34; on any turn since build 36): Japan wins; `WW2Peace.acceptPeace` makes peace for Japan's side
     with everybody, then `setWinner(Japan's team, 3)`. No vassal, no MacArthur to Tokyo. Tag `<WW2_US_SUED_FOR_PEACE=turn>`.
3. **Time**: at T216 the side with more of the 20 wins; a tie is Japan's.

**When the Allies win**, whichever way, `WW2Surrender.endWar` runs just before `setWinner` (build 32): peace between Japan's side
and everybody, Japan's vassals go free, Japan becomes America's vassal and gets TECH_ALLIED (Democracy), USS Missouri or
another US battleship goes to TOKYO, then `setWinner` brings MacArthur (DLL). Tag `<WW2_JAPAN_SURRENDERED=turn>`.
For the time victory it is called from `CvGameUtils.isVictoryTest`. The two Chinas stay at war with each other.

**After a victory**: the game asks "one more turn?" (`CvGame::setGameState`). Going on sets GAMESTATE_EXTENDED. Python calls
`setWinner` only while the state is GAMESTATE_ON, so there is no second victory, and Japan is no longer offered surrender (build 32).
The one exception (build 36): when KMT or PRC has no city left after the map of 1946 is drawn, `ww2CheckCivilWar` names the
victor, and `CvGame::endWW2CivilWar` ends the game once more. An autorun stops at the first victory (choice 5 plays on): it writes "over", saves, and hands the nations back.

**Surrender conditions** (`WW2Surrender.py`; `import WW2Surrender as S; S.why()` in the console prints pass or fail):
T110 or later; Japan and her vassals own 6 or fewer of the 20 victory cities, whichever they are (build 36);
at most 5 Japanese carriers and battleships (Naval Air Stations don't count); 2 American or British atomic bombs that went off on
home-island cities (build 36, WW2_SURRENDER_HOME_BOMBS; before, 2 bombs built);
Japan has lost a city to the USSR (build 32: any city, once is enough, even if it changes hands again);
Japan has not refused before. Refusing brings 12 turns of anarchy, then a fanatic regime to the end.

**America Sues for Peace conditions** (build 34, `WW2Peace.py`; `import WW2Peace as P; P.why()` in the console):
any turn (builds 34 and 35: T70 or earlier); Japan and her vassals own 17 or more of the 20 victory cities, whichever they are (build 36); America has at most 5
carriers and battleships (the surrender's own classes and limit; light carriers and Naval Air Stations don't count);
America's team has no TECH_ATOMIC_BOMB_DESIGN and no Manhattan Project, and the USA and Britain built no atomic bomb; nobody has won;
America has not refused before. Refusing: MacArthur to the US capital (brought back if dead; the DLL's `<WW2_MAC_LOST=>` tag
is removed), 12 turns of US anarchy (`<WW2_US_COUP_LEFT=>`), then the Caesar Regime (`<WW2_CAESAR_REGIME>`): hidden
BUILDING_CAESAR_REGIME (gold -50%, research -25%) in every US city and BUILDING_MARTIAL_LAW (-3 happiness, +25% military
production) on San Francisco's landmass. Autorun switch -AmericaRefuses (`americarefuses=1`).
