# Build 34

## Headline
- Japanese home city whose capture triggered Divine Wind: SAIPAN, taken by America on T88; X Day fired T89 (AI Japan adopted Fanaticism T90).
- One full game, 26 Dec 2026 (Tigran's "second fanatics game"): build-34 at d051ad2, seed 1440392549, -NewGame -JapanRefuses,
  T22 to T163 in 93 minutes. Logs in raw/build-34-2026-12-26-T164, summary in build-34-games/. The run was before
  America Sues for Peace (de392a5 and later), so that feature was not in it.
- Japan refused to surrender on T124. The Allies won by conquest on T163, when the USSR took PEKING in its own turn:
  victory cities Japan : US : CW : KMT : USSR : Dutch = 0 : 10 : 6 : 3 : 1 : 0.
- Stability: 0 Python errors (also 0 in the reopened T163-T164 session), no crash, no hang. Longest turn 133 s (T160),
  about 39 s a turn (Dec 25 game: about 50). Loop guard: 108 no-progress stops (mostly US Dauntlesses and carrier planes)
  and 254 wrong-domain fixes; no endless loop.

## Bugs and log problems found
1. Victory-city count shown stale after the win (Tigran: the T164 autosave showed Japan with 1 victory city, which dropped to 0
   when he took Japan over). The scoreboard number is the game's cached score (CvGame::getPlayerScore), recomputed only when the
   game marks scores dirty. The T163 "over" save is written inside onGameEnd, in the very step of the Peking capture, before any
   recompute, so the save carries Japan 1. The win itself was right: it counts the live map (ww2CheckConquest), and the T163
   objectives lines list all 20 cities Allied. Suggested fix (Python, cheap): gc.getGame().updateScore(True) in ww2CheckConquest,
   so every victory-city change refreshes the scoreboard before any win or save.
2. The run summary's "Victory cities at the end" table is one turn stale: summarize_logs.py reads the last end-of-turn lines of
   WW2_Objectives.log (T162); a mid-turn win leaves no T163 lines. Fix: apply WW2_Captures lines after that turn, or log an
   objectives snapshot at game over.
3. Not a bug: Soviet PEKING at T164. The Soviets took it T163; the PRC handover waits the would-be resistance (4 turns), due T167.
   The "Anarchy" on Tigran's screenshot is the USSR's own civic change on T163 (Paganism to Organized Religion, with the mod's
   2-turn minimum), not the city's.

## Surrender and refusal
- T110: still missing Kwajalein, Midway and a city lost to the USSR (Qiqihar and Harbin fell T111); T120: Kwajalein only.
- T124 (one turn after Kwajalein fell): all conditions met, Japan refused: coup, 12 turns of anarchy (over T136), fanatic regime in
  62 cities (9 on the home islands), 5 Allied atomic bombs counted.
- After the coup Japan was bankrupt to the end: gold 0, net -465 to -225 a turn, tax 100 %, on strike. Units 231 at T138, 152 at
  T146, 55 at T154, 31 at T162; cities 57 to 31. Dec 25 game after its coup: net -404 to -48, units 412 to 207 in 24 turns, and it
  lasted 55 turns after the refusal (this one 39). Research halving could not be seen: Japan's science slider stayed at 0.
- Japan changed civics on T158 (Serfdom to Slavery) and took 2 turns of anarchy while collapsing.

## Key cities
- Manila Japan T24, US T98 (MacArthur returned). Singapore Japan T27 (surrender), CW T129. Batavia Japan T24, US T112.
- Port Moresby Japan T66, CW T85. Guadalcanal Japan T23, US T47. Rabaul Japan T22 to the end. Lae never changed hands.
- Midway: Magic came T27 and the US rule fired ("flies reinforcements to Midway"), but no US airlift reached Midway before the
  Kido Butai took it T38; US back T116. Tokyo CW T156. Peking USSR T163 (the 20th city).

## Features
- Build 34 KMT handover: Formosa US T106, KMT T116; Shanghai CW T135, KMT T145. Soviet handovers to the PRC: Hsinking T118,
  Harbin T119, Qiqihar T120, Mukden T121, Rehe T130 (Dairen, Pyongyang kept by rule).
- Build 34 mid-turn Conquest check: worked (win on T163, not T164).
- Bright Moon T97: Japan took Hue, Saigon, Phnom-Penh, Vientiane; Noumea, Bora Bora and Espiritu Santo to Free France.
- August Storm T109; Soviet gains in Manchuria T111-T124, then the home islands (Hakodate T127, Sapporo T135, Kushiro T139,
  Niigata T144). Japan retook Pyongyang T127, lost it again T131.
- Atomic bombs: 15 dropped, none met by fighters. The Commonwealth finished its project T91 and dropped its first 2 bombs on
  Koepang and Leyte on T92 (the home-island hold is for US bombs only). US bombs: Osaka 3, Tokyo 2, Hakodate, Kushiro, Sapporo,
  Hiroshima, Niigata, Nagasaki, Sendai, Kaifeng. Dec 25 game: 9 dropped, 2 met by fighters.
- Fukkaku: 18 appeared, 12 killed, 5 Tunnel Complexes; held 63 of 73 defenses (Dec 25: 22 of 34).
- Mines: Japan laid 20 by ship, 4 hits; US 87 and CW 342 by air; Allied mines sank 2 Thai merchant ships.
- MacArthur: killed in the field T24, Manila return T98, moved to Tokyo T156.
- India independence T159 (10 cities). Stalin: 65 deals (11 Allied bribes, 451 gold), 0 refusals.
- Idle stacks: US Pearl Harbor up to 42 units on 68 turns, CW Horn Island up to 51 on 44 turns, San Francisco up to 37.

## Losses (units lost / killed)
Japan 1190 / 1634, US 223 / 381, CW 401 / 387, KMT 566 / 393, USSR 434 / 128, PRC 130 / 75.
