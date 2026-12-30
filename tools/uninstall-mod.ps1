<#
 uninstall-mod.ps1 - remove the mod from the Darner and VODKA mods folders.
 Usage:  powershell -File tools\uninstall-mod.ps1
 Close the game first. The small StashBreakdown folder (log, ini) is left; delete it if you like.
#>
$ErrorActionPreference = 'Stop'
foreach ($f in 'darner\mods', 'VODKA\mods') {
  $asi = Join-Path $env:LOCALAPPDATA "$f\StashBreakdown.asi"
  if (Test-Path -LiteralPath $asi) { Remove-Item -LiteralPath $asi -Force; Write-Output "Removed $asi" }
}
