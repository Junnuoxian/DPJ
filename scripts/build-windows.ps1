param([switch]$Clean, [switch]$Test)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'bootstrap-tools.ps1')
$build = Join-Path $root 'build\windows'
if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }
$cmake = Join-Path $root '.tools\cmake\bin\cmake.exe'
$args = @('-S', $root, '-B', $build, '-G', 'Ninja',
    "-DCMAKE_MAKE_PROGRAM=$root\.tools\ninja\ninja.exe",
    "-DCMAKE_C_COMPILER=$root\.tools\bin\zig-cc.cmd",
    '-DCMAKE_BUILD_TYPE=Debug')
& $cmake @args
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Test) {
    & (Join-Path $root '.tools\cmake\bin\ctest.exe') --test-dir $build --output-on-failure
    exit $LASTEXITCODE
}
