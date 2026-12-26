# Build 33 send-off (25 Dec 2026)

Branch `build-33`, made from build-32 at 7d5c27a. Last game change: 15fe1a9; this note comes on top. Not pushed.
Tigran says when. **Nothing in this build has been tested in the game. It needs a new game.**

## What changed (one commit each; details in "Complete List of New Features.txt")
- Bug 1: the game crashed on Japan's next turn after it refused to surrender (3 of 3 test games with the refusal switch;
  division by zero in the AI city governor). Fixed in the DLL, sha1 93221e5b.
- The fanatic regime after the refusal: research -50% (was -500%, none). Gold still -75%.
- Dud mines now say they are duds. "Laid 0 of 1 mine" was the 20% dud chance, not a bug.
- Green message when your plane destroys a Fort or Radar Station.
- Planes in a jungle Fort lose 10% every turn, so one left there dies on the tenth. Ground units there still heal 12%.
- Allied POWs add no 75 hammers. AI Japan turns a captured Barracks into a POW Barracks.
- French and Thai Great Leaders remove 1 manpower from 4 nearby enemy cities. Tibet is barbarian and has none.
- Forts and Radar Stations give no production. The AI values them as military posts and does not build over them in war.
- Air Transport gives no paradrop at all, to players or the AI (Tigran: "remove paradrop completely"). Paratroopers and
  Seabees keep their own drop. AI Britain moves one unit a turn by air from Horn Island and otherwise relies on its fleet.
- Drafting needs 40% culture. Minsheng Co. replaces the Chinese corporation, culture -20%, founded by a Great Merchant.
- Angkor Wat gives Great Merchant points. Jake's Pedia text explains the carrier liberty.
- Map: TOKYO's tiles, Taedong River, Fort at Munda (AI Japan moves units there, none are free).
- The Indochina coup comes on a random turn from 95 to 105. De Gaulle takes over, every person sees an event with a photo,
  and the Allies give Noumea and Bora Bora to France, also when a person holds them (Tigran: "Yes, always").

## Check first in the game
0. A game with Run Autorun choice 3 goes on past Japan's refusal and the 12 turns of anarchy.
1. The coup: De Gaulle's portrait and name, the event photo, both islands French, Allied units still standing there, no
   PythonErr.log. The log line ends "2 islands returned".
2. TOKYO grows in the first turns. The estimate was about +14 food and -20 commerce.
3. AI Japan has ground units and planes at Munda.
4. AI Japan captures a city with Barracks: it becomes a POW Barracks.
5. AI Britain still reinforces New Guinea without paradrops.
6. A plane in a jungle Fort loses 10% a turn; a Fort kill shows green.
7. The older checks in build-32-send-off.md still stand.

## Open bugs
- None found in this build's own work. From build 32: America's Guadalcanal fleet staying in port has a fix nobody has seen work.
- The base game's strategy text for Angkor Wat may still speak of Great Prophets.

## Decisions waiting for Tigran
- Worker costs, nothing changed. Now: Laborer 120, Indian Fast Worker 150, Seabees 150, Korean Laborers 80. They can put up
  Airport 250, Fortifications 100, Bunker 100, Harbor 80. Suggested: Laborer 200, Indian and Seabees 250, Korean 150.
- Gifts of many copies, nothing built. Extra copies only help a receiver whose corporation uses that resource. A Shift-click
  in the trade screen is believed impossible (closed engine). A separate "gift N copies" window of our own is possible.
- The open questions in build-32-send-off.md, except Noumea and Bora Bora.

## Left for the end of the build
- autorun-db was not updated: recent games in games.csv, make_results.py, and parsemap.py for the changed map.
- Cities on a resource, same four as before: TOKYO, Los Angeles and Las Vegas (Music), Ternate (Spices).

Tigran's rules are at the end of build-32-send-off.md. They all still hold.
