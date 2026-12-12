<#
.SYNOPSIS
Runs an unattended autoplay of WWII in the Pacific+ and keeps the logs and the final save.

.DESCRIPTION
1. Writes autorun.txt into the mod folder. When the game loads a save, the mod reads and deletes
   that file and starts the Ctrl+A autoplay by itself (CvWWIIEventManager.ww2CheckAutorun).
2. Starts Civ4BeyondSword.exe with the save, the same way double-clicking the save does.
3. Waits for "done <turn>" in autorun_status.txt, then for the autosave of that turn.
4. Closes the game it started (never one that was already running), copies the Logs folder, the
   final save and a log summary into My Games\Beyond the Sword\Autoruns\<time> <save> T<turn>\,
   and puts the final save in Saves\single as "Autorun <save> T<turn>".

Needs cheat mode (CheatCode = chipotle in CivilizationIV.ini) and AutoSaveInterval = 1.
HidePythonExceptions = 1 is advised: a Python error popup would pause the run.

.EXAMPLE
.\Start-Autorun.ps1 -Save "Gandhi AD-1946-Early February" -Turns 10

.EXAMPLE
.\Start-Autorun.ps1 -Save "C:\path\to\game.CivBeyondSwordSave" -TargetTurn 60 -LeaveGameOpen
#>
[CmdletBinding()]
param(
    # A save: a full path, or a name in Saves\single or Saves\single\auto (extension optional).
    # Left out, the script lists the newest saves and asks (this is what "Run Autorun.cmd" does).
    [string]$Save = '',
    # How many turns to autoplay from the save's turn (default 10 when TargetTurn is not given)
    [int]$Turns = 0,
    # Or: autoplay until this game turn starts
    [int]$TargetTurn = 0,
    # Give up after this long (the game is then left open so you can look)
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

# --- asking, when started without a save (Run Autorun.cmd) -------------------------------------
if (-not $Save) {
    # only saves of this mod: a save names its mod folder in its first bytes
    $modTag = 'Mods\' + (Split-Path $ModDir -Leaf) + '\'
    $recent = @(Get-ChildItem -LiteralPath $SingleDir -Filter '*.CivBeyondSwordSave' -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Where-Object {
            $fs = [IO.File]::OpenRead($_.FullName)
            try { $buf = New-Object byte[] 300; $n = $fs.Read($buf, 0, 300) } finally { $fs.Close() }
            [Text.Encoding]::ASCII.GetString($buf, 0, $n).Contains($modTag)
        } | Select-Object -First 10)
    if (-not $recent.Count) { throw "No saves of this mod found in $SingleDir" }
    Write-Host ''
    Write-Host 'Newest saves:'
    for ($i = 0; $i -lt $recent.Count; $i++) {
        Write-Host ('  {0,2}. {1}   ({2:d MMM HH:mm})' -f ($i + 1), $recent[$i].BaseName, $recent[$i].LastWriteTime)
    }
    Write-Host ''
    $answer = Read-Host 'Number of the save to play (Enter for 1)'
    if (-not $answer) { $answer = '1' }
    $n = 0
    if (-not [int]::TryParse($answer, [ref]$n) -or $n -lt 1 -or $n -gt $recent.Count) { throw "Not a number from the list: $answer" }
    $Save = $recent[$n - 1].FullName
    if ($Turns -le 0 -and $TargetTurn -le 0) {
        $answer = Read-Host 'How many turns should the AI play? (Enter for 10)'
        if ($answer) {
            if (-not [int]::TryParse($answer, [ref]$Turns) -or $Turns -lt 1) { throw "Not a number of turns: $answer" }
        }
    }
    Write-Host ''
}

# --- the save ----------------------------------------------------------------------------------
$SavePath = $null
if (Test-Path -LiteralPath $Save -PathType Leaf) {
    $SavePath = (Resolve-Path -LiteralPath $Save).Path
} else {
    $name = $Save
    if ($name -notlike '*.CivBeyondSwordSave') { $name += '.CivBeyondSwordSave' }
    foreach ($dir in @($SingleDir, $AutoDir)) {
        $p = Join-Path $dir $name
        if (Test-Path -LiteralPath $p) { $SavePath = $p; break }
    }
}
if (-not $SavePath) { throw "Save not found: $Save (looked in $SingleDir and $AutoDir)" }
$SaveBase = [IO.Path]::GetFileNameWithoutExtension($SavePath)

if ($Turns -gt 0 -and $TargetTurn -gt 0) { throw 'Give -Turns or -TargetTurn, not both' }
if ($TargetTurn -gt 0) { $Request = "turn=$TargetTurn" }
else {
    if ($Turns -le 0) { $Turns = 10 }
    $Request = "turns=$Turns"
}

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
Write-Step "Starting the game with $SavePath"
Start-Process -FilePath $Exe -ArgumentList ('"' + $SavePath + '"') -WorkingDirectory $BtsDir | Out-Null

# Only game processes that started after this script launched one (the game may restart itself
# to load the mod, so the first process is not followed by its id)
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

$result = $null; $doneTurn = 0
$seenGame = $false; $goneSince = $null
$lastStatus = ''; $lastAuto = ''
$deadline = $t0.AddMinutes($TimeoutMinutes)
while ($true) {
    Start-Sleep -Seconds 5
    $status = Get-Status
    $last = if ($status.Count) { $status[-1] } else { '' }
    if ($last -ne $lastStatus) { Write-Step "Status: $last"; $lastStatus = $last }
    if ($last -like 'failed*') { $result = 'failed'; break }
    if ($last -match '^done (\d+)') { $result = 'done'; $doneTurn = [int]$Matches[1]; break }

    $newest = Get-ChildItem -LiteralPath $AutoDir -Filter '*.CivBeyondSwordSave' -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $t0 } | Sort-Object LastWriteTime | Select-Object -Last 1
    if ($newest -and $newest.Name -ne $lastAuto) { Write-Step "Autosave: $($newest.Name)"; $lastAuto = $newest.Name }

    if ((Get-OurGame).Count) { $seenGame = $true; $goneSince = $null }
    elseif (-not $goneSince) { $goneSince = Get-Date }
    if ($goneSince -and ((Get-Date) - $goneSince).TotalSeconds -gt 60) {
        $result = if ($seenGame) { 'game closed or crashed' } else { 'game did not start' }
        break
    }
    if (-not $status.Count -and ((Get-Date) - $t0).TotalMinutes -gt 10) {
        $result = 'autoplay never started (no status after 10 minutes; did the save open in the game?)'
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
    Write-Step 'Leaving the game open.'
} else {
    foreach ($p in Get-OurGame) {
        Write-Step "Closing the game (process $($p.Id))"
        [void]$p.CloseMainWindow()
        if (-not $p.WaitForExit(20000)) { Stop-Process -Id $p.Id -Force }
    }
}

# --- collect -----------------------------------------------------------------------------------
if (Test-Path -LiteralPath $RequestFile) {
    Remove-Item -LiteralPath $RequestFile
    Write-Step 'autorun.txt was never read by the game; removed it.'
}

$label = if ($doneTurn) { "T$doneTurn" } else { 'unfinished' }
$runDir = Join-Path $UserDir ('Autoruns\{0:yyyy-MM-dd HHmm} {1} {2}' -f $t0, $SaveBase, $label)
New-Item -ItemType Directory -Path $runDir -Force | Out-Null
Copy-Item -Path (Join-Path $LogsDir '*') -Destination (New-Item -ItemType Directory -Path (Join-Path $runDir 'Logs') -Force) -Recurse -ErrorAction SilentlyContinue
foreach ($f in $StatusFiles) { if (Test-Path -LiteralPath $f) { Copy-Item -LiteralPath $f -Destination $runDir } }
Set-Content -LiteralPath (Join-Path $runDir 'run.txt') -Encoding Ascii -Value @(
    "save=$SavePath", "request=$Request", "result=$result", "started=$($t0.ToString('s'))", "ended=$((Get-Date).ToString('s'))")
if ($finalSave) {
    Copy-Item -LiteralPath $finalSave.FullName -Destination $runDir
    $named = Join-Path $SingleDir ("Autorun $SaveBase T$doneTurn.CivBeyondSwordSave")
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
