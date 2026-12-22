# Build 31 send-off note (Tuesday 22 Dec 2026)

For the session that continues with Midway and the Japanese surrender. Read CLAUDE.md, MEMORY.md and this note.

## Where things stand
- Branch build-31, pushed 22 Dec 2026 on Tigran's word ("Just finish everything on the list, update database,
  push to GitHub and say goodbye with send off note"). This note is its last commit; e79a1bb is the last code commit.
- Installed DLL = Assets/CvGameCoreDLL.dll from e79a1bb, built on Tigran's PC, 0 errors 0 warnings.
- main is untouched since build 29. No pull request was made.
- The AI Allies win on their own: 4 domination victories on 22 Dec, on turns 149, 140, 144 and 125. The best run
  (1012) won in late March 1946. Before build 31 there was one, on turn 210.
- Database: branch autorun-db, builds/build-31.md, games.csv, trends.md. Raw logs stay in the run folders.
- Untracked on purpose, never commit: "WWII in the Pacific+.ini.bak" and tools/autorun/reports/.

## In the DLL, NOT tested in the game (check these first)
1. 34221e5 Truk rally: the Kido Butai gathers at Truk (78,49), makes no trip south, and sails for Midway from turn 32.
   Fast transports go to Truk straight after their opening landing; Yamato joins there. Check that they all
   arrive, that Singapore and Batavia still surrender on time without the fleet, and that nothing loops.
2. fcb8663 Siam holding Myitkyina on turn 86 is a Japanese win; Nationalist China holding it is an Allied win.
3. 788f67f Chiang's favorite civic is Drafted Army. Trade-off: China loses Guerrilla War's free units.
4. e79a1bb China's Burma army: up to 9 existing units around Kunming get historical names and march on Myitkyina from
   turn 56 with 2 guns. The 200th Division is the tank at Nanning, the sole motorized division. Log line in
   PythonDbg.log: "joins China's Burma army". Check that China's own front does not collapse without them.
   Stilwell stays with them, never builds an academy and never goes to India.
5. a9d400f AI Japan's opening draftees no longer get stuck: not checked in a game.
- Tested only to turn 42, in the last 4 short games: f800a39 (all of Burma to Japan, Myitkyina surrendered on turn 24
  in 4 of 4; the later fight for the Ledo Road is untested) and f236aaa (Doolittle can fail; it succeeded in 4 of 4).

## Midway (for the next session)
- Tigran: "needs to be 50-50"; "even 40-60 is fine but not 80-20 of course".
- Results at turn 40: long games Japan 11, America 2. 23 short tests while tuning: America 20, Japan 3. The last 4,
  on one DLL (runs 1314 to 1329): Japan 3, America 1. That is too few to call it balanced.
- The Truk rally came AFTER all of these. Measure again before tuning.
- Settings (Assets/XML/GlobalDefinesAlt.xml), value now:
  - WW2_AI_MIDWAY_MAGIC_TURN 29: US reinforces if Magic comes by this turn. 28 helps Japan, 30 or more helps
    America, 33 is always, 0 is off. Easiest one to turn.
  - WW2_AI_MIDWAY_MAGIC_UNITS 3: how many strong US units go there.
  - WW2_AI_MIDWAY_JAPAN_TROOPS 5 and _TROOPS_TURN 28: Japan's landing troops at Truk.
  - WW2_AI_KIDO_BUTAI_TRANSPORTS 5, _MIDWAY_WAIT 2, _MIDWAY_WAIT_TROOPS 2, _MIDWAY_TRANSPORT_RANGE 45,
    _MIDWAY_SAIL_TURN 32.
- Fast test: Start-Autorun.ps1 -NewGame to turn 42, about 5 minutes a game.

## Japanese surrender (for the next session)
- Target: about mid 1946 (turn 130), not in every game. So far the finished games ended by domination, not surrender.
- Rules: Assets/Python/WW2Surrender.py. The cities Japan must lose are in SURRENDER_CITIES (same list as
  WW2_AI_SURRENDER_CITIES), and it may have at most 5 carriers and battleships (SURRENDER_MAX_SHIPS). Keep
  the two copies the same. A log line says what still stands between Japan and surrender.
- Limits: "no new cheating for AI and keep 16 transport cap".

## Open questions for Tigran
- Doolittle: 75-25 is per plane, so the whole raid (4 B-25s) still fails only about 1 time in 250. For 75-25 on
  the whole raid each plane must be stopped about 71% of the time. Which one did they mean?
- Vancouver's Air Transport, Naval Air Stations counted as big ships, and atomic bombs on fleets outside the home
  islands: keep as they are or change?
- Asama and Tatsuta as submarine bait on turn 22: only an idea.
- Merge build-31 into main once they have played it?

## Later, not now
- Weekly calendar: TABLED. The map stays as is.
- Chindits as the "British MacArthur": future idea only.
- Small wording leftover: the message when the Myitkyina quest ends names the holder's nation, not the winning side.

## Tigran's rules (full list in build-30-send-off.md and in memory)
- Bugs first, fixed without asking. Decisions on tap buttons. Short plain answers.
- No games unless they say so; full games only at night.
- Never edit Python, the DLL or the map while Civ4 runs (tasklist | grep -ic civ4 must be 0).
- One fix per commit, titles end "(Tigranes)". Keep CRLF, never sed -i. Keep "Complete List of New Features.txt" current.
- Fetch before touching autorun-db: cloud sessions write to it too (it was 22 commits ahead of the PC on 22 Dec).
