[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$errors = [System.Collections.Generic.List[string]]::new()

function Add-CheckError {
    param([Parameter(Mandatory = $true)][string]$Message)
    $errors.Add($Message)
}

function Read-RequiredDocument {
    param([Parameter(Mandatory = $true)][string]$RelativePath)

    $path = Join-Path $projectRoot $RelativePath
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Add-CheckError "Missing document: $RelativePath"
        return $null
    }

    $content = Get-Content -LiteralPath $path -Raw -Encoding UTF8
    if ([string]::IsNullOrWhiteSpace($content)) {
        Add-CheckError "Empty document: $RelativePath"
        return $null
    }
    return $content
}

function Require-Literal {
    param(
        [AllowNull()][string]$Content,
        [Parameter(Mandatory = $true)][string]$Literal,
        [Parameter(Mandatory = $true)][string]$RelativePath
    )

    if ($null -ne $Content -and $Content.IndexOf($Literal, [System.StringComparison]::Ordinal) -lt 0) {
        Add-CheckError "Missing required text '$Literal' in $RelativePath"
    }
}

$expectedModules = @(
    'adc', 'can', 'daemon', 'device-info', 'device-register',
    'device-settings', 'heart-beat', 'led', 'lte', 'modbus', 'mqtt',
    'ota', 'rtc', 'storage', 'uart', 'util'
)
$modulesRoot = Join-Path $projectRoot 'modules'
foreach ($module in $expectedModules) {
    $modulePath = Join-Path $modulesRoot $module
    if (-not (Test-Path -LiteralPath $modulePath -PathType Container)) {
        Add-CheckError "Missing module directory: modules/$module"
    }
}

$actualModuleCount = 0
if (Test-Path -LiteralPath $modulesRoot -PathType Container) {
    $actualModuleCount = @(Get-ChildItem -LiteralPath $modulesRoot -Directory).Count
}
if ($actualModuleCount -ne $expectedModules.Count) {
    Add-CheckError "Expected 16 module directories, found $actualModuleCount"
}

$documentPaths = @(
    'README.md',
    'docs/developer-guide.md',
    'docs/build-deploy-guide.md',
    'docs/wiring-test-guide.md',
    'docs/protocol-guide.md',
    'docs/acceptance-checklist.md',
    'reference-manifest.md'
)
$documents = @{}
foreach ($documentPath in $documentPaths) {
    $documents[$documentPath] = Read-RequiredDocument $documentPath
}

Require-Literal $documents['README.md'] '.\scripts\run-demo.ps1 -Cycles 5' 'README.md'
Require-Literal $documents['README.md'] 'durable pending record log' 'README.md'
Require-Literal $documents['README.md'] 'storage.cursor' 'README.md'
$testCountText = '12 ' + [char]0x4E2A + ' CTest'
Require-Literal $documents['README.md'] $testCountText 'README.md'

$buildGuidePath = 'docs/build-deploy-guide.md'
Require-Literal $documents[$buildGuidePath] 'Run host ctest only when CMAKE_CROSSCOMPILING_EMULATOR/QEMU is configured.' $buildGuidePath
Require-Literal $documents[$buildGuidePath] 'Otherwise run applicable tests on the target board after authorization.' $buildGuidePath

$protocolPath = 'docs/protocol-guide.md'
foreach ($term in @(
    '0x300', '0x301', '0x400', 'big-endian',
    '/system/device/{model}/{sn}/adc/post/bin', 'QoS 1'
)) {
    Require-Literal $documents[$protocolPath] $term $protocolPath
}

$wiringPath = 'docs/wiring-test-guide.md'
foreach ($term in @('/dev/ttymxc0', '/run/media', 'can0', 'RS485', 'TF')) {
    Require-Literal $documents[$wiringPath] $term $wiringPath
}

$acceptancePath = 'docs/acceptance-checklist.md'
$windowsHeading = '## Windows ' + [string]::Concat([char[]]@(
    0x6A21, 0x62DF, 0x9A8C, 0x6536
))
$boardHeading = '## Linux/' + [string]::Concat([char[]]@(
    0x5B9E, 0x677F, 0x9A8C, 0x6536, 0xFF08, 0x5C1A, 0x672A,
    0x6267, 0x884C, 0xFF09
))
Require-Literal $documents[$acceptancePath] $windowsHeading $acceptancePath
Require-Literal $documents[$acceptancePath] $boardHeading $acceptancePath
Require-Literal $documents[$acceptancePath] 'DEMO_STATUS_FORMAT_ERROR' $acceptancePath
Require-Literal $documents[$acceptancePath] 'numeric overflow' $acceptancePath
Require-Literal $documents[$acceptancePath] 'noncanonical numeric field' $acceptancePath

if ($errors.Count -gt 0) {
    foreach ($checkError in $errors) {
        Write-Error $checkError -ErrorAction Continue
    }
    exit 1
}

Write-Output 'Deliverable check passed: 16 modules, 7 documents.'
