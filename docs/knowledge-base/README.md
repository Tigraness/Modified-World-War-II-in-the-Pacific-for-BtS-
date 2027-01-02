# Mod reference

Everything in the mod's files in a form you can look up. It describes the build it sits in: `data/GENERATED.txt`
names the commit. After changing XML, events or the map, run `python tools/kb/make_data.py` (a few seconds) and
correct the hand-written pages below if a fact in them changed.

| Question | Open |
|---|---|
| Stats, cost, tech or building a unit needs | grep `data/units.txt` |
| A building or wonder | grep `data/buildings.txt` |
| A tech, civic, promotion, resource, corporation, leader trait, a nation's unique units | grep `data/rules-misc.txt` |
| A number that can be tuned (WW2_...) and what it does | grep `data/settings.txt` |
| What happens on a date, quests, reinforcements | `events.md` (from the in-game Civilopedia) |
| Which Python function runs an event | grep `data/event-triggers.txt`, then `CvRandomEventInterface.PY` |
| A city's buildings, size, manpower; starting units per nation | grep `data/map.txt` |
| Coordinates, resources, distances | `MAP_REFERENCE.md` (repo root) |
| How a rule works, who asked for it, whether it was tested | grep `Complete List of New Features.txt` (repo root) |
| Sides, victory, turn dates | [sides-and-victory.md](sides-and-victory.md) |
| How units, manpower, industry, oil and the bomb fit together | [how-it-fits.md](how-it-fits.md) |
| Which code file or log to look in | [code-map.md](code-map.md) |

Lines are long: use `grep -i "word" file | cut -c1-600`. A name with `~` in front is internal or cut short from the
XML key, not the exact in-game text. `mp=` is the manpower a unit needs, `lim` the air combat limit, `rng` air range.
Bomb1 to Bomb6 are the missions Airbomb Defenses, (unused), Strategic, Port, (unused), Hangar.

## Internal name to what the player sees
| Internal | In game |
|---|---|
| RELIGION_JUDAISM / CHRISTIANITY / ISLAM / HINDUISM / BUDDHISM / CONFUCIANISM / TAOISM | Japanese / American / British / Chinese / Soviet / ANZAC / Indian **Manpower** |
| CIVILIZATION_ENGLAND, CIVILIZATION_KHMER, CIVILIZATION_FRANCE_VICHY | Britain (Commonwealth), Thailand, Vichy France (Indochina) |
| CIVILIZATION_CHINA, CIVILIZATION_COMMUNIST_CHINA | Nationalist China (KMT), Communist China (PRC, Yenan) |
| TRAIT_CREATIVE | Paranoid (Stalin) |
| CIVIC_HEREDITARY_RULE / POLICE_STATE / UNIVERSAL_SUFFRAGE | Personality Cult / Militarism / Democracy |
| CIVIC_BARBARISM / VASSALAGE / BUREAUCRACY | Drafted Army / Guerrilla War / Standing Army |
| CIVIC_TRIBALISM / SLAVERY / SERFDOM | Communism / Welfare State / State Capitalism (Free Market until build 37) |
| CIVIC_DECENTRALIZATION / MERCANTILISM / FREE_MARKET | Free Labor (Consumer Goods until build 37) / Modernization / Mobilization |
| HANDICAP_WARLORD / NOBLE / PRINCE | Puppet / Leader / Great Leader difficulty (Lieutenant / Captain / Admiral until build 37) |
| CIVIC_PAGANISM / ORGANIZED_RELIGION / THEOCRACY | Isolationism / Interventionism / Fanaticism |
| BUILDING_INDUSTRIAL_PARK | Aircraft Plant |
| BUILDING_JAIL, BUILDING_INDIAN_MAUSOLEUM | Detention Camp, Temple (India's unique building) |
| BONUS_INCENSE | Opium |
| BUILDING_FORGE, BUILDING_DOCKYARD, BUILDING_DRYDOCK | Foundry, Shipyard (battleships, fleet carriers), Drydock (the other warships) |
| BUILDING_AIRPORT, BUILDING_AIR_TRANSPORT | Airbase, Air Transport (the airlift wonder, 5 on the map) |
| BUILDING_GREAT_PALACE | Forbidden Palace (marks a dominion or colony capital) |
| BUILDING_PENTAGON | Makalapa |
| BUILDING_JAIL | Detention Camp |
| BUILDING_THEATRE, BUILDING_COLOSSEUM, BUILDING_BROADCAST_TOWER | Cinema, Stadium, Radio Tower |
| BUILDING_AQUEDUCT, BUILDING_OBELISK | Sewer System, Monument |
| BUILDING_INTELLIGENCE_AGENCY, BUILDING_NATIONAL_INTELLIGENCE | Intercept Station, Signals Intelligence Center |
| BUILDING_HEROIC_EPIC | History of WWII |
| BUILDING_ATOMIC_RESEARCH, BUILDING_ATOMIC_PLANT | Atomic Research Complex, Nuclear Reactor |
| BUILDING_MANUFACTURING_PLANT, BUILDING_JAPANESE_SHALE_PLANT | US Factory, Japanese Coal Plant |
| PROJECT_MANHATTAN_PROJECT, PROJECT_PLAGUE | Atomic Bomb Test, PX Sakusen |
| UNIT_WORKER | Laborer |
| UNIT_MACHINE_GUN / _44 / _2 | Garrison '41 / Garrison '44 / **Fukkaku Garrison** (Japan) |
| UNIT_NIPPONESE, UNIT_GI, UNIT_RED_INFANTRY, UNIT_COLONIAL_INFANTRY (+ _2, _3) | Japanese, American, Soviet, Indian Infantry '41 ('43, '45) |
| UNIT_AMERICAN_NAVY_SEAL, UNIT_ANZAC (+ _2, _3) | U.S. Marine, ANZAC Infantry '40 ('42, '45) |
| UNIT_CARRIER | Naval Air Station (0 moves, 3 planes; events and map only) |
| UNIT_GERMAN_TRANSPORT | Hilfskreuzer (German raider, Japan's by event) |
| UNIT_WORKBOAT | Merchant Ship |
| UNIT_RECON_PLANE, UNIT_KATE_2 | PBY Catalina, B6N Jill |
| UNIT_B25_SPECIAL | Modified B-25 (Doolittle raid) |
| UNIT_PROPHET, UNIT_MACARTHUR | Great Leader, American Caesar |
| SPECIALIST_PRIEST | Morale Officer |
| TECH_REINFORCED_TANK_ARMOR, TECH_REINFORCED_CARRIER_DECKS | Sloped Armor, Armored Flight Decks |
| TECH_RAIDER_PATROL, TECH_FISSION, TECH_ATOMIC_BOMB_DESIGN | Commerce Raiding, Experimental Nuclear Reactor, Nuclear Bomb Design |
| PROMOTION_KAMIKAZE, PROMOTION_BOMBER_ACE, PROMOTION_GARRISON | Banzai, Armor-Piercing Bombs, Immobile Garrison |

## Traps
- "Domination" in a log or report means Japan surrendered (winner 1) or, since build 34, America sued for peace (winner 0); see sides-and-victory.md.
- The US has UNITCLASS_CARRIER twice in its unique units (Yorktown and Naval Air Station). That is on purpose.
- Missions and options are matched to the DLL by position in the XML, not by name. Never reorder them.
- The civilization list in the XML marks "NONE" for units a nation cannot build.
