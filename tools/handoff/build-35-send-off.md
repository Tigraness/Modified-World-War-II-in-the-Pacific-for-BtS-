# Build 35 send-off (27 Dec 2026, running note of the thread "Build 35 playtesting build")

Branch `build-35`, made in the cloud from `build-34` at 6c46150 (build 34 is complete and frozen). Tigran pulls with TortoiseGit and plays.
Build 35 is the playtesting build: balance and obvious gaffes (Tigran, 27 Dec 2026). Bugs first. New features need his "override".
How the build is made, the rules and the "Check first in the game" list: tools/handoff/build-34-send-off.md, then CLAUDE.md.
DLL in the build: sha1 a01d1a6699cc4093fd1ea93d34dd47c8d5c96956 (cloud, 0 errors, commit 461635f).

## Done in build 35 (one commit each, all pushed; all untested)
Batch 1 (Tigran's message 27 Dec 03:56Z, with his T23 autosave from a game where he played America):
- 8fa96aa (DLL) Victory movie: every human sees the movie of a Japanese win. Cause: in his save America was the human seat
  (slot status taken) and Japan the computer; he accepted America Sues for Peace, Japan won, and showEndGameSequence gave the
  movie only to the winner's side (Japan, Siam, a vassal Vichy France), so he got the win text and no movie. The Allied side
  Then (Tigran 04:07Z: "Yes they should hear from their emperor!", "add it after seeing Japan won", "human player should get
  movie regardless"): every human sees the winner's movie, losers too; the losing side gets TXT_KEY_MISC_DEFEAT right after
  the win text; India counts on the Allied side (showEndGameSequence, bWW2WinningSide). DLL 461635f.
- 56e8f57 America Sues for Peace text opens "Less than two years after Pearl Harbor, things look grim for the Allies in Asia and
  the Pacific." in place of "1943." (the offer can come any time up to T70).

## Check first in the game
1. A Japanese win seen from America: win text, "You have been defeated!", then the vanilla conquest movie (his T23 save,
   accept the offer). An Allied win seen from Japan: the same with the Pacific War+ movie.
2. The new opening line of the offer.

## Open
- The offer's text says Yamamoto "ran wild for much longer than" six months; that is not true for an offer before mid-1942.
