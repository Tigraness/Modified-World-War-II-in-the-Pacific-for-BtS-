# Quirks and suspected bugs (found by reading the files, not yet tested in game)

## Probable bugs
1. **US carriers listed twice**: the America civ maps UNITCLASS_CARRIER to UNIT_YORKTOWN
   and again to UNIT_CARRIER ("Naval Air Station", 0 moves). The later entry may win, so
   the US might build the 0-move version. Check in game.
2. **Chinese Partisans never spawn**: EVENT_CHINESE_PARTISANS_1 has no PythonCallback,
   so `applyChinesePartisans` is never called.
3. **Name lists off by one** (CivSpecificNameUtils): `if len(list) >= iCount` then
   `list[iCount]` raises IndexError when a list runs out exactly.
4. **Turn limit mismatch**: MaxTurns=194 in the map, while texts speak of 98 turns.
5. **Allied victory**: Python counts China for the Allies but calls `setWinner(1)`, so
   China (team 3) never "wins" with them.
6. **ModPath empty** in the main map (other maps say Mods\WWII in the Pacific).

## Surprising but probably intended
- India has no cities (player 6 exists only for events). Lhasa is barbarian (player 18).
- The Pearl Harbor and AI opening scripts only run if Japan is AI.
- The Surprise promotion is stripped from Japanese units every turn up to turn 24.
- The Guadalcanal penalty is permanent (done through a Courthouse yield change).
- Japanese Surrender needs 2 atomic bomb units that exist, owned by US and UK.
- Kamikaze is a SPECIALUNIT_MISSILE (carried like a missile).
- Seaplane conversion and the Taiho are in the files but inactive.

## Rules that do nothing in XML alone
- iCitySizePrereq on 37 buildings needs the custom DLL.
- Modernization civic has no effect. PROMOTION_GARRISON has no XML effect (DLL?).
- GlobalDefinesAlt sets only DCM_AIR_BOMBING and DCM_RANGE_BOMBARD = 1.

## GlobalDefines values that differ from stock and matter
City air unit capacity 2; healing 3/6/9/12 (by location); conscription needs city
size 4.
