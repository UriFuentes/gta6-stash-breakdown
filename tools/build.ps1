<#
 build.ps1 - one-command configure + build + test for StashBreakdown.
 Usage (from anywhere):  powershell -File tools\build.ps1 [-Config Debug|Release] [-NoTest]
 Runs vcvars64 (VS 2022 Build Tools), configures "Ninja Multi-Config" into
 <repo>\build, builds the chosen config, then runs ctest unless -NoTest.
 Output: build\<Config>\StashBreakdown.asi
#>
param([string]$Config = 'Debug', [switch]$NoTest)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
# Reuse sources another build on this machine already fetched (offline and faster).
$deps = ''
$have = Join-Path (Split-Path -Parent $repo) 'wardrobe-names\build\_deps'
if ((Test-Path "$have\minhook-src\CMakeLists.txt") -and (Test-Path "$have\googletest-src\CMakeLists.txt")) {
  $deps = " -DFETCHCONTENT_SOURCE_DIR_MINHOOK=`"$have\minhook-src`" -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=`"$have\googletest-src`""
}
$cmd = "`"$vcvars`" >nul && cd /d `"$repo`" && cmake -S . -B build -G `"Ninja Multi-Config`"$deps && cmake --build build --config $Config"
if (-not $NoTest) { $cmd += " && ctest --test-dir build -C $Config --output-on-failure -j 8" }
cmd /c $cmd
exit $LASTEXITCODE
