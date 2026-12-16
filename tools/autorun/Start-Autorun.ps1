<#
.SYNOPSIS
Runs an autoplay of WWII in the Pacific+ and keeps the logs and the final save.

.DESCRIPTION
1. Writes autorun.txt into the mod folder.
2. Starts Civ4BeyondSword.exe with this mod loaded (mod="\WWII in the Pacific+").
3. With -Save: nobody needs to be at the PC. For this start only, the mod's ini gets SkipMainMenu = 1
   and ForceScenario = Pacific War+ (with a copy of the map in PublicMaps, where the game looks for it),
   so the game opens on a short menu; the script presses Enter on its PLAY NOW! button. The scenario
   starts, the mod skips its scenario start-up and loads the save named in autorun.txt
   (CvWWIIEventManager.ww2AutorunLoadSave). The ini and the map copy are put back as soon as the mod
   reports, and in any case when the script ends (or at the start of the next run, if it was cut off).
   Without -Save: you load a save from the game's menu (Single Player, Load Game).
   Either way, once the save is loaded the mod reads and deletes autorun.txt and starts the Ctrl+A
   autoplay by itself (CvWWIIEventManager.ww2CheckAutorun).
4. Waits for "done <turn>" in autorun_status.txt, then for the autosave of that turn.
5. Closes the game it started (never one that was already running), copies the Logs folder, the
   final save and a log summary into the mod's Claude Autoruns folder\<time> T<from>-T<to>\ (-KeepDir),
   and moves the final save from Saves\single\auto to the mod's Claude Autoruns folder as "Claude Autorun T<from>-T<to> <time>".

Why the detour (tried 12 Dec 2026): the game ignores a save path given when it starts, with or
without the mod loaded; /fxsload= failed even on the scenario map; QuickStart = 1 in CivilizationIV.ini
still showed the main menu. A mod="\<folder>" argument does load the mod, and a ForceScenario value
must be a bare file name found in the mod's PublicMaps (a PrivateMaps\ path gave "Failed to read
worldbuilder file "\"").

Needs cheat mode (CheatCode = chipotle in CivilizationIV.ini).
Autosaves slow a run down. With -TargetTurn (or -NewGame, which starts on turn 22) the target turn is known,
so for the run AutoSaveInterval in CivilizationIV.ini is set to that turn: the game autosaves on turns that
are a multiple of the interval (tested 12 Dec 2026: interval 4 saved turns 24 and 28 of a run from 22), so
the only autosave of the run is the target turn, which is the final save. The ini is backed up as
CivilizationIV.ini.autorun-backup and put back byte for byte once the game has closed, whatever the result,
or at the start of the next run if this one was cut off. With -Turns from a save, the save's turn is not
known before it loads, so autosaves stay as set (AutoSaveInterval = 1 is then needed for the final save).
Neither AutoSaveInterval = 0 nor Quick Save gives a final save: Python's doControl(CONTROL_QUICK_SAVE)
and a Shift+F5 keypress both wrote nothing during a run with autosaves off (tried 12 Dec 2026).
HidePythonExceptions = 1 is advised: a Python error popup would pause the run.
The game plays in a window during a run (FullScreen = 0 in CivilizationIV.ini, build 25b): a full-screen game
that loses the focus minimizes itself. The full-screen setting comes back with the rest of the ini.

.EXAMPLE
.\Start-Autorun.ps1 -Turns 10

.EXAMPLE
.\Start-Autorun.ps1 -Turns 20 -Save "Gandhi AD-1946-Early February"

.EXAMPLE
.\Start-Autorun.ps1 -TargetTurn 194 -NewGame

.EXAMPLE
.\Start-Autorun.ps1 -TargetTurn 60 -LeaveGameOpen

.EXAMPLE
.\Start-Autorun.ps1 -StartSave
Starts the scenario as Japan with a new random seed, saves its first turn (Dec 1941) in the mod's Claude Autoruns folder as
"Claude Japan T22 seed <seed> <time>" and closes the game. No turns are played.
Tested 13 Dec 2026: two start saves made with the same -Seed still differ (the scenario start-up draws
random numbers before the mod can put a seed in), so the seed in the name is a record, not a way to
make the same save again. Runs from one save repeat exactly with -Seed -1 (also tested).
#>
[CmdletBinding()]
param(
    # How many turns to autoplay from the loaded save's turn (asked when neither this nor TargetTurn is given)
    [int]$Turns = 0,
    # Or: autoplay until this game turn starts
    [int]$TargetTurn = 0,
    # How long to wait for a save to be loaded in the game
    [int]$LoadMinutes = 30,
    # Give up on the autoplay when the game has written no log line for this long (the game is then
    # left open so you can look). Before build 29 this was the whole run's length, 180 minutes, and
    # game 5 (16 Dec 2026, 194 turns in 3 h 35 min) hit it before its last turn and was never closed.
    [int]$TimeoutMinutes = 30,
    # My Games\Beyond the Sword; found automatically when left out
    [string]$UserDir = '',
    # Where each run's folder (logs, summary, saves) is kept; saves carry "Claude" in the name. 16 Dec 2026
    # (Tigran): with the game files in the mod folder (Claude Autoruns, kept out of git), not on C:\ or OneDrive
    # (empty = that folder)
    [string]$KeepDir = '',
    # Keep the save of this one game turn instead of the last one (16 Dec 2026, Tigran: one save, the turn after
    # Shinano, turn 93, so -SaveTurn 94). The game autosaves only that turn; it is moved to SaveTurnDir
    [int]$SaveTurn = 0,
    [string]$SaveTurnDir = '',
    # Leave the game running at the end instead of closing it
    [switch]$LeaveGameOpen,
    # Save to load with nobody at the PC: a full path, or a name in Saves\single or KeepDir (extension optional)
    [string]$Save = '',
    # Or: start the scenario from its first turn (Dec 1941), hands-free. The person's seat is then always
    # Japan (player 0): PLAY NOW! ignores PlayableCiv (tried with only India playable, 12 Dec 2026)
    [switch]$NewGame,
    # Seed for the game's random numbers: a save keeps them, so without a new seed every run from one save
    # plays out the same. Left out: a new random seed each run (kept in run.txt); the same number repeats
    # a run; -1 keeps the save's own
    [long]$Seed = -2,
    # Build 26 patch: a test the mod runs in the person's seat before the autoplay starts, its results in
    # PythonDbg.log ("WW2 midget test" lines). midget: the Ko-hyoteki test (use with -NewGame -Turns 1)
    [string]$Test = '',
    # Build 26: no autoplay. Start the scenario as Japan (as -NewGame), put in the seed at game start, and
    # keep the game's own first-turn save (AutoSave_Initial) in KeepDir as "Claude Japan T22 seed <seed> <time>"
    [switch]$StartSave
)

$ErrorActionPreference = 'Stop'

function Write-Step($Text) { Write-Host ("[{0:HH:mm:ss}] {1}" -f (Get-Date), $Text) }

# --- keep the PC awake while a game runs ---------------------------------------------------------
# A run of 13 Dec 2026 stopped for an hour while the PC slept (sleep after 15 minutes, screen off after
# 10) and only went on when it woke. SetThreadExecutionState asks Windows to keep the PC and the screen
# on for as long as this script asks; the power settings themselves are not changed, and Windows drops
# the request by itself if the script ends in any way.
Add-Type -Namespace Autorun -Name Power -MemberDefinition @'
[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint esFlags);
'@
Add-Type -Namespace Autorun -Name Window -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool IsIconic(System.IntPtr hWnd);
[DllImport("user32.dll")] public static extern bool ShowWindow(System.IntPtr hWnd, int nCmdShow);
'@
function Set-KeepAwake([bool]$On) {
    # ES_CONTINUOUS 0x80000000, ES_SYSTEM_REQUIRED 0x1, ES_DISPLAY_REQUIRED 0x2
    if ($On) { $flags = [uint32]'0x80000003' } else { $flags = [uint32]'0x80000000' }
    if ([Autorun.Power]::SetThreadExecutionState($flags) -eq 0) { Write-Warning 'Windows refused the keep-awake request.' }
    elseif ($On) { Write-Step 'Keeping the PC and screen awake until the game is done (power settings unchanged)' }
    else { Write-Step 'PC may sleep again as set in Windows' }
}

# --- paths -------------------------------------------------------------------------------------
$ModDir = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$ModName = Split-Path $ModDir -Leaf
$BtsDir = Split-Path (Split-Path $ModDir -Parent) -Parent
$Exe = Join-Path $BtsDir 'Civ4BeyondSword.exe'
if (-not (Test-Path $Exe)) { throw "Civ4BeyondSword.exe not found in $BtsDir" }

if (-not $UserDir) {
    $candidates = @(
        (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Beyond the Sword'),
        (Join-Path $env:USERPROFILE 'OneDrive\Documents\My Games\Beyond the Sword'),
        (Join-Path $env:USERPROFILE 'Documents\My Games\Beyond the Sword')
    )
    $UserDir = $candidates | Where-Object { Test-Path (Join-Path $_ 'CivilizationIV.ini') } | Select-Object -First 1
    if (-not $UserDir) { throw "My Games\Beyond the Sword not found; pass -UserDir" }
}
$LogsDir = Join-Path $UserDir 'Logs'
$SingleDir = Join-Path $UserDir 'Saves\single'
$AutoDir = Join-Path $SingleDir 'auto'
if (-not $KeepDir) { $KeepDir = Join-Path $ModDir 'Claude Autoruns' }

# The game is 32-bit and may have its writes to Program Files redirected to the VirtualStore
$VirtualModDir = Join-Path $env:LOCALAPPDATA ('VirtualStore\' + $ModDir.Substring(3))
$RequestFile = Join-Path $ModDir 'autorun.txt'
$StatusFiles = @((Join-Path $ModDir 'autorun_status.txt'), (Join-Path $VirtualModDir 'autorun_status.txt'))

# --- how far -----------------------------------------------------------------------------------
if ($StartSave) {
    if ($Turns -gt 0 -or $TargetTurn -gt 0 -or $Save -or $Test) { throw '-StartSave plays no turns: give it without -Turns, -TargetTurn, -Save or -Test' }
    $NewGame = $true
}
if ($Turns -gt 0 -and $TargetTurn -gt 0) { throw 'Give -Turns or -TargetTurn, not both' }
if ($Turns -le 0 -and $TargetTurn -le 0 -and -not $StartSave) {
    $answer = Read-Host 'How many turns should the AI play? (Enter for 10)'
    if ($answer) {
        if (-not [int]::TryParse($answer, [ref]$Turns) -or $Turns -lt 1) { throw "Not a number of turns: $answer" }
    } else { $Turns = 10 }
    if (-not $Save -and -not $NewGame) {
        $Save = Read-Host "Save in Saves\single or the mod's Claude Autoruns folder to load, NEW for the scenario start (seat: Japan), or Enter to load it yourself"
        if ($Save -eq 'new') { $Save = ''; $NewGame = $true }
    }
}
if ($StartSave) { $Request = 'start=save' }
elseif ($TargetTurn -gt 0) { $Request = "turn=$TargetTurn" } else { $Request = "turns=$Turns" }
if ($Seed -eq -2) { $Seed = Get-Random -Minimum 1 -Maximum 2147483647 }
if ($Seed -ge 0) { $Request = @($Request, "seed=$Seed") }

# --- which save --------------------------------------------------------------------------------
$SavePath = $null
if ($Save) {
    foreach ($c in @($Save, (Join-Path $SingleDir $Save), (Join-Path $SingleDir ($Save + '.CivBeyondSwordSave')),
                     (Join-Path $KeepDir $Save), (Join-Path $KeepDir ($Save + '.CivBeyondSwordSave')))) {
        if (Test-Path -LiteralPath $c -PathType Leaf) { $SavePath = (Resolve-Path -LiteralPath $c).Path; break }
    }
    if (-not $SavePath) { throw "Save not found: $Save (looked in $SingleDir too)" }
}
if ($SavePath -and $NewGame) { throw 'Give -Save or -NewGame, not both' }
$HandsFree = [bool]$SavePath -or $NewGame

# --- hands-free start (-Save): the mod ini and a map copy, always put back ---------------------
$ModIni = Join-Path $ModDir ($ModName + '.ini')
$ModIniBackup = Join-Path $ModDir ($ModName + '.ini.autorun-backup')
$ScenarioName = 'Pacific War+.CivBeyondSwordWBSave'
$PublicMaps = Join-Path $ModDir 'PublicMaps'
$PublicMapsMarker = Join-Path $PublicMaps 'made-by-autorun.txt'
function Restore-ModStart {
    if (Test-Path -LiteralPath $ModIniBackup) {
        Copy-Item -LiteralPath $ModIniBackup -Destination $ModIni -Force
        Remove-Item -LiteralPath $ModIniBackup
        Write-Step 'Mod ini put back'
    }
    if (Test-Path -LiteralPath $PublicMapsMarker) {
        Remove-Item -LiteralPath $PublicMaps -Recurse -Force
    }
}
Restore-ModStart   # a run that was cut off may have left them changed

# --- checks ------------------------------------------------------------------------------------
if (Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue) {
    throw 'Civilization IV: Beyond the Sword is already running. Close it first; this script only closes a game it started.'
}

# --- autosaves: only the target turn, CivilizationIV.ini always put back --------------------------
$UserIni = Join-Path $UserDir 'CivilizationIV.ini'
$UserIniBackup = $UserIni + '.autorun-backup'
function Restore-UserIni {
    if (Test-Path -LiteralPath $UserIniBackup) {
        Copy-Item -LiteralPath $UserIniBackup -Destination $UserIni -Force
        Remove-Item -LiteralPath $UserIniBackup
        Write-Step 'CivilizationIV.ini put back (autosave and full-screen settings as before)'
    }
}
Restore-UserIni   # a run that was cut off may have left it changed

$ini = Get-Content -LiteralPath $UserIni
function Get-IniValue($Key) {
    $line = $ini | Where-Object { $_ -match "^\s*$Key\s*=" } | Select-Object -First 1
    if ($line) { return ($line -split '=', 2)[1].Trim() } else { return $null }
}
$cheat = Get-IniValue 'CheatCode'
if (-not $cheat -or $cheat -eq '0') { Write-Warning 'CheatCode is not set in CivilizationIV.ini; autoplay needs cheat mode (CheatCode = chipotle).' }
if ((Get-IniValue 'HidePythonExceptions') -eq '0') { Write-Warning 'HidePythonExceptions = 0: a Python error popup would pause the run until someone clicks it.' }

# --- start -------------------------------------------------------------------------------------
foreach ($f in $StatusFiles) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f } }
if ($SavePath) { $Request = @($Request) + "load=$SavePath" }
if ($Test) { $Request = @($Request) + "test=$Test" }
Set-Content -LiteralPath $RequestFile -Value $Request -Encoding Ascii
Write-Step "Wrote $RequestFile ($($Request -join '; '))"

if ($HandsFree) {
    if (Test-Path -LiteralPath $PublicMaps) { throw "$PublicMaps already exists; the hands-free start needs it for itself" }
    Copy-Item -LiteralPath $ModIni -Destination $ModIniBackup
    $text = [IO.File]::ReadAllText($ModIni)
    $new = $text -replace '(?m)^(\s*SkipMainMenu\s*=).*?(\r?)$', '$1 1$2' -replace '(?m)^(\s*ForceScenario\s*=).*?(\r?)$', ('$1 ' + $ScenarioName + '$2')
    [IO.File]::WriteAllText($ModIni, $new)
    New-Item -ItemType Directory -Path $PublicMaps | Out-Null
    Set-Content -LiteralPath $PublicMapsMarker -Value 'Made by Start-Autorun.ps1 for one run; removed when it ends.' -Encoding Ascii
    $map = [IO.File]::ReadAllText((Join-Path $ModDir ('PrivateMaps\' + $ScenarioName)))
    [IO.File]::WriteAllText((Join-Path $PublicMaps $ScenarioName), $map)
    Write-Step 'Mod ini set to start the scenario from a one-button menu (put back once the save loads)'
}

# The mod's own WW2_*.log files are appended to, not started afresh like the game's logs, and a log a
# run does not write would otherwise be copied from an earlier run (seen 12 Dec 2026: an idle-stack
# table of turns 91-193 in a run that ended on turn 71). So they start empty for every run.
$oldLogs = @(Get-ChildItem -LiteralPath $LogsDir -Filter 'WW2*.log' -ErrorAction SilentlyContinue)
foreach ($f in $oldLogs) { Remove-Item -LiteralPath $f.FullName }
if ($oldLogs.Count) { Write-Step "Emptied $($oldLogs.Count) WW2 log(s) from earlier runs" }

$knownTarget = if ($TargetTurn -gt 0) { $TargetTurn } elseif ($NewGame) { 22 + $Turns } else { 0 }
if ($SaveTurn -gt 0) { $knownTarget = $SaveTurn }   # the game autosaves turns that are multiples of the interval
$iniText = [IO.File]::ReadAllText($UserIni)
$newIni = $iniText
if ($knownTarget -gt 0 -and $iniText -match '(?m)^[ \t]*AutoSaveInterval[ \t]*=') {
    $newIni = $newIni -replace '(?m)^([ \t]*AutoSaveInterval[ \t]*=)[^\r\n]*', ('${1} ' + $knownTarget)
    Write-Step "Only turn $knownTarget is autosaved this run (AutoSaveInterval = $knownTarget; put back when the game has closed)"
} else {
    if ((Get-IniValue 'AutoSaveInterval') -ne '1') { Write-Warning "AutoSaveInterval is not 1 and the target turn is not known in advance (-Turns from a save): the final turn may not be autosaved." }
}
# build 25b (Tigran, 13 Dec 2026: "switch to window mode each time you autorun but once done revert back to full
# screen for me to play"): a full-screen game that loses the focus minimizes itself and can stall while the save
# loads (game 2 of build 25 may have been this). The run plays in a window; FullScreen is put back with the rest of the ini.
if ($newIni -match '(?m)^[ \t]*FullScreen[ \t]*=[ \t]*(-?\d+)' -and $Matches[1] -ne '0') {
    $newIni = $newIni -replace '(?m)^([ \t]*FullScreen[ \t]*=)[^\r\n]*', '${1} 0'
    Write-Step 'The game plays in a window this run (FullScreen = 0; put back when the game has closed)'
}
if ($newIni -ne $iniText) {
    Copy-Item -LiteralPath $UserIni -Destination $UserIniBackup
    [IO.File]::WriteAllText($UserIni, $newIni)
}

$t0 = Get-Date
Set-KeepAwake $true
try {
# The game makes the folder "Mods\" + the value without its first character + "\", so the value is
# "\<folder>" ("Mods\<folder>" gave "Mods\ods\<folder>\ is an invalid mod directory").
# ProcessStartInfo passes the arguments exactly as written (Start-Process re-quotes them).
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $Exe
$psi.Arguments = 'mod="\' + $ModName + '"'
$psi.WorkingDirectory = $BtsDir
$psi.UseShellExecute = $false
Write-Step "Starting the game with the mod: $($psi.Arguments)"
[void][System.Diagnostics.Process]::Start($psi)

if ($SavePath) {
    Write-Step "Nobody needs to touch the game: it will press PLAY NOW! and load $(Split-Path $SavePath -Leaf)"
} elseif ($NewGame) {
    Write-Step "Nobody needs to touch the game: it will press PLAY NOW! and start the scenario (seat: Japan)"
} else {
    Write-Host ''
    Write-Host '  >>> In the game: SINGLE PLAYER, then LOAD GAME, and pick your save. <<<' -ForegroundColor Yellow
    Write-Host '  >>> Once it has loaded, the AI takes over by itself. Then leave it alone. <<<' -ForegroundColor Yellow
    Write-Host ''
}
$wsh = New-Object -ComObject WScript.Shell
$lastEnter = Get-Date

# Only game processes started after this script started one
function Get-OurGame {
    @(Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue |
        Where-Object { $_.StartTime -ge $t0.AddSeconds(-5) })
}
function Get-Status {
    foreach ($f in $StatusFiles) {
        if (Test-Path -LiteralPath $f) { return @(Get-Content -LiteralPath $f) }
    }
    return @()
}
function Get-StatusTime {
    foreach ($f in $StatusFiles) {
        if (Test-Path -LiteralPath $f) { return (Get-Item -LiteralPath $f).LastWriteTime }
    }
    return Get-Date
}

$result = $null; $fromTurn = 0; $doneTurn = 0
$seenGame = $false; $goneSince = $null
$lastStatus = ''; $lastAuto = ''; $lastRestore = Get-Date
try {
while ($true) {
    Start-Sleep -Seconds 5
    # -Save: press Enter (PLAY NOW!) in the game window until the mod answers; the game restarts
    # itself once at start-up, so only a window whose init.log has reached the menu is used
    if ($HandsFree -and (Test-Path -LiteralPath $ModIniBackup)) {
        if (@(Get-Status).Count) {
            Restore-ModStart
        } elseif (((Get-Date) - $lastEnter).TotalSeconds -ge 10) {
            $g = Get-OurGame | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -Last 1
            $initLog = Join-Path $LogsDir 'init.log'
            if ($g -and (Test-Path $initLog) -and (Get-Item $initLog).LastWriteTime -ge $t0 -and
                (Select-String -LiteralPath $initLog -Pattern 'Begin MenuManager' -Quiet)) {
                if ($wsh.AppActivate($g.Id)) { Start-Sleep -Milliseconds 500; $wsh.SendKeys('{ENTER}'); Write-Step 'Pressed PLAY NOW!' }
                $lastEnter = Get-Date
            }
        }
    }
    # A full-screen game that loses the focus minimizes itself, and a minimized game does not get on
    # with loading the save (13 Dec 2026: two loads waited 50 minutes and more, and one went on within
    # seconds of its window being brought back). Until autoplay has started, bring it back.
    if ($HandsFree -and -not (@(Get-Status) -match '^started ') -and ((Get-Date) - $lastRestore).TotalSeconds -ge 10) {
        foreach ($g in (Get-OurGame | Where-Object { $_.MainWindowHandle -ne 0 })) {
            if ([Autorun.Window]::IsIconic($g.MainWindowHandle)) {
                [void][Autorun.Window]::ShowWindow($g.MainWindowHandle, 9)   # SW_RESTORE
                [void]$wsh.AppActivate($g.Id)
                Write-Step 'The game window was minimized while loading; brought it back'
            }
        }
        $lastRestore = Get-Date
    }
    # @() again here: a function returning a one-element array hands back the bare string, and
    # $status[-1] would then be its last character ("started 125 145" read as "5")
    $status = @(Get-Status)
    $last = if ($status.Count) { $status[-1] } else { '' }
    if ($last -ne $lastStatus) { Write-Step "Status: $last"; $lastStatus = $last }
    # the first line may be "loading <save>" (-Save), so look for the started line
    foreach ($line in $status) { if ($line -match '^started (\d+) (\d+)') { $fromTurn = [int]$Matches[1] } }
    if ($last -like 'failed*') { $result = 'failed'; break }
    if ($last -match '^done (\d+)') { $result = 'done'; $doneTurn = [int]$Matches[1]; break }
    if ($last -match '^saved (\d+)') { $result = 'saved'; $fromTurn = [int]$Matches[1]; break }

    $newest = Get-ChildItem -LiteralPath $AutoDir -Filter '*.CivBeyondSwordSave' -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $t0 } | Sort-Object LastWriteTime | Select-Object -Last 1
    if ($newest -and $newest.Name -ne $lastAuto) { Write-Step "Autosave: $($newest.Name)"; $lastAuto = $newest.Name }

    if ((Get-OurGame).Count) { $seenGame = $true; $goneSince = $null }
    elseif (-not $goneSince) { $goneSince = Get-Date }
    if ($goneSince -and ((Get-Date) - $goneSince).TotalSeconds -gt 30) {
        $result = if ($seenGame) { 'game closed or crashed' } else { 'game did not start' }
        break
    }
    if (-not $status.Count -and ((Get-Date) - $t0).TotalMinutes -gt $LoadMinutes) {
        $result = "autoplay never started (no save loaded within $LoadMinutes minutes?)"
        break
    }
    # timeout = no progress: neither PythonDbg.log (a line per nation each turn) nor the status file changed
    $progress = $t0
    foreach ($f in @((Join-Path $LogsDir 'PythonDbg.log')) + $StatusFiles) {
        if (Test-Path -LiteralPath $f) { $w = (Get-Item -LiteralPath $f).LastWriteTime; if ($w -gt $progress) { $progress = $w } }
    }
    if ($status.Count -and ((Get-Date) - $progress).TotalMinutes -gt $TimeoutMinutes) { $result = "timeout (no log line for $TimeoutMinutes minutes)"; break }
}
} finally {
    Restore-ModStart
}

# --- final save --------------------------------------------------------------------------------
$finalSave = $null
if ($result -eq 'done' -and $SaveTurn -le 0) {
    $doneTime = Get-StatusTime
    Write-Step "Autoplay reached turn $doneTurn; waiting for its autosave"
    $waitUntil = (Get-Date).AddMinutes(3)
    $prevSize = -1
    while ((Get-Date) -lt $waitUntil) {
        $cand = Get-ChildItem -LiteralPath $AutoDir -Filter '*.CivBeyondSwordSave' -ErrorAction SilentlyContinue |
            Where-Object { $_.LastWriteTime -ge $doneTime.AddSeconds(-2) } | Sort-Object LastWriteTime | Select-Object -Last 1
        if ($cand) {
            if ($cand.Length -eq $prevSize -and $cand.Length -gt 0) { $finalSave = $cand; break }
            $prevSize = $cand.Length
        }
        Start-Sleep -Seconds 3
    }
    if (-not $finalSave) { Write-Warning 'No autosave of the target turn appeared (is AutoSaveInterval = 1?).' }
}
# -StartSave: the game saves its first turn by itself as AutoSave_Initial_<date> (CvGame::update)
if ($result -eq 'saved') {
    $waitUntil = (Get-Date).AddMinutes(2)
    $prevSize = -1
    while ((Get-Date) -lt $waitUntil) {
        $cand = Get-ChildItem -LiteralPath $AutoDir -Filter 'AutoSave_Initial_*.CivBeyondSwordSave' -ErrorAction SilentlyContinue |
            Where-Object { $_.LastWriteTime -ge $t0 } | Sort-Object LastWriteTime | Select-Object -Last 1
        if ($cand) {
            if ($cand.Length -eq $prevSize -and $cand.Length -gt 0) { $finalSave = $cand; break }
            $prevSize = $cand.Length
        }
        Start-Sleep -Seconds 3
    }
    if (-not $finalSave) { Write-Warning 'The game wrote no AutoSave_Initial save of its first turn.'; $result = 'no first-turn save' }
}

# --- close the game --------------------------------------------------------------------------
$keepOpen = $LeaveGameOpen -or ($result -ne 'done' -and $result -ne 'saved' -and $result -notlike 'game*')
if ($keepOpen) {
    $open = Get-OurGame
    if ($open.Count) {
        Write-Step 'Leaving the game open so you can look. When you close it, this window collects the logs.'
        Set-KeepAwake $false   # nobody knows how long that takes
        foreach ($p in $open) { $p.WaitForExit() }
    }
} else {
    foreach ($p in Get-OurGame) {
        Write-Step "Closing the game (process $($p.Id))"
        [void]$p.CloseMainWindow()
        if (-not $p.WaitForExit(20000)) { Stop-Process -Id $p.Id -Force }
    }
}
Start-Sleep -Seconds 2
} finally {
    Set-KeepAwake $false
    # only once the game has closed: the game may write its ini as it exits
    if (-not (Get-OurGame).Count) { Restore-UserIni }
    else { Write-Warning "The game is still running, so CivilizationIV.ini keeps the run's AutoSaveInterval and window mode until the next run puts it back ($UserIniBackup)." }
}

# --- collect -----------------------------------------------------------------------------------
if (Test-Path -LiteralPath $RequestFile) {
    Remove-Item -LiteralPath $RequestFile
    Write-Step 'autorun.txt was never read by the game; removed it.'
}

$label = if ($doneTurn) { "T$fromTurn-T$doneTurn" } elseif ($result -eq 'saved') { "T$fromTurn start" } else { 'unfinished' }
$runDir = Join-Path $KeepDir ('{0:yyyy-MM-dd HHmm} {1}' -f $t0, $label)
New-Item -ItemType Directory -Path $runDir -Force | Out-Null
Copy-Item -Path (Join-Path $LogsDir '*') -Destination (New-Item -ItemType Directory -Path (Join-Path $runDir 'Logs') -Force) -Recurse -ErrorAction SilentlyContinue
foreach ($f in $StatusFiles) { if (Test-Path -LiteralPath $f) { Copy-Item -LiteralPath $f -Destination $runDir } }
Set-Content -LiteralPath (Join-Path $runDir 'run.txt') -Encoding Ascii -Value @(
    "request=$($Request -join '; ')", "seed=$Seed", "result=$result", "fromTurn=$fromTurn", "doneTurn=$doneTurn",
    "started=$($t0.ToString('s'))", "ended=$((Get-Date).ToString('s'))")
if ($finalSave) {
    # the run's save leaves OneDrive: moved (not copied) into the run folder and KeepDir, "Claude" in its name
    if ($result -eq 'saved') { $named = Join-Path $KeepDir ('Claude Japan T{0} seed {1} {2:yyyy-MM-dd HHmm}.CivBeyondSwordSave' -f $fromTurn, $Seed, $t0) }
    else { $named = Join-Path $KeepDir ('Claude Autorun {0} {1:yyyy-MM-dd HHmm}.CivBeyondSwordSave' -f $label, $t0) }
    Copy-Item -LiteralPath $finalSave.FullName -Destination (Join-Path $runDir ('Claude ' + $finalSave.Name))
    Move-Item -LiteralPath $finalSave.FullName -Destination $named
    Write-Step "Final save: $named"
}

if ($SaveTurn -gt 0) {
    $turnSave = Get-ChildItem -LiteralPath $AutoDir -Filter '*.CivBeyondSwordSave' -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $t0 } | Sort-Object LastWriteTime | Select-Object -Last 1
    if ($turnSave) {
        $dir = if ($SaveTurnDir) { $SaveTurnDir } else { $KeepDir }
        New-Item -ItemType Directory -Path $dir -Force | Out-Null
        $named = Join-Path $dir ('Claude T{0} {1:yyyy-MM-dd HHmm}.CivBeyondSwordSave' -f $SaveTurn, $t0)
        Move-Item -LiteralPath $turnSave.FullName -Destination $named
        Write-Step "Turn $SaveTurn save: $named"
    } else { Write-Warning "No autosave of turn $SaveTurn appeared." }
}

$py = Get-Command py -ErrorAction SilentlyContinue
$pyArgs = @('-3', '-I')
if (-not $py) { $py = Get-Command python -ErrorAction SilentlyContinue; $pyArgs = @('-I') }
if ($py) {
    & $py.Source @pyArgs (Join-Path $PSScriptRoot 'summarize_logs.py') (Join-Path $runDir 'Logs') (Join-Path $runDir 'summary.md') | Out-Null
    Write-Step "Summary: $(Join-Path $runDir 'summary.md')"
} else {
    Write-Warning 'Python 3 not found; no summary written.'
}

Write-Step "Result: $result. Run folder: $runDir"
if ($result -ne 'done' -and $result -ne 'saved') { exit 1 }
