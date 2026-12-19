@echo off
rem Makes Beyond the Sword start straight into this mod (1), or back into the plain game (2).
rem It sets the "Mod =" line of CivilizationIV.ini in My Games\Beyond the Sword, the game's own setting
rem (the same one the We The People mod for Colonization uses). Civilization IV must be closed first.
set MODNAME=%~dp0.
for %%I in ("%MODNAME%") do set MODNAME=%%~nxI
echo.
echo   1  Start the game straight into %MODNAME%
echo   2  Start the plain game again
echo.
set /p CHOICE=Type 1 or 2 and press Enter:
if "%CHOICE%"=="1" set VALUE=Mods\%MODNAME%\
if "%CHOICE%"=="2" set VALUE=0
if not defined VALUE goto :end
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
 "$ini = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Beyond the Sword\CivilizationIV.ini';" ^
 "if (-not (Test-Path -LiteralPath $ini)) { Write-Host ('Not found: ' + $ini); exit 1 }" ^
 "if (Get-Process Civ4BeyondSword -ErrorAction SilentlyContinue) { Write-Host 'Close Civilization IV first.'; exit 1 }" ^
 "$t = [IO.File]::ReadAllText($ini, [Text.Encoding]::Default);" ^
 "$n = [regex]::Replace($t, '(?m)^Mod\s*=.*?(\r?)$', ('Mod = ' + $env:VALUE + '$1'));" ^
 "if ($n -eq $t -and $t -notmatch '(?m)^Mod\s*=') { Write-Host 'No Mod line in the ini.'; exit 1 }" ^
 "[IO.File]::WriteAllText($ini, $n, [Text.Encoding]::Default);" ^
 "Write-Host ('Done: Mod = ' + $env:VALUE)"
:end
pause
