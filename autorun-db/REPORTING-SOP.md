# Autorun reporting SOP (Tigran's ask Dec 14 2026 14:03Z: "we need to develop a standard operating procedure on reporting on the five games ... the moment they finish")

## Trigger
- Report the moment the batch finishes (or the moment a game hangs, crashes or errors). Don't wait for him to ask.
- Bug first (his words 14:02Z: "Bugs always ... our first priorities. They supersede any other tasks or wishes I have"; "Don't even start a new game if we discover a bug"): any hang, crash, Python error or endless loop stops the queue. No new game starts; logs are backed up; report the bug at once.

## Steps
1. PC session copies each game's logs and extracts (WW2_TaskForce, WW2_Transports, WW2_Captures, PythonDbg, WW2_Nuclear, WW2_Diplomacy, WW2_Forts, WW2_Mines from build 30, WW2_Paranoid, WW2_GreatPeople and WW2_Fukkaku from build 30) to the autorun folder.
   - Engine logs (from build 30's log slimming, Tigran Dec 20 2026): raw/ gets only the mod's WW2_*.log files, PythonDbg.log, PythonErr.log, autorun.html, summary.md, run.txt and the status file. The game's engine logs (LSystem, xml, resmgr, CvTechInfo_readPass2, CvGlobals_logInfoTypeMap, audio, init, initmgr, app, open-save, continue, XmlDependencyTypes) are not copied. Start-Autorun.ps1 puts them in the run folder only when a run did not finish; look at them only for a start-up or load crash, and copy them to raw/ only then.
   - Report from summary.md first; open the raw logs only to chase a bug or a number the summary lacks.
   - Slimmer mod logs from build 30: WW2_Production.log holds only brake lines and new wonder/project choices; WW2_AirRaids.log one line per raid plus one "raid totals" line per nation per turn; WW2_Loops.log only loop-guard stops and wrong-domain AI fixes (the step trace needs WW2_LOOPS_TRACE 1).
2. Add every result to autorun-db (games.csv, builds/build-NN.md, trends.md, RESULTS.md with make_results.py, builds/build-NN-games/), then the autorun-db git branch.
3. Post the report in the main chat, same layout every time (below).

## Report layout (fixed order)
0. Very top of every game summary (his words Dec 20 2026 03:41Z: "From now on the very top of game summary name the home city capture that triggered devine wind tech granting"): name the Japanese home city whose capture triggered the Divine Wind tech grant, with captor and turn; say "not triggered" if none.
1. Headline: who leads, and the one thing that stands out.
2. Bugs / stability: hangs, crashes, Python errors (0 is said out loud).
3. Victory-city score per game (Japan:US:CW:China:Dutch).
4. Key cities: Manila, Singapore, Batavia, Port Moresby, Guadalcanal, Midway, Lae (who, which turn).
5. Features in this build: one line each, worked / didn't / untested (e.g. Kido Butai, quests, China Oil, nuclear, forts).
6. Quests: each quest, outcome count.
7. Mines (from build 30; Tigran Dec 19 2026: "we need to know who when and how laid down mines, sweped them and mine damage"): per nation and game, from the summary's Mines section (WW2_Mines.log): mines laid (by aircraft / by ship, planes intercepted), swept, hits, damage, ships sunk by mines, and whose mines sank them. 0 is said out loud. Also the `mines` column in games.csv.
8. Compared with the previous build (trends.md).
9. Stalin (from build 30; Tigran Dec 20 2026: "Log Stalin'd trades"): from the summary's Paranoid section (WW2_Paranoid.log), trades made (with whom, what each way, human price), offers refused or deals cancelled, techs stolen and spies caught. 0 is said out loud.
10. Fukkaku (from build 30; Tigran Dec 20 2026: "Start special log on Fukkaku. We need to balance it from game results"): from the summary's Fukkaku section (WW2_Fukkaku.log): built, killed, Tunnel Complexes built, defenses (held / lost / attackers killed, average attacker win odds), cave fires (units hit, damage), bombardment stopped at the floor, starvation skipped. 0 is said out loud.
11. MacArthur (from build 30; Tigran Dec 20 2026, his override "Build it now"): from the summary's MacArthur section (WW2_MacArthur.log): where he ended up, times killed in the field and moved (to where), leaps used (attacks from ships or across rivers with no penalty), Manila return (turn, by whom), lost at sea (turn, by whom). 0 is said out loud. Atomic bombs: from the summary's atomic bomb section, bombs dropped, met by fighters, stopped, and their targets.
12. Suggested next fixes, bugs first; decisions he needs to make.
