# Build 29 (branch build-29; pushed Dec 19 2026 head 60e1333; later local commits not pushed)
Detail of changes: main-chat memory build29.md. Highlights: worker capture/POWs, Internment T27, Battle of the Pips, midget subs as a proper unit, Prince for Japan, US Fission beeline (21bf19e) + idle bomb rebase (ec7e800), Yamato/Iowa/Vanguard bombard range 2 + AI best-target fix (e23f725), Soviet Lend-Lease + help/refusal diplo memory for USSR and KMT (f4cc256), bombard kills only in the open below 25% health, 75% cap elsewhere + range-bombard kill message fix (9c80674), Greatest Civilizations popup off (20b2468).

## Run Dec 19 2026 (PC session Build 29, new game -NewGame, AI Japan seat, T22-T122, 29 min, local head with 9c80674)
- No hangs, no Python errors, no loop-guard stops. Report on his PC: tools/autorun/reports/2026-12-19 build 29 game T22-T122.md.
- Victory cities at T121: Japan 12, Allies 8. Japan took Rangoon, Singapore, Manila, Batavia, Port Moresby, Chungking. Allies retook Iwo Jima, Okinawa, Chungking; USSR took 3 Manchurian cities.
- Guadalcanal Japan from T23 to the end; US tried ~98 turns; CW task force still bombarding T121.
- Bombard kills: 4, all by planes, none by range bombard. Japan did not collapse.
- US nuclear: Fission ~T110 (beeline still slow), no Manhattan, no bomb by T122.
- Lend-Lease: USSR T48 and T120, China T97; AI US refused all three (500 gold cost, AI US has 0-25 gold). Refusal diplo memory recorded correctly.
- Events on time: Internment T27, Bataan and Singapore 8 POWs each, Pips once T48, Pearl Harbor midgets, Shinano, Return to the Philippines.
- Idle: 88 Soviet units in Vladivostok 48 turns; 88 CW units in Weipa 45 turns; US stacks SF and Pearl; 2 Liberty ships empty 50 and 43 turns.

## Run Dec 19 2026 game 2 (new game, AI Japan seat, T22-T122, 29 min, folder 2026-12-19 1127 T22-T122; local head with Soviet brake 71b024a, Lend-Lease units b6e2836, bombard kills)
- No Python errors. ONE loop: T95 a stack of 20 Japanese ships led by light carrier Hiyo at (33,40) skipped its turn 19 times (no stall). Game 1 had none. Bug to fix first.
- VC at T121: Japan 13, Allies 7 (game 1: 12/8). Japan lost 718, killed 991 (game 1: 897/757).
- Soviet units T62/T92/T102/T112: 66/64/100/204 (game 1: 186/252/253/312): brake works.
- Lend-Lease: 4 sent (2 Artillery to KMT; Stuart and Sherman to Vladivostok), 2 refused (game 1: 3 refused, gold version).
- Bombard kills 6 (5 planes, 1 battleship on a city); game 1: 4 planes.
- Nuclear: Manhattan Project started T101, no bomb by T122 (game 1: still on Atomic Bomb Design).
- Idle: 71 US units San Francisco from T83; 59 Japanese Tokyo (game 1: 88 Soviet Vladivostok).
- After the run: c53109c Bunker needs Fortifications + both never captured; ed00206 map 7 Bunkers (Singapore, Manila, Tokyo, Chungking, Hong Kong, Vladivostok, Blagoveshchensk), 31 Fortifications; autorun-db branch a3ba8db map rebuilt (190 cities). Not pushed, untested in game.
