<#
 install-mod.ps1 - copy the mod into the Darner and/or VODKA mods folder.
 Usage:  powershell -File tools\install-mod.ps1 [-Runner Darner|Vodka|Both] [-Build]
 Close the game first. Saves and other mods are not touched.
#>
param([ValidateSet('Darner', 'Vodka', 'Both')][string]$Runner = 'Darner', [switch]$Build)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if ($Build) {
  & (Join-Path $PSScriptRoot 'build.ps1') -Config Release
  if ($LASTEXITCODE -ne 0) { Write-Error 'Build or tests failed; nothing was copied.'; exit 1 }
}
$asi = Join-Path $repo 'build\Release\StashBreakdown.asi'
if (-not (Test-Path -LiteralPath $asi)) { Write-Error "Not built yet: $asi (use -Build)"; exit 1 }
$folders = @{ Darner = 'darner\mods'; Vodka = 'VODKA\mods' }
$targets = if ($Runner -eq 'Both') { 'Darner', 'Vodka' } else { , $Runner }
foreach ($t in $targets) {
  $mods = Join-Path $env:LOCALAPPDATA $folders[$t]
  New-Item -ItemType Directory -Force -Path $mods | Out-Null
  Copy-Item -LiteralPath $asi -Destination (Join-Path $mods 'StashBreakdown.asi') -Force
  Write-Output "Installed for ${t}: $mods\StashBreakdown.asi"
  Write-Output "  log and settings: $mods\StashBreakdown\"
}
