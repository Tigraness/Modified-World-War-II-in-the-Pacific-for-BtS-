# Build 30 send-off note (Monday 21 Dec 2026)

## Where things stand
- Branch build-30, pushed 21 Dec 2026 on Tigran's word ("push everything and start new session with send off
  notes"). This note is its last commit; the last code commit is 403c425, the last DLL commit 7e33cfc.
- main is untouched since build 29; build-30 is the live branch. Build 30 stays open (it is not closed yet).
- Installed DLL = Assets/CvGameCoreDLL.dll (7e33cfc), built on Tigran's PC with VC++ 2003, 0 errors 0 warnings.
- Untracked on purpose: "WWII in the Pacific+.ini.bak" (an ini backup, never commit it) and
  tools/autorun/reports/ (old run reports and "Playtest To-Do.md", kept local).

## Since 20 Dec: in the DLL, NOT tested in the game
1. 823b6d5 Stalin keeps his Allied deals, and the AI Allies bribe him (DLL 45b7322).
2. fb3cbc2 Stalin's diplomacy log, WW2_Diplomacy.log: every trade, demand and attitude change.
   68c7638 Autorun summary counts Allied bribes to Stalin and the Allied deals he keeps.
3. a685cee Stalin trades techs with the other AIs again (DLL 7547290). His attitude was not the block; the
   AI-to-AI tech trades were blocked elsewhere in the trade code.
4. 59f6da5 Bigger AI US task forces: 6 transports each (WW2_AI_TF_TRANSPORTS_US), 20 transports kept.
5. 403c425 Beachhead shuttle (WW2_AI_BEACHHEAD_SHIPS = 3, 0 = off): AI nations other than the US and Japan
   keep up to 3 transports that carry the troops a crowded port holds above its capacity to the best own port
   on a landmass with an enemy city, unload and come back. They never load on a land front. AI US forward
   shuttles do the same once the front staging port holds 12 troops or there is none. Japan is left out (its
   opening is scripted). Log: WW2_Transports.log, search "beachhead".
   What to check: troops leave Weipa/Samoa/Hawaii/West Coast stacks, land on New Guinea/Burma/China/Luzon,
   no ship sails back and forth with the same troops, WW2_Loops.log stays empty.
- Earlier build 30 work (see `git log origin/build-29..build-30`, and "Complete List of New Features.txt",
  items marked [needs test]) is also mostly untested in a full game.

## Open bugs and open items
- Idle stacks (the plan Tigran approved on 21 Dec): steps done are fixes 1-4, the log lines, supply gold,
  more mainland shuttles, bigger US task forces and the beachhead shuttle. "3 airlifts" was DROPPED by Tigran
  ("drop 3 airlifts from the plan. the rest is a go"). Nothing else from that plan is left.
- From build 29 (status not re-checked): loop-guard stops (US M3 Stuart in San Francisco, a lone carrier);
  ships and artillery rarely kill by bombardment; Wake: the scripted landing was removed in build 30 to
  "observe what will happen to Wake"; Lend-Lease: America mostly refuses; Japan rarely captures workers;
  airlifts from Omsk and Dinjan are not logged.

## Pending decisions
- Is Tigran happy with build 30 after he plays it? Then decide whether to merge build-30 into main.
- Nothing else is waiting on him in this thread.

## Tigran's rules, in his words
- Builds: "now we need to do local builds and push to github once we are happy with the build"
  (bash tools/build-dll-windows.sh CvGameCoreDLL <out> in Git Bash, about 40 s; LNK4089 is normal).
- Pushes: "we will only push in the end no need to repeat it with every task". Push to the newest
  build-NN branch only.
- Bugs: "Smash those bugs without asking me. They are always a priority." A hang, crash or error stops all
  testing until it is fixed.
- Features: "until we figure out what is causing these loops I need to stop adding any new features ... we
  need to be methodical about this." (acceptance: one clean full game after the fixes, his 15 Dec change).
- Testing: he tests himself; Claude starts no autoruns unless told. "run light autorun" means -Light.
- Decisions: "I really love buttons for decisions (less typing)", "always offer me tap buttons with
  something else option".
- Help: "give me links to download always", "always help me until I figure out".
- Art: "follow Civ style please. you are too 2026 sometimes"; make buttons from the unit's own art;
  "always worry about how anything new will look like in both modes" (Single Unit Graphics on and off).
- Map: "i never edit map via worldbuilder, it was just for demo, for now you do all the edits".
- Nobody founds cities. Say Garrison '41/'44, not machine gun. The basic Worker is called Laborer.
- Never edit Python, the DLL or the map while Civ4 runs (tasklist | grep -i civ4 first): the game reloads
  edited Python and breaks.
- One fix per commit, plain-language message, titles end "(Tigranes)". Keep CRLF (edit with a binary
  read/write Python helper, never sed -i). Keep "Complete List of New Features.txt" current.
- He is not a programmer and does not use PowerShell: short plain answers, cost matters.
