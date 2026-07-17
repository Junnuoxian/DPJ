param([ValidateRange(1,100000)][int]$Cycles = 5)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'build-windows.ps1') -Test
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$exe = Join-Path $root 'build\windows\okmx8mm-demo.exe'
& $exe --config (Join-Path $root 'config\demo.ini') --cycles $Cycles
exit $LASTEXITCODE
