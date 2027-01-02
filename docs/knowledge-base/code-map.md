# Which file to look in

## Python (`Assets/Python`)
| File | What it does |
|---|---|
| `CvWWIIEventManager.py` | Start-up and Japan's scripted opening (`onGameStart`, `ww2JapanOpening`), each turn (`onBeginGameTurn`: victory check, Quit India), Singapore, Java, Myitkyina and Manila surrenders, Burma army, Indian independence, Soviet handover, autorun code, log lines |
| `EntryPoints/CvRandomEventInterface.PY` | Every scripted event: `canTrigger...`, `apply...`, `getHelp...`. The mod's part starts at `canTriggerAtomTest` |
| `WW2Vichy.py` | Vichy France: which side it counts for, Immobile Garrison on the Flak it builds, the break of early 1945 (random turn 95 to 105). The DLL side is `isWW2VichyVassal` in `CvPlayer.cpp` (build limits), `AI_ww2ConsiderOfferInner` in `CvPlayerAI.cpp` and `CvNetChangeWar` in `CvMessageData.cpp` (never refuses Japan, no war by refusal), `AI_ww2HoldIndochina` in `CvUnitAI.cpp` |
| `WW2Yamamoto.py` | Admiral Yamamoto as the Great General aboard Nagato, Yamato (turn 26) and Musashi (turn 50); his death. The DLL side is `isWW2YamamotoShip` in `CvGameCoreUtils.cpp` |
| `WW2Surrender.py` | Japanese surrender conditions, refusal, fanatic regime, peace terms on any Allied victory (`endWar`) |
| `WW2Peace.py` | America Sues for Peace (build 34): conditions, Japanese Domination victory, MacArthur's coup, US anarchy, Caesar Regime |
| `CvGameUtils.py` | Score (victory cities), hover texts |
| `WW2Unrest.py` | 1 unhappy face for some turns, then given back (Myitkyina quest); called from `WW2Surrender.onBeginPlayerTurn` |
| `WW2Console.py` | Short console commands for Tigran: `more()`, `find("name")`. Add new ones here, in `install()` and `__all__` |
| `WW2CityClaims.py` | Forts and radar stations follow a city handed over by Python |
| `WW2Map1946.py` | The borders of 1946 after an Allied victory: owner tables, city swaps, troops going home, occupation of Japan |
| `WW2Diplo1946.py` | The diplomacy of 1946 after V-J Day: every grudge and counter wiped (the DLL's `CvGame::ww2ForgetDiplomacy`), the 1946 leader attitudes table, worst enemies again |
| `WW2VietMinh.py` | Viet Minh bands near French Indochina after V-J Day, Lu Han's occupation, Indochina news |
| `WW2Insurgency.py` | The unrest of 1945-1949 after V-J Day: the MOVEMENTS table (Independent bands by place, dates, chance), NEWS, riots, the Kashmir stack and ceasefire, garrisons for a city the Independents take (`cityAcquired`). Log lines start "unrest:" in PythonDbg.log |
| `UnitNames.py`, `CivSpecificNameUtils.py` | Historical names |
| `Screens/CvMainInterface.py`, `Screens/CvTechChooser.py`, `Screens/CvCorporationScreen.py`, `WW2TechIcons.py`, `WW2ScoreBar.py` | Screens. A changed stock screen must stay in `Screens/`: the game looks there first, so a copy in `Assets/Python` itself is never loaded |

## DLL (`CvGameCoreDLL`, search for "WW2")
| File | What it does |
|---|---|
| `CvWW2TaskForce.cpp` | AI task forces, Kido Butai, Yamato, Midway; the plan is in the comment at the top |
| `CvWW2Spies.cpp` | AI spies: how many, guard posts, submarine ferries, Air Transport flights (build 32) |
| `CvUnit.cpp` | Bombing missions, bombard, mines, forts, Fukkaku, supply, one-shot sinking |
| `CvUnitAI.cpp` | What single units do: transports, airlifts, shuttles, raiders |
| `CvPlayerAI.cpp` | Targets, research, production, diplomacy, Doolittle, land campaigns |
| `CvCityAI.cpp` | What cities build and draft |
| `CvWW2Plague.cpp` | PX Sakusen and plague |
| `CvGameCoreUtils.cpp` | `getWW2Define` (reads the settings), logging helpers |
| `CvGameTextMgr.cpp` `buildCityBillboardIconString` | Icons above the city bar; the Detention Camp guard tower is the `GameFont.tga` cell after POWER_CHAR (build 32), the radiation sign the one after that (no free cell is left in that row) |

## XML
`GlobalDefinesAlt.xml` holds the settings, each with a comment. Text: `Civ4GameText_WW2*.xml`; the event calendar is
`Civ4GameText_WW2_EventsPedia.xml`.

## Logs (`My Games\Beyond the Sword\Logs`, logging on in the ini)
Start with the run's `summary.md`. Then: `WW2_TaskForce` (fleets, Midway), `WW2_JapanOpening` (Manila, opening),
`WW2_LandCampaign` (Burma, New Guinea), `WW2_Transports`, `WW2_Airlifts`, `WW2_Captures`, `WW2_Objectives` (victory
cities by turn), `WW2_Nuclear`, `WW2_Doolittle`, `WW2_Diplomacy`, `WW2_Paranoid` (Stalin), `WW2_Raiders`, `WW2_Spies`, `WW2_Mines`,
`WW2_Fukkaku`, `WW2_MacArthur`, `WW2_IdleStacks`, `WW2_Loops` (loop guard), `PythonDbg` (events, economy, surrender, game over).
