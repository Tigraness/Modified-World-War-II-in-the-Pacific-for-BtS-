# Build 30 to 31 handoff note (Monday 21 Dec 2026, evening EST)

Written for a new Claude session. This is the first session on a new model, so Tigran will be
watching how it does. Read this note, CLAUDE.md and the memory index (MEMORY.md) first. Don't reread the
whole history.

## Where things stand
- Tigran: "Ok build 30 is done." build-30 is pushed to GitHub, and this note is its last commit.
- The DLL in Assets/CvGameCoreDLL.dll was built on his PC from the committed source (7028b21), with
  0 errors. main has not been touched since build 29.
- Next build: start a build-31 branch from build-30 when the first build-31 change comes. Push to the
  newest build-NN branch only, and push once at the end of a build, not after every task.
- Untracked on purpose, never commit: "WWII in the Pacific+.ini.bak" and tools/autorun/reports/.
- The previous note, tools/handoff/build-30-send-off.md, lists build 30's game-logic work. Its
  "NOT tested in the game" list still stands: Stalin deals and tech trades, bigger US task forces,
  the beachhead shuttle, and every features-list item marked [needs test].

## Done since the send-off note (art and text, all tested in the game by Tigran)
- The Great Leader (the old Great Prophet) has its own Civilopedia page that lists its four uses.
  It can still join a city.
- '42 Marines (Japan, US and ANZAC) show a bazooka man in the middle, in each nation's own uniform, with
  2 riflemen. He carries the '42 Marine button. Lesson: the button and the single-unit face both come
  from the FIRST UnitMeshGroup's art define, so put a unit-specific art define there.
- Anti-Tank: every nation uses one art, the 37mm M3 gun crew from the 1939 mod
  (ART_DEF_UNIT_AT_GUN_37MM, Art/Units/America/M3_AT_Gun_37mm). Tigran: "antitank should be generic for
  all". The nations' own anti-tank art styles were removed. The first try drew red blobs because the
  art path said "American" while the folder is "America". Red blobs mean a NIF path that doesn't exist.
- Cavalry art is 15% smaller (ART_DEF_UNIT_WW1_CAVALRY fScale 0.423).
- The "World War II - 1939 Mod" is installed next to this mod and is our art library. Its art sits in
  1939Pak0/1.FPK. The memory file ww2-1939-mod-library.md has the unpack recipe. Tigran: "many cool ideas
  but for much later. I don't want any new big features until we teach Allies to win Pacific war".

## Open bugs and items (carried over, status not re-checked)
- Loop-guard stops (a US M3 Stuart in San Francisco, a lone carrier).
- Ships and artillery rarely kill by bombardment.
- Wake: the scripted landing was removed to see what the AI does.
- Lend-Lease: America mostly refuses.
- Japan rarely captures workers.
- Airlifts from Omsk and Dinjan are not logged.

## Pending decisions for Tigran
- Merge build-30 into main once he has played it and is happy?
- What build 31 is for. The big goal stays: the AI Allies (the AI USA) win the Pacific war on their
  own, with Tigran truly away from the PC.

## Tigran's rules (full list in build-30-send-off.md and in memory)
- "Smash those bugs without asking me." A hang, crash or error stops all testing until it is fixed.
- No new big features until the Allies can win, and none until 3 full games run without AI loops.
- He tests himself. Start no autoruns unless he asks.
- Decisions go on tap buttons, with the recommended option marked.
- Answers are short and plain. He is not a programmer and doesn't use PowerShell.
- Art: Civ IV's painted style, buttons made from the unit's own art, and it must look right with
  Single Unit Graphics on and off.
- Never edit Python, the DLL or the map while Civ4 runs. Check `tasklist | grep -ic civ4` = 0 first.
- One fix per commit, in plain language, titles ending "(Tigranes)". Keep CRLF: edit with a binary
  Python read and write, never sed -i. Keep "Complete List of New Features.txt" current.
- Context: past about 200K tokens, start the reply with 🆕 and ask him to type /compact.
