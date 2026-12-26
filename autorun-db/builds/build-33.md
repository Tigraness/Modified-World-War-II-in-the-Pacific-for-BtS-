# Build 33

## Headline
- Japanese home city whose capture triggered Divine Wind: SAIPAN, taken by the Commonwealth on T115; X Day fired T116.
- One full game, 25 Dec 2026, autorun with -NewGame -JapanRefuses (commit and seed not recorded; logs in
  raw/build-33-2026-12-25-T190, summary in build-33-games/). Japan refused to surrender on T135 and the game went on to
  T190, when the Allies held all 20 victory cities (Early Dec 1948).
- Stability: 0 Python errors, no crash, no hang. The build 32 crash after the refusal (division by zero in the AI city
  governor) did not come back: 55 turns after the refusal. Loop guard: 81 no-progress stops (mostly US carrier planes,
  Dauntlesses at San Diego and Guadalcanal) and 255 wrong-domain fixes; no endless loop.
- Victory cities at the end, Japan : US : CW : KMT : Dutch = 0 : 9 : 8 : 3 : 0.

## Surrender and refusal
- T110: still missing Saipan, the fleet rule (13 carriers and battleships) and a city lost to the USSR (Harbin fell T111).
- T135: all conditions met, Japan refused: coup, 12 turns of anarchy, fanatic regime in 62 cities (9 on the home islands),
  4 Allied atomic bombs counted. Build 33 rules: research -50% added to other bonuses (build 34 makes it exactly half).

## Key cities
- Manila Japan T25, CW T109. Singapore Japan T27 (surrender), US T132. Batavia Japan T24, CW T142.
- Port Moresby CW until Japan took it T118, US T124. Guadalcanal Japan T23, US T41, Japan T63, US T75. Rabaul Japan T22,
  US T121. Lae never changed hands. Tokyo US T169.
- Midway: Magic came T33, too late for the airlift (WW2_AI_MIDWAY_MAGIC_TURN); Japan took Midway T39 and held it to T94.
  Midway quest: Japan holds Midway, Attu and Kiska to Japan, Jakes get radar.

## Features from build 33
- Bright Moon: Vichy France broke free for T95, 3 cities French, Noumea and Bora Bora returned.
- TOKYO takes the Fish from Niigata and Osaka: both logged at the start.
- Munda Garrison sent T22 (Rabaul fell T22); its later fate is not in the logs.
- Doolittle raid succeeded T27 (Tokyo). Atomic bombs: 9 dropped, 2 met by fighters, 0 stopped.
- Fukkaku: 18 appeared, 14 killed, 6 Tunnel Complexes; held 22 of 34 defenses.
- Mines: Japan laid 31 by ship, 53 hits, sank HMS Howe (T85). US laid 95 and CW 259 by air.
- MacArthur: killed in the field T25, Manila return T109, moved to Tokyo T169.
