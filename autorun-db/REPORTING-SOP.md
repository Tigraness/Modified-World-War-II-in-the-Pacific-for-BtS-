# Autorun reporting SOP (Tigran's ask Dec 14 2026 14:03Z: "we need to develop a standard operating procedure on reporting on the five games ... the moment they finish")

## Trigger
- Report the moment the batch finishes (or the moment a game hangs, crashes or errors). Don't wait for him to ask.
- Bug first (his words 14:02Z: "Bugs always ... our first priorities. They supersede any other tasks or wishes I have"; "Don't even start a new game if we discover a bug"): any hang, crash, Python error or endless loop stops the queue. No new game starts; logs are backed up; report the bug at once.

## Steps
1. PC session copies each game's logs and extracts (WW2_TaskForce, WW2_Transports, WW2_Captures, PythonDbg, WW2_Nuclear, WW2_Diplomacy, WW2_Forts, WW2_Mines from build 30, WW2_Paranoid, WW2_GreatPeople and WW2_Fukkaku from build 30) to the autorun folder.
2. Add every result to autorun-db (games.csv, builds/build-NN.md, trends.md, builds/build-NN-games/), then the autorun-db git branch.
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
11. Suggested next fixes, bugs first; decisions he needs to make.
