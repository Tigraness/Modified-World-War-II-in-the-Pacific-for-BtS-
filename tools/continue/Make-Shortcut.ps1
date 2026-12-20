<#
.SYNOPSIS
Run once: puts the "WWII in the Pacific+ Continue" icon on the desktop (20 Dec 2026).
Double-clicking the icon runs Continue.ps1, which loads the newest autosave of this mod.
Run it again after moving the mod folder; it replaces the old icon. Nothing else is changed.
#>
$ErrorActionPreference = 'Stop'
$ModDir = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$ModName = Split-Path $ModDir -Leaf
$BtsDir = Split-Path (Split-Path $ModDir -Parent) -Parent
$Exe = Join-Path $BtsDir 'Civ4BeyondSword.exe'
$Continue = Join-Path $PSScriptRoot 'Continue.ps1'
if (-not (Test-Path -LiteralPath $Continue)) { throw "Not found: $Continue" }

# 20 Dec 2026: the first try made the icon but Tigran could not see it on the desktop, so the icon is
# also put in the Start menu (search "Continue"), and File Explorer opens with the new icon selected.
$Desktop = [Environment]::GetFolderPath('Desktop')   # the OneDrive desktop too, when Windows uses it
$Programs = [Environment]::GetFolderPath('Programs')   # Start menu
$wsh = New-Object -ComObject WScript.Shell
$made = @()
foreach ($dir in @($Desktop, $Programs)) {
$Link = Join-Path $dir ($ModName + ' Continue.lnk')
$s = $wsh.CreateShortcut($Link)
$s.TargetPath = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
$s.Arguments = '-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "' + $Continue + '"'
$s.WorkingDirectory = $PSScriptRoot
$s.WindowStyle = 7   # minimized, so the PowerShell window does not flash up before it hides
if (Test-Path -LiteralPath $Exe) { $s.IconLocation = $Exe + ',0' }
$s.Description = 'Load the newest autosave of ' + $ModName
$s.Save()
if (Test-Path -LiteralPath $Link) { $made += $Link; Write-Host "Made $Link" } else { Write-Warning "Windows did not keep $Link" }
}
if ($made.Count) { Start-Process explorer.exe -ArgumentList ('/select,"' + $made[0] + '"') }
