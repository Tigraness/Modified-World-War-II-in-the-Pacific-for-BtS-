# Pacific War mod: handoff to regular Claude Code (written Dec 14 2026, 12:05 PM ET)

Tigran (Dr. Tigran Abrahamyan) is moving work from Claude Duet to regular Claude Code until about Friday Dec 18 2026. This folder is everything a fresh session needs. Read this file first, then build28-list.md, then autorun-db/README.md.

## Repo and branches
- Repo: github.com/Tigraness/Modified-World-War-II-in-the-Pacific-for-BtS- (mod "WWII in the Pacific+", Civ4 BtS, CvGameCoreDLL C++, Python, XML).
- Builds live on numbered branches (build-13 ... build-28), NEVER main. He pulls with TortoiseGit; "we don't work with downloads, everything goes to git".
- build-27: ebd9edc (build 27), 88de702 (27b), 7891d6d (27c) = latest pushed.
- build-28: branched from build-27 for counter-battery work (paused, see below).
- autorun-db: branch holding the autorun database (folder autorun-db/). Keep it updated after every build or run.
- claude/autorun-tools: autorun launcher (tools/autorun/Start-Autorun.ps1).

## Standing rules (his words where quoted)
- Bugs first: "Bugs always our first priorities. They supersede any other tasks or wishes I have." "Don't even start a new game if we discover a bug." Pause everything, find the cause, patch, then resume.
- Always warn when a change is taxing on the DLL/computer or could enter an endless loop.
- "take your time always, no need to rush anything only to redo it later."
- "minimize new experiences" - no new mechanics for one-offs; avoid a kitchen sink of units.
- In game things stay generic (not country specific if everyone can build them); real history goes in the Civilopedia. "the game shows what if scenario."
- Japan balance changes go to the AI only (don't punish the human Japan player in PBEM).
- No pushes until he asks. When he says push, remind him of every pending decision.
- Commit trailer "Co-Authored-By: Claude" is standard and wanted.
- Explain the cause of any mistake.
- Autoruns: switch the game to windowed while running, back to full screen after (he never uses windowed).
- Report every autorun batch the moment it ends, using autorun-db/REPORTING-SOP.md (bugs first). Add every result to autorun-db.
- After every push: if PrivateMaps changed, rerun autorun-db/map/parsemap.py.

## Autoruns
- tools/autorun/Start-Autorun.ps1 -Save "Gandhi AD-1941-Early December" -TargetTurn N -Seed N. He sits as India so all majors are AI. Start turn 22; T72 = Jan 1944, T120 = Jan 1946, T216 = Jan 1950 (time victory).
- Logs: WW2_TaskForce, WW2_Transports, WW2_Captures, PythonDbg, WW2_Nuclear, WW2_Diplomacy, WW2_Forts (+ WW2_Loops in 27d). Output in My Games\Beyond the Sword\Autoruns\.
- Home PC DESKTOP-U7C16AN, mod folder "WWII in the Pacific+" (Steam BtS Mods), user folder OneDrive\Documents\My Games\Beyond the Sword. Ini typo "HidePythonExceptions = 0log".

## OPEN / IN PROGRESS (Dec 14)
1. BUG (top): long game seed 6 on build 27 hung at T169: AI US transports at San Francisco looped "strike strong enough" on Tokyo / "no assault target" (~2,700 times each). Cause: strike check compares strength with Tokyo anywhere, landing search only looks 12 turns ahead. Code from builds 18-22.
   Patch 27d (compiled 0 errors): PUSHED to holding branch build-27d at 667cc7f (made from build-27 7891d6d; build-27 unchanged). Commits: 15dd995 loop fix + guard, 667cc7f Pearl Harbor hub. Not yet tested in a game:
   - transport with no landing spot is done for the turn (sails to staging port if closer, else waits);
   - guard: any unit making 100 AI decisions in one turn ends its turn, logs to WW2_Loops.log;
   - AI US Pearl Harbor hub (his design): Pearl is the fixed hub all game. The 4 starting US transports + 2 Liberty ships only shuttle West Coast ports <-> Pearl, never west of Pearl (leave when full or after 2 turns; return to the coast port with most troops waiting). The two starting at sea (92,32) and (113,40) go to Pearl first (113,40 drops its Artillery there). Other Liberty ships sail to Pearl once and stay; invasions gather at Pearl or further west. If Pearl falls, back to build 27 behaviour. Gap: a badly damaged Liberty ship may still go back to a coast drydock.
   - Build 27 saves still load.
   Next: merge build-27d into build-27 when he says so, replay the T169 save to confirm the turn ends, run a short game to watch shuttles.
2. PAUSED until the bug fix is verified: build 28 counter-battery work; 2 test games (seeds 1-2, T22-T120) on build 27.
3. Add the hung seed-6 long game and the aborted game 1 (09:04 PC time) to autorun-db. Logs on PC: Autoruns\2026-12-14 0904 unfinished, Autoruns\2026-12-14 0533 unfinished.
4. Art previews (he asked 12:02 PM: "produce buttons and art and show me here before we do anything else"): M4A3R3 Zippo button + art, and 1945 landing art. Started in Duet; may not be finished.
5. Noted, not yet raised: China Oil gifts were 0 in all 5 build-27 games; no US nuclear bomber by T120 (US lacked Strategic Bombing / Fission).

## Build 28 list
See build28-list.md (his words verbatim). Summary:
- Item 1 counter-battery for Artillery and Mobile Artillery (NOT Garrisons, "Do not change anything about Garrisons"); range bombard weakened only for damaged units (half health = half damage). Wants AI to stop stacking 17 artillery + 3 land units against Chinese cities.
- Item 2b M4A3R3 Zippo: US-only flame Sherman, Sherman stats, +50 hammers, limit 3, starts Amphibious, keeps tank perks, collateral damage ("flames burned all oxygen in caves"), slightly changed button/art.
- Item 2b landing art: MARINE_3, NIPPONESE_3, ANZAC_3, AMERICAN_NAVY_SEAL_3 get Seabees-style group art: lead model an amphibious tank (Japanese Ka-Mi/Ka-Shi for Nipponese, American LVT(A)-1 for the rest) + 2 fully animated marines. Visual only, but these units now require Oil.
  Art leads: LVT(A)-1 https://forums.civfanatics.com/resources/lvt-a-1.32533/ ; Type 3 Ka-Shi https://forums.civfanatics.com/resources/type-3-ka-shi.32534/ (both Jarmrik, stock tank.kfm); flame effect firespray_sfx.nif from https://forums.civfanatics.com/threads/flamethrower.260037/page-2.
- Item 3 resize all land vehicles to the largest model (probably Tank 3), like the earlier plane resize (see plane-sizes-table.txt / plane-tools in the project files if copied).

## Build 27 recap
See build27-notes.md. Highlights: forts as AI targets + fort starvation + paratroopers; Kido Butai rally at Saigon (27b/27c: Tokyo rendezvous with Yamato and Home Waters ships, then Saigon, then Midway; Yamato always keeps 3 escorts); 4 quests incl. new "Road to Myitkyina"; Allies give China 1 Oil; US nuclear project push from T72.

## Older context
taskforce-notes.md: the task force design (Dec 13) and his answers. Earlier builds: autorun-db/builds/build-17.md ... build-27.md.
