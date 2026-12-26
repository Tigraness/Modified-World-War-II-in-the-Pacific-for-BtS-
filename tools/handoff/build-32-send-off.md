# Build 32 send-off note (Friday 25 Dec 2026)

For whoever continues: Claude Duet's cloud threads, or a new session on Tigran's PC. Read CLAUDE.md, MEMORY.md and
this note.

## Where things stand
- Branch build-32, pushed 25 Dec 2026 on Tigran's word ("validate my changes, push the build , write a send off note with
  my undone requests and say goodbye for now"). This note is its last commit; the commit before it holds Tigran's own edits.
- Installed DLL = Assets/CvGameCoreDLL.dll, sha1 d3448de4, built on Tigran's PC in bbb9ebc with 0 errors. The source has not
  changed since, so DLL and source match. Nothing is waiting for a DLL build.
- Older saves may not load with this DLL. Start a new game.
- main is old and untouched. Build 33, the pre-release, was planned for Friday 25 Dec, 9 pm EST; there is no build-33 branch.
- Cloud threads push straight to build-32, without pull requests, since 24 Dec. In: PR 73 (Petain's civics), PR 78 (French
  Great Leader), PR 9 (early helicopters); these can be closed if GitHub still shows them open. Out on purpose:
  PR 1 (bombing rules) and PR 10 (Anti-Tank Infantry).
- Untracked on purpose, never commit: "WWII in the Pacific+.ini.bak" and tools/autorun/reports/.

## Undone requests, in Tigran's words (no work was started on any of them)
1. 24 Dec: "make a simple edit to Run Autorun exe in [the mod folder]: instead of typing NEW let me just hit enter, hitting
   enter for choosing save replaced with SELF"
2. 24 Dec, with a photo (20261224_194543.webp, in the project chat): "That 43rd group was parked on jungle fort for many turns
   now but health doesn't decay much. Make sure pilots suffer from malaria at the same rate as land units please"
   - PR 42 was meant to give planes in jungle Forts -10% a turn, while a Fort heals 12% if the unit did not move or fly.
     That healing is a possible cause, not a checked one.
3. 25 Dec: "Make changes to Bright Moon event. (1) Make it random instead, so that nobody can exploit it: it can fire anytime
   5 turns before and after the current day. (2) Create proper event with photo to be seen by any human player talking about
   french refusal to surrender American pilots and Japanese coup de eta. The single radio choice reads: something to the
   effect vichy time is over free France is on the rise. (3) Leoreth's mod has dynamic leader feature, apply it for French
   Indochina getting new leader De Gaulle from 1939 mod with new personality and traits and attitudes across the world. (4)
   Allies will return to "French Indochina" her pacific possessions."
   - It now fires on turn 100: WW2_VICHY_BREAK_TURN, Assets/Python/WW2Vichy.py.
   - Part 4 touches an earlier choice, that Noumea and Bora Bora stay Allied.

## Tigran's own edits of 24 and 25 December (kept as they were)
- The 4 Hoheishidan (Depot) goes from Sendai into Padang (29,42) on turn 23, AI Japan only, and is an Immobile Garrison. There is
  no condition: it lands even if Medan has not fallen, so Padang should fall on turn 23 in every AI Japan game, and the older
  Padang push from Medan then has little left to do.
- Padang's culture is 1000 again (a cloud edit had made it 100 on 24 Dec).
- Factories and Shale Plants for Harbin, Hsinking and Formosa, a Shale Plant for Mukden, Hydro Plants for Mukden and Pyongyang.
- Rice and Farm removed at 24,60 and 25,61 (Burma).
- The Soviet color is light orange (was dark red). The Netherlands are dark orange; check that the two are easy to tell apart.

## What was checked on 25 Dec
- All 74 XML files parse. The map has all 19890 plots, none twice, every block is closed, and the building, unit and
  promotion names in it exist. Line endings are unchanged.
- 14 of 19 Python files pass a syntax check. The other 5 are Python 2 files that Python 3 cannot check: CvWWIIEventManager,
  WW2Surrender, CvRandomEventInterface, CvInfoScreen, CvWorldBuilderScreen. The game loaded the mod with them on 25 Dec at
  8:52 pm and PythonErr.log stayed empty. That game was seen at turn 112, so it does not prove the turn 23 landing.
- Cities on a resource: TOKYO, Los Angeles and Las Vegas (Music), and Ternate (Spices, "Ternate is spice island").

## In the build, NOT known to be tested in the game (new game, check these first)
1. Japan's defeat (PR 79): Japan becomes a vassal, the Allies get its technology, the Missouri event, then MacArthur in TOKYO.
2. Operation Bright Moon, turn 100: only Hanoi gets the Japanese units beside the city; in Hue, Saigon, Phnom-Penh and Vientiane
   they land inside and push the French out.
3. Garrisons inside Dutch cities, AI Japan only: Hanoi's into Banjarmasin (43,39) and Pontianak (39,42) from turn 23 once Japan
   holds Balikpapan (46,43); Phnom-Penh's into Sibu (41,45) and Kudat (45,48) from turn 22 once Japan holds them.
4. Artillery and Mobile Artillery cannot capture cities. A captured city with a POW Barracks gives a free Laborer.
5. AI America, Britain and the Netherlands research Total Mobilization first; America stays on Drafted Army.
6. Vichy France: Petain keeps his civics while Japan's vassal, Pegase in Saigon, movable Garrisons, French Great Leader,
   Asian-looking Laborers, the French Salon.
7. First-turn civics are free for humans only; no gold rush in a city cut off from its capital; the second Malaya landing.
8. Map: Formosa's Copper under the Fort, poorer Dutch Borneo, Qiqihar, Kengtung, Vientiane, Niigata, Yushu at (25,75).
9. Look: bunker Forts, new tank models and sizes, icons, the atomic bomber's animation, Japan's opening strike on PEARL
   HARBOR.
10. The older checks, with the log lines to look for, are in build-32-dll-todo.md.

## Open bugs
- Malaria for planes in jungle Forts looks too weak (undone request 2).
- America's Guadalcanal fleet stayed in port in Tigran's game of 23 Dec. The fix is in, but nobody has seen it leave yet: check
  WW2_TaskForce.log for "still in port" lines.

## Open questions for Tigran
- Is (46,43) the right tile for Balikpapan?
- Undone request 3, part 4: do Noumea and Bora Bora go back to France after all?
- Left from build 31: is Doolittle's 75-25 per plane or for the whole raid? Midway "needs to be 50-50" and has not been
  measured since the Truk rally.

## Left for the end of the build
- autorun-db was not updated: recent games in games.csv, make_results.py, and parsemap.py for the changed map.

## Tigran's rules (full list in build-30-send-off.md and in memory)
- "we only push in the end of the build so please dont ask this again and dont repeat nothing is pushed everytime"
- "no more test games until i say so"
- "No we have no signs as a rule."
- "(and always warn me if city is sitting on resource)"
- "Workers are an umbrella term": all five land worker units. The basic one is the Laborer.
- "no new cheating for AI and keep 16 transport cap" (America's cap is 20 since build 30).
- Victory cities in ALL CAPS in messages, events, quests, choices and help; the Civilopedia keeps normal case.
- They are low on credits: keep work lean, and answers short and plain, bugs first.
- Never edit Python, XML, the DLL or the map while Civ4 runs (tasklist | grep -ic civ4 must be 0). Don't close their game.
- One fix per commit, titles end "(Tigranes)". Keep CRLF, never sed -i. Keep "Complete List of New Features.txt" current.
