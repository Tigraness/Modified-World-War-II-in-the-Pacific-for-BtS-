<#
.SYNOPSIS
Runs an autoplay of WWII in the Pacific+ and keeps the logs and the final save.

.DESCRIPTION
1. Writes autorun.txt into the mod folder.
2. Starts Civ4BeyondSword.exe with this mod loaded (mod="\WWII in the Pacific+").
3. You load a save from the game's menu (Single Player, Load Game). When the save is loaded, the mod
   reads and deletes autorun.txt and starts the Ctrl+A autoplay by itself
   (CvWWIIEventManager.ww2CheckAutorun). From here on nobody needs to touch anything.
4. Waits for "done <turn>" in autorun_status.txt, then for the autosave of that turn.
5. Closes the game it started (never one that was already running), copies the Logs folder, the
   final save and a log summary into My Games\Beyond the Sword\Autoruns\<time> T<from>-T<to>\,
   and puts the final save in Saves\single as "Autorun T<from>-T<to> <time>".

Why the save is loaded by hand (tried 12 Dec 2026): the game ignores a save path given when it
starts, with or without the mod loaded; /fxsload= only opens WorldBuilder scenarios ("Failed reading
worldbuilder file" on a save). A mod="\<folder>" argument does load the mod.

Needs cheat mode (CheatCode = chipotle in CivilizationIV.ini) and AutoSaveInterval = 1.
HidePythonExceptions = 1 is advised: a Python error popup would pause the run.

.EXAMPLE
.\Start-Autorun.ps1 -Turns 10

.EXAMPLE
.\Start-Autorun.ps1 -TargetTurn 60 -LeaveGameOpen
#>
[CmdletBinding()]
param(
    # How many turns to autoplay from the loaded save's turn (asked when neither this nor TargetTurn is given)
    [int]$Turns = 0,
    # Or: autoplay until this game turn starts
    [int]$TargetTurn = 0,
    # How long to wait for a save to be loaded in the game
    [int]$LoadMinutes = 30,
    # Give up on the autoplay after this long (the game is then left open so you can look)
    [int]$TimeoutMinutes = 180,
    # My Games\Beyond the Sword; found automatically when left out
    [string]$UserDir = '',
    # Leave the game running at the end instead of closing it
    [switch]$LeaveGameOpen
)

$ErrorActionPreference = 'Stop'

function Write-Step($Text) { Write-Host ("[{0:HH:mm:ss}] {1}" -f (Get-Date), $Text) }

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

# The game is 32-bit and may have its writes to Program Files redirected to the VirtualStore
$VirtualModDir = Join-Path $env:LOCALAPPDATA ('VirtualStore\' + $ModDir.Substring(3))
$RequestFile = Join-Path $ModDir 'autorun.txt'
$StatusFiles = @((Join-Path $ModDir 'autorun_status.txt'), (Join-Path $VirtualModDir 'autorun_status.txt'))

# --- how far -----------------------------------------------------------------------------------
if ($Turns -gt 0 -and $TargetTurn -gt 0) { throw 'Give -Turns or -TargetTurn, not both' }
if ($Turns -le 0 -and $TargetTurn -le 0) {
    $answer = Read-Host 'How many turns should the AI play? (Enter for 10)'
    if ($answer) {
        if (-not [int]::TryParse($answer, [ref]$Turns) -or $Turns -lt 1) { throw "Not a number of turns: $answer" }
    } else { $Turns = 10 }
}
if ($TargetTurn -gt 0) { $Request = "turn=$TargetTurn" } else { $Request = "turns=$Turns" }

# --- checks ------------------------------------------------------------------------------------
if (Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue) {
    throw 'Civilization IV: Beyond the Sword is already running. Close it first; this script only closes a game it started.'
}

$ini = Get-Content -LiteralPath (Join-Path $UserDir 'CivilizationIV.ini')
function Get-IniValue($Key) {
    $line = $ini | Where-Object { $_ -match "^\s*$Key\s*=" } | Select-Object -First 1
    if ($line) { return ($line -split '=', 2)[1].Trim() } else { return $null }
}
$cheat = Get-IniValue 'CheatCode'
if (-not $cheat -or $cheat -eq '0') { Write-Warning 'CheatCode is not set in CivilizationIV.ini; autoplay needs cheat mode (CheatCode = chipotle).' }
$autoSave = Get-IniValue 'AutoSaveInterval'
if ($autoSave -ne '1') { Write-Warning "AutoSaveInterval is '$autoSave'; with anything but 1 the target turn may not be autosaved, and no final save will be found." }
if ((Get-IniValue 'HidePythonExceptions') -eq '0') { Write-Warning 'HidePythonExceptions = 0: a Python error popup would pause the run until someone clicks it.' }

# --- start -------------------------------------------------------------------------------------
foreach ($f in $StatusFiles) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f } }
Set-Content -LiteralPath $RequestFile -Value $Request -Encoding Ascii
Write-Step "Wrote $RequestFile ($Request)"

$t0 = Get-Date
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

Write-Host ''
Write-Host '  >>> In the game: SINGLE PLAYER, then LOAD GAME, and pick your save. <<<' -ForegroundColor Yellow
Write-Host '  >>> Once it has loaded, the AI takes over by itself. Then leave it alone. <<<' -ForegroundColor Yellow
Write-Host ''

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
$lastStatus = ''; $lastAuto = ''
$deadline = $t0.AddMinutes($TimeoutMinutes)
while ($true) {
    Start-Sleep -Seconds 5
    # @() again here: a function returning a one-element array hands back the bare string, and
    # $status[-1] would then be its last character ("started 125 145" read as "5")
    $status = @(Get-Status)
    $last = if ($status.Count) { $status[-1] } else { '' }
    if ($last -ne $lastStatus) { Write-Step "Status: $last"; $lastStatus = $last }
    if ($status.Count -and $status[0] -match '^started (\d+) (\d+)') { $fromTurn = [int]$Matches[1] }
    if ($last -like 'failed*') { $result = 'failed'; break }
    if ($last -match '^done (\d+)') { $result = 'done'; $doneTurn = [int]$Matches[1]; break }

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
    if ((Get-Date) -gt $deadline) { $result = 'timeout'; break }
}

# --- final save --------------------------------------------------------------------------------
$finalSave = $null
if ($result -eq 'done') {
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

# --- close the game --------------------------------------------------------------------------
$keepOpen = $LeaveGameOpen -or ($result -ne 'done' -and $result -notlike 'game*')
if ($keepOpen) {
    $open = Get-OurGame
    if ($open.Count) {
        Write-Step 'Leaving the game open so you can look. When you close it, this window collects the logs.'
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

# --- collect -----------------------------------------------------------------------------------
if (Test-Path -LiteralPath $RequestFile) {
    Remove-Item -LiteralPath $RequestFile
    Write-Step 'autorun.txt was never read by the game; removed it.'
}

$label = if ($doneTurn) { "T$fromTurn-T$doneTurn" } else { 'unfinished' }
$runDir = Join-Path $UserDir ('Autoruns\{0:yyyy-MM-dd HHmm} {1}' -f $t0, $label)
New-Item -ItemType Directory -Path $runDir -Force | Out-Null
Copy-Item -Path (Join-Path $LogsDir '*') -Destination (New-Item -ItemType Directory -Path (Join-Path $runDir 'Logs') -Force) -Recurse -ErrorAction SilentlyContinue
foreach ($f in $StatusFiles) { if (Test-Path -LiteralPath $f) { Copy-Item -LiteralPath $f -Destination $runDir } }
Set-Content -LiteralPath (Join-Path $runDir 'run.txt') -Encoding Ascii -Value @(
    "request=$Request", "result=$result", "fromTurn=$fromTurn", "doneTurn=$doneTurn",
    "started=$($t0.ToString('s'))", "ended=$((Get-Date).ToString('s'))")
if ($finalSave) {
    Copy-Item -LiteralPath $finalSave.FullName -Destination $runDir
    $named = Join-Path $SingleDir ('Autorun {0} {1:yyyy-MM-dd HHmm}.CivBeyondSwordSave' -f $label, $t0)
    Copy-Item -LiteralPath $finalSave.FullName -Destination $named
    Write-Step "Final save: $named"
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
if ($result -ne 'done') { exit 1 }
