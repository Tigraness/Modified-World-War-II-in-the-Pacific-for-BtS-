# Technologies, civics, manpower, promotions, resources

Source: `Technologies/CIV4TechInfos.xml`, `GameInfo/CIV4CivicInfos.xml`,
`GameInfo/CIV4ReligionInfo.xml`, `Units/CIV4PromotionInfos.xml`, `Terrain/CIV4BonusInfos.xml`.
Full data: `data/rules-misc.txt`.

## Technology tree (33 techs, all "Industrial" era)
Starting techs differ by side; civ free techs: USA Basic Computers + Atomic Research
Initiative; Japan Carrier Warfare + Airborne Warfare; Britain Flight + Allied; China and
India Flight + Neutral.
Prerequisites ("A + B" = both needed; cost in brackets):
- Flight [100] → Carrier Warfare [500], Airborne Warfare [800]
- Carrier Warfare → Amphibious Operations [1500], Air Drop Tanks [1000]
- Amphibious Operations → Sloped Armor [1100], Assault Rifles [1000]
- Sloped Armor → Self-Propelled Artillery [1200]
- Air Drop Tanks + Basic Computers → Mechanical Bombsights [1100]
- Air Drop Tanks + Amphibious Operations → Armored Flight Decks [1400]
- Basic Computers [1000] → Cryptography [900], Atomic Research Initiative [1750]
- Cryptography + Amphibious Operations → Advanced Sonar Tracking [800]
- Advanced Sonar Tracking + Amphibious Operations → Commerce Raiding [750]
- Advanced Sonar Tracking + Self-Propelled Artillery → Naval Artillery Radar [850]
- Atomic Research Initiative + Sloped Armor → Experimental Nuclear Reactor [1750]
- Experimental Nuclear Reactor + Mechanical Bombsights → Nuclear Bomb Design [1800]
- Mechanical Bombsights + Assault Rifles + Armored Flight Decks → Supercharged Engines [1400]
- Supercharged Engines → Strategic Bombing [1200]
- Armored Flight Decks + Naval Artillery Radar → Advanced Hull Construction [1100]
- Advanced Hull Construction + Supercharged Engines → Steam Catapults [1400]
- Self-Propelled Artillery + Assault Rifles + Supercharged Engines → Semi-Automatic Tank Guns [1200]
- Semi-Automatic Tank Guns + Cryptography → Mechanized Wave [1300]
- Strategic Bombing + Steam Catapults → Jet Engines [1800]
- Steam Catapults + Strategic Bombing + Experimental Nuclear Reactor → Future Tech (repeatable)
- **Disabled techs** (granted only by events or the map): The Atomic Bomb (Atomic Test
  event), Divine Wind (Japan, Divine Wind / Home Islands events), Allied, Axis, Neutral,
  Comintern (side techs that unlock civics).
- Construction Engineering: the base tech that enables trading, bridges and resources.
- Research is slow: Normal speed research is 1200%.

## Civics (all renamed)
| Category | Civic (internal) | Effect |
|---|---|---|
| Government | Paternal Autocrat (HEREDITARY_RULE, Neutral) | -10% distance upkeep, +1 happy per military unit |
| | Police State (Axis) | 20% free military units, -25% war weariness, +25% commerce modifier |
| | Democracy (UNIVERSAL_SUFFRAGE, Allied) | +3 happy in the largest cities |
| Legal | Drafted Army (BARBARISM) | can draft 4 units per turn |
| | Guerrilla War (VASSALAGE, Neutral) | +25% domestic great generals, 25 free units, military food production |
| | Standing Army (BUREAUCRACY) | +2 XP for new units, extra free units |
| Labor | Communism (TRIBALISM, Comintern) | no distance or city-count upkeep, no corporations |
| | Socialism (SLAVERY) | +50% great people, no foreign corporations |
| | Free Market (SERFDOM) | -50% corporation upkeep, +1 trade route |
| Economy | Consumer Goods (DECENTRALIZATION) | +3 happy largest cities, +3 per specialist |
| | Modernization (MERCANTILISM, Neutral) | no listed bonus (check) |
| | Mobilization (FREE_MARKET) | +25% military production, -25% war weariness |
| Religion slot | Isolationism (PAGANISM, Neutral) | +4 happy, +100% war weariness |
| | Interventionism (ORGANIZED_RELIGION) | 10 free units, +1 trade route |
| | Fanaticism (THEOCRACY, Divine Wind) | +25% great generals, 10% free military units, -10% war weariness |
Anarchy is 1 turn for every civic.

## Manpower (renamed religions)
Judaism = Japanese, Christianity = American, Islam = British, Hinduism = Chinese,
Buddhism = Soviet, Confucianism = ANZAC, Taoism = Indian. Each city has its manpower
placed in the map (Japanese cities in Manchuria and Korea carry both Japanese and Chinese
manpower). Infantry, marines and Indian infantry require their own manpower in the city.
The Civilopedia "Manpower" concept explains it (see civilopedia-and-lore.md).

## Scenario promotions
- **Surprise**: +50% evasion, +100% vs sea units. All Japanese units lose it at the start
  of each turn up to turn 24 (Python); the Magic event gives it to US carrier planes on
  carriers; the old DLL removed it after any air strike or airbomb.
- **Radar** (naval, Basic Computers): +1 sight. Free on Destroyer II, Cruiser II,
  South Dakota, KGV, Iowa, Vanguard, Yorktown, Essex, Unryu, Midway, Audacious, Submarine II.
- **Heavy Carrier**: +1 cargo (given to Junyo and Hiyo). **Heavy Ship**: -4 moves.
- **Immobile Garrison** (PROMOTION_GARRISON): no XML effect here; the DLL/map uses it to
  pin the Manchurian border garrisons until August Storm removes it.
- **Banzai** (KAMIKAZE, needs Divine Wind): +100% kamikaze damage, +10% collateral, air and infantry.
- **Armor-Piercing Bombs** (BOMBER_ACE, Mechanical Bombsights): +25% vs ships.
- **Ace**: +25% evasion. Range I/II: +1 air range each.
- Standard BtS promotions are unchanged in effect.

## Resources
Strategic: Oil, Iron, Coal, Copper, Aluminum, Horse, **Rubber** (new, Beta 2; also made by
Ford), **Uranium** (revealed/traded with Experimental Nuclear Reactor), **Nuclear Fuel**
(new; only from the Nuclear Reactor wonder). All resources are tradeable with Construction
Engineering. Oil and rubber sit at their real 1941 locations (Dutch East Indies, Borneo,
Burma, Malaya, California...).
