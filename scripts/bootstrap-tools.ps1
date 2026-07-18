[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tools = Join-Path $root '.tools'
$downloads = Join-Path $tools 'downloads'
$stagingRoot = Join-Path $tools '.staging'

# Recorded from the already-cached archives downloaded from the pinned official
# URLs below, then corroborated by the exact executable version probes.
$items = @(
    @{
        Name = 'zig'; File = 'zig.zip'
        Url = 'https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip'
        Sha256 = '554F5378228923FFD558EAC35E21AF020C73789D87AFEABF4BFD16F2E6FEED2C'
        Inner = 'zig-x86_64-windows-0.14.1'; Probe = 'zig.exe'
        Arguments = @('version'); ExpectedVersion = '0.14.1'
    },
    @{
        Name = 'cmake'; File = 'cmake.zip'
        Url = 'https://github.com/Kitware/CMake/releases/download/v4.3.3/cmake-4.3.3-windows-x86_64.zip'
        Sha256 = '935ADE9E5E8723583C07F44C5592CEA2A1C8F65C56CA7E07B34C025C880E0BD6'
        Inner = 'cmake-4.3.3-windows-x86_64'; Probe = 'bin\cmake.exe'
        Arguments = @('--version'); ExpectedVersion = 'cmake version 4.3.3'
    },
    @{
        Name = 'ninja'; File = 'ninja.zip'
        Url = 'https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip'
        Sha256 = 'F550FEC705B6D6FF58F2DB3C374C2277A37691678D6ABA463ADCBB129108467A'
        Inner = ''; Probe = 'ninja.exe'
        Arguments = @('--version'); ExpectedVersion = '1.12.1'
    }
)

function Assert-ArchiveHash {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$Expected
    )

    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if (-not $actual.Equals($Expected, [StringComparison]::OrdinalIgnoreCase)) {
        throw "SHA-256 mismatch for $Path. Expected $Expected, got $actual."
    }
}

function Assert-ToolVersion {
    param(
        [Parameter(Mandatory = $true)][string]$ToolRoot,
        [Parameter(Mandatory = $true)][hashtable]$Item
    )

    $probe = Join-Path $ToolRoot $Item.Probe
    if (-not (Test-Path -LiteralPath $probe -PathType Leaf)) {
        throw "Missing version probe for $($Item.Name): $probe"
    }
    $output = (& $probe @($Item.Arguments) 2>&1 | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or
        $output.IndexOf($Item.ExpectedVersion, [StringComparison]::Ordinal) -lt 0) {
        throw "Unexpected $($Item.Name) version output: $output"
    }
}

New-Item -ItemType Directory -Force -Path $downloads | Out-Null
New-Item -ItemType Directory -Force -Path $stagingRoot | Out-Null

foreach ($item in $items) {
    $target = Join-Path $tools $item.Name
    if (Test-Path -LiteralPath $target -PathType Container) {
        Assert-ToolVersion -ToolRoot $target -Item $item
        continue
    }

    $archive = Join-Path $downloads $item.File
    if (-not (Test-Path -LiteralPath $archive -PathType Leaf)) {
        $download = "$archive.download"
        try {
            Invoke-WebRequest -UseBasicParsing -Uri $item.Url -OutFile $download
            Assert-ArchiveHash -Path $download -Expected $item.Sha256
            Move-Item -LiteralPath $download -Destination $archive
        } finally {
            if (Test-Path -LiteralPath $download) {
                Remove-Item -LiteralPath $download -Force
            }
        }
    } else {
        Assert-ArchiveHash -Path $archive -Expected $item.Sha256
    }

    $stage = Join-Path $stagingRoot ($item.Name + '-' + [guid]::NewGuid().ToString('N'))
    try {
        New-Item -ItemType Directory -Path $stage | Out-Null
        Expand-Archive -LiteralPath $archive -DestinationPath $stage
        $stagedTool = if ([string]::IsNullOrEmpty($item.Inner)) {
            $stage
        } else {
            Join-Path $stage $item.Inner
        }
        Assert-ToolVersion -ToolRoot $stagedTool -Item $item
        Move-Item -LiteralPath $stagedTool -Destination $target
    } finally {
        if (Test-Path -LiteralPath $stage) {
            Remove-Item -LiteralPath $stage -Recurse -Force
        }
    }
}

$bin = Join-Path $tools 'bin'
New-Item -ItemType Directory -Force -Path $bin | Out-Null
$wrapper = '@echo off' + [Environment]::NewLine +
    '"%~dp0..\zig\zig.exe" cc %*' + [Environment]::NewLine
[IO.File]::WriteAllText((Join-Path $bin 'zig-cc.cmd'), $wrapper,
                        [Text.Encoding]::ASCII)

& (Join-Path $tools 'zig\zig.exe') version
& (Join-Path $tools 'cmake\bin\cmake.exe') --version
& (Join-Path $tools 'ninja\ninja.exe') --version
