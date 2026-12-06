# Buildings, wonders and the strategic resources

Source: `Assets/XML/Buildings/CIV4BuildingInfos.xml`, `CIV4BuildingClassInfos.xml`,
`GameInfo/CIV4CorporationInfo.xml`, `GameInfo/CIV4ProjectInfo.xml`. Full list: `data/buildings.txt`.

## Minimum city size (iCitySizePrereq, needs the DLL)
Many buildings have a minimum population, e.g. Barracks 2, Courthouse 1, Hospital and
Market and Custom House 3, Granary/Lighthouse/Library/University/Forge/Theatre/Stadium 4,
Bank 5, Sewer System 6, Drydock/Shipyard/Factory/Aircraft Plant/Coal/Hydro Plant/Public
Transport/National Security 7. The Palace also has size 4. Stock BtS ignores this tag;
Gaius's DLL enforced it.

## Production chain
Foundry (+25%, needs size 4) → Factory (+25%, +50% with power, needs size 7) → Aircraft
Plant (needs a Factory in the city) and power plants. Drydock (+75% ships) → Shipyard
(+100% ships, needs 3 Drydocks in the nation and one in the city, 700 hammers).
Airbase (Airport): +3 air capacity on top of the city's 2, +3 XP for planes.
Fortifications: +50% defence and bombard defence (Beta 2). Bunker: -50% air damage.
Military Academy: +50% military production; built by Great Generals only (no cost).

## DCM bombing targets (iDCMAirbombMission)
- Mission 2 ("Airbomb Buildings", civil): Barracks, Granary, Sewer, Hospital, Lighthouse,
  Harbor, Custom House, Airbase, Public Transport, Library, University, Observatory,
  Laboratory, Theatre, Stadium, Radio Tower, Market, Grocer, Bank, Supermarket, Jail,
  Intercept Station, National Security, Nuclear Reactor.
- Mission 3 ("Airbomb Factories", production): Drydock, Shipyard, Foundry, Factory,
  Manufacturing Plant, Coal/Shale/Hydro Plant, Aircraft Plant, Levee, Iron Works,
  Synthetic Oil Plant.

## The special national wonders (the Oil / Uranium / Nuclear Fuel chain)
| Wonder | Needs | Gives |
|---|---|---|
| **Synthetic Oil Plant** (Beta 2) | Commerce Raiding tech, 4 Factories, Factory in city, 600 hammers | 1 free **Oil** |
| **Atomic Research Complex** | Atomic Research Initiative tech, 4 Universities, size 3, 500 | +100% science; the only city that can build **Atomic Bombs** |
| **Nuclear Reactor** (ATOMIC_PLANT) | Experimental Nuclear Reactor (TECH_FISSION), **Uranium** in the city, 4 Laboratories, size 3, 800 | 1 free **Nuclear Fuel** |
| **Atomic Bomb Test** (project, "Manhattan Project") | Nuclear Bomb Design tech, 3000 hammers, +100% with Nuclear Fuel; old DLL requires Nuclear Fuel (canCreate) | Triggers the Atomic Test event, which grants the Atomic Bomb tech |

Why Oil matters: almost every plane, ship and vehicle needs Oil (tanks can use Rubber).
Kawasaki no longer gives free oil (Beta 2). Uranium alone does nothing until the Nuclear
Reactor turns it into Nuclear Fuel; the Atomic Bomb unit needs Nuclear Fuel, not Uranium.
The old DLL also adds +100 AI target value per oil tile near a city.
America and Britain start with Atomic Research Initiative; India and Siam cannot build
the Atomic Research Complex or Nuclear Reactor (and Siam not the Pentagon).

## Other national wonders
Palace (size 4), Great Palace (needs 4 Courthouses), History of WWII (HEROIC_EPIC, +50%
military production), Oxford University, Wall Street, Iron Works, West Point, Mt. Rushmore
(-25% war weariness everywhere), Red Cross (free Medic I), Signals Intelligence Center
(needs 4 Intercept Stations), Central Bureau (great-person building, +100% commerce).

## World wonders
Angkor Wat (Phnom-Penh), Taj Mahal (Delhi), The Kremlin (Omsk, +100% commerce, +50),
Golden Gate Bridge (1500, +1 free specialist per city on the continent; not built at start),
The Imperial Palace (Tokyo: +25% defence in all cities, +50% city defence), Hollywood
(Los Angeles, free Movies), Hoover Dam (Las Vegas), Pentagon (needs Amphibious
Operations), Shwedagon Paya (Rangoon, +1 happy in the area).

## Unique buildings
Manufacturing Plant (US Factory, 4 engineer slots, needed for US tanks); Japanese Shale
Plant (Coal Plant that is itself powered, +10%); Training Grounds (China, +50% land unit
production, no size limit); English Stock Exchange (Bank +65%); Indian Mausoleum (Jail +2
happy); Khmer Baray (Siam Sewer, size 4, +1 food); Netherlands Dike (Levee on coast);
Russian Research Institute (Laboratory with 2 free scientists).

## Corporations (wartime industries)
| Corporation | Needs | Produces | HQ on the map |
|---|---|---|---|
| General Mills | Wheat, Corn, Rice | food | San Francisco |
| Vickers-Armstrongs | Iron, Coal | production | Sydney |
| Kawasaki | Coal | science and gold (no free oil since Beta 2) | Tokyo |
| Ford Motor Co. | Iron, Oil, Coal, Aluminum | production and gold; **makes Rubber** | San Francisco |
| Mitsubishi | Oil, Iron, Rubber | production, gold | Tokyo |
| De Havilland | Copper, Aluminum | production, science | Sydney |
| Chung Hing Coal Corp. | Copper, Coal, Iron | production, culture | Chungking |
Executives: one per player (maxPlayer 1). Hint text: corporations tie up war resources
but pay back in production and commerce.
