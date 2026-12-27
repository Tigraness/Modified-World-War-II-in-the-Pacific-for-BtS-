# Build 35

Playtesting build: balance and obvious gaffes (Tigran, 27 Dec 2026: "build 35 will be playtesting build, with the focus on
balance and obvious gaffes"). Branch build-35, made from build-34 at 6c46150 (build 34 is complete and frozen).
Bugs come first and supersede everything else.

## Games
- Game 1, 27 Dec 2026: build-35 at 2918310 (air rule and strict master in, mine cost and Hilfskreuzer repairs not yet),
  seed 288462604, -NewGame (no -JapanRefuses), set to 120 turns, T22 to T125 in 40 minutes (about 23 s a turn).
  Logs in raw/build-35-2026-12-27-T125, summary in build-35-games/.
  - Divine Wind: the Home Islands Reinforcements event (T78) after America took IWO JIMA on T77.
  - Why it stopped at T125: Japan accepted the surrender on T125, which ends the game (Allied domination victory, Japan 5 :
    Allies 15). Not a bug: the run had no -JapanRefuses switch.
  - Stability: 0 Python errors, no crash, no hang. Loop guard 150 no-progress stops, 245 wrong-domain fixes; no endless loop.
  - Surrender: from T115 only Saipan was missing; it held out until the Commonwealth took it T124 (47 turns after Iwo Jima).
    Japan kept Batavia, Peking, Nanking, Shanghai and Tokyo.
  - Malaya: Kuala Lumpur never fell (Malaya second wave landed T22), so the Singapore siege and surrender never started:
    Singapore CW all game, first time since two build 32 games. Batavia Japan T28 (Java surrender) to the end.
  - Key cities: Manila Japan T24, US T103 (MacArthur returned). Guadalcanal Japan T23, US T51. Port Moresby, Midway, Lae
    never taken. Rangoon Japan T24, CW T64. Kwajalein US T65, Iwo Jima US T77, Okinawa US T80. USSR took Manchuria and
    Korea T112-T122 (PRC handovers Hsinking, Harbin T117, Mukden T119).
  - Build 35 features: Japan's attitude to Siam and Vichy set to Annoyed at the start (logged); air rule: 40 air-strike kills,
    all on units under 40% health before the strike; strict master not logged (gifts are not in any log).
  - Atomic bombs 4 dropped (Osaka, Tokyo, Hiroshima, Sapporo), 1 met by fighters. Fukkaku 17 appeared, held 14 of 25 defenses
    (attacker odds 41.9%; build 34 game 11.9%), 4 Tunnel Complexes. MacArthur to Tokyo at the surrender.
  - Mines: Japan laid 18 by ship, 6 hits inflicted, none sunk; Allies laid none (no Aerial Mining by T125).
  - Stalin: 50 deals, 9 Allied bribes (258 gold), 0 refusals.
  - Idle stacks: US Pearl Harbor up to 50 units on 49 turns, San Francisco up to 30, Kwajalein 13.

## Changes in build 35
Fixes come in batches from his "Build 35 ideas" Doc.
- Batch 1 (27 Dec): 8fa96aa every human sees the movie of a Japanese win (his T23 save: he was America, accepted
  America Sues for Peace, got the win text but no movie); 56e8f57 the offer opens "Less than two years after Pearl Harbor"
  instead of "1943.". Then every human sees the winner's movie (a losing Japan too) and the losing side gets
  "You have been defeated!" after the win text. DLL a01d1a66 (461635f). Untested.
- Batch 2 (27 Dec): da0522b AI midgets value unbuildable battleships (40 x strength), so they strike Pearl Harbor;
  91cbcfa Task Force 8 cruisers start with Enterprise; 8c1b7bb port raids weigh a Naval Air Station as a destroyer;
  Pearl Harbor plane swap with carrier planes listed last so 3 board each station; Ivory at 26,65; Tora! Tora! Tora!
  text; 41285c1 Combat promotions counted once in air combat (were doubled for every plane). DLL e603d942 (77e8655).
  Compare with older builds: AI midget targets and Pearl results change from build 35 on. Untested.
- e0f5aba: an Annoyed or Furious AI Japan master gives its vassals no gifts and asks for a resource at most every 3 turns.
  DLL f2885b5e (7f05b20). Untested.
- New games start Japan Annoyed (-6) with Siam and Vichy France (Python, WW2Vichy.annoyJapanWithVassals).
- Hover help: why an air strike or range bombard can do nothing on a tile (DLL 6626c775).
- 0328d69: no air combat limit. Any plane can strike any unit to death, ships included, where it is open to planes;
  fighters still never roll the one-shot; Fort and Bunker-city troops stop at 25%, Fukkaku at 75%. DLL 57dfe9f6 (9e875a6). Untested.
- 5d073c2: every mine-laying mission costs the plane or ship 10% of full health (WW2_MINE_LAY_HEALTH_COST); needs more than that to lay.
- 49ef41c: Hilfskreuzer loses free March, repairs at sea at stock rates; raider AI heals at sea when no enemy within 2. DLL dda21fef (320f59f). Untested.
- dd041c8: AI Japan opening moves the 8th Australian Division from Kuala Lumpur to Singapore (game 1: KL held all game).
- e0f673d: AI strike plan (every AI nation): one target city, bombers bomb defenses then strike, ships range bombard, troops wait up to 2 turns while defenses can be lowered. Logs/WW2_StrikePlan.log. DLL 00871966 (47563e9). Untested.
- d7e0149: AI Japan opening raids replace scripted sinkings: midgets, then 21 Kido Butai planes Port Airbomb Pearl; 3 Bettys + 3 Sallys with Surprise Port Airbomb Force Z. Model: 1.5 BB sunk at Pearl, Force Z 56% at least one sunk. DLL 1f827066 (7f7310f). Untested.
- 6ca64ef: Run Autorun.cmd choice 2 starts a new game for Tigran to play as a nation he picks (0-8, not India), full screen, random seed; DLL setWW2HumanSeat (9eb4830). New Game icon now gets a random seed too. Untested.
- dd7084d: human Japan Indochina Bettys/Sallys start with Surprise. Correction: AI Force Z raid uses 3 Bettys + 4 Sallys; model 62% at least one sunk, 21% both. 401e731/f6bb0dc: choice 2 crash fixed (STANDARD_HANDICAP read as text); ba1ad63 launcher no longer minimizes game.
- 60c7179: Force Z starts at sea at 35,44; Genzan Naval Air Group is a Kate; AI opening raid = Air Strike on Force Z tile. Model 39% at least one sunk, 6% both (one-shot 10% at sea). DLL 4ae507c. Map data regenerated.
- Surprise one-shot at sea 10->20% (his pick): Force Z model 64% at least one sunk, 21% both.
- Ulithi: TF landing never entered empty cities from ships (canMoveInto attack flag); fixed. Listed targets now tier 2 (60% bonus). In next autorun: WW2_TaskForce.log "attack Ulithi (70,49) from the ships" / WW2_Captures Ulithi.
