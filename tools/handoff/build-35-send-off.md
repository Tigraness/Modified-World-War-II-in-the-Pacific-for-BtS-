# Build 35 send-off (27 Dec 2026, running note of the thread "Build 35 playtesting build")

Branch `build-35`, made in the cloud from `build-34` at 6c46150 (build 34 is complete and frozen). Tigran pulls with TortoiseGit and plays.
Build 35 is the playtesting build: balance and obvious gaffes (Tigran, 27 Dec 2026). Bugs first. New features need his "override".
How the build is made, the rules and the "Check first in the game" list: tools/handoff/build-34-send-off.md, then CLAUDE.md.
DLL in the build: sha1 b8d00708317bce0435d49b6271a2276cb3f87a9a (cloud, 0 errors, commit 4cd25ab).

## Done in build 35 (one commit each, all pushed; all untested)
Batch 1 (Tigran's message 27 Dec 03:56Z, with his T23 autosave from a game where he played America):
- 8fa96aa (DLL) Victory movie: every human sees the movie of a Japanese win. Cause: in his save America was the human seat
  (slot status taken) and Japan the computer; he accepted America Sues for Peace, Japan won, and showEndGameSequence gave the
  movie only to the winner's side (Japan, Siam, a vassal Vichy France), so he got the win text and no movie. The Allied side
  is unchanged: an Allied win still plays the Pacific War+ movie for America's team, KMT, USSR, PRC and a free France only
  (a losing human Japan sees none: ask Tigran if it should get the Hirohito movie too).
- 56e8f57 America Sues for Peace text opens "Less than two years after Pearl Harbor, things look grim for the Allies in Asia and
  the Pacific." in place of "1943." (the offer can come any time up to T70).

## Check first in the game
1. A Japanese win seen from America: the vanilla conquest movie after the win text (his save, accept the offer).
2. The new opening line of the offer.

## Open
- The offer's text says Yamamoto "ran wild for much longer than" six months; that is not true for an offer before mid-1942.
