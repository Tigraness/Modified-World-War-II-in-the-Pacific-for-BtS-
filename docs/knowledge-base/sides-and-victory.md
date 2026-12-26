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
| 9 | Vichy France (Petain; Free France under De Gaulle after the coup) | 9 | Hanoi, Hue, Saigon, Phnom-Penh, Vientiane; Japan's vassal until a random turn from 95 to 105, then at war with Japan and Thailand and at peace with the Allies (build 32), who then give it Noumea and Bora Bora (build 33) |
| 18 | Tibet (barbarians) | | Lhasa |

Wars and peaces at the start are permanent. City counts, sizes and units: `data/map.txt`.

## Dates
Two turns a month. Year = 1941 + turn // 24; turn % 24 = 0 is Early January, 1 Late January, and so on.
T22 Early Dec 1941 (start), T48 Jan 1943, T72 Jan 1944, T96 Jan 1945, T95 to T105 (random) Vichy France breaks free, T109 August Storm, T120 Jan 1946, T216 Jan 1950 (end).

## Victory
20 victory cities (list and coordinates in `CvWWIIEventManager.py`, tObjectivesList): Calcutta, Rangoon, Singapore,
Chungking, Batavia, Peking, Nanking, Manila, Shanghai, Okinawa, Tokyo, Iwo Jima, Saipan, Port Moresby, Sydney,
Guadalcanal, Kwajalein, Midway, Pearl Harbor, San Francisco. Thailand counts for Japan, and so does Vichy France until the coup, a random turn from 95 to 105 (then for the Allies; `WW2Vichy.py`); both Chinas and the USSR count for the Allies.
1. **Conquest**: one side holds all 20.
2. **Japanese surrender**: the Allies win. It is reported as VICTORY_DOMINATION, because the event calls `setWinner(1, 3)`.
   Real domination is off: the map enables only the time victory.
3. **Time**: at T216 the side with more of the 20 wins; a tie is Japan's.

**When the Allies win**, whichever way, `WW2Surrender.endWar` runs just before `setWinner` (build 32): peace between Japan's side
and everybody, Japan's vassals go free, Japan becomes America's vassal and gets TECH_ALLIED (Democracy), USS Missouri or
another US battleship goes to TOKYO, then `setWinner` brings MacArthur (DLL). Tag `<WW2_JAPAN_SURRENDERED=turn>`.
For the time victory it is called from `CvGameUtils.isVictoryTest`. The two Chinas stay at war with each other.

**After a victory**: the game asks "one more turn?" (`CvGame::setGameState`). Going on sets GAMESTATE_EXTENDED. Python calls
`setWinner` only while the state is GAMESTATE_ON, so there is no second victory, and Japan is no longer offered surrender (build 32).
An autorun stops at the first victory: it writes "over", saves, and hands the nations back.

**Surrender conditions** (`WW2Surrender.py`; `import WW2Surrender as S; S.why()` in the console prints pass or fail):
T110 or later; Japan's side (Japan, Siam, vassal Vichy France) holds no victory city except Tokyo, Peking, Nanking, Shanghai, Singapore, Batavia (build 34);
at most 5 Japanese carriers and battleships (Naval Air Stations don't count); 2 atomic bombs built by the USA and Britain;
Japan has lost a city to the USSR (build 32: any city, once is enough, even if it changes hands again);
Japan has not refused before. Refusing brings 12 turns of anarchy, then a fanatic regime to the end.
