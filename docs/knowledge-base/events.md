# Scripted events

Source: `Assets/XML/Events/CIV4EventTriggerInfos.xml`, `CIV4EventInfos.xml`,
`Assets/Python/EntryPoints/CvRandomEventInterface.PY` (functions from `canTriggerAtomTest`
to the end), text in `Assets/XML/Text/Civ4GameText_WW2_Events.xml`.
Summaries per function: `data/event-scripts-summary.txt`; trigger table: `data/event-triggers.txt`.

76 triggers are active. All scenario triggers have weight -1 (always fire when their
Python check passes); only Monsoon, Chinese Partisans, Convoy Sunk and Lend-Lease are
random. Every vanilla BtS random event is switched off except Monsoon.
"Off the coast" = plot (163,73) near San Diego for the US; Ceylon = (11,47) for Britain;
Dinjan in Assam = (23,68), owned by China.

## United States (player 1)
| Turn (date) | Event | What arrives |
|---|---|---|
| <24 (Dec 1941) | Aftermath of Pearl Harbor ("This date will live in infamy", FDR sound) | At Pearl Harbor: B-25 (30th Bomb Group), 4 Flak (64th, 97th, 98th, 251st Coastal Artillery); P-36 at Anchorage |
| 23 (Late Dec 41) | US BBs 1 | Pennsylvania-class New Mexico, Mississippi, Idaho; Yorktown (Radar) + Wildcat, Devastator, 2 Dauntless; cruiser Atlanta; destroyers; transport; submarine; at San Francisco P-40 (49th FG) and B-25 |
| 26 (Early Feb 42) | US CV 1 – USS Hornet / Doolittle Raid | Yorktown-class Hornet with Modified B-25 (Ace, suicide one-way raider), cruisers Vincennes and Nashville, 53rd Sub Division; P-40 (8th FG) and B-17 (43rd BG) at San Francisco |
| 27–33 | **Magic** (JN-25 broken) | 20% chance each turn from 27, certain at 33. Great Spy "Joseph Rochefort" at Pearl Harbor (if American) or San Francisco; every US carrier plane that is aboard a ship gets **Surprise**; Rochefort's recon reveals Japanese fleet carriers |
| 33 (Late May 42) | US BBs 2 | South Dakota-class North Carolina, Yorktown-class Wasp + air group, cruisers San Diego and San Juan, destroyers, transports |
| 39 (Late Aug 42) | US BBs 3 | Washington, South Dakota, cruiser Juneau |
| 41 (Late Sep 42) | US BBs 4 | Indiana, cruiser Columbia, destroyers |
| 49 (Late Jan 43) | US BBs 5 | Massachusetts, cruisers Wichita, Cleveland, Montpelier, Denver, Santa Fe |
| 56 (Early May 43) | US CV 2 | Essex. Air group is Corsair, Avenger, 2 Helldivers if America has Armored Flight Decks and Mechanical Bombsights, otherwise Wildcat, Devastator, 2 Dauntless |
| 60 (Early Jul 43) | US CV 3 | Essex-class Yorktown, light carriers Independence and Belleau Wood, cruiser Mobile |
| 62 (Early Aug 43) | US CV 4 | Essex-class Lexington, light carrier Princeton |
| 63 (Late Aug 43) | US BBs 6 | Alabama, cruiser Birmingham |
| 66 (Early Oct 43) | US CV 5 | Bunker Hill, light carrier Cowpens, Cruiser II Baltimore |
| 70 (Early Nov 43) | US CV 6 | Intrepid, cruisers Oakland, Biloxi, Boston |
| 72 (Early Jan 44) | US BBs 7 | Iowa, New Jersey, Cruiser II Canberra |
| 76 (Early Mar 44) | US CV 7 | Essex-class Hornet and Wasp with full late air groups, cruiser Reno |
| 79 (Late Apr 44) | US CV 8 | Franklin, cruiser Miami |
| 88 (Early Sep 44) | US CV 9 | Ticonderoga, Hancock, Destroyer II, transport |
| 90 (Early Oct 44) | US BBs 8 | Wisconsin, cruiser Astoria |
| 93 (Late Nov 44) | US BBs 9 | Missouri, Texas, New York, cruiser Flint |
| 95 (Late Dec 44) | US CV 10 | Randolph, Bennington |
| 96 (Early Jan 45) | US BBs 10 | Arkansas, cruiser Tuscaloosa |
| 97 (Late Jan 45) | US CV 11 | Shangri-La |
| 100 (Early Mar 45) | US CV 12 | Bon Homme Richard, Cruiser II Quincy |
| 105 (Late May 45) | US CV 13 | Antietam |
| 109 (Late Jul 45) | US CV 14 | Boxer |
| 113 (Late Sep 45) | US CV 15 | Lake Champlain |
| 114 (Early Oct 45) | US CV 16 | Kearsarge and USS Midway (Midway-class) |
| any | Fall of Hawaii | If Japan holds Pearl Harbor and Hilo: planes and Flak at Salt Lake City; USS Ranger with air group if the US has fewer than 4 fleet carriers |
| any | Attack on CONUS ("Mobilize the National Guard!") | If Japan takes any West Coast city (not Alaska): infantry (tier by tech), Sherman, artillery at Salt Lake City |
| random | Lend-Lease to China | US pays 500 gold; China chooses 1 Artillery or 1 Fighter (P-40 for China). Needs a trade route to China |

## Britain / Commonwealth (player 2)
Every British ship wave also gives **China an Artillery (10 XP) at Dinjan**, and every
land wave a **Garrison** there ("over the Hump").
| Turn | Event | What arrives (at Ceylon unless noted) |
|---|---|---|
| 23 | UK land 1 (if Delhi British) | 18th Infantry Division at Delhi |
| 24 | UK ships 1 | Illustrious-class Indomitable + Fulmar, Swordfish; light carrier Hermes; destroyer; sub |
| 25 | UK ships 2 | Cruisers Newcastle, Birmingham; destroyer |
| 28 | UK ships 3; UK land 1b (**Australian divisions recalled**) | Cruiser, destroyer; ANZAC 6th Div at Trincomalee (or Delhi), 7th Div at Perth (or Alice Springs) |
| 29 | UK ships 4 | Cruiser Devonshire, a Queen Elizabeth-class battleship |
| 31 | UK ships 5 | Cruiser Hermione, Illustrious + air group |
| 37 | Quit India | see below |
| 48 | UK ships 6 | Renown, Victorious + Seafire, Swordfish, destroyer |
| 54 | UK land 1c | 9th Australian Division at Perth (or Alice Springs) |
| 58 | UK ships 7 | Cruiser |
| 62 | UK land 2 | 81st West African Division at Delhi |
| 67 | UK land 3 | 5th Indian Division at Delhi |
| 72 | UK ships 8 | Queen Elizabeth, cruisers Kenya, Nigeria, sub |
| 78 | UK ships 8a | Richelieu (as King George V class), cruiser Phoebe |
| 84 | UK ships 8b | Howe |
| 86 | UK land 4 | 11th East African and 82nd West African Divisions at Delhi |
| 93 | UK ships 8c | Implacable-class Indefatigable + 3 Seafires, King George V, 4 cruisers |
| 96 | UK ships 9 | Light carriers Venerable, Vengeance + Seafires, cruisers Uganda, Cleopatra, destroyer, sub |
| 105 | UK ships 10 | Implacable + 3 Seafires, Duke of York, Anson, sub |
| ≥54 | **Bengal Famine** (if Japan holds Rangoon and Mandalay) | Health -25 Calcutta, -15 Cherrapunji, -15 Akyab |

**Quit India** (turn 37, Late Jul 1942): unhappiness in every Indian city (-16 Delhi, -15
most, -12 Trincomalee, -10 Cherrapunji, -8 Akyab) and Kanpur revolts for 3 turns. Python
gives the happiness back in steps on turns 45, 47, 51, 55, 59, 63 and 67.

## Japan (player 0)
| Turn | Event | Effect |
|---|---|---|
| 31 (Late Mar 42) | Junyo commissioned | Light carrier Junyo with Heavy Carrier (+1 plane) at Nagasaki |
| 37 (Late Jul 42) | Musashi; Hiyo | Yamato-class Musashi at Nagasaki; light carrier Hiyo (Heavy Carrier) |
| ≥39 | Indian National Army I (Singapore Japanese) | 2 Indian Infantry at Singapore |
| ≥56 | INA II (+Rangoon) | 2 Indian Infantry at Rangoon |
| ≥67 | INA III (+Calcutta) | 2 Indian Infantry at Calcutta |
| ≥82 | INA IV (+Kanpur, Visakhapatnam) | 3 Indian Infantry at Kanpur |
| 76 (Early Mar 44) | German U-boats | Submarine II "U-boat Force" at Medan, else Singapore, else Tokyo |
| ≥72 | **Divine Wind** (Saipan and Kwajalein lost, and at least one Philippine city Allied) | Grants the Divine Wind tech: Kamikaze, Banzai, Fanaticism |
| ≥72 | Home Islands reinforcements 1 / 2 (Iwo Jima / Okinawa lost, Tokyo held) | 4 Japanese infantry (tier by tech) at Tokyo, plus Divine Wind if missing |
| any | X-Day (any Home Island city lost) | 4 infantry near Tokyo, plus Divine Wind |
| ≥110 | **Japanese Surrender** | Conditions: Japan holds none of Okinawa, Iwo Jima, Saipan, Kwajalein, Manila, Rangoon, Calcutta, Midway, Pearl Harbor; has at most 5 carriers + battleships; USA + Britain own at least 2 Atomic Bombs. Choice 1 "Surrender to the Allies" = game over, Allied win; choice 2 "Fight to the bitter end!" = -5 happy |
| (inactive) | Seaplane tender conversion (Chitose, Chiyoda) and Taiho | Code exists, no trigger |

## Quests
- **Midway** (Japan or USA, from turn 27, not if Japan holds Pearl Harbor or Hilo).
  Check on turn 35: whoever owns Midway gets a Light Carrier + fighter (Zero at Tokyo or
  Wildcat at San Francisco).
- **Guadalcanal** (Japan, USA or Britain, turns 37–40, only if Japan holds Manila and
  Singapore). Check on turn 49 (Feb 1943): if Japan owns Guadalcanal, east Australian
  cities lose 1–2 production for good (Adelaide, Burketown, Melbourne, Townsville,
  Sydney, Rockhampton, Brisbane); if the Allies own it, Tokyo, Nagasaki, Hiroshima, Osaka,
  Sendai lose 1–2. Done through a Courthouse yield change. The old "-2/3 of stored
  production" penalty is commented out "due to an exploit".
- **Return to the Philippines** (Japan or USA, turns 71–80, Japan holds Manila and Tokyo
  but has lost Kwajalein, Saipan, Midway and Guadalcanal). Check on turn 95: owner of Manila
  chooses 4 infantry or 3 Submarine II (at Tokyo or San Francisco).

## Other sides and random events
- **August Storm** (turn 109, Late Jul 1945): the USSR declares war on Japan; Immobile
  Garrison removed from Japanese units in Hsinking, Harbin, Nunkiang, Kalgan, Rehe; Red Army
  appears at (52,100) and (60,87): Pe-2, La-7, Yak-9, IS-2 (2 each per group), T-34,
  Soviet Infantry '45, SP artillery near (52,96) and (56,84).
- **Atomic Test**: when a team completes the Atomic Bomb Test project it gets the Atomic
  Bomb tech ("I am become death, the destroyer of worlds").
- **Chinese Partisans** (recurring, weight 250): picks a Japanese city of size 3+ in China
  (x 26–49, y 67–83). Text says Chinese infantry spawn near the city, but see quirks.
- **Convoy Sunk** (recurring, weight 250, players 0–4, from turn 25): a coastal city with
  50–500 stored hammers loses half of them.
- **Monsoon**: the one vanilla random event still on.
