# Build 32: DLL changes waiting

DLL changes are collected here and built together when Tigran asks.

Everything under "Installed" was merged, compiled and installed on 23 Dec 2026 (DLL sha1 e0cf0d17), after Tigran
closed his game at turn 142. A test game reached only turn 38 before he had it stopped: no Python errors, both Liberty Ships
stayed free, TF1 gathered at Pearl Harbor and logged SAILS for Guadalcanal on turn 36; not confirmed that it left port.
The entries stay for their checks; put new changes under "Waiting".

## Waiting

Wait for the coordinator's go: one merge and one DLL build with everything here, then the one full autorun Tigran asked for.

Merged into GitHub's build-32, not pulled here yet (no DLL change reported):
- **Manus Base Garrison** (PR 40), tied to the Return to the Philippines quest; jungle is back under the Fort at (73,41).
  Check in a new game: the Garrison lands on Manus from turn 75 once the quest has started, or on turn 85 without it.
- **Malaria can't kill that Garrison** (PR 41). A follow-up PR will undo this: Tigran took Medic I off the Garrison and
  wants mines and blockades to be able to kill it. So don't check for the 1% health floor.

Still being written in other threads:
- The Manus correction above.
- The Fort and Radar Station rule, with planes in jungle Forts (may need the DLL).
- Playing on after victory.
- Yamamoto on his flagships.

## Installed 23 Dec 2026, to check in the next games

All three come from Tigran's game of 23 Dec 2026, read at turn 74.

1. **A US task force "sails" but never leaves port.** America TF1 (target Guadalcanal, 87,34) logged SAILS on turn 52 at
   Pearl Harbor (125,63) with 14 warships and 2 transports. Its Liberty Ship 2105420 was still in Pearl Harbor, in the same
   16-unit group, every turn through 71. On turn 73 the turn limit sent it back to forming.
   - Suspect, not proven: in the SAILING case of `CvWW2TaskForce.cpp`, `generatePath` to the bombardment tile fails, and the
     group then skips its turn without a log line.
   - First add a log line when a sailing force doesn't move: where it is, the bombardment tile, whether an enemy stands
     there, and whether a path was found. Then fix the cause, and don't let it wait for the turn limit.
2. **The two starting Liberty Ships are kept free too late.** `ww2USFirstTargetShips` keeps ships only while an enemy holds
   Guadalcanal, and Japan took it on turn 23. On turn 22 both ships (794720, 802913) had already left Pearl Harbor empty for
   San Francisco. Keep them from the first turn, also while the first target is not yet in enemy hands.
   - Both later joined TF1 and were lost on turns 30 and 31, around the trip from Pearl Harbor to Samoa with troops. What
     sank them was not looked up.
- **Items 1 and 2 are fixed by the patch** (three commits). Real cause of item 1: Pearl Harbor's two Naval Air Stations
  counted as carriers and joined the task force, and a stack moves only when every unit in it can. The patch also makes
  the Guadalcanal fleet gather at Pearl Harbor instead of Samoa.
- Checks in WW2_TaskForce.log after the next play: "leaves: it cannot move" on the first turn if an older save still has a
  station in a task force; no "still in port N turns after sailing" lines; in a new game "staging port PEARL HARBOR" for
  Guadalcanal.
3. **Coded:** **Guard spies keep switching cities.** Japan's spy 6512887 moved between Peking, Kaifeng and Nanking five times in turns
   48 to 64, and China's 1425534 went Darlag, Chengdu, Darlag in turns 41 to 44. Likely cause, not proven: cities with a
   Factory are worth nearly the same, so population changes swap which are the top WW2_AI_SPY_GUARDS. A guard should keep
   its post unless another city is clearly worth more (`CvWW2Spies.cpp`).
   - The fix is PR 36, merged into GitHub's build-32 as 05d8d23 (only `CvWW2Spies.cpp`). Check after the next game: each
     spy has only one or two "goes to guard" lines in WW2_Spies.log.

## Installed the same day, no DLL needed

4. **Japan surrenders only after the USSR has captured a Japanese city** (PR 37, Python and text). Installed. Check: `S.why()` shows the new condition.
5. **10 city renames and an empty Fort on Manus (73,41)** (PR 38: map, event texts, Civilopedia, feature list). Installed. Check in a new game: the new names show, and the Manus Fort is there.
6. **Yushu moves from (25,73) to (25,75), and Canton's tile is corrected in the list of cities that can be given to
   Communist China** (PR 39). Installed. Check in a new game: Yushu stands at (25,75) under Nationalist
   China with its 7 infantry, and Canton can be handed to Communist China.
