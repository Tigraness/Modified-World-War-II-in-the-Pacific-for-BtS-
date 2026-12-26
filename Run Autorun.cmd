@echo off
rem Double-click to let the AI play a save for a number of turns.
rem It asks how many turns and which save, and starts the game with this mod loaded. Press Enter at the save
rem question for a new game, type a save's name to load it, or SELF to load one from the menu yourself (Single Player,
rem Load Game). From then on the AI plays by itself, and the script
rem (tools\autorun\Start-Autorun.ps1) closes the game at the end and keeps the logs, the final
rem save and a summary in Saves\single\Claude\Autoruns. Close the game before starting this.
rem Choice 2 makes a first-turn save as Japan instead (no turns played): about 30 seconds, then the
rem game closes and the save is in Saves\single\Claude\Autoruns as "Claude Japan T22 seed <number> <time>".
rem Choice 3 plays a full new game to January 1950 (about 4 hours, random seed); Japan always refuses to
rem surrender (-JapanRefuses), so the war does not end early.
title WWII in the Pacific+ autorun
echo 1 = let the AI play a save for some turns
echo 2 = make a new first-turn save as Japan (random seed), no turns played
echo 3 = play a full new game to January 1950, about 4 hours; Japan always refuses to surrender
choice /c 123 /n /m "Press 1, 2 or 3: "
if errorlevel 3 goto fullgame
if errorlevel 2 goto startsave
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1"
goto end
:startsave
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1" -StartSave
goto end
:fullgame
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1" -TargetTurn 216 -NewGame -JapanRefuses
:end
echo.
rem Tigran, 26 Dec 2026: closes by itself after 5 minutes, so the PC can go to sleep (a key closes it sooner)
echo This window closes by itself in 5 minutes. Press any key to close it now.
timeout /t 300 >nul
