# Build 35

Playtesting build: balance and obvious gaffes (Tigran, 27 Dec 2026: "build 35 will be playtesting build, with the focus on
balance and obvious gaffes"). Branch build-35, made from build-34 at 6c46150 (build 34 is complete and frozen).
Bugs come first and supersede everything else.

## Games
- None yet. Tigran plays build 35 himself; autoruns only when he asks for one.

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
