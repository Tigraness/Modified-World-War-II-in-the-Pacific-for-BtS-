@echo off
rem Double-click to let the AI play a save for a number of turns.
rem It asks how many turns, starts the game with this mod loaded, and you load the save from the
rem game's menu (Single Player, Load Game). From then on the AI plays by itself, and the script
rem (tools\autorun\Start-Autorun.ps1) closes the game at the end and keeps the logs, the final
rem save and a summary in My Games\Beyond the Sword\Autoruns. Close the game before starting this.
title WWII in the Pacific+ autorun
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1"
echo.
pause
