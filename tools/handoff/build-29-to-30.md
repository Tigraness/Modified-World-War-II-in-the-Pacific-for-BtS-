# Build 29 -> build 30 hand-over (19 Dec 2026)

## Where things stand
- Branch build-29, final head: see the last commit on origin/build-29 (this note is its last commit;
  the last code commit is b3a99f8). Pushed 19 Dec 2026 on Tigran's word. Build 29 is closed: start build 30
  as a new branch build-30 from build-29.
- Installed DLL = the one committed in Assets/CvGameCoreDLL.dll (last changed in e4a12f8). DLL sources:
  CvGameCoreDLL/ in the repo; builds in C:\Downloads\civ4sdk\build29x/y/z.

## What build 29 added since 60e1333 (build 29 start)
- e23f725 AI ships bombard the best target in range, not the westernmost.
- f4cc256, b6e2836 Lend-Lease to the Soviet Union, real diplomacy memory; costs a real unit, not 500 gold.
- 9c80674, cd14fe2, 7b13dbd Bombardment kills only broken units in the open (below 40% health since 7b13dbd,
  25% before), depending on city defenses; range-bombard kills logged (WW2_BombardKills.log); spies cannot
  sabotage Forts, Fortifications or Bunkers.
- c53109c, ed00206 Bunker needs Fortifications; neither is captured with a city; Bunkers only where Dec 1941
  positions were heavily fortified.
- 8be3751 Wake has no Fortifications (map).
- 20b2468 Greatest Civilizations pop-up off.
- 71b024a AI USSR trains no army before January 1945.
- f5cdbcf, f5fc813 Soviet sleep (Soviet land units skip turns until war with Japan) ONLY in light autoruns.
- e4a12f8 Loop guard counts cargo for the whole group.
- 6eae4e1 Java surrender like Singapore/Bataan (T28-40, AI Japan): Dutch cities go to Japan, 2 strongest Dutch
  units withdraw to the central Java jungle (38,35) as Garrisons, 5 POWs. Replaces c33e83a/66ab9eb.
- 8a0f399 Padang push (T23-40, AI Japan): after Medan falls, up to 2 Garrison '41 move into Medan and the
  attackers march next to Padang (28,43), Padang's defenses knocked down.
- b3a99f8 MAP_REFERENCE.md regenerated.

## Tested
- Four normal 100-turn autoruns, new game, AI Japan, T22-T122 (19 Dec). Game 4 (seed 1164436055) ran on the
  final code: Java surrender fired T28, Padang push T24 (Padang Japanese T25), 11 bombard kills (games 2/3:
  6 and 5), 0 Python errors, 30 min. Result Japan 12 : Allies 8 victory cities, no victory.
- Not tested: anything with a human Japan player (Java surrender and Padang push are AI-Japan only), light
  autoruns on the final code, games past T122, nuclear use (US started a nuclear bomber T121 in game 4).

## Open issues, bugs first (build 30 list)
1. Loop-guard stops in game 4 (one turn each, no hang): T68 US M3 Stuart group of 5 in San Francisco (158,80)
   repeating MISSION_SKIP; T94 HMS Indefatigable carrier alone at (11,47), 4 AI updates, no mission. Traces in
   the game 4 run folder Logs\WW2_Loops.log. Game 2 had 1 stop (Hiyo); game 3 none.
2. Ships and artillery killed nothing by bombardment in games 3-4; all kills are Japanese planes in China.
3. 47 American units sat idle in San Francisco all game 4 (idle stack); US Pearl Harbor stack 35 idle.
4. Wake stays US all game in games 3-4 even without Fortifications: Japan never lands there.
5. Lend-Lease: America mostly refuses (game 4: 2 sent, 3 refused).
6. Japan rarely captures workers (few POW camps) - older open item.
7. Airlifts: DLL logs only Japan and US (WW2_Airlifts.log); Omsk and Dinjan are not logged.

## Autorun reports and autorun-db
- Run folders: %USERPROFILE%\OneDrive\Documents\My Games\Beyond the Sword\Saves\single\Claude\Autoruns\
  (games 1-4 of 19 Dec; game 4 = "2026-12-19 1348 T22-T122", final save "Claude Autorun T22-T122 2026-12-19 1348").
- autorun-db branch (pushed 19 Dec): games.csv has build 29 games 1-4; map/ rebuilt for 8be3751 (190 cities,
  30 Fortifications). builds/build-29.md and trends.md were NOT updated for build 29.
- Reporting rules: autorun-db REPORTING-SOP.md (bugs first; compare with the previous games).

## Tools a new session needs
- tools/autorun/Start-Autorun.ps1 -NewGame -TargetTurn 122 (normal run). Add -Light only when Tigran says
  "run light autorun" (speed-ups incl. Soviet sleep). Run with powershell -ExecutionPolicy Bypass -File.
- tools/autorun/summarize_logs.py <Logs folder>; tools/map-reference/make_map_reference.py after map edits;
  parsemap for autorun-db map/ (needs a C:/ path, not /c/).
- The launcher restores CivilizationIV.ini (FullScreen = 1, autosave) at the end; check it after each run.
- Building the DLL: see CLAUDE.md (VC++ 2003 toolkit; local builds in C:\Downloads\civ4sdk).

## Rules followed in build 29
- Never edit Assets/Python, the DLL or the map while Civ4 runs: tasklist | grep -i civ4 first.
- No pushes without Tigran's word; push once at the end of a build.
- Warn about anything taxing or loop-prone; bugs first: a hang/crash/error stops testing until fixed.
- Normal autoruns play the game unchanged; light autoruns (-Light) only on request.
- Keep CRLF: edit with Python binary read/write, no sed -i, stage with git -c core.autocrlf=false add.
- One fix per commit, titles end "(Tigranes)". Tigran is not a programmer and does not use PowerShell:
  short plain answers, decisions as buttons, cost matters.
- Nobody founds cities; say Garrison '41/'44, not machine gun; Claude edits the WBSave, not Tigran.
