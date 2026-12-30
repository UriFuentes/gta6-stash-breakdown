<#
 package.ps1 - make the release zip in <repo>\dist from build\Release.
 Usage:  powershell -File tools\build.ps1 -Config Release; powershell -File tools\package.ps1
#>
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $repo 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$files = 'build\Release\StashBreakdown.asi', 'INSTALL.txt', 'LICENSE', 'THIRD_PARTY_NOTICES.txt' |
  ForEach-Object { Join-Path $repo $_ }
$zip = Join-Path $dist 'StashBreakdown.zip'
Compress-Archive -LiteralPath $files -DestinationPath $zip -Force
Write-Output $zip
