# Continue: load the newest autosave with one double-click

A desktop icon, **WWII in the Pacific+ Continue**, that starts the game with this mod and loads the
newest autosave this mod made, full screen, with no menus.

## Once
Double-click `tools\continue\Make Continue Shortcut.cmd`. It puts the icon on the desktop and in the
Start menu (with the Civ4 icon), opens File Explorer with the new icon selected, and changes nothing
else. Run it again if the mod folder ever moves.

## Every time
Double-click the icon.

- It picks the newest save in `Saves\single\auto` whose header names this mod. Autosaves of other
  mods and of the plain game are skipped, and so are autosaves written during one of Claude's autoruns,
  unless there is no autosave from your own play: then the final save of the newest autorun
  (Saves\single\Claude\Autoruns\Claude Autorun ...) loads, after a box that says so.
- It loads that save the way a double-clicked save of this mod loads (`tools\autorun\Open-Save.ps1`):
  the game starts with the mod, the one-button menu is pressed for you, and the save loads. No autoplay.
  Once the game is past that menu the script leaves its window alone, so the full-screen game keeps the
  focus while it loads. Please don't switch windows until the map shows. Each step goes to `Logs\continue.log`.
- If Civilization IV is already running, or an autorun is starting, it shows a short message and does nothing.
- If the mod has no autosave yet, it says so and starts the mod at its main menu.
- Full screen: if an autorun was cut off and left `CivilizationIV.ini` in window mode, the ini is put back
  first (as the next autorun would). If `FullScreen` is still 0, it is set to 1.
- Only autosaves are looked at, not QuickSave or saves you named yourself.

To see which save it would load without starting anything, in PowerShell:
`powershell -ExecutionPolicy Bypass -File "tools\continue\Continue.ps1" -List`
