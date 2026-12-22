# Pacific War mod: autorun database

One place for what every autorun showed, build by build, so we can compare past and present.
Started Dec 13 2026 from the build 17-24 analyses and reports. Read-only history; nothing here changes the mod.

Also in git (Tigran's yes Dec 14): repo branch `autorun-db`, folder `autorun-db/` (orphan branch, never merged into the mod branches). After every build, copy this folder there (no .pyc or __pycache__), commit and push. First push fdcbb1e (Dec 14, through patch 27b).

**Start with `RESULTS.md`**: one page with what past games showed (Midway, Singapore, surrender, victories). Most questions need only that file.

## Files
- `RESULTS.md`: the one-page summary. Its table is rebuilt from `games.csv` by `python -I make_results.py`; the notes are by hand.
- `games.csv`: one row per game (or per batch where only totals were kept). Key cities: who held them and when they changed hands. `?` = not recorded at the time. `allied_recaptures` = cities the US/Allies took back. `mines` (from build 30, WW2_Mines.log) = per nation, mines laid/swept/hits/damage/ships sunk, e.g. `JP 14/0/3/45/1; US 2/6/1/15/0`; `?` before build 30.
- `trends.md`: the headline numbers side by side, build after build.
- `builds/build-NN.md`: what that build changed, the runs, findings, and what we decided because of them.
- `map/`: the scenario map as it starts (turn 22), read from the repo's world builder file. `summary.md` (cities and units per nation, which cities have each manpower), `cities.csv` (every city: owner, x/y, size, manpower, corporations, buildings, units inside, top culture), `units.csv` (every starting unit with owner, place, level, promotions), `resources.csv` (every resource with the nearest city), `players.csv` (nations, teams, gold, civics). Rebuild with `python3 -I map/parsemap.py <WBSave> map "build-NN at <commit>"` after any map change, and note the build here.
- Older full write-ups stay next door in `../buildNN-autorun-analysis.md`.

## How to add a run
1. Add one row per game to `games.csv` (same columns; unknown = `?`).
2. Add the run and its findings to `builds/build-NN.md` (create it from the newest one).
3. Run `python -I make_results.py`, then correct the notes and the "Last updated" line in `RESULTS.md` (keep it to one page).
4. Update `trends.md` if a headline number changed. In `games.csv`, put quotes around any field with a comma.

## Standard test
- Save "Gandhi AD-1941-Early December" (India seat, turn 22), all majors AI.
- Short games: seeds to turn 72 (Jan 1944). Full game: to turn 216 (Jan 1950, time victory, 20 victory cities).
- Launcher: tools/autorun/Start-Autorun.ps1 -Save "<save>" -TargetTurn N -Seed N; output in My Games\Beyond the Sword\Autoruns\.
- Success bar for the AI US (his words): "Maybe 3 out of 5 games is acceptable rate of success by AI".

## Known blind spots in the logs
- Airlifts are logged for the AI US only (not Japan).
- No log of failed land attacks.
- Transports logged for the US only.

## Map version
- Rule (Tigran, Dec 13): keep map/ up to date the moment the map changes. Every build thread checks whether PrivateMaps/ changed and, if so, reruns parsemap.py and adds a line here.
- Build 25 (579fc75): map unchanged
- Build 25b (bbea020): 5 Japanese Navigation 1 transports named Asama Maru, Tatsuta Maru (47,64), Brasil Maru (Osaka), Argentina Maru (78,48), Kamakura Maru (93,56); map/ rebuilt. Names show only in new games (test save keeps its own units).
- Build 26 (pushed Dec 13: 306bffd at 20:06Z, then 11b07b6 worker buttons): map unchanged; no autoruns this build
- Build 26 patch (midgets, 1c46127): two Ko-hyoteki added aboard the Japanese subs at (125,62), Sakamaki (HA-19) and Iwasa (I-22); map/ rebuilt. AI Japan loses them in its opening script. Turn-1 test runs only (-Test midget), no full autoruns
- Build 27 (pushed Dec 14: ebd9edc): mine and railroad on the US Uranium at (165,82) near Reno; Reno culture 100 -> 500 so its borders reach that tile; map/ rebuilt. Autoruns from the old test save keep its own map (the DLL puts the mine there from T72 if the tile is American).
- Build 29 (ed00206, Dec 19): Bunkers removed from 47 cities and kept in Singapore, Manila, Tokyo, Chungking, Hong Kong, Vladivostok and Blagoveshchensk; Fortifications added to 10 cities (Hong Kong, Wake and 8 that lost their Bunker), 31 in all; map/ rebuilt (190 cities). The rebuild also picks up the build 28-29 map changes made since build 27 (America 32 cities, Commonwealth 134 units, Netherlands 37 units).
- Build 32 (f48bff1, Dec 22): map/ rebuilt; picks up every build 30-31 map change (Mukden added, Nunkiang moved to 52,95 as Heihe without Japanese Manpower, Weipa Air Transport, 4 Transports in Bombay, start civics).
- Build 29 (8be3751, Dec 19, before game 4): Fortifications removed from Wake (30 cities with Fortifications now); map/ rebuilt.
- Dec 13 2026: map read from branch build-24 (`PrivateMaps/Pacific War+.CivBeyondSwordWBSave`). Python events and DLL scripts can change things after load, so check the code when a start fact doesn't match a game.
