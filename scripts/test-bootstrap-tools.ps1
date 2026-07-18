[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$scriptPath = Join-Path $PSScriptRoot 'bootstrap-tools.ps1'
$content = Get-Content -LiteralPath $scriptPath -Raw -Encoding UTF8
$required = @(
    '554F5378228923FFD558EAC35E21AF020C73789D87AFEABF4BFD16F2E6FEED2C',
    '935ADE9E5E8723583C07F44C5592CEA2A1C8F65C56CA7E07B34C025C880E0BD6',
    'F550FEC705B6D6FF58F2DB3C374C2277A37691678D6ABA463ADCBB129108467A',
    'Get-FileHash',
    "'.staging'",
    'ExpectedVersion',
    'Assert-ToolVersion',
    'Move-Item -LiteralPath $stagedTool -Destination $target'
)

foreach ($literal in $required) {
    if ($content.IndexOf($literal, [StringComparison]::Ordinal) -lt 0) {
        throw "bootstrap-tools.ps1 missing required logic: $literal"
    }
}
if ($content -match '(?i)latest(?:/|\\|\s)') {
    throw 'bootstrap-tools.ps1 must not fetch a latest hash or latest archive'
}
Write-Output 'Bootstrap script integrity logic passed.'
