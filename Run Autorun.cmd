@echo off
rem Double-click to let the AI play a save for a number of turns.
rem It asks how many turns and which save, starts the game with this mod loaded and loads the save
rem by itself; leave the save name empty to load it from the game's menu yourself (Single Player,
rem Load Game). From then on the AI plays by itself, and the script
rem (tools\autorun\Start-Autorun.ps1) closes the game at the end and keeps the logs, the final
rem save and a summary in the Claude Autoruns folder here. Close the game before starting this.
rem Choice 2 makes a first-turn save as Japan instead (no turns played): about 30 seconds, then the
rem game closes and the save is in the Claude Autoruns folder here as "Claude Japan T22 seed <number> <time>".
title WWII in the Pacific+ autorun
echo 1 = let the AI play a save for some turns
echo 2 = make a new first-turn save as Japan (random seed), no turns played
choice /c 12 /n /m "Press 1 or 2: "
if errorlevel 2 goto startsave
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1"
goto end
:startsave
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1" -StartSave
:end
echo.
pause
