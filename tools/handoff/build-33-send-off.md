# Build 33 send-off (25 Dec 2026)

Branch `build-33`, made from build-32 at 7d5c27a. Last game change: 749eac0; only notes and reference files come after it.
Pushed to GitHub on 25 Dec 2026, on Tigran's words "I think build 33 is ready. Prepare transition to cloud build 34", and closed the same day: "BUild 33 is now histor!".
**Build 33 is frozen. Nothing more goes on it, bug fixes included; everything new goes on `build-34`.**
DLL in the build and on Tigran's PC: sha1 f5fb8869268e5e339c2cd1d1b173e5b148025fe1 (built from e2525e4, 0 errors).
**Nothing in this build has been tested in the game. It needs a new game.** The XML parses and the DLL compiles, no more.

## For Claude Duet's cloud threads: build 34
First steps, in this order:
1. `git fetch origin build-33`, then `git checkout -b build-34 origin/build-33`. Nobody has made `build-34` yet.
2. Check that `sha1sum Assets/CvGameCoreDLL.dll` gives the sha1 above.
3. Ask Tigran how their first build 33 game went (the list "Check first in the game" below). Bugs come before new requests.
4. There is no list of build 34 requests yet. The open questions are under "Decisions waiting for Tigran"; ask, don't guess.
5. When the first build 34 commit is made, start `tools/handoff/build-34-send-off.md` and keep it current.

How it works:
- Build 34 is made in the cloud, on a new branch `build-34` from `build-33`. Tigran only pulls with TortoiseGit and plays.
- Read CLAUDE.md, this note, then what the task needs. Project memory on the PC is not visible in the cloud; the rules that matter
  are at the end of this note.
- The cloud builds the DLL: `tools/setup-wine.sh`, `tools/setup-toolchain.sh`, then `tools/build-dll.sh`. See `docs/dll.md`. The
  toolkit is saved in ~/civ4sdk; if it is not there, the script downloads it again. Commit the DLL with its source and
  write its sha1 in the build 34 note.
- The cloud cannot see the PC. Whether Civ4 is running, the game's logs and the saves must come from Tigran. Ask them to close
  the game before they pull.
- Never commit: `WWII in the Pacific+.ini.bak` and `tools/autorun/reports/`. Never touch `main`. PRs 1 (bombing rules) and 10
  (Anti-Tank Infantry) are left out on purpose.

## What changed (one commit each; details in "Complete List of New Features.txt")
- Bug 1: the game crashed on Japan's next turn after it refused to surrender (3 of 4 test games with the refusal switch;
  division by zero in the AI city governor). Fixed in the DLL.
- Japan starts at medium difficulty (Captain) again; it was the highest since 18 Dec 2026.
- Workers cost more, in game prices: Laborer 200 (was 144), Fast Worker and Seabees 250 (was 180), Korean Laborers 149 (was 96). XML: 167, 209, 125.
- Gift window: Shift+click a computer nation in the score list (Ctrl+Shift+click a person), choose the resource and how many.
  Any resource, any number: corporations do not matter in this window ("override corporation use"). A person is asked first.
  **Check in the game:** that it opens from the score list, that 10 copies make 10 deals, and that a person gets the question.
- The same window takes resources ("I also need what should we take from"): its first button turns it around. An AI nation decides
  by the game's rules for a request for help and then gives nothing more for a while. **Check in the game:** taking from an AI
  nation, and that a person is asked.
- Shift+click on a resource in the trade screen is wired to the give side, but the closed engine may ignore it or show it late.
- The fanatic regime after the refusal: research -50% (was -500%, none). Gold still -75%.
- Dud mines now say they are duds. "Laid 0 of 1 mine" was the 20% dud chance, not a bug.
- Green message when your plane destroys a Fort or Radar Station.
- Planes in a jungle Fort lose 10% every turn, so one left there dies on the tenth. Ground units there still heal 12%.
- Allied POWs add no 75 hammers. AI Japan turns a captured Barracks into a POW Barracks.
- French and Thai Great Leaders remove 1 manpower from 4 nearby enemy cities. Tibet is barbarian and has none.
- Forts and Radar Stations give no production. The AI values them as military posts and does not build over them in war.
- Fort rules, 25 Dec 2026: jungle and forest give 25% defense everywhere (was 50%); a Fort's 25% always adds to trees and hills
  (up to 75%). A Fort's building time follows its defense only: open ground normal, jungle, forest or hill +25%, forested hill
  +50%; the jungle, desert and tundra times no longer apply to Forts. A Fort holds 8 land fighting units free, then 2 gold a
  turn for each one over that, as in cities. **Check in the game:** the percent and turns on the Fort button, the defense shown
  on a Fort tile in jungle, and the F2 supply line.
- Jungle stands on the Forts at Munda (83,35), in northern Bougainville (81,38) and north of Rabaul (78,40), 25 Dec 2026. Planes
  catch malaria there, so AI Japan sends its Garrison to Munda but no fighters while the jungle stands (Python,
  `ww2MundaFighters`).
- Air Transport gives no paradrop at all, to players or the AI (Tigran: "remove paradrop completely"). Paratroopers and
  Seabees keep their own drop. AI Britain moves one unit a turn by air from Horn Island and otherwise relies on its fleet.
- Drafting needs 40% culture. Minsheng Co. replaces the Chinese corporation, culture -20%, founded by a Great Merchant.
- Angkor Wat gives Great Merchant points. Jake's Pedia text explains the carrier liberty.
- Map: Taedong River, Fort at Munda (AI Japan moves a Garrison there, nothing is free).
- The Indochina coup comes on a random turn from 95 to 105. De Gaulle takes over, every person sees an event with a photo,
  and the Allies give Noumea and Bora Bora to France, also when a person holds them (Tigran: "Yes, always").

## Check first in the game
0. A game with Run Autorun choice 3 goes on past Japan's refusal and the 12 turns of anarchy.
1. The coup: De Gaulle's portrait and name, the event photo, both islands French, Allied units still standing there, no
   PythonErr.log. The log line ends "2 islands returned".
2. TOKYO works the Fish at (65,80), from Niigata, and at (65,76), from Osaka, from the first turn and does not starve. With the
   first alone the game showed -3 food at size 22; with both the estimate is about +4. Look at Osaka's food too.
   Japan can sign open borders with Thailand and French Indochina, and trade routes appear. Their units may then enter Japan.
3. AI Japan has a Garrison at Munda after it takes Rabaul or GUADALCANAL, and it stays healthy in the jungle. No planes there now.
4. AI Japan captures a city with Barracks: it becomes a POW Barracks.
5. AI Britain still reinforces New Guinea without paradrops.
6. A plane in a jungle Fort loses 10% a turn; a Fort kill shows green.
7. The older checks in build-32-send-off.md still stand.

## Build 33 requests
| Request, in Tigran's words | State |
|---|---|
| a. Munda: "We need to get a fort there and ensure AI Japan presence both ground and air." | ground done; the air part is off since the Fort stands in jungle |
| b. "Tokyo is starving in the start. Rearrange the tiles." | tiles rearranged, then put back on Tigran's word; TOKYO takes one Fish from Niigata and one from Osaka instead (Python, `ww2TokyoFish`) |
| c. "Add Taedong River for me (couple of tiles)" | done |
| d. Destroyed Radar Station message "must be in green"; "laid 0 of 1 mine" | done; the mine was a 20% dud |
| e. "For AI Japan only: if they capture a city with a Barrack in it they turn it into POW Barracks"; no 75 hammers from Allied POW | done |
| f. "I am also thinking about increasing the cost of worker units across the board" | done ("No do both before 34") |
| g. "Cancel hammer yields from forts and radar stations"; teach the AI their military value | done |
| h. Jake's Pedia: never flew from carriers | done |
| i. "if I click on wheat while holding Shift a little window must appear asking how many" | done from the score list; in the trade screen itself unproven |
| j. "Rename Chinese corporation to Minsheng Co. and nerf culture part of the yield by 20%" | done |
| k. "Great Leaders of France, Thailand, Tibet remove 1 religion (manpower) from 4 nearby cities" | done; Tibet has none |
| l. "Phnom Penh's wonder now produces Great Merchant points" | done |
| m. "Halve the paradrop range of Air Transport", then "remove paradrop completely"; "double culture share required to make drafts" | done |
| From build 32: Run Autorun with Enter and SELF; malaria for planes; Bright Moon, all 4 parts | done |
| "Add it as bug 1" (games ending on turn 112); "Let's just half research", "Not virtual zero" | done |
| Fort defense, building time and supply gold; "Forts are excluded from Jungle 16 turn rules" | done |
| "place jungle on these 3 tiles with forts" | done |

## Open bugs
- None found in this build's own work. From build 32: America's Guadalcanal fleet staying in port has a fix nobody has seen work.
- The PC has a crash dump of 23 Dec (0xc0000005 at 0x79365e, inside the game's own exe). Not investigated.
- The base game's strategy text for Angkor Wat may still speak of Great Prophets.

## Decisions waiting for Tigran
- Munda: jungle on the Fort, or fighters there? It cannot have both while planes catch malaria.
- Research after the refusal: -50% is added to a city's other bonuses, so a city with a University loses less than half. Exactly
  half in every city needs a small DLL change. Offered, not answered.
- Is (46,43) the right tile for Balikpapan?
- Is Doolittle's 75-25 per plane or for the whole raid?
- Midway "needs to be 50-50". In 7 long build 32 games Japan held it on T42 in 2. Tune it or leave it?

## Database and map
- `autorun-db` has the 4 long games of 24 and 25 Dec and the build 33 map tables. No build 33 game exists yet.
- Cities on a resource, same four as before: TOKYO, Los Angeles and Las Vegas (Music), Ternate (Spices).

## Tigran's rules
- "we only push in the end of the build so please dont ask this again and dont repeat nothing is pushed everytime"
- "no more test games until i say so"
- "No we have no signs as a rule."
- "(and always warn me if city is sitting on resource)"
- "Workers are an umbrella term": all five land worker units. The basic one is the Laborer.
- "no new cheating for AI and keep 16 transport cap" (America's cap is 20 since build 30).
- Victory cities in ALL CAPS in messages, events, quests, choices and help; the Civilopedia keeps normal case.
- They are low on credits: keep work lean, and answers short and plain, bugs first. Offer choices as buttons.
- Warn them when something is taxing on the DLL or could loop forever.
- Never edit Python, XML, the DLL or the map in the mod folder while Civ4 runs. Don't close their game.
- One fix per commit, titles end "(Tigranes)". Keep CRLF, never sed -i. Keep "Complete List of New Features.txt" and the
  Civilopedia current.
- Older rules: the end of build-30-send-off.md.
