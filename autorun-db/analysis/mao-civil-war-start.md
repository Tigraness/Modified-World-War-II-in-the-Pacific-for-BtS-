# Mao's start in the Chinese Civil War (analysis, 2 Jan 2027)

Analysis only: no code changed, no autoruns. Written for branch `autorun-db` as `autorun-db/analysis/mao-civil-war-start.md`
(not pushed). Tigran's goal: "being Mao is not fun and my goal to make it difficult but possible for human player first.
we will worry about computer wins later."

## What the database shows
Four build 36 games were played on after Japan's surrender (all AI, no human Mao). Mao won none.

| Game | Map of 1946 | Mao lost his first city | End |
|---|---|---|---|
| 29 Dec 2134 | T125 | Rehe T131 (6 turns later) | Mao wiped out by T165 (last city Qiqihar T162) |
| 30 Dec 0102 | T124 | Yenan T134 (10 turns) | Mao wiped out T173, Chiang won the civil war |
| 30 Dec 1224 | T114 | Rehe T149 (35 turns) | stopped T154, Mao 6 cities |
| 30 Dec 1948 | T128 | Mukden T150 (22 turns) | stopped T155, Mao 6 cities |

Chiang gained cities in all four and Mao gained none. The cities that fall first are the ones next to Peking (Rehe, Kalgan,
Mukden) and Yenan, which sits 4 tiles from Nationalist Sian.

**No build 37 game has reached the map of 1946 yet** (the one build 37 game stopped at the surrender, T144). So none of the
build 37 civil war rules below has been seen in a game.

## 1. Mao's start in numbers (turn of the map of 1946)

| | Chiang (KMT) | Mao (PRC) | Chiang : Mao |
|---|---|---|---|
| Cities | 26 to 27 | 8 to 9 | about 3 : 1 |
| Population | 189 to 235 | 58 to 63 | 3 to 4 : 1 |
| Land units | 131 to 264 | 22 to 45 | 3 to 6 : 1 |
| Planes | 6 to 10 | 4 (the Soviet gift) | |
| Production | 476 to 573 | 100 to 278 | 2 to 5 : 1 |
| Power | 3064 to 5666 | 703 to 1141 | 3 to 5 : 1 |
| Techs after the V-J gift | 18 to 22 | 14 to 19 | |

Later in the same games: Mao's production climbed to 300 to 480 while Chiang's reached 800 to 1900. In the two games that
stopped with both alive (T154, T155), Mao made 171 to 175 beakers a turn against Chiang's 338 to 385. Gold and commerce on
the start turn are not in the summaries.

Mao's usual cities: Yenan, Taiyuan, Kalgan, Rehe, Yantai (always his since build 37), and the four Manchurian cities the
Soviets hand over (Mukden, Hsinking, Harbin, Qiqihar); PEKING only when the Soviets took it. Chiang gets every other Chinese
city Japan held, the big coast and Yangtze cities included.

Units, by source (build 37 rules):
- Mao: what the computer Mao kept through the war (mostly Chinese Infantry '41/'43 in Yenan; the map has him start with
  24 infantry in one city), the Soviet handover guards, 6 Artillery, 2 Yak-9 and 2 Pe-2 from the Soviets, 2 to 4 Japanese tanks
  if he holds a city Japan held in 1941, one Flying Thunder, one Garrison '44 "Jingbei Silingbu" in each city, and the Korean
  detachment (Infantry '45, Flak, Garrison '44).
- Chiang: his wartime army minus the build 37 demobilization (half his infantry, artillery, flak and laborers), Japanese tanks
  and American Stuarts, one Armored Truck.

Civics on the map: Mao Personality Cult, Guerrilla War, Communism, Mobilization, Interventionism; Chiang Personality Cult,
Drafted Army (Standing Army after V-J), State Capitalism, Mobilization, Interventionism. Under build 37 rules only State
Capitalism cities can build Research and Culture and get hammers from trade routes, so Chiang can and Mao cannot. Mao is
Paranoid (-25% commerce) and Protective.

Happiness (build 37, not measured yet): Chiang keeps his war weariness from the war with Japan, frozen, and his northern cities
carry Communist culture. At war, that culture makes angry citizens: with a 45% Communist share (Kalgan, Yantai, Harbin,
Qiqihar, Rehe) about 27% of a city's citizens, with 20% (Nanking, Shanghai, Wuhan) about 12% (CULTURE_PERCENT_ANGER 400,
AT_WAR_CULTURE_ANGER_MODIFIER 50). Chiang also gets 4 times inflation; Mao none. Mao's war weariness from Japan is wiped out.

## 2. Why a human Mao struggles
1. **He is simply outnumbered, and the gap grows.** Three times the cities and people, three to six times the land units, two
   to five times the production. Chiang's cities can build Research and get trade hammers; Mao's build only Wealth, with
   25% less commerce. Techs cost 1000 to 1400 beakers, so at under 200 beakers Mao needs 6 to 10 turns a tech.
2. **His land is a thin line with nobody in it.** His cities run from Yenan to Qiqihar, about 17 tiles, with Chiang's PEKING
   in the middle (3 tiles from Taiyuan, Kalgan and Rehe) and Sian 4 tiles from Yenan. The cities he gets on V-J Day arrive
   nearly empty: since build 37 no new guards come with them, only one of Mao's own defenders moves in, plus the one Jingbei
   Garrison. His old army stands at the far west end, in Yenan. Yantai is cut off on the Shandong coast.
3. **He has no way to grow except winning battles.** Cities never change hands by culture (No City Flipping). The Chinese
   Partisans event only fires against Japanese-held cities, so it stops at V-J Day. Build 37 ended the Soviet tech feed after
   V-J Day that build 36 gave Mao from 30 Dec. The Soviet Oil goes only to a computer Mao, and the absorb rule needs Chinese
   Infantry '45, which only comes with Self-Propelled Artillery. (The Korean detachment is the plain Infantry '45, so it cannot
   absorb anyone.)

## 3. Suggestions, cheapest first
Each says what it changes, its history and how it could swing too far. None touches the DLL; each runs once, or a few checks
a turn, so none is a load on the game.

**Numbers only**
1. **Two Jingbei Garrisons in the border cities** (Yenan, Taiyuan, Kalgan, Rehe, Mukden), one elsewhere. History: the local
   forces that held the base areas. Risk: small. Garrisons only defend, so it makes Mao harder to kill, not stronger.
2. **More Communist culture in Chiang's north**: PEKING and Kaifeng from 35% to 45%, Sian from 25% to 35%. More angry
   citizens in Chiang's front cities, so less production there. History: the Eighth Route Army held the countryside around
   these cities. Risk: disorder in Chiang's cities; it stays below Chiang's own culture, so no city changes hands.

**Reshaping rules we already have**
3. **Partisans after V-J Day** (top pick). After the map of 1946 the Chinese Partisans event also fires near Chiang's cities,
   Communist bands only, with a chance set by the city's Communist share (for example a third of it: 15% at 45%, about 7% at
   20%, none on Formosa or in Xinjiang), one band a turn at most, 1 or 2 of Mao's best Chinese infantry with Guerrilla III and
   Commando as now. History: Tigran's note counts about 2.6 million Communist militia behind the regulars, and the rural base
   is the heart of how the Communists won. It also gives a human Mao the mobile war to play. Cost: Python only; the event already
   runs every turn, this adds a check over Chiang's cities. Risk: too many bands would snowball; start low and read the log.
4. **The Kwantung Army arsenal.** At V-J, Japan already leaves its tanks in China to the China holding the city. Do the same
   for Japanese infantry and artillery next to Mao's Manchurian cities, with a cap (for example 2 a city, 10 in all) and names
   removed; the rest go home as now. History: the Soviets let the Communist Northeast army take the Kwantung Army's stocks;
   the amounts are disputed, the fact is not. Risk: depends on how many Japanese stand in Manchuria at V-J, which the cap
   holds.
5. **Defections during Chiang's demobilization.** Of the units Chiang loses anyway, one in four from cities with a Communist
   share of 35% or more goes over to Mao's nearest city instead of vanishing. History: Gao Shuxun's New 8th Army went over to
   the Communists at Handan in October 1945, and whole armies followed in 1948 and 1949. Risk: small, since Chiang loses nothing
   extra; maybe 10 to 20 units for Mao, to check in a log first.
6. **Mao's capital in Harbin** when he holds it (one entry in the 1946 capitals list). History: Harbin, taken in April 1946,
   was the Communists' first big city and their Northeast base. Effect: the Palace and the absorbed prisoners go to his
   industrial heart, away from Sian. Risk: Yenan loses its Palace; mixed, so the lowest of these.

**New rule (needs your override)**
7. **A truce after the map of 1946**, about 10 turns of forced peace between the Chinas, then war by script. History: the
   Marshall truce of January 1946 and the June 1946 truce in Manchuria; full war from summer 1946. Risk: several scripts
   assume the Chinas are always at war, and a human Chiang gets the same breathing time.

## What I'd do first
Build 37 already moves many levers at once, some for Mao (demobilization, culture anger, inflation, Jingbei, Koreans) and one
against him (no more Soviet techs), and no game has played it. One civil war autorun (choice 5) would show where it lands
before anything else changes. Then suggestion 3, with 1 or 4 if Mao still falls in the first 20 turns.

## History checked
Soviet occupation of Manchuria August 1945 to May 1946; Communist entry into Harbin April 1946; Marshall truce 10 January
1946 and the June 1946 truce in Manchuria; Gao Shuxun's defection at Handan, 30 October 1945; Yan'an taken by Hu Zongnan
March 1947; Chefoo (Yantai) taken by the Eighth Route Army August 1945. Troop figures are from Tigran's Build 37 ideas note.
