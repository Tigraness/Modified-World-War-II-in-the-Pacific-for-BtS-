@echo off
rem Run once: puts the "WWII in the Pacific+ Continue" icon on the desktop.
rem Double-clicking that icon loads the newest autosave of this mod (tools\continue\Continue.ps1).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Make-Shortcut.ps1"
pause
