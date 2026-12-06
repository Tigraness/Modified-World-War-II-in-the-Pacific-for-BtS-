# Scenario, sides and map

Source: `PrivateMaps/WWII in the Pacific.CivBeyondSwordWBSave`, `Readme.txt`,
`Assets/Python/CvWWIIEventManager.py`, `Assets/Python/CvGameUtils.py`.
Exact city lists: `data/map-WWII-in-the-Pacific.txt`.

## Setting
- Starts **7 December 1941**, game turn 22. Each turn is half a month (24 turns a year;
  `CIV4MonthInfos.xml` has "Early January", "Late January", ...).
- Planned length about 98 turns, ending **January 1946** (turn ~120). The map file says
  `MaxTurns=194`; the Dawn of Man text says 98 turns. Which one the engine uses is unverified.
- Map 170 x 117 tiles, no wrap. Speed Normal, calendar Months.
- Game options forced by the map: no city razing, no city flipping, no barbarians,
  aggressive AI, no vassal states, no goody huts. The main map's `ModPath=` is empty;
  the "old" and Chinese Civil War maps say `Mods\WWII in the Pacific`.
- At game start every war and peace is made **permanent** (Python `onGameStart`), and every
  AI at war is put on a Total War plan.

### Turn to date
Date = half-month slot `turn mod 24` of year `1941 + turn div 24`.
| Turn | Date | Turn | Date |
|---|---|---|---|
| 22 | Early Dec 1941 (start) | 72 | Early Jan 1944 |
| 24 | Early Jan 1942 | 84 | Early Jul 1944 |
| 33 | Late May 1942 | 96 | Early Jan 1945 |
| 37 | Late Jul 1942 | 105 | Late May 1945 |
| 48 | Early Jan 1943 | 109 | Late Jul 1945 |
| 60 | Early Jul 1943 | 120 | Early Jan 1946 |

## Players and teams (main map)
| # | Civ (internal) | Leader | Team | Start gold | Notes |
|---|---|---|---|---|---|
| 0 | Japan | Hirohito (Aggressive, Imperialist) | 0 | 800 | 41 cities, 469 units |
| 1 | USA | F. D. Roosevelt (Industrious, Organized) | 1 | 2000 | 30 cities |
| 2 | Britain/Commonwealth (ENGLAND) | Churchill (Charismatic, Protective) | 1 | 1000 | 54 cities incl. India, Australia, NZ, Canada, Malaya, Burma |
| 3 | Nationalist China | Chiang Kai-shek (Industrious, Protective) | 3 | 200 | 19 cities; own team, open borders with team 1 |
| 4 | Netherlands | Wilhelmina (Organized, Financial) | 1 | 5000 | 16 cities in the Dutch East Indies |
| 5 | USSR | Stalin (Industrious, Aggressive) | 5 | 1000 | Neutral until August Storm (turn 109) |
| 6 | India | Gandhi | 6 | 350 | No cities on the main map, 11 units; target of "liberate to India" |
| 7 | Communist China | Chinese leader (Expansive, Protective) | 7 | 100 | Only Yenan; at war with Japan, Nationalist China and Siam |
| 8 | Siam (KHMER) | Phibunsongkhram (Expansive, Organized) | 8 | 500 | Japan's vassal; Bangkok, Chiang Mai, Phuket |
| 18 | Barbarians | | | | Lhasa only |

So the Allies are one team (USA, Britain, Netherlands = team 1), with China on its own team.
Japan (team 0) is at war with team 1, Nationalist China (3) and Communist China (7);
the map also lists war with teams 2 and 4, which have no players. Siam (team 8) is at war
with team 1, Nationalist China and Communist China.
Handicaps: Noble for 0-4, Warlord for the rest.

## Objectives and victory
20 objective cities (capital letters in the map file):
Calcutta (17,63), Rangoon (26,58), Singapore (34,43), Chungking (34,72), Batavia (35,36),
Peking (44,83), Nanking (46,73), Manila (49,55), Shanghai (49,73), Okinawa (55,68),
Tokyo (66,78), Iwo Jima (68,67), Saipan (72,58), Port Moresby (74,33), Sydney (77,9),
Guadalcanal (87,34), Kwajalein (93,50), Midway (107,70), Pearl Harbor (125,63), San Francisco (158,80).

- Every turn Python counts owners. Japan's count includes Siam (players 0 and 8); the Allied
  count includes players 1-4 (China counts for the Allies). 20/20 for Japan → team 0 wins;
  20/20 for the Allies → team 1 wins.
- Score (`CvGameUtils.calculateScore`) = number of objective cities a player owns. Target
  score in the map is 20. At the end the highest score wins.
- Japanese Surrender event can end the game early for the Allies (see events.md).

## Starting positions worth knowing
- **Japan** holds the Home Islands (Tokyo p22 with Palace, Imperial Palace, Heroic Epic,
  Oxford, Wall Street, Kawasaki and Mitsubishi HQs), Korea, Manchukuo, coastal China
  (Peking with Great Palace, Shanghai, Nanking, Canton, Wuhan), Formosa, Hainan, French
  Indochina (Hanoi, Saigon, Phnom-Penh with Angkor Wat), Okinawa, Iwo Jima, the Mandates
  (Saipan, Truk, Palau, Kwajalein, Ulithi) and the Kuriles. Shipyards: Tokyo, Osaka,
  Hiroshima, Nagasaki, Sendai, Hakodate.
- **USA**: West Coast (San Francisco = capital, Los Angeles with Hollywood, Seattle, San
  Diego, Portland), Las Vegas with Hoover Dam, Hawaii (Pearl Harbor with Central Bureau,
  Hilo), Alaska and Aleutians, Philippines (Manila, Aparri, Cebu, Davao), Guam, Wake,
  Midway, Johnston, Palmyra, Samoa, Bora Bora.
- **Britain/Commonwealth**: capital Canberra; India (Delhi with Taj Mahal, Calcutta,
  Bombay with shipyard), Ceylon (Trincomalee), Burma (Rangoon with Shwedagon Paya,
  Mandalay, Akyab), Malaya and Singapore, Borneo (Kudat, Sibu), Hong Kong, Australia
  (Sydney with Vickers and De Havilland HQs, Melbourne), New Zealand (Auckland), Canada
  (Vancouver), New Guinea and the Solomons (Port Moresby, Lae, Rabaul, Guadalcanal), Fiji,
  Noumea, Espiritu Santo, Tarawa, Addu.
- **Netherlands**: Batavia (capital), Soerabaja (shipyard), Palembang, Medan, Makassar,
  Hollandia, Amboina, Koepang, Tarakan and others.
- **Nationalist China**: Chungking (capital, Chung Hing HQ), Chengdu, Kunming, Lanchow,
  Sian, Changsha and the west (Kashgar, Urumtsi); Dinjan in Assam (23,68) is Chinese and
  receives the "over the Hump" reinforcements.
- **USSR**: Siberia and the Far East (Vladivostok, Khabarovsk, Omsk with the Kremlin),
  Mongolia (Ulan Bator).

## Chinese Civil War map (Tigranes's own work)
`PrivateMaps/Chinese Civil War.CivBeyondSwordWBSave`, built on a saved WWII game at
turn 112 (Aug 1945). Japan is a vassal of the USA with 8 cities left; Nationalist China
holds 25 cities (all of central and south China, Formosa, Hainan); Communist China holds
10 (Yenan, Peking, Manchuria, Pyongyang, Tsingtao). Teams 3 and 7 are at war; the USSR has
the Atomic Bomb Test. Do not edit it until the main modmod runs (Tigranes's rule).
The `WWII in the Pacificold` map is an earlier version of the main map (183 cities).
