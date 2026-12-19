# WWII in the Pacific (modified) – notes for Claude

Civilization IV: Beyond the Sword 3.19 scenario mod. The repository root is the mod folder
itself, so it can be cloned straight into `Beyond the Sword\Mods\WWII in the Pacific\`.

## Layout
- `Assets/XML`, `Assets/Python`: game rules, units, events. Editable without compiling.
- `Assets/CvGameCoreDLL.dll`: custom game DLL (see below).
- `PrivateMaps/*.CivBeyondSwordWBSave`: scenario maps (WorldBuilder text format).
- `MAP_REFERENCE.md`: map size, landmasses, every city and resource with coordinates, gold review.
  Check it first whenever map positions come up, and regenerate it with
  `tools/map-reference/make_map_reference.py` whenever the map changes.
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
- `tools/setup-wine.sh`: Ubuntu's wine 9.0. It only crashed ("free(): invalid pointer")
  because /run/user/<uid> was missing; the script creates it. dl.winehq.org and
  forums.civfanatics.com are blocked from the cloud; SourceForge and GitHub clones work.
- `tools/setup-toolchain.sh`: VC++ Toolkit 2003 + Windows SDK (unpacked from the
  SourceForge Civ4 SDK installer), Boost 1.32 and Python 2.4, into ~/civ4sdk.
- `tools/compat/sal.h`: empty SAL macros so VC 7.1 can read the newer SDK headers.
- `tools/build-dll.sh CvGameCoreDLL <out>`: Release build, about 1-2 minutes.
- `CvGameCoreDLL/` (branch dcm-2.6-rebuild): stock 3.19 source + DCM 2.6's 13 changed
  files, each committed unmodified. Builds with 0 errors/warnings; the DLL is within
  4 KB of DCM's own and imports the same libraries.

## DCM 2.6 and the mod's XML
- Missions, interface modes, game options and player options are matched to the DLL's enums by
  position in the XML, not by name. After any enum change, diff the XML order against CvEnums.h.
- The mod carries DCM 2.6's CIV4GameOptionInfos/CIV4PlayerOptionInfos; maps must list
  Option=GAMEOPTION_DCM_AIRBOMBING and GAMEOPTION_DCM_RANGE_BOMBARD.
- Bombing-rule percentages are WW2_* defines in Assets/XML/GlobalDefinesAlt.xml, read through
  getWW2Define() at the top of CvUnit.cpp. Rule text lives in Civ4GameText_WW2_Plus.xml.
- "Complete List of New Features.txt" (repo root) lists every rule; keep it current.

## Autoruns (Windows, real game)
- User folder is OneDrive: `%USERPROFILE%\OneDrive\Documents\My Games\Beyond the Sword` (ini, Logs, Saves).
- `tools/autorun/Start-Autorun.ps1 -Turns 10 -Save "<name in Saves\single>"`: fully hands-free (tested
  12 Dec 2026). It writes autorun.txt (`turns=N`, `load=<save>`), sets SkipMainMenu = 1 and
  ForceScenario = Pacific War+.CivBeyondSwordWBSave in the mod ini (backup `*.ini.autorun-backup`) with
  a map copy in a temporary `PublicMaps\`, starts the game with `mod="\WWII in the Pacific+"` and sends
  Enter to the one-button menu (PLAY NOW!). The scenario starts, onGameStart sees the load line and skips
  the scenario start-up, and the mod loads the save with `CyInterface().exitingToMainMenu(<save>, False)`;
  the ini and map copy are put back as soon as the status file has a line, and again when the script
  ends. Then it waits for "done <turn>", closes the game it started, and copies Logs and summary.md into a run folder in
  `Saves\single\Claude\Autoruns\` (-KeepDir; moved there from C:\ on 16 Dec 2026 to keep game files together); the final autosave is moved into it and named "Claude Autorun ...".
  Since 16 Dec 2026 run folders and saves live in Saves\single\Claude\Autoruns, with the game files (Tigran's rule; nothing on C:\ outside the game). Without -Save the user loads the save from
  the menu. Run it with `powershell -ExecutionPolicy Bypass -File ...` (execution policy is the default).
- What failed (12 Dec 2026): a save path given at start-up is ignored, with or without the mod (also with
  `Mod =` set in the ini); `/fxsload=` failed even on the scenario map; QuickStart = 1 still showed the
  main menu; ForceScenario with a `PrivateMaps\` path read as "" (it must be a bare name in PublicMaps).
  `mod=` takes "\<folder>": the game drops the value's first character.
- Autosaves: with -TargetTurn (or -NewGame) the launcher sets AutoSaveInterval to the target turn for the
  run (the game autosaves turns that are multiples of it), so the only autosave is the final turn; the ini
  is put back byte for byte after the game closes. AutoSaveInterval = 0 or Quick Save (Python doControl,
  Shift+F5) gave no final save. -Turns from a save still needs AutoSaveInterval = 1.
- Needs CheatCode set in CivilizationIV.ini; HidePythonExceptions = 1 keeps
  error popups from pausing a run. The Python side is ww2CheckAutorun in CvWWIIEventManager.py.
- `-StartSave` (build 26): no autoplay; starts the scenario as Japan and keeps the game's own first-turn save
  (AutoSave_Initial) as `Saves\single\Claude\Autoruns\Claude Japan T22 seed <seed> <time>`. Two start saves with the same seed still
  differ (the start-up draws random numbers before the mod can seed it); one save replays exactly with -Seed -1.
- `Save Double-Click.cmd` (mod root, build 29): the user runs it once (1 on, 2 off); it points HKCU\Software\Classes\CivBeyondSwordSave_auto_file\shell\open\command at
  `tools/autorun/Open-Save.ps1`, which loads a save of this mod (header names Mods\<folder>\) the hands-free way with
  `load=` + `play=1` (no autoplay; status "playing <turn>") and opens other saves with Civ4BeyondSword.exe as before.
  HKCU changes made from Claude's own shell are virtualized, so the user has to run it.
- `Mod At Start.cmd` (mod root, build 29): 1 sets `Mod = Mods\WWII in the Pacific+\` in My Games\Beyond the Sword\CivilizationIV.ini so the game starts straight into the mod; 2 sets `Mod = 0`. Same trick as We The People (Colonization).
- `Run Autorun.cmd` (mod root): double-click; 1 asks for a number of turns and a save, 2 makes a start save
  (-StartSave); runs Start-Autorun.ps1.
  The user does not use PowerShell directly.
- `tools/autorun/summarize_logs.py <Logs folder>` reports any Logs folder without changing it.
- Economy data (build 23): ww2LogEconomy in CvWWIIEventManager.py prints a "PY:WW2 economy turn ..." line per
  living nation each game turn into PythonDbg.log; the summary's Economy section reads it. The WW2_*.log
  files come from the DLL and cover only the AI Allies (WW2_Production.log has no Japan lines).

## Working rules
- Commit the unmodified original before changing anything; one fix per commit, with a
  message that says what was wrong and why the change fixes it.
- Testing happens in the real game on Windows; say plainly what was and wasn't tested.
- Keep files Windows-friendly (CRLF where the originals use it, no renamed asset paths).
