param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Configuration = "Release",
    [switch]$CorrectnessOnly,
    [switch]$CpuOnlyValidation
)

$ErrorActionPreference = "Stop"

# Purpose: Validate one fixed aggregate price line from the completed native fixture.
# Inputs: Closed ASCII marker only, never a pathname or raw CTest log.
# Outputs: The exact line on success; finite HOLD on malformed geometry or price.
function ConvertFrom-FlitzZipPackedColdPriceLine {
    param([Parameter(Mandatory = $true)][string]$Line)
    if ($Line.Length -gt 512) { throw 'Packed cold native price HOLD: MARKER_EXTENT.' }
    $number = '(?:0|[1-9][0-9]{0,9})'
    $tuple = $number + '(?:/' + $number + '){8}'
    $pattern = '\AZIP_PACKED_COLD_V1_NATIVE_PRICE roles=3 logical=65536 full=5 cold=15 U=(' + $tuple +
        ') LEGACY=(' + $tuple + ') P0=(' + $tuple + ') P1=(' + $tuple + ') P2=(' + $tuple + ')\z'
    $markerMatch = [regex]::Match($Line, $pattern)
    if (-not $markerMatch.Success) { throw 'Packed cold native price HOLD: MARKER_GRAMMAR.' }
    $priceRows = @()
    for ($rowOrdinal = 0; $rowOrdinal -lt 5; ++$rowOrdinal) {
        $values = [uint64[]]@($markerMatch.Groups[$rowOrdinal + 1].Value.Split('/') | ForEach-Object {
                [uint64]::Parse($_, [Globalization.CultureInfo]::InvariantCulture)
            })
        if ($values.Count -ne 9 -or $values[0] -eq 0 -or $values[0] -gt 65536 -or
            $values[2] -gt 1024 -or $values[6] -lt 32768 -or $values[6] -gt 65536 -or
            $values[7] -gt 1 -or $values[8] -lt 3 -or $values[8] -gt 16) {
            throw 'Packed cold native price HOLD: MARKER_BOUNDS.'
        }
        $packed = $values[7] -eq 1
        $expectedIndex = if (-not $packed) { 186 } elseif ($rowOrdinal -eq 1) { 166 } else { 180 }
        if ($values[1] -ne $expectedIndex -or $values[3] -ne ($values[0] + $values[1] + 24) -or
            ($packed -and $values[8] -ne 16) -or (-not $packed -and $values[6] -ne 32768) -or
            ($rowOrdinal -eq 0 -and $packed)) {
            throw 'Packed cold native price HOLD: MARKER_GEOMETRY.'
        }
        $admitted = $values[1] + 24 + $values[2]
        if ($values[4] -lt (3 * $admitted) -or $values[4] -gt (3 * ($admitted + 65536)) -or
            $values[5] -lt $admitted -or $values[5] -gt ($admitted + $values[0]) -or
            $values[4] -lt $values[5] -or $values[4] -gt (3 * $values[5])) {
            throw 'Packed cold native price HOLD: MARKER_COLD.'
        }
        if (-not $packed) {
            if ($values[4] -ne (3 * $admitted + $values[0])) {
                throw 'Packed cold native price HOLD: MARKER_INDEPENDENT.'
            }
        } elseif ($rowOrdinal -eq 1) {
            if ($values[6] -ne 65536 -or $values[4] -ne (3 * ($admitted + $values[0])) -or
                $values[5] -ne ($admitted + $values[0])) {
                throw 'Packed cold native price HOLD: MARKER_LEGACY.'
            }
        } else {
            # Three roles with one pair: the excess weighted charge is that
            # pair's stored bytes, leaving one independent stored extent.
            if ($values[4] -le (3 * $admitted + $values[0])) {
                throw 'Packed cold native price HOLD: MARKER_PAIR.'
            }
            $pairStored = $values[4] - 3 * $admitted - $values[0]
            if ($pairStored -gt $values[0] -or $values[6] -notin @(32768, 49152)) {
                throw 'Packed cold native price HOLD: MARKER_PAIR.'
            }
            $singleStored = $values[0] - $pairStored
            $maxStored = if ($pairStored -gt $singleStored) { $pairStored } else { $singleStored }
            if ($values[5] -ne ($admitted + $maxStored)) {
                throw 'Packed cold native price HOLD: MARKER_PAIR.'
            }
        }
        $priceRows += ,$values
    }
    $baseline = $priceRows[0]
    $previousPrice = $baseline[3]
    $numerators = @(1, 5, 3)
    $denominators = @(1, 4, 2)
    for ($profileOrdinal = 0; $profileOrdinal -lt 3; ++$profileOrdinal) {
        $selectedRow = $priceRows[$profileOrdinal + 2]
        if ($selectedRow[3] -gt $previousPrice -or
            $denominators[$profileOrdinal] * $selectedRow[4] -gt $numerators[$profileOrdinal] * $baseline[4] -or
            $denominators[$profileOrdinal] * $selectedRow[5] -gt $numerators[$profileOrdinal] * $baseline[5] -or
            $denominators[$profileOrdinal] * $selectedRow[6] -gt $numerators[$profileOrdinal] * $baseline[6] -or
            ($selectedRow[7] -eq 1 -and $selectedRow[3] -ge $baseline[3]) -or
            ($selectedRow[7] -eq 0 -and ($selectedRow -join '/') -cne ($baseline -join '/'))) {
            throw 'Packed cold native price HOLD: MARKER_PROFILE.'
        }
        $previousPrice = $selectedRow[3]
    }
    if ($priceRows[4][7] -ne 1 -or $priceRows[4][3] -ge $baseline[3]) {
        throw 'Packed cold native price HOLD: MARKER_POSITIVE.'
    }
    return $Line
}

# Purpose: Read only the completed, fixed CTest log and emit its one typed price receipt.
# Inputs: Exact known build log path after successful unfiltered CTest.
# Outputs: No raw log data; one validated marker after same-held repeat and known close.
function Read-FlitzZipPackedColdPriceReceipt {
    param([Parameter(Mandatory = $true)][string]$LogPath)
    $logOwner = $null
    $heldHandle = $null
    $digestOwner = $null
    $rawBytes = $null
    $rawText = $null
    $receiptLine = $null
    $knownClose = $false
    $phase = 'OPEN'
    try {
        $namedBefore = Get-Item -LiteralPath $LogPath -Force
        if ($namedBefore.PSIsContainer -or ($namedBefore.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Packed cold native price HOLD: LOG_ROLE.'
        }
        $beforeLength = $namedBefore.Length
        $beforeTicks = $namedBefore.LastWriteTimeUtc.Ticks
        $logOwner = [IO.File]::Open($LogPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
        $heldHandle = $logOwner.SafeFileHandle
        $phase = 'EXTENT'
        $size = $logOwner.Length
        if ($size -le 0 -or $size -gt 16777216 -or $size -ne $beforeLength) {
            throw 'Packed cold native price HOLD: LOG_EXTENT.'
        }
        $rawBytes = [byte[]]::new([int]$size)
        $digestOwner = [Security.Cryptography.SHA256]::Create()
        $phase = 'REPEAT'
        $firstDigest = $null
        for ($repeatOrdinal = 0; $repeatOrdinal -lt 2; ++$repeatOrdinal) {
            $logOwner.Position = 0
            $readOffset = 0
            while ($readOffset -lt $rawBytes.Length) {
                $readLength = [Math]::Min(65536, $rawBytes.Length - $readOffset)
                $amount = $logOwner.Read($rawBytes, $readOffset, $readLength)
                if ($amount -le 0 -or $amount -gt $readLength) { throw 'Packed cold native price HOLD: LOG_READ.' }
                $readOffset += $amount
            }
            if ($logOwner.ReadByte() -ne -1 -or $logOwner.Length -ne $size) {
                throw 'Packed cold native price HOLD: LOG_EOF.'
            }
            $observedDigest = [BitConverter]::ToString($digestOwner.ComputeHash($rawBytes))
            if ($repeatOrdinal -eq 0) { $firstDigest = $observedDigest }
            elseif ($observedDigest -cne $firstDigest) { throw 'Packed cold native price HOLD: LOG_REPEAT.' }
        }
        $phase = 'MARKER'
        # Non-ASCII log bytes remain private; the ASCII marker grammar cannot
        # be produced by the decoder's non-ASCII replacement character.
        $rawText = [Text.Encoding]::ASCII.GetString($rawBytes)
        $prefix = 'ZIP_PACKED_COLD_V1_NATIVE_PRICE '
        $markerAt = $rawText.IndexOf($prefix, [StringComparison]::Ordinal)
        if ($markerAt -lt 0 -or ($markerAt -gt 0 -and $rawText[$markerAt - 1] -ne [char]10) -or
            $rawText.IndexOf($prefix, $markerAt + $prefix.Length, [StringComparison]::Ordinal) -ge 0) {
            throw 'Packed cold native price HOLD: LOG_MARKER_COUNT.'
        }
        $markerEnd = $rawText.IndexOf([char]10, $markerAt)
        if ($markerEnd -lt 0 -or $markerEnd - $markerAt -gt 513) {
            throw 'Packed cold native price HOLD: LOG_MARKER_EXTENT.'
        }
        # The marker must originate in the exact registered fixture's output,
        # not merely occur elsewhere in the successful multi-test log.
        $tagLocations = @()
        foreach ($testTag in @('[RUN ] flzip_cpu_packed_cold_v1_native_roundtrip',
                '[PASS] flzip_cpu_packed_cold_v1_native_roundtrip')) {
            $tagAt = $rawText.IndexOf($testTag, [StringComparison]::Ordinal)
            if ($tagAt -lt 0 -or ($tagAt -gt 0 -and $rawText[$tagAt - 1] -ne [char]10) -or
                $rawText.IndexOf($testTag, $tagAt + $testTag.Length, [StringComparison]::Ordinal) -ge 0) {
                throw 'Packed cold native price HOLD: LOG_TEST_TAG.'
            }
            $tagEnd = $rawText.IndexOf([char]10, $tagAt)
            if ($tagEnd -lt 0 -or $tagEnd - $tagAt -gt $testTag.Length + 1) {
                throw 'Packed cold native price HOLD: LOG_TEST_TAG.'
            }
            $tagLine = $rawText.Substring($tagAt, $tagEnd - $tagAt)
            if ($tagLine.EndsWith([string][char]13, [StringComparison]::Ordinal)) {
                $tagLine = $tagLine.Substring(0, $tagLine.Length - 1)
            }
            if ($tagLine -cne $testTag) { throw 'Packed cold native price HOLD: LOG_TEST_TAG.' }
            $tagLocations += $tagAt
        }
        if ($tagLocations.Count -ne 2 -or $tagLocations[0] -ge $markerAt -or $tagLocations[1] -le $markerEnd) {
            throw 'Packed cold native price HOLD: LOG_TEST_ORDER.'
        }
        $candidateLine = $rawText.Substring($markerAt, $markerEnd - $markerAt)
        if ($candidateLine.EndsWith([string][char]13, [StringComparison]::Ordinal)) {
            $candidateLine = $candidateLine.Substring(0, $candidateLine.Length - 1)
        }
        $receiptLine = ConvertFrom-FlitzZipPackedColdPriceLine -Line $candidateLine
    } catch {
        throw "Packed cold native price HOLD: LOG_$phase."
    } finally {
        $rawText = $null
        if ($null -ne $rawBytes) { [Array]::Clear($rawBytes, 0, $rawBytes.Length) }
        $closeFailure = $false
        try {
            if ($null -ne $digestOwner) { $digestOwner.Dispose() }
        } catch { $closeFailure = $true }
        try {
            if ($null -ne $logOwner) {
                $logOwner.Dispose()
                $knownClose = $null -ne $heldHandle -and $heldHandle.IsClosed
                if (-not $knownClose) { $closeFailure = $true }
            }
        } catch { $closeFailure = $true }
        if ($closeFailure) { throw 'Packed cold native price HOLD: LOG_CLOSE.' }
    }
    try {
        $namedAfter = Get-Item -LiteralPath $LogPath -Force
        if (-not $knownClose -or $null -eq $receiptLine -or $namedAfter.PSIsContainer -or
            ($namedAfter.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            $beforeLength -ne $namedAfter.Length -or
            $beforeTicks -ne $namedAfter.LastWriteTimeUtc.Ticks) {
            throw 'Packed cold native price HOLD: LOG_POSTCLOSE.'
        }
    } catch {
        throw 'Packed cold native price HOLD: LOG_POSTCLOSE.'
    }
    return $receiptLine
}

if ($CpuOnlyValidation.IsPresent -and -not $CorrectnessOnly.IsPresent) {
    throw '-CpuOnlyValidation requires -CorrectnessOnly for the broad native test driver.'
}
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "version.ps1")
. (Join-Path $PSScriptRoot "cmake_toolchain.ps1")
& (Join-Path $PSScriptRoot "test_hip_architecture.ps1")
& (Join-Path $PSScriptRoot "test_rocm_toolchain.ps1")
& (Join-Path $PSScriptRoot "test_process_environment.ps1")
& (Join-Path $PSScriptRoot "test_cmake_toolchain.ps1")
$ctestExe = Join-Path (Split-Path -Parent (Find-CMake -RepoRoot $repo)) 'ctest.exe'
$build = Join-Path $repo "build"
$testRunner = Join-Path $build "$Configuration/flitzzip_tests.exe"
$cli = Join-Path $build "$Configuration/flitzzip_cli.exe"
. (Join-Path $PSScriptRoot 'native_test_selection.ps1')
$admission = Get-FlitzZipNativeExecutionAdmission -TestRunner $testRunner -Cli $cli -RequireCli `
    -Configuration $Configuration -RequireHip:($CorrectnessOnly.IsPresent -and -not $CpuOnlyValidation.IsPresent)
if ($CpuOnlyValidation.IsPresent) { Assert-FlitzZipCpuValidationReceipt -Receipt $admission.Receipt }
$testRunner = $admission.TestRunner
$cli = $admission.Cli
Write-Output "Native execution receipt: $($admission.Receipt.receipt_sha256)."
$ctestInventory = @(& $ctestExe --test-dir $build -C $Configuration --show-only=json-v1 --stop-on-failure)
if ($LASTEXITCODE -ne 0) { throw 'CTest inventory failed.' }
$inventory = ($ctestInventory -join [Environment]::NewLine) | ConvertFrom-Json
Assert-FlitzZipCTestExecutableAdmission -Inventory $inventory -Root $repo -Configuration $Configuration `
    -ExpectedReceiptSha256 $admission.Receipt.receipt_sha256 -RequireStoreEntitlement
if ($CorrectnessOnly.IsPresent) {
    Assert-FlitzZipNativeSelectionHip -Cli $cli -CpuOnlyValidation:$CpuOnlyValidation
    Assert-FlitzZipCTestExecutionInventory -Inventory $inventory
    foreach ($suite in $inventory.tests) {
        $labels = @($suite.properties | Where-Object name -CEQ 'LABELS' | ForEach-Object { $_.value })
        if ($labels -ccontains 'measurement') { Write-Output "DEFERRED CTest measurement suite: $($suite.name)" }
    }
    & $ctestExe --test-dir $build -C $Configuration --interactive-debug-mode 0 --output-on-failure --stop-on-failure -L '^correctness$'
    if ($LASTEXITCODE -ne 0) { throw "Correctness-only CTest failed with exit code $LASTEXITCODE." }
    & $testRunner --correctness-only
    if ($LASTEXITCODE -ne 0) { throw "Correctness-only native registry failed with exit code $LASTEXITCODE." }
    Assert-FlitzZipNativeSelectionHip -Cli $cli -CpuOnlyValidation:$CpuOnlyValidation
} else {
    & $ctestExe --test-dir $build -C $Configuration --interactive-debug-mode 0 --output-on-failure --stop-on-failure
    if ($LASTEXITCODE -ne 0) { throw "Native tests failed with exit code $LASTEXITCODE." }
    Read-FlitzZipPackedColdPriceReceipt -LogPath (Join-Path $build 'Testing/Temporary/LastTest.log')
}

foreach ($arguments in @(
    "__flitzzip_no_test_must_match_this_filter__",
    "compression_stream_gzip_read_failure_is_terminal compression_stream_zstd_read_failure_is_terminal",
    '"" __flitzzip_unexpected_second_argument__'
)) {
    $selectionStartInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $selectionStartInfo.FileName = $testRunner
    $selectionStartInfo.Arguments = $arguments
    $selectionStartInfo.UseShellExecute = $false
    $selectionStartInfo.CreateNoWindow = $true
    $selectionStartInfo.RedirectStandardOutput = $true
    $selectionStartInfo.RedirectStandardError = $true
    # Keep expected failures isolated from the calling shell's native exit status.
    $selectionProcess = [System.Diagnostics.Process]::Start($selectionStartInfo)
    try {
        $selectionOutput = $selectionProcess.StandardOutput.ReadToEndAsync()
        $selectionError = $selectionProcess.StandardError.ReadToEndAsync()
        if (-not $selectionProcess.WaitForExit(30000)) {
            $selectionProcess.Kill()
            throw "The C++ test runner timed out while checking invalid selection arguments."
        }
        $selectionExitCode = $selectionProcess.ExitCode
        $output = $selectionOutput.GetAwaiter().GetResult()
        $errorText = $selectionError.GetAwaiter().GetResult()
    } finally {
        $selectionProcess.Dispose()
    }
    if ($selectionExitCode -ne 2 -or $output -match '\[RUN |\[PASS' -or [string]::IsNullOrWhiteSpace($errorText)) {
        throw "The C++ test runner must reject invalid arguments without running any tests."
    }
}

$configuredPackageVersion = Read-FlitzZipCMakeCacheValue -BuildRoot $build -Name "FLITZZIP_PACKAGE_VERSION"
Assert-FlitzZipPackageVersionMatchesBuild -BuildRoot $build -PackageVersion $configuredPackageVersion

$cliVersion = @(& $cli --version)
Assert-FlitzZipCliVersion -Lines $cliVersion -ExitCode $LASTEXITCODE -PackageVersion $configuredPackageVersion
$cliHelp = & $cli --help
if ($LASTEXITCODE -ne 0 -or -not ($cliHelp -match "flitzzip_cli --version")) {
    throw "CLI --help must advertise --version and exit successfully."
}
if ((Read-FlitzZipCMakeCacheValue -BuildRoot $build -Name 'FLITZZIP_ENABLE_HIP') -eq 'ON') {
    & (Join-Path $PSScriptRoot 'test_hip_kernel_boundary.ps1') -Configuration $Configuration
}
& (Join-Path $PSScriptRoot 'test_memory_benchmark_plan.ps1') -Configuration $Configuration
if ($CorrectnessOnly.IsPresent) {
    Write-Output 'DEFERRED: measured corpus/controller integration; correctness-only execution is not full qualification.'
} else {
    & (Join-Path $PSScriptRoot 'test_memory_benchmark_corpus.ps1') -Configuration $Configuration
}

foreach ($invalidVersion in @("01.0.0", "0.1.0+build.1", "v0.1.0", "latest")) {
    $acceptedInvalidVersion = $false
    try {
        Resolve-FlitzZipPackageVersion -RepoRoot $repo -RequestedVersion $invalidVersion | Out-Null
        $acceptedInvalidVersion = $true
    } catch {
        $acceptedInvalidVersion = $false
    }
    if ($acceptedInvalidVersion) {
        throw "Invalid package version was accepted by tools/version.ps1: $invalidVersion"
    }
}

if ($CpuOnlyValidation.IsPresent) {
    Write-Output 'CPU-only correctness passed. Physical GPU qualification remains pending.'
}
