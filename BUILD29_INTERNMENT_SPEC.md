# Build 29 item 2: POW scale recheck and the Internment event (19 Dec 2026)

Prepared in the cloud for Tigran's PC session "Build 29". No mod code written.

**Tigran's picks (19 Dec 03:53Z): photo 1 (Tanforan horse stall), Java 8 POWs, the event fires in every game (human or AI Japan).**
Art in git: branch claude/internment-art, Assets/Art/Events/Internment.dds.

## 1. POW figures (1 POW = 10,000 prisoners)

| Surrender | Figure checked | Source | POWs |
|---|---|---|---|
| Singapore, 15 Feb 1942 | about 80,000 (Australian official history: nearly 85,000) British, Indian, Australian, local. The 130,000 often quoted is the whole Malaya campaign. | Wigmore 1957 p.382 via Wikipedia "Fall of Singapore"; AWM blog "1942 fall of Singapore" | 8 (holds) |
| Bataan, 9 Apr 1942 | about 76,000: 64,000 Filipino + 12,000 US (Britannica: 66,000 + 10,000). Army.mil says "almost 80,000". | Wikipedia "Battle of Bataan" and its refs; army.mil article 179370 | 8 (holds) |
| Java, 8-12 Mar 1942 | OFF. Japanese count of prisoners on Java: 82,618 (KNIL 66,219, British 10,626, Australian 4,890, US 883). The "42,000 KNIL" is the European KNIL and navy men kept in camps across the whole NEI; Japan freed most of about 25,000 Indonesian KNIL soldiers soon after. Ter Poorten broadcast the surrender on 8 Mar; Allied commanders signed at Bandung on 12 Mar. | War History Office, Natl Defense College of Japan, "The Invasion of the Dutch East Indies" (Leiden UP 2015) p.568, via Wikipedia "Battle of Java (1942)"; Indische Kamparchieven "About the camps" | 8 if counted at the surrender, like Singapore and Bataan (whose Filipino and Indian soldiers were also partly released later); 5 only if counting men kept |
| Corregidor, 6 May 1942 | 11,000 (Japanese claim 12,495) | Wikipedia "Battle of Corregidor" | 1 (no script, as planned) |
| Hong Kong, 25 Dec 1941 | 10,947 (Japanese statement Feb 1942: British 5,072, Indian 3,829, Canadian 1,689, others 357) | Wikipedia "Battle of Hong Kong" | 1 (no script, as planned) |

DECIDED: Java 5 -> 8 (the Java script stays AI Japan only, as it is).

## 2. Turn of 19 Feb 1942 = turn 27 (Late February 1942)

CALENDAR_MONTHS with 24 MonthInfos (Early/Late per month), START_YEAR 1941: turn = (year-1941)*24 + (month-1)*2 + (0 for 1st-15th, 1 for 16th-end). Checks: turn 22 = Early Dec 1941 (map GameTurn=22), 33 = Late May 1942 (Sydney raid), 159 = Late Aug 1947 (Indian independence). The 1942 Pedia timeline already lists turn 27 as Late February 1942 (Magic, Midway quest).

## 3. Internment place check

- San Francisco -> Tanforan Assembly Center, San Bruno (racetrack, families in horse stalls). Opened 28 Apr 1942, closed 13 Oct 1942, peak 7,816 (25 Jul 1942). OK.
- Sacramento -> Sacramento/Walerga Assembly Center, ~14 miles NE of Sacramento. Opened 6 May 1942, closed 26 Jun 1942, peak 4,739. OK (Densho Encyclopedia).
- Vancouver -> Hastings Park clearing centre (livestock buildings). First arrivals 16 Mar 1942, over 8,000 passed through, closed end Sep 1942. Canada's order P.C. 1486, 24 Feb 1942; about 21,000 Japanese Canadians removed. OK (hastingspark1942.ca; Canadian Encyclopedia).
- Adelaide -> Loveday, near Barmera in the Riverland (not Adelaide itself; ~1 game tile is fine). "Held most Japanese internees in Australia": NOT CONFIRMED. About 4,300 Japanese were interned in Australia (1,141 residents + 3,160 from NEI, New Caledonia etc.). Loveday and Hay held single men, Tatura (Vic) families. Loveday had 1,890 Japanese on 31 Jan 1945 and was Australia's largest civilian internment camp. Safe wording: "one of the main camps for Japanese internees". (cowrajapanesecemetery.org; lovedaylives.com; NAA)
- EO 9066 itself: signed 19 Feb 1942; about 122,000 incarcerated, nearly 70,000 citizens (NARA). The Commission (CWRIC, "Personal Justice Denied") found "not a single documented act of espionage, sabotage or fifth column activity" on the West Coast. The camps opened March-May 1942, so the event compresses about 2 months.
- Britain: 1940 internment of German, Austrian and Italian residents, peak about 27,000, mostly Isle of Man; over 7,500 shipped to Canada and Australia (Dunera to Hay, later Tatura; Arandora Star sunk 2 Jul 1940). Fewer than 5,000 still held by 1942. (UK National Archives blog "Collar the lot!")

## 4. Photo options (all public domain) — art in internment-art/

1. Tanforan horse stall — Dorothea Lange, 16 Jun 1942, WRA, NARA 537931 (210-G-C631). PD: US federal work. Commons: File:San_Bruno,_California._A_near-_view_of_a_horse_stall_left_from_days_when_what_is_now_Tanforan_Assem_._._._-_NARA_-_537931.jpg
2. Families arriving at Tanforan — Dorothea Lange, 29 Apr 1942, WRA, NARA 537485 (210-G-C133). PD: US federal work.
3. Japanese internees cutting a gum tree at No. 2 Woolenook Timber Camp, Loveday group — Colin Halmarick, c. 15 Mar 1943, AWM 064857. PD: AWM marks copyright expired (Public Domain Mark 1.0). Fits the POW Barracks' forest bonus.
Files: Internment_<name>.dds (128x128 DXT3, 8 mips, 22,000 bytes like the other event art), <name>_128.png, internment-art-options.png, source/ (screen captures from the cloud browser; Commons and AWM image hosts are not reachable by download from the cloud session). Rename the chosen one to Art/Events/Internment.dds.

## 5. Draft texts (English; copy into French/German/Italian/Spanish like the other events)

TXT_KEY_EVENT_INTERNMENT:
On 19 February 1942 President Roosevelt signed Executive Order 9066, letting the Army bar "any or all persons" from military areas on the West Coast. It was used against one group: about 120,000 people of Japanese ancestry, most of them American citizens, were ordered from their homes. While inland camps were built, they were held in makeshift assembly centers; at the Tanforan racetrack near San Francisco, families slept in horse stalls. Five days later Canada ordered everyone of Japanese origin away from the coast of British Columbia, and Australia had already interned almost every Japanese resident. No act of espionage or sabotage by a Japanese American on the West Coast was ever documented.

TXT_KEY_INTERNMENT_1:
Enforce the order. (Each of San Francisco, Sacramento, Vancouver and Adelaide that you hold gets a POW Barracks, standing in for an internment camp: 1 unhappy and 2 unhealthy faces.)

1942 timeline (TXT_KEY_CONCEPT_WW2_EVENTS_1942_PEDIA, under Late February 1942 (turn 27)):
[ICON_BULLET][COLOR_UNIT_TEXT]USA and Britain: Internment[COLOR_REVERT][NEWLINE]Executive Order 9066. San Francisco and Sacramento (USA) and Vancouver and Adelaide (Britain), if still Allied, each get a POW Barracks for the camps at Tanforan, Walerga, Hastings Park and Loveday: 1 unhappy and 2 unhealthy faces, +1 [ICON_PRODUCTION] on worked forest and jungle.

New last paragraph of TXT_KEY_BUILDING_JAIL_PEDIA (POW Barracks), after the two paragraphs on Japan's camps:
[PARAGRAPH:2][TAB]The Allies held enemy civilians behind wire too. In 1940 Britain interned some 27,000 German, Austrian and Italian residents, most of them on the Isle of Man, and shipped thousands to Canada and Australia, where the "Dunera boys" were held at Hay and Tatura. After Pearl Harbor Australia interned almost every Japanese resident; with internees sent from the Netherlands East Indies and New Caledonia, about 4,300 Japanese were held, the men at Loveday and Hay, families at Tatura, and at Loveday they cut timber along the Murray. In 1942 the United States removed about 120,000 people of Japanese ancestry from the West Coast, most of them citizens, and Canada about 21,000 Japanese Canadians from coastal British Columbia. Both governments apologized and paid redress in 1988.

Sources for the texts: NARA Milestone Documents "Executive Order 9066"; CWRIC "Personal Justice Denied" summary; Wikipedia/Densho on Tanforan; Canadian Encyclopedia "Japanese Internment"; hastingspark1942.ca; cowrajapanesecemetery.org; DVA Anzac Portal "Enemy aliens"; UK National Archives "Collar the lot!".

## 6. Spec for the PC session (do not edit while Civ4 runs: check tasklist first)

- Players: 0 Japan, 1 America, 2 Commonwealth. Cities (build-29 WBSave): San Francisco (158,80) and Sacramento (159,84) America; Vancouver (158,96) and Adelaide (66,7) Commonwealth. None has BUILDING_JAIL on the map.
- Building: BUILDING_JAIL ("POW Barracks"). setNumRealBuilding(BUILDING_JAIL, 1) on each city; processBuilding already calls updateYield for it (commit 8c822e8), so the forest/jungle hammer applies at once.
- XML: EVENTTRIGGER_INTERNMENT copied from EVENTTRIGGER_MIDGET_PEARL (iWeight -1, bRecurring 0, EventArt Art/Events/Internment.dds, text TXT_KEY_EVENT_INTERNMENT, event EVENT_INTERNMENT_1 with Description TXT_KEY_INTERNMENT_1 and PythonCallback applyInternment).
- Python (CvRandomEventInterface.PY): canTriggerInternment: game turn == 27, ePlayer in (1, 2), and the player owns at least one of the four cities (ww2OwnsCity). applyInternment: for each of the four cities owned by kTriggeredData.ePlayer and without the building, add it. Fires once per player (America and Commonwealth each see the popup for their own cities).
- Human/AI: DECIDED every game. Do not add ww2JapanIsAI().
- Load: one turn check per player per turn, 4 plot lookups once. Nothing can loop.
- Docs: 1942 timeline bullet, POW Barracks Pedia paragraph, a line in "Complete List of New Features.txt". DECIDED: Java POWs 5 -> 8 in the Java surrender function (ww2GiveJapanPOWs(5, 35, 36) -> 8), its docstring and log line, and the item in Complete List of New Features.txt.
- Caution on naming: in game the building reads "POW Barracks" in US, Canadian and Australian cities, but internees were civilians, most of them citizens. The event and Pedia texts say this.

## 7. Art credit (chosen)

Art/Events/Internment.dds: Dorothea Lange, "San Bruno, California. A near-view of a horse stall left from days when what is now Tanforan Assembly center, was the famous Tanforan Race Track. Most of these stalls have been converted into family living quarters for evacuated Japanese." 16 June 1942. War Relocation Authority, National Archives (NAID 537931, 210-G-C631). Public domain (work of the US federal government). Cropped, grayscale, auto-contrast, 128x128 DXT3 with 8 mipmaps.
