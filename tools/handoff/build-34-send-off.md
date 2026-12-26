# Build 34 send-off (started 26 Dec 2026)

Branch `build-34`, made in the cloud from `build-33` at e121f18 (frozen). Tigran pulls with TortoiseGit and plays.
DLL in the build: sha1 d76dbd15ae88f6b07a3cec7658fb82b9102348e7 (built in the cloud from 3b002d6, 0 errors).
The build 33 DLL it replaces was f5fb8869268e5e339c2cd1d1b173e5b148025fe1 (checked before work started).
**Nothing in build 34 has been tested in the game.** Build 33 has not been played yet either, so its "Check first in the
game" list in build-33-send-off.md still stands.

## How this build is made
- Cloud thread: read CLAUDE.md, build-33-send-off.md (rules at its end), then this note.
- DLL: `bash tools/setup-wine.sh`, `tar xzf /mnt/project-files/pacific-war-mod/toolchain/civ4sdk.tar.gz -C ~`,
  `bash tools/build-dll.sh CvGameCoreDLL ~/build-out`. Commit the DLL on its own and write its sha1 here.
- Tigran's new requests come from the Claude Doc "Build 34 ideas", in batches sent by the main chat.
- At about 200K tokens of context: stop at a clean point, commit, update this note, and a fresh thread starts from it.

## Tigran's decisions, 26 Dec 2026
| Question from build 33 | Answer | Done |
|---|---|---|
| Is (46,43) the right tile for Balikpapan? | yes | nothing to change; Balikpapan is not on a resource |
| Bright Moon part 4 | Noumea and Bora Bora go back to France | already in build 33 (WW2Vichy.py), nothing to change |
| Doolittle's 75-25: per plane or whole raid? | per plane | already per plane since build 31 (each B-25 25 evasion), nothing to change |
| Research after the refusal: -50% added to other bonuses, or exactly half? | exactly half in every city | 3b002d6 (DLL + XML + text), DLL d4a82c9 |

## What changed (one commit each)
- Fanatic Regime: the building's research modifier is now 0 and `CvCity::updateCommerce` halves the city's research
  after every other bonus (`CvCity::isWW2HalfResearch`, one cached building lookup). The research tooltip shows
  "-50% from the Fanatic Regime, after all other bonuses". Gold stays -75%. **Check in the game:** a Japanese city
  with a University after the refusal shows exactly half the research it had.

## Still waiting for Tigran (from build 33)
- Munda: jungle on the Fort, or fighters there? Not both while planes catch malaria.
- Midway "needs to be 50-50": tune it or leave it? (In 7 long build 32 games Japan held it on T42 in 2.)

## Open bugs
- From build 32: America's Guadalcanal fleet staying in port has a fix nobody has seen work.
- Crash dump of 23 Dec on the PC (0xc0000005 at 0x79365e, in the game's exe). Not investigated.
