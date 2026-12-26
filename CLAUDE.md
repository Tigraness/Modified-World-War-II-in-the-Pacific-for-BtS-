# WWII in the Pacific+: notes for Claude

A Civilization IV: Beyond the Sword 3.19 scenario mod by Tigranes (Tigran), grown from Gaius Octavius's mod. One map,
December 1941 to January 1950, played as multiplayer and against the AI. The repository root is the mod folder.

## Check the database first
Before you answer a question, design a change or propose a test, look here, and open the answer with what it shows, for
example "in 13 long build 31 games Japan held Midway in 11". If the database has nothing, say so.

| You need | Look in |
|---|---|
| What happened in past games (Midway, Singapore, surrender, who won) | `git fetch origin autorun-db`, then `git show origin/autorun-db:autorun-db/RESULTS.md` (one page) |
| More on one build, or one game | same branch: `autorun-db/builds/build-NN.md`, `autorun-db/games.csv` |
| Where a city, island or resource is | `MAP_REFERENCE.md` |
| City buildings, manpower, starting units | grep `docs/knowledge-base/data/map.txt` |
| How a rule works | grep `Complete List of New Features.txt` (the authority) |
| Unit, building, tech or civic numbers | grep `docs/knowledge-base/data/` |
| A setting that can be tuned | grep `docs/knowledge-base/data/settings.txt` |
| Events, quests and their dates | `docs/knowledge-base/events.md` |
| Internal names (Manpower is a religion, and so on), sides, victory | `docs/knowledge-base/README.md` |
| Which code file or log to open | `docs/knowledge-base/code-map.md` |
| Tigran's decisions, open bugs, what is untested | project memory, then the newest note in `tools/handoff/` |

These files have very long lines, so cut them: `grep -i "word" "Complete List of New Features.txt" | cut -c1-600`.

## Branches
- The highest `build-NN` is the live build. Start from it, and fetch first: Tigran and other sessions commit there too.
- `autorun-db` holds only the database. It is never merged into a build.
- `main` is old. Leave it until there is a build for friends.
- Never `git grep` a whole branch or run `git ls-tree -l` in a partial clone: it downloads all the art. Check out
  `Assets/Python Assets/XML CvGameCoreDLL` and the text files, then use plain grep.

## Layout
- `Assets/XML`, `Assets/Python`: rules, units, events. No compiling needed. Settings are in `Assets/XML/GlobalDefinesAlt.xml`.
- `CvGameCoreDLL/`: source of `Assets/CvGameCoreDLL.dll`. How to build it and the traps: `docs/dll.md`.
- `PrivateMaps/Pacific War+.CivBeyondSwordWBSave`: the only live map (text).
- `tools/autorun/`: hands-free test games on Tigran's PC. How they work: `tools/autorun/README.md`.

## Working rules
- One fix per commit. Say what was wrong and why the change fixes it, in plain words; titles end with "(Tigranes)".
- Testing happens in the real game on Windows. Say plainly what was and wasn't tested.
- Never change Python, the DLL or the map while Civ4 is running.
- No autoruns or new investigations unless Tigran asks.
- Teach the AI every feature that is added or changed.
- "Workers" means all five land worker units: Laborer (`UNIT_WORKER`), Seabees, Korean Laborers, the Indian Fast Worker and
  Allied POW. Say "Laborer" when only the basic unit is meant. Merchant Ships (`UNIT_WORKBOAT`) are not workers.
- Mission, option and game-option entries are matched to the DLL by position in the XML. Never reorder them.
- New units go in their logical place in `CIV4UnitInfos.xml` (next to their class or nation's kin: infantry with infantry,
  light tanks with light tanks, bombers with bombers, workers after the Laborer), never appended at the end, because the
  WorldBuilder grid shows units in file order. `UNIT_WORKER` stays first (the DLL creates unit 0 in a debug path) and
  `UNIT_MACARTHUR` (American Caesar) stays the last unit. Tigran, 26 Dec 2026: "arrange the order of new units in such a way
  that in Woldbuilder the icons go to their logical places, not at the end of the grid, and keep it as a working rule."
  Moving units changes their numbers, so old saves stop loading: say so when it happens.
- Keep files Windows-friendly: CRLF where the original has it (`sed -i` breaks it), no renamed asset paths.

## Before a build is called done
1. `Complete List of New Features.txt` and the Civilopedia describe every change.
2. `python tools/kb/make_data.py`, so the reference matches the build.
3. If the map changed: `tools/map-reference/make_map_reference.py`, and `autorun-db/map/parsemap.py` on `autorun-db`.
4. New games are in `autorun-db/games.csv`, `python autorun-db/make_results.py` has been run, and the notes in
   `RESULTS.md` still hold.
5. A handoff note in `tools/handoff/`: branch and top commit, what is untested, open bugs, pending decisions.
