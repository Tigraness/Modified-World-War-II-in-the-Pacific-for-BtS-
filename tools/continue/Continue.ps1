<#
.SYNOPSIS
Continue (desktop icon "WWII in the Pacific+ Continue", 20 Dec 2026, Tigran: double-click it and it loads the
latest autosave of this mod).

.DESCRIPTION
1. If Civilization IV is already running (an autorun, or a game you have open), or an autorun or another
   Continue is starting, it says so in a small box and does nothing else.
2. Looks in Saves\single\auto for the newest autosave made by this mod. Autosaves of every mod and of the
   plain game share that folder, so a save counts only if its first bytes name Mods\<this folder>\
   (the same test Open-Save.ps1 uses). Autosaves written while one of Claude's autoruns was running are
   left out: each run's run.txt in Saves\single\Claude\Autoruns gives its start and end times.
3. Full screen: if an autorun was cut off and left CivilizationIV.ini in window mode (the backup
   CivilizationIV.ini.autorun-backup is still there), the ini is put back first, as the next autorun would.
   If FullScreen is still 0 after that, it is set to 1.
4. Loads that save the way Open-Save.ps1 does for a double-clicked save (build 29): the game starts with
   the mod, the one-button scenario menu is pressed for you, and the mod loads the save and leaves it to
   you (no autoplay). Unlike Open-Save.ps1, the game window is left alone once it is past the menu, so a
   full-screen game does not lose the focus and minimize itself while it loads (see Start-ModLoad).
5. If there is no autosave of this mod, it says so and starts the mod to its main menu.

The game cannot be told to load a save when it starts (tried 12 Dec 2026, see Start-Autorun.ps1), which
is why the load goes through the mod's autorun.txt "load=" line, as in Open-Save.ps1.

.EXAMPLE
.\Continue.ps1
.EXAMPLE
.\Continue.ps1 -List
Only shows which autosave it would load (and why the newer ones were skipped); starts nothing.
#>
param(
    # My Games\Beyond the Sword; found automatically when left out
    [string]$UserDir = '',
    # Show which autosave would be loaded, start nothing, change nothing
    [switch]$List
)
$ErrorActionPreference = 'Stop'
$Title = 'WWII in the Pacific+ Continue'

function Show-Message($Text) {
    if ($List) { Write-Host $Text; return }
    Add-Type -AssemblyName System.Windows.Forms
    # TopMost owner, so the box is not hidden behind other windows when the console is hidden
    $owner = New-Object System.Windows.Forms.Form
    $owner.TopMost = $true
    try { [void][System.Windows.Forms.MessageBox]::Show($owner, $Text, $Title) } finally { $owner.Dispose() }
}

# The same test as Open-Save.ps1, so a save picked here is also loaded with the mod there:
# the first 300 bytes of a save of this mod hold "Mods\<folder>\"
function Test-OurSave([string]$Path, [string]$ModName) {
    $head = New-Object byte[] 300
    $fs = [IO.File]::OpenRead($Path)
    try { [void]$fs.Read($head, 0, 300) } finally { $fs.Close() }
    return [Text.Encoding]::GetEncoding(28591).GetString($head).Contains('Mods\' + $ModName + '\')
}

# Start and end of each of Claude's autoruns, from run.txt in each run folder
function Get-AutorunWindows([string]$KeepDir) {
    $out = @()
    if (-not (Test-Path -LiteralPath $KeepDir)) { return $out }
    foreach ($f in @(Get-ChildItem -LiteralPath $KeepDir -Filter 'run.txt' -Recurse -File -ErrorAction SilentlyContinue)) {
        $started = $null; $ended = $null
        foreach ($line in @(Get-Content -LiteralPath $f.FullName -ErrorAction SilentlyContinue)) {
            $d = [datetime]::MinValue
            if ($line -match '^started=(.+)$' -and [datetime]::TryParse($Matches[1].Trim(), [ref]$d)) { $started = $d }
            if ($line -match '^ended=(.+)$' -and [datetime]::TryParse($Matches[1].Trim(), [ref]$d)) { $ended = $d }
        }
        if ($started -and $ended) { $out += New-Object PSObject -Property @{ From = $started.AddMinutes(-1); To = $ended.AddMinutes(2) } }
    }
    return $out
}

# --- the load (20 Dec 2026) ---------------------------------------------------------------------------
# A copy of Open-Save.ps1's hands-free load with one change. Tigran's first tries: the full-screen game
# started to load, minimized itself, and crashed when he brought it back. Open-Save.ps1 brings the game
# to the front and presses Enter every 10 seconds until the mod answers, also while the game is already
# past the one-button menu and loading; a full-screen game that loses the focus to its own loading box
# or another window minimizes itself (Start-Autorun.ps1 notes the same, which is why autoruns play in a
# window), and a full-screen game brought back while it loads can crash. So here:
#  - the game may take the foreground when it starts (AllowSetForegroundWindow; the Steam game restarts
#    itself once at start-up, and the restarted game would otherwise open behind other windows);
#  - Enter is pressed only until the game has left the menu (the throwaway game's first autosave or a
#    status line shows it), at most 6 times, 15 seconds apart, and the game is only brought to the front
#    when it is not already there;
#  - after that the game window is never touched again;
#  - each step goes to Logs\continue.log, so a failed try can be looked at.
Add-Type -Namespace Continue -Name Win -MemberDefinition @'
[DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow();
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr hWnd, out uint pid);
[DllImport("user32.dll")] public static extern bool IsIconic(System.IntPtr hWnd);
[DllImport("user32.dll")] public static extern bool AllowSetForegroundWindow(int dwProcessId);
'@

function Start-ModLoad([string]$SavePath) {
    $ModIni = Join-Path $ModDir ($ModName + '.ini')
    $ModIniBackup = Join-Path $ModDir ($ModName + '.ini.autorun-backup')
    $ScenarioName = 'Pacific War+.CivBeyondSwordWBSave'
    $PublicMaps = Join-Path $ModDir 'PublicMaps'
    $PublicMapsMarker = Join-Path $PublicMaps 'made-by-autorun.txt'
    $RequestFile = Join-Path $ModDir 'autorun.txt'
    $VirtualModDir = Join-Path $env:LOCALAPPDATA ('VirtualStore\' + $ModDir.Substring(3))
    $StatusFiles = @((Join-Path $ModDir 'autorun_status.txt'), (Join-Path $VirtualModDir 'autorun_status.txt'))
    $RequestFiles = @($RequestFile, (Join-Path $VirtualModDir 'autorun.txt'))
    $LogsDir = Join-Path $UserDir 'Logs'
    $initLog = Join-Path $LogsDir 'init.log'
    $script:LogFile = Join-Path $LogsDir 'continue.log'
    $QuickSlot = Join-Path $UserDir 'Saves\single\quick\QuickSave.CivBeyondSwordSave'
    function Restore-ModStart {
        if (Test-Path -LiteralPath $ModIniBackup) {
            Copy-Item -LiteralPath $ModIniBackup -Destination $ModIni -Force
            Remove-Item -LiteralPath $ModIniBackup
        }
        if (Test-Path -LiteralPath $PublicMapsMarker) { Remove-Item -LiteralPath $PublicMaps -Recurse -Force }
    }
    function Get-Status {
        foreach ($f in $StatusFiles) { if (Test-Path -LiteralPath $f) { return @(Get-Content -LiteralPath $f) } }
        return @()
    }
    # build 30: the mod loads the save through the QuickSave slot and puts Tigran's own QuickSave back once it
    # has loaded; if the game closed before that, it is put back here
    function Restore-QuickSlot {
        if (Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue) { return }
        $backup = $QuickSlot + '.ww2-backup'; $none = $QuickSlot + '.ww2-backup-none'
        if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $QuickSlot -Force }
        elseif (Test-Path -LiteralPath $none) { Remove-Item -LiteralPath $QuickSlot -ErrorAction SilentlyContinue; Remove-Item -LiteralPath $none }
    }
    function Write-Log($Text) {
        try { Add-Content -LiteralPath $script:LogFile -Value ('{0:yyyy-MM-dd HH:mm:ss} {1}' -f (Get-Date), $Text) -Encoding Ascii } catch { }
    }

    Restore-ModStart   # left over from a run that was cut off
    if (Test-Path -LiteralPath $PublicMaps) { throw "$PublicMaps is in the way; the save cannot be opened this way." }
    foreach ($f in $StatusFiles + $RequestFiles) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f } }
    if (Test-Path -LiteralPath $LogsDir) { Set-Content -LiteralPath $script:LogFile -Value "Continue: $SavePath" -Encoding Ascii }

    Set-Content -LiteralPath $RequestFile -Value @("load=$SavePath", 'play=1', "quick=$QuickSlot") -Encoding Ascii
    Copy-Item -LiteralPath $ModIni -Destination $ModIniBackup
    $text = [IO.File]::ReadAllText($ModIni)
    $new = $text -replace '(?m)^(\s*SkipMainMenu\s*=).*?(\r?)$', '$1 1$2' -replace '(?m)^(\s*ForceScenario\s*=).*?(\r?)$', ('$1 ' + $ScenarioName + '$2')
    [IO.File]::WriteAllText($ModIni, $new)
    New-Item -ItemType Directory -Path $PublicMaps | Out-Null
    Set-Content -LiteralPath $PublicMapsMarker -Value 'Made by Continue.ps1 to open a save; removed once it loads.' -Encoding Ascii
    [IO.File]::WriteAllText((Join-Path $PublicMaps $ScenarioName), [IO.File]::ReadAllText((Join-Path $ModDir ('PrivateMaps\' + $ScenarioName))))

    $t0 = Get-Date
    try {
        [void][Continue.Win]::AllowSetForegroundWindow(-1)   # ASFW_ANY
        # the game makes the folder "Mods\" + the value without its first character, so the value is "\<folder>"
        $psi = New-Object System.Diagnostics.ProcessStartInfo
        $psi.FileName = $Exe; $psi.Arguments = 'mod="\' + $ModName + '"'; $psi.WorkingDirectory = $BtsDir; $psi.UseShellExecute = $false
        [void][System.Diagnostics.Process]::Start($psi)
        Write-Log 'game started'
        $wsh = New-Object -ComObject WScript.Shell
        $seen = $false; $begun = $false; $enters = 0; $lastEnter = [datetime]::MinValue; $iconicLogged = $false; $lastStatus = ''
        while (((Get-Date) - $t0).TotalMinutes -lt 10) {
            Start-Sleep -Seconds 2
            $games = @(Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $t0.AddSeconds(-5) })
            if ($games.Count) { $seen = $true } elseif ($seen -or ((Get-Date) - $t0).TotalMinutes -gt 2) { Write-Log 'game gone'; break }
            $status = @(Get-Status)
            if ($status.Count) {
                Restore-ModStart
                if ($status[-1] -ne $lastStatus) { $lastStatus = $status[-1]; Write-Log ('status: ' + $lastStatus) }
            }
            if ($status -match '^(playing|failed)') { break }
            $g = $games | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -Last 1
            if (-not $begun) {
                # the throwaway game has started once it wrote its first autosave, or the mod wrote a status line
                $initial = Get-ChildItem -LiteralPath $AutoDir -Filter 'AutoSave_Initial_*.CivBeyondSwordSave' -File -ErrorAction SilentlyContinue |
                    Where-Object { $_.LastWriteTime -ge $t0 } | Select-Object -First 1
                if ($status.Count -or $initial) { $begun = $true; Write-Log 'past the menu: the game window is left alone from now on'; continue }
                # PLAY NOW!: only a window whose init.log reached the menu (the game restarts itself once at start-up)
                if ($g -and $enters -lt 6 -and ((Get-Date) - $lastEnter).TotalSeconds -ge 15 -and (Test-Path $initLog) -and
                    (Get-Item $initLog).LastWriteTime -ge $t0 -and (Select-String -LiteralPath $initLog -Pattern 'Begin MenuManager' -Quiet)) {
                    [uint32]$fgPid = 0
                    [void][Continue.Win]::GetWindowThreadProcessId([Continue.Win]::GetForegroundWindow(), [ref]$fgPid)
                    if ($fgPid -eq [uint32]$g.Id) { $wsh.SendKeys('{ENTER}'); Write-Log 'Enter pressed (game was in front)' }
                    elseif ($wsh.AppActivate($g.Id)) { Start-Sleep -Milliseconds 500; $wsh.SendKeys('{ENTER}'); Write-Log 'Enter pressed (game brought to the front first)' }
                    else { Write-Log 'could not bring the game to the front' }
                    $enters++; $lastEnter = Get-Date
                }
            } elseif ($g -and -not $iconicLogged -and [Continue.Win]::IsIconic($g.MainWindowHandle)) {
                $iconicLogged = $true; Write-Log 'the game window minimized itself while loading'
            }
        }
        if (@(Get-Status) -match '^failed') { Show-Message ("The save did not load: " + ((@(Get-Status) -match '^failed') -join ' ')) }
    } finally {
        Restore-ModStart
        Restore-QuickSlot
        foreach ($f in $StatusFiles + $RequestFiles) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -ErrorAction SilentlyContinue } }
        # the throwaway game's own first autosave (empty map, a few KB) is of no use: removed
        foreach ($f in @(Get-ChildItem -LiteralPath $AutoDir -Filter 'AutoSave_Initial_*.CivBeyondSwordSave' -File -ErrorAction SilentlyContinue |
                Where-Object { $_.LastWriteTime -ge $t0 -and $_.Length -lt 100KB })) {
            Remove-Item -LiteralPath $f.FullName -ErrorAction SilentlyContinue
            Write-Log ('removed the throwaway autosave ' + $f.Name)
        }
        Write-Log 'done'
    }
}

try {
    # --- paths (as in Start-Autorun.ps1 and Open-Save.ps1) -----------------------------------------
    $ModDir = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
    $ModName = Split-Path $ModDir -Leaf
    $BtsDir = Split-Path (Split-Path $ModDir -Parent) -Parent
    $Exe = Join-Path $BtsDir 'Civ4BeyondSword.exe'
    if (-not $UserDir) {
        $UserDir = @((Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Beyond the Sword'),
            (Join-Path $env:USERPROFILE 'OneDrive\Documents\My Games\Beyond the Sword'),
            (Join-Path $env:USERPROFILE 'Documents\My Games\Beyond the Sword')) |
            Where-Object { Test-Path (Join-Path $_ 'CivilizationIV.ini') } | Select-Object -First 1
        if (-not $UserDir) { throw 'My Games\Beyond the Sword (with CivilizationIV.ini) was not found.' }
    }
    $SingleDir = Join-Path $UserDir 'Saves\single'
    $AutoDir = Join-Path $SingleDir 'auto'
    $KeepDir = Join-Path $SingleDir 'Claude\Autoruns'

    # --- 1. is the game, an autorun or another Continue already going? -----------------------------
    if (-not $List) {
        if (Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue) {
            Show-Message 'Civilization IV is already running (a game or an autorun). Close it first, then double-click Continue again.'
            return
        }
        $busy = @()
        try {
            $busy = @(Get-CimInstance Win32_Process -Filter "Name = 'powershell.exe' OR Name = 'pwsh.exe'" -ErrorAction Stop |
                Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -match '(Start-Autorun|Open-Save|Continue)\.ps1' })
        } catch { $busy = @() }   # only a courtesy check; go on if Windows will not tell
        if ($busy | Where-Object { $_.CommandLine -match 'Start-Autorun\.ps1' }) {
            Show-Message 'An autorun is running or about to start the game. Let it finish (or close its window), then double-click Continue again.'
            return
        }
        if ($busy.Count) {
            Show-Message 'The game is already being started (Continue or a double-clicked save). Give it a moment.'
            return
        }
    }

    # --- 2. the newest autosave of this mod ---------------------------------------------------------
    $windows = @(Get-AutorunWindows $KeepDir)
    $saves = @(Get-ChildItem -LiteralPath $AutoDir -Filter '*.CivBeyondSwordSave' -File -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending)
    # 20 Dec 2026 (Tigran: "Yes"): with no autosave from his own play, the newest autosave of an autorun
    # is loaded instead of the main menu ($autorunPick, see below), and a box says so first
    $pick = $null; $autorunPick = $null; $skipped = @()
    foreach ($s in $saves) {
        $inRun = $false
        foreach ($w in $windows) { if ($s.LastWriteTime -ge $w.From -and $s.LastWriteTime -le $w.To) { $inRun = $true; break } }
        # 20 Dec 2026: the throwaway game of a load (Continue, Open-Save, an autorun from a save) leaves a tiny
        # AutoSave_Initial (3 KB, AD-0001) of an empty map; Continue picked one and Tigran was "defeated" at once.
        # A real save of this mod is over 500 KB.
        if ($s.Length -lt 100KB) { $skipped += "$($s.Name), $($s.LastWriteTime.ToString('MMM d HH:mm')) (too small to be a real game: a throwaway start)"; continue }
        $ours = $false
        try { $ours = Test-OurSave $s.FullName $ModName } catch { $skipped += "$($s.Name), $($s.LastWriteTime.ToString('MMM d HH:mm')) (could not be read)"; continue }
        if (-not $ours) { $skipped += "$($s.Name), $($s.LastWriteTime.ToString('MMM d HH:mm')) (another mod or the plain game)"; continue }
        if ($inRun) {
            $skipped += "$($s.Name), $($s.LastWriteTime.ToString('MMM d HH:mm')) (made during one of Claude's autoruns)"
            continue
        }
        $pick = $s; break
    }
    # The fallback is the autorun's own final save ("Claude Autorun ..." in Saves\single\Claude\Autoruns), not the
    # game's autosave in auto: Tigran's first try (20 Dec 2026) crashed on AutoSave_AD-1946-Early February, written
    # by the game while the autoplay was running, but the run's final save of the same turn loaded fine.
    if (Test-Path -LiteralPath $KeepDir) {
        foreach ($f in @(Get-ChildItem -LiteralPath $KeepDir -Filter 'Claude Autorun *.CivBeyondSwordSave' -File -ErrorAction SilentlyContinue |
                Sort-Object LastWriteTime -Descending)) {
            $ok = $false
            try { $ok = Test-OurSave $f.FullName $ModName } catch { $ok = $false }
            if ($ok) { $autorunPick = $f; break }
        }
    }
    $fromAutorun = $false
    if (-not $pick -and $autorunPick) { $pick = $autorunPick; $fromAutorun = $true }

    if ($List) {
        Write-Host "Autosave folder: $AutoDir ($($saves.Count) autosaves)"
        foreach ($k in $skipped) { Write-Host "  skipped: $k" }
        if ($pick) { Write-Host ("Would load: {0} ({1:yyyy-MM-dd HH:mm}){2}" -f $pick.Name, $pick.LastWriteTime, $(if ($fromAutorun) { ", the newest autorun's final save: no autosave from your own play" } else { '' })) }
        else { Write-Host "No autosave of $ModName found: Continue would start the mod's main menu." }
        return
    }

    # --- 3. full screen -----------------------------------------------------------------------------
    $UserIni = Join-Path $UserDir 'CivilizationIV.ini'
    $UserIniBackup = $UserIni + '.autorun-backup'
    if (Test-Path -LiteralPath $UserIniBackup) {
        # left by an autorun that was cut off (Start-Autorun.ps1 puts it back the same way)
        Copy-Item -LiteralPath $UserIniBackup -Destination $UserIni -Force
        Remove-Item -LiteralPath $UserIniBackup
    }
    # read and written as ANSI, like Mod At Start.cmd, so nothing else in the ini changes
    $ansi = [Text.Encoding]::Default
    $iniText = [IO.File]::ReadAllText($UserIni, $ansi)
    if ($iniText -match '(?m)^[ \t]*FullScreen[ \t]*=[ \t]*0[ \t]*\r?$') {
        [IO.File]::WriteAllText($UserIni, ($iniText -replace '(?m)^([ \t]*FullScreen[ \t]*=)[^\r\n]*', '${1} 1'), $ansi)
    }

    # --- 4. load it, or 5. start the mod --------------------------------------------------------------
    if ($pick) {
        if (-not (Test-Path -LiteralPath $Exe)) { throw "Civ4BeyondSword.exe not found in $BtsDir" }
        if ($fromAutorun) {
            Show-Message ("There is no autosave from your own play of $ModName yet, so the final save of Claude's newest autorun will load:`n`n" +
                $pick.Name + ", " + $pick.LastWriteTime.ToString('MMM d HH:mm'))
        }
        Start-ModLoad (Resolve-Path -LiteralPath $pick.FullName).Path
    } else {
        if (-not (Test-Path -LiteralPath $Exe)) { throw "Civ4BeyondSword.exe not found in $BtsDir" }
        # 20 Dec 2026: say what was found, so a wrong skip can be seen at once
        $why = "Autosaves there: $($saves.Count)."
        if ($skipped.Count) { $why += "`nNewest ones skipped:`n" + (($skipped | Select-Object -First 4) -join "`n") }
        Show-Message ("No autosave of $ModName was found in`n$AutoDir`n`n$why`n`nThe mod will start at its main menu instead.")
        # the game makes the folder "Mods\" + the value without its first character, so the value is "\<folder>"
        $psi = New-Object System.Diagnostics.ProcessStartInfo
        $psi.FileName = $Exe; $psi.Arguments = 'mod="\' + $ModName + '"'; $psi.WorkingDirectory = $BtsDir; $psi.UseShellExecute = $false
        [void][System.Diagnostics.Process]::Start($psi)
    }
} catch {
    Show-Message ("Continue stopped: " + $_.Exception.Message)
    exit 1
}
