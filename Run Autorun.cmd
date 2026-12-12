@echo off
rem Double-click to let the AI play a save for a number of turns, with nobody at the keyboard.
rem It asks which save and how many turns, then runs tools\autorun\Start-Autorun.ps1, which
rem starts the game, waits, closes it, and keeps the logs, the final save and a summary in
rem My Games\Beyond the Sword\Autoruns. Close the game before starting this.
title WWII in the Pacific+ autorun
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1"
echo.
pause
