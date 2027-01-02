# Build 36 send-off (2 Jan 2027), for Claude Duet and the cloud build 37

Build 36 is closed and frozen. Tigran, 1 Jan 2027: "This will be the last build 36 feature. Push everything, create send off note
for Duet for cloud build 37 and wave goodbye for tonight."

- Branch `build-36`. Top commit: this note's own commit, right after 9f2cf97a (the last commit with code). Start `build-37` from it.
- DLL in the build: sha1 f0b0fc720faa13a88cfc414fc71a85bd591a03c1, 5685248 bytes, compiled on Tigran's PC (0 errors, 0 warnings).
- **Older saves do not load. Every check below needs a new game** (new unit, building and company types).
- Map: 198 cities (Papeete and Launceston are new). `main` was left alone.
- Full description of every rule: `Complete List of New Features.txt`. Game results: branch `autorun-db`, `RESULTS.md` and
  `builds/build-36.md` (16 games; the last two are there only once `autorun-db` is pushed).

## Added after the first push (9697fba7)
- The scoreboard fix: the mod's main screen and technology screen are loaded at last, the bar takes clicks and is see-through, and the
  Western Allies have a summed line (4e007681, 649f1c28, 3803016b).
- The Corporation Advisor with all eight companies (64eb96d3). Papeete's Bank and the Cow in Tasmania (086d28f9).
- The bank and Rice redesign (b96f0e1b, 9d3d2df9, 9266e0ea), then Silver and the Gold for Rice rate (9f2cf97a).
- **Played by nobody:** Silver for the bank and France's Gold for Rice rate. The see-through bar was never confirmed on screen.
  The bank and Rice redesign ran in one computer game (T22 to T115, no Python errors), but Tigran has not played it.

## Merged last, and not confirmed by Tigran
Compiled, text and XML checks passed, installed on his PC on 1 Jan. None of this was seen in the game.

| Commit | What | Look at first |
|---|---|---|
| e8d90792 | Run Autorun choice 3 stops after its game | the window closes by itself and no second game starts |
| e0e70d6b | Gift planes keep to the city's plane limit | PythonDbg.log "plane limit"; `import CvRandomEventInterface as P; P.ww2TestLendLease(3)`, choose the fighter: it lands in a city with room and the message names it; Phnom-Penh keeps its 8 planes on turn 23 |
| 4d518f0d, 4e007681 | Scoreboard by power, Axis and Allies bar. 4e007681 moved CvMainInterface.py and CvTechChooser.py to Assets/Python/Screens: before it the game loaded the stock files, so nothing in our two files had ever run | Python console: `import CvMainInterface; print hasattr(CvMainInterface, "WW2ScoreBar")` and `import CvTechChooser; print hasattr(CvTechChooser, "WW2TechIcons")` both say True; also new on screen: radiation signs in the city screen, manpower flag on Encourage Emigration, rule icons on technology cards; bar reads Axis (8), Allies (12) and is filled end to end; clicking a side walks through its cities; the bar hides with the interface; PythonErr.log empty |
| 9beceb2f | Free building window (Interventionism) closes, and waits out a revolt | take a city, wait out the resistance, pick a building: window closes, building is there |
| bd3150ad | Great Vietnamese Famine; pay 4000 (Bengal) or 2000 (Vietnam) gold to avert a famine | human Britain from turn 54 with Japan in RANGOON and Mandalay, human Japan on turn 90: two choices, the second gray without the gold; PythonDbg.log "Vietnamese famine", and "health +" when it ends |
| e01a9e6a | German raiders as disguised cruisers, HMAS Sydney, Landing Ship | Kormoran 40,18 and Sydney 41,17; odds about 76%; WW2_Raiders.log; a sunk computer raider comes back in TOKYO, a human one does not; Transport and Landing Ship have swapped looks |
| a47e5848 | Tahiti (Papeete, Makatea), northern Tasmania, Sparrow Force | both cities work their sea resource; Commonwealth gets Makatea's phosphate; mines can be laid in Bass Strait; Koepang keeps Sparrow Force; Papeete turns French at Bright Moon |
| 086d28f9 | Papeete: Bank instead of Barracks; a Cow without a Pasture at (72,0) in Tasmania | new game only; the Bank is in the Papeete city screen, the Cow west of Launceston |
| 74ceb4c2 | Banque de l'Indochine, headquarters in Saigon | eight company symbols fit in the city screen; what it uses and pays was changed by b96f0e1b and 9f2cf97a below; size of the building in Saigon |
| 64eb96d3 | Corporation Advisor: eight companies, oldest first, with founding years | first column Vickers-Armstrongs 1828, last Minsheng 1925, nothing overlaps; pointing at a symbol names that company; the French executive Edouard Hentsch stands in Saigon from the start |
| 649f1c28 | The bar can be clicked; Western Allies line in the scoreboard | each click on red or blue, or on a word, moves the map to that side's next victory city (if not, read the "WW2 bar click" lines in PythonDbg.log); America, the Commonwealth and the Netherlands are indented under their sum |
| 3803016b | The red and blue of the bar are see-through, at 0.6 | the map shows through both colors and the words stay readable; change BAR_ALPHA in WW2ScoreBar.py if not |
| b96f0e1b | The Banque de l'Indochine takes gold and makes one Rice for each working branch; its rival is Kawasaki, not Mitsubishi | Petain's trade window shows more Rice than his fields give |
| 9d3d2df9 | Imperialistic: every copy of Rice gives 1 health in connected cities, the extra food on tiles with 3 food is gone | the health line of TOKYO says "+N from Rice (Imperialistic)"; change WW2_IMPERIALIST_RICE_HEALTH if it is too weak or too strong |
| 9266e0ea | The log has one "WW2 rice" line a turn for Imperialistic nations and Vichy France | the lines are in PythonDbg.log |
| 9f2cf97a | The bank takes Silver too; a computer France with Saigon always gives one Rice for one Gold unless at war | as Japan, offer Petain one Gold for one Rice: he accepts at once; for Silver or coins he gives his normal answer |
| 708cea62 | Phosphate replaces Marble | farms need it (gray button with "Requires Phosphate" for Communist China); Granary asks for it, Monument asks for nothing |

## Earlier build 36 work nobody has confirmed in the game
The autoruns ran without errors with most of it in, but that does not prove these:
- Combat: artillery bombarding land and sea, and the AI's guns firing at ships; midget submarines losing to destroyers; radiation for
  planes; pillaging anywhere; Armored Truck passengers; crew animation.
- V-J Day and after: the changed V-J rules, Repats, Detention Camps, camps feeding corporations, the global IJA camp message, POW
  counts, independence after a win, MacArthur as Japan's leader and his relations, Soviet technologies after V-J, switching to
  PRC or KMT, victory window buttons, the "Play Chinese Civil War Instead" box and its C key, the civil war autorun.
- Civics and economy: Interventionism, Communism (food, hammers, draft anger), Chiang's and Mao's civics, Hirohito's Harbor and
  Lighthouse bonus, workers without the Harbor button, Stalin's half price, corporate prices, Minsheng, Sakhalin oil, Taj Mahal and inflation.
- Screens: leader traits and the Leader Traits page, technology tree, Military Lab, Temple, Monument link, Guerrilla War hover
  text, Reset Weights button, new flags.
- Map and roads: Fort spacing, railroads, Fort Hertz and Kengtung roads, Burma river, Gobi link, WW2_Routes.log.
- Seen in logs only: CALCUTTA went to India on T159 in two games; the Allies won the Myitkyina quest once; the surrender rule and
  Japan's refusal both worked.

## The two games of 1 Jan
- Japan surrendered T119 (a71ebe2a, before the bank and Rice rules) and T115 (338913a3, with them).
- With the new rules Japan made 11% less production on average from T22 to T60, then about the same from T62 to T112, with 6% more
  population and 10% more commerce. One game each, so this may be chance.
- Midway stayed American in both: now 0 of 16 for Japan.

## What the 14 games before them say (none has the nine commits of 1 Jan)
- All 8 normal games of 29 to 31 Dec ended in a Japanese surrender, T114 to T134. One of them (T114) ran while a single bomb was enough.
- **Midway: Japan took it in 0 of 14.** His target is that America holds it in about 60%. This is the clearest balance problem.
- Mao has never won the civil war: wiped out in 2 of the 4 games played on after the surrender. Chiang won one (T173).
- Singapore surrendered T27 in 14 of 14. MANILA fell in 13 of 14 and came back T69 to T94 in the newest 11.
- No Python errors and no crash in the newest 11 games.

## Open bugs and loose ends
- `CvPlayerAI::AI_executiveValue`: the old loop over rivals adds the company's own cities again instead of the rival's. Left alone
  on purpose: fixing it makes every AI spread Ford much more. The bank counts correctly.
- Phosphate still has the white marble blocks as its model and icon.
- Civilopedia has no text yet for CALCUTTA's handover and independence; foreign units stay on CALCUTTA's land when victory comes after it.
- Richelieu sits idle under France.
- Six Fort pairs on the map are closer than the new spacing rule. They stay; the rule is for new Forts.
- Not investigated: a game crash dump of 23 Dec (0xc0000005 at 0x79365e, in the game's own exe).

## Open questions
- Do clicks on the bar move the map now? 649f1c28 should fix it; nobody has confirmed it. If not, read "WW2 bar click" in PythonDbg.log.
- BANGKOK's branch of the bank is closed while Thailand has Police State. Nobody has decided whether it should work.
- Is Japan's slower start wanted? It lost the extra food on tiles with 3 food and gets health from Rice instead.

## Waiting for Tigran
- Free Drill I for Hirohito's ships: waits for his "go".
- Teaching computer Mao to build artillery: an idea, not approved.
- 200 cities: only an idea. "those 2 cities will come to me naturally one day :)" Do not add any.
- Decided, do not ask again: no phosphate for Mao, the exact power number on the scoreboard, 198 cities, the Bengal famine ends as in
  history, the raider keeps strength 16 even though that is a little hard on destroyers, and a sunk computer raider returns at
  its old ocean spot (0,0) when Japan does not hold TOKYO.
- Idea lists: https://claude.ai/artifact/2SfqiW33Kx6B7PxQE6KJy4 (Build 36 ideas) and
  https://claude.ai/artifact/7Qh42s1EugwjXF9mA6wgK5 (comparison).

## His rules, in his words
- "Don't install big things like this without approval."
- "My philosophy is to minimize scripting"
- "always push back when i forget the rules": quote his earlier rule and ask before building against it.
- On lone battleships and carriers: "sometimes it is historical to take risks, just reduce this cases"; "its ok to leave the port
  solo attack and go back to protected port. staying alone in open sea is bad most of the time".
- On American Caesar: "He can be in sea but only with Task Force with Liberty Ships and GIs. Never alone. I am also ok with late bomb."
  So do not speed up America's bomb. (Liberty Ships are now called Landing Ships.)
- "thumbs up means yes thumbs down now to save me re-read"
- He prefers "camps" to "barracks" and did not like the swapped colors. Turning Barracks into camps is for computer Japan only.
- On submarines: "the flanking damage from surviving submarine to ships like carriers and transports in large strong stacks are
  much more consequential because the damage leaks rule". Keep this in mind for the Civilopedia.
- No autoruns or new investigations unless he asks. The rest is in CLAUDE.md.

## How to work on build 37
- Compile in the cloud as for builds 34 and 35: see "How this build is made" in build-34-send-off.md, and docs/dll.md.
- New units go in their logical place, never at the end; UNIT_WORKER stays first and UNIT_MACARTHUR last. Edit files on bytes and keep CRLF.
- Patches from several threads collided in `Complete List of New Features.txt` and in the import lines of the Python files. Keep both sides.
- After each game: games.csv, `make_results.py` (the win turn now comes from the result text, as games run on after the surrender), then the notes.
