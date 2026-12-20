# Build 30

## What changed (build-30 branch, not pushed)
- German raiders for Japan: Hilfskreuzer Thor (T36) and Michel (T44), Monsun U-boats (T66), Taiho (T76); each Hilfskreuzer returns once after being sunk, at the map corner (0,0).
- Naval mine laying by empty Transports and Hilfskreuzer; aerial mining unchanged.
- Mine log WW2_Mines.log (DLL) and a Mines section in the autorun summary (Tigran Dec 19: "we need to know who when and how laid down mines, sweped them and mine damage").
- USS Ward event: "Report the contact" centres the map on Pearl Harbor.
- Autorun saves no longer ask to overwrite the existing save (cb75b74): every 10-turn checkpoint saved to the same file, and the engine asked before replacing it.

## Game 1 (Dec 19 2026, 17:36, seed 1239774442, -NewGame T22-T122, cb75b74)
- No victory at T122: Japan 11 : Allies 9.
- 0 Python errors, 0 loop-guard stops, no hang. 11 saves (10 checkpoints + final), no overwrite popup: the fix works.
- 37 min, 22 s/turn (build 29 games: 29-30 min, 17 s/turn). Turns 102-121 took 7-8 min per 10 turns.
- Key cities: Guadalcanal Japan T23, US T95; Manila Japan T25; Batavia Japan T28 (trade); Singapore Japan T33 (trade), CW T34, Japan T81; Port Moresby Japan T55, US T79, Japan T103; Lae Japan T57; Midway and Pearl Harbor US all game; Rabaul Japan all game. US took Iwo Jima T81, Okinawa T86, Guam T110; CW Mandalay T95.
- Raiders: Komet sunk and returned; Thor arrived T36, sunk by CW, returned; Michel arrived T44, sunk by CW, later by US, returned. All returns at 0,0 (the corner tile, as designed). Monsun U-168, U-183, U-188 arrived T66 at 27,47 (near Medan), as designed.
- Mines (laid/swept/hits taken/damage/sunk): Japan 2/2/3/30/0 (first lay T50, by Michel off Port Moresby); US 0/0/1/10/0; CW 3/1/1/10/0; Netherlands 1 lay, 0 armed. All laying by ship, none by aircraft. 5 hits in all, all on destroyers, 10 damage each, nothing sunk. The two hits on Allied ships came from Japanese mines; the three on Japanese destroyers came from Commonwealth mines.
- Log fix found by this game: the mine log named the team leader as layer, so Commonwealth mines read "laid by player 1 AMERICA" (summary credited US with 3 hits). Fixed in 3dc3044 + c759c1e: the log now names the team and all its nations.
- Losses: Japan 921 lost / 927 killed (Merchant Ship 142); US 206/345; CW 320/277; China 337/294.
- US nuclear: reactor started T100, researching Atomic Bomb Design from T101 to the end; no bomb by T122.

## Japanese Surrender refusal reshaped (claude/build30-wip a7df058, Dec 20 2026; no autorun yet)
- Fight to the bitter end = the young officers' coup succeeds: 12 turns of Japanese anarchy, then a fanatic regime to the end of the game (no research, -75% gold in every city, -4 happiness on the home islands). Never offered again. Was -5 happiness.
- Bug fix: the trigger now counts Atomic Bombs the USA + Britain built (dropped or destroyed ones too), not only live ones. Dec 18 long run (build 29): 6 dropped, 4 destroyed, so the event could stop firing.
- AI Japan picks refusal about 1 time in 20 (AI values 100 vs 1000, random draw).
- What to look for in a long autorun (T110+): PythonDbg.log lines "WW2 turn N: Japan refused to surrender", "coup anarchy put back" (should be rare: golden age only) and "coup anarchy over" 12 turns later; whether the surrender event fires after the US drops bombs.

## PX Sakusen, the Plague project (claude/build30-wip, Dec 20 2026; no autorun yet)
- Project renamed in game to PX Sakusen (Tigran Dec 20 12:22Z). Needs Steam Catapults (the I-400's tech; was Divine Wind), Japan only, a city with Chinese Manpower; cost 3000, Horses +100%.
- On completion: plague in San Diego (else biggest city of Japan's strongest enemy) and an I-400 at 25% health carrying a Biohazard D4Y Judy (Dive Bomber II) next to a random enemy-held West Coast city (Seattle to San Diego).
- Future Tech = DoC Microbiology (Tigran 12:26Z): a running outbreak ends next turn, the nation and its troops immune for good (tech count, since Future Tech repeats).
- What to look for in an autorun (Japan AI): WW2_Plague.log lines "starts the Plague project" (AI Japan starts it as soon as it can, now from Steam Catapults, which is earlier than Divine Wind), "project built in", "plague breaks out in San Diego", "PX Sakusen submarine with a Biohazard plane given near <city>", "plague spreads to", "unit died of plague near", "plague over". Also whether the gifted I-400's plane flies raids (Port/Hangar/vanilla Airbomb missions all count).
- Second round (Dec 20, Tigran's override for a new mission): needs Steam Catapults AND Divine Wind, Japan, a city with Chinese Manpower AND a Laboratory; closed after August Storm (turn 109; hammers come back as gold). New mission Biological Attack for Biohazard planes once armed (25% plague, else one soldier hit, nothing else); ordinary raids no longer spread plague; the old Biohazard +20% vs China is gone. AI Japan (autoruns) is armed on completion (San Diego outbreak + damaged I-400 off the West Coast). Human Japan: I-400 + Yozakura off Tokyo, armed by the Yozakura's first strike from THAT I-400 on any continental US city.
- What to look for in an autorun: WW2_Plague.log "starts the Plague project" only in cities with a Laboratory and Chinese Manpower and never after T109; "biological attack started the plague in" / "no outbreak" / "target immune" lines from AI Biohazard planes; no plague lines from ordinary raids.
