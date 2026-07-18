[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$SourceRoot
)

$ErrorActionPreference = 'Stop'
$unicodeLeaf = 'cli-' + [char]0x6D4B + [char]0x8BD5 + '-' + [Guid]::NewGuid().ToString('N')
$testRoot = Join-Path (Join-Path $SourceRoot 'test-output') $unicodeLeaf
$configName = ([string][char]0x914D) + [char]0x7F6E + '.ini'
$configPath = Join-Path $testRoot $configName
$storageRoot = Join-Path $testRoot (([string][char]0x6570) + [char]0x636E)

New-Item -ItemType Directory -Path $testRoot -Force | Out-Null
$config = @"
[device]
model=QSYJC-B-06
serial_number=UNICODE-CLI
software_version=0.1.0
[sampling]
sample_interval_ms=1
publish_interval_ms=10000
mock_seed=20260719
[storage]
storage_root=$storageRoot
storage_min_free_bytes=0
[mqtt]
mqtt_broker=
mqtt_username=
mqtt_password=
mqtt_qos=1
[can]
can_bitrate=250000
can_interface=can0
"@
[IO.File]::WriteAllText($configPath, $config, (New-Object Text.UTF8Encoding($false)))

$output = @(& $Exe --config $configPath --cycles 1 2>&1)
if ($LASTEXITCODE -ne 0) {
    throw "Unicode CLI path failed with exit $LASTEXITCODE`: $($output -join [Environment]::NewLine)"
}
$summary = $output -join [Environment]::NewLine
$expected = 'acquired=1 stored=1 mqtt_published=1 can_frames_sent=2 storage_errors=0 mqtt_errors=0 can_errors=0'
if ($summary.IndexOf($expected, [StringComparison]::Ordinal) -lt 0) {
    throw "Unicode CLI path returned an unexpected summary: $summary"
}
Write-Output 'Unicode CLI absolute path passed.'
