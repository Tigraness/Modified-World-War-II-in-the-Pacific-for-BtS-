@echo off
rem Double-click to let the AI play a save for a number of turns.
rem It asks how many turns and which save, and starts the game with this mod loaded. Press Enter at the save
rem question for a new game, type a save's name to load it, or SELF to load one from the menu yourself (Single Player,
rem Load Game). From then on the AI plays by itself, and the script
rem (tools\autorun\Start-Autorun.ps1) closes the game at the end and keeps the logs, the final
rem save and a summary in Saves\single\Claude\Autoruns. Close the game before starting this.
rem Choice 2 (build 36, Tigran: "start a game and random seed and end it when victory registered. no assumptions about
rem fanatics"): the AI plays a new game with a random seed until either side wins, then the game closes. Japan may
rem surrender or fight on, by the normal rules. January 1950 (turn 216) always brings a winner.
rem Choice 4 (choice 2 in build 35, Tigran: "ask to select 0 to 8 and start a new game with random seed in full screen mod for
rem the player matching that number and stay open, with terminal closing itself once game is up and running"):
rem pick a nation, and a new game starts for you to play it, full screen, with a new random seed and no autoplay
rem (tools\autorun\Open-Save.ps1 -NewGame -Player). This window closes by itself once your first turn is up.
rem India cannot be picked: it has no cities until independence in 1947, which only comes to a computer India.
rem (The first-turn save as Japan that an older menu made: Start-Autorun.ps1 -StartSave.)
rem Choice 3 plays a full new game to January 1950 (about 4 hours, random seed); Japan always refuses to
rem surrender (-JapanRefuses). A conquest victory before that ends the run, with its save, and no other game starts.
rem Choice 5 (build 36, Tigran: "one more autorun option to test Chinese civil war with autosaves every 40 turns"): as
rem choice 2, but an Allied win does not end the run (-PastVictory). The map of 1946 is drawn, a save with VJ in its name is
rem made at that moment, and the two Chinas fight on to January 1950. If Japan wins, the run ends there.
title WWII in the Pacific+ autorun
echo 1 = let the AI play a save for some turns
echo 2 = let the AI play a new game with a random seed until someone wins
echo 3 = play a new game until someone wins, at the latest in January 1950; Japan always refuses to surrender
echo 4 = start a new game for you to play (you pick the nation)
echo 5 = Chinese civil war: a new game that plays on after an Allied win to January 1950
choice /c 12345 /n /m "Press 1, 2, 3, 4 or 5: "
if errorlevel 5 goto civilwar
if errorlevel 4 goto startsave
if errorlevel 3 goto fullgame
if errorlevel 2 goto untilvictory
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1"
goto end
:untilvictory
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1" -TargetTurn 216 -NewGame
goto end
:startsave
echo.
echo Which nation will you play?
echo   0 = Japan
echo   1 = USA
echo   2 = Commonwealth
echo   3 = KMT
echo   4 = Netherlands
echo   5 = USSR
echo   6 = India (cannot be played: no cities until independence)
echo   7 = PRC
echo   8 = Siam
choice /c 01234578 /n /m "Press a number: "
set /a SEAT=%errorlevel%-1
if %SEAT% GEQ 6 set /a SEAT=%SEAT%+1
echo.
echo Starting the game. Leave the mouse and keyboard alone until the map shows.
echo This window hides now and closes by itself.
rem build 35 fix: the window hides itself while the game starts, so it cannot take the focus from the full-screen game
powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0tools\autorun\Open-Save.ps1" -NewGame -Player %SEAT%
exit
:fullgame
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1" -TargetTurn 216 -NewGame -JapanRefuses
rem build 36 fix: without this line choice 3 ran on into choice 5 and started a second game after its own had ended
goto end
:civilwar
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\autorun\Start-Autorun.ps1" -TargetTurn 216 -NewGame -PastVictory
goto end
:end
echo.
rem Tigran, 26 Dec 2026: closes by itself after 5 minutes, so the PC can go to sleep (a key closes it sooner)
echo This window closes by itself in 5 minutes. Press any key to close it now.
timeout /t 300 >nul
