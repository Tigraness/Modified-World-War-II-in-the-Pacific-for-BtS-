# DLL changes waiting for Tigran's go

Tigran, 22 Dec 2026: "put all the DLL changes on to do list so we can do it all in once, when I ask for it."
Don't change `CvGameCoreDLL/` or `Assets/CvGameCoreDLL.dll` until he asks. Then apply everything here, one commit per
fix, compile once, install with Civ4 closed, and delete this file and its patches.

## 1. Great people named in the event log
- **Wrong:** the log says "Great General has been born in SAN FRANCISCO", without the name.
- **Why:** `CvPlayer::createGreatPeople` writes the messages, the replay line and WW2_GreatPeople.log first; the Python
  event that names the unit (`onGreatPersonBorn`) runs last.
- **Fix:** run that event first. Ready in `build-32-dll-1-great-people-names.patch` (`git apply --ignore-whitespace`). It compiled with no
  errors on 22 Dec 2026; not tried in the game. Saves are stored the same way as before.
- **Line for the feature list:** Great people are named in the event log (build 32; Tigran, 22 Dec 2026): "George C. Marshall (Great General) has been born in SAN FRANCISCO". The name was given after the message was written, so the log, the replay and Logs\WW2_GreatPeople.log only said "Great General". Nations without a name list, or whose list has run out, still show the plain title [DLL] [needs test]
