# Build 32: DLL changes waiting

DLL changes are collected here and built together when Tigran asks. Items 1 and 2 are being written in a cloud thread and
will arrive as a patch once Tigran has approved it.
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
3. **Coded, not compiled:** **Guard spies keep switching cities.** Japan's spy 6512887 moved between Peking, Kaifeng and Nanking five times in turns
   48 to 64, and China's 1425534 went Darlag, Chengdu, Darlag in turns 41 to 44. Likely cause, not proven: cities with a
   Factory are worth nearly the same, so population changes swap which are the top WW2_AI_SPY_GUARDS. A guard should keep
   its post unless another city is clearly worth more (`CvWW2Spies.cpp`).
   - The fix is PR 36, merged into GitHub's build-32 as 05d8d23 (only `CvWW2Spies.cpp`). Check after the next game: each
     spy has only one or two "goes to guard" lines in WW2_Spies.log.

## Also waiting on GitHub's build-32, no DLL needed

4. **Japan surrenders only after the USSR has captured a Japanese city** (PR 37, Python and text). Pull it with the next
   build, when Civ4 is closed. Check: `S.why()` shows the new condition.
5. **10 city renames and an empty Fort on Manus (73,41)** (PR 38: map, event texts, Civilopedia, feature list). Pull it with
   the next build and expect merge conflicts there. Check in a new game: the new names show, and the Manus Fort is there.
   The map changed, so the map reference is remade after the merge.
6. **Yushu moves from (25,73) to (25,75), and Canton's tile is corrected in the list of cities that can be given to
   Communist China** (PR 39). Pull it with the next build. Check in a new game: Yushu stands at (25,75) under Nationalist
   China with its 7 infantry, and Canton can be handed to Communist China.
