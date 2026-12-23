# Build 32: DLL changes waiting for the next build

Build them together when Tigran asks for a DLL. Not before.

1. **Computer spies (PR 33, merge 665f556 on GitHub's build-32, 23 Dec 2026).** Tigran agreed to the merge. Never compiled.
   - New file `CvGameCoreDLL/CvWW2Spies.cpp`; hooks in CvUnitAI.cpp/.h, CvCityAI.cpp, CvUnit.cpp, CvPlayerAI.cpp and
     CvGameCoreUtils.h. Check that the build script (and the makefile and project file) picks up the new file.
   - It brings settings and text too, so do not merge it into the live folder without building and installing the DLL.
   - Until then, map or text edits that come after 665f556 must be cherry-picked, because merging build-32 brings the spies.
   - In the next game `Logs/WW2_Spies.log` shows whether it works: "trains", "flies to", "landed by", and "count:" every
     5 turns.
