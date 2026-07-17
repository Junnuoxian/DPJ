$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tools = Join-Path $root '.tools'
$downloads = Join-Path $tools 'downloads'
New-Item -ItemType Directory -Force -Path $downloads | Out-Null
$items = @(
    @{ Name='zig'; File='zig.zip'; Url='https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip'; Inner='zig-x86_64-windows-0.14.1' },
    @{ Name='cmake'; File='cmake.zip'; Url='https://github.com/Kitware/CMake/releases/download/v4.3.3/cmake-4.3.3-windows-x86_64.zip'; Inner='cmake-4.3.3-windows-x86_64' },
    @{ Name='ninja'; File='ninja.zip'; Url='https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip'; Inner='' }
)
foreach ($item in $items) {
    $target = Join-Path $tools $item.Name
    if (Test-Path $target) { continue }
    $archive = Join-Path $downloads $item.File
    $expanded = Join-Path $downloads ($item.Name + '-expanded')
    Invoke-WebRequest -UseBasicParsing -Uri $item.Url -OutFile $archive
    Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $expanded
    Expand-Archive -LiteralPath $archive -DestinationPath $expanded
    if ($item.Inner) {
        Move-Item -LiteralPath (Join-Path $expanded $item.Inner) -Destination $target
    } else {
        New-Item -ItemType Directory -Force -Path $target | Out-Null
        Move-Item -Path (Join-Path $expanded '*') -Destination $target
    }
}
$bin = Join-Path $tools 'bin'
New-Item -ItemType Directory -Force -Path $bin | Out-Null
$wrapper = '@echo off' + [Environment]::NewLine +
    '"%~dp0..\zig\zig.exe" cc %*' + [Environment]::NewLine
[IO.File]::WriteAllText((Join-Path $bin 'zig-cc.cmd'), $wrapper, [Text.Encoding]::ASCII)
& (Join-Path $tools 'zig\zig.exe') version
& (Join-Path $tools 'cmake\bin\cmake.exe') --version
& (Join-Path $tools 'ninja\ninja.exe') --version
