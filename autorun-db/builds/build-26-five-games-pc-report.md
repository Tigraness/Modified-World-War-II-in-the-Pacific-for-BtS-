# Build 26: five AI games to January 1946 (13 Dec 2026)

Build 26 (branch build-26), all nations AI (autoplay, -NewGame, Japan seat), seeds 1-5, turn 22
(Early Dec 1941) to turn 120 (Early Jan 1946). Run folders: `My Games\Beyond the Sword\Autoruns\2026-12-13 1749/1813/1840/1858/1926 T22-T120`,
each with `summary.md` and the full Logs.

## Stability

- All 5 games reached turn 120, exit 0, no crash. Before the fix in dfd8b3c every game crashed on turns 56-72:
  a "%" in a WW2_TaskForce.log line ("100% needed") was read as a printf format by gDLL->logMsg and wrote
  to a garbage address.
- Times: 25, 26, 18, 28, 24 minutes.

## Victory cities at turn 119 (20 in all)

| Game | Japan | US | Commonwealth | China | Dutch |
|---|---:|---:|---:|---:|---:|
| 1 | 9 | 6 | 3 | 1 | 1 |
| 2 | 8 | 6 | 4 | 1 | 1 |
| 3 | 12 | 6 | 1 | 0 | 1 |
| 4 | 14 | 3 | 3 | 0 | 0 |
| 5 | 10 | 7 | 2 | 0 | 1 |

Owner at the end (turn taken in brackets; no bracket = held from the start):

| City | G1 | G2 | G3 | G4 | G5 |
|---|---|---|---|---|---|
| CALCUTTA | CW | CW | JP(99) | CW | CW |
| RANGOON | JP(24) | JP(24) | JP(24) | JP(24) | JP(24) |
| SINGAPORE | CW | CW | JP(71) | CW | JP(82) |
| CHUNGKING | CN | CN | JP(98) | JP(96) | JP(112) |
| BATAVIA | NL | NL | NL | JP(59) | NL |
| PEKING | JP | JP | JP | JP | JP |
| NANKING | JP | JP | JP | JP | JP |
| MANILA | JP(24) | JP(24) | JP(37) | JP(42) | JP(24) |
| SHANGHAI | JP | JP | JP | JP | JP |
| OKINAWA | JP | CW(91) | JP | JP | JP |
| TOKYO | JP | JP | JP | JP | JP |
| IWO JIMA | US(88) | US(104) | JP | JP | US(117) |
| SAIPAN | US(99) | JP | US(114) | JP | US(113) |
| PORT MORESBY | JP(45) | US(68) | US(92) | JP(67) | JP(55) |
| SYDNEY | CW | CW | CW | CW | CW |
| GUADALCANAL | US(60) | US(47) | US(63) | JP(76) | US(65) |
| KWAJALEIN | JP | JP | JP | JP | US(110) |
| MIDWAY | US | US | US | US | US |
| PEARL HARBOR | US | US | US | US | US |
| SAN FRANCISCO | US | US | US | US | US |

Reading: AI Japan wins on points in every game. Rangoon and Manila fall at once every time; Chungking falls in
3 of 5. The US takes Guadalcanal in 4 of 5 (turns 47-65) and reaches Iwo Jima or Saipan only late (turns 88-117);
Kwajalein once. Game 4 is the Allies' worst: the US keeps only its 3 home cities.

## Atomic bomb (Tigran: "check if anyone try to build nuclear bomb")

Chain: Atomic Research Initiative > Fission > Atomic Bomb Design > Atomic Bomb; Atomic Research building
(needs a University); Manhattan Project (3000, needs Atomic Bomb Design); Atomic Bomb unit.

- No Atomic Bomb built and no "Nuke detonated" line in any game.
- AI Japan is the one trying: in games 2, 4 and 5 it had Atomic Bomb Design (turns 80-101) and an Atomic
  Research building (turns 83-110) and was building the Manhattan Project; it never finished it.
- Russia builds Atomic Research early every game (turns 54-77) but goes no further.
- Siam researched Atomic Bomb Design in games 3 and 5.
- America, Commonwealth and the Dutch reach Fission at most; the US never tries for the bomb.
- Caveat: the atomic log raised an error on every turn a city built the Manhattan Project, so those turns
  have no atomic lines and the project's progress is unknown. Fixed in b3ffa09.

## Other changes in build 26 on 13 Dec

- c7f6815: the Ko-hyoteki midget submarine is hidden like a submarine (INVISIBLE_SUBMARINE); only units that
  see submarines spot it. Tested with `-Test midget`.
- 0ffad53: every event a nation takes is logged ("WW2 event" lines), and on the WW2 quests' turns a "WW2 quest"
  line gives the owners of the cities their conditions read. Short test to turn 30: AI Japan and AI America
  both took the Midway quest on turn 27, so quests do fire for AI nations.

## Next

A second 5-game batch (same seeds, with the event log) is running; its event and quest results will be added here.
