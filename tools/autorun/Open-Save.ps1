<#
Opens a save of this mod straight into the game (build 29, 16 Dec 2026, Tigran: "double click on any save from
the mod and it loads the mod and save without going to civ4 menu").

Windows runs this for a double-clicked .CivBeyondSwordSave once "Save Double-Click.cmd" (mod folder) has
turned it on. A save of this mod (its first line names Mods\<this folder>\) is loaded the hands-free autorun
way: autorun.txt "load=<save>" and "play=1", the mod ini set to start the scenario from the one-button menu,
Enter pressed on PLAY NOW!, then the mod loads the save and leaves it to the player (no autoplay). The mod ini
and the PublicMaps copy are put back as soon as the mod answers. CivilizationIV.ini is not touched.
Any other save is opened as before: Civ4BeyondSword.exe "<save>".
-NewGame (desktop icon "WWII in the Pacific+ New Game", 19 Dec 2026): no save, the same way into a new
game of the scenario as Japan (PLAY NOW! always seats Japan), turn 22.
#>
param([string]$Save = '', [switch]$NewGame)
$ErrorActionPreference = 'Stop'
$ModDir = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$ModName = Split-Path $ModDir -Leaf
$BtsDir = Split-Path (Split-Path $ModDir -Parent) -Parent
$Exe = Join-Path $BtsDir 'Civ4BeyondSword.exe'

function Show-Message($Text) {
    Add-Type -AssemblyName System.Windows.Forms
    [void][System.Windows.Forms.MessageBox]::Show($Text, 'WWII in the Pacific+')
}

if (-not $NewGame -and -not $Save) { throw 'Give -Save <file> or -NewGame' }
# Which mod made the save: its first bytes hold "Mods\<folder>\" (nothing for a save of the plain game)
$ours = $true
if (-not $NewGame) {
    $head = New-Object byte[] 300
    $fs = [IO.File]::OpenRead($Save); try { [void]$fs.Read($head, 0, 300) } finally { $fs.Close() }
    $ours = [Text.Encoding]::GetEncoding(28591).GetString($head).Contains('Mods\' + $ModName + '\')
}
if (-not $ours) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Exe; $psi.Arguments = '"' + $Save + '"'; $psi.WorkingDirectory = $BtsDir; $psi.UseShellExecute = $false
    [void][System.Diagnostics.Process]::Start($psi)
    return
}
if (Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue) {
    Show-Message 'Civilization IV is already running. Close it first, then try again.'
    return
}

$ModIni = Join-Path $ModDir ($ModName + '.ini')
$ModIniBackup = Join-Path $ModDir ($ModName + '.ini.autorun-backup')
$ScenarioName = 'Pacific War+.CivBeyondSwordWBSave'
$PublicMaps = Join-Path $ModDir 'PublicMaps'
$PublicMapsMarker = Join-Path $PublicMaps 'made-by-autorun.txt'
$RequestFile = Join-Path $ModDir 'autorun.txt'
$VirtualModDir = Join-Path $env:LOCALAPPDATA ('VirtualStore\' + $ModDir.Substring(3))
$StatusFiles = @((Join-Path $ModDir 'autorun_status.txt'), (Join-Path $VirtualModDir 'autorun_status.txt'))
$RequestFiles = @($RequestFile, (Join-Path $VirtualModDir 'autorun.txt'))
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
Restore-ModStart   # left over from a run that was cut off
if (Test-Path -LiteralPath $PublicMaps) { Show-Message "$PublicMaps is in the way; the save cannot be opened this way."; return }
foreach ($f in $StatusFiles + $RequestFiles) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f } }

$userDir = @((Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Beyond the Sword'),
    (Join-Path $env:USERPROFILE 'OneDrive\Documents\My Games\Beyond the Sword'),
    (Join-Path $env:USERPROFILE 'Documents\My Games\Beyond the Sword')) |
    Where-Object { Test-Path (Join-Path $_ 'CivilizationIV.ini') } | Select-Object -First 1
$QuickSlot = Join-Path ([string]$userDir) 'Saves\single\quick\QuickSave.CivBeyondSwordSave'
if ($NewGame) { $request = @('play=1') } else { $request = @("load=$((Resolve-Path -LiteralPath $Save).Path)", 'play=1', "quick=$QuickSlot") }
Set-Content -LiteralPath $RequestFile -Value $request -Encoding Ascii
Copy-Item -LiteralPath $ModIni -Destination $ModIniBackup
$text = [IO.File]::ReadAllText($ModIni)
$new = $text -replace '(?m)^(\s*SkipMainMenu\s*=).*?(\r?)$', '$1 1$2' -replace '(?m)^(\s*ForceScenario\s*=).*?(\r?)$', ('$1 ' + $ScenarioName + '$2')
[IO.File]::WriteAllText($ModIni, $new)
New-Item -ItemType Directory -Path $PublicMaps | Out-Null
Set-Content -LiteralPath $PublicMapsMarker -Value 'Made by Open-Save.ps1 to open a save; removed once it loads.' -Encoding Ascii
[IO.File]::WriteAllText((Join-Path $PublicMaps $ScenarioName), [IO.File]::ReadAllText((Join-Path $ModDir ('PrivateMaps\' + $ScenarioName))))

$t0 = Get-Date
try {
    # the game makes the folder "Mods\" + the value without its first character, so the value is "\<folder>"
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Exe; $psi.Arguments = 'mod="\' + $ModName + '"'; $psi.WorkingDirectory = $BtsDir; $psi.UseShellExecute = $false
    [void][System.Diagnostics.Process]::Start($psi)
    $wsh = New-Object -ComObject WScript.Shell
    $initLog = Join-Path ([string]$userDir) 'Logs\init.log'
    $lastEnter = Get-Date; $seen = $false
    while (((Get-Date) - $t0).TotalMinutes -lt 10) {
        Start-Sleep -Seconds 3
        $games = @(Get-Process -Name 'Civ4BeyondSword' -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $t0.AddSeconds(-5) })
        if ($games.Count) { $seen = $true } elseif ($seen -or ((Get-Date) - $t0).TotalMinutes -gt 2) { break }
        $status = @(Get-Status)
        if ($status.Count) { Restore-ModStart }
        if ($status -match '^(playing|failed)') { break }
        # PLAY NOW!: the game restarts itself once at start-up, so wait for a window whose init.log reached the menu
        if (-not $status.Count -and ((Get-Date) - $lastEnter).TotalSeconds -ge 10) {
            $g = $games | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -Last 1
            if ($g -and (Test-Path $initLog) -and (Get-Item $initLog).LastWriteTime -ge $t0 -and
                (Select-String -LiteralPath $initLog -Pattern 'Begin MenuManager' -Quiet)) {
                if ($wsh.AppActivate($g.Id)) { Start-Sleep -Milliseconds 500; $wsh.SendKeys('{ENTER}') }
                $lastEnter = Get-Date
            }
        }
    }
    if (@(Get-Status) -match '^failed') { Show-Message ("The game did not start: " + ((@(Get-Status) -match '^failed') -join ' ')) }
} finally {
    Restore-ModStart
    Restore-QuickSlot
    foreach ($f in $StatusFiles + $RequestFiles) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -ErrorAction SilentlyContinue } }
}
