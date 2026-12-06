# WWII in the Pacific (modified) – notes for Claude

Civilization IV: Beyond the Sword 3.19 scenario mod. The repository root is the mod folder
itself, so it can be cloned straight into `Beyond the Sword\Mods\WWII in the Pacific\`.

## Layout
- `Assets/XML`, `Assets/Python`: game rules, units, events. Editable without compiling.
- `Assets/CvGameCoreDLL.dll`: custom game DLL (see below).
- `PrivateMaps/*.CivBeyondSwordWBSave`: scenario maps (WorldBuilder text format).
- `Resource/`: interface theme. `Readme.txt`: original mod readme.

## The DLL
- The committed DLL was built 2011-06-24 with Visual C++ 7.1 (2003 toolkit), the only
  compiler compatible with the BtS engine.
- Strings inside it show it is based on the Unofficial 3.19 Patch v1.20 plus Dale's Combat
  Mod, with the mod author's own changes (air combat, manpower, amphibious landing
  penalty, port-only repairs).
- The original author (Gaius Octavius) never released this C++ source. Searched Dec 2026:
  all 40 pages of the CivFanatics thread, his six resources, and the user's own posts and
  messages. Don't repeat that search.
- Plan: rebuild from Dale's Combat Mod v2.6 for BtS 3.19 (source included in the mod's
  `C++ Changed` folder), which fixes the strategic-bombing bug that can block all
  building in a civ, then re-implement the scenario's custom rules on top. Work on a
  branch; keep `main` playable.

## Building (cloud, Linux)
- `tools/setup-wine.sh` installs WineHQ stable (11.x). Ubuntu's own wine 9.0 package
  crashes at startup in the cloud VM ("free(): invalid pointer"), so use WineHQ.
- Still to add: VC++ Toolkit 2003 + Platform SDK under Wine, Boost 1.32 and Python 2.4
  from the BtS SDK, and a makefile (Dawn of Civilization's is a reference).

## Working rules
- Commit the unmodified original before changing anything; one fix per commit, with a
  message that says what was wrong and why the change fixes it.
- Testing happens in the real game on Windows; say plainly what was and wasn't tested.
- Keep files Windows-friendly (CRLF where the originals use it, no renamed asset paths).
