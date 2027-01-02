# Build 37, game 1: luck, or did we make Japan stronger and the Allies weaker?

**Divine Wind:** America took SAIPAN on T75 (late February 1944). X Day fired on T76 and gave Japan Divine Wind. (Home Islands 2 fired on T139 after America took OKINAWA on T138, but Japan already had the tech.)

## Short answer

It was partly the rules and partly luck, and the two met at MIDWAY.

- **The Allies were not weakened.** The State Capitalism rework gave the Allies far more hammers than it gave Japan. At the start (T22) America had 57% more production than in any Build 36 game, the Commonwealth 49% more, Japan only 12% more.
- **The trade route loss did hurt Japan, but only in commerce.** Japan's commerce and beakers dropped about 10%. The new route hammers more than made up for it in production, which is what wins a war.
- **The game ran long because of the central Pacific.** Japan took MIDWAY for the first time (0 of 17 Build 36 games) and kept it from T48 to T116. American task forces spent about 35 task force turns on MIDWAY, or waiting to go there, instead of island hopping. KWAJALEIN, OKINAWA and IWO JIMA all fell later than in any Build 36 game, and IWO JIMA never fell.
- **Japan's bigger late economy is a result, not the cause.** Japan kept more cities because the Allies came later. Per city, her production was only 5 to 10% above Build 36.

How sure: this is one game against 17. Numbers outside the whole Build 36 range (marked below) are real signals. Whether MIDWAY falls often or rarely under the new rules, one game can't tell.

## Which build ran

Commit 8159febe of build 37, seed 1906922478, a normal game, T22 to T144, Allied Domination at T144 (14 : 6). It already had the fraction carry for State Capitalism's route hammers, half culture on peaceful handover, Japanese planes in Vichy and Thai cities and Forts, the Kengtung handback, and the Bangalore and Pondicherry moves. It did not have Pondicherry's bank branch, the French-only bank Rice (so Japan still got Rice from the Thai and Vichy branches), Midway first for America, or Great Generals at 60 (it used 30).

Build 36 comparison: 17 games, 12 of them normal (the other 5 used -JapanRefuses, so no surrender). Normal Build 36 games ended between T114 and T140 (median T122.5). T144 is 4 turns past the latest.

## The trade route question (data)

Build 37 moved the extra trade route from State Capitalism to Democracy, and State Capitalism's routes now also give 1 hammer for every 4 route commerce. America, the Commonwealth and the Netherlands are in both civics, so they kept every route and got the hammers on top. Japan is in State Capitalism but not Democracy, so she lost one route per city and got hammers from the routes she had left. Those hammers are then raised by each city's Factories and Power, which the Allied home cities have most of.

Start of the game (T22), Build 36 average (range) against Build 37:

| Nation | Production B36 | Production B37 | Change |
|---|---|---|---|
| Japan | 564 (506 to 591) | 631 | +12% |
| America | 253 (240 to 258) | 396 | **+57%** |
| Commonwealth | 443 (440 to 448) | 658 | **+49%** |
| Netherlands | 83 (73 to 93) | 131 | +58% |
| Nationalist China | 126 (119 to 128) | 177 | +40% |
| USSR (not in State Capitalism) | 249 (223 to 299) | 236 | about the same |

Japan's commerce at T22 was 1005, below every Build 36 game (1075 to 1184). Her beakers were 836 (B36 average 943), and at T42 1183, below every Build 36 game (1414 to 2073). America's commerce at T22 was the same as before (779, B36 768 to 861).

So the rework cost Japan about 100 commerce and gave her about 67 hammers, and it gave America about 143 hammers and the Commonwealth about 215 for nothing. In hammers, the change favoured the Allies.

## How the two sides grew (data)

Build 36 average (range) against Build 37, every 10 turns. Bold marks a Build 37 number outside the whole Build 36 range.

| Turn | Japan production | America production | America population | America commerce | Japan cities |
|---:|---|---|---|---|---|
| 32 | 1270 (1130 to 1322) / **1409** | 621 (570 to 655) / **758** | 130 / 130 | 747 / 708 | 72 / 73 |
| 52 | 1757 / 1837 | 841 (747 to 934) / **1014** | 179 / 176 | 968 / 898 | 72 / 74 |
| 72 | 1995 / 2208 | 1029 (953 to 1122) / **1216** | 224 / 215 | 1112 / 1026 | 71 / 72 |
| 92 | 1979 / 2473 | 1270 (1187 to 1400) / **1415** | 272 (255 to 291) / **253** | 1286 (1197 to 1522) / **1166** | 68 / 72 |
| 102 | 2182 / 2648 | 1359 / 1390 | 288 (275 to 311) / **262** | 1334 (1246 to 1626) / **1185** | 69 / 77 |
| 112 | 1916 (1171 to 2496) / **2569** | 1340 / 1229 | 302 (287 to 333) / **274** | 1383 (1262 to 1666) / **1185** | 64 / 72 |

America out-built every Build 36 game until about T92. After that her population and commerce fell behind, but her population per city stayed the same as in Build 36 (about 8.8). She simply had fewer cities, because she took fewer. Japan's production grew for the same reason in reverse: she held on to more cities.

## What made the game long (data)

First Allied capture of each victory city, normal Build 36 games (median, range) against Build 37:

| City | Build 36 | Build 37 |
|---|---|---|
| GUADALCANAL | T44.5 (42 to 51) | T42 |
| MANILA | T82 (73 to 116) | T90 |
| SAIPAN | T86 (54 to 112) | T75 |
| PORT MORESBY | T97 (69 to 108), 4 of 12 never lost | T101 (Japan took it T43, the earliest yet) |
| KWAJALEIN | T63 (49 to 105) | **T111** |
| OKINAWA | T83 (69 to 118) | **T138** |
| IWO JIMA | T73.5 (54 to 103), fell in every game | **never** |
| MIDWAY | never lost by America | **lost T48, back T116** |

Allied captures of Japanese-held cities by T100: 10 in Build 37, against 12 to 20 in Build 36.

What the American task forces did, from WW2_TaskForce.log:

- **TF3** took MIDWAY as its target on T51 and sat in Johnston until T71. It had no fighter aboard and no land fighter in range of MIDWAY, so it kept waiting for air cover. On T72 it gave up and went for MANILA. That is 21 turns of one task force doing nothing.
- **TF4** formed for MIDWAY on T102, sailed T113 with 12 troops and took it T117 against 10 defenders. About 15 more task force turns.
- **TF2** went from SAIPAN (T76) straight for OKINAWA, bombarded it for 8 turns and went home on T86 with half of its warships gone. In Build 36, OKINAWA fell at T83 on average.
- KWAJALEIN was TF2's target on T43, but it turned aside for Tarawa; it took KWAJALEIN only on T112.

How MIDWAY fell: the Kido Butai itself failed. It reached MIDWAY on T34 with only 1 troop (it had one fast transport), lost half its warships by T38 and went home. It re-formed as an ordinary task force, took MIDWAY as its target on T41 (staged at KWAJALEIN), sailed on T43 with 13 warships and 4 troops, and took MIDWAY on T49 against 3 to 5 defenders. The 3-troop limit applies only to the Kido Butai, so the Build 37 change to 3 troops did not matter here. The airlift change may have: MIDWAY had no threatened-city airlift through T40, and only 3 defenders when this second force arrived.

In Build 36 the re-formed Japanese task force usually went for PORT MORESBY around T50. In this game a second Japanese force took PORT MORESBY on T44, so Japan had ships for both at once.

## Other suspects

- **Aggressive gives Drill I to ships (Build 37):** Japan's ships got a first strike more. It fits TF2's loss at OKINAWA and the strong Japanese naval start, but nothing here proves it. Japanese units lost 12.1 a turn (1481 in 122 turns) and killed 12.7 a turn, both above every normal Build 36 game (8.5 to 10.8 lost and 7.7 to 12.0 killed a turn), so the fighting was heavier.
- **Range bombard collateral capped at 5 (was 8):** it helps whoever defends cities, which late in the war is Japan. Not measured here.
- **Computer guns walk with troops:** could make Allied land offensives slower but safer. Not measured.
- **China:** Japan took 9 Nationalist cities (Build 36: 2 to 15, about 6 on average) and KMT ended with 12 cities. Within the Build 36 range.
- **Bright Moon:** Japan took Hue, Saigon, Phnom-Penh and Vientiane from Vichy on T99, as scripted.
- Great Generals: 51 born (threshold 30 in this game), Build 36 normal games 35 to 48.
- Speed: about 43 seconds a turn, against 23 to 38 in normal Build 36 games, likely because the war lasted longer with more units in play.

## What this means for the current build 37

The current [build 37](https://github.com/Tigraness/Modified-World-War-II-in-the-Pacific-for-BtS-/tree/build-37) already has Midway first, which sends every American task force to MIDWAY once GUADALCANAL is back. That targets the biggest delay in this game.

**One risk I found while checking it:** the air cover rule still applies. A task force with no fighter aboard and no land fighter in range of MIDWAY waits in port, drops its target every 5 turns, and Midway first gives it MIDWAY again, so it can wait there for the rest of the game, as TF3 did for 21 turns here. It costs almost nothing per turn and can't freeze the game, but it can park a task force forever. A fix would be to apply Midway first only to a task force that has air cover for MIDWAY, and let the others keep their own target.

## Confidence

- Strong: the State Capitalism rework gave the Allies more hammers than Japan at the start (it's the same map every game, and the gap is far outside the Build 36 range).
- Strong: this game's delay was in the central Pacific, around MIDWAY.
- Weak: whether MIDWAY falls often under Build 37. One game can't say. More games on the current build would.
- Not tested: Drill I, the collateral cap and the gun walking rule, each on its own.

Sources: autorun-db raw/build-37-2027-01-02-T144 (summary.md and Logs), builds/build-36-games (17 summaries), games.csv.
