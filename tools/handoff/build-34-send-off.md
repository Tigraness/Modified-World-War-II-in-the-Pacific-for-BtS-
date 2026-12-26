# Build 34 send-off (started 26 Dec 2026)

Branch `build-34`, made in the cloud from `build-33` at e121f18 (frozen). Tigran pulls with TortoiseGit and plays.
DLL in the build: sha1 d955b15aa9f93eb753d5005b905be5820411030e (built in the cloud, 0 errors, 3c048d9).
The build 33 DLL it replaces was f5fb8869268e5e339c2cd1d1b173e5b148025fe1 (checked before work started).
**Nothing in build 34 has been tested in the game.** Build 33 has not been played yet either, so its "Check first in the
game" list in build-33-send-off.md still stands.

## How this build is made
- Cloud thread: read CLAUDE.md, build-33-send-off.md (rules at its end), then this note.
- DLL: `bash tools/setup-wine.sh`, `tar xzf /mnt/project-files/pacific-war-mod/toolchain/civ4sdk.tar.gz -C ~`,
  `bash tools/build-dll.sh CvGameCoreDLL ~/build-out`. Commit the DLL on its own and write its sha1 here.
- Tigran's new requests come from the Claude Doc "Build 34 ideas", in batches sent by the main chat.
- At about 200K tokens of context: stop at a clean point, commit, update this note, and a fresh thread starts from it.

## Tigran's decisions, 26 Dec 2026
| Question from build 33 | Answer | Done |
|---|---|---|
| Is (46,43) the right tile for Balikpapan? | yes | nothing to change; Balikpapan is not on a resource |
| Bright Moon part 4 | Noumea and Bora Bora go back to France | already in build 33 (WW2Vichy.py), nothing to change |
| Doolittle's 75-25: per plane or whole raid? | per plane | already per plane since build 31 (each B-25 25 evasion), nothing to change |
| Research after the refusal: -50% added to other bonuses, or exactly half? | exactly half in every city | 3b002d6 (DLL + XML + text), DLL d4a82c9 |

## What changed (one commit each)
- Fanatic Regime: the building's research modifier is now 0 and `CvCity::updateCommerce` halves the city's research
  after every other bonus (`CvCity::isWW2HalfResearch`, one cached building lookup). The research tooltip shows
  "-50% from the Fanatic Regime, after all other bonuses". Gold stays -75%. **Check in the game:** a Japanese city
  with a University after the refusal shows exactly half the research it had.

- Munda Garrison gets Medic I (bd01cbf, Python). Tigran: "I am ok with no fighters forced to be there by script, but the
  original Garrison should clearly have medic 1, or else they will die there." No fighters while the jungle stands.
- Midway: Tigran wants it toward 50-50 ("America does not know how to capitalize on the intel from Magic"). A computer
  US plane with Magic's Surprise now strikes or bombs only tiles with an enemy carrier, so its Surprise is spent on a
  carrier (44db07d, DLL 9b79dda). Patrols and intercepts unchanged; the hold ends after turn 40 (Tigran: "End it on turn 40") or when the enemy has no carriers left.
  `isWW2SurpriseHeldFor` in CvUnit.cpp, checked in canAirStrike and canAirBomb(1-6)At. **Check in the game (log or
  Worldbuilder):** US carrier planes keep Surprise after turn 27-33 until they strike at a Japanese carrier.

- Run Autorun.cmd closes its window by itself 5 minutes after a run (was "press any key"), so the PC can sleep.

## Batch of 26 Dec 2026 afternoon (from his "Build 34 ideas" Doc; his words "ok implement all here")
Done (Python only, the DLL did not change; one commit each):
- f53640a Free France: Espiritu Santo (92,28) also returned at the break; French Fort on Wallis (108,30) with the Wallis
  Garrison (UNIT_MACHINE_GUN, City Garrison II, Medic I); REINFORCEMENTS table in WW2Vichy.py (T105, 114, 117, 118, 122,
  124), message TXT_KEY_WW2_FR_REINF; Richelieu Britain -> France on T114 (joinRichelieu). Only while isFree() (broke
  with Japan, Japan not surrendered). Panhard, Toucan, Foreign Legion fall back to UNIT_LIGHT_TANK, UNIT_BOMBER,
  UNIT_INFANTRY_3 until those units exist (types UNIT_PANHARD_178, UNIT_TOUCAN, UNIT_FOREIGN_LEGION).
- 40fcc14 ww2JungleFortMedic: the first unit a script sends to a jungle Fort gets Medic I (Munda, Manus).
- 550156a alliedTechs(): Free France gets every tech of America, Britain, the Netherlands and TECH_ALLIED, at the break
  and every turn.
- 9125b5c ww2KMTHandover: Chinese-Manpower cities conquered by 1, 2, 4, 6 or 9 go to KMT after 10 turns
  (WW2_KMT_GIVERS, WW2_KMT_HANDOVER_TURNS), Japanese Manpower and culture removed, KMT garrison with City Garrison II.
Done 26 Dec afternoon, second thread (one commit each, pushed):
- 41873b7 French unique units, at the end of CIV4UnitInfos.xml (no unit renumbered), France's <Units> list maps them:
  UNIT_FOREIGN_LEGION (class Infantry '45, str 26, free Medic I, art Art/Units/France/ForeignLegion from the 1939 mod),
  UNIT_PANHARD_178 (class Light Tank, str 22, 3 moves, art Art/Units/France/Panhard178, the 1939 mod's sdkfz222 model),
  UNIT_TOUCAN (class Bomber II, air str 11 instead of 10, range 20 instead of 18; art Art/Units/France/Toucan, mechaerik's
  Ju 52 in French markings, from the Pacific War Mod project files art/toucan; fScale 0.39). Pedia and strategy texts.
  The Legion's NIF also wants beretta.dds; a copy from the 1939 mod's Art/Shared sits in its folder.
- 3712628 REINFORCEMENTS: no stand-ins any more. T105, T118, T124 stay plain Infantry '45, as in Tigran's table.
- b91c708 Barracks removed from 17 cities (IWO JIMA, Paramushiro, Kushiro, Attu, Kiska, Bethel, Guam, GUADALCANAL,
  Tarawa, Sibu, Merauke, Ternate, Kirensk, Magadan, Darvi, Noyon, Phuket). MAP_REFERENCE.md and the knowledge base
  regenerated; autorun-db 000cf21 has the new map tables (and Japan on Noble, as Tigran set on 25 Dec).
- 7816096 + 750524c (DLL): the city bar keeps one radiation sign per bomb that ever hit the city after the fallout is
  cleared (CvPlot::getWW2NukeStrikes; m_iWW2NukeCount is no longer reset).
Two fixes from the 25 Dec game's mine log (Tigran: "Add both as fixes"), DLL 19f11fa:
- AI fleets on a known enemy minefield split off their destroyers to sweep and sail out to a free tile; a destroyer in a
  fleet of 3+ without cargo leaves it to sweep a minefield in own waters within 4 tiles (CvUnitAI AI_ww2LeaveOrSweepMinefield,
  AI_ww2DetachSweeper; "leave" and "detach" lines in WW2_Mines.log, counted by summarize_logs.py). Risk: a fleet whose
  orders end on the mined tile may sail back in; AI paths only avoid passing through minefields.
- Aerial Mining is the 4th goal of the AI US research beeline (was researched on T180, first drops T182).
Patches of 26 Dec evening (his message: Thai/Tibet/France Great Leader art, manpower rule, New Caledonia, Bora Bora oil, Bright Moon text):
- 66cd086 the Encourage Emigration button of French and Thai Great Leaders shows the unit's own button (was the stock Great
  Prophet from CIV4MissionInfos); the mission button is now GreatLeader.dds. Tibet is barbarian, has no Great Leaders.
  The Great Leader model (stock GreatProphet.nif) is the same for every nation but India; not changed.
- 8c396b7 removers take only the owner's own nation's manpower; the action shows grayed while no city qualifies (all GLs).
- 2914ee5 hill (91,22) next to Noumea: no jungle, Iron, Mine, Road. autorun-db map tables rerun.
- f2017af Oil on the Bora Bora city tile after the break if France or an Ally holds it; event text "In Hanoi the French flag
  still flies, but for how long?".
Tigran's answers, 26 Dec: the Wallis Garrison stays a Garrison '41 ("keep it garrison I", as built); France does not join
the Allied team ("they were treated more like China barely making to VJ ceremony"), so nothing changed for either.
**Check in the game:** the three French units' art (Legion textures, Panhard size, Toucan size and propellers), and a
nuked city's signs after workers clear the fallout. Older saves will not load (new unit types).

## Still waiting for Tigran
- Nothing. The build 33 refusal game of 25 Dec (to T190) is in autorun-db (f0229f0, builds/build-33.md): 0 errors, no
  crash or hang, refusal T135, Allied conquest T190.

## Open bugs
- From build 32: America's Guadalcanal fleet staying in port has a fix nobody has seen work.
- Crash dump of 23 Dec on the PC (0xc0000005 at 0x79365e, in the game's exe). Not investigated.
