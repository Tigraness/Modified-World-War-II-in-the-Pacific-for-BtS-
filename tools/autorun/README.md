# Autoruns (Windows, real game)

Moved here from CLAUDE.md on 22 Dec 2026, unchanged. Only run one when Tigran asks. After a run, put its games in the
autorun database (branch `autorun-db`, how-to in `autorun-db/REPORTING-SOP.md`).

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
- If the game comes up without the mod (that menu also has a button that unloads it; seen 23 Dec 2026), the
  script closes it and starts it again with the mod, up to 3 times. Keep hands off until the turns are moving.
- What failed (12 Dec 2026): a save path given at start-up is ignored, with or without the mod (also with
  `Mod =` set in the ini); `/fxsload=` failed even on the scenario map; QuickStart = 1 still showed the
  main menu; ForceScenario with a `PrivateMaps\` path read as "" (it must be a bare name in PublicMaps).
  `mod=` takes "\<folder>": the game drops the value's first character.
- Autosaves: with -TargetTurn (or -NewGame) the launcher sets AutoSaveInterval to the target turn for the
  run (the game autosaves turns that are multiples of it), so the only autosave is the final turn; the ini
  is put back byte for byte after the game closes. AutoSaveInterval = 0 or Quick Save (Python doControl,
  Shift+F5) gave no final save. -Turns from a save still needs AutoSaveInterval = 1.
- Saves on the way (build 32): the mod saves every 10 turns over one file; the launcher copies it every 40 turns after
  the start (`-KeepEvery`, a multiple of 10, 0 = off) as "Claude turn <turn> <time>". They wait in
  "<time> in progress" and move into the run folder at the end; a run that is cut off leaves them there.
- Needs CheatCode set in CivilizationIV.ini; HidePythonExceptions = 1 keeps
  error popups from pausing a run. The Python side is ww2CheckAutorun in CvWWIIEventManager.py.
- `-StartSave` (build 26): no autoplay; starts the scenario as Japan and keeps the game's own first-turn save
  (AutoSave_Initial) as `Saves\single\Claude\Autoruns\Claude Japan T22 seed <seed> <time>`. Two start saves with the same seed still
  differ (the start-up draws random numbers before the mod can seed it); one save replays exactly with -Seed -1.
- `-JapanRefuses` (build 32): writes `japanrefuses=1`; the AI Japan always refuses the Japanese Surrender event
  (otherwise about 1 time in 20), so the coup follows and the game can run to T216. Not kept in saves: give it again
  when a run goes on from one. PythonDbg.log says so at the start and at the refusal.
- `-AmericaRefuses` (build 34): writes `americarefuses=1`; the mirror for America: the AI America always refuses the
  America Sues for Peace event (otherwise about 1 time in 20), so MacArthur's coup follows and Japan cannot win by
  Domination. Not kept in saves. PythonDbg.log says so at the start ("WW2 autorun: America will refuse").
- `-PastVictory` (build 36, choice 5 of Run Autorun.cmd): writes `pastvictory=1` and `vjsave=<file>`. An Allied win does
  not end the run: the status file says "victory <turn>", the map of 1946 is drawn at the end of that turn, the mod saves the game
  right then (status "vjsave <turn>", kept as "Claude VJ turn <turn> <time>" in the run folder) and the AI plays on to the target
  turn. A Japanese win ends the run. With no winner before January 1950 there is no civil war.
  When one China has no city left the run ends early ("over <turn>", log line "WW2 civil war over"). The mod sets
  WW2_AUTORUN_PAST_VICTORY for the DLL and puts it back to 0. The summary gets a "Chinese civil war" section from the
  "WW2 china" lines of PythonDbg.log.
- `Save Double-Click.cmd` (mod root, build 29): the user runs it once (1 on, 2 off); it points HKCU\Software\Classes\CivBeyondSwordSave_auto_file\shell\open\command at
  `tools/autorun/Open-Save.ps1`, which loads a save of this mod (header names Mods\<folder>\) the hands-free way with
  `load=` + `play=1` (no autoplay; status "playing <turn>") and opens other saves with Civ4BeyondSword.exe as before.
  HKCU changes made from Claude's own shell are virtualized, so the user has to run it.
- `Mod At Start.cmd` (mod root, build 29): 1 sets `Mod = Mods\WWII in the Pacific+\` in My Games\Beyond the Sword\CivilizationIV.ini so the game starts straight into the mod; 2 sets `Mod = 0`. Same trick as We The People (Colonization).
- `Run Autorun.cmd` (mod root): double-click; 1 asks for a number of turns and a save, 2 (build 36)
  plays a new game with a random seed until a victory by the normal rules (-TargetTurn 216 -NewGame), 4 (choice 2 in build 35) asks which nation
  (0 Japan ... 8 Siam; India is not offered: no cities until independence, which only comes to a computer India) and
  starts a new game for the user to play, full screen, random seed, no autoplay (Open-Save.ps1 -NewGame -Player N;
  autorun.txt `play=1`, `seed=`, `seat=`; the mod moves the seat from Japan in onGameStart with CyGame.setWW2HumanSeat and
  writes "starting <turn>", then "playing <turn> as <nation>"; the window closes at "playing"), 3 plays one new game with -JapanRefuses until a victory, at the latest T216, 5 plays the Chinese civil war (-TargetTurn 216 -NewGame -PastVictory); runs Start-Autorun.ps1.
  The user does not use PowerShell directly.
- `tools/autorun/summarize_logs.py <Logs folder>` reports any Logs folder without changing it.
- Economy data (build 23): ww2LogEconomy in CvWWIIEventManager.py prints a "PY:WW2 economy turn ..." line per
  living nation each game turn into PythonDbg.log; the summary's Economy section reads it. The WW2_*.log
  files come from the DLL and cover only the AI Allies (WW2_Production.log has no Japan lines).
