@echo off
rem Turns on (1) or off (2) opening this mod's saves by double-clicking them (build 29).
rem 1: a double-clicked save of this mod starts the game with the mod and loads the save, no main menu.
rem    Saves of the plain game or other mods open as before. Civilization IV must be closed first.
rem 2: puts back what Windows did before: the game's own "Civ4BeyondSword.exe <save>".
rem 3: the CD-version way through Steam: "steam.exe -applaunch 8800 <save>". The Steam game restarts itself
rem    through Steam at start-up and drops a save given to the .exe; -applaunch hands it to the restarted game.
set KEY=HKCU\Software\Classes\CivBeyondSwordSave_auto_file\shell\open\command
set EXE=%~dp0..\..\Civ4BeyondSword.exe
for %%I in ("%EXE%") do set EXE=%%~fI
echo.
echo   1  Turn on: double-click a WWII in the Pacific+ save to play it
echo   2  Turn off: back to how it was
echo   3  Try the Steam way (like the old CD version, no start screen)
echo.
set /p CHOICE=Type 1, 2 or 3 and press Enter: 
if "%CHOICE%"=="1" reg add "%KEY%" /ve /f /d "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"%~dp0tools\autorun\Open-Save.ps1\" -Save \"%%1\"" >nul && echo Turned on.
if "%CHOICE%"=="2" reg add "%KEY%" /ve /f /d "\"%EXE%\" \"%%1\"" >nul && echo Turned off.
if "%CHOICE%"=="3" reg add "%KEY%" /ve /f /d "\"C:\Program Files (x86)\Steam\steam.exe\" -applaunch 8800 \"%%1\"" >nul && echo Steam way turned on.
pause
