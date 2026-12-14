# Autorun reporting SOP (Tigran's ask Dec 14 2026 14:03Z: "we need to develop a standard operating procedure on reporting on the five games ... the moment they finish")

## Trigger
- Report the moment the batch finishes (or the moment a game hangs, crashes or errors). Don't wait for him to ask.
- Bug first (his words 14:02Z: "Bugs always ... our first priorities. They supersede any other tasks or wishes I have"; "Don't even start a new game if we discover a bug"): any hang, crash, Python error or endless loop stops the queue. No new game starts; logs are backed up; report the bug at once.

## Steps
1. PC session copies each game's logs and extracts (WW2_TaskForce, WW2_Transports, WW2_Captures, PythonDbg, WW2_Nuclear, WW2_Diplomacy, WW2_Forts) to the autorun folder.
2. Add every result to autorun-db (games.csv, builds/build-NN.md, trends.md, builds/build-NN-games/), then the autorun-db git branch.
3. Post the report in the main chat, same layout every time (below).

## Report layout (fixed order)
1. Headline: who leads, and the one thing that stands out.
2. Bugs / stability: hangs, crashes, Python errors (0 is said out loud).
3. Victory-city score per game (Japan:US:CW:China:Dutch).
4. Key cities: Manila, Singapore, Batavia, Port Moresby, Guadalcanal, Midway, Lae (who, which turn).
5. Features in this build: one line each, worked / didn't / untested (e.g. Kido Butai, quests, China Oil, nuclear, forts).
6. Quests: each quest, outcome count.
7. Compared with the previous build (trends.md).
8. Suggested next fixes, bugs first; decisions he needs to make.
