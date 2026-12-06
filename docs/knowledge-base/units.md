# Units

Source: `Assets/XML/Units/CIV4UnitInfos.xml`, `CIV4UnitClassInfos.xml`,
`Civilizations/CIV4CivilizationInfos.xml`. Full stats for all 168 units: `data/units.txt`
(str = land/sea strength, air = air combat, lim = air combat limit, rng = air range,
mv = moves, mp = manpower needed, maxPlayer = national unit limit).

## General rules
- **Manpower**: infantry, marines and Indian infantry need their nation's manpower
  (renamed religion) present in the city, so they can only be raised at home.
- **Factories**: aircraft need an Aircraft Plant (BUILDING_INDUSTRIAL_PARK); tanks need a
  Factory (US tanks a Manufacturing Plant); artillery, flak and motorised units need a
  Foundry (FORGE); marines, paratroopers, cavalry, anti-tank infantry need a Military
  Academy; destroyers, cruisers, subs, light carriers, I-400 need a Drydock; battleships
  and fleet carriers need a Shipyard (DOCKYARD).
- **Resources**: Oil for almost every vehicle, aircraft and ship (transports and subs can
  use Oil; tanks and motorised units take Oil or Rubber); Iron for cruisers, battleships
  and fleet carriers; Aluminum for Carrier III (Midway, Audacious) and as an alternative
  for heavy bombers and jets; Horse for cavalry; Nuclear Fuel for the Atomic Bomb.
- **Unbuildable (cost -1)**: 1941 battleship classes (Battleship I, Pennsylvania, Kongo,
  Queen Elizabeth), pre-war fighters (Ki-27 Nate, P-36, F2A Buffalo, A5M Claude), Modified
  B-25, Great People. They exist only from the map or events.
- **National limits**: light tanks 12, medium tanks 6, heavy tanks 4, paratroopers 6,
  motorised/mechanised infantry 6, self-propelled artillery 10, transports 16,
  Modified B-25 6, I-400 6.
- **Upgrades**: infantry '41 → '43 → '45, marines likewise, Garrison '41 → '44, destroyer,
  cruiser, submarine I → II, Motorized → Mechanized, Cavalry → Motorized. Among aircraft
  only A6M2 Zero → A6M5 Zero and D3A Val → D4Y Judy upgrade.

## Land units (strength)
- Infantry '41/'43/'45 (generic 20/24/28). Uniques: Japanese 20/24/28 (Woodsman I,
  first-strike chance), American G.I. 22/26/30, British 20/24/28 (Drill I+II), Chinese
  14/18/24 (cheaper, Guerrilla I+II), Soviet 20/24/28 (Pinch). '43 needs Assault Rifles,
  '45 needs Mechanized Wave.
- Indian Infantry '41/'43/'45: 18/22/26, Indian manpower, March promotion.
- Marines '40/'42/'45: 24/28/34 (Amphibious; +50% vs Garrisons). U.S. Marines add a first
  strike and March; ANZAC Infantry (British marine slot) gets +25% desert defence.
- Paratroopers '42 (24, drop range 9) and '45 (32, drop 12).
- Garrison '41/'44 (UNIT_MACHINE_GUN): 16/22, defence only, City Garrison I.
- Anti-tank infantry 14 (+100% vs armour), Flak 10 (30% interception), Cavalry 15.
- Motorized Infantry '43 (23, 2 moves, cannot enter jungle), Mechanized '45 (32).
- Artillery 16 and Self-Propelled Artillery 22: ranged bombard range 1 (DCM), collateral.
- Tanks: light (generic 26, M3 Stuart 29, Type 95 Ha-Go 26, BT-7 30), medium (generic 32,
  M4 Sherman 36, Type 97 Chi-Ha 30, Matilda II 32 with 1 move, T-34 38), heavy (generic 40,
  M26 Pershing 46, Churchill 37, Type 3 Chi-Nu 38, IS-2 47).

## Ships (strength / moves / cost)
- Destroyer I 30/25/400, II 32/27/480 (Radar); see submarines, +50% vs subs, bombard 1.
- Cruiser I 40/22/1000, II 44/25/1200 (Radar). Event cruisers often get Interception I.
- Battleships: I-class (1941, unbuildable): Pennsylvania 52, Kongo 50 (fast, 22 moves),
  Queen Elizabeth 52. II: generic 58, South Dakota 62, Nagato 58, King George V 60 (2200).
  III: generic 66, Iowa 68, Yamato 70 (needs only Amphibious Operations), Vanguard 66 (2500).
- Carriers (planes carried): Light Carrier 1 (Drydock, no iron); Illustrious 2;
  Soryu 3; Yorktown 4; generic "Naval Air Station" 3 with 0 moves; Carrier II: Essex 4,
  Shokaku 4, Implacable 3; Carrier III: Midway 5, Audacious 4, Unryu 3 (Unryu needs only
  Advanced Hull Construction and iron). British carriers (Illustrious, Implacable,
  Audacious, Midway, generic Carrier III) have +50% vs air (armoured decks).
- Submarine I 24, II 26: invisible, +150% vs battleships, +50% vs carriers and transports,
  50% withdrawal, carry 1 spy/great person.
- I-400 (Japan, Steam Catapults): submarine that carries 1 carrier plane.
- Transport 16 str, 1 land unit; Liberty Ship (US) 14 str, 2 land units, cost 150.
- Merchant Ship (WORKBOAT): work boat, cannot enter ocean.

## Aircraft
- Two families: **land planes** (SPECIALUNIT_FIGHTER: all land fighters and the jet) and
  **carrier planes** (SPECIALUNIT_CV_FIGHTER: carrier fighters, dive and torpedo bombers,
  Maritime Patrol, Modified B-25). Carriers only take carrier planes. Bombers have no
  special type: they fly from cities only.
- Land fighters: early (Nate, P-36), I (P-40, Ki-43 Oscar, Hurricane), II (P-38, Ki-61
  Tony, Spitfire, Yak-9), III (P-47, Ki-84 Frank, Tempest, La-7), Jet Fighter (air 24).
- Carrier fighters: early (F2A Buffalo, A5M Claude), I (Wildcat, A6M2 Zero, Fulmar),
  II (Corsair, A6M5 Zero, Seafire). Zero has the longest range (16, then 19).
- Dive bombers (Dauntless, D3A Val; II: Helldiver, D4Y Judy) and torpedo bombers
  (Devastator, B5N Kate, Swordfish; II: Avenger, B6N Jill) have `UnitClassTargets` =
  carrier classes, so on a sea tile they pick carriers first. +50% vs battleships; torpedo
  bombers +100% vs ships, -50% vs land.
- Bombers: light (B-25, Ki-21 Sally, Blenheim, Il-2), medium (B-17, G4M Betty, Wellington,
  Pe-2), heavy (B-29, G8N Rita, Lancaster). Only bombers can fly all five airbomb missions;
  fighters and naval planes can fly Airbomb Defenses and Port Airbomb.
- Kamikaze (Japan, needs Divine Wind, Japanese manpower): suicide, +200% vs battleships
  and fleet carriers.
- Atomic Bomb: air 32 range, needs Nuclear Fuel, the Atomic Research Complex and the
  Atomic Bomb tech (granted by the Atomic Bomb Test event).
- Every air unit has air combat limit 50 (Kamikaze and Atomic Bomb 100).

## Unique units by nation
- **USA**: G.I. x3, U.S. Marine x3, Liberty Ship, Pennsylvania / South Dakota / Iowa,
  Yorktown / Essex / Midway, Stuart / Sherman / Pershing, P-36 / P-40 / P-38 / P-47,
  F2A / Wildcat / Corsair, Dauntless / Helldiver, Devastator / Avenger, B-25 / B-17 / B-29.
- **Japan**: Japanese Infantry x3, Kongo / Nagato / Yamato, Soryu / Shokaku / Unryu,
  Ha-Go / Chi-Ha / Chi-Nu, Nate / Oscar / Tony / Frank, A5M / Zero A6M2 / A6M5,
  Val / Judy, Kate / Jill, Sally / Betty / Rita, I-400. Marines are the generic Marine
  class (the SNLF units on the map).
- **Britain**: British Infantry x3, ANZAC x3 (marine slot), Queen Elizabeth / King George V
  / Vanguard, Illustrious / Implacable / Audacious, Matilda / Churchill, Hurricane /
  Spitfire / Tempest, Blenheim / Wellington / Lancaster, F2A / Fulmar / Seafire, Swordfish.
  No dive bombers and no Torpedo Bomber II.
- **China**: Chinese Infantry x3, P-40 / P-38 / P-47 fighters. No navy, marines, garrisons,
  motorised units, heavy bombers or carrier planes. Unique building Training Grounds.
- **USSR**: Soviet Infantry x3, BT-7 / T-34 / IS-2, Yak-9 / La-7, Il-2 Sturmovik, Pe-2.
  No navy or marines.
- **Netherlands**: F2A Buffalo; no battleships, carriers, motorised units or heavy bombers.
- **Siam**: Oscar / Tony / Frank fighters; no navy or marines.
- **India** (player 6): Fast Worker; no infantry, marines, capital ships.
