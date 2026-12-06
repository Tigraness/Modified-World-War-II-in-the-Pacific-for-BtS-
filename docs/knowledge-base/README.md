# WWII in the Pacific+ : knowledge base

A reference to everything in the mod's text files, so that any name Tigranes mentions
(a unit, a ship, a wonder, an event, a city, a civic) can be looked up quickly.
Built in December 2026 by reading every XML, Python, Civilopedia and map file on `main`
(the version Tigranes plays). The DLL is not covered here except where XML or Python
depends on it; see `CLAUDE.md` and `docs/` for the DLL work.

## How to use it
- Start with the topic pages below; they explain the rules in plain words.
- For exact numbers, open the matching file in `data/`. Those files are generated straight
  from the mod by `sh tools/kb/make_data.sh`, so rerun it after changing XML or Python.
- Internal names differ from what players see. The glossary below maps the common ones.

## Topic pages
| Page | What is in it |
|---|---|
| [scenario-and-map.md](scenario-and-map.md) | Sides, teams, players, turn/date table, objectives, victory, starting cities |
| [units.md](units.md) | Every unit family, unique units per nation, build requirements, carriers and air rules |
| [buildings-and-wonders.md](buildings-and-wonders.md) | Production chain, the special national wonders, Oil/Uranium/Nuclear Fuel, corporations |
| [techs-civics-promotions.md](techs-civics-promotions.md) | Tech tree, renamed civics, manpower, promotions, resources |
| [events.md](events.md) | All 76 active scripted events with turn, date, conditions and what they give |
| [python-scripts.md](python-scripts.md) | What each Python file does: AI opening moves, victory check, Quit India, unit naming |
| [civilopedia-and-lore.md](civilopedia-and-lore.md) | What the Civilopedia, hints and readme say (the designer's intent) |
| [quirks-and-suspected-bugs.md](quirks-and-suspected-bugs.md) | Things in the files that look wrong or surprising, to check in game |

## Glossary: internal name → what the player sees
| Internal | In game |
|---|---|
| RELIGION_JUDAISM / CHRISTIANITY / ISLAM / HINDUISM / BUDDHISM / CONFUCIANISM / TAOISM | Japanese / American / British / Chinese / Soviet / ANZAC / Indian **Manpower** |
| CIVILIZATION_ENGLAND | Britain (Commonwealth), leader Churchill |
| CIVILIZATION_KHMER | Siam, leader Luang Phibunsongkhram (LEADER_SURYAVARMAN) |
| CIVILIZATION_CHINA / COMMUNIST_CHINA | Nationalist China (Chiang Kai-shek, LEADER_QIN_SHI_HUANG) / Communist China (Yenan) |
| CIVILIZATION_NETHERLANDS | Netherlands (Wilhelmina, LEADER_WILLEM_VAN_ORANJE) |
| BUILDING_INDUSTRIAL_PARK | Aircraft Plant |
| BUILDING_FORGE | Foundry |
| BUILDING_DOCKYARD | Shipyard (battleships, fleet carriers) |
| BUILDING_DRYDOCK | Drydock (destroyers, cruisers, subs, light carriers) |
| BUILDING_AIRPORT | Airbase |
| BUILDING_AQUEDUCT | Sewer System |
| BUILDING_COLOSSEUM / BROADCAST_TOWER | Stadium / Radio Tower |
| BUILDING_INTELLIGENCE_AGENCY | Intercept Station |
| BUILDING_NATIONAL_INTELLIGENCE | Signals Intelligence Center (national wonder) |
| BUILDING_HEROIC_EPIC | History of WWII (national wonder) |
| BUILDING_ATOMIC_RESEARCH | Atomic Research Complex (national wonder) |
| BUILDING_ATOMIC_PLANT | Nuclear Reactor (national wonder) |
| BUILDING_GREAT_DAM | Hoover Dam |
| BUILDING_MANUFACTURING_PLANT | US unique Factory |
| BUILDING_JAPANESE_SHALE_PLANT | Japanese unique Coal Plant |
| BUILDING_TRAINING_GROUNDS | Chinese unique Barracks |
| PROJECT_MANHATTAN_PROJECT | Atomic Bomb Test |
| UNIT_MACHINE_GUN / _2 | Garrison '41 / Garrison '44 |
| UNIT_COLONIAL_INFANTRY(_2/_3) | Indian Infantry '41/'43/'45 |
| UNIT_AMERICAN_NAVY_SEAL(_2/_3) | U.S. Marine '40/'42/'45 |
| UNIT_NIPPONESE(_2/_3) | Japanese Infantry '41/'43/'45 |
| UNIT_CARRIER (generic) | "Naval Air Station" (0 moves, 3 planes) |
| UNIT_RECON_PLANE | Maritime Patrol Aircraft |
| UNIT_WORKBOAT | Merchant Ship |
| UNIT_KATE_2 | B6N Jill |
| UNIT_B25_SPECIAL | Modified B-25 (Doolittle Raid, one use) |
| TECH_REINFORCED_TANK_ARMOR | Sloped Armor |
| TECH_REINFORCED_CARRIER_DECKS | Armored Flight Decks |
| TECH_RAIDER_PATROL | Commerce Raiding |
| TECH_FISSION | Experimental Nuclear Reactor |
| TECH_ALLIED / AXIS / NEUTRAL / COMINTERN | Side techs that unlock civics (cannot be researched) |
| PROMOTION_GARRISON | Immobile Garrison (Manchurian border units, removed by August Storm) |
| PROMOTION_KAMIKAZE | Banzai |
| PROMOTION_BOMBER_ACE | Armor-Piercing Bombs |
| Civic internal names | see techs-civics-promotions.md (e.g. CIVIC_BARBARISM = Drafted Army) |

## Player numbers used in the Python
0 Japan, 1 USA, 2 Britain/Commonwealth, 3 Nationalist China, 4 Netherlands, 5 USSR,
6 India (no cities at start), 7 Communist China, 8 Siam, 18 barbarians (Lhasa).
